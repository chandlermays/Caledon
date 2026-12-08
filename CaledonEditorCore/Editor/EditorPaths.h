/*------------------------------
| File: EditorPaths.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <filesystem>

namespace CaledonEditor
{
	/*--------------------------------------------------------------------------------------------------
	| EditorPaths
	| ------------------------------------
	| Role:
	|	Provides paths to the Editor's per-user configuration and data files.
	|
	| Responsibility:
	|	Uses the engine's per-user Caledon folder (Platform::GetUserDataDirectory: LOCALAPPDATA on
	|	Windows, XDG_DATA_HOME or ~/.local/share elsewhere) and provides paths inside it for the
	|	recent projects list and the ImGui panel layout file.
	--------------------------------------------------------------------------------------------------*/
	namespace EditorPaths
	{
		std::filesystem::path GetUserDataFolder();									// Returns the Caledon data folder, creating it if needed
		std::filesystem::path GetRecentProjectsFile();								// Returns the path to the recent projects list
		std::filesystem::path GetLayoutFile();										// Returns the path to the ImGui panel layout file
	}
}