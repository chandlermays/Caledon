/*------------------------------
| File: EditorSubsystem.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Editor/EditorGUI.h"

#include "CaledonEngine/Systems/Engine/IRenderable.h"
#include "CaledonEngine/Systems/Engine/ISubsystem.h"
#include "CaledonEngine/Systems/Project/Project.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace CaledonEngine
{
	class EngineContext;
	class InputSubsystem;
	class ModuleSubsystem;
}

namespace CaledonEditor
{
	/*-------------------------------------------------------------------------------------------------
	| --- EditorSubsystem: The Editor as one more engine subsystem. It is registered after the    --- |
	| ---                  RenderingSubsystem, so each frame the scene is drawn first and the     --- |
	| ---                  Editor's ImGui windows are drawn on top, before the frame is presented --- |
	| ---                                                                                         --- |
	| ---                  It is registered last, after the Module and Scene subsystems, so it    --- |
	| ---                  loads the project's startup scene with every Component type known,     --- |
	| ---                  and it shuts down first                                                --- |
	-------------------------------------------------------------------------------------------------*/
	class EditorSubsystem final : public CaledonEngine::ISubsystem, public CaledonEngine::IRenderable
	{
	private:
		CaledonEngine::EngineContext* m_pContext;									// The context used to reach the other subsystems
		CaledonEngine::InputSubsystem* m_pInput;									// The InputSubsystem that forwards SDL events to ImGui
		CaledonEngine::ModuleSubsystem* m_pModule;									// The project's game module (nullptr if it has none)
		EditorGUI m_gui;															// The ImGui context and its SDL3 backends
		CaledonEngine::Project m_project;											// The open project
		std::filesystem::path m_layoutFile;											// Where ImGui saves the panel layout
		std::vector<std::string> m_startupWarnings;									// Problems main() found while setting up, logged in Initialize
		bool& m_returnToHub;														// Set by File > Close Project, so main() shows the Project Hub again
		bool m_showImGuiDemo;														// Flag to show the ImGui demo window (View menu)
		bool m_isModuleBannerDismissed;												// Flag set when the module failure banner is closed

		bool LoadStartupScene();													// Loads the project's scenes[0] into the SceneSubsystem
		void DrawMainMenuBar();														// Draws the File and View menus along the top of the window
		void DrawModuleBanner();													// Draws a bar under the menus when the game module is Missing or Failed

	public:
		static constexpr std::string_view kName = "Editor";							// Unique name used for registration and lookup

		EditorSubsystem(CaledonEngine::Project project, std::filesystem::path layoutFile, std::vector<std::string> startupWarnings, bool& outReturnToHub);	// Constructor
		~EditorSubsystem() override;												// Destructor
		EditorSubsystem(const EditorSubsystem&) = delete;							// Prevent copy-construction
		EditorSubsystem& operator=(const EditorSubsystem&) = delete;				// Prevent copy-assignment
		EditorSubsystem(EditorSubsystem&&) = delete;								// Prevent move-construction
		EditorSubsystem& operator=(EditorSubsystem&&) = delete;						// Prevent move-assignment

		std::string_view Name() const noexcept override;							// Returns the Subsystem's name
		bool Initialize(CaledonEngine::EngineContext& context) override;			// Starts ImGui on the engine's window and renderer
		void Shutdown() noexcept override;											// Stops forwarding events and shuts ImGui down

		void BeginFrame() override;													// Starts the Editor's ImGui frame
		void Render() override;														// Draws the Editor's windows and hands them to the renderer

		const CaledonEngine::Project& GetProject() const noexcept;					// Returns the open project
	};
}
