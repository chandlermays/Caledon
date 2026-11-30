/*------------------------------
| File: BoxCollider2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include "Systems/Physics/Components/Collider2D.h"

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| BoxCollider2D
	| ------------------------------------
	| Role:
	|	Provides a concrete Collider2D Component representing rectangular collision geometry in the
	|	two-dimensional physics system.
	|
	| Responsibility:
	|	Maintains the dimensions and edge radius of its rectangular collision shape, allowing the
	|	collider's geometry to be configured at runtime. Generates a box shape using its configured size,
	|	offset, and edge radius, adding it to the physics shape group for use by the Physics2D system.
	|	Refreshes its world-space bounds when its dimensions or edge radius change.
	---------------------------------------------------------------------------------------------------*/
	class BoxCollider2D : public Collider2D
	{
	private:
		Vector2f m_size;																		// The width and height of the rectangle
		float m_edgeRadius;																		// Controls the radius of all edges created by the collider
		bool m_autoTiling;																		// Determines whether the BoxCollider2D's shape is automatically updated based on a SpriteComponent's tiling properties

	protected:
		int AddLocalShapes(PhysicsShapeGroup2D& physicsShapeGroup) const override;				// Adds the local shapes of this BoxCollider2D to the physics shape group

	public:
		BoxCollider2D();																		// Constructor
		~BoxCollider2D() override = default;													// Destructor
		BoxCollider2D(const BoxCollider2D&) = delete;											// Prevent copy-construction
		BoxCollider2D& operator=(const BoxCollider2D&) = delete;								// Prevent copy-assignment
		BoxCollider2D(BoxCollider2D&&) = delete;												// Prevent move-construction
		BoxCollider2D& operator=(BoxCollider2D&&) = delete;										// Prevent move-assignment

		const std::string& GetTypeName() const override;										// Returns the type name of this Component

		float GetEdgeRadius() const noexcept { return m_edgeRadius; }							// Returns the edge radius of this BoxCollider2D
		void SetEdgeRadius(float edgeRadius);													// Sets the edge radius of this BoxCollider2D

		const Vector2f& GetSize() const noexcept { return m_size; }								// Returns the size of this BoxCollider2D
		void SetSize(const Vector2f& size);														// Sets the size of this BoxCollider2D
	};
}