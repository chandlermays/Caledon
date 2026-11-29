/*------------------------------
| File: SceneSerializer.cpp
| Author: Chandler Mays
------------------------------*/
#include "SceneSerializer.h"

#include "Systems/Assets/AssetPath.h"
#include "Systems/Engine/LoggingSubsystem.h"
#include "Systems/Module/ComponentRegistry.h"
#include "Systems/Reflection/ComponentTypeDescriptor.h"
#include "Systems/Scene/Component.h"
#include "Systems/Scene/GameObject.h"
#include "Systems/Scene/MissingComponent.h"
#include "Systems/Scene/Scene.h"
#include "Systems/Scene/Transform.h"
#include "Systems/Serialization/JsonFile.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <optional>
#include <system_error>
#include <unordered_map>
#include <unordered_set>

namespace
{
	using namespace CaledonEngine;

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
		case PropertyType::AssetPath:	return std::get<std::string>(value);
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

		case PropertyType::AssetPath:
			if (value.is_string())
				return PropertyValue{ value.get<std::string>() };
			outReason = "expected a project path such as \"Assets/Ball.png\"";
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

	/*---------------------------------------------------------------------------------------------
	| --- SerializerIO: What the helpers below need from the SceneSerializer (kept out of its --- |
	| ---               header, so the header doesn't need the JSON library)                  --- |
	---------------------------------------------------------------------------------------------*/
	struct SerializerIO
	{
		const ComponentRegistry& registry;										// The descriptors for each Component type
		const std::filesystem::path& assetRoot;									// Where AssetPaths are checked (empty = not checked)
		std::function<void(std::string)> warn;									// Records a warning
	};

	/*----------------------------------------------------------------------------------------------
	| --- ComponentToJson: Writes one Component (a MissingComponent exactly as it was read); a --- |
	| ---                  null result means it couldn't be written (an unregistered type)     --- |
	----------------------------------------------------------------------------------------------*/
	Json ComponentToJson(const SerializerIO& io, const Component& component, const std::string& ownerName)
	{
		if (const auto* pMissing = dynamic_cast<const MissingComponent*>(&component))
			return Json::parse(pMissing->GetSerializedData());

		const ComponentTypeDescriptor* pDescriptor = io.registry.GetDescriptor(component.GetTypeName());
		if (!pDescriptor)
		{
			io.warn("'" + ownerName + "': " + component.GetTypeName() + " is not registered, so it was not saved");
			return Json{};
		}

		Json entry = Json::object();
		entry["type"] = pDescriptor->name;
		entry["active"] = component.IsActive();
		entry["properties"] = PropertiesToJson(*pDescriptor, component);
		return entry;
	}

