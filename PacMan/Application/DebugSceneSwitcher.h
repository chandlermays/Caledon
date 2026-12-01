/*------------------------------
| File: DebugSceneSwitcher.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "CaledonEngine/Systems/Engine/ISubsystem.h"
#include "CaledonEngine/Systems/Engine/IUpdatable.h"
#include "CaledonEngine/Systems/Project/Project.h"

#include <memory>
#include <string_view>

namespace CaledonEngine
{
	class EngineContext;
	class InputActions;
	class Scene;
	struct Context;
}

namespace Game
{
	/*--------------------------------------------------------------------------------------------------
	| DebugSceneSwitcher
	| ------------------------------------
	| Role:
	|	Lets the player switch between the project's scenes with the number keys while Milestone 5
	|	is being tested. TEMPORARY: delete it (and its registration in Application.cpp) once
	|	Milestone 5 is finished; the game will then load its scenes itself.
	|
	| Responsibility:
	|	Loads the manifest's first scene when the engine starts. Owns a "Debug" InputActionMap whose
	|	button actions LoadScene1..LoadScene9 are bound to the 1..9 keys, added to the InputSubsystem
	|	beside the game module's InputActions. Key N loads the manifest's scene N (pressing the key of
	|	the scene that is playing reloads it). A switch loads the new scene, makes it current and only
	|	then removes the old one, so a scene that fails to load leaves the old one playing. Shows the
	|	playing scene's name in the window title and logs the manifest's warnings at startup.
	--------------------------------------------------------------------------------------------------*/
	class DebugSceneSwitcher final : public CaledonEngine::ISubsystem, public CaledonEngine::IUpdatable
	{
	private:
		static constexpr int kMaxSceneKeys = 9;													// Number of scene keys (1-9)

		CaledonEngine::Project m_project;														// Project whose scenes are played
		CaledonEngine::EngineContext* m_pContext;												// Engine context, set during initialization
		std::unique_ptr<CaledonEngine::InputActions> m_pInputActions;							// Debug actions bound to the scene keys
		CaledonEngine::Scene* m_pScene;															// Scene that is playing, or nullptr
		int m_sceneIndex;																		// Manifest index of the playing scene, or -1
		int m_requestedIndex;																	// Manifest index to load on the next update, or -1

		bool LoadScene(int index);																// Loads a manifest scene, makes it current, then removes the old one
		void OnLoadScene(const CaledonEngine::Context& context);								// Queues the scene for the pressed key

	public:
		static constexpr std::string_view kName = "DebugSceneSwitcher";							// Unique name used for registration and lookup

		explicit DebugSceneSwitcher(CaledonEngine::Project project);							// Constructor
		~DebugSceneSwitcher() override;															// Destructor
		DebugSceneSwitcher(const DebugSceneSwitcher&) = delete;									// Prevent copy-construction
		DebugSceneSwitcher& operator=(const DebugSceneSwitcher&) = delete;						// Prevent copy-assignment
		DebugSceneSwitcher(DebugSceneSwitcher&&) = delete;										// Prevent move-construction
		DebugSceneSwitcher& operator=(DebugSceneSwitcher&&) = delete;							// Prevent move-assignment

		std::string_view Name() const noexcept override;										// Returns the subsystem's name
		bool Initialize(CaledonEngine::EngineContext& context) override;						// Binds the scene keys and loads the first scene
		void Shutdown() noexcept override;														// Removes the scene keys and releases the engine references
		void Update(float deltaTime) override;													// Loads the requested scene, if any
	};
}