/*------------------------------
| File: SceneDocument.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Editor/EditorCommands.h"

#include "CaledonEngine/Systems/Assets/AssetPath.h"

#include <memory>
#include <string>
#include <vector>

namespace CaledonEngine
{
	class ComponentRegistry;
	class LoggingSubsystem;
	class Project;
	class Scene;
	class SceneSubsystem;
}

namespace CaledonEditor
{
	/*--------------------------------------------------------------------------------------------------
	| SceneDocument
	| ------------------------------------
	| Role:
	|	Manages the Scene currently open in the Editor, its associated asset path, and its editing
	|	state.
	|
	| Responsibility:
	|	Creates, opens, replaces, and saves Scenes through the SceneSubsystem, using the
	|	SceneSerializer to load and persist Scene data. Tracks the open Scene's file path and display
	|	name, and coordinates Save and Save As operations with the project's Scene list. Maintains
	|	undo and redo history through CommandHistory, providing the CommandContext required to
	|	execute Editor commands and keeping the Scene's dirty state synchronized with the history's
	|	save point and changes made outside the command system. Responds to asset moves and deletions
	|	by updating the open Scene's path, rebasing editable AssetPath properties, and synchronizing
	|	the project's Scene list and manifest. Can identify other Scene files that reference an asset
	|	and checks whether the open Scene's file still exists, retaining the in-memory Scene if its
	|	file is removed. Reports warnings through the optional LoggingSubsystem and leaves unsaved
	|	change prompts and other user interface responsibilities to the EditorSubsystem.
	|
	|	Play mode: BeginPlay copies the open Scene (through its JSON, keeping every ID) into a Play
	|	copy that becomes the current Scene, with its own PhysicsScene2D; EndPlay destroys the copy
	|	and makes the open Scene current again, untouched. While playing, GetScene returns the copy,
	|	commands apply to it without being recorded, nothing marks the Scene dirty, Undo and Redo do
	|	nothing, and Open, Save and Save As refuse.
	--------------------------------------------------------------------------------------------------*/
	class SceneDocument
	{
	private:
		CaledonEngine::Project& m_project;																					// Open project
		CaledonEngine::SceneSubsystem& m_scenes;																			// Scene subsystem that owns the open Scene
		const CaledonEngine::ComponentRegistry& m_registry;																	// Registry for creating and describing Components
		CaledonEngine::LoggingSubsystem* m_pLogging;																		// Logger for warnings, or nullptr
		CaledonEngine::Scene* m_pScene;																						// Open Scene, owned by the SceneSubsystem
		CaledonEngine::Scene* m_pPlayScene;																					// Play mode's copy of the open Scene, owned by the SceneSubsystem (nullptr outside Play mode)
		CaledonEngine::AssetPath m_path;																					// Open Scene's file, or empty if unsaved
		CommandHistory m_history;																							// Undo and redo history
		bool m_hasReportedMissingFile;																						// Whether a missing file has already been reported
		bool m_isDirtyOutsideHistory;																						// Whether the Scene changed outside the undo history

		void SyncDirtyFlag();																								// Copies the dirty state onto the Scene

		void Replace(std::unique_ptr<CaledonEngine::Scene> pScene, CaledonEngine::AssetPath path);							// Swaps in a new Scene and resets the history
		bool SaveManifest(std::string& outError);																			// Saves the project file
		void Warn(const std::string& message) const;																		// Logs a warning

	public:
		SceneDocument(CaledonEngine::Project& project, CaledonEngine::SceneSubsystem& scenes,
			const CaledonEngine::ComponentRegistry& registry, CaledonEngine::LoggingSubsystem* pLogging);					// Constructor

		SceneDocument(const SceneDocument&) = delete;																		// Prevent copy-construction
		SceneDocument& operator=(const SceneDocument&) = delete;															// Prevent copy-assignment

		void New();																											// Opens an untitled Scene with a main camera
		bool Open(const CaledonEngine::AssetPath& path, std::string& outError);												// Loads a Scene from a file
		bool Save(std::string& outError);																					// Saves the Scene to its file
		bool SaveAs(const CaledonEngine::AssetPath& path, std::string& outError);											// Saves the Scene to a new file
		bool CreateSceneFile(const CaledonEngine::AssetPath& path, std::string& outError) const;							// Writes a new Scene file without opening it

		CaledonEngine::Scene* GetScene() const noexcept;																	// Returns the Scene the panels show and edit: the Play copy while playing, else the open Scene
		CaledonEngine::Scene* GetEditScene() const noexcept;																// Returns the open Scene (the one saved), even while playing

		bool BeginPlay(std::string& outError);																				// Copies the open Scene into a Play copy and makes the copy current
		void EndPlay();																										// Destroys the Play copy and makes the open Scene current again
		bool IsPlaying() const noexcept;																					// Returns whether a Play copy exists
		const CaledonEngine::AssetPath& GetPath() const noexcept;															// Returns the open Scene's file
		bool HasFile() const noexcept;																						// Returns whether the Scene has a file
		std::string GetDisplayName() const;																					// Returns the Scene's file name, or Untitled
		bool IsDirty() const;																								// Returns whether the Scene has unsaved changes
		void MarkSceneDirty();																								// Marks a change made outside the undo history

		bool Execute(std::unique_ptr<EditorCommand> pCommand);																// Applies a command and records it
		void PushApplied(std::unique_ptr<EditorCommand> pCommand);															// Records a command that was already applied
		bool Undo();																										// Reverts the last command
		bool Redo();																										// Reapplies the next command
		const CommandHistory& GetHistory() const noexcept;																	// Returns the undo history
		CommandContext MakeContext() const;																					// Returns the context commands run in
		const CaledonEngine::Project& GetProject() const noexcept;															// Returns the open project
		const CaledonEngine::ComponentRegistry& GetRegistry() const noexcept;												// Returns the Component registry

		std::vector<CaledonEngine::AssetPath> OnAssetMoved(const CaledonEngine::AssetPath& from,
			const CaledonEngine::AssetPath& to);																			// Updates paths after an asset moves, returning other Scenes that refer to it

		void OnAssetDeleted(const CaledonEngine::AssetPath& path);															// Updates the open Scene and Scene list after an asset is deleted
		void CheckFileStillExists();																						// Marks the Scene dirty if its file was removed

		std::size_t RebaseReferences(const CaledonEngine::AssetPath& from, const CaledonEngine::AssetPath& to);				// Updates AssetPath properties after a move, returning how many changed
		std::vector<CaledonEngine::AssetPath> FindScenesReferencing(const CaledonEngine::AssetPath& path) const;			// Returns other Scene files that refer to an asset
	};
}