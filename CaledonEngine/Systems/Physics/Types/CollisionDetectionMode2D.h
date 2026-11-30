/*------------------------------
| File: CollisionDetectionMode2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include <cstdint>

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| CollisionDetectionMode2D
	| ------------------------------------
	| Role:
	|	Defines the collision detection strategy used to determine how a RigidBody2D detects
	|	collisions during movement.
	|
	| Responsibility:
	|	Provides options for detecting collisions at the body's resulting position after a simulation
	|	movement or continuously along its path of travel. Allows rigid bodies to select between
	|	discrete collision detection and continuous collision detection to address different movement
	|	speeds and collision detection requirements.
	---------------------------------------------------------------------------------------------------*/
	enum class CollisionDetectionMode2D : uint8_t
	{
		Discrete,					// When a RigidBody2D moves, only collisions at the new position are detected
		Continuous					// Ensures that all collisions are detected when a RigidBody2D moves
	};
}