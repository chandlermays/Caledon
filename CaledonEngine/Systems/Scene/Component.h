/*------------------------------
| File: Component.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <string>
#include <vector>

namespace CaledonEngine
{
	class Collider2D;
	class Collision2D;
	class GameObject;

	/*--------------------------------------------------------------------------------------------------
	| Component
	| ------------------------------------
	| Role:
	|	Defines an abstract base class for behaviors and functionality attached to GameObjects.
	|
	| Responsibility:
	|	Tracks the owning GameObject, unique identifier, active state, and pending destruction state.
	|	Provides lifecycle hooks for initialization and updates, optional collision and trigger event
	|	callbacks, and an interface for identifying derived component types. Also provides templated
	|	accessors for retrieving components from the owning GameObject and its hierarchy.
	--------------------------------------------------------------------------------------------------*/
	class Component
	{
	protected:
		friend class GameObject;															// Marks the Component for destruction (GameObject::RemoveComponent)

		GameObject* m_pOwner;																// Pointer to the owning GameObject
		std::string m_id;																	// The unique identifier of the Component
		bool m_isActive;																	// Whether the Component is active or not
		bool m_isPendingDestroy;															// Whether the Component is waiting to be destroyed at the end of the frame

	public:
		Component();																		// Constructor
		virtual ~Component() = default;														// Destructor
		Component(const Component&) = delete;												// Prevent copy-construction
		Component& operator=(const Component&) = delete;									// Prevent copy-assignment
		Component(Component&&) = delete;													// Prevent move-construction
		Component& operator=(Component&&) = delete;											// Prevent move-assignment

		virtual bool Initialize() { return true; }											// Initializes the Component
		virtual void Update(float) {};														// Updates the Component, if applicable

		virtual void OnCollisionEnter2D(const Collision2D&) {}								// Called when a collision with another Collider2D begins
		virtual void OnCollisionStay2D(const Collision2D&) {}								// Called while a collision with another Collider2D continues
		virtual void OnCollisionExit2D(const Collision2D&) {}								// Called when a collision with another Collider2D ends
		virtual void OnTriggerEnter2D(Collider2D*) {}										// Called when another Collider2D enters this trigger
		virtual void OnTriggerStay2D(Collider2D*) {}										// Called while another Collider2D remains inside this trigger
		virtual void OnTriggerExit2D(Collider2D*) {}										// Called when another Collider2D exits this trigger

		virtual const std::string& GetTypeName() const = 0;									// Returns the type name of the Component

		GameObject* GetOwner() const;														// Returns a pointer to the owning GameObject
		void SetOwner(GameObject* owner);													// Sets the owning GameObject

		const std::string& GetID() const;													// Returns the unique identifier of the Component
		void SetID(const std::string& id);													// Sets the unique identifier of the Component

		bool IsActive() const;																// Returns whether the Component is active or not
		void SetActive(bool isActive);														// Sets whether the Component is active or not
		bool IsPendingDestroy() const;														// Returns whether the Component (or its GameObject) is waiting to be destroyed

		template<typename T> T* GetComponent() const;										// Returns a reference to a component of type T attached to the same GameObject
		template<typename T> T* GetComponentInChildren() const;								// Returns a reference to a component of type T attached to same GameObject, or any of its children
		template<typename T> T* GetComponentInParent() const;								// Returns a reference to a component of type T attached to same GameObject, or any of its parents
		template<typename T> std::vector<T*> GetComponents() const;							// Returns references to all components of type T attached to the same GameObject
		template<typename T> std::vector<T*> GetComponentsInChildren() const;				// Returns references to all components of type T attached to same GameObject, or any of its children
		template<typename T> std::vector<T*> GetComponentsInParent() const;					// Returns references to all components of type T attached to same GameObject, or any of its parents
	};
}

#include "Component.inl"