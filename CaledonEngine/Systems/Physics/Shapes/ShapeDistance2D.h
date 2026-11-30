/*------------------------------
| File: ShapeDistance2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include "Systems/Physics/Shapes/ShapeQueries2D.h"
#include "Systems/Physics/Types/ColliderDistance2D.h"
#include "Utilities/Math/Vector2.h"

// References
// * Christer Ericson, Real-Time Collision Detection, section 5.1.9 "Closest Points of Two Line Segments" (the segment pair routine)

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| ShapeDistance2D
	| ------------------------------------
	| Role:
	|	Provides shape-distance calculations for determining the separation or overlap between two
	|	two-dimensional shapes using their world-space geometry.
	|
	| Responsibility:
	|	Computes the closest surface points, separation distance, and normal between supported shape
	|	types, accounting for their rounding radii and overlapping configurations. Uses shape manifold
	|	geometry to determine the shortest separation direction when shapes overlap or touch, and
	|	closest-point calculations between shape edges when they are separated. Produces a
	|	ColliderDistance2D result containing the distance information without requiring references
	|	to colliders, rigid bodies, or scenes.
	---------------------------------------------------------------------------------------------------*/
	namespace ShapeDistance2D
	{
		bool Compute(const ShapeView2D& shapeA, const ShapeView2D& shapeB, ColliderDistance2D& result);					// Computes the closest points and distance between two shapes, returning true if the shapes are touching or overlapping
	}
}
