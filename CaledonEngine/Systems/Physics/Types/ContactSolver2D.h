/*------------------------------
| File: ContactSolver2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include "Systems/Physics/Shapes/ShapeManifold2D.h"
#include "Utilities/Math/Vector2.h"

#include <span>

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| SolverBody2D
	| ------------------------------------
	| Role:
	|	Represents the motion state and physical properties of a body used by the two-dimensional
	|	contact solver.
	|
	| Responsibility:
	|	Stores the center-of-mass position, rotation, linear and angular velocities, inverse mass,
	|	inverse inertia, and linear movement factors used during contact resolution. Provides the
	|	solver with the body state required to apply collision impulses and positional corrections
	|	without directly depending on RigidBody2D or scene objects.
	---------------------------------------------------------------------------------------------------*/
	struct SolverBody2D
	{
		Vector2f position{ };																			// World position of the center of mass
		float angle = 0.0f;																				// Rotation in radians
		Vector2f linearVelocity{ };																		// World units per second
		float angularVelocity = 0.0f;																	// Radians per second

		float inverseMass = 0.0f;																		// 1 / mass (0 = static or kinematic: it is never pushed)
		float inverseInertia = 0.0f;																	// 1 / inertia (0 = it never spins from a push, e.g. frozen rotation)
		Vector2f linearFactor{ 1.0f, 1.0f };															// 1 = the body may move along that axis, 0 = frozen (position constraints)
	};

	/*---------------------------------------------------------------------------------------------------
	| ContactSolverSettings2D
	| ------------------------------------
	| Role:
	|	Defines the configuration parameters used by ContactSolver2D during contact resolution.
	|
	| Responsibility:
	|	Provides settings controlling restitution thresholds, positional correction strength,
	|	tolerated contact penetration, and the maximum positional correction applied per iteration.
	|	Allows velocity and position solving behavior to be adjusted independently of the contact
	|	constraints and solver body data.
	---------------------------------------------------------------------------------------------------*/
	struct ContactSolverSettings2D
	{
		float bounceThreshold = 1.0f;																	// Closing speeds below this don't bounce
		float baumgarte = 0.2f;																			// The fraction of the overlap that one position iteration removes
		float linearSlop = 0.005f;																		// Overlap that is tolerated so resting contacts don't flicker on and off
		float maxLinearCorrection = 0.2f;																// The largest position correction of one iteration (prevents overshoot)
	};

	/*---------------------------------------------------------------------------------------------------
	| ContactImpulses2D
	| ------------------------------------
	| Role:
	|	Stores the accumulated impulses associated with the contact points of a two-dimensional
	|	contact constraint.
	|
	| Responsibility:
	|	Stores the accumulated normal and tangent impulses for up to two contact points, allowing
	|	contact impulse values to be retained between simulation steps and reused for warm starting
	|	the contact solver.
	---------------------------------------------------------------------------------------------------*/
	struct ContactImpulses2D
	{
		float normal[2]{ 0.0f, 0.0f };																	// Accumulated normal impulse at each point
		float tangent[2]{ 0.0f, 0.0f };																	// Accumulated friction impulse at each point
	};

	/*---------------------------------------------------------------------------------------------------
	| ContactPointConstraint2D
	| ------------------------------------
	| Role:
	|	Stores the constraint data required to resolve an individual contact point between two
	|	physics bodies.
	|
	| Responsibility:
	|	Records the contact anchors relative to each body's center of mass, the initial separation,
	|	and the effective masses along the contact normal and tangent. Stores the restitution velocity
	|	bias and accumulated normal and friction impulses used during velocity solving, allowing
	|	individual contact points to be resolved efficiently across solver iterations.
	---------------------------------------------------------------------------------------------------*/
	struct ContactPointConstraint2D
	{
		Vector2f anchorA{ };																			// Contact point minus center of mass of A, when built
		Vector2f anchorB{ };																			// Contact point minus center of mass of B, when built
		float separation = 0.0f;																		// Gap along the normal when built (negative = overlap)
		float normalMass = 0.0f;																		// 1 / (how hard it is to push along the normal): impulse per unit velocity
		float tangentMass = 0.0f;																		// The same along the surface
		float velocityBias = 0.0f;																		// The speed the normal velocity should be pushed to (the bounce)
		float normalImpulse = 0.0f;																		// Accumulated normal impulse (never negative)
		float tangentImpulse = 0.0f;																	// Accumulated friction impulse
	};

	/*---------------------------------------------------------------------------------------------------
	| ContactConstraint2D
	| ------------------------------------
	| Role:
	|	Represents the complete contact constraint between two solver bodies for contact resolution.
	|
	| Responsibility:
	|	Identifies the participating bodies through their indices in the solver body array and stores
	|	the contact normal, friction, restitution, and reference angles used to track the contact
	|	anchors as the bodies rotate. Maintains up to two ContactPointConstraint2D instances,
	|	providing the contact data required for velocity solving, warm starting, and positional
	|	correction.
	---------------------------------------------------------------------------------------------------*/
	struct ContactConstraint2D
	{
		int bodyA = -1;																					// Index of body A in the body array
		int bodyB = -1;																					// Index of body B in the body array
		Vector2f normal{ };																				// From A to B
		float friction = 0.0f;																			// Combined friction of the two colliders
		float restitution = 0.0f;																		// Combined bounciness of the two colliders
		float angleA = 0.0f;																			// Rotation of A when built (anchors are rotated by the change since then)
		float angleB = 0.0f;																			// Rotation of B when built
		int pointCount = 0;																				// How many of the points are in use (1 or 2)
		ContactPointConstraint2D points[2];																// The contact points being solved
	};

	/*---------------------------------------------------------------------------------------------------
	| ContactSolver2D
	| ------------------------------------
	| Role:
	|	Provides contact constraint construction and impulse-based collision resolution for the
	|	two-dimensional physics simulation.
	|
	| Responsibility:
	|	Builds contact constraints from collision manifolds, calculating effective masses,
	|	restitution bias, and optionally restoring accumulated impulses for warm starting. Applies
	|	accumulated impulses to solver bodies, resolves relative velocities through sequential
	|	normal and friction impulse calculations, and corrects positional penetration through a
	|	separate position-solving pass. Provides access to accumulated contact impulses for
	|	persistence between simulation steps, operating on solver data without directly depending
	|	on colliders, rigid bodies, or scene objects.
	---------------------------------------------------------------------------------------------------*/
	namespace ContactSolver2D
	{
		ContactConstraint2D Build(const ShapeManifold2D& manifold, float friction, float restitution, int bodyA, int bodyB,						// Builds a contact constraint from a manifold, including effective masses, restitution bias and opitonal warm-start impulses
			std::span<const SolverBody2D> bodies, const ContactSolverSettings2D& settings, const ContactImpulses2D* warm = nullptr);

		void WarmStart(std::span<const ContactConstraint2D> constraints, std::span<SolverBody2D> bodies);										// Applies previously accumulated contact impulses to the bodies
		void SolveVelocity(std::span<ContactConstraint2D> constraints, std::span<SolverBody2D> bodies);											// Iteratively resolves relative velocities along contact normals and tangents
		bool SolvePosition(std::span<const ContactConstraint2D> constraints, std::span<SolverBody2D> bodies,									// Corrects positional overlap and returns whether the constraints have sufficiently converged
			const ContactSolverSettings2D& settings);

		ContactImpulses2D GetImpulses(const ContactConstraint2D& constraint) noexcept;															// Retrieves the accumulated normal and frition impulses from a contact constraint
	}
}
