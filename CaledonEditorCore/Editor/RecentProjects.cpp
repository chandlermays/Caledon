/*------------------------------
| File: RecentProjects.cpp
| Author: Chandler Mays
------------------------------*/
#include "RecentProjects.h"

#include "CaledonEngine/Systems/Serialization/JsonFile.h"
#include "CaledonEngine/Utilities/FileSystem/PathText.h"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <cwctype>
#include <system_error>

namespace
{
	/*------------------------------------------------------------
	| --- NowAsText: Returns the local date and time as text --- |
	------------------------------------------------------------*/
	std::string NowAsText()
	{
		const std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
		std::tm local{};
#ifdef _WIN32
		localtime_s(&local, &now);
#else
		localtime_r(&now, &local);
#endif
		char buffer[32] = {};
		std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M", &local);
		return buffer;
	}

	/*------------------------------------------------------------------
	| --- IsSamePath: Returns whether two paths name the same file --- |
	------------------------------------------------------------------*/
	bool IsSamePath(const std::filesystem::path& a, const std::filesystem::path& b)
	{
		std::error_code error;
		if (std::filesystem::equivalent(a, b, error))
			return true;

#ifdef _WIN32
		std::wstring left = a.lexically_normal().wstring();
		std::wstring right = b.lexically_normal().wstring();
		const auto lower = [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); };
		std::transform(left.begin(), left.end(), left.begin(), lower);
		std::transform(right.begin(), right.end(), right.begin(), lower);
		return left == right;
#else
		return a.lexically_normal() == b.lexically_normal();
#endif
	}
}



/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*------------------------------------------------------------------------
| --- Constructor: Constructs the RecentProjects with default values --- |
------------------------------------------------------------------------*/
CaledonEditor::RecentProjects::RecentProjects(std::filesystem::path file)
	: m_file{ std::move(file) }
	, m_entries{}
	, m_lastCreateFolder{}
{ }

/*--------------------------------------------------------------------------------
| --- Load: Reads the list, starting empty if the file is missing or invalid --- |
--------------------------------------------------------------------------------*/
void CaledonEditor::RecentProjects::Load()
{
	using CaledonEngine::Json;

	m_entries.clear();
	m_lastCreateFolder.clear();

	std::string text;
	std::string error;
	if (!CaledonEngine::JsonFile::ReadText(m_file, text, error))
		return;

	const Json root = Json::parse(text, nullptr, false);		// No exceptions: a broken file just starts the list over
	if (!root.is_object())
		return;

	if (root.contains("lastCreateFolder") && root["lastCreateFolder"].is_string())
	{
		m_lastCreateFolder = CaledonEngine::PathText::FromText(root["lastCreateFolder"].get<std::string>());
	}

	if (!root.contains("projects") || !root["projects"].is_array())
		return;

	for (const Json& item : root["projects"])
	{
		if (!item.is_object() || !item.contains("path") || !item["path"].is_string())
			continue;

		Entry entry;
		entry.manifestPath = CaledonEngine::PathText::FromText(item["path"].get<std::string>());
		entry.name = item.value("name", entry.manifestPath.stem().string());
		entry.lastOpened = item.value("lastOpened", std::string{});
		m_entries.push_back(std::move(entry));

		if (m_entries.size() == kMaxEntries)
			break;
	}
}

/*------------------------------------------
| --- Save: Writes the list atomically --- |
------------------------------------------*/
bool CaledonEditor::RecentProjects::Save() const
{
	using CaledonEngine::Json;

	Json projects = Json::array();
	for (const Entry& entry : m_entries)
	{
		Json item = Json::object();
		item["path"] = CaledonEngine::PathText::ToText(entry.manifestPath);
		item["name"] = entry.name;
		item["lastOpened"] = entry.lastOpened;
		projects.push_back(std::move(item));
	}

	Json root = Json::object();
	root["formatVersion"] = 1;
	root["lastCreateFolder"] = CaledonEngine::PathText::ToText(m_lastCreateFolder);
	root["projects"] = std::move(projects);

	std::string error;
	return CaledonEngine::JsonFile::WriteTextAtomically(m_file, CaledonEngine::JsonFile::Write(root), error);
}

/*--------------------------------------------------------------
| --- Add: Moves a project to the top, adding it if needed --- |
--------------------------------------------------------------*/
void CaledonEditor::RecentProjects::Add(const std::filesystem::path& manifestPath, const std::string& name)
{
	std::error_code error;
	const std::filesystem::path absolutePath = std::filesystem::absolute(manifestPath, error).lexically_normal();

	m_entries.erase(std::remove_if(m_entries.begin(), m_entries.end(),
		[&absolutePath](const Entry& entry) { return IsSamePath(entry.manifestPath, absolutePath); }), m_entries.end());

	m_entries.insert(m_entries.begin(), Entry{ absolutePath, name, NowAsText() });
	if (m_entries.size() > kMaxEntries)
	{
		m_entries.resize(kMaxEntries);
	}
}

/*-------------------------------------------------------------
| --- Remove: Removes an entry without touching its files --- |
-------------------------------------------------------------*/
void CaledonEditor::RecentProjects::Remove(std::size_t index)
{
	if (index < m_entries.size())
	{
		m_entries.erase(m_entries.begin() + static_cast<std::ptrdiff_t>(index));
	}
}

/*-------------------------------------------------------------
| --- GetEntries: Returns the projects, most recent first --- |
-------------------------------------------------------------*/
const std::vector<CaledonEditor::RecentProjects::Entry>& CaledonEditor::RecentProjects::GetEntries() const noexcept
{
	return m_entries;
}

/*--------------------------------------------------------------------
| --- IsMissing: Returns whether an entry's project file is gone --- |
--------------------------------------------------------------------*/
bool CaledonEditor::RecentProjects::IsMissing(const Entry& entry)
{
	std::error_code error;
	return !std::filesystem::is_regular_file(entry.manifestPath, error);
}

/*---------------------------------------------------------------
| --- GetLastCreateFolder: Returns the last creation folder --- |
---------------------------------------------------------------*/
const std::filesystem::path& CaledonEditor::RecentProjects::GetLastCreateFolder() const noexcept
{
	return m_lastCreateFolder;
}

/*------------------------------------------------------------
| --- SetLastCreateFolder: Sets the last creation folder --- |
------------------------------------------------------------*/
void CaledonEditor::RecentProjects::SetLastCreateFolder(const std::filesystem::path& folder)
{
	m_lastCreateFolder = folder;
}