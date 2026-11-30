/*------------------------------
| File: SimulationMode2D.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include <cstdint>

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| SimulationMode2D
	| ------------------------------------
	| Role:
	|	Defines when the Physics2D simulation is executed relative to the engine's update cycle.
	|
	| Responsibility:
	|	Provides options for automatically executing physics simulation after the fixed-rate update,
	|	after the per-frame update, or exclusively through explicit simulation calls. Allows the
	|	physics system to control its simulation timing independently of the engine's broader update
	|	and rendering lifecycle.
	---------------------------------------------------------------------------------------------------*/
	enum class SimulationMode2D : uint8_t
	{
		FixedUpdate,							// Execute the physics simulation immediately after FixedUpdate
		Update,									// Execute the physics simulation immediately after Update
		Script									// Execute the physics simulation manually via Physics2D.Simulate
	};
}