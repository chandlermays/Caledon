/*------------------------------
| File: ProjectPanel.cpp
| Author: Chandler Mays
------------------------------*/
#include "ProjectPanel.h"

#include "Editor/FileOperations.h"
#include "Editor/SceneDocument.h"

#include "CaledonEngine/Systems/Engine/LoggingSubsystem.h"
#include "CaledonEngine/Systems/Project/Project.h"
#include "CaledonEngine/Systems/Serialization/JsonFile.h"

#include <ImGUI/imgui.h>

#include <algorithm>
#include <cstring>
#include <system_error>

namespace
{
	using CaledonEngine::AssetPath;

	enum class IconKind { Folder, Scene, Image, Other };

	const ImVec4 kErrorColor{ 0.95f, 0.40f, 0.40f, 1.0f };
	const ImVec4 kWarningColor{ 0.95f, 0.75f, 0.30f, 1.0f };
	const ImVec4 kOpenSceneColor{ 0.45f, 0.75f, 1.0f, 1.0f };

	/*----------------------------------------------------------------------
	| --- KindOf: Picks the icon for a file or folder by its extension --- |
	----------------------------------------------------------------------*/
	IconKind KindOf(const AssetPath& path, bool isFolder)
	{
		if (isFolder)
			return IconKind::Folder;

		if (path.HasExtension(".scene"))
			return IconKind::Scene;

		if (path.HasExtension(".png") || path.HasExtension(".jpg") || path.HasExtension(".jpeg") || path.HasExtension(".bmp"))
			return IconKind::Image;

		return IconKind::Other;
	}

	/*-------------------------------------------------------------------------
	| --- TypeName: Describes a file or folder for the list's Type column --- |
	-------------------------------------------------------------------------*/
	std::string TypeName(const AssetPath& path, bool isFolder)
	{
		switch (KindOf(path, isFolder))
		{
		case IconKind::Folder:	return "Folder";
		case IconKind::Scene:	return "Scene";
		case IconKind::Image:	return "Image";
		case IconKind::Other:	break;
		}
		const std::string extension = path.GetExtension();
		return extension.empty() ? std::string{ "File" } : extension.substr(1) + " file";
	}

	/*------------------------------------------------------------------------------------------------
	| --- DrawIcon: Draws a simple icon with shapes (textures aren't loaded yet): a folder, or a --- |
	| ---           page with the file type's extension on it                                    --- |
	------------------------------------------------------------------------------------------------*/
	void DrawIcon(ImDrawList* pDrawList, ImVec2 min, float size, const AssetPath& path, bool isFolder)
	{
		const float pad = size * 0.14f;
		const ImVec2 a{ min.x + pad, min.y + pad };
		const ImVec2 b{ min.x + size - pad, min.y + size - pad };
		const float rounding = size * 0.06f;

		const IconKind kind = KindOf(path, isFolder);
		if (kind == IconKind::Folder)
		{
			const ImU32 color = IM_COL32(222, 178, 82, 255);
			const float tabHeight = (b.y - a.y) * 0.16f;
			pDrawList->AddRectFilled(ImVec2(a.x, a.y + tabHeight * 0.4f), ImVec2(a.x + (b.x - a.x) * 0.42f, a.y + tabHeight * 1.6f), color, rounding);
			pDrawList->AddRectFilled(ImVec2(a.x, a.y + tabHeight), b, color, rounding);
			return;
		}

		ImU32 color = IM_COL32(140, 140, 150, 255);
		if (kind == IconKind::Scene)
			color = IM_COL32(70, 130, 200, 255);
		else if (kind == IconKind::Image)
			color = IM_COL32(80, 165, 100, 255);

		const float inset = (b.x - a.x) * 0.12f;
		pDrawList->AddRectFilled(ImVec2(a.x + inset, a.y), ImVec2(b.x - inset, b.y), color, rounding);

		std::string label = path.GetExtension();
		label = label.empty() ? std::string{ "?" } : label.substr(1);
		std::transform(label.begin(), label.end(), label.begin(), [](char c) { return static_cast<char>((c >= 'a' && c <= 'z') ? c - 'a' + 'A' : c); });
		if (label.size() > 5)
			label.resize(5);

		const ImVec2 textSize = ImGui::CalcTextSize(label.c_str());
		pDrawList->AddText(ImVec2((a.x + b.x - textSize.x) * 0.5f, (a.y + b.y - textSize.y) * 0.5f), IM_COL32(255, 255, 255, 230), label.c_str());
	}

	/*-----------------------------------------------------------------------
	| --- IsHidden: Hides dot-files and .tmp files (half-written saves) --- |
	-----------------------------------------------------------------------*/
	bool IsHidden(const std::string& name)
	{
		return name.empty() || name.front() == '.' || AssetPath{ name }.HasExtension(".tmp");
	}

