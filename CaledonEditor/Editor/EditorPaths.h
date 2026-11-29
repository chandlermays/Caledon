/*------------------------------
| File: EditorPaths.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <filesystem>

namespace CaledonEditor
{
	/*----------------------------------------------------------------------------------------------
	| --- EditorPaths: Where the Editor keeps its per-user files (recent projects, the panel   --- |
	| ---              layout). On Windows this is %LOCALAPPDATA%\Caledon: Local, not Roaming, --- |
	| ---              because the paths in it only make sense on this machine                 --- |
	----------------------------------------------------------------------------------------------*/
	namespace EditorPaths
	{
		std::filesystem::path GetUserDataFolder();									// Returns the per-user folder, creating it if needed
		std::filesystem::path GetRecentProjectsFile();								// Returns the file that lists the recently opened projects
		std::filesystem::path GetLayoutFile();										// Returns the file ImGui saves the Editor's panel layout to
	}
}
