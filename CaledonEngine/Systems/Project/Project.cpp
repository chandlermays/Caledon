/*------------------------------
| File: Project.cpp
| Author: Chandler Mays
------------------------------*/
#include "Project.h"

#include "Systems/Engine/EngineVersion.h"
#include "Systems/Rendering/Camera/Camera2D.h"
#include "Systems/Scene/SceneSerializer.h"
#include "Systems/Serialization/JsonFile.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <optional>
#include <random>
#include <system_error>

namespace
{
	using namespace CaledonEngine;

	/*-----------------------------------------------------------------------------------
	| --- Physics fields: Every Physics2DSettings value of a plain type, by its key --- |
	-----------------------------------------------------------------------------------*/
	struct FloatField { const char* key; float Physics2DSettings::* member; };
	struct IntField { const char* key; int Physics2DSettings::* member; };
	struct BoolField { const char* key; bool Physics2DSettings::* member; };

	constexpr std::array kFloatFields
	{
		FloatField{ "angularSleepTolerance", &Physics2DSettings::angularSleepTolerance },
		FloatField{ "baumgarteScale", &Physics2DSettings::baumgarteScale },
		FloatField{ "baumgarteTOIScale", &Physics2DSettings::baumgarteTOIScale },
		FloatField{ "bounceThreshold", &Physics2DSettings::bounceThreshold },
		FloatField{ "contactThreshold", &Physics2DSettings::contactThreshold },
		FloatField{ "defaultContactThreshold", &Physics2DSettings::defaultContactThreshold },
		FloatField{ "linearSleepTolerance", &Physics2DSettings::linearSleepTolerance },
		FloatField{ "maxAngularCorrection", &Physics2DSettings::maxAngularCorrection },
		FloatField{ "maxLinearCorrection", &Physics2DSettings::maxLinearCorrection },
		FloatField{ "maxRotationSpeed", &Physics2DSettings::maxRotationSpeed },
		FloatField{ "maxTranslationSpeed", &Physics2DSettings::maxTranslationSpeed },
		FloatField{ "minSubStepFPS", &Physics2DSettings::minSubStepFPS },
		FloatField{ "timeToSleep", &Physics2DSettings::timeToSleep },
	};

	constexpr std::array kIntFields
	{
		IntField{ "maxPolygonShapeVertices", &Physics2DSettings::maxPolygonShapeVertices },
		IntField{ "maxSubStepCount", &Physics2DSettings::maxSubStepCount },
		IntField{ "positionIterations", &Physics2DSettings::positionIterations },
		IntField{ "velocityIterations", &Physics2DSettings::velocityIterations },
	};

	constexpr std::array kBoolFields
	{
		BoolField{ "callbacksOnDisable", &Physics2DSettings::callbacksOnDisable },
		BoolField{ "queriesHitTriggers", &Physics2DSettings::queriesHitTriggers },
		BoolField{ "queriesStartInColliders", &Physics2DSettings::queriesStartInColliders },
		BoolField{ "reuseCollisionCallbacks", &Physics2DSettings::reuseCollisionCallbacks },
		BoolField{ "useSubStepContacts", &Physics2DSettings::useSubStepContacts },
		BoolField{ "useSubStepping", &Physics2DSettings::useSubStepping },
	};

	constexpr std::array<const char*, 3> kSimulationModeNames{ "FixedUpdate", "Update", "Script" };

	/*------------------------------------------------------------
	| --- PhysicsToJson: Writes every physics setting by key --- |
	------------------------------------------------------------*/
	Json PhysicsToJson(const Physics2DSettings& settings)
	{
		Json physics = Json::object();
		physics["gravity"] = Json::array({ settings.gravity.x, settings.gravity.y });
		physics["simulationMode"] = kSimulationModeNames[static_cast<std::size_t>(settings.simulationMode)];
		physics["simulationLayers"] = static_cast<int>(settings.simulationLayers);

		for (const FloatField& field : kFloatFields)	physics[field.key] = settings.*field.member;
		for (const IntField& field : kIntFields)		physics[field.key] = settings.*field.member;
		for (const BoolField& field : kBoolFields)		physics[field.key] = settings.*field.member;

		Json matrix = Json::array();
		for (int mask : settings.layerCollisionMatrix)
		{
			matrix.push_back(mask);
		}
		physics["layerCollisionMatrix"] = std::move(matrix);
		return physics;
	}