	/*--------------------------------------------------------------
	| --- ToText: Turns a file name into UTF-8 text for the UI --- |
	--------------------------------------------------------------*/
	std::string ToText(const std::filesystem::path& name)
	{
		const std::u8string text = name.u8string();
		return std::string{ text.begin(), text.end() };
	}
}

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*------------------------------------------------------------------------------
| --- Constructor: Constructs the panel and reads its per-project settings --- |
------------------------------------------------------------------------------*/
CaledonEditor::ProjectPanel::ProjectPanel(CaledonEngine::Project& project, SceneDocument& document, CaledonEngine::LoggingSubsystem* pLogging, OpenSceneFunction openScene)
	: m_project{ project }
	, m_document{ document }
	, m_pLogging{ pLogging }
	, m_openScene{ std::move(openScene) }
	, m_root{}
	, m_hasAssetsFolder{ false }
	, m_sceneFiles{}
	, m_needsRescan{ true }
	, m_currentFolder{ "Assets" }
	, m_selected{}
	, m_expanded{}
	, m_viewMode{ ViewMode::Grid }
	, m_renaming{}
	, m_renameBuffer{}
	, m_shouldFocusRename{ false }
	, m_pendingAction{}
	, m_status{}
	, m_isStatusError{ false }
{
	m_expanded.insert(GetAssetsRoot());
	LoadSettings();
	Rescan();
}

/*-----------------------------------------------------------------------
| --- Draw: Draws the panel (rescanning first if something changed) --- |
-----------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::Draw(bool* pIsOpen)
{
	if (m_needsRescan)
	{
		Rescan();
	}

	if (!ImGui::Begin(kWindowName, pIsOpen))
	{
		ImGui::End();
		return;
	}

	DrawToolbar();
	ImGui::Separator();

	if (!m_hasAssetsFolder)
	{
		ImGui::TextDisabled("This project has no Assets folder.");
		if (ImGui::Button("Create Assets Folder"))
		{
			std::string error;
			if (FileOperations::CreateFolder(m_project.Resolve(GetAssetsRoot()), error))
				RequestRescan();
			else
				SetStatus(error, true);
		}
		ImGui::End();
		return;
	}

	// The status line keeps one line at the bottom
	const float statusHeight = ImGui::GetTextLineHeightWithSpacing();
	const float height = std::max(ImGui::GetContentRegionAvail().y - statusHeight, 50.0f);

	ImGui::BeginChild("##FolderTree", ImVec2(220.0f, height), ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX);
	DrawFolderTree(m_root);
	ImGui::EndChild();

	ImGui::SameLine();
	ImGui::BeginChild("##Contents", ImVec2(0.0f, height), ImGuiChildFlags_Borders);
	DrawContents();
	DrawFolderContextMenu(m_currentFolder);
	ImGui::EndChild();

	if (!m_status.empty())
	{
		ImGui::TextColored(m_isStatusError ? kErrorColor : kWarningColor, "%s", m_status.c_str());
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", m_status.c_str());
	}
	else
	{
		ImGui::TextDisabled("%s", m_selected.IsEmpty() ? m_currentFolder.GetString().c_str() : m_selected.GetString().c_str());
	}

	HandleShortcuts();
	ImGui::End();

	// Operations picked while drawing run now, so the tree is never changed while it is being walked
	if (m_pendingAction)
	{
		std::function<void()> action = std::move(m_pendingAction);
		m_pendingAction = nullptr;
		action();
	}
}

/*--------------------------------------------------------------
| --- RequestRescan: Rescans at the start of the next Draw --- |
--------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::RequestRescan() noexcept
{
	m_needsRescan = true;
}

/*---------------------------------------------------------------------------------------------
| --- GetCurrentFolder: Returns the folder whose contents are shown (Save As saves there) --- |
---------------------------------------------------------------------------------------------*/
const CaledonEngine::AssetPath& CaledonEditor::ProjectPanel::GetCurrentFolder() const noexcept
{
	return m_currentFolder;
}

/*-------------------------------------------------------------------------
| --- GetSceneFiles: Returns every .scene file found by the last scan --- |
-------------------------------------------------------------------------*/
const std::vector<CaledonEngine::AssetPath>& CaledonEditor::ProjectPanel::GetSceneFiles() const noexcept
{
	return m_sceneFiles;
}

