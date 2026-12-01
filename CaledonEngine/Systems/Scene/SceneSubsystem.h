/*------------------------------
| File: SceneSubsystem.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Systems/Engine/ISubsystem.h"
#include "Systems/Engine/IUpdatable.h"
#include "Utilities/Math/Vector2.h"

#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace CaledonEngine
{
	class EngineContext;
	class Physics2DSubsystem;
	class Scene;

	/*--------------------------------------------------------------------------------------------------
	| SceneSubsystem
	| ------------------------------------
	| Role:
	|	Owns and manages the Scenes available to the engine, tracking which Scene is currently active.
	|
	| Responsibility:
	|	Controls Scene ownership, initialization, shutdown, and removal. Initializes Scenes with the
	|	default PhysicsScene2D when available, and updates only the active current Scene while the
	|	engine is simulating. Flushes pending changes in every owned Scene regardless of simulation
	|	state so Editor modifications are processed. Manages current Scene selection, exposes Scene
	|	lookup by index, and applies the current Scene's gravity override or the project's default
	|	gravity to the Physics2DSubsystem. Supports Scenes being added before or after initialization
	|	and clears the current Scene when it is removed without automatically selecting a replacement.
	--------------------------------------------------------------------------------------------------*/
	class SceneSubsystem final : public ISubsystem, public IUpdatable
	{
	private:
		std::vector<std::unique_ptr<Scene>> m_pScenes;									// Every Scene owned by the Subsystem
		Scene* m_pCurrentScene;															// Non-owning pointer to the Scene updated each frame
		EngineContext* m_pContext;														// Non-owning pointer to the EngineContext, set in Initialize
		Physics2DSubsystem* m_pPhysics2D;												// Non-owning pointer to the 2D Physics Subsystem (may be nullptr)
		std::optional<Vector2f> m_projectGravity;										// The gravity of Scenes without their own (unset = the physics settings' gravity at Initialize)

		bool InitializeScene(Scene& scene);												// Assigns 2D physics and initializes a Scene

	public:
		static constexpr std::string_view kName = "Scene";								// Unique name used for registration and lookup

		SceneSubsystem();																// Constructor
		~SceneSubsystem() override;														// Destructor
		SceneSubsystem(const SceneSubsystem&) = delete;									// Prevent copy-construction
		SceneSubsystem& operator=(const SceneSubsystem&) = delete;						// Prevent copy-assignment
		SceneSubsystem(SceneSubsystem&&) = delete;										// Prevent move-construction
		SceneSubsystem& operator=(SceneSubsystem&&) = delete;							// Prevent move-assignment

		std::string_view Name() const noexcept override;								// Returns the Subsystem's name
		bool Initialize(EngineContext& context) override;								// Caches dependencies and initializes owned Scenes
		void Shutdown() noexcept override;												// Unloads all Scenes and clears cached pointers
		void Update(float deltaTime) override;											// Updates the current Scene and flushes pending changes

		void UnloadAllScenes();															// Destroys every Scene

		bool AddScene(std::unique_ptr<Scene> pScene);									// Takes ownership of and initializes a Scene
		void RemoveScene(Scene* pScene);												// Destroys the given Scene

		Scene* GetCurrentScene() const;													// Returns the current Scene
		void SetCurrentScene(Scene* pScene);											// Sets the current Scene if it's owned
		int GetSceneIndex(Scene* pScene) const;											// Returns the Scene's index, or -1 if not found

		void SetProjectGravity(const Vector2f& gravity);								// Sets the gravity of Scenes without their own, and re-applies it
		Vector2f GetProjectGravity() const;												// Returns the gravity of Scenes without their own
		void ApplyCurrentSceneGravity();												// Applies the current Scene's gravity (call again after changing its override)
	};
}