	/*----------------------------------------------------------------------------------------------------
	| --- PhysicsFromJson: Reads the physics settings; a missing key keeps its default, a bad one is --- |
	| ---                  skipped with a warning                                                    --- |
	----------------------------------------------------------------------------------------------------*/
	Physics2DSettings PhysicsFromJson(const Json& physics, std::vector<std::string>& warnings)
	{
		Physics2DSettings settings{};
		if (!physics.is_object())
		{
			warnings.push_back("\"physics\" is not an object, so the default physics settings are used");
			return settings;
		}

		const auto bad = [&warnings](const std::string& key, const char* expected)
			{
				warnings.push_back("physics." + key + ": expected " + expected + ", so its default is used");
			};

		for (const auto& [key, value] : physics.items())
		{
			if (key == "gravity")
			{
				if (value.is_array() && value.size() == 2 && value[0].is_number() && value[1].is_number())
					settings.gravity = { value[0].get<float>(), value[1].get<float>() };
				else
					bad(key, "[x, y]");
				continue;
			}
			if (key == "simulationMode")
			{
				const auto it = value.is_string()
					? std::find(kSimulationModeNames.begin(), kSimulationModeNames.end(), value.get<std::string>())
					: kSimulationModeNames.end();
				if (it != kSimulationModeNames.end())
					settings.simulationMode = static_cast<SimulationMode2D>(it - kSimulationModeNames.begin());
				else
					bad(key, "FixedUpdate, Update or Script");
				continue;
			}
			if (key == "simulationLayers")
			{
				if (value.is_number_integer())
					settings.simulationLayers = LayerMask{ value.get<int>() };
				else
					bad(key, "a layer mask");
				continue;
			}
			if (key == "layerCollisionMatrix")
			{
				const bool isValid = value.is_array() && value.size() == settings.layerCollisionMatrix.size()
					&& std::all_of(value.begin(), value.end(), [](const Json& mask) { return mask.is_number_integer(); });
				if (isValid)
				{
					for (std::size_t i = 0; i < settings.layerCollisionMatrix.size(); ++i)
						settings.layerCollisionMatrix[i] = value[i].get<int>();
				}
				else
				{
					bad(key, std::to_string(settings.layerCollisionMatrix.size()).append(" layer masks").c_str());
				}
				continue;
			}

			const auto floatIt = std::find_if(kFloatFields.begin(), kFloatFields.end(), [&key](const FloatField& field) { return key == field.key; });
			if (floatIt != kFloatFields.end())
			{
				if (value.is_number())
					settings.*floatIt->member = value.get<float>();
				else
					bad(key, "a number");
				continue;
			}

			const auto intIt = std::find_if(kIntFields.begin(), kIntFields.end(), [&key](const IntField& field) { return key == field.key; });
			if (intIt != kIntFields.end())
			{
				if (value.is_number_integer())
					settings.*intIt->member = value.get<int>();
				else
					bad(key, "a whole number");
				continue;
			}

			const auto boolIt = std::find_if(kBoolFields.begin(), kBoolFields.end(), [&key](const BoolField& field) { return key == field.key; });
			if (boolIt != kBoolFields.end())
			{
				if (value.is_boolean())
					settings.*boolIt->member = value.get<bool>();
				else
					bad(key, "true or false");
				continue;
			}

			warnings.push_back("physics." + key + " is not a physics setting, so it was ignored");
		}
		return settings;
	}

