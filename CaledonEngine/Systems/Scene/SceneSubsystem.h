/*------------------------------
| File: SceneSubsystem.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Systems/Engine/ISubsystem.h"
#include "Systems/Engine/IUpdatable.h"
#include "Utilities/Math/Vector2.h"

#include <filesystem>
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
	|	Controls Scene ownership, initialization, shutdown, and removal. Gives each Scene its own
	|	PhysicsScene2D when 2D physics is available and makes the current Scene's the one that steps
	|	and answers queries, so Scenes never collide with each other. Updates only the active current
	|	Scene while the
	|	engine is simulating. Flushes pending changes in every owned Scene regardless of simulation
	|	state so Editor modifications are processed. Manages current Scene selection, exposes Scene
	|	lookup by index, and applies the current Scene's gravity override or the project's default
	|	gravity to the Physics2DSubsystem. Supports Scenes being added before or after initialization
	|	and clears the current Scene when it is removed without automatically selecting a replacement.
	|	Loads a scene file through the ComponentRegistry and swaps it in as the current Scene, so a
	|	host can start its first scene without game code doing it.
	--------------------------------------------------------------------------------------------------*/
	class SceneSubsystem final : public ISubsystem, public IUpdatable
	{
	private:
		std::vector<std::unique_ptr<Scene>> m_pScenes;											// Owned Scenes, in the order they were added
		Scene* m_pCurrentScene;																	// Scene that updates and owns the active physics, or nullptr
		EngineContext* m_pContext;																// Engine context, set during initialization
		Physics2DSubsystem* m_pPhysics2D;														// 2D physics subsystem, or nullptr if not registered
		std::optional<Vector2f> m_projectGravity;												// Project's default gravity, if set

		bool InitializeScene(Scene& scene);														// Gives a Scene its own PhysicsScene2D and initializes it
		void ActivateCurrentScene();															// Makes the current Scene's physics active and applies its gravity

	public:
		static constexpr std::string_view kName = "Scene";										// Unique name used for registration and lookup

		SceneSubsystem();																		// Constructor
		~SceneSubsystem() override;																// Destructor
		SceneSubsystem(const SceneSubsystem&) = delete;											// Prevent copy-construction
		SceneSubsystem& operator=(const SceneSubsystem&) = delete;								// Prevent copy-assignment
		SceneSubsystem(SceneSubsystem&&) = delete;												// Prevent move-construction
		SceneSubsystem& operator=(SceneSubsystem&&) = delete;									// Prevent move-assignment

		std::string_view Name() const noexcept override;										// Returns the subsystem's name
		bool Initialize(EngineContext& context) override;										// Finds the physics subsystem, initializes the Scenes, and activates the current one
		void Shutdown() noexcept override;														// Unloads every Scene and releases the engine references
		void Update(float deltaTime) override;													// Updates the current Scene while simulating, and flushes every Scene's pending changes

		void UnloadAllScenes();																	// Clears the current Scene and destroys every Scene

		bool AddScene(std::unique_ptr<Scene> pScene);											// Takes ownership of a Scene, making it current if none is
		void RemoveScene(Scene* pScene);														// Destroys a Scene, clearing it as current if it was
		Scene* LoadScene(const std::filesystem::path& sceneFile,
			const std::filesystem::path& assetRoot);											// Loads a scene file, makes it current and removes the old current Scene; nullptr if it fails

		Scene* GetCurrentScene() const;															// Returns the current Scene, or nullptr
		void SetCurrentScene(Scene* pScene);													// Makes an owned Scene current and activates it
		int GetSceneIndex(Scene* pScene) const;													// Returns an owned Scene's index, or -1

		void SetProjectGravity(const Vector2f& gravity);										// Sets the project's default gravity and reapplies the current Scene's gravity
		Vector2f GetProjectGravity() const;														// Returns the project's gravity, or the physics settings' gravity if unset
		void ApplyCurrentSceneGravity();														// Applies the current Scene's gravity override, or the project's gravity
	};
}