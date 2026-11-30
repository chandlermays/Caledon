/*------------------------------
| File: PhysicsMaterialCombine2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| PhysicsMaterialCombine2D
	| ------------------------------------
	| Role:
	|	Defines the algorithms used to combine friction and bounciness values from two PhysicsMaterial2D
	|	instances during collision response.
	|
	| Responsibility:
	|	Provides the available combination modes for calculating effective friction and bounciness
	|	between interacting materials. Establishes the precedence of combination modes when the two
	|	materials specify different rules, allowing the physics system to determine which algorithm
	|	is used to calculate the resulting surface properties.
	---------------------------------------------------------------------------------------------------*/
	enum class PhysicsMaterialCombine2D
	{
		Average,				// Uses an Average algorithm when combining friction or bounciness
		Mean,					// Uses a Geometric Mean algorithm when combining friction or bounciness
		Multiply,				// Uses a Multiply algorithm when combining friction or bounciness i.e. the product of the two values is used
		Minimum,				// Uses a Minimum algorithm when combining friction or bounciness i.e. the minimum of the two values is used
		Maximum					// Uses a Maximum algorithm when combining friction or bounciness i.e. the maximum of the two values is used
	};
}