/*------------------------------
| File: Contact2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include "Systems/Physics/Shapes/ShapeManifold2D.h"
#include "Utilities/Math/Vector2.h"

#include <cstddef>
#include <functional>

namespace CaledonEngine
{
	class Collider2D;

	/*---------------------------------------------------------------------------------------------------
	| ContactKey2D
	| ------------------------------------
	| Role:
	|	Defines the unique identifier for a tracked contact between two collider shapes within the
	|	Physics2D system.
	|
	| Responsibility:
	|	Identifies a contact through the collider pair and their respective shape indices, allowing
	|	the physics system to distinguish individual shape interactions between colliders and match
	|	contacts across simulation steps. Provides equality comparison for determining whether two
	|	keys represent the same contact.
	---------------------------------------------------------------------------------------------------*/
	struct ContactKey2D
	{
		const Collider2D* pColliderA = nullptr;																		// The first collider
		const Collider2D* pColliderB = nullptr;																		// The second collider
		int shapeIndexA = 0;																						// Which shape of A
		int shapeIndexB = 0;																						// Which shape of B

		bool operator==(const ContactKey2D& other) const noexcept													// Returns whether both keys name the same shape pair
		{
			return pColliderA == other.pColliderA && pColliderB == other.pColliderB && shapeIndexA == other.shapeIndexA && shapeIndexB == other.shapeIndexB;
		}
	};

	/*---------------------------------------------------------------------------------------------------
	| ContactKey2DHash
	| ------------------------------------
	| Role:
	|	Provides a hash function for ContactKey2D to support hashed container storage and lookup.
	|
	| Responsibility:
	|	Combines the collider references and shape indices contained within a ContactKey2D into a
	|	hash value, allowing contact keys to be used with hash-based containers such as std::unordered_map
	|	and std::unordered_set.
	---------------------------------------------------------------------------------------------------*/
	struct ContactKey2DHash
	{
		std::size_t operator()(const ContactKey2D& key) const noexcept												// Combines the key's fields into one hash
		{
			std::size_t hash = std::hash<const void*>{}(key.pColliderA);
			hash = hash * 31u + std::hash<const void*>{}(key.pColliderB);
			hash = hash * 31u + static_cast<std::size_t>(key.shapeIndexA);
			hash = hash * 31u + static_cast<std::size_t>(key.shapeIndexB);
			return hash;
		}
	};

	/*---------------------------------------------------------------------------------------------------
	| Contact2D
	| ------------------------------------
	| Role:
	|	Represents a tracked contact between two collider shapes within the PhysicsScene2D collision
	|	and simulation pipeline.
	|
	| Responsibility:
	|	Identifies a shape pair through its associated colliders and shape indices, allowing contacts
	|	to be matched across physics steps. Stores contact state, including whether the contact is a
	|	trigger or newly established, the contact manifold, point velocities, combined friction and
	|	bounciness, and the accumulated normal and tangent impulses used by the contact solver.
	|	Provides a contact key and hashing support for identifying and managing tracked contacts.
	---------------------------------------------------------------------------------------------------*/
	struct Contact2D
	{
		Collider2D* pColliderA = nullptr;																			// The first collider (registered before B)
		Collider2D* pColliderB = nullptr;																			// The second collider
		int shapeIndexA = 0;																						// Which shape of A is touching
		int shapeIndexB = 0;																						// Which shape of B is touching

		bool isTrigger = false;																						// Whether this is a trigger overlap (no manifold) instead of a solid contact
		bool isNew = false;																							// Whether this contact began in the latest update (it did not exist in the one before)

		ShapeManifold2D manifold{ };																				// The contact geometry (solid contacts only); the normal points from A to B
		Vector2f velocityA[2]{ };																					// The velocity of collider A's body at each manifold point (before the step)
		Vector2f velocityB[2]{ };																					// The velocity of collider B's body at each manifold point (before the step)

		float friction = 0.0f;																						// The friction of the two materials, combined
		float bounciness = 0.0f;																					// The bounciness of the two materials, combined

		float normalImpulse[2]{ };																					// The impulse the solver applied along the normal at each manifold point (also used to warm start the next step)
		float tangentImpulse[2]{ };																					// The friction impulse the solver applied along the surface at each manifold point

		/*---------------------------------------------------------------------------------------------------------------
		| --- GetKey: Returns a key that uniquely identifies this contact (the two colliders and the shape indices) --- |
		---------------------------------------------------------------------------------------------------------------*/
		ContactKey2D GetKey() const noexcept
		{
			return ContactKey2D{ pColliderA, pColliderB, shapeIndexA, shapeIndexB };
		}
	};
}