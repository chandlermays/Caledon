/*------------------------------
| File: SimulationState.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <cstdint>

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| --- SimulationState: Whether the game is running. Only Play steps physics (FixedUpdate, and   --- |
	| ---                  Update-mode stepping) and updates the current Scene; Edit and Paused     --- |
	| ---                  still process input, flush pending scene changes and render. There is    --- |
	| ---                  no engine default: each host picks one in EngineConfig (the Editor Edit, --- |
	| ---                  the Game Play)                                                           --- |
	---------------------------------------------------------------------------------------------------*/
	enum class SimulationState : std::uint8_t
	{
		Edit,																	// Editing: nothing simulates, so saved positions are the authored ones
		Play,																	// Running: physics steps and Components update
		Paused																	// Stopped mid-play: like Edit, but the play session is kept (Stage 5i)
	};

	/*-----------------------------------------------------------------
	| --- ToString: Returns the state's name, for logs and the UI --- |
	-----------------------------------------------------------------*/
	constexpr const char* ToString(SimulationState state) noexcept
	{
		switch (state)
		{
		case SimulationState::Edit:		return "Edit";
		case SimulationState::Play:		return "Play";
		case SimulationState::Paused:	return "Paused";
		}
		return "Unknown";
	}
}
