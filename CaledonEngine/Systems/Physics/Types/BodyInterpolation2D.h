/*------------------------------
| File: BodyInterpolation2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include <cstdint>

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| BodyInterpolation2D
	| ------------------------------------
	| Role:
	|	Defines the interpolation modes used to control how RigidBody2D movement is presented between
	|	physics simulation steps.
	|
	| Responsibility:
	|	Provides options for disabling movement smoothing, interpolating between previous physics
	|	states to estimate the current rendered position, or extrapolating from the latest physics state
	|	to estimate a future position. Allows rigid bodies to control how their simulated movement is
	|	visually synchronized with the rendering frame rate.
	---------------------------------------------------------------------------------------------------*/
	enum class BodyInterpolation2D : uint8_t
	{
		None,						// Do not apply any smoothing to the object's movement
		Interpolate,				// Smooth movement based on the object's positions in previous frames
		Extrapolate					// Smooth an object's movement based on an estimate of its position in the next frame
	};
}