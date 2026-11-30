/*------------------------------
| File: Application.cpp
| Author: Chandler Mays
------------------------------*/
#include "Application.h"

#include "CaledonEngine/Systems/Engine/EngineManager.h"
#include "CaledonEngine/Systems/Engine/LoggingSubsystem.h"
#include "CaledonEngine/Systems/Input/InputSubsystem.h"
#include "CaledonEngine/Systems/Module/ComponentRegistry.h"
#include "CaledonEngine/Systems/Module/ModuleSubsystem.h"
#include "CaledonEngine/Systems/Physics/Physics2DSubsystem.h"
#include "CaledonEngine/Systems/Rendering/RenderingSubsystem.h"
#include "CaledonEngine/Systems/Window/WindowSubsystem.h"
#include "CaledonEngine/Systems/Scene/SceneSubsystem.h"

#include "Sandbox.h"

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*---------------------------------------------------------------------
| --- Constructor: Constructs the Application with default values --- |
---------------------------------------------------------------------*/
Game::Application::Application()
	: m_pEngineManager{ nullptr }
{ }

/*-------------------------------------------------------
| --- Destructor: Cleans up any allocated resources --- |
-------------------------------------------------------*/
Game::Application::~Application()
{
	Shutdown();
}

/*--------------------------------------------------------------------------------
| --- Initialize: Registers the game's subsystems and initializes the engine --- |
--------------------------------------------------------------------------------*/
bool Game::Application::Initialize()
{
	// The game starts playing (the Editor starts in Edit)
	CaledonEngine::EngineConfig config;
	config.simulationState = CaledonEngine::SimulationState::Play;
	m_pEngineManager = std::make_unique<CaledonEngine::EngineManager>(config);

	// Registration order IS initialization order (shutdown runs in reverse).
	if (!m_pEngineManager->RegisterSubsystem(std::make_unique<CaledonEngine::LoggingSubsystem>()))								return false;
	if (!m_pEngineManager->RegisterSubsystem(std::make_unique<CaledonEngine::WindowSubsystem>()))								return false;
	if (!m_pEngineManager->RegisterSubsystem(std::make_unique<CaledonEngine::InputSubsystem>()))								return false;
	if (!m_pEngineManager->RegisterSubsystem(std::make_unique<CaledonEngine::RenderingSubsystem>()))							return false;
	if (!m_pEngineManager->RegisterSubsystem(std::make_unique<CaledonEngine::Physics2DSubsystem>()))							return false;
	if (!m_pEngineManager->RegisterSubsystem(std::make_unique<CaledonEngine::ComponentRegistry>()))								return false;
	if (!m_pEngineManager->RegisterSubsystem(std::make_unique<CaledonEngine::ModuleSubsystem>("PacManModule.dll", true)))		return false;	// Required: the game can't run without its module
	if (!m_pEngineManager->RegisterSubsystem(std::make_unique<CaledonEngine::SceneSubsystem>()))								return false;

	if (!m_pEngineManager->RegisterSubsystem(std::make_unique<Sandbox>()))														return false;

	if (!m_pEngineManager->Initialize())
	{
		m_pEngineManager.reset();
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

/*------------------------------------------------------
| --- Shutdown: Shuts down and destroys the engine --- |
------------------------------------------------------*/
void Game::Application::Shutdown()
{
	if (!m_pEngineManager)
		return;

	m_pEngineManager->Shutdown();
	m_pEngineManager.reset();
}