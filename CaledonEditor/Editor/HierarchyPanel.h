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

	/*--------------------------------------------------------------------------------------------------
	| HierarchyPanel
	| ------------------------------------
	| Role:
	|	Displays and manages the open Scene's GameObject hierarchy as an interactive tree.
	|
	| Responsibility:
	|	Draws GameObjects in sibling order, tracking expanded nodes and the rows visible each frame.
	|	Coordinates single, additive, and range selection through the shared EditorSelection, and
	|	supports dragging selected objects to reparent or reorder them while preserving their world
	|	poses. Provides context-menu and keyboard actions for creating, renaming, duplicating, deleting,
	|	and changing the active state of GameObjects. Executes edits through SceneDocument commands
	|	so they can be undone and redone, grouping multi-object operations into compound commands.
	|	Defers hierarchy modifications until after the tree has been drawn to avoid changing the
	|	GameObject hierarchy while traversing it.
	--------------------------------------------------------------------------------------------------*/
	class HierarchyPanel
	{
	public:
		static constexpr const char* kWindowName = "Hierarchy";																	// ImGui window name
		static constexpr const char* kDragPayload = "CALEDON_GAMEOBJECTS";														// Drag-and-drop payload type for GameObject IDs

	private:
		static constexpr std::size_t kNameCapacity = 129;																		// Size of the rename buffer, including the null terminator

		/*--------------------------------------------------------------------------------------------------
		| DropZone
		| ------------------------------------
		| Role:
		|	Identifies the intended drop position when reparenting or reordering GameObjects in the
		|	Hierarchy panel.
		|
		| Responsibility:
		|	Distinguishes dropping above or below a target GameObject to change sibling order, or
		|	dropping onto a target to make it the new parent.
		--------------------------------------------------------------------------------------------------*/
		enum class DropZone
		{
			Before,
			Into,
			After
		};

		SceneDocument& m_document;																								// Open Scene and its undo history
		EditorSelection& m_selection;																							// Selection shared with the other panels
		std::set<std::uint64_t> m_expanded;																						// IDs of expanded tree nodes
		std::vector<std::uint64_t> m_visibleRows;																				// IDs of rows drawn this frame, in order
		std::vector<std::uint64_t> m_previousRows;																				// IDs of rows drawn last frame, used for range selection
		std::uint64_t m_pendingSingleSelect;																					// Row to select alone on mouse release, or 0
		std::uint64_t m_renaming;																								// ID of the GameObject being renamed, or 0
		char m_renameBuffer[kNameCapacity];																						// Name typed in the rename field
		bool m_shouldFocusRename;																								// Whether to focus the rename field next frame
		std::function<void()> m_pendingAction;																					// Edit to run after the tree is drawn

		void DrawNode(CaledonEngine::GameObject& gameObject);																	// Draws a GameObject's row and its expanded children
		void DrawRenameField();																									// Draws the inline rename field
		void DrawContextMenu(CaledonEngine::GameObject* pTarget);																// Draws the create, rename, duplicate, delete, and active menu
		void HandleRowInput(CaledonEngine::GameObject& gameObject);																// Handles selection clicks and drag-and-drop on a row
		void HandleShortcuts();																									// Handles F2, Delete, and Ctrl+D

		std::vector<std::uint64_t> GetDraggedIds(std::uint64_t pressedId) const;												// Returns the IDs a drag from this row carries
		void DropOnto(const std::vector<std::uint64_t>& ids, CaledonEngine::GameObject* pTarget, DropZone zone);				// Reparents or reorders dropped GameObjects around a target

		void StartRename(std::uint64_t id);																						// Opens the rename field for a GameObject
		void CommitRename();																									// Applies the typed name as an undoable rename
		void CreateEmpty(CaledonEngine::GameObject* pParent);																	// Creates an empty GameObject, optionally as a child
		void DuplicateSelection();																								// Duplicates the selected subtrees beside their originals
		void DeleteSelection();																									// Deletes the selected subtrees
		void SetSelectionActive(bool isActive);																					// Sets the active state of every selected GameObject

	public:
		HierarchyPanel(SceneDocument& document, EditorSelection& selection);													// Constructor
		HierarchyPanel(const HierarchyPanel&) = delete;																			// Prevent copy-construction
		HierarchyPanel& operator=(const HierarchyPanel&) = delete;																// Prevent copy-assignment

		void Draw(bool* pIsOpen);																								// Draws the hierarchy tree and runs any pending edit
	};
}