	/*---------------------------------------------------------------------------------------------------
	| --- MainCameraToJson: The starter scene's "Main Camera" GameObject, in the scene file format  --- |
	| ---                   (SceneSerializer), with a fresh random ID and Camera2D's default values --- |
	---------------------------------------------------------------------------------------------------*/
	Json MainCameraToJson()
	{
		std::random_device seed;
		std::mt19937_64 generator{ (static_cast<std::uint64_t>(seed()) << 32) ^ seed() };
		std::uint64_t id = 0;
		while (id == 0)
		{
			id = generator();
		}

		char idText[17] = {};
		std::snprintf(idText, sizeof(idText), "%016llx", static_cast<unsigned long long>(id));

		const Color background = Camera2D::kDefaultBackgroundColor;

		Json transform = Json::object();
		transform["type"] = "Transform";
		transform["active"] = true;
		transform["properties"] = Json{ { "Position", Json::array({ 0.0f, 0.0f }) }, { "Rotation", 0.0f }, { "Scale", Json::array({ 1.0f, 1.0f }) } };

		Json camera = Json::object();
		camera["type"] = "Camera2D";
		camera["active"] = true;
		camera["properties"] = Json{
			{ "OrthographicSize", Camera2D::kDefaultOrthographicSize },
			{ "BackgroundColor", Json::array({ background.r, background.g, background.b, background.a }) },
			{ "IsMain", true } };

		Json gameObject = Json::object();
		gameObject["id"] = std::string{ idText };
		gameObject["name"] = std::string{ Camera2D::kMainCameraName };
		gameObject["tag"] = std::string{ Camera2D::kMainCameraTag };
		gameObject["layer"] = 0;
		gameObject["active"] = true;
		gameObject["components"] = Json::array({ transform, camera });
		return gameObject;
	}

	/*------------------------------------------------------------------------------
	| --- WriteNewFile: Writes a file that must not exist yet (used by Create) --- |
	------------------------------------------------------------------------------*/
	bool WriteNewFile(const std::filesystem::path& path, const std::string& text, std::string& outError)
	{
		std::ofstream file{ path, std::ios::binary | std::ios::trunc };
		file << text;
		if (!file)
		{
			outError = "Could not write '" + path.string() + "'";
			return false;
		}
		return true;
	}
}

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*-----------------------------------------------------------------------------------------------
| --- IsValidName: Checks that a name can be used as a folder and file name on every system --- |
-----------------------------------------------------------------------------------------------*/
bool CaledonEngine::Project::IsValidName(std::string_view name)
{
	if (name.empty() || name.size() > 64)
		return false;

	// Windows doesn't allow these characters in a file name, or a name ending in a dot or a space
	constexpr std::string_view kForbidden = "<>:\"/\\|?*";
	for (const char c : name)
	{
		if (static_cast<unsigned char>(c) < 32 || kForbidden.find(c) != std::string_view::npos)
			return false;
	}
	return name.back() != '.' && name.back() != ' ' && name.front() != ' ';
}

