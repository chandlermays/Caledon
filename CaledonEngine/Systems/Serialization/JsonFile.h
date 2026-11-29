/*------------------------------
| File: JsonFile.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <nlohmann/json.hpp>

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace CaledonEngine
{
	// Keys stay in the order they are written, and floats are stored as float, so a value like 0.37f is
	// written as 0.37 (not 0.3700000047683716) and a saved file reloads to exactly the same values
	using Json = nlohmann::basic_json<nlohmann::ordered_map, std::vector, std::string, bool, std::int64_t, std::uint64_t, float>;

	/*--------------------------------------------------------------------------------------------------
	| --- JsonFile: The JSON helpers every Caledon file (scenes, projects, editor settings) shares --- |
	--------------------------------------------------------------------------------------------------*/
	namespace JsonFile
	{
		std::string Write(const Json& value);																				// Writes JSON with tabs, one key per line, and flat arrays on one line
		bool ReadText(const std::filesystem::path& path, std::string& outText, std::string& outError);						// Reads a whole file as text
		bool WriteTextAtomically(const std::filesystem::path& path, const std::string& text, std::string& outError);		// Writes a temporary file, then renames it over the old one

		std::string PathToText(const std::filesystem::path& path);															// Writes a path as UTF-8 text with '/' separators (JSON strings are UTF-8)
		std::filesystem::path PathFromText(const std::string& text);														// Reads a path written by PathToText
	}
}