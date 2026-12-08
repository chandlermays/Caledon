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
	/*--------------------------------------------------------------------------------------------------
	| RecentProjects
	| ------------------------------------
	| Role:
	|	Maintains the Project Hub's persistent list of recently opened projects and the last folder
	|	used when creating a project.
	|
	| Responsibility:
	|	Loads and saves project entries and the last creation folder to a per-user JSON file. Stores
	|	project manifest paths, names, and local last-opened timestamps, keeping the most recently
	|	opened project first and limiting the list to 20 entries. Moves an existing project to the
	|	top when it is opened again, identifying duplicate manifest paths with platform-appropriate
	|	path comparison. Supports removing entries without affecting their project files and checking
	|	whether a project's manifest still exists. Handles missing or invalid settings files by
	|	starting with an empty list, and writes updates atomically.
	--------------------------------------------------------------------------------------------------*/
	class RecentProjects
	{
	public:
		/*--------------------------------------------------------------------------------------------------
		| Entry
		| ------------------------------------
		| Role:
		|	Stores the information associated with a recently opened project.
		|
		| Responsibility:
		|	Records the project's manifest path, display name, and local timestamp indicating when it was
		|	last opened. Provides the data used to display and persist the Project Hub's recent projects
		|	list.
		--------------------------------------------------------------------------------------------------*/
		struct Entry
		{
			std::filesystem::path manifestPath;														// Absolute path to the project file
			std::string name;																		// Project name
			std::string lastOpened;																	// Local time it was last opened
		};

	private:
		std::filesystem::path m_file;																// Path to the recent projects file
		std::vector<Entry> m_entries;																// Projects, most recently opened first
		std::filesystem::path m_lastCreateFolder;													// Folder the last new project was created in

	public:
		static constexpr std::size_t kMaxEntries = 20;												// Maximum number of projects kept

		explicit RecentProjects(std::filesystem::path file);										// Constructor

		void Load();																				// Reads the list, starting empty if the file is missing or invalid
		bool Save() const;																			// Writes the list atomically

		void Add(const std::filesystem::path& manifestPath, const std::string& name);				// Moves a project to the top, adding it if needed
		void Remove(std::size_t index);																// Removes an entry without touching its files

		const std::vector<Entry>& GetEntries() const noexcept;										// Returns the projects, most recent first
		static bool IsMissing(const Entry& entry);													// Returns whether an entry's project file is gone

		const std::filesystem::path& GetLastCreateFolder() const noexcept;							// Returns the last creation folder
		void SetLastCreateFolder(const std::filesystem::path& folder);								// Sets the last creation folder
	};
}