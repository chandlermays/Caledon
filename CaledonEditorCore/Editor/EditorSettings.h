/*------------------------------
| File: EditorSettings.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "CaledonEngine/Systems/Serialization/JsonFile.h"

#include <string_view>

namespace CaledonEngine
{
	class Project;
}

namespace CaledonEditor
{
	/*--------------------------------------------------------------------------------------------------
	| EditorSettings
	| ------------------------------------
	| Role:
	|	Provides persistent per-project preferences for the Editor.
	|
	| Responsibility:
	|	Loads and saves named JSON sections in the project's Library/EditorSettings.json file.
	|	Allows individual Editor panels to maintain their own preferences while preserving settings
	|	belonging to other sections. Returns an empty JSON object when a section is missing or the
	|	settings file cannot be read, and writes updates atomically. Treats settings as optional
	|	preferences, so read and write failures do not interrupt normal Editor operation.
	--------------------------------------------------------------------------------------------------*/
	namespace EditorSettings
	{
		CaledonEngine::Json Load(const CaledonEngine::Project& project, std::string_view section);								// Returns a settings section, or an empty object if missing
		void Save(const CaledonEngine::Project& project, std::string_view section, CaledonEngine::Json value);					// Writes a settings section, preserving the other sections
	}
}