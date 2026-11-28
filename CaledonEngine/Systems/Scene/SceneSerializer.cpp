/*------------------------------
| File: SceneSerializer.cpp
| Author: Chandler Mays
------------------------------*/
#include "SceneSerializer.h"

#include "Systems/Engine/LoggingSubsystem.h"
#include "Systems/Module/ComponentRegistry.h"
#include "Systems/Reflection/ComponentTypeDescriptor.h"
#include "Systems/Scene/Component.h"
#include "Systems/Scene/GameObject.h"
#include "Systems/Scene/MissingComponent.h"
#include "Systems/Scene/Scene.h"
#include "Systems/Scene/Transform.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <optional>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace
{
	using namespace CaledonEngine;

	// Keys stay in the order they are written, and floats are stored as float, so a value like 0.37f is
	// written as 0.37 (not 0.3700000047683716) and a saved scene reloads to exactly the same values
	using Json = nlohmann::basic_json<nlohmann::ordered_map, std::vector, std::string, bool, std::int64_t, std::uint64_t, float>;

	constexpr std::string_view kCategory = "SceneSerializer";

	/*---------------------------------------------------------
	| --- IdToString: Writes a 64-bit ID as 16 hex digits --- |
	---------------------------------------------------------*/
	std::string IdToString(std::uint64_t id)
	{
		char buffer[17] = {};
		std::snprintf(buffer, sizeof(buffer), "%016llx", static_cast<unsigned long long>(id));
		return buffer;
	}

	/*---------------------------------------------------------------------------------------------
	| --- IdFromJson: Reads a 64-bit ID written as hex digits (0 if it is missing or invalid) --- |
	---------------------------------------------------------------------------------------------*/
	std::uint64_t IdFromJson(const Json& value)
	{
		if (!value.is_string())
			return 0;

		const std::string& text = value.get_ref<const std::string&>();
		std::uint64_t id = 0;
		const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), id, 16);
		return (error == std::errc{} && end == text.data() + text.size()) ? id : 0;
	}

	/*--------------------------------------------------------------------------------------------------
	| --- ValueToJson: Writes a property's value (enums by name; an unknown enum value as its int) --- |
	--------------------------------------------------------------------------------------------------*/
	Json ValueToJson(const PropertyDescriptor& property, const PropertyValue& value)
	{
		switch (property.type)
		{
		case PropertyType::Bool:		return std::get<bool>(value);
		case PropertyType::Int:			return std::get<int>(value);
		case PropertyType::Float:		return std::get<float>(value);
		case PropertyType::String:		return std::get<std::string>(value);
		case PropertyType::Vector2:
		{
			const Vector2f& vector = std::get<Vector2f>(value);
			return Json::array({ vector.x, vector.y });
		}
		case PropertyType::Color:
		{
			const Color& color = std::get<Color>(value);
			return Json::array({ color.r, color.g, color.b, color.a });
		}
		case PropertyType::Enum:
		{
			const int enumValue = std::get<int>(value);
			const std::string_view name = property.GetEnumName(enumValue);
			return name.empty() ? Json(enumValue) : Json(std::string{ name });
		}
		}
		return nullptr;
	}

	/*----------------------------------------------------------------------------------------------------
	| --- ValueFromJson: Reads a property's value; nullopt (with the reason) if it is the wrong kind --- |
	----------------------------------------------------------------------------------------------------*/
	std::optional<PropertyValue> ValueFromJson(const PropertyDescriptor& property, const Json& value, std::string& outReason)
	{
		auto isNumber = [](const Json& j) { return j.is_number(); };

		switch (property.type)
		{
		case PropertyType::Bool:
			if (value.is_boolean())
				return PropertyValue{ value.get<bool>() };
			outReason = "expected true or false";
			return std::nullopt;

		case PropertyType::Int:
			if (value.is_number_integer() || (value.is_number_float() && std::floor(value.get<float>()) == value.get<float>()))
				return PropertyValue{ static_cast<int>(value.get<double>()) };
			outReason = "expected a whole number";
			return std::nullopt;

		case PropertyType::Float:
			if (value.is_number())
				return PropertyValue{ value.get<float>() };
			outReason = "expected a number";
			return std::nullopt;

		case PropertyType::String:
			if (value.is_string())
				return PropertyValue{ value.get<std::string>() };
			outReason = "expected a string";
			return std::nullopt;

		case PropertyType::Vector2:
			if (value.is_array() && value.size() == 2 && isNumber(value[0]) && isNumber(value[1]))
				return PropertyValue{ Vector2f{ value[0].get<float>(), value[1].get<float>() } };
			outReason = "expected [x, y]";
			return std::nullopt;

		case PropertyType::Color:
		{
			const bool isShapeValid = value.is_array() && (value.size() == 3 || value.size() == 4);
			bool isInRange = isShapeValid;
			for (std::size_t i = 0; isShapeValid && i < value.size(); ++i)
			{
				isInRange = isInRange && value[i].is_number_integer() && value[i].get<int>() >= 0 && value[i].get<int>() <= 255;
			}
			if (isInRange)
			{
				const auto channel = [&](std::size_t i) { return static_cast<std::uint8_t>(value[i].get<int>()); };
				return PropertyValue{ Color{ channel(0), channel(1), channel(2), value.size() == 4 ? channel(3) : std::uint8_t{ 255 } } };
			}
			outReason = "expected [r, g, b] or [r, g, b, a] with whole numbers from 0 to 255";
			return std::nullopt;
		}

		case PropertyType::Enum:
			if (value.is_string())
			{
				if (const std::optional<int> enumValue = property.GetEnumValue(value.get_ref<const std::string&>()))
					return PropertyValue{ *enumValue };
				outReason = "not one of its options";
				return std::nullopt;
			}
			if (value.is_number_integer())
				return PropertyValue{ value.get<int>() };					// Set() still checks it is one of the options
			outReason = "expected the name of an option";
			return std::nullopt;
		}

		outReason = "unsupported property type";
		return std::nullopt;
	}

	/*---------------------------------------------------------------------------------------------------
	| --- WriteJson: Writes JSON with tabs, one key per line, and short arrays (vectors, colors) on --- |
	| ---            one line, so scene files read well and change line by line in Git diffs        --- |
	---------------------------------------------------------------------------------------------------*/
	void WriteJson(const Json& value, int depth, std::string& out)
	{
		const auto indent = [&out](int count) { out.append(static_cast<std::size_t>(count), '\t'); };

		if (value.is_object())
		{
			if (value.empty())
			{
				out += "{}";
				return;
			}

			out += "{\n";
			bool isFirst = true;
			for (const auto& [key, item] : value.items())
			{
				if (!isFirst)
					out += ",\n";
				isFirst = false;

				indent(depth + 1);
				out += Json(key).dump();
				out += ": ";
				WriteJson(item, depth + 1, out);
			}
			out += "\n";
			indent(depth);
			out += "}";
			return;
		}

		if (value.is_array())
		{
			const bool isFlat = std::none_of(value.begin(), value.end(), [](const Json& item) { return item.is_structured(); });
			if (value.empty() || isFlat)
			{
				out += "[";
				for (std::size_t i = 0; i < value.size(); ++i)
				{
					if (i > 0)
						out += ", ";
					out += value[i].dump();
				}
				out += "]";
				return;
			}

			out += "[\n";
			for (std::size_t i = 0; i < value.size(); ++i)
			{
				if (i > 0)
					out += ",\n";
				indent(depth + 1);
				WriteJson(value[i], depth + 1, out);
			}
			out += "\n";
			indent(depth);
			out += "]";
			return;
		}

		out += value.dump();
	}

	/*--------------------------------------------------------------------------------------
	| --- PropertiesToJson: Writes every saved (non-transient) property of a Component --- |
	--------------------------------------------------------------------------------------*/
	Json PropertiesToJson(const ComponentTypeDescriptor& descriptor, const Component& component)
	{
		Json properties = Json::object();
		for (const PropertyDescriptor& property : descriptor.properties)
		{
			if (property.IsSaved())
			{
				properties[property.name] = ValueToJson(property, property.Get(component));
			}
		}
		return properties;
	}
}

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*-----------------------------------------------------------------------------------------------
| --- Constructor: Uses the registry's descriptors, and logs warnings when given the logger --- |
-----------------------------------------------------------------------------------------------*/
CaledonEngine::SceneSerializer::SceneSerializer(const ComponentRegistry& registry, LoggingSubsystem* pLogging)
	: m_registry{ registry }
	, m_pLogging{ pLogging }
	, m_warnings{}
{ }

