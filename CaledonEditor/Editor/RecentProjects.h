/*------------------------------
| File: RecentProjects.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace CaledonEditor
{
	/*-------------------------------------------------------------------------------------------
	| --- RecentProjects: The Project Hub's list of recently opened projects, newest first, --- |
	| ---                 saved as JSON in the per-user folder. It also remembers the last  --- |
	| ---                 folder a project was created in, so New Project starts there      --- |
	-------------------------------------------------------------------------------------------*/
	class RecentProjects
	{
	public:
		struct Entry
		{
			std::filesystem::path manifestPath;														// The absolute path of the project's .caledon file
			std::string name;																		// The project's name when it was last opened
			std::string lastOpened;																	// When it was last opened (local time, "YYYY-MM-DD HH:MM")
		};

	private:
		std::filesystem::path m_file;																// The JSON file the list is saved to
		std::vector<Entry> m_entries;																// The projects, newest first
		std::filesystem::path m_lastCreateFolder;													// The folder the last new project was created in

	public:
		static constexpr std::size_t kMaxEntries = 20;												// Older entries drop off the end

		explicit RecentProjects(std::filesystem::path file);										// Constructor

		void Load();																				// Reads the list (a missing or broken file is an empty list)
		bool Save() const;																			// Writes the list back

		void Add(const std::filesystem::path& manifestPath, const std::string& name);				// Moves a project to the top of the list, adding it if needed
		void Remove(std::size_t index);																// Takes a project off the list (its files are left alone)

		const std::vector<Entry>& GetEntries() const noexcept;										// Returns the projects, newest first
		static bool IsMissing(const Entry& entry);													// Checks if a project's manifest no longer exists

		const std::filesystem::path& GetLastCreateFolder() const noexcept;							// Returns the folder the last new project was created in
		void SetLastCreateFolder(const std::filesystem::path& folder);								// Remembers the folder a new project was created in
	};
}
