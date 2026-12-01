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
|	Creates the Game::Application, initializes the engine and its required subsystems, and runs
|	the main loop. Returns an error code if initialization fails and allows the Application
|	destructor to handle engine shutdown when execution ends.
--------------------------------------------------------------------------------------------------*/
#include "Application.h"

/*----------------------------------------------
| --- Main: Entry point of the application --- |
----------------------------------------------*/
int main()
{
	Game::Application app;

	if (!app.Initialize())
		return -1;

	app.Run();

	return 0;
}