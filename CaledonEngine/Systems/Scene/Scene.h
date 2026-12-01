/*------------------------------
| File: Scene.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Utilities/Math/Vector2.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace CaledonEngine
{
	class Component;
	class GameObject;
	class PhysicsScene2D;

	/*--------------------------------------------------------------------------------------------------
	| Scene
	| ------------------------------------
	| Role:
	|	Represents a collection of GameObjects and manages their lifecycle within a scene hierarchy.
	|
	| Responsibility:
	|	Owns the root GameObjects and their hierarchies, manages Scene state and metadata, and
	|	coordinates initialization and per-frame updates. Defers GameObject additions, destruction,
	|	and Component removal while updating, then processes those changes through an end-of-frame
	|	flush. Owns its own PhysicsScene2D when the SceneSubsystem gives it one, so its bodies only
	|	meet each other. Provides access to the Scene's PhysicsScene2D, optional gravity override, and
	|	GameObjects through hierarchy queries and lookup methods.
	--------------------------------------------------------------------------------------------------*/
	class Scene
	{
	private:
		std::string m_name;																							// The name of this Scene
		std::vector<std::unique_ptr<GameObject>> m_gameObjects;														// The GameObjects in this Scene
		bool m_isActive;																							// Whether this Scene is active or not
		bool m_isDirty;																								// Whether this Scene has unsaved changes (needs to be saved)
		bool m_isLoaded;																							// Whether this Scene has completed loading and objects have been initialized/enabled
		std::string m_filePath;																						// The file path this Scene was loaded from
		PhysicsScene2D* m_pPhysicsScene2D;																			// The PhyicsScene2D this Scene's physics components registers with
		std::unique_ptr<PhysicsScene2D> m_pOwnedPhysicsScene2D;														// The PhysicsScene2D this Scene owns (destroyed after its GameObjects; see the destructor)
		std::optional<Vector2f> m_gravityOverride;																	// This Scene's gravity, when it replaces the project's (saved in the scene file)

		/*--------------------------------------------------------------------------------------------------
		| PendingAdd
		| ------------------------------------
		| Role:
		|	Stores a GameObject waiting to be added to the Scene hierarchy.
		|
		| Responsibility:
		|	Owns the pending GameObject and records its intended parent, allowing the Scene to complete
		|	the hierarchy insertion during the end-of-frame flush.
		--------------------------------------------------------------------------------------------------*/
		struct PendingAdd
		{
			std::unique_ptr<GameObject> pGameObject;																// The new GameObject waiting to join the hierarchy
			GameObject* pParent;																					// Where it goes (nullptr = scene root)
		};

		std::vector<PendingAdd> m_pendingAdds;																		// GameObjects created during Update, added at the end of the frame
		std::vector<GameObject*> m_pendingDestroyObjects;															// GameObjects marked with Destroy(), destroyed at the end of the frame
		std::vector<Component*> m_pendingDestroyComponents;															// Components marked with RemoveComponent(), destroyed at the end of the frame
		bool m_isUpdating;																							// Whether Update is walking the GameObjects (adding must wait until the flush)

		void AttachGameObject(std::unique_ptr<GameObject> pGameObject);												// Takes ownership of a root GameObject (no initialization)
		std::unique_ptr<GameObject> ReleaseGameObject(GameObject* pGameObject);										// Hands ownership of a root GameObject to the caller without destroying it
		bool RetargetPendingAdd(GameObject* pGameObject, GameObject* pNewParent);									// Changes where a queued GameObject will be added; false if it isn't queued
		void QueueDestroy(GameObject* pGameObject);																	// Queues a GameObject marked with Destroy()
		void QueueDestroy(Component* pComponent);																	// Queues a Component marked with RemoveComponent()
		void QueueMarkedInSubtree(GameObject* pGameObject);															// Queues GameObjects that were marked with Destroy() before they joined this Scene

		friend class GameObject;																					// GameObject::SetParent, Destroy and RemoveComponent go through the private methods above

	public:
		Scene();																									// Constructor
		~Scene();																									// Destructor
		Scene(const Scene&) = delete;																				// Prevent copy-construction
		Scene& operator=(const Scene&) = delete;																	// Prevent copy-assignment
		Scene(Scene&&) = delete;																					// Prevent move-construction
		Scene& operator=(Scene&&) = delete;																			// Prevent move-assignment

		bool Initialize();																							// Initializes this Scene and its GameObjects
		void Update(float);																							// Updates this Scene and its GameObjects

		const std::string& GetName() const;																			// Returns the name of this Scene
		void SetName(const std::string& name);																		// Sets the name of this Scene

		bool IsActive() const;																						// Returns whether this Scene is active or not
		void SetActive(bool isActive);																				// Sets whether this Scene is active or not

		bool IsDirty() const;																						// Returns whether this Scene has unsaved changes
		void SetDirty(bool dirty);																					// Sets whether this Scene has unsaved changes
		void MarkClean();																							// Marks this Scene as saved
		bool IsValid() const;																						// Checks if this Scene is valid

		const std::string& GetFilePath() const;																		// Returns the file path this Scene was loaded from
		void SetFilePath(const std::string& filePath);																// Sets the file path this Scene is saved to

		const std::optional<Vector2f>& GetGravityOverride() const noexcept;											// Returns this Scene's gravity, if it replaces the project's
		void SetGravityOverride(const Vector2f& gravity);															// Gives this Scene its own gravity
		void ClearGravityOverride() noexcept;																		// Goes back to the project's gravity

		PhysicsScene2D* GetPhysicsScene2D() const noexcept;															// Returns the PhysicsScene2D this Scene's physics components use
		void SetPhysicsScene2D(PhysicsScene2D* pPhysicsScene);														// Sets the PhysicsScene2D this Scene's physics components use
		void AdoptPhysicsScene2D(std::unique_ptr<PhysicsScene2D> pPhysicsScene);									// Takes ownership of a PhysicsScene2D and uses it (before Initialize)

		GameObject* AddGameObject(std::unique_ptr<GameObject> pGameObject, GameObject* pParent = nullptr);			// Adds a GameObject (queued while updating; initialized if the Scene is loaded)
		void FlushPendingChanges();																					// Adds the queued GameObjects, then destroys the marked Components and GameObjects
		bool HasPendingChanges() const noexcept;																	// Returns whether anything is waiting for the end-of-frame flush

		bool IsLoaded() const noexcept;																				// Returns whether the Scene has been initialized
		bool Contains(const GameObject* pGameObject) const;															// Returns whether the GameObject is in this Scene's hierarchy (not still queued)
		GameObject* FindGameObject(std::uint64_t id) const;															// Finds a GameObject (roots, children and queued ones) by its ID
		const std::vector<std::unique_ptr<GameObject>>& GetGameObjects() const;										// Returns a vector of unique pointers to the GameObjects in this Scene
		void Clear();																								// Clears all GameObjects from this Scene
	};
}