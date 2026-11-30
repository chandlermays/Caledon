/*------------------------------
| File: ContactPoint2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include "Utilities/Math/Vector2.h"

namespace CaledonEngine
{
	class Collider2D;
	class RigidBody2D;

	/*---------------------------------------------------------------------------------------------------
	| ContactPoint2D
	| ------------------------------------
	| Role:
	|	Represents an individual point of contact between two Collider2D Components during a two-
	|	dimensional physics collision.
	|
	| Responsibility:
	|	Provides access to the colliders and associated rigid bodies involved in the contact, along
	|	with the contact point's world-space position, normal, relative velocity, and separation.
	|	Stores the effective friction and bounciness, as well as the normal and tangent impulses
	|	applied at the contact point. Allows collision callbacks to enable or disable individual
	|	contact points, controlling whether they participate in the collision response. Maintains
	|	non-owning references to scene objects that are valid only for the duration of the callback.
	---------------------------------------------------------------------------------------------------*/
	struct ContactPoint2D
	{
		Collider2D* pCollider = nullptr;													// The incoming Collider2D involved in this ContactPoint2D
		Collider2D* pOtherCollider = nullptr;												// The other Collider2D involved in this ContactPoint2D

		RigidBody2D* pRigidBody = nullptr;													// The incoming RigidBody2D involved in this ContactPoint2D
		RigidBody2D* pOtherRigidBody = nullptr;												// The other RigidBody2D involved in this ContactPoint2D

		Vector2f normal{};																	// The normal vector that is perpendicular to the surface or the incoming Collider2D at the contact point
		Vector2f point{};																	// The point of contact between two Collider2D in world space
		Vector2f relativeVelocity{};														// The difference in velocity between two moving and rotating Collider2D at the contact point

		float bounciness = 0.0f;															// The effective bounciness used for this ContactPoint2D
		float friction = 0.0f;																// The effective friction used for this ContactPoint2D
		float normalImpulse = 0.0f;															// The impulse applied at this ContactPoint2D along the normal vector
		float separation = 0.0f;															// The distance between the two Collider2D at this ContactPoint2D
		float tangentImpulse = 0.0f;														// The impulse applied at this ContactPoint2D along the tangent vector (perpendicular to the normal)

		bool enabled = true;																// Indicates whether this ContactPoint2D is enabled (can be disabled in callbacks to ignore the contact)
	};
}