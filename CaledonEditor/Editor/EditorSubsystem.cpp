/*------------------------------
| File: EditorSubsystem.cpp
| Author: Chandler Mays
------------------------------*/
#include "EditorSubsystem.h"

#include "Editor/EditorSettings.h"

#include "CaledonEngine/Systems/Engine/EngineContext.h"
#include "CaledonEngine/Systems/Engine/SimulationState.h"
#include "CaledonEngine/Systems/Engine/LoggingSubsystem.h"
#include "CaledonEngine/Systems/Input/Input.h"
#include "CaledonEngine/Systems/Input/InputSubsystem.h"
#include "CaledonEngine/Systems/Module/ComponentRegistry.h"
#include "CaledonEngine/Systems/Module/ModuleSubsystem.h"
#include "CaledonEngine/Systems/Physics/LayerRegistry.h"
#include "CaledonEngine/Systems/Rendering/Renderer.h"
#include "CaledonEngine/Systems/Rendering/RenderingSubsystem.h"
#include "CaledonEngine/Systems/Scene/Scene.h"
#include "CaledonEngine/Systems/Scene/SceneSubsystem.h"
#include "CaledonEngine/Systems/Window/Window.h"
#include "CaledonEngine/Systems/Window/WindowSubsystem.h"

#include <ImGUI/imgui.h>
#include <ImGUI/imgui_internal.h>										// BeginViewportSideBar, FindWindowSettingsByID (docking branch)

#include <algorithm>
#include <cstring>
#include <memory>
#include <system_error>

namespace
{
	constexpr const char* kDiscardPopup = "Unsaved Changes";
	constexpr const char* kSaveAsPopup = "Save Scene As";
	constexpr const char* kErrorPopup = "Editor";
	constexpr const char* kStopPlayFirst = "Stop Play mode first";
	constexpr const char* kPlayModeSection = "playMode";					// Library/EditorSettings.json: { "tint": [r, g, b, a] } (0-255; a = how much is mixed in)
	constexpr std::array<int, 4> kDefaultPlayModeTint{ 255, 80, 80, 40 };	// A faint red, like Unity's Play mode tint
}

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*-------------------------------------------------------------------------
| --- Constructor: Constructs the EditorSubsystem with default values --- |
-------------------------------------------------------------------------*/
CaledonEditor::EditorSubsystem::EditorSubsystem(CaledonEngine::Project project, std::filesystem::path layoutFile, std::vector<std::string> startupWarnings, bool& outReturnToHub)
	: m_pContext{ nullptr }
	, m_pInput{ nullptr }
	, m_pRendering{ nullptr }
	, m_pModule{ nullptr }
	, m_pWindow{ nullptr }
	, m_gui{}
	, m_project{ std::move(project) }
	, m_layoutFile{ std::move(layoutFile) }
	, m_startupWarnings{ std::move(startupWarnings) }
	, m_pDocument{ nullptr }
	, m_pProjectPanel{ nullptr }
	, m_selection{}
	, m_pHierarchyPanel{ nullptr }
	, m_pInspectorPanel{ nullptr }
	, m_pSceneView{ nullptr }
	, m_pGamePanel{ nullptr }
	, m_windowTitle{}
	, m_returnToHub{ outReturnToHub }
	, m_pendingAction{}
	, m_afterSaveAsAction{}
	, m_saveAsError{}
	, m_errorMessage{}
	, m_saveAsName{}
	, m_showProjectPanel{ true }
	, m_showHierarchy{ true }
	, m_showInspector{ true }
	, m_showSceneView{ true }
	, m_showGameView{ true }
	, m_shouldResetLayout{ false }
	, m_hasCheckedLayout{ false }
	, m_shouldFocusSceneView{ false }
	, m_shouldFocusGameView{ false }
	, m_playModeTint{}
	, m_showImGuiDemo{ false }
	, m_isModuleBannerDismissed{ false }
	, m_requestDiscardPopup{ false }
	, m_requestSaveAsPopup{ false }
	, m_requestErrorPopup{ false }
{
	m_returnToHub = false;
}

/*-------------------------------------------
| --- Destructor: Shuts down the Editor --- |
-------------------------------------------*/
CaledonEditor::EditorSubsystem::~EditorSubsystem()
{
	Shutdown();
}

/*--------------------------------------------
| --- Name: Returns the subsystem's name --- |
--------------------------------------------*/
std::string_view CaledonEditor::EditorSubsystem::Name() const noexcept
{
	return kName;
}

