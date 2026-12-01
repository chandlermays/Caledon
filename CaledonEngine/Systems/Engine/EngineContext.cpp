/*------------------------------
| File: EngineContext.cpp
| Author: Chandler Mays
------------------------------*/
#include "EngineContext.h"

#include <algorithm>

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*------------------------------------------------------------------------------------
| --- Constructor: Constructs the EngineContext with the specified configuration --- |
------------------------------------------------------------------------------------*/
CaledonEngine::EngineContext::EngineContext(const EngineConfig& config)
	: m_config{ config }
	, m_published{ }
	, m_quitRequested{ false }
	, m_simulationState{ config.simulationState.value_or(SimulationState::Edit) }
	, m_isStepRequested{ false }
	, m_isStepping{ false }
{
}

/*----------------------------------------------------------------------------------------
| --- FindSubsystem: Returns the published subsystem with the given name, or nullptr --- |
----------------------------------------------------------------------------------------*/
CaledonEngine::ISubsystem* CaledonEngine::EngineContext::FindSubsystem(std::string_view name) const noexcept
{
	for (const PublishedEntry& entry : m_published)
	{
		if (std::string_view{ entry.name } == name)
			return entry.pSubsystem;
	}

	return nullptr;
}

/*--------------------------------------------------
| --- Config: Returns the engine configuration --- |
--------------------------------------------------*/
const CaledonEngine::EngineConfig& CaledonEngine::EngineContext::Config() const noexcept
{
	return m_config;
}

/*-------------------------------------------------------------------------
| --- RequestQuit: Asks the main loop to stop at the end of the frame --- |
-------------------------------------------------------------------------*/
void CaledonEngine::EngineContext::RequestQuit() noexcept
{
	m_quitRequested.store(true);
}

/*--------------------------------------------------------------------
| --- IsQuitRequested: Returns whether a quit has been requested --- |
--------------------------------------------------------------------*/
bool CaledonEngine::EngineContext::IsQuitRequested() const noexcept
{
	return m_quitRequested.load();
}

/*---------------------------------------------------------------------------------
| --- GetSimulationState: Returns whether the game is in Edit, Play or Paused --- |
---------------------------------------------------------------------------------*/
CaledonEngine::SimulationState CaledonEngine::EngineContext::GetSimulationState() const noexcept
{
	return m_simulationState;
}

/*-----------------------------------------------------------------------------------
| --- SetSimulationState: Sets Edit, Play or Paused, and drops any pending step --- |
-----------------------------------------------------------------------------------*/
void CaledonEngine::EngineContext::SetSimulationState(SimulationState state) noexcept
{
	m_simulationState = state;
	m_isStepRequested = false;			// A step only means something while Paused
}

/*-------------------------------------------------------------------------------------------------------
| --- IsSimulating: Returns whether the Scene runs this frame (Play, or a single step while Paused) --- |
-------------------------------------------------------------------------------------------------------*/
bool CaledonEngine::EngineContext::IsSimulating() const noexcept
{
	return m_simulationState == SimulationState::Play || m_isStepping;
}

/*------------------------------------------------------------------------------
| --- RequestStep: Asks for a single step while Paused (ignored otherwise) --- |
------------------------------------------------------------------------------*/
void CaledonEngine::EngineContext::RequestStep() noexcept
{
	if (m_simulationState == SimulationState::Paused)
	{
		m_isStepRequested = true;
	}
}



/*------------------------------------
| --- Private Method Definitions --- |
------------------------------------*/
/*----------------------------------------------------------------------
| --- Publish: Makes an initialized subsystem available for lookup --- |
----------------------------------------------------------------------*/
void CaledonEngine::EngineContext::Publish(ISubsystem& subsystem)
{
	m_published.push_back(PublishedEntry{ std::string{ subsystem.Name() }, &subsystem });
}

/*--------------------------------------------------
| --- Retract: Removes a subsystem from lookup --- |
--------------------------------------------------*/
void CaledonEngine::EngineContext::Retract(ISubsystem& subsystem) noexcept
{
	std::erase_if(m_published, [&subsystem](const PublishedEntry& entry)
		{
			return entry.pSubsystem == &subsystem;
		});
}

/*--------------------------------------------
| --- ResetQuit: Clears the quit request --- |
--------------------------------------------*/
void CaledonEngine::EngineContext::ResetQuit() noexcept
{
	m_quitRequested.store(false);
}

/*---------------------------------------------------------------------------------------------
| --- ConsumeStepRequest: Returns, and clears, a pending step request (only while Paused) --- |
---------------------------------------------------------------------------------------------*/
bool CaledonEngine::EngineContext::ConsumeStepRequest() noexcept
{
	const bool isRequested = m_isStepRequested && m_simulationState == SimulationState::Paused;
	m_isStepRequested = false;
	return isRequested;
}

/*----------------------------------------------------------------------------------------------
| --- SetStepping: Marks the frame that runs the single step (IsSimulating is true for it) --- |
----------------------------------------------------------------------------------------------*/
void CaledonEngine::EngineContext::SetStepping(bool isStepping) noexcept
{
	m_isStepping = isStepping;
}