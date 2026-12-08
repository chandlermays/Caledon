/*------------------------------
| File: Main.cpp
| Author: Chandler Mays
------------------------------*/
/*-------------------------------------------------------------------------------------------------
| Entry Point: CaledonEditor
| ------------------------------------
| The Editor runs in two phases, each with its own EngineManager, because subsystems can only be
| registered before an engine is initialized:
|
| 1. Project Hub: a small engine (Logging, Window, Input, Rendering, Hub) that runs until a
|    project is chosen or the window is closed. Closing it without choosing exits the Editor.
| 2. Editor: built for the chosen project. The project's physics settings go to the
|    Physics2DSubsystem, its gravity to the SceneSubsystem, and its game module (if it has one,
|    for this build's configuration) to a ModuleSubsystem registered before the SceneSubsystem,
|    so scenes unload before the module's code does. The module is not required here. File > Close Project returns to phase 1, and so does a project that
|    fails to start (the Hub then says why).
|
| The window closes and reopens between the phases.
-------------------------------------------------------------------------------------------------*/
#include "Editor/EditorPaths.h"
#include "Editor/EditorSubsystem.h"
#include "Editor/HubSubsystem.h"

#include "CaledonEngine/Systems/Engine/EngineManager.h"
#include "CaledonEngine/Systems/Engine/LoggingSubsystem.h"
#include "CaledonEngine/Systems/Input/InputSubsystem.h"
#include "CaledonEngine/Systems/Module/ComponentRegistry.h"
#include "CaledonEngine/Systems/Module/ModuleSubsystem.h"
#include "CaledonEngine/Systems/Physics/LayerRegistry.h"
#include "CaledonEngine/Systems/Physics/Physics2DSubsystem.h"
#include "CaledonEngine/Systems/Project/Project.h"
#include "CaledonEngine/Systems/Rendering/RenderingSubsystem.h"
#include "CaledonEngine/Systems/Scene/SceneSubsystem.h"
#include "CaledonEngine/Systems/Window/WindowConfig.h"
#include "CaledonEngine/Systems/Window/WindowSubsystem.h"

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace
{
	// Replaces {Configuration} in the project's module path, so a Debug Editor only loads a Debug module
#ifdef _DEBUG
	constexpr std::string_view kBuildConfiguration = "Debug";
#else
	constexpr std::string_view kBuildConfiguration = "Release";
#endif

	/*--------------------------------------------------------------------------------------------------
	| EditorResult
	| ------------------------------------
	| Role:
	|	Identifies the outcome of running the Editor for a selected project.
	|
	| Responsibility:
	|	Distinguishes between a normal Editor exit, a request to return to the Project Hub, and a
	|	failure to start the project. Allows the main entry point to determine whether to exit,
	|	reopen the Hub, or display a startup error before returning to the Hub.
	--------------------------------------------------------------------------------------------------*/
	enum class EditorResult
	{
		Exit,																		// The Editor closed normally
		ReturnToHub,																// The project was closed to return to the Hub
		Failed																		// The project could not start
	};

	/*-----------------------------------------------------------------------------------------------
	| --- RunProjectHub: Runs the Project Hub and returns the chosen manifest, or an empty path --- |
	-----------------------------------------------------------------------------------------------*/
	std::filesystem::path RunProjectHub(const std::string& startupError)
	{
		using namespace CaledonEngine;

		EngineConfig engineConfig;
		engineConfig.logFilePath = "CaledonHub.txt";
		engineConfig.simulationState = SimulationState::Edit;					// The Hub has no scene, but the engine needs a choice

		WindowConfig windowConfig;
		windowConfig.title = "Caledon Project Hub";
		windowConfig.width = 1000;
		windowConfig.height = 600;
		windowConfig.isResizable = true;

		std::filesystem::path chosenManifest;
		EngineManager engine{ engineConfig };

		if (!engine.RegisterSubsystem(std::make_unique<LoggingSubsystem>()))					return {};
		if (!engine.RegisterSubsystem(std::make_unique<WindowSubsystem>(windowConfig)))			return {};
		if (!engine.RegisterSubsystem(std::make_unique<InputSubsystem>()))						return {};
		if (!engine.RegisterSubsystem(std::make_unique<RenderingSubsystem>()))					return {};

		if (!engine.RegisterSubsystem(std::make_unique<CaledonEditor::HubSubsystem>(CaledonEditor::EditorPaths::GetRecentProjectsFile(), startupError, chosenManifest)))	return {};

		if (engine.Initialize())
		{
			engine.Run();
		}
		engine.Shutdown();
		return chosenManifest;
	}

	/*---------------------------------------------------------------------------
	| --- RunEditor: Runs the Editor for a project and reports how it ended --- |
	---------------------------------------------------------------------------*/
	EditorResult RunEditor(const std::filesystem::path& manifestPath)
	{
		using namespace CaledonEngine;

		Project project;
		if (!project.Load(manifestPath))
			return EditorResult::Failed;

		std::vector<std::string> startupWarnings = project.GetWarnings();

		EngineConfig engineConfig;
		engineConfig.logFilePath = "CaledonEditor.txt";
		engineConfig.simulationState = SimulationState::Edit;					// The Editor opens editing: nothing simulates until Play (Stage 5i)

		WindowConfig windowConfig;
		windowConfig.title = "Caledon Editor - " + project.GetName();
		windowConfig.width = 1600;
		windowConfig.height = 900;
		windowConfig.isResizable = true;

		auto pPhysics = std::make_unique<Physics2DSubsystem>();
		pPhysics->SetSettings(project.GetPhysicsSettings());

		auto pScenes = std::make_unique<SceneSubsystem>();
		pScenes->SetProjectGravity(project.GetPhysicsSettings().gravity);

		// The module is optional, and the Editor never requires it: a module that is missing (not built yet)
		// or fails to load still opens the project. Its game Components load as MissingComponents, are
		// written back unchanged on save, and the Editor shows a banner with the ModuleSubsystem's reason
		std::unique_ptr<ModuleSubsystem> pModule;
		if (project.HasModule())
		{
			pModule = std::make_unique<ModuleSubsystem>(project.ResolveModulePath(kBuildConfiguration).string(), false);
		}

		bool returnToHub = false;
		EngineManager engine{ engineConfig };

		if (!engine.RegisterSubsystem(std::make_unique<LoggingSubsystem>()))									return EditorResult::Failed;
		if (!engine.RegisterSubsystem(std::make_unique<WindowSubsystem>(windowConfig)))							return EditorResult::Failed;
		if (!engine.RegisterSubsystem(std::make_unique<InputSubsystem>()))										return EditorResult::Failed;
		if (!engine.RegisterSubsystem(std::make_unique<RenderingSubsystem>()))									return EditorResult::Failed;
		if (!engine.RegisterSubsystem(std::move(pPhysics)))														return EditorResult::Failed;
		if (!engine.RegisterSubsystem(std::make_unique<LayerRegistry>()))										return EditorResult::Failed;		// The Inspector's Layer list
		if (!engine.RegisterSubsystem(std::make_unique<ComponentRegistry>()))									return EditorResult::Failed;
		if (pModule && !engine.RegisterSubsystem(std::move(pModule)))											return EditorResult::Failed;
		if (!engine.RegisterSubsystem(std::move(pScenes)))														return EditorResult::Failed;

		if (!engine.RegisterSubsystem(std::make_unique<CaledonEditor::EditorSubsystem>(std::move(project),
			CaledonEditor::EditorPaths::GetLayoutFile(), std::move(startupWarnings), returnToHub)))				return EditorResult::Failed;

		if (!engine.Initialize())
		{
			engine.Shutdown();
			return EditorResult::Failed;
		}

		engine.Run();
		engine.Shutdown();
		return returnToHub ? EditorResult::ReturnToHub : EditorResult::Exit;
	}
}

/*-----------------------------------------
| --- Main: Entry point of the Editor --- |
-----------------------------------------*/
int main()
{
	std::string startupError;
	for (;;)
	{
		const std::filesystem::path manifestPath = RunProjectHub(startupError);
		if (manifestPath.empty())
			return 0;

		startupError.clear();
		switch (RunEditor(manifestPath))
		{
		case EditorResult::Exit:
			return 0;

		case EditorResult::ReturnToHub:
			break;

		case EditorResult::Failed:
			startupError = "The Editor could not start '" + manifestPath.stem().string() + "'. CaledonEditor.txt has the details.";
			break;
		}
	}
}