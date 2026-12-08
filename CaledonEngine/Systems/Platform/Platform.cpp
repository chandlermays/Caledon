/*------------------------------
| File: Platform.cpp
| Author: Chandler Mays
------------------------------*/
#include "Platform.h"

#include <cstdlib>
#include <system_error>

namespace
{
	/*----------------------------------------------------------------------------------------------
	| --- GetBaseFolder: Returns the platform's per-user data folder, or the working directory --- |
	----------------------------------------------------------------------------------------------*/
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

/*-------------------------------------
| --- Public Function Definitions --- |
-------------------------------------*/
/*-------------------------------------------------------------------------------------------
| --- GetUserDataDirectory: Returns the per-user Caledon folder (%LOCALAPPDATA%\Caledon --- |
-------------------------------------------------------------------------------------------*/
std::filesystem::path CaledonEngine::Platform::GetUserDataDirectory()
{
	const std::filesystem::path folder = GetBaseFolder() / "Caledon";

	std::error_code error;
	std::filesystem::create_directories(folder, error);		// Failing here only means nothing gets remembered
	return folder;
}

/*--------------------------------------------------------------------------------
| --- GetLogDirectory: Returns the folder log files go in (<user data>\Logs) --- |
--------------------------------------------------------------------------------*/
std::filesystem::path CaledonEngine::Platform::GetLogDirectory()
{
	const std::filesystem::path folder = GetUserDataDirectory() / "Logs";

	std::error_code error;
	std::filesystem::create_directories(folder, error);		// Failing here means the log file can't open, which Logging reports
	return folder;
}
