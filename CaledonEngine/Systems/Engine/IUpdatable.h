/*------------------------------
| File: IUpdatable.h
| Author: Chandler Mays
------------------------------*/
#pragma once

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| IUpdatable
	| ------------------------------------
	| Role:
	|	Defines an interface for subsystems that require per-frame updates.
	|
	| Responsibility:
	|	Establishes the per-frame update contract by requiring implementing subsystems to provide an
	|	Update method that receives the elapsed time since the previous frame.
	---------------------------------------------------------------------------------------------------*/
	class IUpdatable
	{
	public:
		virtual ~IUpdatable() = default;										// Destructor
		virtual void Update(float deltaTime) = 0;								// Called once per frame with the frame's delta time
	};
}