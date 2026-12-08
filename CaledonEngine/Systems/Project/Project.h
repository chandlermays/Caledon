/*------------------------------
| File: Project.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Systems/Assets/AssetPath.h"
#include "Systems/Physics/Physics2DSettings.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

/*---------------------------------------------------------------------------------------------------------
| Project files (JSON, extension .caledon)
| ------------------------------------
| <Root>/
|     <Name>.caledon                                          <- the manifest below
|     Assets/Scenes/                                          <- scenes, textures and the rest of the content
|     Source/                                                 <- optional: the game module's C++ code
|     Binaries/<Configuration>/                               <- the game module, built per configuration (Debug, Release)
|     Library/, Build/                                        <- generated (Build/ is for player builds)
|                                                                New Project's .gitignore leaves out Binaries/, Library/ and Build/
|
| {
|     "formatVersion": 1,
|     "name": "Game",                                         <- for reading only: the file's name is the project's name
|     "engineVersion": "2.0.0",                               <- the engine that last saved it
|     "module": "Binaries/{Configuration}/GameModule.dll",    <- optional: no module = built-in Components only
|     "scenes": ["Assets/Scenes/Main.scene", ...],            <- in build order; scenes[0] is loaded at startup
|     "referenceResolution": [1920, 1080],                    <- the game's aspect (width / height); absent = 1920x1080
|     "physics": { "gravity": [0, -9.81], ... }               <- every Physics2DSettings value (absent = its default)
| }
|
| {Configuration} in the module path is replaced with the running build's configuration, so a Debug
| Editor never loads a Release module (the two use different C++ runtimes and can't share std:: types).
|
| Every path is relative to the project's root folder and written with '/', so a project can be moved,
| cloned or opened on another machine. A scene's own "physics.gravity" replaces the project's gravity
| while that scene is current.
---------------------------------------------------------------------------------------------------------*/
namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| Project
	| ------------------------------------
	| Role:
	|	Represents a Caledon Engine game project and manages the manifest that defines its
	|	configuration, content, and build-related settings.
	|
	| Responsibility:
	|	Creates, loads, and saves project manifests, maintaining the project name, engine version,
	|	optional game module path, ordered scene list, reference resolution, and project-wide physics
	|	settings. Serializes and deserializes project configuration through JSON, preserving default
	|	values when settings are absent and reporting invalid or unrecognized manifest data through
	|	warnings. Provides utilities for resolving project-relative paths, converting between
	|	absolute paths and AssetPath values, and resolving configuration-specific game module paths.
	|	Manages the scene list in build order, supporting startup scene selection, duplicate
	|	prevention, removal, and path updates when project files or folders are moved or renamed.
	|	Initializes new projects with the required directory structure, a starter scene containing
	|	a Main Camera, and a .gitignore file. Maintains the project format version and default
	|	reference resolution used when creating or loading project manifests.
	---------------------------------------------------------------------------------------------------*/
	class Project
	{
	private:
		std::filesystem::path m_manifestPath;																	// The absolute path of the .caledon file
		std::string m_name;																						// The project's name (also the manifest's file name)
		std::string m_engineVersion;																			// The engine version that last saved the manifest
		std::string m_modulePath;																				// The game module, relative to the root (empty = no module)
		std::vector<AssetPath> m_scenes;																		// The scenes in build order
		int m_referenceWidth = kDefaultReferenceWidth;															// The reference resolution's width (the cameras' aspect is width / height)
		int m_referenceHeight = kDefaultReferenceHeight;														// The reference resolution's height
		Physics2DSettings m_physics;																			// The project-wide physics settings
		std::vector<std::string> m_warnings;																	// The warnings from the last load or save

	public:
		static constexpr int kFormatVersion = 1;																// The manifest version this class writes (and the newest it reads)
		static constexpr std::string_view kExtension = ".caledon";												// The manifest's file extension
		static constexpr std::string_view kScenesFolder = "Assets/Scenes";										// Where New Project puts the starter scene
		static constexpr std::string_view kStartupSceneName = "Main";											// The starter scene's name
		static constexpr std::string_view kConfigurationToken = "{Configuration}";								// Replaced in the module path with the build configuration

		static constexpr int kDefaultReferenceWidth = 1920;														// The reference resolution New Project writes, and the one used when the file has none
		static constexpr int kDefaultReferenceHeight = 1080;													// (16:9)

		Project() = default;																					// Constructor

		static bool IsValidName(std::string_view name);															// Checks that a name can be used as a folder and file name

		static bool Create(const std::filesystem::path& parentFolder, const std::string& name,
			Project& outProject, std::string& outError);														// Makes the folders, the manifest, a starter scene and a .gitignore

		bool Load(const std::filesystem::path& manifestPath);													// Reads a manifest; false if it can't be read at all
		bool Save();																							// Writes the manifest back to its file

		const std::filesystem::path& GetManifestPath() const noexcept;											// Returns the absolute path of the .caledon file
		std::filesystem::path GetRootDirectory() const;															// Returns the folder that holds the manifest
		std::filesystem::path Resolve(std::string_view relativePath) const;										// Turns a path relative to the root into an absolute one
		std::filesystem::path Resolve(const AssetPath& assetPath) const;										// Turns an AssetPath into an absolute path
		AssetPath MakeAssetPath(const std::filesystem::path& absolutePath) const;								// Turns an absolute path inside the project into an AssetPath (empty if it is outside)

		const std::string& GetName() const noexcept;															// Returns the project's name
		const std::string& GetEngineVersion() const noexcept;													// Returns the engine version that last saved the manifest

		bool HasModule() const noexcept;																		// Checks if the project has a game module
		const std::string& GetModulePath() const noexcept;														// Returns the game module's path, relative to the root
		void SetModulePath(std::string relativePath);															// Sets the game module's path (empty = no module)
		std::filesystem::path ResolveModulePath(std::string_view configuration) const;							// Returns the module's absolute path for a configuration (empty if there is no module)

		const std::vector<AssetPath>& GetScenes() const noexcept;												// Returns the scenes in build order
		void SetScenes(std::vector<AssetPath> scenes);															// Replaces the scene list
		bool AddScene(const AssetPath& scene);																	// Adds a scene to the end of the list, unless it is invalid or already listed
		bool RemoveScene(const AssetPath& scene);																// Takes a scene off the list (its file is left alone)
		std::size_t RemoveScenesUnder(const AssetPath& fileOrFolder);											// Takes off every scene that is the path or inside it (for deletes); returns how many
		std::size_t RebaseScenes(const AssetPath& from, const AssetPath& to);									// Updates every scene that is 'from' or inside it (for renames and moves); returns how many
		bool SetStartupScene(const AssetPath& scene);															// Moves a scene to scenes[0], adding it if needed
		int FindScene(const AssetPath& scene) const;															// Returns the scene's index in the list, or -1
		AssetPath GetStartupScene() const;																		// Returns scenes[0] (empty if there are no scenes)
		std::filesystem::path GetStartupScenePath() const;														// Returns scenes[0] as an absolute path (empty if there are no scenes)

		int GetReferenceWidth() const noexcept;																	// Returns the reference resolution's width
		int GetReferenceHeight() const noexcept;																// Returns the reference resolution's height
		bool SetReferenceResolution(int width, int height);														// Sets the reference resolution (false, and unchanged, unless both are 1 or more)

		const Physics2DSettings& GetPhysicsSettings() const noexcept;											// Returns the project-wide physics settings
		void SetPhysicsSettings(const Physics2DSettings& settings);												// Sets the project-wide physics settings

		const std::vector<std::string>& GetWarnings() const noexcept;											// Returns the warnings from the last load or save
	};
}