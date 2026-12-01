/*------------------------------
| File: Application.cpp
| Author: Chandler Mays
------------------------------*/
#include "Application.h"

#include "DebugSceneSwitcher.h"

#include "CaledonEngine/Systems/Engine/EngineManager.h"
#include "CaledonEngine/Systems/Engine/LoggingSubsystem.h"
#include "CaledonEngine/Systems/Input/InputSubsystem.h"
#include "CaledonEngine/Systems/Module/ComponentRegistry.h"
#include "CaledonEngine/Systems/Module/ModuleSubsystem.h"
#include "CaledonEngine/Systems/Physics/Physics2DSubsystem.h"
#include "CaledonEngine/Systems/Platform/Platform.h"
#include "CaledonEngine/Systems/Project/Project.h"
#include "CaledonEngine/Systems/Rendering/RenderingSubsystem.h"
#include "CaledonEngine/Systems/Scene/SceneSubsystem.h"
#include "CaledonEngine/Systems/Serialization/JsonFile.h"
#include "CaledonEngine/Systems/Window/WindowConfig.h"
#include "CaledonEngine/Systems/Window/WindowSubsystem.h"

#include <string_view>
#include <system_error>
#include <utility>

namespace
{
	// The {Configuration} in the manifest's module path: the module built with the same configuration as the player
#ifdef _DEBUG
	constexpr std::string_view kBuildConfiguration = "Debug";
#else
	constexpr std::string_view kBuildConfiguration = "Release";
#endif

	constexpr std::string_view kProjectArgument = "--project";

	/*------------------------------------------------------------
	| --- IsFile: Returns whether a path is an existing file --- |
	------------------------------------------------------------*/
	bool IsFile(const std::filesystem::path& path)
	{
		std::error_code error;
		return std::filesystem::is_regular_file(path, error);
	}
}



/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*---------------------------------------------------------------------
| --- Constructor: Constructs the Application with default values --- |
---------------------------------------------------------------------*/
Game::Application::Application()
	: m_pEngineManager{ nullptr }
{
}

/*-------------------------------------------------------
| --- Destructor: Cleans up any allocated resources --- |
-------------------------------------------------------*/
Game::Application::~Application()
{
	Shutdown();
}

/*-----------------------------------------------------------------------------------------------
| --- FindProject: Returns the manifest from --project or the shipped <ExeName>_Data folder --- |
-----------------------------------------------------------------------------------------------*/
std::filesystem::path Game::Application::FindProject(int argc, char* argv[], std::string& outError)
{
	using CaledonEngine::JsonFile::PathFromText;
	using CaledonEngine::JsonFile::PathToText;

	// 1. The command line
	for (int i = 1; i < argc; ++i)
	{
		if (argv[i] != kProjectArgument)
			continue;

		if (i + 1 >= argc)
		{
			outError = "--project needs the path of a .caledon file after it";
			return {};
		}

		const std::filesystem::path manifest = std::filesystem::absolute(PathFromText(argv[i + 1]));
		if (!IsFile(manifest))
		{
			outError = "--project: '" + PathToText(manifest) + "' doesn't exist";
			return {};
		}
		return manifest;
	}

	// 2. The shipped layout, next to the executable
	const std::filesystem::path exeDirectory = CaledonEngine::Platform::GetExecutableDirectory();
	const std::string exeName = (argc > 0 && argv[0]) ? PathToText(PathFromText(argv[0]).stem()) : std::string{ "PacMan" };
	const std::filesystem::path manifest = exeDirectory / PathFromText(exeName + "_Data") / PathFromText(exeName + ".caledon");
	if (!exeDirectory.empty() && IsFile(manifest))
		return manifest;

	outError = "No project to play. Looked for:\n" + PathToText(manifest) + "\n\nRun with --project <path to a .caledon file>.";
	return {};
}

/*----------------------------------------------------------------------------------------
| --- Initialize: Loads the project, then creates, configures, and starts the engine --- |
----------------------------------------------------------------------------------------*/
bool Game::Application::Initialize(const std::filesystem::path& manifestPath, std::string& outError)
{
	using namespace CaledonEngine;

	Project project;
	if (!project.Load(manifestPath))
	{
		outError = "The project '" + JsonFile::PathToText(manifestPath) + "' couldn't be read"
			+ (project.GetWarnings().empty() ? std::string{} : ":\n" + project.GetWarnings().back());
		return false;
	}
	if (project.GetScenes().empty())
	{
		outError = "The project '" + project.GetName() + "' has no scenes to play";
		return false;
	}

	// The game starts playing (the Editor starts in Edit)
	EngineConfig config;
	config.simulationState = SimulationState::Play;

	WindowConfig windowConfig;
	windowConfig.title = project.GetName();
	windowConfig.isResizable = true;			// The view is letterboxed to the reference resolution's aspect

	auto pRendering = std::make_unique<RenderingSubsystem>();
	pRendering->SetReferenceResolution(project.GetReferenceWidth(), project.GetReferenceHeight());

	auto pPhysics = std::make_unique<Physics2DSubsystem>();
	pPhysics->SetSettings(project.GetPhysicsSettings());

	auto pScenes = std::make_unique<SceneSubsystem>();
	pScenes->SetProjectGravity(project.GetPhysicsSettings().gravity);

	std::unique_ptr<ModuleSubsystem> pModule;
	if (project.HasModule())
	{
		pModule = std::make_unique<ModuleSubsystem>(project.ResolveModulePath(kBuildConfiguration).string(), true);
	}

	m_pEngineManager = std::make_unique<EngineManager>(config);

	if (!m_pEngineManager->RegisterSubsystem(std::make_unique<LoggingSubsystem>())
		|| !m_pEngineManager->RegisterSubsystem(std::make_unique<WindowSubsystem>(windowConfig))
		|| !m_pEngineManager->RegisterSubsystem(std::make_unique<InputSubsystem>())
		|| !m_pEngineManager->RegisterSubsystem(std::move(pRendering))
		|| !m_pEngineManager->RegisterSubsystem(std::move(pPhysics))
		|| !m_pEngineManager->RegisterSubsystem(std::make_unique<ComponentRegistry>())
		|| (pModule && !m_pEngineManager->RegisterSubsystem(std::move(pModule)))
		|| !m_pEngineManager->RegisterSubsystem(std::move(pScenes))
		|| !m_pEngineManager->RegisterSubsystem(std::make_unique<DebugSceneSwitcher>(std::move(project))))		// TEMPORARY (Milestone 5)
	{
		outError = "The engine's subsystems couldn't be registered";
		m_pEngineManager.reset();
		return false;
	}

	if (!m_pEngineManager->Initialize())
	{
		outError = "The engine failed to start (a missing game module, or a scene that couldn't load). " + config.logFilePath + " says why.";
		Shutdown();
		return false;
	}

	return true;
}

/*------------------------------------------
| --- Run: Runs the engine's main loop --- |
------------------------------------------*/
void Game::Application::Run()
{
	if (m_pEngineManager)
		m_pEngineManager->Run();
}

/*---------------------------------------------------------
| --- Shutdown: Shuts the engine down and destroys it --- |
---------------------------------------------------------*/
void Game::Application::Shutdown()
{
	if (!m_pEngineManager)
		return;

	m_pEngineManager->Shutdown();
	m_pEngineManager.reset();
}