/*------------------------------------
| --- Private Method Definitions --- |
------------------------------------*/
/*----------------------------------------------------------------------------------------------------
| --- Rescan: Rebuilds the tree from disk. The selection, open folders and current folder are    --- |
| ---         kept by path; if the current folder is gone, its nearest surviving parent is shown --- |
----------------------------------------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::Rescan()
{
	m_needsRescan = false;
	m_sceneFiles.clear();

	m_root = Entry{};
	m_root.path = GetAssetsRoot();
	m_root.name = m_root.path.GetString();
	m_root.isFolder = true;

	const std::filesystem::path assetsFolder = m_project.Resolve(m_root.path);
	std::error_code error;
	m_hasAssetsFolder = std::filesystem::is_directory(assetsFolder, error);
	if (m_hasAssetsFolder)
	{
		ScanFolder(m_root, assetsFolder);
	}

	while (!m_currentFolder.IsEmpty() && m_currentFolder != m_root.path && Find(m_currentFolder) == nullptr)
	{
		m_currentFolder = m_currentFolder.GetParent();
	}
	if (m_currentFolder.IsEmpty() || !m_currentFolder.IsSameOrUnder(m_root.path))
	{
		m_currentFolder = m_root.path;
	}

	if (!m_selected.IsEmpty() && Find(m_selected) == nullptr)
	{
		m_selected = AssetPath{};
	}
	if (!m_renaming.IsEmpty() && Find(m_renaming) == nullptr)
	{
		m_renaming = AssetPath{};
	}

	std::sort(m_sceneFiles.begin(), m_sceneFiles.end());
}

/*-------------------------------------------------------------------------------------------------
| --- ScanFolder: Fills a folder's children (folders first, then files, each sorted by name), --- |
| ---             leaving out dot-files and .tmp files                                        --- |
-------------------------------------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::ScanFolder(Entry& folder, const std::filesystem::path& absolutePath)
{
	std::error_code error;
	for (std::filesystem::directory_iterator it{ absolutePath, std::filesystem::directory_options::skip_permission_denied, error }, end; !error && it != end; it.increment(error))
	{
		Entry entry;
		entry.name = ToText(it->path().filename());
		if (IsHidden(entry.name))
			continue;

		entry.path = folder.path / entry.name;
		entry.isFolder = it->is_directory(error);
		if (entry.isFolder)
		{
			ScanFolder(entry, it->path());
		}
		else if (entry.path.HasExtension(".scene"))
		{
			m_sceneFiles.push_back(entry.path);
		}
		folder.children.push_back(std::move(entry));
	}

	std::sort(folder.children.begin(), folder.children.end(), [](const Entry& a, const Entry& b)
		{
			if (a.isFolder != b.isFolder)
				return a.isFolder;
			return AssetPath::LessNoCase(a.name, b.name);
		});
}

/*-----------------------------------------------------------------------------------
| --- Find: Finds an entry by path in the last scan (nullptr if it isn't there) --- |
-----------------------------------------------------------------------------------*/
const CaledonEditor::ProjectPanel::Entry* CaledonEditor::ProjectPanel::Find(const AssetPath& path) const
{
	if (path == m_root.path)
		return &m_root;
	if (!path.IsUnder(m_root.path))
		return nullptr;

	const Entry* pFolder = &m_root;
	while (pFolder)
	{
		const Entry* pNext = nullptr;
		for (const Entry& child : pFolder->children)
		{
			if (child.path == path)
				return &child;
			if (child.isFolder && path.IsUnder(child.path))
			{
				pNext = &child;
				break;
			}
		}
		pFolder = pNext;
	}
	return nullptr;
}

/*-------------------------------------------------------
| --- GetAssetsRoot: Returns the "Assets" AssetPath --- |
-------------------------------------------------------*/
CaledonEngine::AssetPath CaledonEditor::ProjectPanel::GetAssetsRoot() const
{
	return AssetPath{ "Assets" };
}

/*----------------------------------------------------------------------------------------
| --- GetSettingsFile: Returns Library/EditorSettings.json (per project, not in Git) --- |
----------------------------------------------------------------------------------------*/
std::filesystem::path CaledonEditor::ProjectPanel::GetSettingsFile() const
{
	return m_project.Resolve(AssetPath{ "Library/EditorSettings.json" });
}

