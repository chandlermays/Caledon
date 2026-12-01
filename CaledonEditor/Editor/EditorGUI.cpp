/*------------------------------
| File: EditorGUI.cpp
| Author: Chandler Mays
------------------------------*/
#include "EditorGUI.h"

#include <SDL3/SDL.h>
#include <ImGUI/imgui.h>
#include <ImGUI/imgui_internal.h>										// DockBuilderGetNode (docking branch)
#include <ImGUI/imgui_impl_sdl3.h>
#include <ImGUI/imgui_impl_sdlrenderer3.h>

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*-------------------------------------------------------------------
| --- Constructor: Constructs the EditorGUI with default values --- |
-------------------------------------------------------------------*/
CaledonEditor::EditorGUI::EditorGUI()
	: m_pNativeRenderer{ nullptr }
	, m_layoutFile{}
	, m_isInitialized{ false }
	, m_wasFocusGained{ false }
{ }

/*-----------------------------------------------------------
| --- Destructor: Shuts down ImGui if still initialized --- |
-----------------------------------------------------------*/
CaledonEditor::EditorGUI::~EditorGUI()
{
	Shutdown();
}

/*---------------------------------------------------------------------------------
| --- Initialize: Creates the ImGui context and initializes the SDL3 backends --- |
---------------------------------------------------------------------------------*/
bool CaledonEditor::EditorGUI::Initialize(void* pNativeWindow, void* pNativeRenderer, const std::filesystem::path& layoutFile)
{
	if (m_isInitialized)
		return true;

	SDL_Window* pWindow = static_cast<SDL_Window*>(pNativeWindow);
	SDL_Renderer* pRenderer = static_cast<SDL_Renderer*>(pNativeRenderer);
	if (!pWindow || !pRenderer)
		return false;

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();

	ImGuiIO& io = ImGui::GetIO();
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
	io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;						// Multi-viewports (panels dragged outside the window) are not supported by the SDL_Renderer backend

	// ImGui opens the file itself and expects UTF-8 (it converts to wide characters on Windows), and only keeps the pointer
	const std::u8string layoutText = layoutFile.u8string();
	m_layoutFile.assign(layoutText.begin(), layoutText.end());
	io.IniFilename = m_layoutFile.empty() ? nullptr : m_layoutFile.c_str();

	ImGui::StyleColorsDark();

	if (!ImGui_ImplSDL3_InitForSDLRenderer(pWindow, pRenderer))
	{
		ImGui::DestroyContext();
		return false;
	}

	if (!ImGui_ImplSDLRenderer3_Init(pRenderer))
	{
		ImGui_ImplSDL3_Shutdown();
		ImGui::DestroyContext();
		return false;
	}

	m_pNativeRenderer = pNativeRenderer;
	m_isInitialized = true;
	return true;
}

/*--------------------------------------------------------------------------
| --- Shutdown: Shuts down the backends and destroys the ImGui context --- |
--------------------------------------------------------------------------*/
void CaledonEditor::EditorGUI::Shutdown() noexcept
{
	if (!m_isInitialized)
		return;

	// The SDL3 backend stores the window's ID in the main viewport, and this ImGui version asserts on shutdown
	// ("Backend or app forgot to call DestroyPlatformWindows()?") unless every viewport is cleared first
	ImGui::DestroyPlatformWindows();

	ImGui_ImplSDLRenderer3_Shutdown();
	ImGui_ImplSDL3_Shutdown();
	ImGui::DestroyContext();

	m_pNativeRenderer = nullptr;
	m_isInitialized = false;
}

/*------------------------------------------------------------------------------
| --- ProcessEvent: Forwards an SDL event to ImGui and records focus gains --- |
------------------------------------------------------------------------------*/
void CaledonEditor::EditorGUI::ProcessEvent(const void* pEvent)
{
	if (!m_isInitialized || !pEvent)
		return;

	const SDL_Event* pSDLEvent = static_cast<const SDL_Event*>(pEvent);
	if (pSDLEvent->type == SDL_EVENT_WINDOW_FOCUS_GAINED)
	{
		m_wasFocusGained = true;
	}

	ImGui_ImplSDL3_ProcessEvent(pSDLEvent);
}

/*----------------------------------------------
| --- BeginFrame: Starts a new ImGui frame --- |
----------------------------------------------*/
void CaledonEditor::EditorGUI::BeginFrame()
{
	if (!m_isInitialized)
		return;

	ImGui_ImplSDLRenderer3_NewFrame();
	ImGui_ImplSDL3_NewFrame();
	ImGui::NewFrame();
}

/*---------------------------------------------------------
| --- EndFrame: Renders the ImGui frame to the window --- |
---------------------------------------------------------*/
void CaledonEditor::EditorGUI::EndFrame()
{
	if (!m_isInitialized)
		return;

	ImGui::Render();

	// The Scene and Game panels drew into their own render targets while the frame was built; ImGui draws the window, and the RenderingSubsystem presents it in its EndFrame
	SDL_Renderer* pRenderer = static_cast<SDL_Renderer*>(m_pNativeRenderer);
	ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), pRenderer);
}

/*----------------------------------------------------------------------------------------
| --- DrawDockspace: Draws the main dockspace, building the default layout if needed --- |
----------------------------------------------------------------------------------------*/
void CaledonEditor::EditorGUI::DrawDockspace(const std::function<void(unsigned int)>& buildDefaultLayout, bool shouldResetLayout)
{
	if (!m_isInitialized)
		return;

	// A fixed ID, so the saved layout finds its dockspace again
	const ImGuiID dockspaceId = ImGui::GetID("CaledonEditorDockSpace");
	if (buildDefaultLayout && (shouldResetLayout || ImGui::DockBuilderGetNode(dockspaceId) == nullptr))
	{
		buildDefaultLayout(dockspaceId);
	}

	// The Scene and Game panels draw the scene now, so the middle is an ordinary dock node (no PassthruCentralNode)
	ImGui::DockSpaceOverViewport(dockspaceId, ImGui::GetMainViewport(), ImGuiDockNodeFlags_None);
}

/*--------------------------------------------------------------------------
| --- WantsKeyboard: Returns whether ImGui is capturing keyboard input --- |
--------------------------------------------------------------------------*/
bool CaledonEditor::EditorGUI::WantsKeyboard() const
{
	return m_isInitialized && ImGui::GetIO().WantCaptureKeyboard;
}

/*--------------------------------------------------------------------
| --- WantsMouse: Returns whether ImGui is capturing mouse input --- |
--------------------------------------------------------------------*/
bool CaledonEditor::EditorGUI::WantsMouse() const
{
	return m_isInitialized && ImGui::GetIO().WantCaptureMouse;
}

/*-------------------------------------------------------------
| --- IsInitialized: Returns whether ImGui is initialized --- |
-------------------------------------------------------------*/
bool CaledonEditor::EditorGUI::IsInitialized() const noexcept
{
	return m_isInitialized;
}

/*----------------------------------------------------------------------
| --- ConsumeFocusGained: Returns and clears the focus-gained flag --- |
----------------------------------------------------------------------*/
bool CaledonEditor::EditorGUI::ConsumeFocusGained() noexcept
{
	const bool wasFocusGained = m_wasFocusGained;
	m_wasFocusGained = false;
	return wasFocusGained;
}