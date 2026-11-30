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
{
}

/*---------------------------------------------------------------------------
| --- Destructor: Shuts ImGui down if Shutdown() was not already called --- |
---------------------------------------------------------------------------*/
CaledonEditor::EditorGUI::~EditorGUI()
{
	Shutdown();
}

/*--------------------------------------------------------------------------------------------------
| --- Initialize: Creates the ImGui context and starts the SDL3 backends. The panel layout is  --- |
| ---             saved to layoutFile, or not at all if it is empty (the Project Hub has none) --- |
--------------------------------------------------------------------------------------------------*/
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

/*---------------------------------------------------------------------
| --- Shutdown: Stops the backends and destroys the ImGui context --- |
---------------------------------------------------------------------*/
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

/*----------------------------------------------------
| --- ProcessEvent: Passes an SDL_Event to ImGui --- |
----------------------------------------------------*/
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

/*-------------------------------------------------------------------------
| --- EndFrame: Finishes the ImGui frame and draws it onto the window --- |
-------------------------------------------------------------------------*/
void CaledonEditor::EditorGUI::EndFrame()
{
	if (!m_isInitialized)
		return;

	ImGui::Render();

	// The Scene and Game panels drew into their own render targets while the frame was built; ImGui draws the window, and the RenderingSubsystem presents it in its EndFrame
	SDL_Renderer* pRenderer = static_cast<SDL_Renderer*>(m_pNativeRenderer);
	ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), pRenderer);
}

/*-----------------------------------------------------------------------------------------------------
| --- DrawDockspace: Makes the whole window a dockspace the panels can dock into. When the layout --- |
| ---                file has no layout for it yet (the first run), or a reset is asked for,      --- |
| ---                buildDefaultLayout is called first with the dockspace's ID                   --- |
-----------------------------------------------------------------------------------------------------*/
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

/*--------------------------------------------------------------------------------------------
| --- WantsKeyboard: Checks if ImGui is using the keyboard (e.g. a text field has focus) --- |
--------------------------------------------------------------------------------------------*/
bool CaledonEditor::EditorGUI::WantsKeyboard() const
{
	return m_isInitialized && ImGui::GetIO().WantCaptureKeyboard;
}

/*----------------------------------------------------------------------------------
| --- WantsMouse: Checks if ImGui is using the mouse (e.g. it is over a panel) --- |
----------------------------------------------------------------------------------*/
bool CaledonEditor::EditorGUI::WantsMouse() const
{
	return m_isInitialized && ImGui::GetIO().WantCaptureMouse;
}

/*-------------------------------------------------------------------
| --- IsInitialized: Checks if ImGui and its backends are ready --- |
-------------------------------------------------------------------*/
bool CaledonEditor::EditorGUI::IsInitialized() const noexcept
{
	return m_isInitialized;
}

/*---------------------------------------------------------------------------------------------
| --- ConsumeFocusGained: Returns true once after the window regains focus, so the Editor --- |
| ---                     can rescan files changed in another program                     --- |
---------------------------------------------------------------------------------------------*/
bool CaledonEditor::EditorGUI::ConsumeFocusGained() noexcept
{
	const bool wasFocusGained = m_wasFocusGained;
	m_wasFocusGained = false;
	return wasFocusGained;
}
