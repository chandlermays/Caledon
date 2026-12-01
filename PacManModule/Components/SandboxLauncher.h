/*------------------------------
| File: SandboxLauncher.h
| Author: Chandler Mays
------------------------------*/
#pragma once

#include "CaledonEngine/Systems/Scene/Component.h"
#include "CaledonEngine/Utilities/Math/Vector2.h"

namespace PacmanModule
{
	/*--------------------------------------------------------------------------------------------------
	| SandboxLauncher
	| ------------------------------------
	| Role:
	|	Launches its GameObject's RigidBody2D at a velocity set in the scene file, for the Sandbox
	|	scenes. TEMPORARY (Milestone 5): deleted with the Sandbox scenes after this milestone (once
	|	Component::Start exists, game scripts will do this in Start).
	|
	| Responsibility:
	|	Stores a velocity in units per second and sets it on the RigidBody2D once, on its first
	|	Update (Play only), so it doesn't depend on the RigidBody2D's place in the component list. A
	|	RigidBody2D's own velocity is runtime state and is never saved in scenes, so this is how
	|	Sandbox 5 starts its ball moving. The first fixed step of a frame runs before Update, so the
	|	launch comes one fixed step after the scene starts. Does nothing without a RigidBody2D.
	--------------------------------------------------------------------------------------------------*/
	class SandboxLauncher : public CaledonEngine::Component
	{
	private:
		CaledonEngine::Vector2f m_velocity;															// The velocity to launch at, in units per second
		bool m_hasLaunched;																			// Whether the first Update has set it

	public:
		SandboxLauncher();																			// Constructor
		~SandboxLauncher() override = default;														// Destructor
		SandboxLauncher(const SandboxLauncher&) = delete;											// Prevent copy-construction
		SandboxLauncher& operator=(const SandboxLauncher&) = delete;								// Prevent copy-assignment
		SandboxLauncher(SandboxLauncher&&) = delete;												// Prevent move-construction
		SandboxLauncher& operator=(SandboxLauncher&&) = delete;										// Prevent move-assignment

		const std::string& GetTypeName() const override;											// Returns the type name of the Component
		void Update(float deltaTime) override;														// Sets the velocity on the RigidBody2D, once

		const CaledonEngine::Vector2f& GetVelocity() const;											// Returns the velocity to launch at
		void SetVelocity(const CaledonEngine::Vector2f& velocity);									// Sets the velocity to launch at
	};
}