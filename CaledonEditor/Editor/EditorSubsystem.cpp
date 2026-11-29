/*------------------------------
| File: EditorSubsystem.cpp
| Author: Chandler Mays
------------------------------*/
#include "EditorSubsystem.h"

#include "CaledonEngine/Systems/Engine/EngineContext.h"
#include "CaledonEngine/Systems/Engine/LoggingSubsystem.h"
#include "CaledonEngine/Systems/Input/Input.h"
#include "CaledonEngine/Systems/Input/InputManager.h"
#include "CaledonEngine/Systems/Module/ComponentRegistry.h"
#include "CaledonEngine/Systems/Module/ModuleSubsystem.h"
#include "CaledonEngine/Systems/Rendering/Renderer.h"
#include "CaledonEngine/Systems/Rendering/RenderingSubsystem.h"
#include "CaledonEngine/Systems/Scene/Scene.h"
#include "CaledonEngine/Systems/Scene/SceneSerializer.h"
#include "CaledonEngine/Systems/Scene/SceneSubsystem.h"
#include "CaledonEngine/Systems/Serialization/JsonFile.h"
#include "CaledonEngine/Systems/Window/Window.h"
#include "CaledonEngine/Systems/Window/WindowSubsystem.h"

#include <ImGUI/imgui.h>
#include <ImGUI/imgui_internal.h>										// BeginViewportSideBar (docking branch)

#include <memory>

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*--------------------------------------------------------------------------
| --- Constructor: Constructs the EditorSubsystem for a loaded project --- |
--------------------------------------------------------------------------*/
CaledonEditor::EditorSubsystem::EditorSubsystem(CaledonEngine::Project project, std::filesystem::path layoutFile, std::vector<std::string> startupWarnings, bool& outReturnToHub)
	: m_pContext{ nullptr }
	, m_pInput{ nullptr }
	, m_pModule{ nullptr }
	, m_gui{}
	, m_project{ std::move(project) }
	, m_layoutFile{ std::move(layoutFile) }
	, m_startupWarnings{ std::move(startupWarnings) }
	, m_returnToHub{ outReturnToHub }
	, m_showImGuiDemo{ false }
	, m_isModuleBannerDismissed{ false }
{
	m_returnToHub = false;
}

/*------------------------------------------------------------
| --- Destructor: Shuts the Editor down if still running --- |
------------------------------------------------------------*/
CaledonEditor::EditorSubsystem::~EditorSubsystem()
{
	Shutdown();
}

/*--------------------------------------------
| --- Name: Returns the Subsystem's name --- |
--------------------------------------------*/
std::string_view CaledonEditor::EditorSubsystem::Name() const noexcept
{
	return kName;
}

/*----------------------------------------------------------------------
| --- Initialize: Starts ImGui on the engine's window and renderer --- |
----------------------------------------------------------------------*/
bool CaledonEditor::EditorSubsystem::Initialize(CaledonEngine::EngineContext& context)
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
		CE_LOG(context, LogLevel::Error, "Editor", "Needs the Window, Input and Rendering subsystems. Register it after them");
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

	m_pContext = &context;
	m_pInput = pInput;
	m_pModule = context.Get<ModuleSubsystem>();

	for ([[maybe_unused]] const std::string& warning : m_startupWarnings)
	{
		CE_LOG(context, LogLevel::Warning, "Editor", warning);
	}

	if (!LoadStartupScene())
		return false;

	CE_LOG(context, LogLevel::Display, "Editor", "Editor ready for '{}' (ImGui {})", m_project.GetName(), ImGui::GetVersion());
	return true;
}

/*----------------------------------------------------------------
| --- Shutdown: Stops forwarding events and shuts ImGui down --- |
----------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::Shutdown() noexcept
{
	// The InputSubsystem outlives the Editor (it was registered first), so the callback must not point at a dead Editor
	if (m_pInput && m_pInput->GetInputAPI())
	{
		m_pInput->GetInputAPI()->SetEventCallback(nullptr);
	}

	m_gui.Shutdown();

	m_pInput = nullptr;
	m_pModule = nullptr;
	m_pContext = nullptr;
}

/*-----------------------------------------------------
| --- BeginFrame: Starts the Editor's ImGui frame --- |
-----------------------------------------------------*/
void CaledonEditor::EditorSubsystem::BeginFrame()
{
	m_gui.BeginFrame();
}

