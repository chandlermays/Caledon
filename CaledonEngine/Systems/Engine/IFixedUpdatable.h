/*------------------------------
| File: IFixedUpdatable.h
| Author: Chandler Mays
------------------------------*/
#pragma once

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| IFixedUpdatable
	| ------------------------------------
	| Role:
	|	Defines an interface for subsystems that require updates at a fixed simulation rate.
	|
	| Responsibility:
	|	Establishes the contract for fixed-rate updates by requiring implementing subsystems to provide
	|	a FixedUpdate method that receives the fixed timestep duration for each simulation step.
	---------------------------------------------------------------------------------------------------*/
	class IFixedUpdatable
	{
	public:
		virtual ~IFixedUpdatable() = default;									// Destructor
		virtual void FixedUpdate(float deltaTime) = 0;							// Called once per fixed step with the fixed delta time
	};
}