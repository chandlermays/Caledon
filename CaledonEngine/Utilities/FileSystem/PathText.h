/*------------------------------
| File: PathText.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <filesystem>
#include <string>

namespace CaledonEngine
{
	/*--------------------------------------------------------------------------------------------------
	| PathText
	| ------------------------------------
	| Role:
	|	Converts between filesystem paths and the UTF-8 text stored in files and shown in messages.
	|
	| Responsibility:
	|	Writes paths as UTF-8 text with forward-slash separators, so saved files read the same on
	|	every platform, and turns that text back into native paths. Has no JSON dependency, so
	|	games can use it without pulling in the serialization library.
	--------------------------------------------------------------------------------------------------*/
	namespace PathText
	{
		std::string ToText(const std::filesystem::path& path);																// Converts a path to UTF-8 text with forward slashes (for saving in files)
		std::filesystem::path FromText(const std::string& text);															// Converts UTF-8 text with forward slashes back to a native path
	}
}