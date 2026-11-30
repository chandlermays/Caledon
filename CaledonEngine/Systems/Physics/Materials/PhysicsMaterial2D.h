/*------------------------------
| File: PhysicsMaterial2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "PhysicsMaterialCombine2D.h"

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| PhysicsMaterial2D
	| ------------------------------------
	| Role:
	|	Defines the friction and bounciness properties used to determine the physical response between
	|	interacting Collider2D Components.
	|
	| Responsibility:
	|	Maintains the coefficients of friction and bounciness, along with their respective combine
	|	modes, allowing surface properties to be configured and shared between colliders and rigid
	|	bodies. Provides access to and modification of these properties, as well as a mechanism for
	|	calculating the effective friction or bounciness between two materials based on their
	|	combination rules. Supports shared material instances to maintain consistent surface
	|	properties across collision interactions.
	---------------------------------------------------------------------------------------------------*/
	class PhysicsMaterial2D
	{
	private:
		float m_friction;																													// Coefficient of friction; controls how much a collision response reduces velocity. 0 = no friction, higher values produce increasing friction
		float m_bounciness;																													// Coefficient of restitution; controls how "elastic" a collision response is. 0 = no bounce, 1 = perfectly elastic

		PhysicsMaterialCombine2D m_frictionCombine;																							// Determines how the effective friction is calculated when two Collider2D come into contact. Defaults to Mean, which allows either Collider2D to reduce friction toward zero (e.g. anything slides on ice)
		PhysicsMaterialCombine2D m_bounceCombine;																							// Determines how the effective bounciness is calculated when two Collider2D come into contact. Defaults to Maximum, which allows either Collider2D to maximize bounciness (e.g. a very bouncy ball always remains very bouncy)

	public:
		PhysicsMaterial2D();																												// Constructor: default friction/bounciness with default combine modes
		PhysicsMaterial2D(float friction, float bounciness);																				// Constructor: constructs a PhysicsMaterial2D with the given friction and bounciness, using default combine modes
		~PhysicsMaterial2D() = default;																										// Destructor

		float GetFriction() const noexcept													{ return m_friction; }							// Returns the coefficient of friction
		void SetFriction(float friction) noexcept											{ m_friction = friction; }						// Sets the coefficient of friction

		float GetBounciness() const noexcept												{ return m_bounciness; }						// Returns the coefficient of restitution
		void SetBounciness(float bounciness) noexcept										{ m_bounciness = bounciness; }					// Sets the coefficient of restitution

		PhysicsMaterialCombine2D GetFrictionCombine() const noexcept						{ return m_frictionCombine; }					// Returns the combine mode used when calculating effective friction
		void SetFrictionCombine(PhysicsMaterialCombine2D combine) noexcept					{ m_frictionCombine = combine; }				// Sets the combine mode used when calculating effective friction

		PhysicsMaterialCombine2D GetBounceCombine() const noexcept							{ return m_bounceCombine; }						// Returns the combine mode used when calculating effective bounciness
		void SetBounceCombine(PhysicsMaterialCombine2D combine) noexcept					{ m_bounceCombine = combine; }					// Sets the combine mode used when calculating effective bounciness

		static float GetCombinedValues(float valueA, float valueB,																			// Returns the effective friction or bounciness value used in the collision response between two Collider2D
			PhysicsMaterialCombine2D combineA, PhysicsMaterialCombine2D combineB);	
	};
}