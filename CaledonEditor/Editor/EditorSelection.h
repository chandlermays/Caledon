/*------------------------------
| File: EditorSelection.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <cstdint>
#include <vector>

namespace CaledonEngine
{
	class GameObject;
	class Scene;
}

namespace CaledonEditor
{
	/*--------------------------------------------------------------------------------------------------
	| EditorSelection
	| ------------------------------------
	| Role:
	|	Manages the Editor's current selection of GameObjects, shared by the Hierarchy and Inspector.
	|
	| Responsibility:
	|	Stores selected GameObject IDs in selection order rather than retaining object pointers, and
	|	tracks an anchor for range selection. Supports single selection, additive toggling, range
	|	selection, and retrieving the primary or complete selection. Prunes IDs belonging to objects
	|	that no longer exist in the Scene or are pending destruction. Provides access to the selected
	|	GameObjects and identifies top-most selected objects in hierarchy order so operations such as
	|	deletion, duplication, and reparenting can treat selected subtrees as single items. Selection
	|	is maintained independently of the undo and redo command history.
	--------------------------------------------------------------------------------------------------*/
	class EditorSelection
	{
	private:
		std::vector<std::uint64_t> m_ids;																// Selected GameObject IDs in selection order
		std::uint64_t m_anchor;																			// ID used as the start of range selections, or 0

	public:
		EditorSelection();																				// Constructor

		void Clear() noexcept;																			// Deselects everything and clears the anchor
		void Select(std::uint64_t id);																	// Selects only the given GameObject and makes it the anchor
		void Toggle(std::uint64_t id);																	// Adds or removes a GameObject and makes it the anchor
		void SetRange(const std::vector<std::uint64_t>& ids);											// Replaces the selection, keeping the current anchor
		void Set(const std::vector<std::uint64_t>& ids);												// Replaces the selection and anchors it at the first ID

		bool Contains(std::uint64_t id) const noexcept;													// Returns whether a GameObject is selected
		bool IsEmpty() const noexcept;																	// Returns whether nothing is selected
		const std::vector<std::uint64_t>& GetIDs() const noexcept;										// Returns the selected IDs in selection order
		std::uint64_t GetAnchor() const noexcept;														// Returns the range-selection anchor ID, or 0
		std::uint64_t GetPrimary() const noexcept;														// Returns the most recently selected ID, or 0

		void Prune(const CaledonEngine::Scene* pScene);													// Removes IDs of GameObjects missing from or leaving the Scene
		std::vector<CaledonEngine::GameObject*> GetObjects(const CaledonEngine::Scene& scene) const;	// Returns the live selected GameObjects in selection order
		std::vector<CaledonEngine::GameObject*> GetTopMost(const CaledonEngine::Scene& scene) const;	// Returns selected GameObjects without selected ancestors, in hierarchy order
	};
}