/*----------------------------------------------------------------------------------------------------------
| --- Initialize: Starts ImGui, hooks into the engine, creates the panels, and loads the startup Scene --- |
----------------------------------------------------------------------------------------------------------*/
bool CaledonEditor::EditorSubsystem::Initialize(CaledonEngine::EngineContext& context)
{
	using namespace CaledonEngine;

	WindowSubsystem* pWindowSubsystem = context.Get<WindowSubsystem>();
	RenderingSubsystem* pRendering = context.Get<RenderingSubsystem>();
	InputSubsystem* pInput = context.Get<InputSubsystem>();
	SceneSubsystem* pScenes = context.Get<SceneSubsystem>();
	ComponentRegistry* pRegistry = context.Get<ComponentRegistry>();

	Window* pWindow = pWindowSubsystem ? pWindowSubsystem->GetWindow() : nullptr;
	Renderer* pRenderer = pRendering ? pRendering->GetRenderer() : nullptr;
	Input* pInputAPI = pInput ? pInput->GetInputAPI() : nullptr;
	if (!pWindow || !pRenderer || !pInputAPI || !pScenes || !pRegistry)
	{
		CE_LOG(context, LogLevel::Error, "Editor", "Needs the Window, Input, Rendering and Scene subsystems and the ComponentRegistry. Register it after them");
		return false;
	}

	if (!m_gui.Initialize(pWindow->GetNativeHandle(), pRenderer->GetNativeHandle(), m_layoutFile))
	{
		CE_LOG(context, LogLevel::Error, "Editor", "ImGui failed to start on the SDL3 window and renderer");
		return false;
	}

	// Every SDL event the InputSubsystem polls is shown to ImGui first
	pInputAPI->SetEventCallback([this](const void* pEvent)
		{
			m_gui.ProcessEvent(pEvent);
		});

	// The window's close button (and Alt+F4) asks about unsaved changes instead of quitting at once
	pInput->SetQuitHandler([this]
		{
			RequestExit();
		});

	m_pContext = &context;
	m_pInput = pInput;
	m_pRendering = pRendering;
	m_pModule = context.Get<ModuleSubsystem>();
	m_pWindow = pWindow;

	for ([[maybe_unused]] const std::string& warning : m_startupWarnings)
	{
		CE_LOG(context, LogLevel::Warning, "Editor", warning);
	}

	LoggingSubsystem* pLogging = context.Get<LoggingSubsystem>();
	m_pDocument = std::make_unique<SceneDocument>(m_project, *pScenes, *pRegistry, pLogging);
	m_pProjectPanel = std::make_unique<ProjectPanel>(m_project, *m_pDocument, pLogging, [this](const AssetPath& path)
		{
			RequestOpenScene(path);
		});
	m_pHierarchyPanel = std::make_unique<HierarchyPanel>(*m_pDocument, m_selection);
	m_pInspectorPanel = std::make_unique<InspectorPanel>(*m_pDocument, m_selection, *m_pProjectPanel, m_pModule, context.Get<LayerRegistry>());

	// The panels draw the scene themselves, through the project's reference aspect
	pRendering->SetDrawingCurrentScene(false);
	pRendering->SetReferenceResolution(m_project.GetReferenceWidth(), m_project.GetReferenceHeight());
	m_pSceneView = std::make_unique<SceneViewPanel>(*m_pDocument, m_selection, *pRendering);
	m_pGamePanel = std::make_unique<GamePanel>(*m_pDocument, *pRendering);
	pInput->SetActionInputEnabled(false);
	LoadPlayModeTint();

	if (!LoadStartupScene())
		return false;

	UpdateWindowTitle();
	CE_LOG(context, LogLevel::Display, "Editor", "Editor ready for '{}' (ImGui {})", m_project.GetName(), ImGui::GetVersion());
	return true;
}

/*-----------------------------------------------------------------------------------------------
| --- Shutdown: Unhooks from the engine, destroys the panels, and restores normal rendering --- |
-----------------------------------------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::Shutdown() noexcept
{
	// The InputSubsystem outlives the Editor (it was registered first), so nothing it holds may point at a dead Editor
	if (m_pInput)
	{
		m_pInput->SetActionInputEnabled(true);
		m_pInput->SetQuitHandler(nullptr);
		if (m_pInput->GetInputAPI())
		{
			m_pInput->GetInputAPI()->SetEventCallback(nullptr);
		}
	}

	m_gui.Shutdown();

	// Play mode ends with the Editor: the copy goes, and the engine is left in Edit
	if (m_pDocument && m_pDocument->IsPlaying())
	{
		m_pDocument->EndPlay();
	}
	if (m_pContext)
	{
		m_pContext->SetSimulationState(CaledonEngine::SimulationState::Edit);
	}

	// The Scene view saves its settings (with the open scene's camera) as it goes, so it goes before the document
	m_pGamePanel.reset();
	m_pSceneView.reset();
	m_pInspectorPanel.reset();
	m_pHierarchyPanel.reset();
	m_pProjectPanel.reset();
	m_pDocument.reset();
	m_selection.Clear();
	m_pendingAction = nullptr;
	m_afterSaveAsAction = nullptr;

	if (m_pRendering)
	{
		m_pRendering->SetDrawingCurrentScene(true);
	}

	m_pWindow = nullptr;
	m_pInput = nullptr;
	m_pRendering = nullptr;
	m_pModule = nullptr;
	m_pContext = nullptr;
}

/*----------------------------------------------
| --- BeginFrame: Starts a new ImGui frame --- |
----------------------------------------------*/
void CaledonEditor::EditorSubsystem::BeginFrame()
{
	m_gui.BeginFrame();
}

