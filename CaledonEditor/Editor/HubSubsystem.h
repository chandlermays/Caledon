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
	/*--------------------------------------------------------------------------------------------------
	| HubSubsystem
	| ------------------------------------
	| Role:
	|	Provides the Project Hub as an engine subsystem, allowing users to create or open a project
	|	before the Editor's engine is started.
	|
	| Responsibility:
	|	Initializes the ImGui interface on the engine's window and forwards SDL events from the
	|	InputSubsystem to its platform backend. Displays recent projects with their names, locations,
	|	and last-opened dates, allowing existing projects to be opened or removed from the list.
	|	Provides workflows for creating projects and selecting existing project manifests through
	|	native file dialogs, retaining the last-used creation folder and reporting errors through
	|	logging and popups. Validates and loads projects before recording their manifest path in the
	|	caller-provided output, updating the recent projects list, and requesting engine shutdown so
	|	the Editor can start with the selected project. Also supports quitting without selecting a
	|	project, leaving the output path empty.
	--------------------------------------------------------------------------------------------------*/
	class HubSubsystem final : public CaledonEngine::ISubsystem, public CaledonEngine::IRenderable
	{
	private:
		static constexpr std::size_t kNameCapacity = 65;												// Size of the project name buffer, including the null terminator
		static constexpr std::size_t kLocationCapacity = 1024;											// Size of the location buffer, including the null terminator

		CaledonEngine::EngineContext* m_pContext;														// Engine context, set during initialization
		CaledonEngine::InputSubsystem* m_pInput;														// Input subsystem the Hub receives events from
		void* m_pNativeWindow;																			// SDL window that dialogs are parented to
		EditorGUI m_gui;																				// ImGui context and SDL3 backends
		RecentProjects m_recentProjects;																// Recently opened projects and the last creation folder
		FileDialog m_openDialog;																		// Dialog for choosing a project file
		FileDialog m_locationDialog;																	// Dialog for choosing a new project's folder
		std::filesystem::path& m_chosenManifest;														// Set to the chosen project's manifest path

		char m_newName[kNameCapacity];																	// Name typed in the New Project popup
		char m_newLocation[kLocationCapacity];															// Folder typed in the New Project popup
		std::string m_newProjectError;																	// Error shown in the New Project popup
		std::string m_errorMessage;																		// Message shown in the error popup
		bool m_requestNewProjectPopup;																	// Whether to open the New Project popup this frame
		bool m_requestErrorPopup;																		// Whether to open the error popup this frame

		void PollDialogs();																				// Collects results and errors from the file dialogs
		bool TryOpen(const std::filesystem::path& manifestPath);										// Loads a project, records it, and quits so the Editor can open it
		void ShowError(std::string message);															// Logs an error and shows it in a popup

		void DrawHub();																					// Draws the Hub window and its popups
		void DrawRecentProjects();																		// Draws the recent projects table
		void DrawNewProjectPopup();																		// Draws the New Project popup
		void DrawErrorPopup();																			// Draws the error popup

	public:
		static constexpr std::string_view kName = "Hub";												// Subsystem name

		HubSubsystem(std::filesystem::path recentProjectsFile, std::string startupError,
			std::filesystem::path& outChosenManifest);													// Constructor

		~HubSubsystem() override;																		// Destructor
		HubSubsystem(const HubSubsystem&) = delete;														// Prevent copy-construction
		HubSubsystem& operator=(const HubSubsystem&) = delete;											// Prevent copy-assignment
		HubSubsystem(HubSubsystem&&) = delete;															// Prevent move-construction
		HubSubsystem& operator=(HubSubsystem&&) = delete;												// Prevent move-assignment

		std::string_view Name() const noexcept override;												// Returns the subsystem's name
		bool Initialize(CaledonEngine::EngineContext& context) override;								// Starts ImGui, hooks into input, and loads the recent projects
		void Shutdown() noexcept override;																// Unhooks from input and shuts down ImGui

		void BeginFrame() override;																		// Starts a new ImGui frame
		void Render() override;																			// Draws the Hub for this frame
	};
}