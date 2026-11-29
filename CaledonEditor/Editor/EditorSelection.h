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
	/*---------------------------------------------------------------------------------------------------
	| --- EditorSelection: The selected GameObjects, shared by the Hierarchy and the Inspector. It  --- |
	| ---                  holds IDs, never pointers, so a deleted or reloaded object can't leave a --- |
	| ---                  dangling reference: each frame Prune drops IDs that are gone or waiting  --- |
	| ---                  to be destroyed. Selection is not undoable                               --- |
	---------------------------------------------------------------------------------------------------*/
	class EditorSelection
	{
	private:
		std::vector<std::uint64_t> m_ids;												// The selected IDs, in the order they were selected
		std::uint64_t m_anchor;															// Where Shift+click ranges start (the last plain or Ctrl click)

	public:
		EditorSelection();																// Constructor

		void Clear() noexcept;															// Selects nothing
		void Select(std::uint64_t id);													// Selects only this object (and makes it the anchor)
		void Toggle(std::uint64_t id);													// Adds or removes one object (Ctrl+click; it becomes the anchor)
		void SetRange(const std::vector<std::uint64_t>& ids);							// Selects exactly these, keeping the anchor (Shift+click)
		void Set(const std::vector<std::uint64_t>& ids);								// Selects exactly these (the first becomes the anchor)

		bool Contains(std::uint64_t id) const noexcept;									// Checks if an object is selected
		bool IsEmpty() const noexcept;													// Checks if nothing is selected
		const std::vector<std::uint64_t>& GetIDs() const noexcept;						// Returns the selected IDs in selection order
		std::uint64_t GetAnchor() const noexcept;										// Returns where Shift+click ranges start (0 = none)
		std::uint64_t GetPrimary() const noexcept;										// Returns the most recently selected ID (0 = none)

		void Prune(const CaledonEngine::Scene* pScene);									// Drops IDs that aren't in the scene, or are waiting to be destroyed
		std::vector<CaledonEngine::GameObject*> GetObjects(const CaledonEngine::Scene& scene) const;	// Returns the selected objects in selection order
		std::vector<CaledonEngine::GameObject*> GetTopMost(const CaledonEngine::Scene& scene) const;	// Returns the selected objects with no selected ancestor, in hierarchy order
	};
}