	/*--------------------------------------------------------------------------------------------------------
	| --- GameObjectsToJson: Writes the GameObjects under each root, depth-first, so every parent is     --- |
	| ---                    written before its children and siblings keep their order. The roots'       --- |
	| ---                    own parents aren't written (a scene's roots have none; a snapshot's         --- |
	| ---                    roots are placed by whoever loads it). Pending-destroy objects are left out --- |
	--------------------------------------------------------------------------------------------------------*/
	Json GameObjectsToJson(const SerializerIO& io, const std::vector<const GameObject*>& roots)
	{
		Json gameObjects = Json::array();

		std::vector<const GameObject*> stack{ roots.rbegin(), roots.rend() };
		std::unordered_set<const GameObject*> rootSet{ roots.begin(), roots.end() };

		while (!stack.empty())
		{
			const GameObject* pObject = stack.back();
			stack.pop_back();

			if (pObject == nullptr || pObject->IsPendingDestroy())
				continue;

			Json entry = Json::object();
			entry["id"] = IdToString(pObject->GetID());
			if (pObject->GetParent() != nullptr && rootSet.count(pObject) == 0)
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

				Json component = ComponentToJson(io, *pComponent, pObject->GetName());
				if (!component.is_null())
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
		return gameObjects;
	}

	/*---------------------------------------------------------------------------------------------------
	| --- ReadComponent: Adds one Component from its JSON entry to a GameObject (at a place in its  --- |
	| ---                list; -1 = last) and applies its properties in the descriptor's order. An  --- |
	| ---                unknown type becomes a MissingComponent; the Transform entry fills the one --- |
	| ---                every GameObject already has. Returns the Component (nullptr if skipped)   --- |
	---------------------------------------------------------------------------------------------------*/
	Component* ReadComponent(const SerializerIO& io, GameObject& gameObject, const Json& componentEntry, const std::string& label, int index)
	{
		if (!componentEntry.is_object() || !componentEntry.contains("type") || !componentEntry["type"].is_string())
		{
			io.warn(label + ": a component has no type; skipped");
			return nullptr;
		}

		const std::string typeName = componentEntry["type"].get<std::string>();
		const ComponentTypeDescriptor* pDescriptor = io.registry.GetDescriptor(typeName);

		// The Transform comes with the GameObject; anything else is created from the registry
		Component* pComponent = nullptr;
		if (typeName == "Transform")
		{
			pComponent = &gameObject.GetTransform();
		}
		else if (!pDescriptor || !pDescriptor->CanBeAdded())
		{
			io.warn(label + ": " + typeName + " is not a registered component type; kept as a MissingComponent so saving doesn't lose it");
			auto pMissing = std::make_unique<MissingComponent>(typeName, componentEntry.dump());
			Component* pRaw = pMissing.get();
			gameObject.AddComponent(std::move(pMissing), index);
			return pRaw;
		}
		else
		{
			if (!pDescriptor->allowMultiple)
			{
				const bool isAlreadyThere = std::any_of(gameObject.GetAllComponents().begin(), gameObject.GetAllComponents().end(),
					[&typeName](const std::unique_ptr<Component>& p) { return p && !p->IsPendingDestroy() && p->GetTypeName() == typeName; });
				if (isAlreadyThere)
				{
					io.warn(label + ": a second " + typeName + " is not allowed; skipped");
					return nullptr;
				}
			}

			std::unique_ptr<Component> pCreated = io.registry.Create(typeName);
			pComponent = pCreated.get();
			gameObject.AddComponent(std::move(pCreated), index);				// Added first, so setters can reach their GameObject
		}

		if (componentEntry.contains("active") && componentEntry["active"].is_boolean())
		{
			pComponent->SetActive(componentEntry["active"].get<bool>());
		}

		if (!componentEntry.contains("properties") || !componentEntry["properties"].is_object() || !pDescriptor)
			return pComponent;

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
				io.warn(label + ": " + typeName + "." + property.name + " = " + value.dump() + " was rejected (" + reason + ")");
				continue;
			}

			if (!property.Set(*pComponent, *parsed))
			{
				io.warn(label + ": " + typeName + "." + property.name + " = " + value.dump() + " was rejected by the component");
				continue;
			}

			// A missing file keeps its path, so the reference reconnects when the file comes back
			if (property.type == PropertyType::AssetPath && !io.assetRoot.empty())
			{
				const AssetPath assetPath{ std::get<std::string>(*parsed) };
				std::error_code error;
				if (!assetPath.IsEmpty() && !std::filesystem::exists(io.assetRoot / JsonFile::PathFromText(assetPath.GetString()), error))
				{
					io.warn(label + ": " + typeName + "." + property.name + " refers to '" + assetPath.GetString() + "', which was not found (the path is kept)");
				}
			}
		}

