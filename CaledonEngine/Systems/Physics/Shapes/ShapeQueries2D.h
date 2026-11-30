/*------------------------------
| File: ShapeQueries2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include "Systems/Physics/Shapes/PhysicsShapeType2D.h"
#include "Utilities/Math/Vector2.h"

#include <span>

namespace CaledonEngine
{
	class PhysicsShapeGroup2D;

	/*---------------------------------------------------------------------------------------------------
	| SegmentClosestPoints2D
	| ------------------------------------
	| Role:
	|	Encapsulates the closest pair of points calculated between two line segments in two-dimensional
	|	space.
	|
	| Responsibility:
	|	Stores the normalized segment parameters identifying the closest positions along each segment,
	|	along with the corresponding points on both segments. Provides the geometric result used by
	|	shape-distance calculations and other queries that require the shortest distance between
	|	line segments.
	---------------------------------------------------------------------------------------------------*/
	struct SegmentClosestPoints2D																														// The closest pair of points on two segments
	{
		float s = 0.0f;																																	// Parameter of pointOnFirst along the first segment (0 at p1, 1 at q1)
		float t = 0.0f;																																	// Parameter of pointOnSecond along the second segment (0 at p2, 1 at q2)
		Vector2f pointOnFirst{ };																														// The closest point on the first segment (p1 -> q1)
		Vector2f pointOnSecond{ };																														// The closest point on the second segment (p2 -> q2)
	};

	/*---------------------------------------------------------------------------------------------------
	| ShapeView2D
	| ------------------------------------
	| Role:
	|	Provides a lightweight, non-owning view of a physics shape for use by two-dimensional geometry
	|	queries.
	|
	| Responsibility:
	|	Describes a shape through its geometric type, a read-only span of vertices representing its
	|	core geometry, and its collision or rounding radius. Provides a common representation for
	|	geometry operations without requiring access to the owning PhysicsShapeGroup2D, collider,
	|	rigid body, or scene. Relies on the underlying vertex storage remaining valid for the lifetime
	|	of the view.
	---------------------------------------------------------------------------------------------------*/
	struct ShapeView2D																																	// Lightweight read-only view of a physics shape for geometry queries
	{
		PhysicsShapeType2D type = PhysicsShapeType2D::Circle;																							// The type classification of the shape
		std::span<const Vector2f> vertices{ };																											// Vertex span representing the core geometry of the shape
		float radius = 0.0f;																															// Collision skin or rounding radius of the shape
	};

	/*---------------------------------------------------------------------------------------------------
	| ShapeRayHit2D
	| ------------------------------------
	| Role:
	|	Encapsulates the intersection details returned when a raycast detects a physics shape.
	|
	| Responsibility:
	|	Stores the distance traveled along the ray before intersection, the world-space point on the
	|	shape's surface where the ray hits, and the outward-facing surface normal at that location.
	|	Provides the geometric hit information returned by ShapeQueries2D for use by physics queries
	|	and collision-aware movement.
	---------------------------------------------------------------------------------------------------*/
	struct ShapeRayHit2D																																// Result data returned when a ray intersects a shape view
	{
		float distance = 0.0f;																															// Distance along the ray where the intersection occurred
		Vector2f point{ };																																// World-space point where the ray hit the shape surface
		Vector2f normal{ };																																// Outward-facing surface normal at the hit point
	};

	/*---------------------------------------------------------------------------------------------------
	| ShapeQueries2D
	| ------------------------------------
	| Role:
	|	Provides foundational geometric queries and shape-validation operations for supported
	|	two-dimensional physics shapes.
	|
	| Responsibility:
	|	Creates lightweight shape views from PhysicsShapeGroup2D geometry and validates supported
	|	shape configurations, including circles, convex polygons, capsules, and individual edge
	|	segments. Provides point-overlap, shape-overlap, closest-perimeter-point, segment closest-point,
	|	and raycast operations using world-space geometry and rounding radii. Establishes the shared
	|	geometric query functionality used by higher-level physics operations without depending on
	|	colliders, rigid bodies, scenes, or collision layers.
	---------------------------------------------------------------------------------------------------*/
	namespace ShapeQueries2D
	{
		ShapeView2D MakeView(const PhysicsShapeGroup2D& shapeGroup, int shapeIndex);																	// Creates a ShapeView2D descriptor for a specific shape index within a shape group
		bool IsConvexCounterClockwise(std::span<const Vector2f> vertices);																				// Validates whether a given vertex collection forms a convex, counter-clockwise polygon
		bool IsSupported(const ShapeView2D& shape);																										// Checks if a shape view configuration is fully supported by the query pipeline

		bool OverlapPoint(const ShapeView2D& shape, const Vector2f& point);																				// Tests whether a world-space point overlaps the interior or boundary of a shape
		bool ClosestPointOnPerimeter(const ShapeView2D& shape, const Vector2f& point, Vector2f& result);												// Finds the point on the outer perimeter of a shape closest to a target reference position
		SegmentClosestPoints2D ClosestPointsOfSegments(const Vector2f& p1, const Vector2f& q1, const Vector2f& p2, const Vector2f& q2) noexcept;		// Finds the closest points on two line segments

		bool Raycast(const ShapeView2D& shape, const Vector2f& origin, const Vector2f& direction,
			float maxDistance, bool hitIfStartsInside, ShapeRayHit2D& hit);																				// Casts a ray against a shape view and populates hit details upon intersection

		bool Overlap(const ShapeView2D& shapeA, const ShapeView2D& shapeB);																				// Tests whether two shape views intersect or touch each other
	}
}