/*-------------------------------------------------------------
| --- Render: Draws the Editor's interface for this frame --- |
-------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::Render()
{
	if (!m_gui.IsInitialized())
		return;

	// Coming back from Explorer (or anything else) may have changed the files
	if (m_gui.ConsumeFocusGained())
	{
		m_pProjectPanel->RequestRescan();
		m_pDocument->CheckFileStillExists();
	}

	// A layout saved before the Scene view existed has nowhere to put it, so the default layout replaces it once
	if (!m_hasCheckedLayout)
	{
		m_hasCheckedLayout = true;
		if (ImGui::FindWindowSettingsByID(ImHashStr(SceneViewPanel::kWindowName)) == nullptr)
		{
			m_shouldResetLayout = true;
		}
	}

	// While playing, every window's background is tinted, so Play mode can't be mistaken for Edit
	const bool isTinted = IsPlaying();
	if (isTinted)
	{
		const ImVec4 base = ImGui::GetStyleColorVec4(ImGuiCol_WindowBg);
		const float amount = std::clamp(m_playModeTint[3], 0.0f, 1.0f);
		ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(
			base.x + (m_playModeTint[0] - base.x) * amount,
			base.y + (m_playModeTint[1] - base.y) * amount,
			base.z + (m_playModeTint[2] - base.z) * amount,
			base.w));
	}

	HandleShortcuts();
	DrawMainMenuBar();
	DrawToolbar();							// Under the menu bar, and like the banner before the dockspace
	DrawModuleBanner();						// Before the dockspace, so the dockspace fits the space left under it
	m_gui.DrawDockspace([this](unsigned int dockspaceId) { BuildDefaultLayout(dockspaceId); }, m_shouldResetLayout);
	m_shouldResetLayout = false;

	if (m_showSceneView)
	{
		m_pSceneView->Draw(&m_showSceneView);
	}
	if (m_showGameView)
	{
		m_pGamePanel->Draw(&m_showGameView);
	}
	if (m_shouldFocusSceneView)
	{
		ImGui::SetWindowFocus(SceneViewPanel::kWindowName);
		m_shouldFocusSceneView = false;
	}
	if (m_shouldFocusGameView)
	{
		ImGui::SetWindowFocus(GamePanel::kWindowName);
		m_shouldFocusGameView = false;
	}

	if (m_showHierarchy)
	{
		m_pHierarchyPanel->Draw(&m_showHierarchy);
	}
	if (m_showInspector)
	{
		m_pInspectorPanel->Draw(&m_showInspector);
	}
	if (m_showProjectPanel)
	{
		m_pProjectPanel->Draw(&m_showProjectPanel);
	}

	if (m_showImGuiDemo)
	{
		ImGui::ShowDemoWindow(&m_showImGuiDemo);
	}

	// Popups are opened here, at the top level, so they open on the same ID stack they are drawn on
	if (m_requestDiscardPopup)
	{
		ImGui::OpenPopup(kDiscardPopup);
		m_requestDiscardPopup = false;
	}
	if (m_requestSaveAsPopup)
	{
		ImGui::OpenPopup(kSaveAsPopup);
		m_requestSaveAsPopup = false;
	}
	if (m_requestErrorPopup)
	{
		ImGui::OpenPopup(kErrorPopup);
		m_requestErrorPopup = false;
	}
	DrawDiscardPopup();
	DrawSaveAsPopup();
	DrawErrorPopup();

	if (isTinted)
	{
		ImGui::PopStyleColor();
	}

	UpdateGameInput();
	UpdateWindowTitle();
	m_gui.EndFrame();
}

/*----------------------------------------------
| --- GetProject: Returns the open project --- |
----------------------------------------------*/
const CaledonEngine::Project& CaledonEditor::EditorSubsystem::GetProject() const noexcept
{
	return m_project;
}

/*------------------------------------------------------------------------
| --- MarkSceneDirty: Marks the open Scene as having unsaved changes --- |
------------------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::MarkSceneDirty()
{
	if (m_pDocument)
	{
		m_pDocument->MarkSceneDirty();
	}
}



/*------------------------------------
| --- Private Method Definitions --- |
------------------------------------*/
/*---------------------------------------------------------------------------------
| --- LoadStartupScene: Opens the project's startup Scene, or an untitled one --- |
---------------------------------------------------------------------------------*/
bool CaledonEditor::EditorSubsystem::LoadStartupScene()
{
	using namespace CaledonEngine;

	const AssetPath startup = m_project.GetStartupScene();
	if (startup.IsEmpty())
	{
		CE_LOG(*m_pContext, LogLevel::Warning, "Editor", "The project lists no scenes, so an untitled one was opened");
		m_pDocument->New();
		return m_pDocument->GetScene() != nullptr;
	}

	std::string error;
	if (!m_pDocument->Open(startup, error))
	{
		CE_LOG(*m_pContext, LogLevel::Error, "Editor", "{}; an untitled scene was opened instead", error);
		m_pDocument->New();
	}
	return m_pDocument->GetScene() != nullptr;
}

