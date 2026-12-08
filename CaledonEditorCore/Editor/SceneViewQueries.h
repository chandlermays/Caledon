/*------------------------------
| File: SceneViewQueries.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "CaledonEngine/Utilities/Math/Vector2.h"

#include <array>
#include <cstdint>
#include <vector>

namespace CaledonEngine
{
	class CameraView2D;
	class GameObject;
	class Scene;
	class SpriteComponent;
}

namespace CaledonEditor
{
	/*--------------------------------------------------------------------------------------------------
	| SceneViewQueries
	| ------------------------------------
	| Role:
	|	Answers the Scene view's geometric questions without any UI: what is under the cursor, what
	|	is inside a selection box, where a dragged selection snaps, and what bounds a selection covers.
	|
	| Responsibility:
	|	Picks the top-most GameObject at a screen point (icons first, then sprites in reverse draw
	|	order, circles tested as ellipses), finds every GameObject whose sprite bounds or icon touch
	|	a screen-space box, constrains a move to an axis and rounds it to the snap size, and gathers
	|	the world bounds of a selection for framing. The SceneViewPanel feeds these from ImGui's
	|	input, so the logic is tested without a window.
	--------------------------------------------------------------------------------------------------*/
	namespace SceneViewQueries
	{
		inline constexpr float kIconRadius = 8.0f;																						// Radius of GameObject icons in pixels
		inline constexpr float kIconPickSlack = 2.0f;																					// Extra pixels around an icon that still pick it

		/*----------------------------------------------------------------------------------------------
		| MoveAxis
		| ------------------------------------
		| Role:
		|	Identifies which axes a gizmo drag may move along.
		|
		| Responsibility:
		|	Distinguishes the free-move handle from the X-only and Y-only axis handles.
		----------------------------------------------------------------------------------------------*/
		enum class MoveAxis
		{
			Free,
			X,
			Y
		};

		bool IsShown(const CaledonEngine::GameObject& gameObject);																		// Returns whether a GameObject is active in the hierarchy and not pending destruction
		bool IsDrawnSprite(const CaledonEngine::SpriteComponent& sprite);																// Returns whether a sprite is active, not pending destruction and has something to draw
		bool HasDrawnSprite(const CaledonEngine::GameObject& gameObject);																// Returns whether a GameObject has a drawn sprite (otherwise it shows an icon)
		bool HasUsableScale(const CaledonEngine::GameObject& gameObject);																// Returns whether a GameObject's scale is nonzero on both axes

		std::array<CaledonEngine::Vector2f, 4> SpriteWorldCorners(const CaledonEngine::SpriteComponent& sprite);						// Returns a sprite's corners in world space
		bool ContainsLocalPoint(const CaledonEngine::SpriteComponent& sprite, const CaledonEngine::Vector2f& localPoint);				// Returns whether a local point is inside a sprite's shape (circles as ellipses)
		float DistanceToSegment(const CaledonEngine::Vector2f& point,
			const CaledonEngine::Vector2f& a, const CaledonEngine::Vector2f& b);														// Returns a point's distance to a line segment
		std::array<CaledonEngine::Vector2f, 2> ScreenBox(const CaledonEngine::Vector2f& a, const CaledonEngine::Vector2f& b);			// Returns the min and max corners of a box spanned by two points

		std::uint64_t Pick(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view,
			const CaledonEngine::Vector2f& screenPoint, bool includeIcons);																// Returns the top-most GameObject at a screen point, or 0
		std::vector<std::uint64_t> FindInBox(const CaledonEngine::Scene& scene, const CaledonEngine::CameraView2D& view,
			const CaledonEngine::Vector2f& cornerA, const CaledonEngine::Vector2f& cornerB, bool includeIcons);						// Returns the GameObjects touching a screen-space box, in draw order

		CaledonEngine::Vector2f ConstrainMove(const CaledonEngine::Vector2f& startWorld, CaledonEngine::Vector2f delta,
			MoveAxis axis, float snapSize);																								// Returns a drag's delta along the axis, snapping the moved point to the grid when snapSize > 0

		bool SelectionBounds(const std::vector<CaledonEngine::GameObject*>& objects,
			CaledonEngine::Vector2f& outMin, CaledonEngine::Vector2f& outMax);															// Gets the world bounds of the objects' positions and drawn sprites; false if there are none
	}
}