/*-----------------------------------------------------------------------------------------------------
| --- SaveToString: Writes the Scene as JSON text. Parents are written before their children, and --- |
| ---               GameObjects waiting to be destroyed are left out                              --- |
-----------------------------------------------------------------------------------------------------*/
bool CaledonEngine::SceneSerializer::SaveToString(const Scene& scene, std::string& outText)
{
	m_warnings.clear();

	Json root = Json::object();
	root["formatVersion"] = kFormatVersion;
	root["name"] = scene.GetName();

	if (const std::optional<Vector2f>& gravity = scene.GetGravityOverride())
	{
		root["physics"] = Json::object();
		root["physics"]["gravity"] = Json::array({ gravity->x, gravity->y });
	}

	Json gameObjects = Json::array();

	// Depth-first, so every parent is written before its children (and siblings keep their order)
	std::vector<const GameObject*> stack;
	for (auto it = scene.GetGameObjects().rbegin(); it != scene.GetGameObjects().rend(); ++it)
	{
		stack.push_back(it->get());
	}

	while (!stack.empty())
	{
		const GameObject* pObject = stack.back();
		stack.pop_back();

		if (pObject == nullptr || pObject->IsPendingDestroy())
			continue;

		Json entry = Json::object();
		entry["id"] = IdToString(pObject->GetID());
		if (pObject->GetParent() != nullptr)
		{
			entry["parentId"] = IdToString(pObject->GetParent()->GetID());
		}
		entry["name"] = pObject->GetName();
		entry["tag"] = pObject->GetTag();
		entry["layer"] = pObject->GetLayer();
		entry["active"] = pObject->IsActive();

		Json components = Json::array();
		for (const auto& pComponent : pObject->GetAllComponents())
		{
			if (!pComponent || pComponent->IsPendingDestroy())
				continue;

			// A component that couldn't load is written back exactly as it was read
			if (const auto* pMissing = dynamic_cast<const MissingComponent*>(pComponent.get()))
			{
				components.push_back(Json::parse(pMissing->GetSerializedData()));
				continue;
			}

			const ComponentTypeDescriptor* pDescriptor = m_registry.GetDescriptor(pComponent->GetTypeName());
			if (!pDescriptor)
			{
				Warn("'" + pObject->GetName() + "': " + pComponent->GetTypeName() + " is not registered, so it was not saved");
				continue;
			}

			Json component = Json::object();
			component["type"] = pDescriptor->name;
			component["active"] = pComponent->IsActive();
			component["properties"] = PropertiesToJson(*pDescriptor, *pComponent);
			components.push_back(std::move(component));
		}
		entry["components"] = std::move(components);
		gameObjects.push_back(std::move(entry));

		const auto& children = pObject->GetChildren();
		for (auto it = children.rbegin(); it != children.rend(); ++it)
		{
			stack.push_back(it->get());
		}
	}

	root["gameObjects"] = std::move(gameObjects);
	outText.clear();
	WriteJson(root, 0, outText);
	return true;
}