/*--------------------------------------------------------------
| --- LoadSettings: Reads the view mode and current folder --- |
--------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::LoadSettings()
{
	using CaledonEngine::Json;

	std::string text;
	std::string error;
	if (!CaledonEngine::JsonFile::ReadText(GetSettingsFile(), text, error))
		return;

	const Json root = Json::parse(text, nullptr, false);
	if (!root.is_object() || !root.contains("projectPanel") || !root["projectPanel"].is_object())
		return;

	const Json& panel = root["projectPanel"];
	if (panel.contains("view") && panel["view"].is_string())
	{
		m_viewMode = (panel["view"].get<std::string>() == "List") ? ViewMode::List : ViewMode::Grid;
	}
	if (panel.contains("folder") && panel["folder"].is_string())
	{
		const AssetPath folder{ panel["folder"].get<std::string>() };
		if (folder.IsValid() && folder.IsSameOrUnder(GetAssetsRoot()))
		{
			m_currentFolder = folder;
			for (AssetPath parent = folder; !parent.IsEmpty(); parent = parent.GetParent())
				m_expanded.insert(parent);
		}
	}
}

/*-------------------------------------------------------------------------------------------
| --- SaveSettings: Writes the view mode and current folder, keeping any other settings --- |
-------------------------------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::SaveSettings() const
{
	using CaledonEngine::Json;

	const std::filesystem::path file = GetSettingsFile();
	std::error_code error;
	std::filesystem::create_directories(file.parent_path(), error);

	Json root = Json::object();
	std::string text;
	std::string readError;
	if (CaledonEngine::JsonFile::ReadText(file, text, readError))
	{
		Json existing = Json::parse(text, nullptr, false);
		if (existing.is_object())
			root = std::move(existing);
	}

	Json panel = Json::object();
	panel["view"] = (m_viewMode == ViewMode::List) ? "List" : "Grid";
	panel["folder"] = m_currentFolder.GetString();
	root["projectPanel"] = std::move(panel);

	std::string writeError;
	CaledonEngine::JsonFile::WriteTextAtomically(file, CaledonEngine::JsonFile::Write(root), writeError);	// Failing only loses a preference
}

/*----------------------------------------------------------------------------------------
| --- DrawToolbar: Draws Refresh, New, the view toggle and the current folder's path --- |
----------------------------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::DrawToolbar()
{
	if (ImGui::Button("Refresh"))
	{
		RequestRescan();
		m_status.clear();
	}
	ImGui::SetItemTooltip("Rescan the Assets folder (it also rescans when the Editor regains focus)");

	ImGui::SameLine();
	ImGui::BeginDisabled(!m_hasAssetsFolder);
	if (ImGui::Button("New..."))
	{
		ImGui::OpenPopup("##NewMenu");
	}
	if (ImGui::BeginPopup("##NewMenu"))
	{
		if (ImGui::MenuItem("Folder"))
		{
			const AssetPath folder = m_currentFolder;
			m_pendingAction = [this, folder] { DoNewFolder(folder); };
		}
		if (ImGui::MenuItem("Scene"))
		{
			const AssetPath folder = m_currentFolder;
			m_pendingAction = [this, folder] { DoNewScene(folder); };
		}
		ImGui::EndPopup();
	}
	ImGui::EndDisabled();

	ImGui::SameLine();
	const bool isGrid = (m_viewMode == ViewMode::Grid);
	if (ImGui::Button(isGrid ? "List View" : "Grid View"))
	{
		m_viewMode = isGrid ? ViewMode::List : ViewMode::Grid;
		SaveSettings();
	}

	// The current folder as clickable parts: Assets > Scenes > Levels
	ImGui::SameLine(0.0f, 20.0f);
	std::vector<AssetPath> parts;
	for (AssetPath part = m_currentFolder; !part.IsEmpty(); part = part.GetParent())
	{
		parts.push_back(part);
	}
	for (auto it = parts.rbegin(); it != parts.rend(); ++it)
	{
		if (it != parts.rbegin())
		{
			ImGui::SameLine(0.0f, 4.0f);
			ImGui::TextDisabled(">");
			ImGui::SameLine(0.0f, 4.0f);
		}

		ImGui::PushID(it->GetString().c_str());
		const std::string label{ it->GetFileName() };
		if (ImGui::SmallButton(label.c_str()))
		{
			const AssetPath folder = *it;
			m_pendingAction = [this, folder] { Navigate(folder); };
		}
		ImGui::PopID();
	}
}

/*--------------------------------------------------------------------------------------------------
| --- DrawFolderTree: Draws a folder and its subfolders. Clicking a folder shows its contents, --- |
| ---                 the arrow opens it, and items can be dropped onto it                     --- |
--------------------------------------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::DrawFolderTree(const Entry& folder)
{
	const bool hasSubfolders = std::any_of(folder.children.begin(), folder.children.end(), [](const Entry& child) { return child.isFolder; });

	ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_SpanAvailWidth;
	if (!hasSubfolders)
		flags |= ImGuiTreeNodeFlags_Leaf;
	if (folder.path == m_currentFolder)
		flags |= ImGuiTreeNodeFlags_Selected;

	ImGui::PushID(folder.path.GetString().c_str());
	ImGui::SetNextItemOpen(m_expanded.count(folder.path) > 0, ImGuiCond_Always);
	const bool isOpen = ImGui::TreeNodeEx("##Folder", flags, "%s", folder.name.c_str());

	if (ImGui::IsItemToggledOpen())
	{
		if (isOpen)
			m_expanded.insert(folder.path);
		else
			m_expanded.erase(folder.path);
	}
	else if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
	{
		const AssetPath path = folder.path;
		m_pendingAction = [this, path] { Navigate(path); m_selected = path; };
	}

	HandleItemInput(folder);
	DrawItemContextMenu(folder);

	if (isOpen)
	{
		for (const Entry& child : folder.children)
		{
			if (child.isFolder)
				DrawFolderTree(child);
		}
		ImGui::TreePop();
	}
	ImGui::PopID();
}

/*-------------------------------------------------------------------------------
| --- DrawContents: Draws the current folder's contents as a grid or a list --- |
-------------------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::DrawContents()
{
	const Entry* pFolder = Find(m_currentFolder);
	if (!pFolder)
		return;

	if (pFolder->children.empty())
	{
		ImGui::TextDisabled("This folder is empty. Right-click to add a folder or a scene.");
		return;
	}

	if (m_viewMode == ViewMode::Grid)
	{
		const float tileSize = 72.0f;
		const float cellWidth = tileSize + ImGui::GetStyle().ItemSpacing.x;
		const int columns = std::max(1, static_cast<int>((ImGui::GetContentRegionAvail().x + ImGui::GetStyle().ItemSpacing.x) / cellWidth));

		int column = 0;
		for (const Entry& entry : pFolder->children)
		{
			if (column > 0)
				ImGui::SameLine();
			DrawGridItem(entry, tileSize);
			column = (column + 1) % columns;
		}
		return;
	}

	constexpr ImGuiTableFlags kFlags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingStretchProp;
	if (ImGui::BeginTable("##ContentsList", 3, kFlags))
	{
		ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 3.0f);
		ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthStretch, 1.0f);
		ImGui::TableSetupColumn("Scene List", ImGuiTableColumnFlags_WidthStretch, 1.0f);
		ImGui::TableHeadersRow();

		for (const Entry& entry : pFolder->children)
		{
			DrawListItem(entry);
		}
		ImGui::EndTable();
	}
}

/*---------------------------------------------------------------------------------------------------
| --- DrawGridItem: Draws one tile: the icon, the name under it (or the rename field), and for  --- |
| ---               a scene in the manifest its place in the scene list (#0 is the startup one) --- |
---------------------------------------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::DrawGridItem(const Entry& entry, float tileSize)
{
	ImGui::PushID(entry.path.GetString().c_str());

	const float lineHeight = ImGui::GetTextLineHeight();
	const ImVec2 tile{ tileSize, tileSize + lineHeight + 4.0f };
	const ImVec2 start = ImGui::GetCursorScreenPos();

	ImGui::Selectable("##Tile", entry.path == m_selected, ImGuiSelectableFlags_AllowDoubleClick | ImGuiSelectableFlags_AllowOverlap, tile);
	HandleItemInput(entry);
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
	{
		ImGui::SetTooltip("%s", entry.path.GetString().c_str());
	}
	DrawItemContextMenu(entry);

	ImDrawList* pDrawList = ImGui::GetWindowDrawList();
	DrawIcon(pDrawList, start, tileSize, entry.path, entry.isFolder);

	const int sceneIndex = entry.isFolder ? -1 : m_project.FindScene(entry.path);
	if (sceneIndex >= 0)
	{
		const std::string badge = "#" + std::to_string(sceneIndex);
		pDrawList->AddText(ImVec2(start.x + 2.0f, start.y + 2.0f), IM_COL32(255, 220, 120, 255), badge.c_str());
	}

	const ImVec2 labelPos{ start.x, start.y + tileSize + 2.0f };
	if (entry.path == m_renaming)
	{
		const ImVec2 after = ImGui::GetCursorScreenPos();
		ImGui::SetCursorScreenPos(labelPos);
		DrawRenameField(tileSize);
		ImGui::SetCursorScreenPos(after);
	}
	else
	{
		// Long names are cut short with "..." (the tooltip has the whole path)
		std::string label = entry.name;
		if (ImGui::CalcTextSize(label.c_str()).x > tileSize)
		{
			while (!label.empty() && ImGui::CalcTextSize((label + "...").c_str()).x > tileSize)
				label.pop_back();
			label += "...";
		}

		const bool isOpenScene = (entry.path == m_document.GetPath());
		const float textWidth = ImGui::CalcTextSize(label.c_str()).x;
		const ImU32 color = isOpenScene ? ImGui::GetColorU32(kOpenSceneColor) : ImGui::GetColorU32(ImGuiCol_Text);
		pDrawList->AddText(ImVec2(labelPos.x + (tileSize - textWidth) * 0.5f, labelPos.y), color, label.c_str());
	}

	ImGui::PopID();
}

/*-----------------------------------------------------------------------------------
| --- DrawListItem: Draws one row: name (or the rename field), type, scene list --- |
-----------------------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::DrawListItem(const Entry& entry)
{
	ImGui::PushID(entry.path.GetString().c_str());
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);

	const bool isOpenScene = (entry.path == m_document.GetPath());
	const std::string label = (entry.isFolder ? "[" + entry.name + "]" : entry.name);
	if (entry.path == m_renaming)
	{
		ImGui::Selectable("##Row", true, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap);
		ImGui::SameLine(0.0f, 0.0f);
		DrawRenameField(ImGui::GetContentRegionAvail().x);
	}
	else
	{
		if (isOpenScene)
			ImGui::PushStyleColor(ImGuiCol_Text, kOpenSceneColor);
		ImGui::Selectable(label.c_str(), entry.path == m_selected, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick | ImGuiSelectableFlags_AllowOverlap);
		if (isOpenScene)
			ImGui::PopStyleColor();
		HandleItemInput(entry);
		DrawItemContextMenu(entry);
	}

	ImGui::TableSetColumnIndex(1);
	ImGui::TextDisabled("%s", TypeName(entry.path, entry.isFolder).c_str());

	ImGui::TableSetColumnIndex(2);
	const int sceneIndex = entry.isFolder ? -1 : m_project.FindScene(entry.path);
	if (sceneIndex == 0)
		ImGui::TextUnformatted("#0 (startup)");
	else if (sceneIndex > 0)
		ImGui::Text("#%d", sceneIndex);

	ImGui::PopID();
}

/*-------------------------------------------------------------------------------------------------
| --- DrawRenameField: Draws the rename field. Enter or clicking away renames; Escape cancels --- |
-------------------------------------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::DrawRenameField(float width)
{
	if (m_shouldFocusRename)
	{
		ImGui::SetKeyboardFocusHere();
		m_shouldFocusRename = false;
	}

	ImGui::SetNextItemWidth(width);
	const bool isEntered = ImGui::InputText("##Rename", m_renameBuffer, kNameCapacity, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
	if (isEntered)
	{
		m_pendingAction = [this] { CommitRename(); };
	}
	else if (ImGui::IsItemActive() && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
	{
		m_renaming = AssetPath{};				// The field isn't drawn next frame, so ImGui lets go of it
	}
	else if (ImGui::IsItemDeactivated())
	{
		m_pendingAction = [this] { CommitRename(); };	// Clicking away keeps the typed name, as in Explorer
	}
}

/*-----------------------------------------------------------------------------------------------
| --- DrawItemContextMenu: Draws an item's right-click menu. The Assets folder itself can't --- |
| ---                      be renamed, moved, duplicated or deleted                         --- |
-----------------------------------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::DrawItemContextMenu(const Entry& entry)
{
	if (!ImGui::BeginPopupContextItem("##ItemMenu"))
		return;

	const AssetPath path = entry.path;
	const bool isRoot = (path == m_root.path);
	const bool isScene = !entry.isFolder && path.HasExtension(".scene");
	m_selected = path;

	if (entry.isFolder || isScene)
	{
		if (ImGui::MenuItem("Open", "Enter"))
		{
			const Entry copy{ path, entry.name, entry.isFolder, {} };
			m_pendingAction = [this, copy] { Activate(copy); };
		}
		ImGui::Separator();
	}

	if (entry.isFolder)
	{
		if (ImGui::MenuItem("New Folder"))
			m_pendingAction = [this, path] { DoNewFolder(path); };
		if (ImGui::MenuItem("New Scene"))
			m_pendingAction = [this, path] { DoNewScene(path); };
		ImGui::Separator();
	}

	if (isScene)
	{
		const int index = m_project.FindScene(path);
		if (index == -1 && ImGui::MenuItem("Add to Scene List"))
			m_pendingAction = [this, path] { m_project.AddScene(path); SaveManifest(); };
		if (index != -1 && ImGui::MenuItem("Remove from Scene List"))
			m_pendingAction = [this, path] { m_project.RemoveScene(path); SaveManifest(); };
		if (index != 0 && ImGui::MenuItem("Set as Startup Scene"))
			m_pendingAction = [this, path] { m_project.SetStartupScene(path); SaveManifest(); };
		ImGui::Separator();
	}

	ImGui::BeginDisabled(isRoot);
	if (ImGui::MenuItem("Rename", "F2"))
		m_pendingAction = [this, path] { StartRename(path); };
	if (ImGui::MenuItem("Duplicate", "Ctrl+D"))
		m_pendingAction = [this, path] { DoDuplicate(path); };
	if (ImGui::MenuItem("Delete", "Del"))
		m_pendingAction = [this, path] { DoDelete(path); };
	ImGui::EndDisabled();

	ImGui::Separator();
	if (ImGui::MenuItem("Show in Explorer"))
		FileOperations::ShowInExplorer(m_project.Resolve(path));

	ImGui::EndPopup();
}

/*-----------------------------------------------------------------------------------
| --- DrawFolderContextMenu: Draws the menu for the contents area's empty space --- |
-----------------------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::DrawFolderContextMenu(const AssetPath& folder)
{
	if (!ImGui::BeginPopupContextWindow("##FolderMenu", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems))
		return;

	if (ImGui::MenuItem("New Folder"))
		m_pendingAction = [this, folder] { DoNewFolder(folder); };
	if (ImGui::MenuItem("New Scene"))
		m_pendingAction = [this, folder] { DoNewScene(folder); };
	ImGui::Separator();
	if (ImGui::MenuItem("Show in Explorer"))
		FileOperations::ShowInExplorer(m_project.Resolve(folder));
	if (ImGui::MenuItem("Refresh"))
		RequestRescan();

	ImGui::EndPopup();
}

/*-------------------------------------------------------------------------------------------------
| --- HandleItemInput: For the item just drawn: click selects, double-click opens, dragging   --- |
| ---                  starts a move (the payload is its AssetPath), and folders accept drops --- |
-------------------------------------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::HandleItemInput(const Entry& entry)
{
	const AssetPath path = entry.path;

	if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
	{
		m_selected = path;
		if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
		{
			const Entry copy{ path, entry.name, entry.isFolder, {} };
			m_pendingAction = [this, copy] { Activate(copy); };
		}
	}

	if (path != m_root.path && ImGui::BeginDragDropSource())
	{
		const std::string& text = path.GetString();
		ImGui::SetDragDropPayload(kDragPayload, text.c_str(), text.size() + 1);
		ImGui::TextUnformatted(entry.name.c_str());
		ImGui::EndDragDropSource();
	}

	if (entry.isFolder && ImGui::BeginDragDropTarget())
	{
		if (const ImGuiPayload* pPayload = ImGui::AcceptDragDropPayload(kDragPayload))
		{
			const AssetPath dragged{ static_cast<const char*>(pPayload->Data) };
			m_pendingAction = [this, dragged, path] { DoMove(dragged, path); };
		}
		ImGui::EndDragDropTarget();
	}
}

/*-----------------------------------------------------------------------------------------------------
| --- HandleShortcuts: While the panel has focus and no text field is active: F2 renames,         --- |
| ---                  Delete deletes, Ctrl+D duplicates, Enter opens, Backspace goes up a folder --- |
-----------------------------------------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::HandleShortcuts()
{
	if (!ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) || ImGui::IsAnyItemActive() || !m_renaming.IsEmpty() || m_pendingAction)
		return;

	if (ImGui::IsKeyPressed(ImGuiKey_Backspace, false) && m_currentFolder != m_root.path)
	{
		const AssetPath parent = m_currentFolder.GetParent();
		m_pendingAction = [this, parent] { Navigate(parent); };
		return;
	}

	const Entry* pSelected = m_selected.IsEmpty() ? nullptr : Find(m_selected);
	if (!pSelected)
		return;

	const AssetPath path = pSelected->path;
	const bool isRoot = (path == m_root.path);
	if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false))
	{
		const Entry copy{ path, pSelected->name, pSelected->isFolder, {} };
		m_pendingAction = [this, copy] { Activate(copy); };
	}
	else if (!isRoot && ImGui::IsKeyPressed(ImGuiKey_F2, false))
	{
		m_pendingAction = [this, path] { StartRename(path); };
	}
	else if (!isRoot && ImGui::IsKeyPressed(ImGuiKey_Delete, false))
	{
		m_pendingAction = [this, path] { DoDelete(path); };
	}
	else if (!isRoot && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_D))
	{
		m_pendingAction = [this, path] { DoDuplicate(path); };
	}
}

/*----------------------------------------------------------------------------------------
| --- Navigate: Shows a folder's contents and opens it (and its parents) in the tree --- |
----------------------------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::Navigate(const AssetPath& folder)
{
	const Entry* pFolder = Find(folder);
	if (!pFolder || !pFolder->isFolder)
		return;

	m_currentFolder = folder;
	for (AssetPath parent = folder.GetParent(); !parent.IsEmpty(); parent = parent.GetParent())
	{
		m_expanded.insert(parent);
	}
	SaveSettings();
}

/*----------------------------------------------------------------------
| --- Activate: Opens a folder, or asks the Editor to open a scene --- |
----------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::Activate(const Entry& entry)
{
	if (entry.isFolder)
	{
		Navigate(entry.path);
	}
	else if (entry.path.HasExtension(".scene") && m_openScene)
	{
		m_openScene(entry.path);
	}
}

/*-----------------------------------------------------------------------------------------------
| --- StartRename: Shows the rename field for an item, filled with its name (a file's stem, --- |
| ---              so its extension can't be changed by accident)                           --- |
-----------------------------------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::StartRename(const AssetPath& path)
{
	const Entry* pEntry = Find(path);
	if (!pEntry || path == m_root.path)
		return;

	const std::string name = pEntry->isFolder ? pEntry->name : path.GetStem();
	const std::size_t length = std::min(name.size(), kNameCapacity - 1);
	std::memcpy(m_renameBuffer, name.data(), length);
	m_renameBuffer[length] = '\0';

	m_renaming = path;
	m_selected = path;
	m_shouldFocusRename = true;
}

/*------------------------------------------------------------------------------------------------
| --- CommitRename: Renames the item to the typed name. The name must suit every system      --- |
| ---               (Project::IsValidName), a file keeps its extension, and nothing else may --- |
| ---               already have the name                                                    --- |
------------------------------------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::CommitRename()
{
	const AssetPath from = m_renaming;
	m_renaming = AssetPath{};

	const Entry* pEntry = Find(from);
	if (!pEntry)
		return;

	const std::string typed = m_renameBuffer;
	if (!CaledonEngine::Project::IsValidName(typed))
	{
		SetStatus("'" + typed + "' can't be used as a name (it is empty, too long, or has one of < > : \" / \\ | ? *)", true);
		return;
	}

	const std::string newName = pEntry->isFolder ? typed : typed + from.GetExtension();
	if (newName == pEntry->name)
		return;

	ApplyMove(from, from.GetParent() / newName, "Renamed");
}

/*-------------------------------------------------------------------------------------------------
| --- ApplyMove: Renames or moves on disk, then has the SceneDocument update the open scene's --- |
| ---            references and the scene list. Other scenes that still use the old path are  --- |
| ---            named in the status line (they aren't rewritten yet)                         --- |
-------------------------------------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::ApplyMove(const AssetPath& from, const AssetPath& to, const char* verb)
{
	std::string error;
	if (!FileOperations::Rename(m_project.Resolve(from), m_project.Resolve(to), error))
	{
		SetStatus(error, true);
		return;
	}

	const std::vector<AssetPath> stillReferring = m_document.OnAssetMoved(from, to);

	// The panel's own state follows the item
	if (std::optional<AssetPath> path = m_currentFolder.Rebase(from, to))
		m_currentFolder = *path;
	if (std::optional<AssetPath> path = m_selected.Rebase(from, to))
		m_selected = *path;

	std::set<AssetPath> expanded;
	for (const AssetPath& folder : m_expanded)
	{
		const std::optional<AssetPath> path = folder.Rebase(from, to);
		expanded.insert(path ? *path : folder);
	}
	m_expanded = std::move(expanded);

	if (stillReferring.empty())
	{
		m_status.clear();
		if (m_pLogging)
			m_pLogging->Log(CaledonEngine::LogLevel::Display, "Editor", std::string{ verb } + " '" + from.GetString() + "' to '" + to.GetString() + "'");
	}
	else
	{
		std::string names;
		for (const AssetPath& scene : stillReferring)
			names += (names.empty() ? "" : ", ") + scene.GetStem();
		SetStatus(std::to_string(stillReferring.size()) + " other scene(s) still refer to '" + from.GetString() + "' and were not updated: " + names, false);
	}

	SaveSettings();
	RequestRescan();
}

/*---------------------------------------------------------------------------------------
| --- DoMove: Moves an item into a folder (a drop). A folder can't go inside itself --- |
---------------------------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::DoMove(const AssetPath& item, const AssetPath& folder)
{
	if (item == m_root.path || item.GetParent() == folder)
		return;

	if (folder.IsSameOrUnder(item))
	{
		SetStatus("'" + item.GetString() + "' can't be moved into itself", true);
		return;
	}

	ApplyMove(item, folder / item.GetFileName(), "Moved");
}

/*--------------------------------------------------------------------
| --- DoDuplicate: Copies an item next to itself as "Name 1.ext" --- |
--------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::DoDuplicate(const AssetPath& item)
{
	if (item == m_root.path)
		return;

	const std::filesystem::path source = m_project.Resolve(item);
	const std::filesystem::path copy = FileOperations::MakeUniquePath(source);

	std::string error;
	if (!FileOperations::Copy(source, copy, error))
	{
		SetStatus(error, true);
		return;
	}

	m_selected = m_project.MakeAssetPath(copy);
	m_status.clear();
	RequestRescan();
}

/*---------------------------------------------------------------------------------------------------
| --- DoDelete: Moves an item to the Recycle Bin. The SceneDocument closes the open scene if it --- |
| ---           went with it, and takes deleted scenes off the scene list                       --- |
---------------------------------------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::DoDelete(const AssetPath& item)
{
	if (item == m_root.path)
		return;

	std::string error;
	if (!FileOperations::MoveToRecycleBin(m_project.Resolve(item), error))
	{
		SetStatus(error, true);
		return;
	}

	m_document.OnAssetDeleted(item);
	if (m_selected.IsSameOrUnder(item))
		m_selected = AssetPath{};

	m_status.clear();
	if (m_pLogging)
		m_pLogging->Log(CaledonEngine::LogLevel::Display, "Editor", "Moved '" + item.GetString() + "' to the Recycle Bin");
	RequestRescan();
}

/*----------------------------------------------------------------------------
| --- DoNewFolder: Makes "New Folder" in a folder and starts renaming it --- |
----------------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::DoNewFolder(const AssetPath& parent)
{
	const std::filesystem::path folder = FileOperations::MakeUniquePath(m_project.Resolve(parent / "New Folder"));

	std::string error;
	if (!FileOperations::CreateFolder(folder, error))
	{
		SetStatus(error, true);
		return;
	}

	m_expanded.insert(parent);
	Navigate(parent);
	Rescan();
	StartRename(m_project.MakeAssetPath(folder));
}

/*--------------------------------------------------------------------------------
| --- DoNewScene: Makes "New Scene.scene" in a folder and starts renaming it --- |
--------------------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::DoNewScene(const AssetPath& parent)
{
	const AssetPath scene = m_project.MakeAssetPath(FileOperations::MakeUniquePath(m_project.Resolve(parent / "New Scene.scene")));

	std::string error;
	if (!m_document.CreateSceneFile(scene, error))
	{
		SetStatus(error, true);
		return;
	}

	Navigate(parent);
	Rescan();
	StartRename(scene);
}

/*-------------------------------------------------------------------------
| --- SaveManifest: Writes the project file after a scene list change --- |
-------------------------------------------------------------------------*/
void CaledonEditor::ProjectPanel::SaveManifest()
{
	if (!m_project.Save())
	{
		SetStatus(m_project.GetWarnings().empty() ? "The project file could not be saved" : m_project.GetWarnings().back(), true);
	}
}

/*-----------------------------------------------------------
| --- SetStatus: Shows (and logs) an operation's result --- |
-----------------------------------------------------------*/
void CaledonEditor::ProjectPanel::SetStatus(std::string message, bool isError)
{
	if (m_pLogging)
	{
		m_pLogging->Log(isError ? CaledonEngine::LogLevel::Error : CaledonEngine::LogLevel::Warning, "Editor", message);
	}
	m_status = std::move(message);
	m_isStatusError = isError;
}