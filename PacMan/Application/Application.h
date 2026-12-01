/*------------------------------
| File: Application.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <memory>

namespace CaledonEngine
{
	class EngineManager;
}

namespace Game
{
	/*--------------------------------------------------------------------------------------------------
	| Application
	| ------------------------------------
	| Role:
	|	Serves as the game's entry point into the CaledonEngine runtime.
	|
	| Responsibility:
	|	Creates and configures the EngineManager, registers the subsystems required by the game in
	|	initialization order, and initializes the engine. Loads the PacMan game module through the
	|	ModuleSubsystem, registers the Sandbox subsystem, and starts the engine's main loop. Handles
	|	engine shutdown and resource cleanup, including automatic cleanup when the Application is
	|	destroyed.
	--------------------------------------------------------------------------------------------------*/
	class Application
	{
	private:
		std::unique_ptr<CaledonEngine::EngineManager> m_pEngineManager;							// The engine that owns and runs every subsystem

	public:
		Application();																			// Constructor
		~Application();																			// Destructor
		Application(const Application&) = delete;												// Prevent copy-construction
		Application& operator=(const Application&) = delete;									// Prevent copy-assignment
		Application(Application&&) = delete;													// Prevent move-construction
		Application& operator=(Application&&) = delete;											// Prevent move-assignment

		bool Initialize();																		// Registers the game's subsystems and initializes the engine
		void Run();																				// Runs the engine's main loop
		void Shutdown();																		// Shuts down and destroys the engine
	};
}