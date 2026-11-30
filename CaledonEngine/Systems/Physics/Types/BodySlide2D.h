/*------------------------------
| File: BodySlide2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include "Systems/Physics/Queries/ColliderHit2D.h"
#include "Systems/Physics/Types/SlideResults2D.h"
#include "Utilities/Math/Vector2.h"

#include <functional>

// References
// * Quake style "collide and slide": Kasper Fauerby, "Improved Collision detection and Response" (2003) - project the leftover movement on the hit plane and repeat

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| SlideCastFunction
	| ------------------------------------
	| Role:
	|	Defines the callback interface used by BodySlide2D to perform collision casts during
	|	collision-aware movement.
	|
	| Responsibility:
	|	Provides a callable interface for casting a collider from a specified position along a
	|	direction for a given distance, returning whether a collision was detected and populating
	|	the associated ColliderHit2D result. Allows BodySlide2D to perform collision detection
	|	without depending directly on a collider, physics scene, or specific casting implementation.
	---------------------------------------------------------------------------------------------------*/
	using SlideCastFunction = std::function<bool(const Vector2f& position, const Vector2f& direction,				// The function to cast a collider in a direction, returning true if it hit something
		float distance, ColliderHit2D& hit)>;

	/*---------------------------------------------------------------------------------------------------
	| SlideInput2D
	| ------------------------------------
	| Role:
	|	Collects the movement parameters and surface-handling settings required to calculate
	|	collision-aware sliding for a two-dimensional body.
	|
	| Responsibility:
	|	Provides the starting position, velocity, timestep, gravity, and iteration limit used to
	|	determine the body's movement. Defines the gravity-slip angle, surface-slide angle, surface
	|	anchor, reference up direction, and collision skin distance used to control how movement
	|	responds to nearby surfaces and slopes. Supplies the configuration required by BodySlide2D
	|	to calculate a resulting position and remaining movement without depending on RigidBody2D
	|	or scene objects.
	---------------------------------------------------------------------------------------------------*/
	struct SlideInput2D
	{
		Vector2f position{ };																						// Where the body starts
		Vector2f velocity{ };																						// The velocity of the movement, in units per second
		float deltaTime = 0.0f;																						// The time the velocity is applied for
		Vector2f gravity{ };																						// Added as a final movement (gravity * deltaTime)
		float gravitySlipAngle = 90.0f;																				// The body slips from a gravity contact on surfaces steeper than this (degrees), if no movement was requested
		int maxIterations = 3;																						// How many casts a slide may use
		Vector2f surfaceAnchor{ };																					// The direction and distance to look for a surface nearby, after the movement
		float surfaceSlideAngle = 90.0f;																			// A surface shallower than this (degrees) lets the movement slide along it
		Vector2f surfaceUp{ 0.0f, 1.0f };																			// The direction angles are measured against
		float skin = 0.005f;																						// The gap left between the body and a surface it stops at
	};

	/*---------------------------------------------------------------------------------------------------
	| BodySlide2D
	| ------------------------------------
	| Role:
	|	Provides collision-aware movement calculations for two-dimensional bodies using a
	|	collide-and-slide approach.
	|
	| Responsibility:
	|	Calculates a body's movement through iterative collision casts, adjusting the remaining
	|	movement to slide along contacted surfaces rather than move through them. Accounts for
	|	gravity, collision skin distance, iteration limits, and configurable slope behavior, including
	|	sliding along surfaces and anchoring to nearby ground. Uses a supplied cast callback to
	|	perform collision detection and produces the resulting movement position and velocity
	|	information without requiring direct access to rigid bodies or physics scenes.
	---------------------------------------------------------------------------------------------------*/
	namespace BodySlide2D
	{
		void Compute(const SlideInput2D& input, const SlideCastFunction& cast, SlideResults2D& results);			// Computes the final position and remaining velocity of a body after sliding along surfaces
	}
}