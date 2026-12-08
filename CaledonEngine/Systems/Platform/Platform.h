/*------------------------------
| File: Platform.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <filesystem>
#include <string>

namespace CaledonEngine
{
	/*--------------------------------------------------------------------------------------------------
	| Platform
	| ------------------------------------
	| Role:
	|	Answers questions about the machine the engine runs on that a host needs before (or without)
	|	starting the engine.
	|
	| Responsibility:
	|	Reports the folder the running executable is in (SDL_GetBasePath), so a player can find the
	|	content shipped beside it no matter what the working directory is. Shows a blocking error
	|	message box (SDL_ShowSimpleMessageBox) for failures that happen before there is a window or a
	|	log to report them in. Hosts call these instead of including SDL themselves. Finds the per-user
	|	Caledon data folder and the Logs folder inside it, creating them when asked for.
	--------------------------------------------------------------------------------------------------*/
	namespace Platform
	{
		std::filesystem::path GetExecutableDirectory();												// Returns the folder the running executable is in (empty if it can't be found)
		void ShowErrorMessage(const std::string& title, const std::string& message);				// Shows a blocking error message box (no window needed)

		std::filesystem::path GetUserDataDirectory();												// Returns the per-user Caledon folder (%LOCALAPPDATA%\Caledon), creating it if needed
		std::filesystem::path GetLogDirectory();													// Returns the folder log files go in (<user data>\Logs), creating it if needed
	}
}