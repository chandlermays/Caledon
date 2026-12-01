/*------------------------------
| File: Main.cpp
| Author: Chandler Mays
------------------------------*/
/*--------------------------------------------------------------------------------------------------
| Entry Point: Standalone Player
| ------------------------------------
| Role:
|	Serves as the entry point for the standalone CaledonEngine game executable.
|
| Responsibility:
|	Finds the project to play (--project <path>, else <ExeDir>/<ExeName>_Data/<ExeName>.caledon),
|	creates the Game::Application from it and runs the main loop. Any failure before the game
|	runs is shown in an error message box and returns a non-zero exit code. The Application's
|	destructor shuts the engine down when execution ends.
--------------------------------------------------------------------------------------------------*/
#include "Application.h"

#include "CaledonEngine/Systems/Platform/Platform.h"

#include <string>

namespace
{
	constexpr const char* kErrorTitle = "PacMan";
}

/*----------------------------------------------
| --- Main: Entry point of the application --- |
----------------------------------------------*/
int main(int argc, char* argv[])
{
	std::string error;
	const std::filesystem::path manifestPath = Game::Application::FindProject(argc, argv, error);
	if (manifestPath.empty())
	{
		CaledonEngine::Platform::ShowErrorMessage(kErrorTitle, error);
		return 1;
	}

	Game::Application app;
	if (!app.Initialize(manifestPath, error))
	{
		CaledonEngine::Platform::ShowErrorMessage(kErrorTitle, error);
		return 1;
	}

	app.Run();
	return 0;
}
