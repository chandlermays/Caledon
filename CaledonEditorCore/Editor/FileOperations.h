/*------------------------------
| File: FileOperations.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <filesystem>
#include <string>

namespace CaledonEditor
{
	/*--------------------------------------------------------------------------------------------------
	| FileOperations
	| ------------------------------------
	| Role:
	|	Provides file-system operations used by the Editor's Project panel.
	|
	| Responsibility:
	|	Creates folders, renames and moves files or folders, copies files and directory trees, and
	|	deletes items through the Windows Recycle Bin when available. Provides an operation for
	|	opening Windows Explorer with a file or folder selected, and generates unique paths by
	|	appending numbered suffixes when a requested name is already taken. Prevents rename and copy
	|	operations from replacing existing items, while allowing case-only renames. Reports operation
	|	failures through error messages rather than exceptions, and keeps project-reference updates
	|	outside the file-system operations.
	--------------------------------------------------------------------------------------------------*/
	namespace FileOperations
	{
		bool CreateFolder(const std::filesystem::path& folder, std::string& outError);								// Creates a folder, failing if anything already exists there
		bool Rename(const std::filesystem::path& from, const std::filesystem::path& to, std::string& outError);		// Renames or moves an item, refusing to replace another item
		bool Copy(const std::filesystem::path& from, const std::filesystem::path& to, std::string& outError);		// Copies a file or folder tree, refusing to replace an existing item
		bool MoveToRecycleBin(const std::filesystem::path& path, std::string& outError);							// Sends an item to the Recycle Bin on Windows, or deletes it elsewhere
		bool ShowInExplorer(const std::filesystem::path& path);														// Opens Explorer with the item selected (Windows only)
		std::filesystem::path MakeUniquePath(const std::filesystem::path& wanted);									// Returns the path, or the first numbered variant that doesn't exist
	}
}