/*--------------------------------------------------------------------------------------------------------
| --- ConfirmDiscardChanges: Runs an action now, or after prompting if the Scene has unsaved changes --- |
--------------------------------------------------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::ConfirmDiscardChanges(std::function<void()> action)
{
	if (!m_pDocument || !m_pDocument->IsDirty())
	{
		action();
		return;
	}

	m_pendingAction = std::move(action);
	m_requestDiscardPopup = true;
}

/*--------------------------------------------------------------------------
| --- RequestOpenScene: Opens a Scene after confirming unsaved changes --- |
--------------------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::RequestOpenScene(const CaledonEngine::AssetPath& path)
{
	if (path == m_pDocument->GetPath() || IsPlaying())
		return;

	ConfirmDiscardChanges([this, path]
		{
			std::string error;
			if (m_pDocument->Open(path, error))
				m_selection.Clear();
			else
				ShowError(error);
		});
}

/*-------------------------------------------------------------------------------------
| --- RequestNewScene: Creates an untitled Scene after confirming unsaved changes --- |
-------------------------------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::RequestNewScene()
{
	if (IsPlaying())
		return;

	ConfirmDiscardChanges([this]
		{
			m_pDocument->New();
			m_selection.Clear();
		});
}

/*----------------------------------------------------------------------------------
| --- RequestCloseProject: Returns to the Hub after confirming unsaved changes --- |
----------------------------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::RequestCloseProject()
{
	// Closing never waits on Play mode: it stops (the Play copy's changes go), then asks about the open Scene's
	StopPlay();
	ConfirmDiscardChanges([this]
		{
			m_returnToHub = true;
			m_pContext->RequestQuit();
		});
}

/*-----------------------------------------------------------------------------
| --- RequestExit: Quits the application after confirming unsaved changes --- |
-----------------------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::RequestExit()
{
	// Quitting is never refused: Play mode stops first (its changes go), then the usual unsaved changes prompt
	StopPlay();
	ConfirmDiscardChanges([this]
		{
			m_pContext->RequestQuit();
		});
}

/*----------------------------------------------------------------------------------
| --- SaveScene: Saves the Scene to its file, or starts Save As if it has none --- |
----------------------------------------------------------------------------------*/
bool CaledonEditor::EditorSubsystem::SaveScene()
{
	if (IsPlaying())
		return false;

	if (!m_pDocument->HasFile())
	{
		BeginSaveAs(nullptr);
		return false;
	}

	std::string error;
	if (!m_pDocument->Save(error))
	{
		ShowError(error);
		return false;
	}

	CE_LOG(*m_pContext, CaledonEngine::LogLevel::Display, "Editor", "Saved '{}'", m_pDocument->GetPath().GetString());
	return true;
}

/*---------------------------------------------------------------------------------
| --- BeginSaveAs: Opens the Save As popup with an action to run after saving --- |
---------------------------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::BeginSaveAs(std::function<void()> afterSave)
{
	if (IsPlaying())
		return;

	const std::string name = m_pDocument->HasFile() ? m_pDocument->GetPath().GetStem() : std::string{ "New Scene" };
	const std::size_t length = std::min(name.size(), kNameCapacity - 1);
	std::memcpy(m_saveAsName, name.data(), length);
	m_saveAsName[length] = '\0';

	m_saveAsError.clear();
	m_afterSaveAsAction = std::move(afterSave);
	m_requestSaveAsPopup = true;
}

/*----------------------------------------------------------
| --- ShowError: Logs an error and shows it in a popup --- |
----------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::ShowError(std::string message)
{
	CE_LOG(*m_pContext, CaledonEngine::LogLevel::Error, "Editor", message);
	m_errorMessage = std::move(message);
	m_requestErrorPopup = true;
}

/*-------------------------------------------------------------------------------------------
| --- UpdateWindowTitle: Sets the window title from the project, Scene, and dirty state --- |
-------------------------------------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::UpdateWindowTitle()
{
	if (!m_pWindow || !m_pDocument)
		return;

	std::string title = "Caledon Editor - " + m_project.GetName() + " - " + m_pDocument->GetDisplayName() + (m_pDocument->IsDirty() ? "*" : "");
	if (IsPlaying())
	{
		title += (m_pContext->GetSimulationState() == CaledonEngine::SimulationState::Paused) ? " [Paused]" : " [Playing]";
	}
	if (title != m_windowTitle)
	{
		m_pWindow->SetTitle(title);
		m_windowTitle = title;
	}
}

/*--------------------------------------------------------------------------------------------------------------------------
| --- HandleShortcuts: Handles the Play, Pause, and Step shortcuts, plus save, new Scene, undo, and redo while editing --- |
--------------------------------------------------------------------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::HandleShortcuts()
{
	if (ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel))
		return;

	// While a text field is being typed in, Ctrl+Z and Ctrl+Y belong to the field; while any widget is held
	// (a drag in progress), undoing would let the drag's command record an old value from before the undo
	const bool isEditing = ImGui::GetIO().WantTextInput || ImGui::IsAnyItemActive();

	// Play mode (Unity's shortcuts): Ctrl+P plays or stops, Ctrl+Shift+P pauses, Ctrl+Alt+P steps
	if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiMod_Alt | ImGuiKey_P, ImGuiInputFlags_RouteGlobal))
	{
		StepFrame();
		return;
	}
	if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_P, ImGuiInputFlags_RouteGlobal))
	{
		TogglePause();
		return;
	}
	if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_P, ImGuiInputFlags_RouteGlobal))
	{
		TogglePlay();
		return;
	}

	// While playing, the scene file shortcuts and Undo/Redo do nothing
	if (IsPlaying())
		return;

	if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_S, ImGuiInputFlags_RouteGlobal))
	{
		BeginSaveAs(nullptr);
	}
	else if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_S, ImGuiInputFlags_RouteGlobal))
	{
		SaveScene();
	}
	else if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_N, ImGuiInputFlags_RouteGlobal))
	{
		RequestNewScene();
	}
	else if (!isEditing && (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Y, ImGuiInputFlags_RouteGlobal) || ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z, ImGuiInputFlags_RouteGlobal)))
	{
		m_pDocument->Redo();
	}
	else if (!isEditing && ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Z, ImGuiInputFlags_RouteGlobal))
	{
		m_pDocument->Undo();
	}
}

/*----------------------------------------------------------------------
| --- BuildDefaultLayout: Docks the panels into the default layout --- |
----------------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::BuildDefaultLayout(unsigned int dockspaceId)
{
	const ImGuiViewport* pViewport = ImGui::GetMainViewport();

	ImGui::DockBuilderRemoveNode(dockspaceId);
	ImGui::DockBuilderAddNode(dockspaceId, static_cast<ImGuiDockNodeFlags>(ImGuiDockNodeFlags_DockSpace));
	ImGui::DockBuilderSetNodeSize(dockspaceId, pViewport->WorkSize);

	ImGuiID center = dockspaceId;
	const ImGuiID left = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 0.18f, nullptr, &center);
	const ImGuiID right = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.26f, nullptr, &center);
	const ImGuiID bottom = ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, 0.30f, nullptr, &center);

	ImGui::DockBuilderDockWindow(HierarchyPanel::kWindowName, left);
	ImGui::DockBuilderDockWindow(InspectorPanel::kWindowName, right);
	ImGui::DockBuilderDockWindow(ProjectPanel::kWindowName, bottom);
	ImGui::DockBuilderDockWindow(SceneViewPanel::kWindowName, center);					// Scene and Game share the middle as tabs, Unity-style
	ImGui::DockBuilderDockWindow(GamePanel::kWindowName, center);
	ImGui::DockBuilderFinish(dockspaceId);

	m_showHierarchy = true;
	m_showInspector = true;
	m_showProjectPanel = true;
	m_showSceneView = true;
	m_showGameView = true;
	m_shouldFocusSceneView = true;
}

/*----------------------------------------------------------------------------------------------------
| --- UpdateGameInput: Enables game input only while the game runs and the Game panel is focused --- |
----------------------------------------------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::UpdateGameInput()
{
	if (!m_pInput || !m_pContext)
		return;

	const bool isGameRunning = m_pContext->GetSimulationState() != CaledonEngine::SimulationState::Edit;
	m_pInput->SetActionInputEnabled(isGameRunning && m_showGameView && m_pGamePanel->IsFocused());
}

/*------------------------------------------------------------------------------------------------------------
| --- LoadPlayModeTint: Reads the Play mode tint from the editor settings (and writes the default there) --- |
------------------------------------------------------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::LoadPlayModeTint()
{
	using CaledonEngine::Json;

	std::array<int, 4> tint = kDefaultPlayModeTint;
	Json settings = EditorSettings::Load(m_project, kPlayModeSection);

	bool isValid = false;
	if (settings.is_object() && settings.contains("tint"))
	{
		const Json& value = settings["tint"];
		isValid = value.is_array() && value.size() == 4;
		for (std::size_t i = 0; isValid && i < 4; ++i)
		{
			isValid = value[i].is_number_integer() && value[i].get<int>() >= 0 && value[i].get<int>() <= 255;
			if (isValid)
				tint[i] = value[i].get<int>();
		}
	}

	if (!isValid)
	{
		tint = kDefaultPlayModeTint;
		if (!settings.is_object())
			settings = Json::object();
		settings["tint"] = Json::array({ tint[0], tint[1], tint[2], tint[3] });
		EditorSettings::Save(m_project, kPlayModeSection, std::move(settings));
	}

	for (std::size_t i = 0; i < 4; ++i)
	{
		m_playModeTint[i] = static_cast<float>(tint[i]) / 255.0f;
	}
}

/*--------------------------------------------------------------------------
| --- IsPlaying: Returns whether Play mode is running (Play or Paused) --- |
--------------------------------------------------------------------------*/
bool CaledonEditor::EditorSubsystem::IsPlaying() const noexcept
{
	return m_pDocument && m_pDocument->IsPlaying();
}

