/*------------------------------
| File: AssetPath.cpp
| Author: Chandler Mays
------------------------------*/
#include "AssetPath.h"

#include <algorithm>

namespace
{
	/*---------------------------------------------------------
	| --- ToLower: Lowers one ASCII letter (others as is) --- |
	---------------------------------------------------------*/
	constexpr char ToLower(char c) noexcept
	{
		return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
	}
}

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*---------------------------------------------------------------------------------------------
| --- Constructor: Normalizes '\' to '/', drops "." parts, empty parts and a trailing '/' --- |
---------------------------------------------------------------------------------------------*/
CaledonEngine::AssetPath::AssetPath(std::string_view text)
{
	// A leading separator is never stripped: "/etc", "\\Assets" and UNC paths ("\\\\server\\share") keep a
	// leading '/', so IsValid rejects them instead of quietly turning them into project paths
	if (!text.empty() && (text.front() == '/' || text.front() == '\\'))
	{
		m_path = "/";
	}

	std::size_t start = 0;
	while (start <= text.size())
	{
		std::size_t end = text.find_first_of("/\\", start);
		if (end == std::string_view::npos)
			end = text.size();

		const std::string_view part = text.substr(start, end - start);
		if (!part.empty() && part != ".")
		{
			if (!m_path.empty() && m_path != "/")
				m_path += '/';
			m_path.append(part);
		}
		start = end + 1;
	}
}

/*----------------------------------------------------------------------
| --- GetString: Returns the path as text (as written, normalized) --- |
----------------------------------------------------------------------*/
const std::string& CaledonEngine::AssetPath::GetString() const noexcept
{
	return m_path;
}

/*---------------------------------------------
| --- IsEmpty: Checks if there is no path --- |
---------------------------------------------*/
bool CaledonEngine::AssetPath::IsEmpty() const noexcept
{
	return m_path.empty();
}

/*-------------------------------------------------------------------------------------------------
| --- IsValid: Checks it is relative and stays inside the project (no "..", no drive or root) --- |
-------------------------------------------------------------------------------------------------*/
bool CaledonEngine::AssetPath::IsValid() const noexcept
{
	if (m_path.empty() || m_path.front() == '/' || m_path.find(':') != std::string::npos)
		return false;

	std::size_t start = 0;
	while (start <= m_path.size())
	{
		std::size_t end = m_path.find('/', start);
		if (end == std::string::npos)
			end = m_path.size();
		if (std::string_view{ m_path }.substr(start, end - start) == "..")
			return false;
		start = end + 1;
	}
	return true;
}

/*---------------------------------------------------------
| --- GetFileName: Returns the last part ("Ball.png") --- |
---------------------------------------------------------*/
std::string_view CaledonEngine::AssetPath::GetFileName() const noexcept
{
	const std::size_t slash = m_path.rfind('/');
	return (slash == std::string::npos) ? std::string_view{ m_path } : std::string_view{ m_path }.substr(slash + 1);
}

/*-----------------------------------------------------------------------
| --- GetStem: Returns the file name without its extension ("Ball") --- |
-----------------------------------------------------------------------*/
std::string CaledonEngine::AssetPath::GetStem() const
{
	const std::string_view name = GetFileName();
	const std::size_t dot = name.rfind('.');
	return std::string{ (dot == std::string_view::npos || dot == 0) ? name : name.substr(0, dot) };
}

/*--------------------------------------------------------------------------------
| --- GetExtension: Returns the extension with its dot (".png"; "" for none) --- |
--------------------------------------------------------------------------------*/
std::string CaledonEngine::AssetPath::GetExtension() const
{
	const std::string_view name = GetFileName();
	const std::size_t dot = name.rfind('.');
	return (dot == std::string_view::npos || dot == 0) ? std::string{} : std::string{ name.substr(dot) };
}

/*----------------------------------------------------------------------------------------
| --- HasExtension: Compares the extension case-insensitively (pass it with its dot) --- |
----------------------------------------------------------------------------------------*/
bool CaledonEngine::AssetPath::HasExtension(std::string_view extension) const
{
	return EqualsNoCase(GetExtension(), extension);
}

