/*------------------------------
| File: PhysicsShapeType2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include <cstdint>

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| PhysicsShapeType2D
	| ------------------------------------
	| Role:
	|	Defines the supported geometric shape types used by PhysicsShape2D to interpret its stored
	|	geometry.
	|
	| Responsibility:
	|	Provides the shape type identifiers used by the Physics2D system to determine how a shape's
	|	vertices and radius represent its collision geometry. Distinguishes between circles, capsules,
	|	convex polygons, and edge chains, establishing the geometric representation used for collision
	|	detection and physics queries.
	---------------------------------------------------------------------------------------------------*/
	enum class PhysicsShapeType2D : uint8_t
	{
		Circle,					// One vertex (the center) plus a radius
		Capsule,				// Two vertices (the centers of the two end circles) plus a radius
		Polygon,				// Three or more vertices forming a convex polygon (counter-clockwise); radius rounds its corners
		Edges,					// Two or more vertices forming an open chain of edges; radius thickens it
	};
}