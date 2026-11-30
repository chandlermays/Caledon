/*------------------------------
| File: BodyType2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include <cstdint>

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| BodyType2D
	| ------------------------------------
	| Role:
	|	Defines the physical behavior classification of a RigidBody2D within the two-dimensional
	|	physics system.
	|
	| Responsibility:
	|	Provides body types that determine how rigid bodies respond to forces and gravity, whether
	|	their movement is driven by simulation or explicit control, and how they interact with other
	|	body types during collision detection and contact processing. Distinguishes between dynamic
	|	bodies that respond to physical forces, kinematic bodies whose movement is controlled
	|	explicitly, and static bodies intended to remain stationary. Establishes the interaction rules
	|	used by the physics system to determine collision and trigger behavior between body types.
	---------------------------------------------------------------------------------------------------*/
	enum class BodyType2D : uint8_t
	{
		// Reacts to gravity and applied forces. Should be moved using forces and never repositioned
		// explicitly. Collides with all other body types. When an attached Collider2D is set to trigger,
		// it will always produce a trigger for any Collider2D attached to all other body types.
		Dynamic,

		// Stops the RigidBody2D from reacting to gravity or applied forces. Can be moved by setting its
		// linearVelocity/angularVelocity or by being repositioned explicitly. Will only collide with a
		// Dynamic body type. When an attached Collider2D is set to trigger, it will always produce a
		// trigger for any Collider2D attached to all other body types.
		Kinematic,

		// Stops the RigidBody2D from reacting to gravity or applied forces. Should never be repositioned
		// explicitly - it is designed to never move. Will only collide with a Dynamic body type. When an
		// attached Collider2D is set to trigger, it will always produce a trigger for any Collider2D
		// attached to a Dynamic or Kinematic body type.
		Static
	};
}