/*------------------------------------------------------------------------------------------------------
| --- Create: Makes <parentFolder>/<name>/ with the manifest, Assets/Scenes/Main.scene (scenes[0]) --- |
| ---         and a .gitignore. Fails without touching anything if the folder already has files    --- |
------------------------------------------------------------------------------------------------------*/
bool CaledonEngine::Project::Create(const std::filesystem::path& parentFolder, const std::string& name, Project& outProject, std::string& outError)
{
	if (!IsValidName(name))
	{
		outError = "'" + name + "' can't be used as a project name (it is empty, too long, or has one of < > : \" / \\ | ? *)";
		return false;
	}

	std::error_code error;
	if (parentFolder.empty() || !std::filesystem::is_directory(parentFolder, error))
	{
		outError = "The location '" + parentFolder.string() + "' is not a folder";
		return false;
	}

	const std::filesystem::path root = std::filesystem::absolute(parentFolder / JsonFile::PathFromText(name), error).lexically_normal();
	if (std::filesystem::exists(root, error) && !std::filesystem::is_empty(root, error))
	{
		outError = "'" + root.string() + "' already exists and isn't empty";
		return false;
	}

	const std::filesystem::path scenesFolder = root / std::filesystem::path{ kScenesFolder };
	std::filesystem::create_directories(scenesFolder, error);
	if (error)
	{
		outError = "Could not create '" + scenesFolder.string() + "': " + error.message();
		return false;
	}

	// A starter scene with only a Main Camera, written directly so New Project doesn't need the ComponentRegistry
	Json scene = Json::object();
	scene["formatVersion"] = SceneSerializer::kFormatVersion;
	scene["name"] = std::string{ kStartupSceneName };
	scene["gameObjects"] = Json::array({ MainCameraToJson() });

	const std::string sceneFile = std::string{ kStartupSceneName } + ".scene";
	if (!WriteNewFile(scenesFolder / sceneFile, JsonFile::Write(scene) + "\n", outError))
		return false;

	const std::string gitignore =
		"# Generated by the Caledon Editor\n"
		"Binaries/\n"
		"Library/\n"
		"Build/\n"
		"*.tmp\n";
	if (!WriteNewFile(root / ".gitignore", gitignore, outError))
		return false;

	Project project;
	project.m_manifestPath = root / JsonFile::PathFromText(name + std::string{ kExtension });
	project.m_name = name;
	project.m_engineVersion = std::string{ kEngineVersion };
	project.m_scenes.push_back(AssetPath{ kScenesFolder } / sceneFile);

	if (!project.Save())
	{
		outError = project.m_warnings.empty() ? "Could not write the project file" : project.m_warnings.back();
		return false;
	}

	outProject = std::move(project);
	return true;
}

/*--------------------------------------------------------------------------------------------------
| --- Load: Reads a manifest. Returns false only if the file can't be read or isn't a project; --- |
| ---       anything else wrong (a bad value, an unknown key) becomes a warning                --- |
--------------------------------------------------------------------------------------------------*/
bool CaledonEngine::Project::Load(const std::filesystem::path& manifestPath)
{
	*this = Project{};

	std::error_code error;
	m_manifestPath = std::filesystem::absolute(manifestPath, error).lexically_normal();

	std::string text;
	std::string readError;
	if (!JsonFile::ReadText(m_manifestPath, text, readError))
	{
		m_warnings.push_back(std::move(readError));
		return false;
	}

	Json root;
	try
	{
		root = Json::parse(text);
	}
	catch (const Json::parse_error& parseError)
	{
		m_warnings.push_back("'" + m_manifestPath.string() + "' is not valid JSON: " + parseError.what());
		return false;
	}

	if (!root.is_object() || !root.contains("formatVersion") || !root["formatVersion"].is_number_integer())
	{
		m_warnings.push_back("'" + m_manifestPath.string() + "' is not a Caledon project file");
		return false;
	}

	const int formatVersion = root["formatVersion"].get<int>();
	if (formatVersion > kFormatVersion)
	{
		m_warnings.push_back("'" + m_manifestPath.string() + "' was made by a newer engine (format " + std::to_string(formatVersion) + ")");
		return false;
	}

	// The file's name is the project's name, as with scenes; the "name" key is only a fallback
	m_name = JsonFile::PathToText(m_manifestPath.stem());

	if (root.contains("engineVersion") && root["engineVersion"].is_string())
	{
		m_engineVersion = root["engineVersion"].get<std::string>();
		if (m_engineVersion != kEngineVersion)
		{
			m_warnings.push_back("The project was last saved by engine " + m_engineVersion + " (this is " + std::string{ kEngineVersion } + ")");
		}
	}

	if (root.contains("module"))
	{
		if (root["module"].is_string())
			m_modulePath = root["module"].get<std::string>();
		else
			m_warnings.push_back("\"module\" is not a path, so no module is loaded");
	}

	if (root.contains("scenes"))
	{
		const Json& scenes = root["scenes"];
		if (scenes.is_array())
		{
			for (const Json& scene : scenes)
			{
				const AssetPath path = scene.is_string() ? AssetPath{ scene.get<std::string>() } : AssetPath{};
				if (!path.IsValid())
					m_warnings.push_back("An entry in \"scenes\" is not a path inside the project, so it was skipped");
				else if (!AddScene(path))
					m_warnings.push_back("'" + path.GetString() + "' is listed in \"scenes\" twice; the second was skipped");
			}
		}
		else
		{
			m_warnings.push_back("\"scenes\" is not a list, so the project has no scenes");
		}
	}

	if (root.contains("referenceResolution"))
	{
		const Json& resolution = root["referenceResolution"];
		const bool isValid = resolution.is_array() && resolution.size() == 2
			&& resolution[0].is_number_integer() && resolution[1].is_number_integer()
			&& SetReferenceResolution(resolution[0].get<int>(), resolution[1].get<int>());
		if (!isValid)
		{
			m_warnings.push_back("\"referenceResolution\" is not [width, height] in whole pixels of 1 or more, so " + std::to_string(kDefaultReferenceWidth) + "x" + std::to_string(kDefaultReferenceHeight) + " is used");
		}
	}

	if (root.contains("physics"))
	{
		m_physics = PhysicsFromJson(root["physics"], m_warnings);
	}

	return true;
}

