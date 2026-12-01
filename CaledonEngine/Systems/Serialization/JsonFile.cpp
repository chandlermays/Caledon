/*------------------------------
| File: JsonFile.cpp
| Author: Chandler Mays
------------------------------*/
#include "JsonFile.h"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace
{
	using CaledonEngine::Json;

	/*----------------------------------------------------------------------------------------------------
	| --- WriteValue: Appends a JSON value to the text at an indent depth (Write's recursive helper) --- |
	----------------------------------------------------------------------------------------------------*/
	void WriteValue(const Json& value, int depth, std::string& out)
	{
		const auto indent = [&out](int count) { out.append(static_cast<std::size_t>(count), '\t'); };

		if (value.is_object())
		{
			if (value.empty())
			{
				out += "{}";
				return;
			}

			out += "{\n";
			bool isFirst = true;
			for (const auto& [key, item] : value.items())
			{
				if (!isFirst)
					out += ",\n";
				isFirst = false;

				indent(depth + 1);
				out += Json(key).dump();
				out += ": ";
				WriteValue(item, depth + 1, out);
			}
			out += "\n";
			indent(depth);
			out += "}";
			return;
		}

		if (value.is_array())
		{
			const bool isFlat = std::none_of(value.begin(), value.end(), [](const Json& item) { return item.is_structured(); });
			if (value.empty() || isFlat)
			{
				out += "[";
				for (std::size_t i = 0; i < value.size(); ++i)
				{
					if (i > 0)
						out += ", ";
					out += value[i].dump();
				}
				out += "]";
				return;
			}

			out += "[\n";
			for (std::size_t i = 0; i < value.size(); ++i)
			{
				if (i > 0)
					out += ",\n";
				indent(depth + 1);
				WriteValue(value[i], depth + 1, out);
			}
			out += "\n";
			indent(depth);
			out += "]";
			return;
		}

		out += value.dump();
	}
}

/*-------------------------------------------------------------------------------------------
| --- Write: Formats a JSON value as tab-indented text, keeping flat arrays on one line --- |
-------------------------------------------------------------------------------------------*/
std::string CaledonEngine::JsonFile::Write(const Json& value)
{
	std::string out;
	WriteValue(value, 0, out);
	return out;
}

/*---------------------------------------------------------------------------------------------------
| --- ReadText: Reads a whole file into a string; false (with the reason) if it can't be opened --- |
---------------------------------------------------------------------------------------------------*/
bool CaledonEngine::JsonFile::ReadText(const std::filesystem::path& path, std::string& outText, std::string& outError)
{
	std::ifstream file{ path, std::ios::binary };
	if (!file)
	{
		outError = "Could not open '" + path.string() + "'";
		return false;
	}

	std::stringstream buffer;
	buffer << file.rdbuf();
	outText = buffer.str();
	return true;
}

/*------------------------------------------------------------------------------------------------------------------------------------
| --- WriteTextAtomically: Writes text through a temporary file and a rename, so a failed write never leaves a half-written file --- |
------------------------------------------------------------------------------------------------------------------------------------*/
bool CaledonEngine::JsonFile::WriteTextAtomically(const std::filesystem::path& path, const std::string& text, std::string& outError)
{
	std::filesystem::path temporaryPath = path;
	temporaryPath += ".tmp";

	{
		std::ofstream file{ temporaryPath, std::ios::binary | std::ios::trunc };
		if (!file)
		{
			outError = "Could not open '" + temporaryPath.string() + "' for writing";
			return false;
		}
		file << text << '\n';
		if (!file)
		{
			outError = "Could not write '" + temporaryPath.string() + "'";
			return false;
		}
	}

	std::error_code error;
	std::filesystem::rename(temporaryPath, path, error);
	if (error)
	{
		outError = "Could not replace '" + path.string() + "': " + error.message();
		std::filesystem::remove(temporaryPath, error);
		return false;
	}
	return true;
}

/*----------------------------------------------------------------------------------------------
| --- PathToText: Converts a path to UTF-8 text with forward slashes (for saving in files) --- |
----------------------------------------------------------------------------------------------*/
std::string CaledonEngine::JsonFile::PathToText(const std::filesystem::path& path)
{
	const std::u8string text = path.generic_u8string();
	return std::string{ text.begin(), text.end() };
}

/*--------------------------------------------------------------------------------------
| --- PathFromText: Converts UTF-8 text with forward slashes back to a native path --- |
--------------------------------------------------------------------------------------*/
std::filesystem::path CaledonEngine::JsonFile::PathFromText(const std::string& text)
{
	return std::filesystem::path{ std::u8string{ text.begin(), text.end() } }.make_preferred();
}