/*----------------------------------------------------------------------------------
| --- GetParent: Returns the folder that holds it (empty for a top-level name) --- |
----------------------------------------------------------------------------------*/
CaledonEngine::AssetPath CaledonEngine::AssetPath::GetParent() const
{
	const std::size_t slash = m_path.rfind('/');
	return (slash == std::string::npos) ? AssetPath{} : AssetPath{ std::string_view{ m_path }.substr(0, slash) };
}

/*------------------------------------------------------
| --- operator/: Returns a path inside this folder --- |
------------------------------------------------------*/
CaledonEngine::AssetPath CaledonEngine::AssetPath::operator/(std::string_view name) const
{
	return m_path.empty() ? AssetPath{ name } : AssetPath{ m_path + "/" + std::string{ name } };
}

/*--------------------------------------------------------------------------------------
| --- IsUnder: Checks if it is somewhere inside the folder (not the folder itself) --- |
--------------------------------------------------------------------------------------*/
bool CaledonEngine::AssetPath::IsUnder(const AssetPath& folder) const
{
	const std::string& prefix = folder.m_path;
	return !prefix.empty() && m_path.size() > prefix.size() && m_path[prefix.size()] == '/'
		&& EqualsNoCase(std::string_view{ m_path }.substr(0, prefix.size()), prefix);
}

/*---------------------------------------------------------------------
| --- IsSameOrUnder: Checks if it is the other path, or inside it --- |
---------------------------------------------------------------------*/
bool CaledonEngine::AssetPath::IsSameOrUnder(const AssetPath& other) const
{
	return EqualsNoCase(m_path, other.m_path) || IsUnder(other);
}

/*-------------------------------------------------------------------------------------------------
| --- Rebase: Replaces a leading 'from' with 'to', so a renamed or moved file or folder keeps --- |
| ---         its references ("Assets/Old/Ball.png" -> "Assets/New/Ball.png")                 --- |
-------------------------------------------------------------------------------------------------*/
std::optional<CaledonEngine::AssetPath> CaledonEngine::AssetPath::Rebase(const AssetPath& from, const AssetPath& to) const
{
	if (EqualsNoCase(m_path, from.m_path))
		return to;
	if (!IsUnder(from))
		return std::nullopt;

	return AssetPath{ to.m_path + m_path.substr(from.m_path.size()) };
}

/*-------------------------------------------------
| --- operator==: Compares case-insensitively --- |
-------------------------------------------------*/
bool CaledonEngine::operator==(const AssetPath& a, const AssetPath& b) noexcept
{
	return AssetPath::EqualsNoCase(a.GetString(), b.GetString());
}

/*-------------------------------------------------
| --- operator!=: Compares case-insensitively --- |
-------------------------------------------------*/
bool CaledonEngine::operator!=(const AssetPath& a, const AssetPath& b) noexcept
{
	return !(a == b);
}

/*-------------------------------------------------------------------------
| --- operator<: Orders case-insensitively (for sorting and std::map) --- |
-------------------------------------------------------------------------*/
bool CaledonEngine::operator<(const AssetPath& a, const AssetPath& b) noexcept
{
	return AssetPath::LessNoCase(a.GetString(), b.GetString());
}

/*----------------------------------------------------------------
| --- EqualsNoCase: Compares two strings ignoring ASCII case --- |
----------------------------------------------------------------*/
bool CaledonEngine::AssetPath::EqualsNoCase(std::string_view a, std::string_view b) noexcept
{
	return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return ToLower(x) == ToLower(y); });
}

/*------------------------------------------------------------
| --- LessNoCase: Orders two strings ignoring ASCII case --- |
------------------------------------------------------------*/
bool CaledonEngine::AssetPath::LessNoCase(std::string_view a, std::string_view b) noexcept
{
	return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(), [](char x, char y) { return ToLower(x) < ToLower(y); });
}

/*---------------------------------------------------------------
| --- AssetPathHash: Hashes an AssetPath case-insensitively --- |
---------------------------------------------------------------*/
std::size_t CaledonEngine::AssetPathHash::operator()(const AssetPath& path) const noexcept
{
	std::string lowered = path.GetString();
	std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](char c) { return ToLower(c); });
	return std::hash<std::string>{}(lowered);
}