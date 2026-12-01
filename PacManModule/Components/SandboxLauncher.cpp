/*------------------------------
| File: SandboxLauncher.cpp
| Author: Chandler Mays
------------------------------*/
#include "SandboxLauncher.h"

#include "CaledonEngine/Systems/Physics/Components/RigidBody2D.h"

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*-------------------------------------------------------------------------
| --- Constructor: Constructs the SandboxLauncher with default values --- |
-------------------------------------------------------------------------*/
PacmanModule::SandboxLauncher::SandboxLauncher()
	: Component()
	, m_velocity{ 0.0f, 0.0f }
	, m_hasLaunched{ false }
{ }

/*-------------------------------------------------------------
| --- GetTypeName: Returns the type name of the Component --- |
-------------------------------------------------------------*/
const std::string& PacmanModule::SandboxLauncher::GetTypeName() const
{
	static const std::string typeName = "SandboxLauncher";
	return typeName;
}

/*-------------------------------------------------------------------------------------------------
| --- Update: On the first Update (Play only), sets the velocity on the RigidBody2D, wherever --- |
| ---         it is in the component list. Later Updates do nothing                           --- |
-------------------------------------------------------------------------------------------------*/
void PacmanModule::SandboxLauncher::Update([[maybe_unused]] float deltaTime)
{
	if (m_hasLaunched)
		return;

	m_hasLaunched = true;
	if (CaledonEngine::RigidBody2D* pBody = GetComponent<CaledonEngine::RigidBody2D>())
	{
		pBody->SetLinearVelocity(m_velocity);
	}
}

/*--------------------------------------------------------
| --- GetVelocity: Returns the velocity to launch at --- |
--------------------------------------------------------*/
const CaledonEngine::Vector2f& PacmanModule::SandboxLauncher::GetVelocity() const
{
	return m_velocity;
}

/*-----------------------------------------------------
| --- SetVelocity: Sets the velocity to launch at --- |
-----------------------------------------------------*/
void PacmanModule::SandboxLauncher::SetVelocity(const CaledonEngine::Vector2f& velocity)
{
	m_velocity = velocity;
}