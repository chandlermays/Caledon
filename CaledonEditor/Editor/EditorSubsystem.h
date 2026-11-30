/*------------------------------
| File: EditorSubsystem.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Editor/EditorGUI.h"
#include "Editor/EditorSelection.h"
#include "Editor/GamePanel.h"
#include "Editor/HierarchyPanel.h"
#include "Editor/InspectorPanel.h"
#include "Editor/ProjectPanel.h"
#include "Editor/SceneViewPanel.h"
#include "Editor/SceneDocument.h"

#include "CaledonEngine/Systems/Engine/IRenderable.h"
#include "CaledonEngine/Systems/Engine/ISubsystem.h"
#include "CaledonEngine/Systems/Project/Project.h"

#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace CaledonEngine
{
	class EngineContext;
	class InputSubsystem;
	class ModuleSubsystem;
	class RenderingSubsystem;
	class Window;
}

namespace CaledonEditor
{
	/*-------------------------------------------------------------------------------------------------
	| --- EditorSubsystem: The Editor as one more engine subsystem. It turns off the              --- |
	| ---                  RenderingSubsystem's own drawing of the scene: the Scene and Game      --- |
	| ---                  panels draw it into their own render targets, and ImGui draws the      --- |
	| ---                  window, before the RenderingSubsystem presents the frame               --- |
	| ---                                                                                         --- |
	| ---                  It is registered last, after the Module and Scene subsystems, so it    --- |
	| ---                  loads the project's startup scene with every Component type known,     --- |
	| ---                  and it shuts down first                                                --- |
	| ---                                                                                         --- |
	| ---                  Anything that would replace or abandon the open scene (opening another --- |
	| ---                  one, New Scene, Close Project, quitting, including the window's close  --- |
	| ---                  button) goes through ConfirmDiscardChanges first                       --- |
	-------------------------------------------------------------------------------------------------*/
	class EditorSubsystem final : public CaledonEngine::ISubsystem, public CaledonEngine::IRenderable
	{
	private:
		static constexpr std::size_t kNameCapacity = 129;										// The Save As name field (128 characters)

		CaledonEngine::EngineContext* m_pContext;												// The context used to reach the other subsystems
		CaledonEngine::InputSubsystem* m_pInput;												// The InputSubsystem that forwards SDL events to ImGui
		CaledonEngine::RenderingSubsystem* m_pRendering;										// Draws the Scene and Game panels
		CaledonEngine::ModuleSubsystem* m_pModule;												// The project's game module (nullptr if it has none)
		CaledonEngine::Window* m_pWindow;														// The window whose title shows the project, scene and "*" for unsaved changes
		EditorGUI m_gui;																		// The ImGui context and its SDL3 backends
		CaledonEngine::Project m_project;														// The open project
		std::filesystem::path m_layoutFile;														// Where ImGui saves the panel layout
		std::vector<std::string> m_startupWarnings;												// Problems main() found while setting up, logged in Initialize
		bool& m_returnToHub;																	// Set by File > Close Project, so main() shows the Project Hub again
		std::unique_ptr<SceneDocument> m_pDocument;												// The open scene and its file
		std::unique_ptr<ProjectPanel> m_pProjectPanel;											// The Project panel (Assets/)
		EditorSelection m_selection;														// The selected GameObjects (shared by the Hierarchy and the Inspector)
		std::unique_ptr<HierarchyPanel> m_pHierarchyPanel;								// The Hierarchy panel (the open scene's GameObjects)
		std::unique_ptr<InspectorPanel> m_pInspectorPanel;								// The Inspector panel (the selection's Components)
		std::unique_ptr<SceneViewPanel> m_pSceneView;										// The Scene view (the open scene through the EditorCamera)
		std::unique_ptr<GamePanel> m_pGamePanel;											// The Game view (the open scene through its main Camera2D)
		std::string m_windowTitle;																// The title last given to the window
		bool m_showProjectPanel;																// Flag to show the Project panel (View menu)
		bool m_showHierarchy;															// Flag to show the Hierarchy panel (View menu)
		bool m_showInspector;															// Flag to show the Inspector panel (View menu)
		bool m_showSceneView;															// Flag to show the Scene view (View menu)
		bool m_showGameView;															// Flag to show the Game view (View menu)
		bool m_shouldResetLayout;														// Rebuilds the default panel layout on the next frame (View > Reset Layout)
		bool m_hasCheckedLayout;														// Whether the first frame has checked the saved layout knows the Scene view
		bool m_shouldFocusSceneView;													// Brings the Scene view's tab to the front once the panels are drawn (after a layout reset)
		bool m_showImGuiDemo;																	// Flag to show the ImGui demo window (View menu)
		bool m_isModuleBannerDismissed;															// Flag set when the module failure banner is closed

		std::function<void()> m_pendingAction;													// What runs once the "unsaved changes" prompt is answered
		std::function<void()> m_afterSaveAsAction;												// What runs once Save As succeeds (an untitled scene saved from the prompt)
		char m_saveAsName[kNameCapacity];														// The name typed in Save As
		std::string m_saveAsError;																// Why Save As failed
		std::string m_errorMessage;																// The message the error popup shows
		bool m_requestDiscardPopup;																// Opens the "unsaved changes" prompt on the next frame
		bool m_requestSaveAsPopup;																// Opens Save As on the next frame
		bool m_requestErrorPopup;																// Opens the error popup on the next frame

		bool LoadStartupScene();																// Opens the project's scenes[0] (or an untitled scene)
		void ConfirmDiscardChanges(std::function<void()> action);								// Runs the action now, or after Save / Don't Save if the scene has unsaved changes
		void RequestOpenScene(const CaledonEngine::AssetPath& path);							// Opens a scene, asking about unsaved changes first
		void RequestNewScene();																	// Opens an untitled scene, asking about unsaved changes first
		void RequestCloseProject();																// Returns to the Project Hub, asking about unsaved changes first
		void RequestExit();																		// Quits the Editor, asking about unsaved changes first
		bool SaveScene();																		// Saves the open scene (an untitled one opens Save As); false if it isn't saved yet
		void BeginSaveAs(std::function<void()> afterSave);										// Opens Save As, running afterSave once it succeeds
		void ShowError(std::string message);													// Shows a message in the error popup (and logs it)
		void UpdateWindowTitle();																// Sets "Caledon Editor - <Project> - <Scene>*" when it changes
		void HandleShortcuts();														// Ctrl+S, Ctrl+Shift+S, Ctrl+N, Ctrl+Z and Ctrl+Y
		void BuildDefaultLayout(unsigned int dockspaceId);								// Docks the Hierarchy left, the Inspector right, the Project panel along the bottom and the Scene and Game views in the middle
		void UpdateGameInput();																	// Lets the game's actions read input only while the game plays in the focused Game panel

		void DrawMainMenuBar();																	// Draws the File and View menus along the top of the window
		void DrawModuleBanner();																// Draws a bar under the menus when the game module is Missing or Failed
		void DrawDiscardPopup();																// Draws the Save / Don't Save / Cancel prompt
		void DrawSaveAsPopup();																	// Draws Save As (a name, saved into the Project panel's folder)
		void DrawErrorPopup();																	// Draws the error popup

	public:
		static constexpr std::string_view kName = "Editor";										// Unique name used for registration and lookup

		EditorSubsystem(CaledonEngine::Project project, std::filesystem::path layoutFile,
			std::vector<std::string> startupWarnings, bool& outReturnToHub);					// Constructor
		~EditorSubsystem() override;															// Destructor
		EditorSubsystem(const EditorSubsystem&) = delete;										// Prevent copy-construction
		EditorSubsystem& operator=(const EditorSubsystem&) = delete;							// Prevent copy-assignment
		EditorSubsystem(EditorSubsystem&&) = delete;											// Prevent move-construction
		EditorSubsystem& operator=(EditorSubsystem&&) = delete;									// Prevent move-assignment

		std::string_view Name() const noexcept override;										// Returns the Subsystem's name
		bool Initialize(CaledonEngine::EngineContext& context) override;						// Starts ImGui on the engine's window and renderer
		void Shutdown() noexcept override;														// Stops forwarding events and shuts ImGui down

		void BeginFrame() override;																// Starts the Editor's ImGui frame
		void Render() override;																	// Draws the Editor's windows and hands them to the renderer

		const CaledonEngine::Project& GetProject() const noexcept;								// Returns the open project
		void MarkSceneDirty();																	// Records an unsaved change to the open scene (every Editor edit goes through here)
	};
}
