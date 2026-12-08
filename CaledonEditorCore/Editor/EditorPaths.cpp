/*------------------------------
| File: EditorPaths.cpp
| Author: Chandler Mays
------------------------------*/
#include "EditorPaths.h"

#include "CaledonEngine/Systems/Platform/Platform.h"

/*-----------------------------------------------------------------------------------
| --- GetUserDataFolder: Returns the Caledon data folder, creating it if needed --- |
-----------------------------------------------------------------------------------*/
std::filesystem::path CaledonEditor::EditorPaths::GetUserDataFolder()
{
	return CaledonEngine::Platform::GetUserDataDirectory();
}

/*-----------------------------------------------------------------------------
| --- GetRecentProjectsFile: Returns the path to the recent projects list --- |
-----------------------------------------------------------------------------*/
std::filesystem::path CaledonEditor::EditorPaths::GetRecentProjectsFile()
{
	return GetUserDataFolder() / "RecentProjects.json";
}

/*------------------------------------------------------------------------
| --- GetLayoutFile: Returns the path to the ImGui panel layout file --- |
------------------------------------------------------------------------*/
std::filesystem::path CaledonEditor::EditorPaths::GetLayoutFile()
{
	return GetUserDataFolder() / "imgui.ini";
}