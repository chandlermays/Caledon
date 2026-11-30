/*------------------------------
| File: PhysicsScene2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include "Systems/Physics/Events/Collision2D.h"
#include "Systems/Physics/Events/Contact2D.h"
#include "Systems/Physics/Events/ContactPoint2D.h"
#include "Systems/Physics/Physics2DSettings.h"
#include "Systems/Physics/Queries/ColliderHit2D.h"
#include "Systems/Physics/Queries/ContactFilter2D.h"
#include "Systems/Physics/Shapes/ShapeQueries2D.h"
#include "Systems/Physics/Types/CapsuleDirection2D.h"
#include "Systems/Physics/Types/ColliderDistance2D.h"
#include "Utilities/Math/Ray2D.h"
#include "Utilities/Math/Vector2.h"

#include <memory>
#include <span>
#include <vector>

namespace CaledonEngine
{
	class Collider2D;
	class RigidBody2D;

	/*---------------------------------------------------------------------------------------------------
	| PhysicsScene2D
	| ------------------------------------
	| Role:
	|	Manages an independent two-dimensional physics simulation, including its registered rigid
	|	bodies, colliders, contacts, and collision queries.
	|
	| Responsibility:
	|	Maintains the physics objects participating in the scene and coordinates their registration,
	|	transform synchronization, collision detection, contact generation, and simulation execution.
	|	Integrates rigid body velocities and positions, resolves contact constraints, manages body
	|	sleeping and wake-up behavior, and dispatches collision and trigger lifecycle callbacks.
	|	Tracks contacts across simulation steps to distinguish between newly created, persistent,
	|	and ended interactions while preserving accumulated impulses for warm starting. Supports
	|	configurable simulation sub-stepping and layer-based simulation filtering. Provides raycasts,
	|	linecasts, shape casts, overlap queries, closest-point calculations, and collider distance
	|	queries through its registered colliders. Supports deferred registration of bodies and
	|	colliders during simulation to prevent modifications to active iteration sequences, and
	|	synchronizes collider geometry when transforms change outside active simulation.
	---------------------------------------------------------------------------------------------------*/
	class PhysicsScene2D final
	{
	private:
		std::vector<Collider2D*> m_registeredColliders;																											// Collection of all active Collider2Ds registered to this PhysicsScene2D
		std::vector<RigidBody2D*> m_registeredBodies;																											// Collection of all active RigidBody2Ds registered to this PhysicsScene2D
		std::vector<Collider2D*> m_pendingColliders;																											// Collider2Ds added during a step (e.g. from a collision callback), registered when the step ends
		std::vector<RigidBody2D*> m_pendingBodies;																												// RigidBody2Ds added during a step, registered when the step ends

		std::vector<Contact2D> m_contacts;																														// The contacts of the latest step (solid contacts and trigger overlaps), ordered by collider registration order
		std::vector<Contact2D> m_endedContacts;																													// The contacts that existed in the step before but not in the latest one

		std::unique_ptr<Collision2D> m_pCollisionScratch;																										// The one Collision2D that is reused for every callback when reuseCollisionCallbacks is on

		std::vector<std::pair<Collider2D*, Collider2D*>> m_ignoredPairs;																						// Collider pairs whose collisions are to be ignored
		const Physics2DSettings* m_pSettings;																													// The shared physics settings

		int m_subStepCount;																																		// The number of simulation sub-steps that occurred during the last physics step
		float m_subStepLostTime;																																// The amount of simulation time lost due to hitting the max allowed sub-steps
		bool m_isValid;																																			// Indicates whether this PhysicsScene2D is valid and operational
		bool m_isStepping;																																		// Whether Simulate is running (its lists must not change until it ends)

		void RegisterPending();																																	// Registers the Collider2Ds and RigidBody2Ds that were added during the step
		bool IsRegistered(const Collider2D* pCollider) const;																									// Returns whether the given Collider2D is registered to this PhysicsScene2D
		void UpdateContacts(int simulationLayers);																												// Finds which shapes touch (brute force) and compares them with the previous step so contacts begin, persist or end
		void WakeTouchingBodies();																																// Wakes the bodies that just lost a contact and any sleeping body that an awake body is touching
		void UpdateSleeping(float deltaTime, int simulationLayers);																								// Groups touching bodies into islands and puts an island to sleep once all of its bodies have been still for timeToSleep
		void DispatchContactEvents();																															// Calls the collision and trigger callbacks (Enter, Stay and Exit) for the contacts of the latest step

		void QueryRay(const Vector2f& origin, const Vector2f& direction, float distance, float castRadius,														// Casts a ray (thickened by castRadius) and records the nearest hit of each Collider2D, nearest first
			const ContactFilter2D& contactFilter, std::vector<ColliderHit2D>& hits) const;

		int QueryOverlaps(std::span<const ShapeView2D> queryShapes, const ContactFilter2D& contactFilter,														// Collects the colliders that overlap any of the query shapes, skipping the source and anything the ContactFilter2D rejects
			const Collider2D* pSource, std::vector<Collider2D*>& results) const;

		void QueryShapeCast(std::span<const ShapeView2D> movingShapes, const Vector2f& reference, const Vector2f& direction, float distance,					// Sweeps the moving shapes along a direction and records the nearest hit of each Collider2D, nearest first
			const ContactFilter2D& contactFilter, const Collider2D* pSource, bool ignoreSiblingColliders, std::vector<ColliderHit2D>& hits) const;

	public:
		explicit PhysicsScene2D(const Physics2DSettings& settings);																								// Constructor
		~PhysicsScene2D() = default;																															// Destructor
		PhysicsScene2D(const PhysicsScene2D&) = delete;																											// Prevent copy-construction
		PhysicsScene2D& operator=(const PhysicsScene2D&) = delete;																								// Prevent copy-assignment
		PhysicsScene2D(PhysicsScene2D&&) = delete;																												// Prevent move-construction
		PhysicsScene2D& operator=(PhysicsScene2D&&) = delete;																									// Prevent move-assignment

		const Physics2DSettings& GetSettings() const noexcept				{ return *m_pSettings; }															// Returns the shared physics settings this PhysicsScene2D simulates with

		int GetSubStepCount() const noexcept								{ return m_subStepCount; }															// Returns the number of simulation sub-steps from the last step
		float GetSubStepLostTime() const noexcept							{ return m_subStepLostTime; }														// Returns the amount of simulation time lost during sub-stepping

		int GetColliderCount() const noexcept								{ return static_cast<int>(m_registeredColliders.size()); }							// Returns the total number of registered Collider2D in this PhysicsScene2D
		int GetBodyCount() const noexcept									{ return static_cast<int>(m_registeredBodies.size()); }								// Returns the total number of registered RigidBody2D in this PhysicsScene2D

		bool IsEmpty() const noexcept										{ return m_registeredColliders.empty() && m_registeredBodies.empty(); }				// Checks whether this PhysicsScene2D contains any Collider2D or RigidBody2D
		bool IsValid() const noexcept										{ return m_isValid; }																// Checks whether this PhysicsScene2D is valid and active
		void Invalidate() noexcept											{ m_isValid = false; }																// Marks this PhysicsScene2D as invalid

		bool AddCollider(Collider2D* pCollider);																												// Adds a Collider2D to this PhysicsScene2D
		bool RemoveCollider(Collider2D* pCollider);																												// Removes a Collider2D from this PhysicsScene2D
		bool AddRigidBody2D(RigidBody2D* pRigidBody2D);																											// Adds a RigidBody2D to this PhysicsScene2D
		bool RemoveRigidBody2D(RigidBody2D* pRigidBody2D);																										// Removes a RigidBody2D from this PhysicsScene2D
		void WakeAllBodies() noexcept;																															// Wakes every registered RigidBody2D in this PhysicsScene2D

		bool GetIgnoreCollision(const Collider2D* pCollider1, const Collider2D* pCollider2) const;																// Checks whether collision between two Collider2D are to be ignored
		void SetIgnoreCollision(Collider2D* pCollider1, Collider2D* pCollider2, bool ignore = true);															// Sets a collision between two Collider2D to be ignored (or not)

		const std::vector<Contact2D>& GetContactList() const noexcept		{ return m_contacts; }																// Returns all of the Contact2D of the latest step
		const std::vector<Contact2D>& GetEndedContacts() const noexcept		{ return m_endedContacts; }															// Returns all of the Contact2D that ended in the latest step

		int GetContacts(const Collider2D* pCollider, const ContactFilter2D& contactFilter, std::span<ContactPoint2D> contacts) const;							// Retrieves all of the ContactPoint2D with the given Collider2D, with the results filtered by the ContactFilter2D
		int GetContactColliders(const Collider2D* pCollider, const ContactFilter2D& contactFilter, std::vector<Collider2D*>& results) const;					// Retrieves all of the unique Collider2D in contact with the given Collider2D, with the results filtered by the ContactFilter2D

		bool IsTouching(const Collider2D* pCollider1, const Collider2D* pCollider2) const;																		// Returns whether the two Collider2D were in contact during the latest step
		bool IsTouching(const Collider2D* pCollider, const ContactFilter2D& contactFilter) const;																// Returns whether the given Collider2D was touching any other Collider2D that passes the ContactFilter2D during the latest step
		bool IsTouching(const ContactFilter2D& contactFilter) const;																							// Returns whether any contact passes the ContactFilter2D (not implemented yet)
		bool IsTouchingLayers(LayerMask = LayerMask{ -1 }) const;																								// Returns whether any Collider2D is touching another Collider2D on the specified LayerMask

		/*----------------------------------------------------------------------------------------------------------
		| --- BoxCast: Returns all intersections of a casted Box against the Collider2D in this PhysicsScene2D --- |
		----------------------------------------------------------------------------------------------------------*/
		std::vector<ColliderHit2D> BoxCast(const Vector2f& origin, const Vector2f& size, float angle, const Vector2f& direction, const ContactFilter2D& contactFilter, float distance = Math::Infinity) const;
		int BoxCast(const Vector2f& origin, const Vector2f& size, float angle, const Vector2f& direction, const ContactFilter2D& contactFilter, std::span<ColliderHit2D> results, float distance = Math::Infinity) const;

		/*---------------------------------------------------------------------------------------------------------------
		| --- BoxCastAll: Returns all of the unique Collider2D intersected by the casted Box in this PhysicsScene2D --- |
		---------------------------------------------------------------------------------------------------------------*/
		std::vector<Collider2D*> BoxCastAll(const Vector2f& origin, const Vector2f& size, float angle, const Vector2f& direction,
			float distance = Math::Infinity, int layerMask = Physics2DConstants::kDefaultRaycastLayers, float minDepth = -Math::Infinity, float maxDepth = Math::Infinity) const;

		/*------------------------------------------------------------------------------------------------------------------
		| --- CapsuleCast: Returns all intersections of a casted Capsule against the Collider2D in this PhysicsScene2D --- |
		------------------------------------------------------------------------------------------------------------------*/
		std::vector<ColliderHit2D> CapsuleCast(const Vector2f& origin, const Vector2f& size, CapsuleDirection2D capsuleDirection, float angle, const Vector2f& direction, const ContactFilter2D& contactFilter, float distance = Math::Infinity) const;
		int CapsuleCast(const Vector2f& origin, const Vector2f& size, CapsuleDirection2D capsuleDirection, float angle, const Vector2f& direction, const ContactFilter2D& contactFilter, std::span<ColliderHit2D> results, float distance = Math::Infinity) const;

		/*-----------------------------------------------------------------------------------------------------------------------
		| --- CapsuleCastAll: Returns all of the unique Collider2D intersected by the casted Capsule in this PhysicsScene2D --- |
		-----------------------------------------------------------------------------------------------------------------------*/
		std::vector<Collider2D*> CapsuleCastAll(const Vector2f& origin, const Vector2f& size, CapsuleDirection2D capsuleDirection, float angle,
			const Vector2f& direction, float distance = Math::Infinity, int layerMask = Physics2DConstants::kDefaultRaycastLayers, float minDepth = -Math::Infinity, float maxDepth = Math::Infinity) const;

		/*----------------------------------------------------------------------------------------------------------------
		| --- CircleCast: Returns all intersections of a casted Circle against the Collider2D in this PhysicsScene2D --- |
		----------------------------------------------------------------------------------------------------------------*/
		std::vector<ColliderHit2D> CircleCast(const Vector2f& origin, float radius, const Vector2f& direction, const ContactFilter2D& contactFilter, float distance = Math::Infinity) const;
		int CircleCast(const Vector2f& origin, float radius, const Vector2f& direction, const ContactFilter2D& contactFilter, std::span<ColliderHit2D> results, float distance = Math::Infinity) const;

		/*---------------------------------------------------------------------------------------------------------------------
		| --- CircleCastAll: Returns all of the unique Collider2D intersected by the casted Circle in this PhysicsScene2D --- |
		---------------------------------------------------------------------------------------------------------------------*/
		std::vector<Collider2D*> CircleCastAll(const Vector2f& origin, float radius, const Vector2f& direction, float distance = Math::Infinity,
			int layerMask = Physics2DConstants::kDefaultRaycastLayers, float minDepth = -Math::Infinity, float maxDepth = Math::Infinity) const;

		/*------------------------------------------------------------------------------------------------------------------------------
		| --- CastShapes: Casts a group of shapes along a direction and returns the number of hits recorded in this PhysicsScene2D --- |
		------------------------------------------------------------------------------------------------------------------------------*/
		int CastShapes(const PhysicsShapeGroup2D& shapes, const Vector2f& reference, const Vector2f& direction, float distance,
			const Collider2D* pSource, bool ignoreSiblingColliders, const ContactFilter2D& contactFilter, std::span<ColliderHit2D> results) const;

		/*----------------------------------------------------------------------------------------------------------
		| --- Raycast: Returns all intersections of a casted Ray against the Collider2D in this PhysicsScene2D --- |
		----------------------------------------------------------------------------------------------------------*/
		std::vector<ColliderHit2D> Raycast(const Vector2f& origin, const Vector2f& direction, const ContactFilter2D& contactFilter, float distance = Math::Infinity) const;
		int Raycast(const Vector2f& origin, const Vector2f& direction, const ContactFilter2D& contactFilter, std::span<ColliderHit2D> results, float distance = Math::Infinity) const;

		/*---------------------------------------------------------------------------------------------------------------
		| --- RaycastAll: Returns all of the unique Collider2D intersected by the casted Ray in this PhysicsScene2D --- |
		---------------------------------------------------------------------------------------------------------------*/
		std::vector<Collider2D*> RaycastAll(const Vector2f& origin, const Vector2f& direction, float distance = Math::Infinity,
			int layerMask = Physics2DConstants::kDefaultRaycastLayers, float minDepth = -Math::Infinity, float maxDepth = Math::Infinity) const;

		/*--------------------------------------------------------------------------------------------------------------------
		| --- Linecast: Returns all intersections of a casted Line segment against the Collider2D in this PhysicsScene2D --- |
		--------------------------------------------------------------------------------------------------------------------*/
		std::vector<ColliderHit2D> Linecast(const Vector2f& start, const Vector2f& end, const ContactFilter2D& contactFilter) const;
		int Linecast(const Vector2f& start, const Vector2f& end, const ContactFilter2D& contactFilter, std::span<ColliderHit2D> results) const;

		/*-------------------------------------------------------------------------------------------------------------------------
		| --- LinecastAll: Returns all of the unique Collider2D intersected by the casted Line segment in this PhysicsScene2D --- |
		-------------------------------------------------------------------------------------------------------------------------*/
		std::vector<Collider2D*> LinecastAll(const Vector2f& start, const Vector2f& end, int layerMask = Physics2DConstants::kDefaultRaycastLayers, float minDepth = -Math::Infinity, float maxDepth = Math::Infinity) const;

		/*----------------------------------------------------------------------------------------------------------------
		| --- GetRayIntersection: Returns all intersections of a Ray2D against the Collider2D in this PhysicsScene2D --- |
		----------------------------------------------------------------------------------------------------------------*/
		std::vector<ColliderHit2D> GetRayIntersection(const Ray2D& ray, float distance = Math::Infinity, int layerMask = Physics2DConstants::kDefaultRaycastLayers) const;
		int GetRayIntersection(const Ray2D& ray, float distance, int layerMask, std::span<ColliderHit2D> results) const;

		/*------------------------------------------------------------------------------------------------------------------------
		| --- GetRayIntersectionAll: Returns all of the unique Collider2D intersected against a Ray2D in this PhysicsScene2D --- |
		------------------------------------------------------------------------------------------------------------------------*/
		std::vector<ColliderHit2D> GetRayIntersectionAll(const Ray2D& ray, float distance = Math::Infinity, int layerMask = Physics2DConstants::kDefaultRaycastLayers) const;

		/*---------------------------------------------------------------------------------------------------------------------
		| --- OverlapArea: Returns all intersections of an overlapping Area against the Collider2D in this PhysicsScene2D --- |
		---------------------------------------------------------------------------------------------------------------------*/
		std::vector<Collider2D*> OverlapArea(const Vector2f& pointA, const Vector2f& pointB, const ContactFilter2D& contactFilter) const;
		int OverlapArea(const Vector2f& pointA, const Vector2f& pointB, const ContactFilter2D& contactFilter, std::vector<Collider2D*>& results) const;

		/*-------------------------------------------------------------------------------------------------------------------------
		| --- OverlapAreaAll: Returns all of the unique Collider2D intersected by the overlapping Area in this PhysicsScene2D --- |
		-------------------------------------------------------------------------------------------------------------------------*/
		std::vector<Collider2D*> OverlapAreaAll(const Vector2f& pointA, const Vector2f& pointB, int layerMask = Physics2DConstants::kDefaultRaycastLayers, float minDepth = -Math::Infinity, float maxDepth = Math::Infinity) const;

		/*-------------------------------------------------------------------------------------------------------------------
		| --- OverlapBox: Returns all intersections of an overlapping Box against the Collider2D in this PhysicsScene2D --- |
		-------------------------------------------------------------------------------------------------------------------*/
		std::vector<Collider2D*> OverlapBox(const Vector2f& point, const Vector2f& size, float angle, const ContactFilter2D& contactFilter) const;
		int OverlapBox(const Vector2f& point, const Vector2f& size, float angle, const ContactFilter2D& contactFilter, std::vector<Collider2D*>& results) const;

		/*-----------------------------------------------------------------------------------------------------------------------
		| --- OverlapBoxAll: Returns all of the unique Collider2D intersected by the overlapping Box in this PhysicsScene2D --- |
		-----------------------------------------------------------------------------------------------------------------------*/
		std::vector<Collider2D*> OverlapBoxAll(const Vector2f& point, const Vector2f& size, float angle, int layerMask = Physics2DConstants::kDefaultRaycastLayers, float minDepth = -Math::Infinity, float maxDepth = Math::Infinity) const;

		/*---------------------------------------------------------------------------------------------------------------------------
		| --- OverlapCapsule: Returns all intersections of an overlapping Capsule against the Collider2D in this PhysicsScene2D --- |
		---------------------------------------------------------------------------------------------------------------------------*/
		std::vector<Collider2D*> OverlapCapsule(const Vector2f& point, const Vector2f& size, CapsuleDirection2D capsuleDirection, float angle, const ContactFilter2D& contactFilter) const;
		int OverlapCapsule(const Vector2f& point, const Vector2f& size, CapsuleDirection2D capsuleDirection, float angle, const ContactFilter2D& contactFilter, std::vector<Collider2D*>& results) const;

		/*-------------------------------------------------------------------------------------------------------------------------------
		| --- OverlapCapsuleAll: Returns all of the unique Collider2D intersected by the overlapping Capsule in this PhysicsScene2D --- |
		-------------------------------------------------------------------------------------------------------------------------------*/
		std::vector<Collider2D*> OverlapCapsuleAll(const Vector2f& point, const Vector2f& size, CapsuleDirection2D capsuleDirection,
			float angle, int layerMask = Physics2DConstants::kDefaultRaycastLayers, float minDepth = -Math::Infinity, float maxDepth = Math::Infinity) const;

		/*-------------------------------------------------------------------------------------------------------------------------
		| --- OverlapCircle: Returns all intersections of an overlapping Circle against the Collider2D in this PhysicsScene2D --- |
		-------------------------------------------------------------------------------------------------------------------------*/
		std::vector<Collider2D*> OverlapCircle(const Vector2f& point, float radius, const ContactFilter2D& contactFilter) const;
		int OverlapCircle(const Vector2f& point, float radius, const ContactFilter2D& contactFilter, std::vector<Collider2D*>& results) const;

		/*-----------------------------------------------------------------------------------------------------------------------------
		| --- OverlapCircleAll: Returns all of the unique Collider2D intersected by the overlapping Circle in this PhysicsScene2D --- |
		-----------------------------------------------------------------------------------------------------------------------------*/
		std::vector<Collider2D*> OverlapCircleAll(const Vector2f& point, float radius, int layerMask = Physics2DConstants::kDefaultRaycastLayers, float minDepth = -Math::Infinity, float maxDepth = Math::Infinity) const;

		/*-----------------------------------------------------------------------------------------------------------------------------
		| --- OverlapCollider: Returns all intersections of an overlapping Collider against the Collider2D in this PhysicsScene2D --- |
		-----------------------------------------------------------------------------------------------------------------------------*/
		std::vector<Collider2D*> OverlapCollider(const Collider2D* pCollider, const ContactFilter2D& contactFilter) const;
		int OverlapCollider(const Collider2D* pCollider, const ContactFilter2D& contactFilter, std::vector<Collider2D*>& results) const;

		/*---------------------------------------------------------------------------------------------------------------------------------
		| --- OverlapShapes: Returns all intersections of a group of world-space shapes against the Collider2D in this PhysicsScene2D --- |
		---------------------------------------------------------------------------------------------------------------------------------*/
		int OverlapShapes(const PhysicsShapeGroup2D& shapes, const Collider2D* pSource, const ContactFilter2D& contactFilter, std::vector<Collider2D*>& results) const;

		/*-----------------------------------------------------------------------------------------------------------------------
		| --- OverlapPoint: Returns all intersections of an overlapping Point against the Collider2D in this PhysicsScene2D --- |
		-----------------------------------------------------------------------------------------------------------------------*/
		std::vector<Collider2D*> OverlapPoint(const Vector2f& point, const ContactFilter2D& contactFilter) const;
		int OverlapPoint(const Vector2f& point, const ContactFilter2D& contactFilter, std::vector<Collider2D*>& results) const;

		/*---------------------------------------------------------------------------------------------------------------------------
		| --- OverlapPointAll: Returns all of the unique Collider2D intersected by the overlapping Point in this PhysicsScene2D --- |
		---------------------------------------------------------------------------------------------------------------------------*/
		std::vector<Collider2D*> OverlapPointAll(const Vector2f& point, int layerMask = Physics2DConstants::kDefaultRaycastLayers, float minDepth = -Math::Infinity, float maxDepth = Math::Infinity) const;

		Vector2f ClosestPoint(const Vector2f& position, const Collider2D* pCollider) const;																// Returns a point on the perimeter of the given Collider2D that is closest to the specified position
		ColliderDistance2D Distance(const Collider2D* pColliderA, const Collider2D* pColliderB) const;													// Calculates the minimum distance between two Collider2D

		void SyncTransforms();																															// Pushes the Transform poses of all registered bodies into the physics bodies
		void SyncEditMode();																															// Outside Play: pushes body poses and rebuilds colliders whose world pose or scale changed
		bool Simulate(float deltaTime, int simulationLayers = Physics2DConstants::kAllLayers);															// Simulate physics associated with this PhysicsScene2D
	};
}