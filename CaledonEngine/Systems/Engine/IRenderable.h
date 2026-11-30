/*------------------------------
| File: IRenderable.h
| Author: Chandler Mays
------------------------------*/
#pragma once

namespace CaledonEngine
{
	/*---------------------------------------------------------------------------------------------------
	| IRenderable
	| ------------------------------------
	| Role:
	|	Defines an interface for subsystems that contribute visual content to the engine's rendering
	|	process.
	|
	| Responsibility:
	|	Establishes the rendering contract by requiring implementing subsystems to provide a Render
	|	method, with optional BeginFrame and EndFrame hooks for frame-level rendering operations.
	|	Defines the sequence in which rendering operations are organized across participating subsystems.
	---------------------------------------------------------------------------------------------------*/
	class IRenderable
	{
	public:
		virtual ~IRenderable() = default;											// Destructor
		virtual void BeginFrame() {}												// Called before any subsystem renders (optional)
		virtual void Render() = 0;													// Draws the subsystem's content
		virtual void EndFrame() {}													// Called after every subsystem has rendered (optional)
	};
}