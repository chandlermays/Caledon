/*------------------------------
| File: PacmanModule.cpp
| Author: Chandler Mays
------------------------------*/
#include "CaledonEngine/Systems/Module/ModuleInterface.h"
#include "CaledonEngine/Systems/Reflection/ComponentTypeDescriptor.h"

#include "Components/PacmanController.h"
#include "Components/MovementComponent.h"
#include "Components/SandboxLauncher.h"
#include "Input/PacmanInputActions.h"

#include <memory>

/*--------------------------------------------------------------------------------------------------
| Module: PacMan Game Module
| ------------------------------------
| Role:
|	Provides the module interface through which the PacMan game integrates with CaledonEngine.
|
| Responsibility:
|	Reports the module interface version and registers the game's Components (MovementComponent,
|	PacmanController and the temporary SandboxLauncher) and their Editor
|	descriptors with the engine. Creates and initializes the shared PacmanInputActions instance,
|	provides it to newly created PacmanControllers, and exposes it to the engine through the
|	module host. Releases the shared input actions when registration fails or the module unloads.
--------------------------------------------------------------------------------------------------*/
namespace
{
	std::shared_ptr<PacmanModule::PacmanInputActions> g_pInputActions;								// The game's InputActions, shared by every PacmanController

	/*----------------------------------------------------------------------------------
	| --- CreateMovementComponent: Creates a MovementComponent with PacMan's speed --- |
	----------------------------------------------------------------------------------*/
	CaledonEngine::Component* CreateMovementComponent()
	{
		auto* pMovement = new PacmanModule::MovementComponent();
		pMovement->SetSpeed(2.5f);				// Units per second (250 pixels at 100 pixels per unit)
		return pMovement;
	}

	/*-------------------------------------------------------------------------------------------------------
	| --- DescribeMovementComponent: Describes MovementComponent's properties for the Editor and scenes --- |
	-------------------------------------------------------------------------------------------------------*/
	void DescribeMovementComponent(CaledonEngine::ComponentTypeDescriptor& descriptor)
	{
		using PacmanModule::MovementComponent;

		CaledonEngine::ComponentTypeBuilder<MovementComponent> builder{ descriptor };
		builder.Category("PacMan");
		builder.Property<float>("Speed", &MovementComponent::GetSpeed, &MovementComponent::SetSpeed).Min(0.0f).Step(1.0f)
			.Tooltip("In units per second");
		builder.Property<CaledonEngine::Vector2f>("Direction", &MovementComponent::GetDirection, &MovementComponent::SetDirection).Range(-1.0f, 1.0f)
			.Tooltip("The PacmanController sets this from the input");
	}

	/*----------------------------------------------------------------------------------
	| --- CreateSandboxLauncher: Creates a SandboxLauncher at rest (TEMPORARY, M5) --- |
	----------------------------------------------------------------------------------*/
	CaledonEngine::Component* CreateSandboxLauncher()
	{
		return new PacmanModule::SandboxLauncher();
	}

	/*---------------------------------------------------------------------------------------------------
	| --- DescribeSandboxLauncher: Describes SandboxLauncher's properties for the Editor and scenes --- |
	---------------------------------------------------------------------------------------------------*/
	void DescribeSandboxLauncher(CaledonEngine::ComponentTypeDescriptor& descriptor)
	{
		using PacmanModule::SandboxLauncher;
		CaledonEngine::ComponentTypeBuilder<SandboxLauncher> builder{ descriptor };
		builder.Category("PacMan");
		builder.Property<CaledonEngine::Vector2f>("Velocity", &SandboxLauncher::GetVelocity, &SandboxLauncher::SetVelocity).Step(0.1f)
			.Tooltip("Set on the RigidBody2D on the first Update in Play, in units per second (TEMPORARY: Sandbox scenes only)");
	}

	/*---------------------------------------------------------------------------------------------
	| --- CreatePacmanController: Creates a PacmanController wired to the game's InputActions --- |
	---------------------------------------------------------------------------------------------*/
	CaledonEngine::Component* CreatePacmanController()
	{
		auto* pController = new PacmanModule::PacmanController();
		pController->SetInputActions(g_pInputActions);
		return pController;
	}
}

/*---------------------------------------------------------------------------------------------------
| --- CaledonModule_GetVersion: Reports the module interface version this module was built with --- |
---------------------------------------------------------------------------------------------------*/
CALEDON_MODULE_API std::uint32_t CaledonModule_GetVersion()
{
	return CaledonEngine::ModuleInterface::kVersion;
}

/*--------------------------------------------------------------------------------------------------
| --- CaledonModule_Register: Registers the game's Components and InputActions with the engine --- |
--------------------------------------------------------------------------------------------------*/
CALEDON_MODULE_API bool CaledonModule_Register(const CaledonEngine::ModuleInterface::Host* pHost)
{
	if (!pHost || pHost->version != CaledonEngine::ModuleInterface::kVersion)
		return false;

	g_pInputActions = std::make_shared<PacmanModule::PacmanInputActions>();
	g_pInputActions->Initialize();

	if (!pHost->RegisterComponent(pHost->user, "MovementComponent", &CreateMovementComponent, &DescribeMovementComponent)
		|| !pHost->RegisterComponent(pHost->user, "PacmanController", &CreatePacmanController, nullptr)
		|| !pHost->RegisterComponent(pHost->user, "SandboxLauncher", &CreateSandboxLauncher, &DescribeSandboxLauncher))		// TEMPORARY (Milestone 5)
	{
		g_pInputActions.reset();
		return false;
	}

	pHost->SetInputActions(pHost->user, g_pInputActions.get());
	return true;
}

/*--------------------------------------------------------------------
| --- CaledonModule_Unregister: Releases the game's InputActions --- |
--------------------------------------------------------------------*/
CALEDON_MODULE_API void CaledonModule_Unregister(const CaledonEngine::ModuleInterface::Host*)
{
	g_pInputActions.reset();
}
