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
	/*----------------------------------------------------------------------------------------------
	| --- EditorGUI: Owns the ImGui context and its SDL3 backends. The rest of the Editor only --- |
	| ---            talks to ImGui widgets; this is the one place that knows about SDL        --- |
	----------------------------------------------------------------------------------------------*/
	class EditorGUI
	{
	private:
		void* m_pNativeRenderer;																								// The SDL_Renderer ImGui draws with (kept as void* so SDL stays out of this header)
		std::string m_layoutFile;																								// The UTF-8 path ImGui saves the panel layout to (ImGui keeps only the pointer)
		bool m_isInitialized;																									// Flag to indicate ImGui and its backends are ready
		bool m_wasFocusGained;																									// Flag set when the window regains focus, until ConsumeFocusGained reads it

	public:
		EditorGUI();																											// Constructor
		~EditorGUI();																											// Destructor
		EditorGUI(const EditorGUI&) = delete;																					// Prevent copy-construction
		EditorGUI& operator=(const EditorGUI&) = delete;																		// Prevent copy-assignment
		EditorGUI(EditorGUI&&) = delete;																						// Prevent move-construction
		EditorGUI& operator=(EditorGUI&&) = delete;																				// Prevent move-assignment

		bool Initialize(void* pNativeWindow, void* pNativeRenderer, const std::filesystem::path& layoutFile = {});				// Creates the ImGui context and starts the SDL3 backends (no layout file = the layout isn't saved)
		void Shutdown() noexcept;																								// Stops the backends and destroys the ImGui context

		void ProcessEvent(const void* pEvent);																					// Passes an SDL_Event to ImGui
		void BeginFrame();																										// Starts a new ImGui frame
		void EndFrame();																										// Finishes the ImGui frame and draws it onto the window
		void DrawDockspace(const std::function<void(unsigned int)>& buildDefaultLayout = {}, bool shouldResetLayout = false);	// Makes the whole window a dockspace (building the default layout on the first run or a reset)

		bool WantsKeyboard() const;																								// Checks if ImGui is using the keyboard (e.g. a text field has focus)
		bool WantsMouse() const;																								// Checks if ImGui is using the mouse (e.g. it is over a panel)
		bool IsInitialized() const noexcept;																					// Checks if ImGui and its backends are ready
		bool ConsumeFocusGained() noexcept;																						// Returns true once after the window regains focus (e.g. back from Explorer)
	};
}