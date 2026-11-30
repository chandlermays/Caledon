/*------------------------------
| File: BodyIntegration2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include "Utilities/Math/Vector2.h"

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| BodyVelocityInput2D
	| ------------------------------------
	| Role:
	|	Collects the physical properties and applied forces required to calculate a rigid body's
	|	velocity changes during a two-dimensional simulation step.
	|
	| Responsibility:
	|	Provides the current linear and angular velocities, acceleration, applied force and torque,
	|	inverse mass and inertia, damping coefficients, and maximum translation and rotation speeds.
	|	Supplies the input data required by BodyIntegration2D to calculate updated velocities without
	|	depending on RigidBody2D, colliders, or scene objects.
	---------------------------------------------------------------------------------------------------*/
	struct BodyVelocityInput2D
	{
		Vector2f linearVelocity{ };																		// The current velocity of the center of mass
		float angularVelocity = 0.0f;																	// The current spin in degrees per second

		Vector2f acceleration{ };																		// The acceleration to add this step (gravity * gravityScale, from the scene)
		Vector2f force{ };																				// The force applied since the last step
		float torque = 0.0f;																			// The torque applied since the last step
		float inverseMass = 0.0f;																		// 1 / mass (0 means the body cannot be pushed by forces)
		float inverseInertia = 0.0f;																	// 1 / inertia (0 means the body cannot be spun by torque)

		float linearDamping = 0.0f;																		// How quickly the linear velocity fades out (per second)
		float angularDamping = 0.0f;																	// How quickly the spin fades out (per second)
		float maxTranslationSpeed = 0.0f;																// The speed limit in world units per second (0 or less = no limit)
		float maxRotationSpeed = 0.0f;																	// The spin limit in degrees per second (0 or less = no limit)
	};

	/*---------------------------------------------------------------------------------------------------
	| BodyIntegration2D
	| ------------------------------------
	| Role:
	|	Provides velocity integration calculations for two-dimensional rigid body simulation.
	|
	| Responsibility:
	|	Updates linear and angular velocities using applied forces, torque, acceleration, inverse mass,
	|	inverse inertia, and damping. Applies configurable translation and rotation speed limits to
	|	prevent excessive movement during simulation. Uses semi-implicit Euler integration, updating
	|	velocity before it is used for positional movement, and provides an independent damping
	|	calculation for velocity decay. Operates exclusively on motion data without requiring rigid
	|	bodies, colliders, or scene objects.
	---------------------------------------------------------------------------------------------------*/
	namespace BodyIntegration2D
	{
		float ApplyDamping(float velocity, float damping, float deltaTime) noexcept;					// Applies an exponential-like velocity decay based on damping and deltaTime
		void IntegrateVelocity(const BodyVelocityInput2D& input, float deltaTime,						// Updates linear and angular velocity using forces, damping, and speed caps
			Vector2f& linearVelocity, float& angularVelocity);
	}
}