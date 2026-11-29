/*------------------------------
| File: HubSubsystem.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Editor/EditorGUI.h"
#include "Editor/FileDialog.h"
#include "Editor/RecentProjects.h"

#include "CaledonEngine/Systems/Engine/IRenderable.h"
#include "CaledonEngine/Systems/Engine/ISubsystem.h"

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>

namespace CaledonEngine
{
	class EngineContext;
	class InputSubsystem;
}

namespace CaledonEditor
{
	/*---------------------------------------------------------------------------------------------------
	| --- HubSubsystem: The Project Hub, run in its own small engine before the Editor starts. It   --- |
	| ---               lists the recent projects and makes or opens one. Once a project's manifest --- |
	| ---               loads, its path is written to the caller's variable and the Hub asks the    --- |
	| ---               engine to quit, so main() can build the Editor's engine for that project.   --- |
	| ---               Closing the window without choosing leaves the path empty                   --- |
	---------------------------------------------------------------------------------------------------*/
	class HubSubsystem final : public CaledonEngine::ISubsystem, public CaledonEngine::IRenderable
	{
	private:
		static constexpr std::size_t kNameCapacity = 65;												// The New Project name field (64 characters)
		static constexpr std::size_t kLocationCapacity = 1024;											// The New Project location field

		CaledonEngine::EngineContext* m_pContext;														// The context used to reach the other subsystems
		CaledonEngine::InputSubsystem* m_pInput;														// The InputSubsystem that forwards SDL events to ImGui
		void* m_pNativeWindow;																			// The SDL_Window the file dialogs are modal for
		EditorGUI m_gui;																				// The ImGui context and its SDL3 backends
		RecentProjects m_recentProjects;																// The recently opened projects
		FileDialog m_openDialog;																		// Open Project's file dialog
		FileDialog m_locationDialog;																	// New Project's Browse folder dialog
		std::filesystem::path& m_chosenManifest;														// Where the chosen project's manifest path is written

		char m_newName[kNameCapacity];																	// New Project: the name being typed
		char m_newLocation[kLocationCapacity];															// New Project: the parent folder being typed (UTF-8)
		std::string m_newProjectError;																	// New Project: why Create failed
		std::string m_errorMessage;																		// The message the error popup shows
		bool m_requestNewProjectPopup;																	// Opens the New Project popup on the next frame
		bool m_requestErrorPopup;																		// Opens the error popup on the next frame

		void PollDialogs();																				// Collects the file dialogs' results
		bool TryOpen(const std::filesystem::path& manifestPath);										// Loads a manifest; on success records it and asks the engine to quit
		void ShowError(std::string message);															// Shows a message in the error popup

		void DrawHub();																					// Draws the Hub's one full-window panel
		void DrawRecentProjects();																		// Draws the recent projects table
		void DrawNewProjectPopup();																		// Draws the New Project popup
		void DrawErrorPopup();																			// Draws the error popup

	public:
		static constexpr std::string_view kName = "Hub";												// Unique name used for registration and lookup

		HubSubsystem(std::filesystem::path recentProjectsFile, std::string startupError,
			std::filesystem::path& outChosenManifest);													// Constructor

		~HubSubsystem() override;																		// Destructor
		HubSubsystem(const HubSubsystem&) = delete;														// Prevent copy-construction
		HubSubsystem& operator=(const HubSubsystem&) = delete;											// Prevent copy-assignment
		HubSubsystem(HubSubsystem&&) = delete;															// Prevent move-construction
		HubSubsystem& operator=(HubSubsystem&&) = delete;												// Prevent move-assignment

		std::string_view Name() const noexcept override;												// Returns the Subsystem's name
		bool Initialize(CaledonEngine::EngineContext& context) override;								// Starts ImGui on the engine's window and reads the recent projects
		void Shutdown() noexcept override;																// Stops forwarding events and shuts ImGui down

		void BeginFrame() override;																		// Starts the Hub's ImGui frame
		void Render() override;																			// Draws the Hub and hands it to the renderer
	};
}