/*------------------------------
| File: HubSubsystem.cpp
| Author: Chandler Mays
------------------------------*/
#include "HubSubsystem.h"

#include "CaledonEngine/Systems/Engine/EngineContext.h"
#include "CaledonEngine/Systems/Engine/EngineVersion.h"
#include "CaledonEngine/Systems/Engine/LoggingSubsystem.h"
#include "CaledonEngine/Systems/Input/Input.h"
#include "CaledonEngine/Systems/Input/InputSubsystem.h"
#include "CaledonEngine/Systems/Project/Project.h"
#include "CaledonEngine/Systems/Rendering/Renderer.h"
#include "CaledonEngine/Systems/Rendering/RenderingSubsystem.h"
#include "CaledonEngine/Systems/Serialization/JsonFile.h"
#include "CaledonEngine/Systems/Window/Window.h"
#include "CaledonEngine/Systems/Window/WindowSubsystem.h"

#include <ImGUI/imgui.h>

#include <algorithm>
#include <cstring>
#include <system_error>

namespace
{
	constexpr const char* kNewProjectPopup = "New Project";
	constexpr const char* kErrorPopup = "Project Hub";

	/*---------------------------------------------------------------------------------------------------
	| --- DisplayText: Writes a path as UTF-8 with the system's separators (backslashes on Windows) --- |
	---------------------------------------------------------------------------------------------------*/
	std::string DisplayText(const std::filesystem::path& path)
	{
		const std::u8string text = std::filesystem::path{ path }.make_preferred().u8string();
		return std::string{ text.begin(), text.end() };
	}

	/*------------------------------------------------------------------------------
	| --- CopyToBuffer: Copies UTF-8 text into a fixed ImGui text field buffer --- |
	------------------------------------------------------------------------------*/
	template<std::size_t N>
	void CopyToBuffer(char(&buffer)[N], const std::string& text)
	{
		const std::size_t length = std::min(text.size(), N - 1);
		std::memcpy(buffer, text.data(), length);
		buffer[length] = '\0';
	}
}

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*------------------------------------------------------------------------------------------
| --- Constructor: Constructs the Hub; a non-empty startupError is shown when it opens --- |
------------------------------------------------------------------------------------------*/
CaledonEditor::HubSubsystem::HubSubsystem(std::filesystem::path recentProjectsFile, std::string startupError, std::filesystem::path& outChosenManifest)
	: m_pContext{ nullptr }
	, m_pInput{ nullptr }
	, m_pNativeWindow{ nullptr }
	, m_gui{}
	, m_recentProjects{ std::move(recentProjectsFile) }
	, m_openDialog{}
	, m_locationDialog{}
	, m_chosenManifest{ outChosenManifest }
	, m_newName{}
	, m_newLocation{}
	, m_newProjectError{}
	, m_errorMessage{ std::move(startupError) }
	, m_requestNewProjectPopup{ false }
	, m_requestErrorPopup{ !m_errorMessage.empty() }
{
	m_chosenManifest.clear();
}

/*---------------------------------------------------------
| --- Destructor: Shuts the Hub down if still running --- |
---------------------------------------------------------*/
CaledonEditor::HubSubsystem::~HubSubsystem()
{
	Shutdown();
}

/*--------------------------------------------
| --- Name: Returns the Subsystem's name --- |
--------------------------------------------*/
std::string_view CaledonEditor::HubSubsystem::Name() const noexcept
{
	return kName;
}

/*---------------------------------------------------------------------------------------
| --- Initialize: Starts ImGui on the engine's window and reads the recent projects --- |
---------------------------------------------------------------------------------------*/
bool CaledonEditor::HubSubsystem::Initialize(CaledonEngine::EngineContext& context)
{
	using namespace CaledonEngine;

	WindowSubsystem* pWindowSubsystem = context.Get<WindowSubsystem>();
	RenderingSubsystem* pRendering = context.Get<RenderingSubsystem>();
	InputSubsystem* pInput = context.Get<InputSubsystem>();

	Window* pWindow = pWindowSubsystem ? pWindowSubsystem->GetWindow() : nullptr;
	Renderer* pRenderer = pRendering ? pRendering->GetRenderer() : nullptr;
	Input* pInputAPI = pInput ? pInput->GetInputAPI() : nullptr;
	if (!pWindow || !pRenderer || !pInputAPI)
	{
		CE_LOG(context, LogLevel::Error, "Hub", "Needs the Window, Input and Rendering subsystems. Register it after them");
		return false;
	}

	// The Hub is one fixed panel, so there is no layout worth saving
	if (!m_gui.Initialize(pWindow->GetNativeHandle(), pRenderer->GetNativeHandle()))
	{
		CE_LOG(context, LogLevel::Error, "Hub", "ImGui failed to start on the SDL3 window and renderer");
		return false;
	}

	pInputAPI->SetEventCallback([this](const void* pEvent)
		{
			m_gui.ProcessEvent(pEvent);
		});

	m_pContext = &context;
	m_pInput = pInput;
	m_pNativeWindow = pWindow->GetNativeHandle();

	m_recentProjects.Load();

	// New Project starts in the last folder a project was made in, or else beside the newest project
	std::filesystem::path location = m_recentProjects.GetLastCreateFolder();
	if (location.empty() && !m_recentProjects.GetEntries().empty())
	{
		location = m_recentProjects.GetEntries().front().manifestPath.parent_path().parent_path();
	}
	CopyToBuffer(m_newLocation, DisplayText(location));

	return true;
}

