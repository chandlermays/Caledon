/*------------------------------
| File: SlideResults2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include "Systems/Physics/Queries/ColliderHit2D.h"
#include "Utilities/Math/Vector2.h"

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| SlideResults2D
	| ------------------------------------
	| Role:
	|	Encapsulates the results produced by RigidBody2D sliding movement within the two-dimensional
	|	physics system.
	|
	| Responsibility:
	|	Stores the calculated target position, remaining velocity that could not be applied during
	|	movement, and the number of iterations performed by the sliding calculation. Records collision
	|	information associated with surfaces encountered during sliding movement and surface anchoring
	|	or gravity-induced contact, allowing callers to inspect the movement outcome and respond to
	|	the detected surfaces or adjust subsequent movement configuration.
	---------------------------------------------------------------------------------------------------*/
	struct SlideResults2D
	{
		int iterationsUsed;									// The number of iterations used when performing a Slide
		Vector2f position;									// The position that was calculated as a target position to move to when performing a Slide
		Vector2f remainingVelocity;							// The remaining velocity that couldn't be used when performing a Slide
		ColliderHit2D slideHit;								// When a slide along a surface occurs, the slide may hit a surface tangent to the movement
		ColliderHit2D surfaceHit;							// If the movement anchors to a surface or if graviy causes a contact with the surface

		/*------------------------------------------------------------------------
		| --- Constructor: Constructs the SlideResults2D with default values --- |
		------------------------------------------------------------------------*/
		constexpr SlideResults2D()
			: iterationsUsed{ 0 }
			, position{}
			, remainingVelocity{ }
			, slideHit{ }
			, surfaceHit{ }
		{ }
	};
}