/*------------------------------------------------------------------------------
| --- StartPlay: Plays a copy of the open Scene and focuses the Game panel --- |
------------------------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::StartPlay()
{
	if (!m_pDocument || IsPlaying())
		return;

	std::string error;
	if (!m_pDocument->BeginPlay(error))
	{
		ShowError(error);
		return;
	}

	m_pContext->SetSimulationState(CaledonEngine::SimulationState::Play);
	m_selection.Prune(m_pDocument->GetScene());
	m_showGameView = true;
	m_shouldFocusGameView = true;
	CE_LOG(*m_pContext, CaledonEngine::LogLevel::Display, "Editor", "Playing '{}'", m_pDocument->GetDisplayName());
}

/*--------------------------------------------------------------------------------------
| --- StopPlay: Destroys the Play copy, returns to Edit and focuses the Scene view --- |
--------------------------------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::StopPlay()
{
	if (!IsPlaying())
		return;

	m_pContext->SetSimulationState(CaledonEngine::SimulationState::Edit);
	m_pDocument->EndPlay();
	m_selection.Prune(m_pDocument->GetScene());
	m_shouldFocusSceneView = true;
	CE_LOG(*m_pContext, CaledonEngine::LogLevel::Display, "Editor", "Stopped playing '{}'", m_pDocument->GetDisplayName());
}

/*---------------------------------------------------
| --- TogglePlay: Starts Play mode, or stops it --- |
---------------------------------------------------*/
void CaledonEditor::EditorSubsystem::TogglePlay()
{
	if (IsPlaying())
		StopPlay();
	else
		StartPlay();
}

