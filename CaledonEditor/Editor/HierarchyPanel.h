/*------------------------------
| File: HierarchyPanel.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <set>
#include <vector>

namespace CaledonEngine
{
	class GameObject;
}

namespace CaledonEditor
{
	class EditorSelection;
	class SceneDocument;

	/*-----------------------------------------------------------------------------------------------------
	| --- HierarchyPanel: The open scene's GameObjects as a tree, in sibling order. Click, Ctrl+click --- |
	| ---                 and Shift+click select; dragging onto a row reparents (the world pose is    --- |
	| ---                 kept), and dragging onto a row's top or bottom edge reorders. Create        --- |
	| ---                 Empty, Rename (F2), Duplicate (Ctrl+D), Delete and Set Active work on the   --- |
	| ---                 top-most selected objects, each as one undoable command                     --- |
	-----------------------------------------------------------------------------------------------------*/
	class HierarchyPanel
	{
	public:
		static constexpr const char* kWindowName = "Hierarchy";						// The panel's window title (and its docking ID)
		static constexpr const char* kDragPayload = "CALEDON_GAMEOBJECTS";			// Drag-and-drop payload type: an array of std::uint64_t IDs

	private:
		static constexpr std::size_t kNameCapacity = 129;							// The rename field (128 characters)

		enum class DropZone { Before, Into, After };								// Where a drop on a row goes

		SceneDocument& m_document;													// The open scene and its undo stack
		EditorSelection& m_selection;												// The shared selection
		std::set<std::uint64_t> m_expanded;											// The GameObjects open in the tree
		std::vector<std::uint64_t> m_visibleRows;									// The rows drawn this frame, top to bottom
		std::vector<std::uint64_t> m_previousRows;									// The rows drawn last frame (Shift+click ranges reach rows not drawn yet)
		std::uint64_t m_pendingSingleSelect;										// A click on a selected row that becomes a single selection on release (unless it starts a drag)
		std::uint64_t m_renaming;													// The GameObject being renamed (0 = none)
		char m_renameBuffer[kNameCapacity];											// The name being typed
		bool m_shouldFocusRename;													// Focuses the rename field on its first frame
		std::function<void()> m_pendingAction;										// An edit picked while drawing, run after the tree is drawn

		void DrawNode(CaledonEngine::GameObject& gameObject);						// Draws a GameObject's row and (if open) its children
		void DrawRenameField();														// Draws the rename field in place of a name
		void DrawContextMenu(CaledonEngine::GameObject* pTarget);					// Draws the right-click menu (for a row, or empty space when nullptr)
		void HandleRowInput(CaledonEngine::GameObject& gameObject);					// Selection and drag-and-drop for the row just drawn
		void HandleShortcuts();														// F2, Delete and Ctrl+D while the panel has focus

		std::vector<std::uint64_t> GetDraggedIds(std::uint64_t pressedId) const;	// The objects a drag moves: the top-most selected ones if the row is selected, else just the row
		void DropOnto(const std::vector<std::uint64_t>& ids, CaledonEngine::GameObject* pTarget, DropZone zone);	// Reparents or reorders the dragged objects

		void StartRename(std::uint64_t id);											// Shows the rename field for a GameObject
		void CommitRename();														// Renames to the typed name (undoable)
		void CreateEmpty(CaledonEngine::GameObject* pParent);						// Makes an empty GameObject (as a root, or the last child of pParent)
		void DuplicateSelection();													// Copies the top-most selected objects, each right after its original
		void DeleteSelection();														// Deletes the top-most selected objects
		void SetSelectionActive(bool isActive);										// Sets the selected objects' active flags

	public:
		HierarchyPanel(SceneDocument& document, EditorSelection& selection);		// Constructor
		HierarchyPanel(const HierarchyPanel&) = delete;								// Prevent copy-construction
		HierarchyPanel& operator=(const HierarchyPanel&) = delete;					// Prevent copy-assignment

		void Draw(bool* pIsOpen);													// Draws the panel
	};
}