/*-----------------------------------------------------------------------------------------
| --- Save: Writes the manifest back to its file (temporary file first, then renamed) --- |
-----------------------------------------------------------------------------------------*/
bool CaledonEngine::Project::Save()
{
	m_warnings.clear();
	if (m_manifestPath.empty())
	{
		m_warnings.push_back("The project has no file to save to");
		return false;
	}

	m_engineVersion = std::string{ kEngineVersion };

	Json root = Json::object();
	root["formatVersion"] = kFormatVersion;
	root["name"] = m_name;
	root["engineVersion"] = m_engineVersion;
	if (HasModule())
	{
		root["module"] = m_modulePath;
	}
	Json scenes = Json::array();
	for (const AssetPath& scene : m_scenes)
	{
		scenes.push_back(scene.GetString());
	}
	root["scenes"] = std::move(scenes);
	root["referenceResolution"] = Json::array({ m_referenceWidth, m_referenceHeight });
	root["physics"] = PhysicsToJson(m_physics);

	std::string error;
	if (!JsonFile::WriteTextAtomically(m_manifestPath, JsonFile::Write(root), error))
	{
		m_warnings.push_back(std::move(error));
		return false;
	}
	return true;
}

/*-------------------------------------------------------------------------
| --- GetManifestPath: Returns the absolute path of the .caledon file --- |
-------------------------------------------------------------------------*/
const std::filesystem::path& CaledonEngine::Project::GetManifestPath() const noexcept
{
	return m_manifestPath;
}

/*----------------------------------------------------------------------
| --- GetRootDirectory: Returns the folder that holds the manifest --- |
----------------------------------------------------------------------*/
std::filesystem::path CaledonEngine::Project::GetRootDirectory() const
{
	return m_manifestPath.parent_path();
}

/*-------------------------------------------------------------------------
| --- Resolve: Turns a path relative to the root into an absolute one --- |
-------------------------------------------------------------------------*/
std::filesystem::path CaledonEngine::Project::Resolve(std::string_view relativePath) const
{
	return (GetRootDirectory() / JsonFile::PathFromText(std::string{ relativePath })).lexically_normal();
}

/*-----------------------------------------------------------
| --- Resolve: Turns an AssetPath into an absolute path --- |
-----------------------------------------------------------*/
std::filesystem::path CaledonEngine::Project::Resolve(const AssetPath& assetPath) const
{
	return Resolve(std::string_view{ assetPath.GetString() });
}

/*-------------------------------------------------------------------------------------------------
| --- MakeAssetPath: Turns an absolute path inside the project into an AssetPath (empty if it --- |
| ---                is outside the project folder)                                           --- |
-------------------------------------------------------------------------------------------------*/
CaledonEngine::AssetPath CaledonEngine::Project::MakeAssetPath(const std::filesystem::path& absolutePath) const
{
	const AssetPath path{ JsonFile::PathToText(absolutePath.lexically_normal().lexically_relative(GetRootDirectory())) };
	return path.IsValid() ? path : AssetPath{};
}