/*----------------------------------------------------------------
| --- Shutdown: Stops forwarding events and shuts ImGui down --- |
----------------------------------------------------------------*/
void CaledonEditor::HubSubsystem::Shutdown() noexcept
{
	if (m_pInput && m_pInput->GetInputAPI())
	{
		m_pInput->GetInputAPI()->SetEventCallback(nullptr);
	}

	m_gui.Shutdown();

	m_pNativeWindow = nullptr;
	m_pInput = nullptr;
	m_pContext = nullptr;
}

/*--------------------------------------------------
| --- BeginFrame: Starts the Hub's ImGui frame --- |
--------------------------------------------------*/
void CaledonEditor::HubSubsystem::BeginFrame()
{
	m_gui.BeginFrame();
}

/*------------------------------------------------------------
| --- Render: Draws the Hub and hands it to the renderer --- |
------------------------------------------------------------*/
void CaledonEditor::HubSubsystem::Render()
{
	if (!m_gui.IsInitialized())
		return;

	PollDialogs();
	DrawHub();
	m_gui.EndFrame();
}

/*------------------------------------
| --- Private Method Definitions --- |
------------------------------------*/
/*---------------------------------------------------------
| --- PollDialogs: Collects the file dialogs' results --- |
---------------------------------------------------------*/
void CaledonEditor::HubSubsystem::PollDialogs()
{
	if (std::optional<std::filesystem::path> manifest = m_openDialog.TakeResult())
	{
		TryOpen(*manifest);
	}
	if (std::string error = m_openDialog.TakeError(); !error.empty())
	{
		ShowError("The Open Project dialog could not be shown: " + error);
	}

	if (std::optional<std::filesystem::path> folder = m_locationDialog.TakeResult())
	{
		CopyToBuffer(m_newLocation, DisplayText(*folder));
	}
	if (std::string error = m_locationDialog.TakeError(); !error.empty())
	{
		m_newProjectError = "The folder dialog could not be shown: " + error;
	}
}

/*---------------------------------------------------------------------------------------------------
| --- TryOpen: Loads a manifest. On success the project goes to the top of the recent list, its --- |
| ---          path is handed to main() and the Hub's engine is asked to quit                   --- |
---------------------------------------------------------------------------------------------------*/
bool CaledonEditor::HubSubsystem::TryOpen(const std::filesystem::path& manifestPath)
{
	using namespace CaledonEngine;

	Project project;
	if (!project.Load(manifestPath))
	{
		ShowError(project.GetWarnings().empty() ? "The project could not be opened" : project.GetWarnings().back());
		return false;
	}

	for ([[maybe_unused]] const std::string& warning : project.GetWarnings())
	{
		CE_LOG(*m_pContext, LogLevel::Warning, "Hub", warning);
	}

	m_recentProjects.Add(project.GetManifestPath(), project.GetName());
	if (!m_recentProjects.Save())
	{
		CE_LOG(*m_pContext, LogLevel::Warning, "Hub", "The recent projects list could not be saved");
	}

	m_chosenManifest = project.GetManifestPath();
	CE_LOG(*m_pContext, LogLevel::Display, "Hub", "Opening '" + project.GetName() + "'");
	m_pContext->RequestQuit();
	return true;
}

/*-------------------------------------------------------
| --- ShowError: Shows a message in the error popup --- |
-------------------------------------------------------*/
void CaledonEditor::HubSubsystem::ShowError(std::string message)
{
	if (m_pContext)
	{
		CE_LOG(*m_pContext, CaledonEngine::LogLevel::Error, "Hub", message);
	}
	m_errorMessage = std::move(message);
	m_requestErrorPopup = true;
}

