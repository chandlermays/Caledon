/*------------------------------
| File: CapsuleDirection2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include <cstdint>

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| CapsuleDirection2D
	| ------------------------------------
	| Role:
	|	Defines the orientation of a capsule-shaped collider within the two-dimensional physics
	|	system.
	|
	| Responsibility:
	|	Specifies whether the capsule's straight section and rounded ends are arranged horizontally
	|	or vertically, allowing CapsuleCollider2D to generate collision geometry according to the
	|	configured orientation.
	---------------------------------------------------------------------------------------------------*/
	enum class CapsuleDirection2D : uint8_t
	{
		Horizontal,						// The capsule sides extend horizontally
		Vertical						// The capsule sides extend vertically
	};
}