/*---------------------------------------------
| --- GetName: Returns the project's name --- |
---------------------------------------------*/
const std::string& CaledonEngine::Project::GetName() const noexcept
{
	return m_name;
}

/*-----------------------------------------------------------------------------------
| --- GetEngineVersion: Returns the engine version that last saved the manifest --- |
-----------------------------------------------------------------------------------*/
const std::string& CaledonEngine::Project::GetEngineVersion() const noexcept
{
	return m_engineVersion;
}

/*------------------------------------------------------------
| --- HasModule: Checks if the project has a game module --- |
------------------------------------------------------------*/
bool CaledonEngine::Project::HasModule() const noexcept
{
	return !m_modulePath.empty();
}

/*-----------------------------------------------------------------------------
| --- GetModulePath: Returns the game module's path, relative to the root --- |
-----------------------------------------------------------------------------*/
const std::string& CaledonEngine::Project::GetModulePath() const noexcept
{
	return m_modulePath;
}

/*------------------------------------------------------------------------
| --- SetModulePath: Sets the game module's path (empty = no module) --- |
------------------------------------------------------------------------*/
void CaledonEngine::Project::SetModulePath(std::string relativePath)
{
	m_modulePath = std::move(relativePath);
}

/*----------------------------------------------------------------------------------------------------
| --- ResolveModulePath: Returns the module's absolute path, with every {Configuration} replaced --- |
| ---                    by the given configuration (empty if there is no module)                --- |
----------------------------------------------------------------------------------------------------*/
std::filesystem::path CaledonEngine::Project::ResolveModulePath(std::string_view configuration) const
{
	if (!HasModule())
		return {};

	std::string path = m_modulePath;
	for (std::size_t at = path.find(kConfigurationToken); at != std::string::npos; at = path.find(kConfigurationToken, at + configuration.size()))
	{
		path.replace(at, kConfigurationToken.size(), configuration);
	}
	return Resolve(path);
}

/*------------------------------------------------------
| --- GetScenes: Returns the scenes in build order --- |
------------------------------------------------------*/
const std::vector<CaledonEngine::AssetPath>& CaledonEngine::Project::GetScenes() const noexcept
{
	return m_scenes;
}

/*--------------------------------------------
| --- SetScenes: Replaces the scene list --- |
--------------------------------------------*/
void CaledonEngine::Project::SetScenes(std::vector<AssetPath> scenes)
{
	m_scenes.clear();
	for (const AssetPath& scene : scenes)
	{
		AddScene(scene);
	}
}

/*-----------------------------------------------------------------------------------------------
| --- AddScene: Adds a scene to the end of the list, unless it is invalid or already listed --- |
-----------------------------------------------------------------------------------------------*/
bool CaledonEngine::Project::AddScene(const AssetPath& scene)
{
	if (!scene.IsValid() || FindScene(scene) != -1)
		return false;

	m_scenes.push_back(scene);
	return true;
}

/*--------------------------------------------------------------------------
| --- RemoveScene: Takes a scene off the list (its file is left alone) --- |
--------------------------------------------------------------------------*/
bool CaledonEngine::Project::RemoveScene(const AssetPath& scene)
{
	const int index = FindScene(scene);
	if (index == -1)
		return false;

	m_scenes.erase(m_scenes.begin() + index);
	return true;
}

/*------------------------------------------------------------------------------------------------
| --- RemoveScenesUnder: Takes off every scene that is the path or inside it (a deleted file --- |
| ---                    or folder); returns how many were taken off                         --- |
------------------------------------------------------------------------------------------------*/
std::size_t CaledonEngine::Project::RemoveScenesUnder(const AssetPath& fileOrFolder)
{
	const std::size_t before = m_scenes.size();
	m_scenes.erase(std::remove_if(m_scenes.begin(), m_scenes.end(),
		[&fileOrFolder](const AssetPath& scene) { return scene.IsSameOrUnder(fileOrFolder); }), m_scenes.end());
	return before - m_scenes.size();
}

