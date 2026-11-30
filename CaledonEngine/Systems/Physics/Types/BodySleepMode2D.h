/*------------------------------
| File: BodySleepMode2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include <cstdint>

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| BodySleepMode2D
	| ------------------------------------
	| Role:
	|	Defines the initial sleep behavior and sleep eligibility of a RigidBody2D within the
	|	two-dimensional physics system.
	|
	| Responsibility:
	|	Provides options for preventing a rigid body from entering the sleeping state, initializing
	|	it in an awake state, or initializing it asleep until disturbed. Allows rigid bodies to control
	|	whether they participate in continuous physics simulation or can become inactive to reduce
	|	unnecessary processing.
	---------------------------------------------------------------------------------------------------*/
	enum class BodySleepMode2D : uint8_t
	{
		NeverSleep,					// The Rigidbody2D is exempt from going to sleep, maintaining continuous simulation tracking regardless of motion or forces
		StartAwake,					// The Rigidbody2D begins in an active, awake state upon initialization
		StartAsleep					// The Rigidbody2D begins in a sleeping state upon initialization to optimize performance until disturbed
	};
}