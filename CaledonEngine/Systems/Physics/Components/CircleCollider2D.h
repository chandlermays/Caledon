/*------------------------------
| File: CircleCollider2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Systems/Physics/Components/Collider2D.h"

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| CircleCollider2D
	| ------------------------------------
	| Role:
	|	Provides a concrete Collider2D Component representing circular collision geometry in the
	|	two-dimensional physics system.
	|
	| Responsibility:
	|	Maintains the radius of its circular collision shape, allowing the collider's size to be
	|	configured at runtime. Generates a circle shape using its configured radius and local offset,
	|	adding it to the physics shape group for use by the Physics2D system. Clamps negative radius
	|	values to zero and refreshes its world-space bounds when the radius changes.
	---------------------------------------------------------------------------------------------------*/
	class CircleCollider2D : public Collider2D
	{
	private:
		float m_radius;																							// The radius of this CircleCollider2D

	protected:
		int AddLocalShapes(PhysicsShapeGroup2D& physicsShapeGroup) const override;								// Adds the local shapes of this CircleCollider2D to the physics shape group

	public:
		CircleCollider2D();																						// Constructor
		~CircleCollider2D() override = default;																	// Destructor
		CircleCollider2D(const CircleCollider2D&) = delete;														// Prevent copy-construction
		CircleCollider2D& operator=(const CircleCollider2D&) = delete;											// Prevent copy-assignment
		CircleCollider2D(CircleCollider2D&&) = delete;															// Prevent move-construction
		CircleCollider2D& operator=(CircleCollider2D&&) = delete;												// Prevent move-assignment

		const std::string& GetTypeName() const override;														// Returns the type name of this Component

		float GetRadius() const noexcept						{ return m_radius; }							// Returns the radius of this CircleCollider2D
		void SetRadius(float radius);																			// Sets the radius of this CircleCollider2D
	};
}