/*------------------------------
| File: ShapeCasts2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include "Systems/Physics/Shapes/ShapeQueries2D.h"
#include "Utilities/Math/Vector2.h"

// References
// * Christer Ericson, Real-Time Collision Detection, section 3.9.1 "Computing Convex Hulls: Andrew's Algorithm"

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| ShapeCastHit2D
	| ------------------------------------
	| Role:
	|	Encapsulates the result of a two-dimensional shape cast, representing the intersection between
	|	a moving shape and a target shape.
	|
	| Responsibility:
	|	Stores the distance traveled by the moving shape before touching the target, along with the
	|	world-space contact point and surface normal at the intersection. Provides the hit information
	|	returned by ShapeCasts2D for use by physics queries and collision-aware movement.
	---------------------------------------------------------------------------------------------------*/
	struct ShapeCastHit2D
	{
		float distance = 0.0f;																						// How far the moving shape traveled before touching
		Vector2f point{ };																							// The contact point on the target's surface
		Vector2f normal{ };																							// The unit normal of the target's surface at the contact point
	};

	/*---------------------------------------------------------------------------------------------------
	| ShapeCasts2D
	| ------------------------------------
	| Role:
	|	Provides shape-casting operations for determining whether a two-dimensional shape intersects
	|	another shape while moving along a specified direction.
	|
	| Responsibility:
	|	Performs linear shape casts between supported shape types using their world-space geometry,
	|	determining the distance traveled before the moving shape first touches the target. Uses the
	|	Minkowski difference to reduce shape casting to a raycast against a generated convex shape,
	|	accounting for the rounding radii of both shapes. Provides the resulting hit distance, target
	|	surface contact point, and contact normal, with configurable handling for shapes that begin
	|	overlapping. Operates independently of scene objects, colliders, and rigid bodies, relying on
	|	the underlying shape query and distance algorithms.
	---------------------------------------------------------------------------------------------------*/
	namespace ShapeCasts2D
	{
		bool Cast(const ShapeView2D& moving, const Vector2f& direction, float maxDistance,							// Casts the moving shape along the given direction and distance and returns true if it touches the target shape
			const ShapeView2D& target, bool hitIfStartsInside, ShapeCastHit2D& hit);
	}
}