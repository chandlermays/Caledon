/*------------------------------
| File: CompositeOperation.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include <cstdint>

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| CompositeOperation
	| ------------------------------------
	| Role:
	|	Defines the geometric operation used to combine or modify shapes when generating composite
	|	collider geometry.
	|
	| Responsibility:
	|	Provides operation identifiers for leaving collider geometry independent, combining shapes
	|	through a union, retaining intersecting regions, subtracting geometry, or producing a
	|	symmetric difference. Establishes the intended Boolean operation used by CompositeCollider2D
	|	when generating composite geometry from multiple collider shapes.
	---------------------------------------------------------------------------------------------------*/
	enum class CompositeOperation : uint8_t
	{
		None,								// No composite operation is performed; the collider acts independently
		Merge,								// Combines shapes together using a Boolean OR operation (union), dissolving overlapping interior boundaries
		Intersect,							// Retains only the overlapping region common to the combined shapes (Boolean AND)
		Difference,							// Subtracts one shape's area from another or from the composite result (Boolean NOT)
		Flip								// Composes geometry using a Boolean XOR operation (symmetric difference), excluding areas where shapes overlap
	};
}