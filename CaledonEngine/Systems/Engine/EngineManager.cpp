/*------------------------------
| File: EngineManager.cpp
| Author: Chandler Mays
------------------------------*/
#include "EngineManager.h"

#include "Systems/Engine/FixedTimestep.h"
#include "Systems/Engine/LoggingSubsystem.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <thread>

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*-------------------------------------------------------------------------
| --- Constructor: Constructs the EngineManager with the given config --- |
-------------------------------------------------------------------------*/
CaledonEngine::EngineManager::EngineManager(const EngineConfig& config)
	: m_context{ config }
	, m_entries{ }
	, m_pFixedUpdatables{ }
	, m_pUpdatables{ }
	, m_pRenderables{ }
	, m_state{ State::Created }
{ }

/*-------------------------------------------------------
| --- Destructor: Cleans up any allocated resources --- |
-------------------------------------------------------*/
CaledonEngine::EngineManager::~EngineManager()
{
	Shutdown();
}

/*-----------------------------------------------------------------------
| --- Initialize: Initializes every subsystem in registration order --- |
-----------------------------------------------------------------------*/
bool CaledonEngine::EngineManager::Initialize()
{
	if (m_state != State::Created)
		return false;

	// The host decides whether it starts editing or playing; there is no safe default for both
	if (!m_context.Config().simulationState.has_value())
	{
		// Nothing is initialized yet (not even logging), so this goes to stderr
		std::fputs("[ERROR] [Engine] EngineConfig::simulationState is not set: the host must choose Edit (an editor) or Play (a game)\n", stderr);
		return false;
	}

	m_context.ResetQuit();

	try
	{
		for (SubsystemEntry& entry : m_entries)
		{
			[[maybe_unused]] const std::string_view name = entry.pSubsystem->Name();

			if (!entry.pSubsystem->Initialize(m_context))
			{
				CE_LOG(m_context, LogLevel::Error, "Engine", "Failed to initialize subsystem '{}'", name);
				Shutdown();
				return false;
			}

			// Flag first: from here on the subsystem MUST be shut down, even if Publish() throws.
			entry.isInitialized = true;
			m_context.Publish(*entry.pSubsystem);

			CE_LOG(m_context, LogLevel::Log, "Engine", "Initialized subsystem '{}'", name);
		}
	}
	catch (...)
	{
		Shutdown();
		throw;
	}

	m_state = State::Initialized;
	return true;
}

/*-----------------------------------------------------------
| --- Run: Runs the main loop until a quit is requested --- |
-----------------------------------------------------------*/
void CaledonEngine::EngineManager::Run()
{
	if (m_state != State::Initialized)
	{
		CE_LOG(m_context, LogLevel::Error, "Engine", "Run() ignored: engine is not in the Initialized state");
		return;
	}

	using Clock = std::chrono::steady_clock;

	const EngineConfig& config = m_context.Config();
	const Clock::duration targetFrameTime = (config.targetFps > 0)
		? std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0 / config.targetFps))
		: Clock::duration::zero();

	// Fixed-rate simulation (physics). Disabled entirely when fixedUpdateHz is 0.
	FixedTimestep fixedTimestep{ (config.fixedUpdateHz > 0) ? 1.0 / config.fixedUpdateHz : 0.0, static_cast<int>(config.maxFixedStepsPerFrame) };
	const float fixedDeltaTime = static_cast<float>(fixedTimestep.Step());

	m_state = State::Running;

	std::uint64_t frameCount = 0;
	Clock::time_point lastFrameStart = Clock::now();
	SimulationState previousState = m_context.GetSimulationState();

	while (!m_context.IsQuitRequested())
	{
		const Clock::time_point frameStart = Clock::now();
		const float rawDeltaTime = std::chrono::duration<float>(frameStart - lastFrameStart).count();
		lastFrameStart = frameStart;

		const float deltaTime = std::min(rawDeltaTime, config.maxFrameTimeSeconds);

		// Entering Play starts the fixed timestep from zero, so nothing from Edit or Paused is caught up
		const SimulationState simulationState = m_context.GetSimulationState();
		if (simulationState == SimulationState::Play && previousState != SimulationState::Play)
		{
			fixedTimestep.Reset();
			CE_LOG(m_context, LogLevel::Log, "Engine", "Simulation state: {} -> Play", ToString(previousState));
		}
		else if (simulationState != previousState)
		{
			CE_LOG(m_context, LogLevel::Log, "Engine", "Simulation state: {} -> {}", ToString(previousState), ToString(simulationState));
		}
		previousState = simulationState;

		// Fixed steps (physics) only run in Play. They come first, so Update sees the freshest physics
		// state and anything it changes (velocities, forces) is simulated on the next fixed step.
		if (simulationState == SimulationState::Play)
		{
			const int fixedSteps = fixedTimestep.Advance(deltaTime);
			for (int i = 0; i < fixedSteps && !m_context.IsQuitRequested(); ++i)
			{
				FixedUpdate(fixedDeltaTime);
			}
		}

		// A Paused step: one fixed step and one Update of exactly the fixed timestep, as if Play ran for it
		const bool isStepping = m_context.ConsumeStepRequest();
		if (isStepping)
		{
			m_context.SetStepping(true);
			if (fixedDeltaTime > 0.0f)
			{
				FixedUpdate(fixedDeltaTime);
			}
		}

		Update(isStepping && fixedDeltaTime > 0.0f ? fixedDeltaTime : deltaTime);
		m_context.SetStepping(false);
		Render();

		++frameCount;
		if (config.maxFrames != 0 && frameCount >= config.maxFrames)
			m_context.RequestQuit();

		if (targetFrameTime > Clock::duration::zero() && !m_context.IsQuitRequested())
			std::this_thread::sleep_until(frameStart + targetFrameTime);
	}

	m_state = State::Initialized;
}