		for (const auto& [key, value] : properties.items())
		{
			if (pDescriptor->FindProperty(key) == nullptr)
			{
				io.warn(label + ": " + typeName + " has no property '" + key + "'; ignored");
			}
		}
		return pComponent;
	}

	/*----------------------------------------------------------------------------------------------------
	| --- ReadGameObjects: Builds GameObjects from a "gameObjects" list and returns the roots, with  --- |
	| ---                  their children already attached in file order. Each GameObject is made    --- |
	| ---                  first, then attached to its parent once every one exists, so the file's   --- |
	| ---                  order doesn't matter. Unknown parents and parent loops go to the roots.   --- |
	| ---                                                                                            --- |
	| ---                  keepIds keeps each valid, unused ID (a missing, duplicate, or one already --- |
	| ---                  in pExisting gets a fresh one, with a warning); without it every object   --- |
	| ---                  gets a fresh ID (Duplicate), while parent links still follow the file     --- |
	----------------------------------------------------------------------------------------------------*/
	std::vector<std::unique_ptr<GameObject>> ReadGameObjects(const SerializerIO& io, const Json& list, bool keepIds, const Scene* pExisting)
	{
		struct LoadedObject
		{
			std::unique_ptr<GameObject> pGameObject;							// Owned here until it joins the hierarchy
			std::uint64_t parentId = 0;											// The parent the file asked for (0 = root)
			GameObject* pParent = nullptr;										// The parent it gets
		};

		std::vector<LoadedObject> loaded;
		std::unordered_map<std::uint64_t, GameObject*> byFileId;				// The first GameObject with each file ID

		// 1. Create every GameObject and its components
		for (const Json& entry : list)
		{
			if (!entry.is_object())
			{
				io.warn("A gameObjects entry is not an object; skipped");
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

			const std::uint64_t fileId = entry.contains("id") ? IdFromJson(entry["id"]) : 0;
			if (fileId == 0)
			{
				io.warn(label + ": missing or invalid id; given " + IdToString(gameObject.GetID()));
			}
			else if (byFileId.count(fileId) > 0)
			{
				io.warn(label + ": duplicate id " + IdToString(fileId) + "; given " + IdToString(gameObject.GetID()) + " (children naming that id stay with the first one)");
			}
			else
			{
				byFileId.emplace(fileId, &gameObject);
				if (keepIds)
				{
					if (pExisting != nullptr && pExisting->FindGameObject(fileId) != nullptr)
						io.warn(label + ": id " + IdToString(fileId) + " is already in the scene; given " + IdToString(gameObject.GetID()));
					else
						gameObject.SetID(fileId);
				}
			}

			object.parentId = entry.contains("parentId") ? IdFromJson(entry["parentId"]) : 0;
			if (entry.contains("parentId") && object.parentId == 0)
			{
				io.warn(label + ": invalid parentId; placed at the root");
			}

			if (entry.contains("components") && entry["components"].is_array())
			{
				for (const Json& componentEntry : entry["components"])
				{
					ReadComponent(io, gameObject, componentEntry, label, -1);
				}
			}

			loaded.push_back(std::move(object));
		}

		// 2. Resolve parents: unknown parents go to the root, and so does anything that would form a cycle
		for (LoadedObject& object : loaded)
		{
			if (object.parentId == 0)
				continue;

			auto it = byFileId.find(object.parentId);
			if (it == byFileId.end())
			{
				io.warn("'" + object.pGameObject->GetName() + "': parent " + IdToString(object.parentId) + " not found; placed at the root");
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
					io.warn("'" + object.pGameObject->GetName() + "': its parents loop back to it; placed at the root");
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
				object.pParent->AddChild(std::move(object.pGameObject));
			else
				roots.push_back(std::move(object.pGameObject));
		}
		return roots;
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
	, m_assetRoot{}
	, m_warnings{}
{
}

/*--------------------------------------------------------------------------------------------------
| --- SetAssetRoot: Sets the project root AssetPaths are checked against when loading (empty = --- |
| ---               not checked), so a reference to a missing file is reported                 --- |
--------------------------------------------------------------------------------------------------*/
void CaledonEngine::SceneSerializer::SetAssetRoot(const std::filesystem::path& projectRoot)
{
	m_assetRoot = projectRoot;
}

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

	std::vector<const GameObject*> roots;
	for (const auto& pRoot : scene.GetGameObjects())
	{
		roots.push_back(pRoot.get());
	}

	const SerializerIO io{ m_registry, m_assetRoot, [this](std::string message) { Warn(std::move(message)); } };
	Json gameObjects = GameObjectsToJson(io, roots);
	root["gameObjects"] = std::move(gameObjects);
	outText = JsonFile::Write(root);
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

	std::string error;
	if (!JsonFile::WriteTextAtomically(path, text, error))
	{
		Warn(error);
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

	const SerializerIO io{ m_registry, m_assetRoot, [this](std::string message) { Warn(std::move(message)); } };
	for (std::unique_ptr<GameObject>& pRoot : ReadGameObjects(io, root["gameObjects"], true, nullptr))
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
	std::string text;
	std::string error;
	if (!JsonFile::ReadText(path, text, error))
	{
		m_warnings.clear();
		Warn(error);
		return nullptr;
	}

	// The file's name is the Scene's name, so renaming the file in the Project panel renames the Scene;
	// the "name" key only names Scenes that never had a file (Play/Stop snapshots)
	std::unique_ptr<Scene> pScene = LoadFromString(text);
	if (pScene)
	{
		pScene->SetName(path.stem().string());
		pScene->SetFilePath(path.string());
		pScene->MarkClean();
	}
	return pScene;
}

/*-----------------------------------------------------------------------------------------------
| --- SaveGameObjectsToString: Writes some GameObjects and everything under them (an Editor --- |
| ---                          snapshot for undo, duplicate or copy). The roots are written --- |
| ---                          without parents; LoadGameObjectsFromString places them       --- |
-----------------------------------------------------------------------------------------------*/
bool CaledonEngine::SceneSerializer::SaveGameObjectsToString(const std::vector<const GameObject*>& roots, std::string& outText)
{
	m_warnings.clear();

	const SerializerIO io{ m_registry, m_assetRoot, [this](std::string message) { Warn(std::move(message)); } };
	Json root = Json::object();
	root["formatVersion"] = kFormatVersion;
	root["gameObjects"] = GameObjectsToJson(io, roots);

	outText = JsonFile::Write(root);
	return true;
}

/*-----------------------------------------------------------------------------------------------------
| --- LoadGameObjectsFromString: Builds the GameObjects of a snapshot into a Scene, under pParent --- |
| ---                            (nullptr = the roots) from siblingIndex on (-1 = at the end),    --- |
| ---                            and returns the new roots in order. keepIds restores the saved   --- |
| ---                            IDs (undoing a delete); otherwise every object gets a fresh one  --- |
| ---                            (Duplicate). The Scene initializes them if it is loaded          --- |
-----------------------------------------------------------------------------------------------------*/
std::vector<CaledonEngine::GameObject*> CaledonEngine::SceneSerializer::LoadGameObjectsFromString(std::string_view text, Scene& scene, GameObject* pParent, int siblingIndex, bool keepIds)
{
	m_warnings.clear();

	const Json root = Json::parse(text.begin(), text.end(), nullptr, false);
	if (!root.is_object() || !root.contains("gameObjects") || !root["gameObjects"].is_array())
	{
		Warn("Not a GameObject snapshot");
		return {};
	}

	const SerializerIO io{ m_registry, m_assetRoot, [this](std::string message) { Warn(std::move(message)); } };
	std::vector<GameObject*> added;
	int index = siblingIndex;
	for (std::unique_ptr<GameObject>& pRoot : ReadGameObjects(io, root["gameObjects"], keepIds, &scene))
	{
		GameObject* pAdded = scene.AddGameObject(std::move(pRoot), pParent);
		if (!pAdded)
			continue;

		if (index >= 0)
		{
			pAdded->SetSiblingIndex(index);
			++index;
		}
		added.push_back(pAdded);
	}
	return added;
}

/*----------------------------------------------------------------------------------------------
| --- SaveComponentToString: Writes one Component (for undoing Remove Component); false if --- |
| ---                        its type isn't registered                                     --- |
----------------------------------------------------------------------------------------------*/
bool CaledonEngine::SceneSerializer::SaveComponentToString(const Component& component, std::string& outText)
{
	m_warnings.clear();

	const SerializerIO io{ m_registry, m_assetRoot, [this](std::string message) { Warn(std::move(message)); } };
	const GameObject* pOwner = component.GetOwner();
	const Json entry = ComponentToJson(io, component, pOwner ? pOwner->GetName() : std::string{});
	if (entry.is_null())
		return false;

	outText = entry.dump();
	return true;
}

/*-----------------------------------------------------------------------------------------------------
| --- LoadComponentFromString: Adds a Component written by SaveComponentToString to a GameObject, --- |
| ---                          at a place in its list (-1 = last); nullptr if it can't be added   --- |
-----------------------------------------------------------------------------------------------------*/
CaledonEngine::Component* CaledonEngine::SceneSerializer::LoadComponentFromString(std::string_view text, GameObject& gameObject, int index)
{
	m_warnings.clear();

	const Json entry = Json::parse(text.begin(), text.end(), nullptr, false);
	if (entry.is_discarded())
	{
		Warn("Not a component snapshot");
		return nullptr;
	}

	const SerializerIO io{ m_registry, m_assetRoot, [this](std::string message) { Warn(std::move(message)); } };
	return ReadComponent(io, gameObject, entry, "'" + gameObject.GetName() + "'", index);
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