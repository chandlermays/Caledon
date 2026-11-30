/*------------------------------
| File: ShapeManifold2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include "Systems/Physics/Shapes/ShapeQueries2D.h"
#include "Utilities/Math/Vector2.h"

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| ShapeManifoldPoint2D
	| ------------------------------------
	| Role:
	|	Represents an individual contact point within a two-dimensional collision manifold.
	|
	| Responsibility:
	|	Stores the world-space position halfway between the contacting surfaces of two shapes, along
	|	with the separation distance measured along the manifold normal. Uses negative separation to
	|	represent penetration depth and zero separation to represent touching surfaces, providing the
	|	contact geometry required by collision response and contact reporting.
	---------------------------------------------------------------------------------------------------*/
	struct ShapeManifoldPoint2D
	{
		Vector2f point{ };											// The contact point, halfway between the two surfaces
		float separation = 0.0f;									// The separation along the normal: negative = overlapping, 0 = just touching
	};

	/*---------------------------------------------------------------------------------------------------
	| ShapeManifold2D
	| ------------------------------------
	| Role:
	|	Encapsulates the contact geometry generated when two two-dimensional shapes touch or overlap.
	|
	| Responsibility:
	|	Stores the collision normal pointing from shape A toward shape B, along with up to two contact
	|	points describing the interaction between their surfaces. Provides the contact count and a
	|	mechanism for resetting the manifold to an empty state, allowing collision detection to produce
	|	a consistent representation of contact geometry for the physics solver and collision reporting.
	---------------------------------------------------------------------------------------------------*/
	struct ShapeManifold2D
	{
		Vector2f normal{ };											// The normal points from shape A toward shape B
		int pointCount = 0;											// The number of contact points (0, 1, or 2)
		ShapeManifoldPoint2D points[2];								// The contact points, if any

		/*------------------------------------------------------
		| --- Clear: Resets the manifold to an empty state --- |
		------------------------------------------------------*/
		void Clear() noexcept
		{
			normal = Vector2f{ 0.0f, 0.0f };
			pointCount = 0;
			points[0] = ShapeManifoldPoint2D{ };
			points[1] = ShapeManifoldPoint2D{ };
		}
	};

	/*---------------------------------------------------------------------------------------------------
	| ShapeManifold2DQueries
	| ------------------------------------
	| Role:
	|	Provides collision detection operations for generating contact manifolds between supported
	|	two-dimensional shapes.
	|
	| Responsibility:
	|	Determines whether two supported shapes are touching or overlapping and computes their contact
	|	normal, contact points, and separation distances. Supports circle-circle, polygon-circle, and
	|	convex polygon-polygon interactions, accounting for shape rounding radii and generating up to
	|	two contact points through geometric tests and edge clipping. Operates directly on world-space
	|	shape geometry without requiring colliders, rigid bodies, or scene objects.
	---------------------------------------------------------------------------------------------------*/
	namespace ShapeManifold2DQueries
	{
		bool Collide(const ShapeView2D& shapeA, const ShapeView2D& shapeB, ShapeManifold2D& manifold);				// Computes the contact manifold for two shapes, if they touch or overlap
	}
}