/*-----------------------------------------------------------------------------------------------------
| --- SaveToFile: Writes the Scene to a file, then records the path and marks the Scene saved. It --- |
| ---             writes a temporary file first and renames it over the old one, so a failed save --- |
| ---             never leaves a half-written scene behind                                        --- |
-----------------------------------------------------------------------------------------------------*/
bool CaledonEngine::SceneSerializer::SaveToFile(Scene& scene, const std::filesystem::path& path)
{
	std::string text;
	if (!SaveToString(scene, text))
		return false;

	std::filesystem::path temporaryPath = path;
	temporaryPath += ".tmp";

	{
		std::ofstream file{ temporaryPath, std::ios::binary | std::ios::trunc };
		if (!file)
		{
			Warn("Could not open '" + temporaryPath.string() + "' for writing");
			return false;
		}
		file << text << '\n';
		if (!file)
		{
			Warn("Could not write '" + temporaryPath.string() + "'");
			return false;
		}
	}

	std::error_code error;
	std::filesystem::rename(temporaryPath, path, error);
	if (error)
	{
		Warn("Could not replace '" + path.string() + "': " + error.message());
		std::filesystem::remove(temporaryPath, error);
		return false;
	}

	scene.SetFilePath(path.string());
	scene.MarkClean();
	return true;
}