/*--------------------------------------------------------
| --- DrawHub: Draws the Hub's one full-window panel --- |
--------------------------------------------------------*/
void CaledonEditor::HubSubsystem::DrawHub()
{
	const ImGuiViewport* pViewport = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(pViewport->WorkPos);
	ImGui::SetNextWindowSize(pViewport->WorkSize);

	constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus;
	if (ImGui::Begin("##ProjectHub", nullptr, kFlags))
	{
		ImGui::TextUnformatted("Caledon Project Hub");
		ImGui::SameLine();
		ImGui::TextDisabled("Engine %.*s", static_cast<int>(CaledonEngine::kEngineVersion.size()), CaledonEngine::kEngineVersion.data());
		ImGui::Separator();
		ImGui::Spacing();

		// Left: the actions. Right: the recent projects
		const bool isDialogOpen = m_openDialog.IsOpen() || m_locationDialog.IsOpen();
		const float buttonWidth = 180.0f;

		ImGui::BeginGroup();
		ImGui::BeginDisabled(isDialogOpen);
		if (ImGui::Button("New Project", ImVec2(buttonWidth, 0.0f)))
		{
			m_newName[0] = '\0';
			m_newProjectError.clear();
			m_requestNewProjectPopup = true;
		}
		if (ImGui::Button("Open Project...", ImVec2(buttonWidth, 0.0f)))
		{
			m_openDialog.ShowOpenFile(m_pNativeWindow, "Caledon Project", "caledon", {});
		}
		ImGui::EndDisabled();
		ImGui::Spacing();
		if (ImGui::Button("Quit", ImVec2(buttonWidth, 0.0f)))
		{
			m_pContext->RequestQuit();
		}
		ImGui::EndGroup();

		ImGui::SameLine(0.0f, 20.0f);
		ImGui::BeginGroup();
		DrawRecentProjects();
		ImGui::EndGroup();
	}
	ImGui::End();

	// Popups are opened here, outside the window, so they open on the same ID stack they are drawn on
	if (m_requestNewProjectPopup)
	{
		ImGui::OpenPopup(kNewProjectPopup);
		m_requestNewProjectPopup = false;
	}
	if (m_requestErrorPopup)
	{
		ImGui::OpenPopup(kErrorPopup);
		m_requestErrorPopup = false;
	}
	DrawNewProjectPopup();
	DrawErrorPopup();
}

/*-----------------------------------------------------------------------------------------------
| --- DrawRecentProjects: Draws the recent projects table. A project whose manifest is gone --- |
| ---                     is shown in red and can't be opened, only removed from the list   --- |
-----------------------------------------------------------------------------------------------*/
void CaledonEditor::HubSubsystem::DrawRecentProjects()
{
	ImGui::TextUnformatted("Recent Projects");

	const auto& entries = m_recentProjects.GetEntries();
	if (entries.empty())
	{
		ImGui::TextDisabled("No recent projects. Make a new one or open an existing .caledon file.");
		return;
	}

	constexpr ImGuiTableFlags kTableFlags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp;
	if (!ImGui::BeginTable("##RecentProjects", 4, kTableFlags, ImVec2(0.0f, ImGui::GetContentRegionAvail().y)))
		return;

	ImGui::TableSetupScrollFreeze(0, 1);
	ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 1.0f);
	ImGui::TableSetupColumn("Location", ImGuiTableColumnFlags_WidthStretch, 3.0f);
	ImGui::TableSetupColumn("Last Opened", ImGuiTableColumnFlags_WidthFixed);
	ImGui::TableSetupColumn("##Remove", ImGuiTableColumnFlags_WidthFixed);
	ImGui::TableHeadersRow();

	const bool isDialogOpen = m_openDialog.IsOpen() || m_locationDialog.IsOpen();
	std::size_t removeIndex = entries.size();
	std::filesystem::path openPath;

	for (std::size_t i = 0; i < entries.size(); ++i)
	{
		const RecentProjects::Entry& entry = entries[i];
		const bool isMissing = RecentProjects::IsMissing(entry);
		const std::string location = DisplayText(entry.manifestPath.parent_path());

		ImGui::PushID(static_cast<int>(i));
		ImGui::TableNextRow();

		ImGui::TableSetColumnIndex(0);
		if (isMissing)
		{
			ImGui::TextColored(ImVec4(0.9f, 0.35f, 0.35f, 1.0f), "%s (missing)", entry.name.c_str());
			ImGui::SetItemTooltip("The project file is no longer there:\n%s", location.c_str());
		}
		else
		{
			ImGui::BeginDisabled(isDialogOpen);
			if (ImGui::Selectable(entry.name.c_str(), false, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap))
			{
				openPath = entry.manifestPath;
			}
			ImGui::EndDisabled();
		}

		ImGui::TableSetColumnIndex(1);
		ImGui::TextDisabled("%s", location.c_str());

		ImGui::TableSetColumnIndex(2);
		ImGui::TextDisabled("%s", entry.lastOpened.c_str());

		ImGui::TableSetColumnIndex(3);
		if (ImGui::SmallButton("Remove"))
		{
			removeIndex = i;
		}
		ImGui::SetItemTooltip("Take it off this list (its files are left alone)");

		ImGui::PopID();
	}
	ImGui::EndTable();

	if (removeIndex < entries.size())
	{
		m_recentProjects.Remove(removeIndex);
		m_recentProjects.Save();
	}
	else if (!openPath.empty())
	{
		TryOpen(openPath);
	}
}

