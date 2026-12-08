/*------------------------------
| File: Application.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <filesystem>
#include <memory>
#include <string>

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
	|	Serves as the game's entry point into the CaledonEngine runtime: the standalone player for
	|	a Caledon project.
	|
	| Responsibility:
	|	Finds the project manifest the way shipped engines do (Unity's <Game>_Data folder): a
	|	--project <path> argument first, for development, then <ExeDir>/<ExeName>_Data/<ExeName>.caledon,
	|	never the working directory. Loads the manifest, whose folder is the content root. Creates
	|	and configures the EngineManager from it: the window title, the physics settings and
	|	gravity, the reference resolution, and the required game module at its manifest path.
	|	Registers the subsystems in initialization order, logs the manifest's warnings and loads the
	|	manifest's first scene as the startup scene, then runs the main loop. Logs go to
	|	%LOCALAPPDATA%\Caledon\Logs\<Project>.txt. Shuts the engine down, also when the Application
	|	is destroyed.
	--------------------------------------------------------------------------------------------------*/
	class Application
	{
	private:
		std::unique_ptr<CaledonEngine::EngineManager> m_pEngineManager;									// Engine that runs the game, or nullptr before initialization

	public:
		Application();																					// Constructor
		~Application();																					// Destructor
		Application(const Application&) = delete;														// Prevent copy-construction
		Application& operator=(const Application&) = delete;											// Prevent copy-assignment
		Application(Application&&) = delete;															// Prevent move-construction
		Application& operator=(Application&&) = delete;													// Prevent move-assignment

		static std::filesystem::path FindProject(int argc, char* argv[], std::string& outError);		// Returns the manifest from --project or the shipped <ExeName>_Data folder

		bool Initialize(const std::filesystem::path& manifestPath, std::string& outError);				// Loads the project, then creates, configures, and starts the engine
		void Run();																						// Runs the engine's main loop
		void Shutdown();																				// Shuts the engine down and destroys it
	};
}