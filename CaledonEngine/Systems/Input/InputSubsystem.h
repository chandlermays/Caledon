/*------------------------------
| File: InputSubsystem.h
| Author: Chandler Mays
------------------------------*/
#pragma once
#include "Systems/Engine/ISubsystem.h"
#include "Systems/Engine/IUpdatable.h"
#include "Systems/Input/Input.h"
#include "Systems/Input/InputActions.h"

#include <functional>
#include <memory>
#include <vector>
#include <string_view>

namespace CaledonEngine
{
	class EngineContext;

	/*---------------------------------------------------------------------------------------------------
	| InputSubsystem
	| ------------------------------------
	| Role:
	|	Serves as the engine's input processing subsystem, bridging the platform input backend with the
	|	engine's InputActions system.
	|
	| Responsibility:
	|	Processes platform input events each frame, evaluates the bindings of enabled InputActions, and
	|	updates their states across enabled InputActionMaps. Handles OS quit requests by either invoking
	|	a configured quit handler or requesting engine shutdown. Manages the lifecycle of the platform
	|	input backend and provides access to the active InputActions supplied by the game module.
	|	Also processes any extra InputActions the host adds (e.g. PacMan's debug scene keys), after
	|	the game module's.
	---------------------------------------------------------------------------------------------------*/
	class InputSubsystem : public ISubsystem, public IUpdatable
	{
	private:
		std::unique_ptr<Input> m_pInputAPI;												// The platform backend that reads the keyboard and mouse
		InputActions* m_pInputActions;													// Non-owning pointer to the active InputActions (set by the game module)
		std::vector<InputActions*> m_extraInputActions;									// Non-owning pointers to InputActions the host added (processed after the module's)
		EngineContext* m_pContext;														// Non-owning pointer to the EngineContext, set in Initialize
		std::function<void()> m_quitHandler;											// Called instead of RequestQuit when the OS asks to quit (empty = quit at once)
		bool m_isActionInputEnabled;													// Whether the actions read the keyboard and mouse (off: every action reads as released)

		void ProcessInputActions();														// Processes every action in every enabled InputActionMap
		void ProcessInputActions(InputActions* pInputActions);							// Processes every action in one InputActions' enabled InputActionMaps
		void ProcessAction(InputAction* pAction);										// Reads an action's bindings and passes its value to the action
		float CalculateAxisValue(InputAction* pAction);									// Combines an action's positive and negative bindings into a value in [-1, 1]

	public:
		static constexpr std::string_view kName = "Input";								// Unique name used for registration and lookup

		InputSubsystem();																// Constructor
		~InputSubsystem() override = default;											// Destructor
		InputSubsystem(const InputSubsystem&) = delete;									// Prevent copy-construction
		InputSubsystem& operator=(const InputSubsystem&) = delete;						// Prevent copy-assignment
		InputSubsystem(InputSubsystem&&) = delete;										// Prevent move-construction
		InputSubsystem& operator=(InputSubsystem&&) = delete;							// Prevent move-assignment

		std::string_view Name() const noexcept override;								// Returns the Subsystem's name
		bool Initialize(EngineContext& context) override;								// Starts the platform input backend
		void Shutdown() noexcept override;												// Shuts down the platform input backend
		void Update(float deltaTime) override;											// Processes events and requests a quit when the OS asks for one

		bool ProcessEvents();															// Processes events and actions; returns true if a quit was requested

		void SetInputActions(InputActions* pInputActions);								// Sets the InputActions to process
		void AddInputActions(InputActions* pInputActions);								// Adds more InputActions to process
		void RemoveInputActions(InputActions* pInputActions);							// Stops processing InputActions added with AddInputActions
		void SetQuitHandler(std::function<void()> handler);								// Handles OS quit requests instead of quitting at once
		void SetActionInputEnabled(bool isEnabled);										// Enables or disables whether actions read the keyboard and mouse
		bool IsActionInputEnabled() const noexcept;										// Checks if the actions read the keyboard and mouse

		Input* GetInputAPI() const;														// Returns the platform input backend
		InputActions* GetInputActions() const;											// Returns the active InputActions
	};
}