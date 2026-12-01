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

	/*--------------------------------------------------------------------------------------------------
	| ProjectPanel
	| ------------------------------------
	| Role:
	|	Provides the Editor's interface for browsing and managing the project's Assets folder.
	|
	| Responsibility:
	|	Scans the Assets directory into a folder hierarchy, filtering hidden and temporary entries,
	|	and displays the current folder's contents in either a grid or list view. Supports folder
	|	navigation, selection, scene opening, and file operations including creating folders and
	|	Scenes, renaming, duplicating, moving, and deleting items through the Recycle Bin. Provides
	|	context menus, drag-and-drop folder moves, keyboard shortcuts, and inline renaming. Keeps
	|	selection, the current folder, and expanded folders synchronized with asset path changes,
	|	and restores the view mode and current folder from project-specific Editor settings. Tracks
	|	Scene files and exposes asset searches by extension for other Editor systems. Coordinates
	|	asset moves and deletions with the SceneDocument so open Scene references and the project's
	|	Scene list remain consistent, and saves manifest changes when Scene list entries are modified.
	|	Rescans after its own file operations, explicit refresh requests, and Editor focus changes
	|	rather than relying on a file watcher. Defers operations until after drawing to avoid modifying
	|	the folder hierarchy while it is being traversed, and reports operation status through the
	|	Editor interface and optional LoggingSubsystem.
	--------------------------------------------------------------------------------------------------*/
	class ProjectPanel
	{
	public:
		/*--------------------------------------------------------------------------------------------------
		| ViewMode
		| ------------------------------------
		| Role:
		|	Defines how the Project panel displays the contents of the current folder.
		|
		| Responsibility:
		|	Provides Grid and List presentation modes for asset contents. The selected mode is persisted
		|	in the project's Editor settings and restored when the Project panel is initialized.
		--------------------------------------------------------------------------------------------------*/
		enum class ViewMode
		{
			Grid,
			List
		};

		using OpenSceneFunction = std::function<void(const CaledonEngine::AssetPath&)>;												// Callback that asks the Editor to open a Scene

		static constexpr const char* kWindowName = "Project";																		// ImGui window name
		static constexpr const char* kDragPayload = "CALEDON_ASSET";																// Drag-and-drop payload type for asset paths

	private:
		static constexpr std::size_t kNameCapacity = 129;																			// Size of the rename buffer, including the null terminator

		/*--------------------------------------------------------------------------------------------------
		| Entry
		| ------------------------------------
		| Role:
		|	Represents a file or folder within the Project panel's asset hierarchy.
		|
		| Responsibility:
		|	Stores the asset's path and name, identifies whether it is a folder, and owns child entries
		|	for representing nested folders and their contents. Forms the recursive tree used to scan,
		|	navigate, display, and manage the project's Assets directory.
		--------------------------------------------------------------------------------------------------*/
		struct Entry
		{
			CaledonEngine::AssetPath path;																							// Asset path of the item
			std::string name;																										// File or folder name
			bool isFolder = false;																									// Whether the item is a folder
			std::vector<Entry> children;																							// Contents of a folder
		};

		CaledonEngine::Project& m_project;																							// Open project
		SceneDocument& m_document;																									// Open Scene, kept in sync with asset changes
		CaledonEngine::LoggingSubsystem* m_pLogging;																				// Logger for status messages, or nullptr
		OpenSceneFunction m_openScene;																								// Callback that opens a Scene

		Entry m_root;																												// Scanned Assets folder tree
		bool m_hasAssetsFolder;																										// Whether the Assets folder exists
		std::vector<CaledonEngine::AssetPath> m_sceneFiles;																			// Every Scene file in Assets, sorted
		bool m_needsRescan;																											// Whether to rescan before the next draw

		CaledonEngine::AssetPath m_currentFolder;																					// Folder whose contents are shown
		CaledonEngine::AssetPath m_selected;																						// Selected item, or empty
		std::set<CaledonEngine::AssetPath> m_expanded;																				// Expanded folders in the tree
		ViewMode m_viewMode;																										// Grid or list view

		CaledonEngine::AssetPath m_renaming;																						// Item being renamed, or empty
		char m_renameBuffer[kNameCapacity];																							// Name typed in the rename field
		bool m_shouldFocusRename;																									// Whether to focus the rename field next frame

		std::function<void()> m_pendingAction;																						// Operation to run after drawing
		std::string m_status;																										// Message shown in the status line
		bool m_isStatusError;																										// Whether the status is an error rather than a warning

		void Rescan();																												// Rebuilds the folder tree and fixes up paths that no longer exist
		void ScanFolder(Entry& folder, const std::filesystem::path& absolutePath);													// Adds a folder's visible contents to the tree, sorted
		const Entry* Find(const CaledonEngine::AssetPath& path) const;																// Returns the tree entry for a path, or nullptr
		CaledonEngine::AssetPath GetAssetsRoot() const;																				// Returns the Assets folder's path

		void LoadSettings();																										// Reads the view mode and current folder
		void SaveSettings() const;																									// Saves the view mode and current folder

		void DrawToolbar();																											// Draws Refresh, New, the view toggle, and the folder path
		void DrawFolderTree(const Entry& folder);																					// Draws a folder and its expanded subfolders
		void DrawContents();																										// Draws the current folder's contents as a grid or list
		void DrawGridItem(const Entry& entry, float tileSize);																		// Draws an item as a grid tile
		void DrawListItem(const Entry& entry);																						// Draws an item as a list row
		void DrawRenameField(float width);																							// Draws the inline rename field
		void DrawItemContextMenu(const Entry& entry);																				// Draws an item's right-click menu
		void DrawFolderContextMenu(const CaledonEngine::AssetPath& folder);															// Draws the right-click menu for empty space in a folder
		void HandleItemInput(const Entry& entry);																					// Handles selection, double-click, and drag-and-drop on an item
		void HandleShortcuts();																										// Handles Backspace, Enter, F2, Delete, and Ctrl+D

		void Navigate(const CaledonEngine::AssetPath& folder);																		// Shows a folder's contents and expands its parents
		void Activate(const Entry& entry);																							// Opens a folder or Scene
		bool IsLockedByPlay(const CaledonEngine::AssetPath& item) const;															// Checks if Play mode is running the open Scene and the item is it (or a folder holding it)
		bool RefuseIfLockedByPlay(const CaledonEngine::AssetPath& item);															// Shows why a locked item can't be renamed, moved or deleted; true if it is locked
		void StartRename(const CaledonEngine::AssetPath& path);																		// Opens the rename field for an item
		void CommitRename();																										// Renames the item to the typed name
		void ApplyMove(const CaledonEngine::AssetPath& from, const CaledonEngine::AssetPath& to, const char* verb);					// Moves an item on disk and updates everything that refers to it
		void DoMove(const CaledonEngine::AssetPath& item, const CaledonEngine::AssetPath& folder);									// Moves an item into a folder
		void DoDuplicate(const CaledonEngine::AssetPath& item);																		// Copies an item beside itself under a unique name
		void DoDelete(const CaledonEngine::AssetPath& item);																		// Sends an item to the Recycle Bin
		void DoNewFolder(const CaledonEngine::AssetPath& parent);																	// Creates a folder and starts renaming it
		void DoNewScene(const CaledonEngine::AssetPath& parent);																	// Creates a Scene file and starts renaming it
		void SaveManifest();																										// Saves the project file, reporting a failure
		void SetStatus(std::string message, bool isError);																			// Logs a message and shows it in the status line

	public:
		ProjectPanel(CaledonEngine::Project& project, SceneDocument& document,
			CaledonEngine::LoggingSubsystem* pLogging, OpenSceneFunction openScene);												// Constructor

		ProjectPanel(const ProjectPanel&) = delete;																					// Prevent copy-construction
		ProjectPanel& operator=(const ProjectPanel&) = delete;																		// Prevent copy-assignment

		void Draw(bool* pIsOpen);																									// Draws the panel and runs any pending operation
		void RequestRescan() noexcept;																								// Rescans the Assets folder before the next draw

		const CaledonEngine::AssetPath& GetCurrentFolder() const noexcept;															// Returns the folder being shown
		std::vector<CaledonEngine::AssetPath> FindFiles(const std::vector<std::string>& extensions) const;							// Returns asset files with the given extensions, or all files
		const std::vector<CaledonEngine::AssetPath>& GetSceneFiles() const noexcept;												// Returns every Scene file in Assets
	};
}