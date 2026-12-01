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

#include <array>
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
	/*--------------------------------------------------------------------------------------------------
	| EditorSubsystem
	| ------------------------------------
	| Role:
	|	Integrates the Editor into the engine as a subsystem, coordinating its interface, panels,
	|	and interactions with the open project and Scene.
	|
	| Responsibility:
	|	Initializes and manages the ImGui interface, connects the Editor to the engine's input,
	|	rendering, window, module, and Scene systems, and coordinates the Project, Hierarchy, Inspector,
	|	Scene View, and Game panels. Takes over Scene rendering so the panels can render into their own
	|	targets before ImGui draws the application window. Manages project and Scene workflows,
	|	including startup loading, opening and creating Scenes, saving, Save As, and closing projects.
	|	Protects unsaved changes by routing operations that replace or abandon the open Scene through
	|	a confirmation prompt. Coordinates Editor selection, undo and redo shortcuts, panel layout,
	|	game input focus, window title updates, and error reporting. Implements the engine's renderable
	|	interface to draw the Editor each frame and restores the engine's normal rendering and input
	|	handling during shutdown.
	|
	|	Runs Play mode from its toolbar (Play/Stop, Pause, Step; Ctrl+P, Ctrl+Shift+P, Ctrl+Alt+P):
	|	the SceneDocument plays a copy of the open Scene while the engine's simulation state is Play
	|	or Paused. While playing, the windows are tinted, scene file actions and Undo/Redo are off,
	|	and Close Project or Exit stops Play mode before the usual unsaved changes prompt.
	--------------------------------------------------------------------------------------------------*/
	class EditorSubsystem final : public CaledonEngine::ISubsystem, public CaledonEngine::IRenderable
	{
	private:
		static constexpr std::size_t kNameCapacity = 129;													// Size of the Save As name buffer, including the null terminator

		CaledonEngine::EngineContext* m_pContext;															// Engine context, set during initialization
		CaledonEngine::InputSubsystem* m_pInput;															// Input subsystem the Editor hooks events and quit handling into
		CaledonEngine::RenderingSubsystem* m_pRendering;													// Rendering subsystem whose Scene drawing the Editor takes over
		CaledonEngine::ModuleSubsystem* m_pModule;															// Game module subsystem, or nullptr if not registered
		CaledonEngine::Window* m_pWindow;																	// Application window whose title the Editor updates
		EditorGUI m_gui;																					// ImGui context and SDL3 backends
		CaledonEngine::Project m_project;																	// Open project
		std::filesystem::path m_layoutFile;																	// Path to the saved panel layout
		std::vector<std::string> m_startupWarnings;															// Warnings logged once the Editor initializes
		std::unique_ptr<SceneDocument> m_pDocument;															// Open Scene, its file, and its undo history
		std::unique_ptr<ProjectPanel> m_pProjectPanel;														// Project panel for browsing assets
		EditorSelection m_selection;																		// Selected GameObjects shared by the panels
		std::unique_ptr<HierarchyPanel> m_pHierarchyPanel;													// Hierarchy panel for the Scene's GameObjects
		std::unique_ptr<InspectorPanel> m_pInspectorPanel;													// Inspector panel for the selection's properties
		std::unique_ptr<SceneViewPanel> m_pSceneView;														// Scene view panel for editing the Scene
		std::unique_ptr<GamePanel> m_pGamePanel;															// Game panel for viewing the running game
		std::string m_windowTitle;																			// Last title set on the window

		bool& m_returnToHub;																				// Set to true when the project is closed to return to the Hub
		std::function<void()> m_pendingAction;																// Action waiting on the unsaved changes prompt
		std::function<void()> m_afterSaveAsAction;															// Action to run after Save As succeeds
		std::string m_saveAsError;																			// Error shown in the Save As popup
		std::string m_errorMessage;																			// Message shown in the error popup
		char m_saveAsName[kNameCapacity];																	// Name typed in the Save As popup
		bool m_showProjectPanel;																			// Whether the Project panel is visible
		bool m_showHierarchy;																				// Whether the Hierarchy panel is visible
		bool m_showInspector;																				// Whether the Inspector panel is visible
		bool m_showSceneView;																				// Whether the Scene view is visible
		bool m_showGameView;																				// Whether the Game panel is visible
		bool m_shouldResetLayout;																			// Whether to rebuild the default layout this frame
		bool m_hasCheckedLayout;																			// Whether the saved layout has been checked for the Scene view
		bool m_shouldFocusSceneView;																		// Whether to focus the Scene view this frame
		bool m_shouldFocusGameView;																			// Whether to focus the Game panel this frame (entering Play mode)
		std::array<float, 4> m_playModeTint;																// Mixed into window backgrounds while playing: RGB 0..1, and how much (A)
		bool m_showImGuiDemo;																				// Whether the ImGui demo window is visible
		bool m_isModuleBannerDismissed;																		// Whether the game module banner was dismissed
		bool m_requestDiscardPopup;																			// Whether to open the unsaved changes popup this frame
		bool m_requestSaveAsPopup;																			// Whether to open the Save As popup this frame
		bool m_requestErrorPopup;																			// Whether to open the error popup this frame

		bool LoadStartupScene();																			// Opens the project's startup Scene, or an untitled one
		void ConfirmDiscardChanges(std::function<void()> action);											// Runs an action now, or after prompting if the Scene has unsaved changes
		void RequestOpenScene(const CaledonEngine::AssetPath& path);										// Opens a Scene after confirming unsaved changes
		void RequestNewScene();																				// Creates an untitled Scene after confirming unsaved changes
		void RequestCloseProject();																			// Returns to the Hub after confirming unsaved changes
		void RequestExit();																					// Quits the application after confirming unsaved changes
		bool SaveScene();																					// Saves the Scene to its file, or starts Save As if it has none
		void BeginSaveAs(std::function<void()> afterSave);													// Opens the Save As popup with an action to run after saving
		void ShowError(std::string message);																// Logs an error and shows it in a popup

		void UpdateWindowTitle();																			// Sets the window title from the project, Scene, and dirty state
		void HandleShortcuts();																				// Handles the Play, Pause, and Step shortcuts, plus save, new Scene, undo, and redo while editing
		void BuildDefaultLayout(unsigned int dockspaceId);													// Docks the panels into the default layout
		void UpdateGameInput();																				// Enables game input only while the game runs and the Game panel is focused

		void LoadPlayModeTint();																			// Reads the Play mode tint from the editor settings (and writes the default there)
		bool IsPlaying() const noexcept;																	// Returns whether Play mode is running (Play or Paused)
		void StartPlay();																					// Plays a copy of the open Scene and focuses the Game panel
		void StopPlay();																					// Destroys the Play copy, returns to Edit and focuses the Scene view
		void TogglePlay();																					// Starts Play mode, or stops it
		void TogglePause();																					// Pauses Play mode, or resumes it
		void StepFrame();																					// While paused, runs one fixed step and one Update

		void DrawMainMenuBar();																				// Draws the File, Edit, and View menus
		void DrawToolbar();																					// Draws the Play, Pause and Step buttons under the menu bar
		void DrawModuleBanner();																			// Draws a banner when the game module is missing or failed
		void DrawDiscardPopup();																			// Draws the unsaved changes prompt
		void DrawSaveAsPopup();																				// Draws the Save As popup
		void DrawErrorPopup();																				// Draws the error popup

	public:
		static constexpr std::string_view kName = "Editor";													// Subsystem name

		EditorSubsystem(CaledonEngine::Project project, std::filesystem::path layoutFile,
			std::vector<std::string> startupWarnings, bool& outReturnToHub);								// Constructor

		~EditorSubsystem() override;																		// Destructor
		EditorSubsystem(const EditorSubsystem&) = delete;													// Prevent copy-construction
		EditorSubsystem& operator=(const EditorSubsystem&) = delete;										// Prevent copy-assignment
		EditorSubsystem(EditorSubsystem&&) = delete;														// Prevent move-construction
		EditorSubsystem& operator=(EditorSubsystem&&) = delete;												// Prevent move-assignment

		std::string_view Name() const noexcept override;													// Returns the subsystem's name
		bool Initialize(CaledonEngine::EngineContext& context) override;									// Starts ImGui, hooks into the engine, creates the panels, and loads the startup Scene
		void Shutdown() noexcept override;																	// Unhooks from the engine, destroys the panels, and restores normal rendering

		void BeginFrame() override;																			// Starts a new ImGui frame
		void Render() override;																				// Draws the Editor's interface for this frame

		const CaledonEngine::Project& GetProject() const noexcept;											// Returns the open project
		void MarkSceneDirty();																				// Marks the open Scene as having unsaved changes
	};
}