/*-------------------------------------------------------------------------
| --- RequestQuit: Asks the main loop to stop at the end of the frame --- |
-------------------------------------------------------------------------*/
void CaledonEngine::EngineManager::RequestQuit() noexcept
{
	m_context.RequestQuit();
}

/*----------------------------------------------------------------------------
| --- Shutdown: Shuts down and destroys every subsystem in reverse order --- |
----------------------------------------------------------------------------*/
void CaledonEngine::EngineManager::Shutdown() noexcept
{
	if (m_state == State::Shutdown)
		return;

	m_state = State::Shutdown;

	// These point into the entries below, so they go first.
	m_pFixedUpdatables.clear();
	m_pUpdatables.clear();
	m_pRenderables.clear();

	// pop_back (rather than clear()) because vector destruction order is unspecified;
	// subsystems must be destroyed in reverse registration order too.
	while (!m_entries.empty())
	{
		SubsystemEntry& entry = m_entries.back();

		if (entry.isInitialized)
		{
			[[maybe_unused]] const std::string_view name = entry.pSubsystem->Name();

			CE_LOG(m_context, LogLevel::Log, "Engine", "Shutting down subsystem '{}'", name);
			m_context.Retract(*entry.pSubsystem);
			entry.pSubsystem->Shutdown();
		}

		m_entries.pop_back();
	}
}

/*--------------------------------------------
| --- Context: Returns the EngineContext --- |
--------------------------------------------*/
CaledonEngine::EngineContext& CaledonEngine::EngineManager::Context() noexcept
{
	return m_context;
}



/*------------------------------------
| --- Private Method Definitions --- |
------------------------------------*/
/*---------------------------------------------------------------------------
| --- AddSubsystem: Stores a subsystem and the interfaces it implements --- |
---------------------------------------------------------------------------*/
bool CaledonEngine::EngineManager::AddSubsystem(std::unique_ptr<ISubsystem> pSubsystem, IFixedUpdatable* pFixedUpdatable, IUpdatable* pUpdatable, IRenderable* pRenderable)
{
	if (m_state != State::Created || !pSubsystem)
		return false;

	const std::string_view name = pSubsystem->Name();
	if (name.empty())
		return false;

	const bool isDuplicate = std::any_of(m_entries.begin(), m_entries.end(),
		[name](const SubsystemEntry& entry)
		{
			return entry.pSubsystem->Name() == name;
		});
	if (isDuplicate)
		return false;

	m_entries.push_back(SubsystemEntry{ std::move(pSubsystem), false });

	if (pFixedUpdatable)
		m_pFixedUpdatables.push_back(pFixedUpdatable);

	if (pUpdatable)
		m_pUpdatables.push_back(pUpdatable);

	if (pRenderable)
		m_pRenderables.push_back(pRenderable);

	return true;
}

/*------------------------------------------------------------
| --- FixedUpdate: Ticks every fixed-rate subsystem once --- |
------------------------------------------------------------*/
void CaledonEngine::EngineManager::FixedUpdate(float fixedDeltaTime)
{
	for (IFixedUpdatable* pFixedUpdatable : m_pFixedUpdatables)
	{
		pFixedUpdatable->FixedUpdate(fixedDeltaTime);
	}
}

/*-------------------------------------------------
| --- Update: Ticks every per-frame subsystem --- |
-------------------------------------------------*/
void CaledonEngine::EngineManager::Update(float deltaTime)
{
	for (IUpdatable* pUpdatable : m_pUpdatables)
	{
		pUpdatable->Update(deltaTime);
	}
}

/*----------------------------------------------------------------------------------------
| --- Render: Runs BeginFrame, Render and EndFrame across every renderable subsystem --- |
----------------------------------------------------------------------------------------*/
void CaledonEngine::EngineManager::Render()
{
	for (IRenderable* pRenderable : m_pRenderables)
	{
		pRenderable->BeginFrame();
	}

	for (IRenderable* pRenderable : m_pRenderables)
	{
		pRenderable->Render();
	}

	for (IRenderable* pRenderable : m_pRenderables)
	{
		pRenderable->EndFrame();
	}
}