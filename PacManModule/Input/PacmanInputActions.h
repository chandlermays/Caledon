/*------------------------------
| File: PacmanInputActions.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include "CaledonEngine/Systems/Input/InputActions.h"

namespace PacmanModule
{
	/*--------------------------------------------------------------------------------------------------
	| PacmanInputActions
	| ------------------------------------
	| Role:
	|	Defines the input action maps and bindings used by the PacMan game.
	|
	| Responsibility:
	|	Creates and configures the Gameplay action map with horizontal and vertical movement actions.
	|	Binds keyboard controls for WASD and arrow-key movement, using axis-based input values to
	|	represent positive and negative directions. Reuses an existing Gameplay action map when
	|	available, prevents duplicate initialization, and provides access to the configured map
	|	for gameplay Components to subscribe to its actions.
	--------------------------------------------------------------------------------------------------*/
	class PacmanInputActions : public CaledonEngine::InputActions
	{
	private:
		CaledonEngine::InputActionMap* m_pGameplayActionMap;									// Non-owning pointer to the map of in-game actions (movement, etc.)

		void ConfigureGameplayMap();															// Creates the gameplay actions and their bindings

	public:
		PacmanInputActions();																	// Constructor
		~PacmanInputActions() = default;														// Destructor
		PacmanInputActions(const PacmanInputActions&) = delete;									// Prevent copy-construction
		PacmanInputActions& operator=(const PacmanInputActions&) = delete;						// Prevent copy-assignment
		PacmanInputActions(PacmanInputActions&&) = delete;										// Prevent move-construction
		PacmanInputActions& operator=(PacmanInputActions&&) = delete;							// Prevent move-assignment

		void Initialize();																		// Builds every action map

		CaledonEngine::InputActionMap* GetGameplayActionMap() const;							// Returns the gameplay action map
	};
}