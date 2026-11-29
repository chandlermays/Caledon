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
	/*-----------------------------------------------------------------------------------------------------
	| --- EditorSettings: Per-project Editor preferences in Library/EditorSettings.json (not in Git), --- |
	| ---                 one JSON object per panel ("projectPanel", "inspector"). Failing to read    --- |
	| ---                 or write only loses a preference, so neither reports an error               --- |
	-----------------------------------------------------------------------------------------------------*/
	namespace EditorSettings
	{
		CaledonEngine::Json Load(const CaledonEngine::Project& project, std::string_view section);				// Returns a section (an empty object if there is none)
		void Save(const CaledonEngine::Project& project, std::string_view section, CaledonEngine::Json value);	// Replaces a section, keeping the others
	}
}
