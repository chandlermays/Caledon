/*------------------------------
| File: SimulationState.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <cstdint>

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| SimulationState
	| ------------------------------------
	| Role:
	|	Defines the engine's simulation state, determining whether the game world is being edited,
	|	simulated, or held in a paused state.
	|
	| Responsibility:
	|	Provides the states used by the engine to control simulation behavior. Distinguishes between
	|	Edit, Play, and Paused modes, allowing the engine to determine when physics and Component updates
	|	should execute while maintaining the appropriate scene and rendering behavior. Provides a
	|	string representation of each state for logging and user interface display.
	---------------------------------------------------------------------------------------------------*/
	enum class SimulationState : std::uint8_t
	{
		Edit,															// Editing: nothing simulates, so saved positions are the authored ones
		Play,															// Running: physics steps and Components update
		Paused															// Stopped mid-play: like Edit, but the play session is kept (Stage 5i)
	};

	/*-----------------------------------------------------------------
	| --- ToString: Returns the state's name, for logs and the UI --- |
	-----------------------------------------------------------------*/
	constexpr const char* ToString(SimulationState state) noexcept
	{
		switch (state)
		{
		case SimulationState::Edit:			return "Edit";
		case SimulationState::Play:			return "Play";
		case SimulationState::Paused:		return "Paused";
		}
		return "Unknown";
	}
}