/*------------------------------------------------------------------------------------------------
| --- RebaseScenes: Updates every scene that is 'from' or inside it (a renamed or moved file --- |
| ---               or folder), keeping the list's order; returns how many changed           --- |
------------------------------------------------------------------------------------------------*/
std::size_t CaledonEngine::Project::RebaseScenes(const AssetPath& from, const AssetPath& to)
{
	std::size_t count = 0;
	for (AssetPath& scene : m_scenes)
	{
		if (std::optional<AssetPath> rebased = scene.Rebase(from, to))
		{
			scene = std::move(*rebased);
			++count;
		}
	}
	return count;
}

/*--------------------------------------------------------------------------
| --- SetStartupScene: Moves a scene to scenes[0], adding it if needed --- |
--------------------------------------------------------------------------*/
bool CaledonEngine::Project::SetStartupScene(const AssetPath& scene)
{
	if (!scene.IsValid())
		return false;

	RemoveScene(scene);
	m_scenes.insert(m_scenes.begin(), scene);
	return true;
}

/*-----------------------------------------------------------------
| --- FindScene: Returns the scene's index in the list, or -1 --- |
-----------------------------------------------------------------*/
int CaledonEngine::Project::FindScene(const AssetPath& scene) const
{
	const auto it = std::find(m_scenes.begin(), m_scenes.end(), scene);
	return (it == m_scenes.end()) ? -1 : static_cast<int>(it - m_scenes.begin());
}

/*---------------------------------------------------------------------------
| --- GetStartupScene: Returns scenes[0] (empty if there are no scenes) --- |
---------------------------------------------------------------------------*/
CaledonEngine::AssetPath CaledonEngine::Project::GetStartupScene() const
{
	return m_scenes.empty() ? AssetPath{} : m_scenes.front();
}

/*----------------------------------------------------------------------------------------------
| --- GetStartupScenePath: Returns scenes[0] as an absolute path (empty if there are none) --- |
----------------------------------------------------------------------------------------------*/
std::filesystem::path CaledonEngine::Project::GetStartupScenePath() const
{
	return m_scenes.empty() ? std::filesystem::path{} : Resolve(m_scenes.front());
}

/*---------------------------------------------------------------------
| --- GetReferenceWidth: Returns the reference resolution's width --- |
---------------------------------------------------------------------*/
int CaledonEngine::Project::GetReferenceWidth() const noexcept
{
	return m_referenceWidth;
}

/*-----------------------------------------------------------------------
| --- GetReferenceHeight: Returns the reference resolution's height --- |
-----------------------------------------------------------------------*/
int CaledonEngine::Project::GetReferenceHeight() const noexcept
{
	return m_referenceHeight;
}

/*--------------------------------------------------------------------------------------------------
| --- SetReferenceResolution: Sets the reference resolution the cameras take their aspect from --- |
| ---                         (false, and unchanged, unless both are 1 or more)                --- |
--------------------------------------------------------------------------------------------------*/
bool CaledonEngine::Project::SetReferenceResolution(int width, int height)
{
	if (width < 1 || height < 1)
		return false;

	m_referenceWidth = width;
	m_referenceHeight = height;
	return true;
}

/*-----------------------------------------------------------------------
| --- GetPhysicsSettings: Returns the project-wide physics settings --- |
-----------------------------------------------------------------------*/
const CaledonEngine::Physics2DSettings& CaledonEngine::Project::GetPhysicsSettings() const noexcept
{
	return m_physics;
}

/*--------------------------------------------------------------------
| --- SetPhysicsSettings: Sets the project-wide physics settings --- |
--------------------------------------------------------------------*/
void CaledonEngine::Project::SetPhysicsSettings(const Physics2DSettings& settings)
{
	m_physics = settings;
}

/*----------------------------------------------------------------------
| --- GetWarnings: Returns the warnings from the last load or save --- |
----------------------------------------------------------------------*/
const std::vector<std::string>& CaledonEngine::Project::GetWarnings() const noexcept
{
	return m_warnings;
}