/*------------------------------------------------------------------------------------------------------
| --- LoadFromString: Builds a Scene from JSON text. Each GameObject is created, given its         --- |
| ---                 components, then attached to its parent once every GameObject exists, so the --- |
| ---                 file's order doesn't matter. Returns nullptr only if the text isn't a scene  --- |
------------------------------------------------------------------------------------------------------*/
std::unique_ptr<CaledonEngine::Scene> CaledonEngine::SceneSerializer::LoadFromString(std::string_view text)
{
	m_warnings.clear();

	Json root;
	try
	{
		root = Json::parse(text.begin(), text.end());
	}
	catch (const Json::parse_error& error)
	{
		Warn(std::string{ "Not valid JSON: " } + error.what());
		return nullptr;
	}

	if (!root.is_object() || !root.contains("formatVersion") || !root["formatVersion"].is_number_integer())
	{
		Warn("Not a scene file (no formatVersion)");
		return nullptr;
	}

	const int formatVersion = root["formatVersion"].get<int>();
	if (formatVersion < 1 || formatVersion > kFormatVersion)
	{
		Warn("Scene file version " + std::to_string(formatVersion) + " is not supported (this build reads up to " + std::to_string(kFormatVersion) + ")");
		return nullptr;
	}

	auto pScene = std::make_unique<Scene>();
	if (root.contains("name") && root["name"].is_string())
	{
		pScene->SetName(root["name"].get<std::string>());
	}

	if (root.contains("physics") && root["physics"].is_object() && root["physics"].contains("gravity"))
	{
		const Json& gravity = root["physics"]["gravity"];
		if (gravity.is_array() && gravity.size() == 2 && gravity[0].is_number() && gravity[1].is_number())
		{
			pScene->SetGravityOverride(Vector2f{ gravity[0].get<float>(), gravity[1].get<float>() });
		}
		else
		{
			Warn("physics.gravity must be [x, y]; using the project's gravity");
		}
	}

	if (!root.contains("gameObjects") || !root["gameObjects"].is_array())
	{
		Warn("No gameObjects list; the scene is empty");
		return pScene;
	}

	struct LoadedObject
	{
		std::unique_ptr<GameObject> pGameObject;							// Owned here until it joins the hierarchy
		std::uint64_t parentId = 0;											// The parent the file asked for (0 = root)
		GameObject* pParent = nullptr;										// The parent it gets
	};

	std::vector<LoadedObject> loaded;
	std::unordered_map<std::uint64_t, GameObject*> byId;					// The first GameObject with each ID

	// 1. Create every GameObject and its components
	for (const Json& entry : root["gameObjects"])
	{
		if (!entry.is_object())
		{
			Warn("A gameObjects entry is not an object; skipped");
			continue;
		}

		LoadedObject object;
		object.pGameObject = std::make_unique<GameObject>();
		GameObject& gameObject = *object.pGameObject;

		if (entry.contains("name") && entry["name"].is_string())	gameObject.SetName(entry["name"].get<std::string>());
		if (entry.contains("tag") && entry["tag"].is_string())		gameObject.SetTag(entry["tag"].get<std::string>());
		if (entry.contains("layer") && entry["layer"].is_number_integer())	gameObject.SetLayer(entry["layer"].get<int>());
		if (entry.contains("active") && entry["active"].is_boolean())	gameObject.SetActive(entry["active"].get<bool>());

		const std::string label = "'" + gameObject.GetName() + "'";

		// The ID: kept if it is valid and unused; otherwise the generated one stays and the change is reported
		const std::uint64_t fileId = entry.contains("id") ? IdFromJson(entry["id"]) : 0;
		if (fileId == 0)
		{
			Warn(label + ": missing or invalid id; given " + IdToString(gameObject.GetID()));
		}
		else if (byId.count(fileId) > 0)
		{
			Warn(label + ": duplicate id " + IdToString(fileId) + "; given " + IdToString(gameObject.GetID()) + " (children naming that id stay with the first one)");
		}
		else
		{
			gameObject.SetID(fileId);
			byId.emplace(fileId, &gameObject);
		}

		object.parentId = entry.contains("parentId") ? IdFromJson(entry["parentId"]) : 0;
		if (entry.contains("parentId") && object.parentId == 0)
		{
			Warn(label + ": invalid parentId; placed at the scene root");
		}

		if (entry.contains("components") && entry["components"].is_array())
		{
			for (const Json& componentEntry : entry["components"])
			{
				if (!componentEntry.is_object() || !componentEntry.contains("type") || !componentEntry["type"].is_string())
				{
					Warn(label + ": a component has no type; skipped");
					continue;
				}

				const std::string typeName = componentEntry["type"].get<std::string>();
				const ComponentTypeDescriptor* pDescriptor = m_registry.GetDescriptor(typeName);

				// The Transform comes with the GameObject; anything else is created from the registry
				Component* pComponent = nullptr;
				if (typeName == "Transform")
				{
					pComponent = &gameObject.GetTransform();
				}
				else if (!pDescriptor || !pDescriptor->CanBeAdded())
				{
					Warn(label + ": " + typeName + " is not a registered component type; kept as a MissingComponent so saving doesn't lose it");
					gameObject.AddComponent(std::make_unique<MissingComponent>(typeName, componentEntry.dump()));
					continue;
				}
				else
				{
					if (!pDescriptor->allowMultiple)
					{
						const bool isAlreadyThere = std::any_of(gameObject.GetAllComponents().begin(), gameObject.GetAllComponents().end(),
							[&typeName](const std::unique_ptr<Component>& p) { return p && p->GetTypeName() == typeName; });
						if (isAlreadyThere)
						{
							Warn(label + ": a second " + typeName + " is not allowed; skipped");
							continue;
						}
					}

					std::unique_ptr<Component> pCreated = m_registry.Create(typeName);
					pComponent = pCreated.get();
					gameObject.AddComponent(std::move(pCreated));					// Added first, so setters can reach their GameObject
				}

				if (componentEntry.contains("active") && componentEntry["active"].is_boolean())
				{
					pComponent->SetActive(componentEntry["active"].get<bool>());
				}

				if (!componentEntry.contains("properties") || !componentEntry["properties"].is_object() || !pDescriptor)
					continue;

				const Json& properties = componentEntry["properties"];

				// In the descriptor's order, so dependent setters see the values they expect
				for (const PropertyDescriptor& property : pDescriptor->properties)
				{
					if (!property.IsSaved() || !properties.contains(property.name))
						continue;

					const Json& value = properties[property.name];
					std::string reason;
					const std::optional<PropertyValue> parsed = ValueFromJson(property, value, reason);
					if (!parsed)
					{
						Warn(label + ": " + typeName + "." + property.name + " = " + value.dump() + " was rejected (" + reason + ")");
						continue;
					}

					if (!property.Set(*pComponent, *parsed))
					{
						Warn(label + ": " + typeName + "." + property.name + " = " + value.dump() + " was rejected by the component");
					}
				}

				for (const auto& [key, value] : properties.items())
				{
					if (pDescriptor->FindProperty(key) == nullptr)
					{
						Warn(label + ": " + typeName + " has no property '" + key + "'; ignored");
					}
				}
			}
		}

		loaded.push_back(std::move(object));
	}

	// 2. Resolve parents: unknown parents go to the root, and so does anything that would form a cycle
	for (LoadedObject& object : loaded)
	{
		if (object.parentId == 0)
			continue;

		auto it = byId.find(object.parentId);
		if (it == byId.end())
		{
			Warn("'" + object.pGameObject->GetName() + "': parent " + IdToString(object.parentId) + " not found; placed at the scene root");
			continue;
		}
		object.pParent = it->second;
	}

	std::unordered_map<const GameObject*, LoadedObject*> byObject;
	for (LoadedObject& object : loaded)
	{
		byObject.emplace(object.pGameObject.get(), &object);
	}

	for (LoadedObject& object : loaded)
	{
		std::unordered_set<const GameObject*> seen{ object.pGameObject.get() };
		for (GameObject* pAncestor = object.pParent; pAncestor != nullptr; pAncestor = byObject[pAncestor]->pParent)
		{
			if (!seen.insert(pAncestor).second)
			{
				Warn("'" + object.pGameObject->GetName() + "': its parents loop back to it; placed at the scene root");
				object.pParent = nullptr;
				break;
			}
		}
	}

	// 3. Build the hierarchy in file order (children keep their order under each parent)
	std::vector<std::unique_ptr<GameObject>> roots;
	for (LoadedObject& object : loaded)
	{
		if (object.pParent != nullptr)
		{
			object.pParent->AddChild(std::move(object.pGameObject));
		}
		else
		{
			roots.push_back(std::move(object.pGameObject));
		}
	}

	for (std::unique_ptr<GameObject>& pRoot : roots)
	{
		pScene->AddGameObject(std::move(pRoot));
	}

	return pScene;
}

