/*------------------------------
| File: LoggingSubsystem.cpp
| Author: Chandler Mays
------------------------------*/
#include "LoggingSubsystem.h"

#include "Systems/Platform/Platform.h"
#include "Utilities/FileSystem/PathText.h"

#include <iostream>

/*---------------------------------------------------------------
| --- LevelToString: Returns the display name of a LogLevel --- |
---------------------------------------------------------------*/
namespace
{
	[[maybe_unused]] const char* LevelToString(CaledonEngine::LogLevel level) noexcept
	{
		switch (level)
		{
		case CaledonEngine::LogLevel::Error:		return "ERROR";
		case CaledonEngine::LogLevel::Warning:		return "WARNING";
		case CaledonEngine::LogLevel::Display:  	return "DISPLAY";
		case CaledonEngine::LogLevel::Log:			return "LOG";
		}

		return "?";
	}
}

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*-------------------------------------------------------
| --- Destructor: Cleans up any allocated resources --- |
-------------------------------------------------------*/
CaledonEngine::LoggingSubsystem::~LoggingSubsystem()
{
	// Log file is closed cleanly during Shutdown(), but if destroyed abruptly:
	std::lock_guard<std::mutex> lock{ m_mutex };
	if (m_logFile.is_open())
		m_logFile.close();
}

/*--------------------------------------------
| --- Name: Returns the Subsystem's name --- |
--------------------------------------------*/
std::string_view CaledonEngine::LoggingSubsystem::Name() const noexcept
{
	return kName;
}

/*--------------------------------------------------------------------
| --- Initialize: Opens the log file named in the config, if any --- |
--------------------------------------------------------------------*/
bool CaledonEngine::LoggingSubsystem::Initialize([[maybe_unused]] EngineContext& context)
{
#ifdef _DEBUG
	const std::string& logFilePath = context.Config().logFilePath;
	if (!logFilePath.empty())
	{
		const std::filesystem::path path = ResolveLogFilePath(logFilePath);
		m_logFile.open(path);
		if (!m_logFile.is_open())
		{
			std::cerr << "[ERROR] [Logging] Failed to open '" << PathText::ToText(path) << "'\n";
			return false;
		}
	}
#endif
	return true;
}

/*-------------------------------------------------------------------------------------------------
| --- ResolveLogFilePath: Returns where a configured log file goes: an absolute path as is, a --- |
| ---                     relative one inside Platform::GetLogDirectory() (empty = no file)   --- |
-------------------------------------------------------------------------------------------------*/
std::filesystem::path CaledonEngine::LoggingSubsystem::ResolveLogFilePath(const std::string& logFilePath)
{
	if (logFilePath.empty())
		return {};

	const std::filesystem::path path = PathText::FromText(logFilePath);
	return path.is_absolute() ? path : Platform::GetLogDirectory() / path;
}

/*---------------------------------------
| --- Shutdown: Closes the log file --- |
---------------------------------------*/
void CaledonEngine::LoggingSubsystem::Shutdown() noexcept
{
	try
	{
		std::lock_guard<std::mutex> lock{ m_mutex };
		if (m_logFile.is_open())
			m_logFile.close();
	}
	catch (...) {}
}

/*---------------------------------------------------------------
| --- Log: Writes a raw message to the console and log file --- |
---------------------------------------------------------------*/
void CaledonEngine::LoggingSubsystem::Log([[maybe_unused]] const std::string& message, [[maybe_unused]] bool newLine) noexcept
{
#ifdef _DEBUG
	try
	{
		std::lock_guard<std::mutex> lock{ m_mutex };

		std::cout << message;
		if (newLine) std::cout << '\n';

		if (m_logFile.is_open())
		{
			m_logFile << message;
			if (newLine) m_logFile << '\n';
			m_logFile.flush();
		}
	}
	catch (...) {}
#endif
}

/*--------------------------------------------------------------------
| --- Log: Writes a message prefixed with its level and category --- |
--------------------------------------------------------------------*/
void CaledonEngine::LoggingSubsystem::Log([[maybe_unused]] LogLevel level, [[maybe_unused]] std::string_view category, [[maybe_unused]] std::string_view message) noexcept
{
#ifdef _DEBUG
	try
	{
		std::string line;
		line.reserve(category.size() + message.size() + 16);
		line += '[';
		line += LevelToString(level);
		line += "] [";
		line += category;
		line += "] ";
		line += message;

		Log(line, true);
	}
	catch (...) {}
#endif
}