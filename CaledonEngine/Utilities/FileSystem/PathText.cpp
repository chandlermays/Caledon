/*------------------------------
| File: PathText.cpp
| Author: Chandler Mays
------------------------------*/
#include "PathText.h"

/*------------------------------------------------------------------------------------------
| --- ToText: Converts a path to UTF-8 text with forward slashes (for saving in files) --- |
------------------------------------------------------------------------------------------*/
std::string CaledonEngine::PathText::ToText(const std::filesystem::path& path)
{
	const std::u8string text = path.generic_u8string();
	return std::string{ text.begin(), text.end() };
}

/*----------------------------------------------------------------------------------
| --- FromText: Converts UTF-8 text with forward slashes back to a native path --- |
----------------------------------------------------------------------------------*/
std::filesystem::path CaledonEngine::PathText::FromText(const std::string& text)
{
	return std::filesystem::path{ std::u8string{ text.begin(), text.end() } }.make_preferred();
}