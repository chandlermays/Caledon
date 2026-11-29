/*------------------------------
| File: FileOperations.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <filesystem>
#include <string>

namespace CaledonEditor
{
	/*-------------------------------------------------------------------------------------------------
	| --- FileOperations: The file system work behind the Project panel. Each returns false with  --- |
	| ---                 a message instead of throwing, and none of them knows about the project --- |
	| ---                 (the panel updates references afterwards)                               --- |
	-------------------------------------------------------------------------------------------------*/
	namespace FileOperations
	{
		bool CreateFolder(const std::filesystem::path& folder, std::string& outError);								// Makes a new, empty folder
		bool Rename(const std::filesystem::path& from, const std::filesystem::path& to, std::string& outError);		// Renames or moves a file or folder; refuses to replace a different one
		bool Copy(const std::filesystem::path& from, const std::filesystem::path& to, std::string& outError);		// Copies a file, or a folder with everything in it
		bool MoveToRecycleBin(const std::filesystem::path& path, std::string& outError);							// Deletes to the Recycle Bin (Windows), so it can be restored
		bool ShowInExplorer(const std::filesystem::path& path);														// Opens Explorer with the file or folder selected
		std::filesystem::path MakeUniquePath(const std::filesystem::path& wanted);									// Returns the path, or "Name 1.ext", "Name 2.ext"... if it is taken
	}
}