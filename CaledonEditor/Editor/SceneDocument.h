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
	/*-----------------------------------------------------------------------------------------------------
	| --- SceneDocument: The one scene open in the Editor, and the file it belongs to. It opens,      --- |
	| ---                creates and saves scenes through the SceneSubsystem (replacing the current   --- |
	| ---                one), tracks unsaved changes, and keeps paths in step with the Project       --- |
	| ---                panel: a rename or move updates the open scene's AssetPath references and    --- |
	| ---                the manifest's scene list; a delete takes scenes off the list. It has no UI, --- |
	| ---                so the "unsaved changes" prompt lives in the EditorSubsystem                 --- |
	-----------------------------------------------------------------------------------------------------*/
	class SceneDocument
	{
	private:
		CaledonEngine::Project& m_project;																					// The open project (its scene list is kept up to date)
		CaledonEngine::SceneSubsystem& m_scenes;																			// Where the open scene lives (as the current Scene)
		const CaledonEngine::ComponentRegistry& m_registry;																	// The descriptors used to save, load and find AssetPath properties
		CaledonEngine::LoggingSubsystem* m_pLogging;																		// Where warnings are logged (optional)
		CaledonEngine::Scene* m_pScene;																						// The open scene (owned by the SceneSubsystem)
		CaledonEngine::AssetPath m_path;																					// Its file (empty = untitled, never saved)
		bool m_hasReportedMissingFile;																						// Whether the vanished-file warning was already given
		CommandHistory m_history;																							// The undo/redo stack (cleared when another scene opens)
		bool m_isDirtyOutsideHistory;																						// Unsaved changes that aren't commands (references rebased, a vanished file)

		void SyncDirtyFlag();																								// Copies IsDirty into the Scene's own dirty flag

		void Replace(std::unique_ptr<CaledonEngine::Scene> pScene, CaledonEngine::AssetPath path);							// Swaps the open scene for another
		bool SaveManifest(std::string& outError);																			// Writes the project file after its scene list changed
		void Warn(const std::string& message) const;																		// Logs a warning (if there is a log)

	public:
		SceneDocument(CaledonEngine::Project& project, CaledonEngine::SceneSubsystem& scenes,
			const CaledonEngine::ComponentRegistry& registry, CaledonEngine::LoggingSubsystem* pLogging);					// Constructor

		SceneDocument(const SceneDocument&) = delete;																		// Prevent copy-construction
		SceneDocument& operator=(const SceneDocument&) = delete;															// Prevent copy-assignment

		void New();																											// Opens an untitled scene with only a Main Camera
		bool Open(const CaledonEngine::AssetPath& path, std::string& outError);												// Opens a scene file (the open scene stays if it can't be read)
		bool Save(std::string& outError);																					// Saves to the scene's file (untitled scenes need SaveAs)
		bool SaveAs(const CaledonEngine::AssetPath& path, std::string& outError);											// Saves to a new file, which becomes the scene's file
		bool CreateSceneFile(const CaledonEngine::AssetPath& path, std::string& outError) const;							// Writes a new scene file (only a Main Camera) without opening it

		CaledonEngine::Scene* GetScene() const noexcept;																	// Returns the open scene
		const CaledonEngine::AssetPath& GetPath() const noexcept;															// Returns its file (empty = untitled)
		bool HasFile() const noexcept;																						// Checks if it was ever saved
		std::string GetDisplayName() const;																					// Returns its name ("Untitled" if it has no file)
		bool IsDirty() const;																								// Checks for unsaved changes (commands since the save point, or other changes)
		void MarkSceneDirty();																								// Records an unsaved change that isn't a command (it can't be undone)

		bool Execute(std::unique_ptr<EditorCommand> pCommand);															// Applies an edit and records it for undo; false if it couldn't apply
		void PushApplied(std::unique_ptr<EditorCommand> pCommand);														// Records an edit that is already applied (a finished drag)
		bool Undo();																										// Reverts the last edit
		bool Redo();																										// Re-applies the last undone edit
		const CommandHistory& GetHistory() const noexcept;																// Returns the undo/redo stack (for the Edit menu)
		CommandContext MakeContext() const;																				// Returns what commands work on (the open scene must exist)
		const CaledonEngine::Project& GetProject() const noexcept;														// Returns the open project
		const CaledonEngine::ComponentRegistry& GetRegistry() const noexcept;											// Returns the Component descriptors

		std::vector<CaledonEngine::AssetPath> OnAssetMoved(const CaledonEngine::AssetPath& from,
			const CaledonEngine::AssetPath& to);																			// Follows a rename or move; returns other scene files that still refer to the old path

		void OnAssetDeleted(const CaledonEngine::AssetPath& path);															// Follows a delete: closes the open scene if it went, takes scenes off the list
		void CheckFileStillExists();																						// Keeps the scene in memory (and dirty) if its file vanished outside the Editor

		std::size_t RebaseReferences(const CaledonEngine::AssetPath& from, const CaledonEngine::AssetPath& to);				// Updates the open scene's AssetPath properties; returns how many changed
		std::vector<CaledonEngine::AssetPath> FindScenesReferencing(const CaledonEngine::AssetPath& path) const;			// Lists the scene files (other than the open one) that refer to a path
	};
}
