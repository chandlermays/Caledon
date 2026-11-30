/*------------------------------
| File: ForceMode2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include <cstdint>

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| ForceMode2D
	| ------------------------------------
	| Role:
	|	Defines how forces are applied to a RigidBody2D through its force application interface.
	|
	| Responsibility:
	|	Provides options for applying a continuous force that influences a body's acceleration
	|	over the simulation step or applying an instantaneous impulse that directly changes its
	|	velocity. Allows RigidBody2D to distinguish between force-based and impulse-based
	|	movement control when processing applied forces.
	---------------------------------------------------------------------------------------------------*/
	enum class ForceMode2D : uint8_t
	{
		Force,			// Add a force to the RigidBody2D, using its mass
		Impulse			// Add an instant force impulse to the RigidBody2D, using its mass
	};
}