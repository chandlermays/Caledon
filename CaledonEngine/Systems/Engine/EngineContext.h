/*------------------------------
| File: EngineContext.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "EngineConfig.h"
#include "ISubsystem.h"

#include <atomic>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace CaledonEngine
{
	class EngineManager;

	/*---------------------------------------------------------------------------------------------------
	| EngineContext
	| ------------------------------------
	| Role:
	|	Provides subsystems and game modules with an explicit access point to engine services and
	|	state without relying on global or singleton access.
	|
	| Responsibility:
	|	Maintains the engine configuration, simulation state, and quit-request state while providing
	|	name-based lookup of initialized and published subsystems. Manages subsystem publication and
	|	retraction, exposes engine state and configuration to its consumers, and provides a mechanism
	|	for requesting engine shutdown. Supports subsystem access across DLL boundaries without relying
	|	on RTTI or per-type static identifiers.
	---------------------------------------------------------------------------------------------------*/
	class EngineContext
	{
	private:
		friend class EngineManager;														// Lets the EngineManager construct the context and publish/retract subsystems

		struct PublishedEntry
		{
			std::string name;															// The subsystem's name, used as its lookup key
			ISubsystem* pSubsystem;														// Non-owning pointer to the published subsystem
		};

		EngineConfig m_config;															// The configuration the engine was created with
		std::vector<PublishedEntry> m_published;										// The initialized subsystems that can be looked up by name
		std::atomic<bool> m_quitRequested;												// Flag to indicate the main loop should stop
		SimulationState m_simulationState;												// Whether physics and the Scene are running (from EngineConfig, then set by the host)
		bool m_isStepRequested;															// Whether a single step was asked for while Paused (the Editor's Step button)
		bool m_isStepping;																// Whether the EngineManager is running that single step this frame

		explicit EngineContext(const EngineConfig& config);								// Constructor

		void Publish(ISubsystem& subsystem);											// Makes an initialized subsystem available for lookup
		void Retract(ISubsystem& subsystem) noexcept;									// Removes a subsystem from lookup before it shuts down
		void ResetQuit() noexcept;														// Clears the quit request
		bool ConsumeStepRequest() noexcept;												// Returns, and clears, a pending step request (only while Paused)
		void SetStepping(bool isStepping) noexcept;										// Marks the frame that runs the single step (IsSimulating is true for it)

	public:
		~EngineContext() = default;														// Destructor
		EngineContext(const EngineContext&) = delete;									// Prevent copy-construction
		EngineContext& operator=(const EngineContext&) = delete;						// Prevent copy-assignment
		EngineContext(EngineContext&&) = delete;										// Prevent move-construction
		EngineContext& operator=(EngineContext&&) = delete;								// Prevent move-assignment

		ISubsystem* FindSubsystem(std::string_view name) const noexcept;				// Returns the published subsystem with the given name, or nullptr

		/*--------------------------------------------------------------------------------------------------------------
		| --- Get: Typed lookup. T must derive from ISubsystem and expose: static constexpr std::string_view kName --- |
		--------------------------------------------------------------------------------------------------------------*/
		template<typename T>
		T* Get() const noexcept
		{
			static_assert(std::is_base_of_v<ISubsystem, T>, "EngineContext::Get<T>: T must derive from ISubsystem");
			return static_cast<T*>(FindSubsystem(T::kName));
		}

		const EngineConfig& Config() const noexcept;									// Returns the engine configuration

		void RequestQuit() noexcept;													// Asks the main loop to stop at the end of the frame
		bool IsQuitRequested() const noexcept;											// Returns whether a quit has been requested

		SimulationState GetSimulationState() const noexcept;							// Returns whether the game is in Edit, Play or Paused
		void SetSimulationState(SimulationState state) noexcept;						// Sets Edit, Play or Paused, and drops any pending step
		bool IsSimulating() const noexcept;												// Returns whether the Scene runs this frame (Play, or a single step while Paused)
		void RequestStep() noexcept;													// Asks for a single step while Paused (ignored otherwise)
	};
}