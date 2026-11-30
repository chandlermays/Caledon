/*------------------------------
| File: ShapeMass2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include "Systems/Physics/Shapes/ShapeQueries2D.h"
#include "Utilities/Math/Vector2.h"

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| ShapeMassData2D
	| ------------------------------------
	| Role:
	|	Stores the geometric mass properties calculated for a two-dimensional physics shape.
	|
	| Responsibility:
	|	Provides the shape's area, centroid, and area moment of inertia about the origin of its
	|	reference frame. Stores these properties per unit density, allowing the actual mass and
	|	rotational inertia to be calculated by applying the shape's material density. Supplies the
	|	geometric data required for rigid body mass and inertia calculations.
	---------------------------------------------------------------------------------------------------*/
	struct ShapeMassData2D
	{
		float area = 0.0f;																			// The area of the shape
		Vector2f centroid{ };																		// The center of mass of the shape
		float inertia = 0.0f;																		// The area moment of inertia about the origin of the frame
	};

	/*---------------------------------------------------------------------------------------------------
	| ShapeMass2D
	| ------------------------------------
	| Role:
	|	Provides geometric mass-property calculations for supported two-dimensional physics shapes.
	|
	| Responsibility:
	|	Computes the area, centroid, and area moment of inertia about the reference frame's origin
	|	for supported shapes, including circles, convex polygons, and capsules. Accounts for the
	|	geometric area of capsules while treating polygon rounding radii as collision skins rather
	|	than additional mass. Excludes edge shapes, which are treated as massless, and operates
	|	independently of colliders, rigid bodies, and scenes.
	---------------------------------------------------------------------------------------------------*/
	namespace ShapeMass2D
	{
		bool Compute(const ShapeView2D& shape, ShapeMassData2D& massData);							// Computes the mass data for a shape, if it is supported
	}
}