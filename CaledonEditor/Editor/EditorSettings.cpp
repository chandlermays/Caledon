/*------------------------------
| File: EditorSettings.cpp
| Author: Chandler Mays
------------------------------*/
#include "EditorSettings.h"

#include "CaledonEngine/Systems/Assets/AssetPath.h"
#include "CaledonEngine/Systems/Project/Project.h"

#include <string>
#include <system_error>

namespace
{
	/*--------------------------------------------------------------------
	| --- GetFile: Returns the project's Library/EditorSettings.json --- |
	--------------------------------------------------------------------*/
	std::filesystem::path GetFile(const CaledonEngine::Project& project)
	{
		return project.Resolve(CaledonEngine::AssetPath{ "Library/EditorSettings.json" });
	}

	/*----------------------------------------------------------------------
	| --- ReadAll: Reads the whole settings file (empty if unreadable) --- |
	----------------------------------------------------------------------*/
	CaledonEngine::Json ReadAll(const std::filesystem::path& file)
	{
		std::string text;
		std::string error;
		if (!CaledonEngine::JsonFile::ReadText(file, text, error))
			return CaledonEngine::Json::object();

		CaledonEngine::Json root = CaledonEngine::Json::parse(text, nullptr, false);
		return root.is_object() ? root : CaledonEngine::Json::object();
	}
}

/*--------------------------------------------------------------------
| --- Load: Returns a section (an empty object if there is none) --- |
--------------------------------------------------------------------*/
CaledonEngine::Json CaledonEditor::EditorSettings::Load(const CaledonEngine::Project& project, std::string_view section)
{
	const CaledonEngine::Json root = ReadAll(GetFile(project));
	const std::string key{ section };
	return (root.contains(key) && root[key].is_object()) ? root[key] : CaledonEngine::Json::object();
}

/*------------------------------------------------------
| --- Save: Replaces a section, keeping the others --- |
------------------------------------------------------*/
void CaledonEditor::EditorSettings::Save(const CaledonEngine::Project& project, std::string_view section, CaledonEngine::Json value)
{
	const std::filesystem::path file = GetFile(project);
	std::error_code error;
	std::filesystem::create_directories(file.parent_path(), error);

	CaledonEngine::Json root = ReadAll(file);
	root[std::string{ section }] = std::move(value);

	std::string writeError;
	CaledonEngine::JsonFile::WriteTextAtomically(file, CaledonEngine::JsonFile::Write(root), writeError);
}
