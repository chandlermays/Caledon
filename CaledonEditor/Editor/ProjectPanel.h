/*------------------------------
| File: ProjectPanel.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "CaledonEngine/Systems/Assets/AssetPath.h"

#include <cstddef>
#include <filesystem>
#include <functional>
#include <set>
#include <string>
#include <vector>

namespace CaledonEngine
{
	class LoggingSubsystem;
	class Project;
}

namespace CaledonEditor
{
	class SceneDocument;

	/*----------------------------------------------------------------------------------------------------
	| --- ProjectPanel: The Editor's view of the project's Assets/ folder: a folder tree on the left --- |
	| ---               and the current folder's contents on the right (a grid or a list). It makes, --- |
	| ---               renames, duplicates, moves (drag onto a folder) and deletes (to the Recycle  --- |
	| ---               Bin) files and folders, and tells the SceneDocument, which keeps the open    --- |
	| ---               scene's references and the manifest's scene list in step. There is no file   --- |
	| ---               watcher: it rescans after its own changes, when the Editor regains focus and --- |
	| ---               on Refresh, keeping the selection and the open folders by path               --- |
	----------------------------------------------------------------------------------------------------*/
	class ProjectPanel
	{
	public:
		enum class ViewMode { Grid, List };																				// How the current folder's contents are shown
		using OpenSceneFunction = std::function<void(const CaledonEngine::AssetPath&)>;									// Asks the Editor to open a scene (it checks for unsaved changes first)

		static constexpr const char* kWindowName = "Project";															// The panel's window title (and its docking ID)
		static constexpr const char* kDragPayload = "CALEDON_ASSET";													// Drag-and-drop payload type: a UTF-8 AssetPath with its terminating zero

	private:
		static constexpr std::size_t kNameCapacity = 129;																// The rename field (128 characters)

		struct Entry
		{
			CaledonEngine::AssetPath path;																				// Where it is in the project
			std::string name;																							// Its file or folder name (UTF-8)
			bool isFolder = false;																						// Whether it is a folder
			std::vector<Entry> children;																				// Folders first, then files, each sorted by name (folders only)
		};

		CaledonEngine::Project& m_project;																				// The open project
		SceneDocument& m_document;																						// Told about renames, moves and deletes
		CaledonEngine::LoggingSubsystem* m_pLogging;																	// Where the status messages are logged too (optional)
		OpenSceneFunction m_openScene;																					// Opens a scene through the Editor

		Entry m_root;																									// The Assets/ folder as of the last scan
		bool m_hasAssetsFolder;																							// Whether Assets/ exists
		std::vector<CaledonEngine::AssetPath> m_sceneFiles;																// Every .scene file found by the last scan
		bool m_needsRescan;																								// Rescans at the start of the next Draw

		CaledonEngine::AssetPath m_currentFolder;																		// The folder whose contents are shown
		CaledonEngine::AssetPath m_selected;																			// The selected file or folder (empty = none)
		std::set<CaledonEngine::AssetPath> m_expanded;																	// The folders open in the tree
		ViewMode m_viewMode;																							// Grid or list

		CaledonEngine::AssetPath m_renaming;																			// The item being renamed (empty = none)
		char m_renameBuffer[kNameCapacity];																				// The name being typed (a file's extension is kept and not shown)
		bool m_shouldFocusRename;																						// Focuses the rename field on its first frame

		std::function<void()> m_pendingAction;																			// An operation picked while drawing, run after the tree is drawn
		std::string m_status;																							// The last operation's message
		bool m_isStatusError;																							// Whether that message is an error or a warning

		void Rescan();																									// Rebuilds the tree from disk, keeping the selection and open folders
		void ScanFolder(Entry& folder, const std::filesystem::path& absolutePath);										// Fills a folder's children
		const Entry* Find(const CaledonEngine::AssetPath& path) const;													// Finds an entry by path (nullptr if it isn't there)
		CaledonEngine::AssetPath GetAssetsRoot() const;																	// Returns the "Assets" AssetPath

		void LoadSettings();																							// Reads the view mode and current folder
		void SaveSettings() const;																						// Writes the view mode and current folder

		void DrawToolbar();																								// Draws Refresh, New, the view toggle and the folder path
		void DrawFolderTree(const Entry& folder);																		// Draws a folder and its subfolders in the tree
		void DrawContents();																							// Draws the current folder's contents as a grid or a list
		void DrawGridItem(const Entry& entry, float tileSize);															// Draws one tile in the grid
		void DrawListItem(const Entry& entry);																			// Draws one row in the list
		void DrawRenameField(float width);																				// Draws the rename field in place of a name
		void DrawItemContextMenu(const Entry& entry);																	// Draws an item's right-click menu
		void DrawFolderContextMenu(const CaledonEngine::AssetPath& folder);												// Draws the menu for a folder's empty space
		void HandleItemInput(const Entry& entry);																		// Selection, double-click, drag and drop for the last item drawn
		void HandleShortcuts();																							// F2, Delete, Ctrl+D, Enter and Backspace while the panel has focus

		void Navigate(const CaledonEngine::AssetPath& folder);															// Shows a folder's contents and opens it in the tree
		void Activate(const Entry& entry);																				// Opens a folder or a scene (double-click, Enter)
		void StartRename(const CaledonEngine::AssetPath& path);															// Shows the rename field for an item
		void CommitRename();																							// Renames the item to the typed name
		void ApplyMove(const CaledonEngine::AssetPath& from, const CaledonEngine::AssetPath& to, const char* verb);		// Renames or moves on disk, then updates references
		void DoMove(const CaledonEngine::AssetPath& item, const CaledonEngine::AssetPath& folder);						// Moves an item into a folder
		void DoDuplicate(const CaledonEngine::AssetPath& item);															// Copies an item as "Name 1.ext"
		void DoDelete(const CaledonEngine::AssetPath& item);															// Moves an item to the Recycle Bin
		void DoNewFolder(const CaledonEngine::AssetPath& parent);														// Makes "New Folder" and starts renaming it
		void DoNewScene(const CaledonEngine::AssetPath& parent);														// Makes "New Scene.scene" and starts renaming it
		void SaveManifest();																							// Writes the project file after a scene list change
		void SetStatus(std::string message, bool isError);																// Shows (and logs) an operation's result

	public:
		ProjectPanel(CaledonEngine::Project& project, SceneDocument& document,
			CaledonEngine::LoggingSubsystem* pLogging, OpenSceneFunction openScene);									// Constructor

		ProjectPanel(const ProjectPanel&) = delete;																		// Prevent copy-construction
		ProjectPanel& operator=(const ProjectPanel&) = delete;															// Prevent copy-assignment

		void Draw(bool* pIsOpen);																						// Draws the panel (rescanning first if needed)
		void RequestRescan() noexcept;																					// Rescans at the start of the next Draw

		const CaledonEngine::AssetPath& GetCurrentFolder() const noexcept;												// Returns the folder whose contents are shown (Save As saves there)
		std::vector<CaledonEngine::AssetPath> FindFiles(const std::vector<std::string>& extensions) const;	// Returns every scanned file with one of the extensions (empty = all), sorted
		const std::vector<CaledonEngine::AssetPath>& GetSceneFiles() const noexcept;									// Returns every .scene file found by the last scan
	};
}
