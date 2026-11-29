/*------------------------------
| File: SceneSubsystem.cpp
| Author: Chandler Mays
------------------------------*/
#include "SceneSubsystem.h"

#include "Systems/Scene/Scene.h"
#include "Systems/Engine/EngineContext.h"
#include "Systems/Engine/LoggingSubsystem.h"
#include "Systems/Physics/Physics2DSubsystem.h"

#include <algorithm>
#include <format>

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*------------------------------------------------------------------------
| --- Constructor: Constructs the SceneSubsystem with default values --- |
------------------------------------------------------------------------*/
CaledonEngine::SceneSubsystem::SceneSubsystem()
	: m_pCurrentScene{ nullptr }
	, m_pContext{ nullptr }
	, m_pPhysics2D{ nullptr }
	, m_projectGravity{}
{ }

/*-------------------------------------------------------
| --- Destructor: Cleans up any allocated resources --- |
-------------------------------------------------------*/
CaledonEngine::SceneSubsystem::~SceneSubsystem()
{
	Shutdown();
}

/*--------------------------------------------
| --- Name: Returns the Subsystem's name --- |
--------------------------------------------*/
std::string_view CaledonEngine::SceneSubsystem::Name() const noexcept
{
	return kName;
}

/*----------------------------------------------------------------------
| --- Initialize: Caches dependencies and initializes owned Scenes --- |
----------------------------------------------------------------------*/
bool CaledonEngine::SceneSubsystem::Initialize(EngineContext& context)
{
	m_pContext = &context;
	m_pPhysics2D = context.Get<Physics2DSubsystem>();

	// Without a project, the gravity the physics settings had at startup is the project's gravity
	if (!m_projectGravity && m_pPhysics2D)
	{
		m_projectGravity = m_pPhysics2D->Settings().gravity;
	}

	for (const auto& pScene : m_pScenes)
	{
		if (!InitializeScene(*pScene))
			return false;
	}

	ApplyCurrentSceneGravity();
	return true;
}

/*-----------------------------------------------------------------
| --- Shutdown: Unloads all Scenes and clears cached pointers --- |
-----------------------------------------------------------------*/
void CaledonEngine::SceneSubsystem::Shutdown() noexcept
{
	UnloadAllScenes();
	m_pContext = nullptr;
	m_pPhysics2D = nullptr;
}

/*-----------------------------------------------------------------------
| --- Update: Updates the current Scene and flushes pending changes --- |
-----------------------------------------------------------------------*/
void CaledonEngine::SceneSubsystem::Update(float deltaTime)
{
	// Only Play updates the Scene's Components; in Edit and Paused nothing moves, so a save keeps the authored values
	const bool isSimulating = (m_pContext != nullptr && m_pContext->IsSimulating());
	if (isSimulating && m_pCurrentScene != nullptr && m_pCurrentScene->IsActive())
	{
		m_pCurrentScene->Update(deltaTime);
	}

	// Flush runs in every state, so the Editor's additions and deletions still go through
	for (const auto& pScene : m_pScenes)
	{
		if (pScene)
		{
			pScene->FlushPendingChanges();
		}
	}
}

/*-----------------------------------------------
| --- UnloadAllScenes: Destroys every Scene --- |
-----------------------------------------------*/
void CaledonEngine::SceneSubsystem::UnloadAllScenes()
{
	m_pScenes.clear();
	m_pCurrentScene = nullptr;
}

/*--------------------------------------------------------------
| --- AddScene: Takes ownership of and initializes a Scene --- |
--------------------------------------------------------------*/
bool CaledonEngine::SceneSubsystem::AddScene(std::unique_ptr<Scene> pScene)
{
	if (!pScene)
		return false;

	if (m_pContext != nullptr && !InitializeScene(*pScene))
		return false;

	const bool becomesCurrent = (m_pCurrentScene == nullptr);
	if (becomesCurrent)
	{
		m_pCurrentScene = pScene.get();
	}

	m_pScenes.emplace_back(std::move(pScene));

	if (becomesCurrent)
	{
		ApplyCurrentSceneGravity();
	}
	return true;
}

