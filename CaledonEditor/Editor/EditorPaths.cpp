/*------------------------------
| File: EditorPaths.cpp
| Author: Chandler Mays
------------------------------*/
#include "EditorPaths.h"

#include <cstdlib>
#include <system_error>

namespace
{
	/*-------------------------------------------------------------------------------------------
	| --- GetBaseFolder: Returns %LOCALAPPDATA% on Windows (XDG_DATA_HOME or ~/.local/share --- |
	| ---                elsewhere), or the working directory if neither is set             --- |
	-------------------------------------------------------------------------------------------*/
	std::filesystem::path GetBaseFolder()
	{
#ifdef _WIN32
		// _wdupenv_s instead of getenv: it is the CRT's safe form, and the wide version keeps non-ASCII user names intact
		wchar_t* pValue = nullptr;
		std::size_t length = 0;
		if (_wdupenv_s(&pValue, &length, L"LOCALAPPDATA") == 0 && pValue != nullptr)
		{
			std::filesystem::path folder{ pValue };
			std::free(pValue);
			return folder;
		}
		std::free(pValue);
#else
		if (const char* pData = std::getenv("XDG_DATA_HOME"); pData != nullptr && *pData != '\0')
			return std::filesystem::path{ pData };
		if (const char* pHome = std::getenv("HOME"); pHome != nullptr && *pHome != '\0')
			return std::filesystem::path{ pHome } / ".local" / "share";
#endif
		std::error_code error;
		return std::filesystem::current_path(error);
	}
}

/*-------------------------------------------------------------------------------
| --- GetUserDataFolder: Returns the per-user folder, creating it if needed --- |
-------------------------------------------------------------------------------*/
std::filesystem::path CaledonEditor::EditorPaths::GetUserDataFolder()
{
	const std::filesystem::path folder = GetBaseFolder() / "Caledon";

	std::error_code error;
	std::filesystem::create_directories(folder, error);		// Failing here only means nothing gets remembered
	return folder;
}

/*-----------------------------------------------------------------------------------------
| --- GetRecentProjectsFile: Returns the file that lists the recently opened projects --- |
-----------------------------------------------------------------------------------------*/
std::filesystem::path CaledonEditor::EditorPaths::GetRecentProjectsFile()
{
	return GetUserDataFolder() / "RecentProjects.json";
}

/*----------------------------------------------------------------------------------
| --- GetLayoutFile: Returns the file ImGui saves the Editor's panel layout to --- |
----------------------------------------------------------------------------------*/
std::filesystem::path CaledonEditor::EditorPaths::GetLayoutFile()
{
	return GetUserDataFolder() / "imgui.ini";
}