/*---------------------------------------------------------------------------
| --- Render: Draws the Editor's windows and hands them to the renderer --- |
---------------------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::Render()
{
	if (!m_gui.IsInitialized())
		return;

	DrawMainMenuBar();
	DrawModuleBanner();						// Before the dockspace, so the dockspace fits the space left under it
	m_gui.DrawDockspace();

	if (m_showImGuiDemo)
	{
		ImGui::ShowDemoWindow(&m_showImGuiDemo);
	}

	m_gui.EndFrame();
}

/*----------------------------------------------
| --- GetProject: Returns the open project --- |
----------------------------------------------*/
const CaledonEngine::Project& CaledonEditor::EditorSubsystem::GetProject() const noexcept
{
	return m_project;
}

/*------------------------------------
| --- Private Method Definitions --- |
------------------------------------*/
/*--------------------------------------------------------------------------------------------------
| --- LoadStartupScene: Loads the project's scenes[0] into the SceneSubsystem. A project with  --- |
| ---                   no scenes, or a scene that can't be read, opens an empty unsaved Scene --- |
| ---                   instead, so a broken file is never overwritten by accident             --- |
--------------------------------------------------------------------------------------------------*/
bool CaledonEditor::EditorSubsystem::LoadStartupScene()
{
	using namespace CaledonEngine;

	SceneSubsystem* pScenes = m_pContext->Get<SceneSubsystem>();
	ComponentRegistry* pRegistry = m_pContext->Get<ComponentRegistry>();
	if (!pScenes || !pRegistry)
	{
		CE_LOG(*m_pContext, LogLevel::Error, "Editor", "Needs the Scene subsystem and the ComponentRegistry. Register it after them");
		return false;
	}

	std::unique_ptr<Scene> pScene;
	const std::filesystem::path startupPath = m_project.GetStartupScenePath();
	if (startupPath.empty())
	{
		CE_LOG(*m_pContext, LogLevel::Warning, "Editor", "The project lists no scenes, so an empty one was opened");
	}
	else
	{
		SceneSerializer serializer{ *pRegistry, m_pContext->Get<LoggingSubsystem>() };
		pScene = serializer.LoadFromFile(startupPath);
		if (!pScene)
		{
			CE_LOG(*m_pContext, LogLevel::Error, "Editor", "The startup scene '{}' could not be loaded, so an empty one was opened", m_project.GetScenes().front());
		}
	}

	if (!pScene)
	{
		pScene = std::make_unique<Scene>();
		pScene->SetName("Untitled");
	}

	return pScenes->AddScene(std::move(pScene));
}

/*------------------------------------------------------------------------------------
| --- DrawMainMenuBar: Draws the File and View menus along the top of the window --- |
------------------------------------------------------------------------------------*/
void CaledonEditor::EditorSubsystem::DrawMainMenuBar()
{
	if (!ImGui::BeginMainMenuBar())
		return;

	if (ImGui::BeginMenu("File"))
	{
		if (ImGui::MenuItem("Close Project") && m_pContext)
		{
			m_returnToHub = true;
			m_pContext->RequestQuit();
		}
		ImGui::Separator();
		if (ImGui::MenuItem("Exit", "Alt+F4") && m_pContext)
		{
			m_pContext->RequestQuit();
		}
		ImGui::EndMenu();
	}

	if (ImGui::BeginMenu("View"))
	{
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

/*-------------------------------------------------------------------------------------------------------
| --- DrawModuleBanner: Draws a bar under the menus when the game module is Missing or Failed, with --- |
| ---                   the ModuleSubsystem's reason. Its Components show as missing until it loads --- |
-------------------------------------------------------------------------------------------------------*/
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
