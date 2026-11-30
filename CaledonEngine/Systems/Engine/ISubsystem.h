/*------------------------------
| File: ISubsystem.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include <string_view>

namespace CaledonEngine
{
	class EngineContext;

	/*---------------------------------------------------------------------------------------------------
	| ISubsystem
	| ------------------------------------
	| Role:
	|	Defines the interface and lifecycle contract for engine subsystems managed by EngineManager.
	|
	| Responsibility:
	|	Establishes the contract for subsystem identification, initialization, and shutdown by requiring
	|	implementing subsystems to provide a unique, stable name, an initialization method that receives
	|	EngineContext, and a shutdown method for releasing acquired resources. Defines the lifecycle
	|	expectations for subsystems, including handling failed initialization and resource cleanup.
	---------------------------------------------------------------------------------------------------*/
	class ISubsystem
	{
	protected:
		ISubsystem() = default;												// Constructor

	public:
		virtual ~ISubsystem() = default;									// Destructor
		ISubsystem(const ISubsystem&) = delete;								// Prevent copy-construction
		ISubsystem& operator=(const ISubsystem&) = delete;					// Prevent copy-assignment
		ISubsystem(ISubsystem&&) = delete;									// Prevent move-construction
		ISubsystem& operator=(ISubsystem&&) = delete;						// Prevent move-assignment

		virtual std::string_view Name() const noexcept = 0;					// Unique, stable identifier
		virtual bool Initialize(EngineContext& context) = 0;				// Acquire resources; false = failure
		virtual void Shutdown() noexcept = 0;								// Release resources
	};
}