/*----------------------------------------------------------------------------------------------------
| --- LoadFromFile: Builds a Scene from a file and records its path; nullptr if it can't be read --- |
----------------------------------------------------------------------------------------------------*/
std::unique_ptr<CaledonEngine::Scene> CaledonEngine::SceneSerializer::LoadFromFile(const std::filesystem::path& path)
{
	std::ifstream file{ path, std::ios::binary };
	if (!file)
	{
		m_warnings.clear();
		Warn("Could not open '" + path.string() + "'");
		return nullptr;
	}

	std::stringstream buffer;
	buffer << file.rdbuf();

	std::unique_ptr<Scene> pScene = LoadFromString(buffer.str());
	if (pScene)
	{
		pScene->SetFilePath(path.string());
		pScene->MarkClean();
	}
	return pScene;
}

/*----------------------------------------------------------------------
| --- GetWarnings: Returns the warnings from the last save or load --- |
----------------------------------------------------------------------*/
const std::vector<std::string>& CaledonEngine::SceneSerializer::GetWarnings() const noexcept
{
	return m_warnings;
}

/*------------------------------------
| --- Private Method Definitions --- |
------------------------------------*/
/*---------------------------------------------
| --- Warn: Records a warning and logs it --- |
---------------------------------------------*/
void CaledonEngine::SceneSerializer::Warn(std::string message)
{
	if (m_pLogging)
	{
		m_pLogging->Log(LogLevel::Warning, kCategory, message);
	}
	m_warnings.push_back(std::move(message));
}
