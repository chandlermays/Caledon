/*------------------------------
| File: Transform.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Systems/Scene/Component.h"
#include "Utilities/Math/Vector2.h"

namespace CaledonEngine
{
	/*--------------------------------------------------------------------------------------------------
	| Transform
	| ------------------------------------
	| Role:
	|	Manages a GameObject's position, rotation, and scale relative to its parent and in world space.
	|
	| Responsibility:
	|	Stores the local transform and calculates the corresponding world transform through the
	|	GameObject hierarchy. Caches world position, rotation, scale, and the full 2D transformation
	|	matrix, including shear introduced by non-uniform parent scaling. Invalidates cached world
	|	transforms when local values change and propagates invalidation to child GameObjects. Provides
	|	world and local transform accessors, setters, and methods for converting points between local
	|	and world space.
	--------------------------------------------------------------------------------------------------*/
	class Transform : public Component
	{
	private:
		Vector2f m_localPosition;																			// The position relative to the parent (world position when there is no parent)
		Vector2f m_localScale;																				// The scale relative to the parent
		float m_localRotation;																				// The rotation relative to the parent, in degrees

		mutable Vector2f m_worldPosition;																	// Cached world position (valid while m_isWorldDirty is false)
		mutable Vector2f m_worldScale;																		// Cached world scale
		mutable float m_worldRotation;																		// Cached world rotation, in degrees
		mutable float m_worldLinear[4];																		// Cached world 2x2 matrix (rotation, scale and any shear) as { a, b, c, d } = [a c; b d]
		mutable bool m_isWorldDirty;																		// Flag to indicate the cached world pose must be recalculated

		const Transform* GetParentTransform() const;														// Returns the Transform of the owner's parent, or nullptr at the root
		void UpdateWorld() const;																			// Recalculates the cached world pose from the parent's world pose

	public:
		Transform();																						// Constructor
		Transform(const Vector2f& localPosition, float localRotation, const Vector2f& localScale);			// Parameterized Constructor
		~Transform() override = default;																	// Destructor
		Transform(const Transform&) = delete;																// Prevent copy-construction
		Transform& operator=(const Transform&) = delete;													// Prevent copy-assignment
		Transform(Transform&&) = delete;																	// Prevent move-construction
		Transform& operator=(Transform&&) = delete;															// Prevent move-assignment

		const std::string& GetTypeName() const override;													// Returns the type name of the Component

		const Vector2f& GetPosition() const;																// Returns the world position of the object
		void SetPosition(const Vector2f& position);															// Sets the world position of the object
		float GetRotation() const;																			// Returns the world rotation of the object, in degrees
		void SetRotation(float rotation);																	// Sets the world rotation of the object, in degrees
		const Vector2f& GetScale() const;																	// Returns the world scale of the object
		void SetScale(const Vector2f& scale);																// Sets the world scale of the object

		const Vector2f& GetLocalPosition() const noexcept;													// Returns the position relative to the parent
		void SetLocalPosition(const Vector2f& localPosition);												// Sets the position relative to the parent
		float GetLocalRotation() const noexcept;															// Returns the rotation relative to the parent, in degrees
		void SetLocalRotation(float localRotation);															// Sets the rotation relative to the parent, in degrees
		const Vector2f& GetLocalScale() const noexcept;														// Returns the scale relative to the parent
		void SetLocalScale(const Vector2f& localScale);														// Sets the scale relative to the parent

		Vector2f TransformPoint(const Vector2f& localPoint) const;											// Converts a point from this object's local space to world space
		Vector2f InverseTransformPoint(const Vector2f& worldPoint) const;									// Converts a point from world space to this object's local space

		void MarkWorldDirty() const;																		// Flags the cached world pose (and every child's) to be recalculated
	};
}