/*------------------------------------------------------
| --- TogglePause: Pauses Play mode, or resumes it --- |
------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::TogglePause()
{
	using CaledonEngine::SimulationState;

	if (!IsPlaying())
		return;

	const SimulationState state = m_pContext->GetSimulationState();
	m_pContext->SetSimulationState(state == SimulationState::Paused ? SimulationState::Play : SimulationState::Paused);
}

/*---------------------------------------------------------------------
| --- StepFrame: While paused, runs one fixed step and one Update --- |
---------------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::StepFrame()
{
	if (IsPlaying() && m_pContext->GetSimulationState() == CaledonEngine::SimulationState::Paused)
	{
		m_pContext->RequestStep();
	}
}

/*---------------------------------------------------------------
| --- DrawMainMenuBar: Draws the File, Edit, and View menus --- |
---------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::DrawMainMenuBar()
{
	if (!ImGui::BeginMainMenuBar())
		return;

	const bool isPlaying = IsPlaying();
	if (ImGui::BeginMenu("File"))
	{
		// While playing, nothing may replace or save the open Scene (Close Project and Exit stop Play mode instead)
		if (ImGui::MenuItem("New Scene", "Ctrl+N", false, !isPlaying))
		{
			RequestNewScene();
		}
		if (isPlaying)
		{
			ImGui::SetItemTooltip("%s", kStopPlayFirst);
		}

		const std::vector<CaledonEngine::AssetPath>& scenes = m_pProjectPanel->GetSceneFiles();
		const bool isOpenMenuOpen = ImGui::BeginMenu("Open Scene", !scenes.empty() && !isPlaying);
		if (isPlaying)
		{
			ImGui::SetItemTooltip("%s", kStopPlayFirst);
		}
		if (isOpenMenuOpen)
		{
			for (const CaledonEngine::AssetPath& scene : scenes)
			{
				const int index = m_project.FindScene(scene);
				const std::string shortcut = (index >= 0) ? "#" + std::to_string(index) : std::string{};
				if (ImGui::MenuItem(scene.GetString().c_str(), shortcut.empty() ? nullptr : shortcut.c_str(), scene == m_pDocument->GetPath()))
				{
					RequestOpenScene(scene);
				}
			}
			ImGui::EndMenu();
		}

		ImGui::Separator();
		if (ImGui::MenuItem("Save Scene", "Ctrl+S", false, !isPlaying))
		{
			SaveScene();
		}
		if (isPlaying)
		{
			ImGui::SetItemTooltip("%s", kStopPlayFirst);
		}
		if (ImGui::MenuItem("Save Scene As...", "Ctrl+Shift+S", false, !isPlaying))
		{
			BeginSaveAs(nullptr);
		}
		if (isPlaying)
		{
			ImGui::SetItemTooltip("%s", kStopPlayFirst);
		}

		ImGui::Separator();
		if (ImGui::MenuItem("Close Project"))
		{
			RequestCloseProject();
		}
		if (ImGui::MenuItem("Exit", "Alt+F4"))
		{
			RequestExit();
		}
		ImGui::EndMenu();
	}

	if (ImGui::BeginMenu("Edit"))
	{
		const CommandHistory& history = m_pDocument->GetHistory();
		const std::string undoLabel = history.CanUndo() ? "Undo " + history.GetUndoName() : std::string{ "Undo" };
		const std::string redoLabel = history.CanRedo() ? "Redo " + history.GetRedoName() : std::string{ "Redo" };
		// Changes made while playing are never recorded, and the history belongs to the open Scene, so both wait for Stop
		if (ImGui::MenuItem(undoLabel.c_str(), "Ctrl+Z", false, history.CanUndo() && !isPlaying))
		{
			m_pDocument->Undo();
		}
		if (ImGui::MenuItem(redoLabel.c_str(), "Ctrl+Y", false, history.CanRedo() && !isPlaying))
		{
			m_pDocument->Redo();
		}
		ImGui::EndMenu();
	}

	if (ImGui::BeginMenu("View"))
	{
		ImGui::MenuItem(HierarchyPanel::kWindowName, nullptr, &m_showHierarchy);
		ImGui::MenuItem(InspectorPanel::kWindowName, nullptr, &m_showInspector);
		ImGui::MenuItem(ProjectPanel::kWindowName, nullptr, &m_showProjectPanel);
		ImGui::MenuItem(SceneViewPanel::kWindowName, nullptr, &m_showSceneView);
		ImGui::MenuItem(GamePanel::kWindowName, nullptr, &m_showGameView);
		ImGui::Separator();
		if (ImGui::MenuItem("Reset Layout"))
		{
			m_shouldResetLayout = true;
		}
		ImGui::Separator();
		ImGui::MenuItem("ImGui Demo", nullptr, &m_showImGuiDemo);
		ImGui::EndMenu();
	}

	// The project's name, right-aligned
	const std::string& projectName = m_project.GetName();
	const float nameWidth = ImGui::CalcTextSize(projectName.c_str()).x;
	ImGui::SameLine(ImGui::GetWindowWidth() - nameWidth - ImGui::GetStyle().ItemSpacing.x * 2.0f);
	ImGui::TextDisabled("%s", projectName.c_str());

	ImGui::EndMainMenuBar();
}

/*--------------------------------------------------------------------------------
| --- DrawToolbar: Draws the Play, Pause and Step buttons under the menu bar --- |
--------------------------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::DrawToolbar()
{
	using CaledonEngine::SimulationState;

	constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_MenuBar;
	if (!ImGui::BeginViewportSideBar("##Toolbar", ImGui::GetMainViewport(), ImGuiDir_Up, ImGui::GetFrameHeight(), kFlags))
	{
		ImGui::End();
		return;
	}

	if (ImGui::BeginMenuBar())
	{
		const SimulationState state = m_pContext->GetSimulationState();
		const bool isPlaying = IsPlaying();
		const bool isPaused = isPlaying && state == SimulationState::Paused;

		const float height = ImGui::GetFrameHeight();
		const ImVec2 buttonSize(height * 1.6f, height);
		const float spacing = ImGui::GetStyle().ItemSpacing.x;
		ImGui::SetCursorPosX((ImGui::GetWindowWidth() - (buttonSize.x * 3.0f + spacing * 2.0f)) * 0.5f);

		// One button: lit (the active Button color) when its mode is on, and its icon drawn over it
		const auto drawButton = [&](const char* id, bool isLit, bool isEnabled, const char* tooltip, auto drawIcon) -> bool
			{
				if (isLit)
					ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
				ImGui::BeginDisabled(!isEnabled);
				const bool isPressed = ImGui::Button(id, buttonSize);
				ImGui::EndDisabled();
				if (isLit)
					ImGui::PopStyleColor();

				ImGui::SetItemTooltip("%s", tooltip);

				const ImVec2 min = ImGui::GetItemRectMin();
				const ImVec2 max = ImGui::GetItemRectMax();
				const ImVec2 center((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
				const ImU32 color = ImGui::GetColorU32(isEnabled ? ImGuiCol_Text : ImGuiCol_TextDisabled);
				drawIcon(*ImGui::GetWindowDrawList(), center, height * 0.25f, color);
				return isPressed;
			};

		const auto playIcon = [](ImDrawList& drawList, ImVec2 c, float r, ImU32 color)
			{
				drawList.AddTriangleFilled(ImVec2(c.x - r * 0.8f, c.y - r), ImVec2(c.x - r * 0.8f, c.y + r), ImVec2(c.x + r, c.y), color);
			};
		const auto stopIcon = [](ImDrawList& drawList, ImVec2 c, float r, ImU32 color)
			{
				drawList.AddRectFilled(ImVec2(c.x - r * 0.85f, c.y - r * 0.85f), ImVec2(c.x + r * 0.85f, c.y + r * 0.85f), color);
			};
		const auto pauseIcon = [](ImDrawList& drawList, ImVec2 c, float r, ImU32 color)
			{
				drawList.AddRectFilled(ImVec2(c.x - r * 0.8f, c.y - r), ImVec2(c.x - r * 0.25f, c.y + r), color);
				drawList.AddRectFilled(ImVec2(c.x + r * 0.25f, c.y - r), ImVec2(c.x + r * 0.8f, c.y + r), color);
			};
		const auto stepIcon = [](ImDrawList& drawList, ImVec2 c, float r, ImU32 color)
			{
				drawList.AddRectFilled(ImVec2(c.x - r, c.y - r), ImVec2(c.x - r * 0.55f, c.y + r), color);
				drawList.AddTriangleFilled(ImVec2(c.x - r * 0.25f, c.y - r), ImVec2(c.x - r * 0.25f, c.y + r), ImVec2(c.x + r, c.y), color);
			};

		bool isPlayPressed = false;
		if (isPlaying)
			isPlayPressed = drawButton("##Play", true, true, "Stop (Ctrl+P)", stopIcon);
		else
			isPlayPressed = drawButton("##Play", false, true, "Play (Ctrl+P)", playIcon);

		const bool isPausePressed = drawButton("##Pause", isPaused, isPlaying, "Pause (Ctrl+Shift+P)", pauseIcon);
		const bool isStepPressed = drawButton("##Step", false, isPaused, "Step one fixed update while paused (Ctrl+Alt+P)", stepIcon);

		ImGui::EndMenuBar();

		// Acted on after the bar is finished, since starting or stopping swaps the scene the panels show
		if (isPlayPressed)		TogglePlay();
		if (isPausePressed)		TogglePause();
		if (isStepPressed)		StepFrame();
	}
	ImGui::End();
}

/*------------------------------------------------------------------------------------
| --- DrawModuleBanner: Draws a banner when the game module is missing or failed --- |
------------------------------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::DrawModuleBanner()
{
	using namespace CaledonEngine;

	if (m_isModuleBannerDismissed || m_pModule == nullptr)
		return;

	const ModuleStatus status = m_pModule->GetStatus();
	if (status != ModuleStatus::Missing && status != ModuleStatus::Failed)
		return;

	const ImVec4 background = (status == ModuleStatus::Missing) ? ImVec4(0.55f, 0.42f, 0.10f, 1.0f) : ImVec4(0.55f, 0.16f, 0.16f, 1.0f);
	const float height = ImGui::GetFrameHeight();

	ImGui::PushStyleColor(ImGuiCol_MenuBarBg, background);
	constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_MenuBar;
	if (ImGui::BeginViewportSideBar("##ModuleBanner", ImGui::GetMainViewport(), ImGuiDir_Up, height, kFlags))
	{
		if (ImGui::BeginMenuBar())
		{
			const ModuleFailure& failure = m_pModule->GetFailureReason();
			ImGui::Text("Game module %s:", ToString(status));
			ImGui::SameLine();
			ImGui::TextUnformatted(failure.message.c_str());
			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip("Path: %s\nOS error: %lu\nIts Components show as missing and are saved unchanged.\nFix the module and reopen the project to load them.",
					failure.path.c_str(), failure.osErrorCode);
			}

			const float buttonWidth = ImGui::CalcTextSize("Dismiss").x + ImGui::GetStyle().FramePadding.x * 2.0f;
			ImGui::SameLine(ImGui::GetWindowWidth() - buttonWidth - ImGui::GetStyle().ItemSpacing.x);
			if (ImGui::SmallButton("Dismiss"))
			{
				m_isModuleBannerDismissed = true;
			}
			ImGui::EndMenuBar();
		}
	}
	ImGui::End();
	ImGui::PopStyleColor();
}

/*------------------------------------------------------------
| --- DrawDiscardPopup: Draws the unsaved changes prompt --- |
------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::DrawDiscardPopup()
{
	ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
	if (!ImGui::BeginPopupModal(kDiscardPopup, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
		return;

	ImGui::Text("Save changes to '%s' before continuing?", m_pDocument->GetDisplayName().c_str());
	ImGui::TextDisabled("Your changes are lost if you don't save them.");
	ImGui::Spacing();

	std::function<void()> runNow;
	if (ImGui::Button("Save", ImVec2(110.0f, 0.0f)) || ImGui::IsKeyPressed(ImGuiKey_Enter))
	{
		ImGui::CloseCurrentPopup();
		if (!m_pDocument->HasFile())
		{
			BeginSaveAs(std::move(m_pendingAction));
		}
		else if (SaveScene())
		{
			runNow = std::move(m_pendingAction);
		}
		m_pendingAction = nullptr;
	}
	ImGui::SameLine();
	if (ImGui::Button("Don't Save", ImVec2(110.0f, 0.0f)))
	{
		ImGui::CloseCurrentPopup();
		runNow = std::move(m_pendingAction);
		m_pendingAction = nullptr;
	}
	ImGui::SameLine();
	if (ImGui::Button("Cancel", ImVec2(110.0f, 0.0f)) || ImGui::IsKeyPressed(ImGuiKey_Escape))
	{
		ImGui::CloseCurrentPopup();
		m_pendingAction = nullptr;
	}
	ImGui::EndPopup();

	if (runNow)
	{
		runNow();
	}
}

/*--------------------------------------------------
| --- DrawSaveAsPopup: Draws the Save As popup --- |
--------------------------------------------------*/
void CaledonEditor::EditorSubsystem::DrawSaveAsPopup()
{
	using namespace CaledonEngine;

	ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSize(ImVec2(480.0f, 0.0f), ImGuiCond_Appearing);
	if (!ImGui::BeginPopupModal(kSaveAsPopup, nullptr, ImGuiWindowFlags_NoSavedSettings))
	{
		return;
	}

	if (ImGui::IsWindowAppearing())
	{
		ImGui::SetKeyboardFocusHere();
	}
	ImGui::InputText("Name", m_saveAsName, kNameCapacity);

	const AssetPath folder = m_pProjectPanel->GetCurrentFolder();
	const std::string name = m_saveAsName;
	const bool isNameValid = Project::IsValidName(name);
	const AssetPath target = folder / (name + ".scene");

	if (isNameValid)
		ImGui::TextDisabled("Saves %s", target.GetString().c_str());
	else
		ImGui::TextDisabled("Saves into %s (pick another folder in the Project panel first)", folder.GetString().c_str());

	if (!m_saveAsError.empty())
	{
		ImGui::PushTextWrapPos(0.0f);
		ImGui::TextColored(ImVec4(0.95f, 0.4f, 0.4f, 1.0f), "%s", m_saveAsError.c_str());
		ImGui::PopTextWrapPos();
	}

	ImGui::Spacing();
	ImGui::BeginDisabled(!isNameValid);
	const bool save = ImGui::Button("Save", ImVec2(110.0f, 0.0f)) || (isNameValid && ImGui::IsKeyPressed(ImGuiKey_Enter));
	ImGui::EndDisabled();
	ImGui::SameLine();
	const bool cancel = ImGui::Button("Cancel", ImVec2(110.0f, 0.0f)) || ImGui::IsKeyPressed(ImGuiKey_Escape);

	std::function<void()> runNow;
	if (save)
	{
		std::error_code error;
		const bool isTaken = (target != m_pDocument->GetPath()) && std::filesystem::exists(m_project.Resolve(target), error);
		if (isTaken)
		{
			m_saveAsError = "'" + target.GetString() + "' already exists. Pick another name, or open that scene instead.";
		}
		else if (m_pDocument->SaveAs(target, m_saveAsError))
		{
			CE_LOG(*m_pContext, LogLevel::Display, "Editor", "Saved '{}'", target.GetString());
			m_pProjectPanel->RequestRescan();
			runNow = std::move(m_afterSaveAsAction);
			m_afterSaveAsAction = nullptr;
			ImGui::CloseCurrentPopup();
		}
	}
	else if (cancel)
	{
		m_afterSaveAsAction = nullptr;
		ImGui::CloseCurrentPopup();
	}
	ImGui::EndPopup();

	if (runNow)
	{
		runNow();
	}
}

/*-----------------------------------------------
| --- DrawErrorPopup: Draws the error popup --- |
-----------------------------------------------*/
void CaledonEditor::EditorSubsystem::DrawErrorPopup()
{
	ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSize(ImVec2(480.0f, 0.0f), ImGuiCond_Appearing);
	if (!ImGui::BeginPopupModal(kErrorPopup, nullptr, ImGuiWindowFlags_NoSavedSettings))
		return;

	ImGui::PushTextWrapPos(0.0f);
	ImGui::TextUnformatted(m_errorMessage.c_str());
	ImGui::PopTextWrapPos();
	ImGui::Spacing();

	if (ImGui::Button("OK", ImVec2(110.0f, 0.0f)) || ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_Escape))
	{
		ImGui::CloseCurrentPopup();
	}
	ImGui::EndPopup();
}