/*-----------------------------------------------
| --- RemoveScene: Destroys the given Scene --- |
-----------------------------------------------*/
void CaledonEngine::SceneSubsystem::RemoveScene(Scene* pScene)
{
	if (pScene == nullptr)
		return;

	if (m_pCurrentScene == pScene)
	{
		m_pCurrentScene = nullptr;
	}

	m_pScenes.erase(std::remove_if(m_pScenes.begin(), m_pScenes.end(),
		[pScene](const std::unique_ptr<Scene>& p) { return p.get() == pScene; }), m_pScenes.end());
}

/*----------------------------------------------------
| --- GetCurrentScene: Returns the current Scene --- |
----------------------------------------------------*/
CaledonEngine::Scene* CaledonEngine::SceneSubsystem::GetCurrentScene() const
{
	return m_pCurrentScene;
}

/*---------------------------------------------------------------
| --- SetCurrentScene: Sets the current Scene if it's owned --- |
---------------------------------------------------------------*/
void CaledonEngine::SceneSubsystem::SetCurrentScene(Scene* pScene)
{
	if (GetSceneIndex(pScene) != -1)
	{
		m_pCurrentScene = pScene;
		ApplyCurrentSceneGravity();
	}
}

/*----------------------------------------------------------------------
| --- GetSceneIndex: Returns the Scene's index, or -1 if not found --- |
----------------------------------------------------------------------*/
int CaledonEngine::SceneSubsystem::GetSceneIndex(Scene* pScene) const
{
	if (!pScene)
		return -1;

	for (int i = 0; i < static_cast<int>(m_pScenes.size()); ++i)
	{
		if (m_pScenes[i].get() == pScene)
			return i;
	}

	return -1;
}

/*--------------------------------------------------------------------------------------------
| --- SetProjectGravity: Sets the gravity of Scenes without their own, and re-applies it --- |
--------------------------------------------------------------------------------------------*/
void CaledonEngine::SceneSubsystem::SetProjectGravity(const Vector2f& gravity)
{
	m_projectGravity = gravity;
	ApplyCurrentSceneGravity();
}

/*----------------------------------------------------------------------------
| --- GetProjectGravity: Returns the gravity of Scenes without their own --- |
----------------------------------------------------------------------------*/
CaledonEngine::Vector2f CaledonEngine::SceneSubsystem::GetProjectGravity() const
{
	if (m_projectGravity)
		return *m_projectGravity;

	return m_pPhysics2D ? m_pPhysics2D->Settings().gravity : Vector2f{};
}

/*-------------------------------------------------------------------------------------------------------
| --- ApplyCurrentSceneGravity: Applies the current Scene's gravity override, or the project's when --- |
| ---                           it has none (call again after changing the override)                --- |
-------------------------------------------------------------------------------------------------------*/
void CaledonEngine::SceneSubsystem::ApplyCurrentSceneGravity()
{
	if (m_pPhysics2D == nullptr || m_pCurrentScene == nullptr)
		return;

	const std::optional<Vector2f>& sceneGravity = m_pCurrentScene->GetGravityOverride();
	m_pPhysics2D->SetGravity(sceneGravity ? *sceneGravity : GetProjectGravity());
}



/*------------------------------------
| --- Private Method Definitions --- |
------------------------------------*/
/*---------------------------------------------------------------------
| --- InitializeScene: Assigns 2D physics and initializes a Scene --- |
---------------------------------------------------------------------*/
bool CaledonEngine::SceneSubsystem::InitializeScene(Scene& scene)
{
	scene.SetPhysicsScene2D(m_pPhysics2D ? &m_pPhysics2D->GetDefaultPhysicsScene() : nullptr);

	if (!scene.Initialize())
	{
		CE_LOG(*m_pContext, LogLevel::Error, "Scene", std::format("Scene '{}' failed to initialize", scene.GetName()));
		return false;
	}
	return true;
}