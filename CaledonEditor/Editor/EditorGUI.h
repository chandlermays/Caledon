/*------------------------------
| File: EditorGUI.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <filesystem>
#include <functional>
#include <string>

namespace CaledonEditor
{
	/*--------------------------------------------------------------------------------------------------
	| EditorGUI
	| ------------------------------------
	| Role:
	|	Manages the Dear ImGui interface and its SDL3 platform and renderer backends for the Editor.
	|
	| Responsibility:
	|	Creates and configures the ImGui context, initializes the SDL3 backends, and optionally provides
	|	a file for saving and restoring the Editor's panel layout. Manages the ImGui frame lifecycle,
	|	processes SDL events, builds the Editor's dockspace, and renders the completed interface onto
	|	the application window. Exposes ImGui's keyboard and mouse capture state so the Editor can
	|	coordinate input handling, and tracks window focus changes for actions such as rescanning
	|	external file modifications. Owns the ImGui context and backend lifecycle without exposing
	|	SDL-specific types through its public interface.
	--------------------------------------------------------------------------------------------------*/
	class EditorGUI
	{
	private:
		void* m_pNativeRenderer;																								// SDL_Renderer used to draw ImGui, stored untyped
		std::string m_layoutFile;																								// UTF-8 path of the layout file ImGui saves to
		bool m_isInitialized;																									// Whether ImGui and its backends are initialized
		bool m_wasFocusGained;																									// Whether the window gained focus since last checked

	public:
		EditorGUI();																											// Constructor
		~EditorGUI();																											// Destructor
		EditorGUI(const EditorGUI&) = delete;																					// Prevent copy-construction
		EditorGUI& operator=(const EditorGUI&) = delete;																		// Prevent copy-assignment
		EditorGUI(EditorGUI&&) = delete;																						// Prevent move-construction
		EditorGUI& operator=(EditorGUI&&) = delete;																				// Prevent move-assignment

		bool Initialize(void* pNativeWindow, void* pNativeRenderer, const std::filesystem::path& layoutFile = {});				// Creates the ImGui context and initializes the SDL3 backends
		void Shutdown() noexcept;																								// Shuts down the backends and destroys the ImGui context

		void ProcessEvent(const void* pEvent);																					// Forwards an SDL event to ImGui and records focus gains
		void BeginFrame();																										// Starts a new ImGui frame
		void EndFrame();																										// Renders the ImGui frame to the window
		void DrawDockspace(const std::function<void(unsigned int)>& buildDefaultLayout = {}, bool shouldResetLayout = false);	// Draws the main dockspace, building the default layout if needed

		bool WantsKeyboard() const;																								// Returns whether ImGui is capturing keyboard input
		bool WantsMouse() const;																								// Returns whether ImGui is capturing mouse input
		bool IsInitialized() const noexcept;																					// Returns whether ImGui is initialized
		bool ConsumeFocusGained() noexcept;																						// Returns and clears the focus-gained flag
	};
}