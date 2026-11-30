/*------------------------------
| File: GenerationType.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include <cstdint>

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| GenerationType
	| ------------------------------------
	| Role:
	|	Defines when CompositeCollider2D regenerates its composite geometry in response to changes
	|	in its source colliders.
	|
	| Responsibility:
	|	Provides options for automatically regenerating composite geometry immediately when source
	|	collider geometry changes or deferring regeneration until explicitly requested. Allows
	|	CompositeCollider2D to control the timing of geometry generation according to the configured
	|	update behavior.
	---------------------------------------------------------------------------------------------------*/
	enum class GenerationType : uint8_t
	{
		Synchronous,				// Update synchronously immediately when a Collider used by the Composite Collider changes
		Manual						// Do not automatically update when a Collider used by the Composite Collider changes
	};
}