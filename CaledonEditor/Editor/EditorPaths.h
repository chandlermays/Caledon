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
	|	Determines the appropriate per-user data directory for the current platform, using
	|	LOCALAPPDATA on Windows and XDG_DATA_HOME or ~/.local/share on other platforms. Falls back
	|	to the current working directory when no user data directory is available. Creates the
	|	Caledon data folder when requested and provides paths for the recent projects list and
	|	ImGui panel layout file.
	--------------------------------------------------------------------------------------------------*/
	namespace EditorPaths
	{
		std::filesystem::path GetUserDataFolder();									// Returns the Caledon data folder, creating it if needed
		std::filesystem::path GetRecentProjectsFile();								// Returns the path to the recent projects list
		std::filesystem::path GetLayoutFile();										// Returns the path to the ImGui panel layout file
	}
}