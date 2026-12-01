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
	| JsonFile
	| ------------------------------------
	| Role:
	|	Provides shared JSON and file-system utilities for reading and writing engine data.
	|
	| Responsibility:
	|	Serializes JSON values using consistent formatting, preserving key insertion order and keeping
	|	flat arrays on a single line for readable files and cleaner version-control diffs. Provides
	|	file-reading and atomic file-writing operations with error reporting, along with conversions
	|	between filesystem paths and UTF-8 text using forward-slash separators.
	--------------------------------------------------------------------------------------------------*/
	namespace JsonFile
	{
		std::string Write(const Json& value);																				// Formats a JSON value as tab-indented text, keeping flat arrays on one line
		bool ReadText(const std::filesystem::path& path, std::string& outText, std::string& outError);						// Reads a whole file into a string; false (with the reason) if it can't be opened
		bool WriteTextAtomically(const std::filesystem::path& path, const std::string& text, std::string& outError);		// Writes text through a temporary file and a rename, so a failed write never leaves a half-written file

		std::string PathToText(const std::filesystem::path& path);															// Converts a path to UTF-8 text with forward slashes (for saving in files)
		std::filesystem::path PathFromText(const std::string& text);														// Converts UTF-8 text with forward slashes back to a native path
	}
}