/*---------------------------------------------------------------------------------------------
| --- DrawNewProjectPopup: Draws the New Project popup (a name and a folder to put it in) --- |
---------------------------------------------------------------------------------------------*/
void CaledonEditor::HubSubsystem::DrawNewProjectPopup()
{
	using namespace CaledonEngine;

	ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSize(ImVec2(560.0f, 0.0f), ImGuiCond_Appearing);
	if (!ImGui::BeginPopupModal(kNewProjectPopup, nullptr, ImGuiWindowFlags_NoSavedSettings))
		return;

	if (ImGui::IsWindowAppearing())
	{
		ImGui::SetKeyboardFocusHere();
	}
	ImGui::InputText("Name", m_newName, kNameCapacity);

	ImGui::BeginDisabled(m_locationDialog.IsOpen());
	ImGui::SetNextItemWidth(ImGui::CalcItemWidth() - ImGui::CalcTextSize("Browse...").x - ImGui::GetStyle().FramePadding.x * 2.0f - ImGui::GetStyle().ItemInnerSpacing.x);
	ImGui::InputText("##Location", m_newLocation, kLocationCapacity);
	ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
	if (ImGui::Button("Browse..."))
	{
		m_locationDialog.ShowOpenFolder(m_pNativeWindow, JsonFile::PathFromText(m_newLocation));
	}
	ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
	ImGui::TextUnformatted("Location");
	ImGui::EndDisabled();

	const std::string name = m_newName;
	const std::filesystem::path location = JsonFile::PathFromText(m_newLocation);
	const bool isNameValid = Project::IsValidName(name);

	if (isNameValid && !location.empty())
	{
		const std::filesystem::path manifest = location / JsonFile::PathFromText(name) / JsonFile::PathFromText(name + std::string{ Project::kExtension });
		ImGui::TextDisabled("Creates %s", DisplayText(manifest).c_str());
	}
	else if (!name.empty() && !isNameValid)
	{
		ImGui::TextColored(ImVec4(0.9f, 0.35f, 0.35f, 1.0f), "A name can't have < > : \" / \\ | ? * or end in a dot or a space");
	}
	else
	{
		ImGui::TextDisabled("Makes <Location>/<Name>/ with the project file, Assets/Scenes/Main.scene and a .gitignore");
	}

	if (!m_newProjectError.empty())
	{
		ImGui::PushTextWrapPos(0.0f);
		ImGui::TextColored(ImVec4(0.9f, 0.35f, 0.35f, 1.0f), "%s", m_newProjectError.c_str());
		ImGui::PopTextWrapPos();
	}

	ImGui::Spacing();
	ImGui::BeginDisabled(!isNameValid || location.empty() || m_locationDialog.IsOpen());
	const bool create = ImGui::Button("Create", ImVec2(120.0f, 0.0f)) || (ImGui::IsKeyPressed(ImGuiKey_Enter) && isNameValid && !location.empty());
	ImGui::EndDisabled();
	ImGui::SameLine();
	const bool cancel = ImGui::Button("Cancel", ImVec2(120.0f, 0.0f)) || ImGui::IsKeyPressed(ImGuiKey_Escape);

	if (create && !m_locationDialog.IsOpen())
	{
		Project project;
		if (Project::Create(location, name, project, m_newProjectError))
		{
			CE_LOG(*m_pContext, LogLevel::Display, "Hub", "Created '" + DisplayText(project.GetManifestPath()) + "'");
			m_recentProjects.SetLastCreateFolder(location);
			ImGui::CloseCurrentPopup();
			TryOpen(project.GetManifestPath());
		}
	}
	else if (cancel && !m_locationDialog.IsOpen())
	{
		ImGui::CloseCurrentPopup();
	}

	ImGui::EndPopup();
}

/*-----------------------------------------------
| --- DrawErrorPopup: Draws the error popup --- |
-----------------------------------------------*/
void CaledonEditor::HubSubsystem::DrawErrorPopup()
{
	ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSize(ImVec2(480.0f, 0.0f), ImGuiCond_Appearing);
	if (!ImGui::BeginPopupModal(kErrorPopup, nullptr, ImGuiWindowFlags_NoSavedSettings))
		return;

	ImGui::PushTextWrapPos(0.0f);
	ImGui::TextUnformatted(m_errorMessage.c_str());
	ImGui::PopTextWrapPos();
	ImGui::Spacing();

	if (ImGui::Button("OK", ImVec2(120.0f, 0.0f)) || ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_Escape))
	{
		ImGui::CloseCurrentPopup();
	}
	ImGui::EndPopup();
}