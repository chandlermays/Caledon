/*------------------------------
| File: SceneSubsystem.cpp
| Author: Chandler Mays
------------------------------*/
#include "SceneSubsystem.h"

#include "Systems/Scene/Scene.h"
#include "Systems/Engine/EngineContext.h"
#include "Systems/Engine/LoggingSubsystem.h"
#include "Systems/Module/ComponentRegistry.h"
#include "Systems/Physics/Physics2DSubsystem.h"
#include "Systems/Scene/SceneSerializer.h"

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
| --- Name: Returns the subsystem's name --- |
--------------------------------------------*/
std::string_view CaledonEngine::SceneSubsystem::Name() const noexcept
{
	return kName;
}

/*--------------------------------------------------------------------------------------------------------
| --- Initialize: Finds the physics subsystem, initializes the Scenes, and activates the current one --- |
--------------------------------------------------------------------------------------------------------*/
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

	ActivateCurrentScene();
	return true;
}

/*--------------------------------------------------------------------------
| --- Shutdown: Unloads every Scene and releases the engine references --- |
--------------------------------------------------------------------------*/
void CaledonEngine::SceneSubsystem::Shutdown() noexcept
{
	UnloadAllScenes();
	m_pContext = nullptr;
	m_pPhysics2D = nullptr;
}

/*-------------------------------------------------------------------------------------------------------
| --- Update: Updates the current Scene while simulating, and flushes every Scene's pending changes --- |
-------------------------------------------------------------------------------------------------------*/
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

/*----------------------------------------------------------------------------
| --- UnloadAllScenes: Clears the current Scene and destroys every Scene --- |
----------------------------------------------------------------------------*/
void CaledonEngine::SceneSubsystem::UnloadAllScenes()
{
	// The physics stops pointing at a Scene's PhysicsScene2D before the Scene (its owner) is destroyed
	m_pCurrentScene = nullptr;
	ActivateCurrentScene();
	m_pScenes.clear();
}

/*----------------------------------------------------------------------------
| --- AddScene: Takes ownership of a Scene, making it current if none is --- |
----------------------------------------------------------------------------*/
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
		ActivateCurrentScene();
	}
	return true;
}

/*-------------------------------------------------------------------------
| --- RemoveScene: Destroys a Scene, clearing it as current if it was --- |
-------------------------------------------------------------------------*/
void CaledonEngine::SceneSubsystem::RemoveScene(Scene* pScene)
{
	if (pScene == nullptr)
		return;

	if (m_pCurrentScene == pScene)
	{
		m_pCurrentScene = nullptr;
		ActivateCurrentScene();
	}

	m_pScenes.erase(std::remove_if(m_pScenes.begin(), m_pScenes.end(),
		[pScene](const std::unique_ptr<Scene>& p) { return p.get() == pScene; }), m_pScenes.end());
}

/*-----------------------------------------------------------------------------------------------
| --- LoadScene: Loads a scene file (checking its AssetPaths against assetRoot) through the --- |
| ---            ComponentRegistry, makes it current and only then removes the old current  --- |
| ---            Scene, so a failed load leaves the old one playing. Needs Initialize first --- |
-----------------------------------------------------------------------------------------------*/
CaledonEngine::Scene* CaledonEngine::SceneSubsystem::LoadScene(const std::filesystem::path& sceneFile, const std::filesystem::path& assetRoot)
{
	const ComponentRegistry* pRegistry = m_pContext ? m_pContext->Get<ComponentRegistry>() : nullptr;
	if (!pRegistry)
	{
		if (m_pContext)
			CE_LOG(*m_pContext, LogLevel::Error, "Scene", "LoadScene needs the ComponentRegistry. Register it before the SceneSubsystem");
		return nullptr;
	}

	SceneSerializer serializer{ *pRegistry, m_pContext->Get<LoggingSubsystem>() };
	serializer.SetAssetRoot(assetRoot);

	std::unique_ptr<Scene> pScene = serializer.LoadFromFile(sceneFile);
	if (!pScene)
	{
		CE_LOG(*m_pContext, LogLevel::Error, "Scene", "'{}' could not be loaded (see the warnings above)", sceneFile.filename().string());
		return nullptr;
	}

	Scene* pNewScene = pScene.get();
	if (!AddScene(std::move(pScene)))
	{
		CE_LOG(*m_pContext, LogLevel::Error, "Scene", "'{}' failed to initialize", sceneFile.filename().string());
		return nullptr;
	}

	// New first, then current, then the old one goes: the physics never points at a destroyed Scene
	Scene* pOldScene = m_pCurrentScene;
	SetCurrentScene(pNewScene);
	if (pOldScene && pOldScene != pNewScene)
	{
		RemoveScene(pOldScene);
	}

	return pNewScene;
}

/*----------------------------------------------------------------
| --- GetCurrentScene: Returns the current Scene, or nullptr --- |
----------------------------------------------------------------*/
CaledonEngine::Scene* CaledonEngine::SceneSubsystem::GetCurrentScene() const
{
	return m_pCurrentScene;
}

/*------------------------------------------------------------------------
| --- SetCurrentScene: Makes an owned Scene current and activates it --- |
------------------------------------------------------------------------*/
void CaledonEngine::SceneSubsystem::SetCurrentScene(Scene* pScene)
{
	if (GetSceneIndex(pScene) != -1)
	{
		m_pCurrentScene = pScene;
		ActivateCurrentScene();
	}
}

/*--------------------------------------------------------------
| --- GetSceneIndex: Returns an owned Scene's index, or -1 --- |
--------------------------------------------------------------*/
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

/*---------------------------------------------------------------------------------------------------------
| --- SetProjectGravity: Sets the project's default gravity and reapplies the current Scene's gravity --- |
---------------------------------------------------------------------------------------------------------*/
void CaledonEngine::SceneSubsystem::SetProjectGravity(const Vector2f& gravity)
{
	m_projectGravity = gravity;
	ApplyCurrentSceneGravity();
}

/*-----------------------------------------------------------------------------------------------------
| --- GetProjectGravity: Returns the project's gravity, or the physics settings' gravity if unset --- |
-----------------------------------------------------------------------------------------------------*/
CaledonEngine::Vector2f CaledonEngine::SceneSubsystem::GetProjectGravity() const
{
	if (m_projectGravity)
		return *m_projectGravity;

	return m_pPhysics2D ? m_pPhysics2D->Settings().gravity : Vector2f{};
}

/*----------------------------------------------------------------------------------------------------------
| --- ApplyCurrentSceneGravity: Applies the current Scene's gravity override, or the project's gravity --- |
----------------------------------------------------------------------------------------------------------*/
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
/*----------------------------------------------------------------------------------
| --- InitializeScene: Gives a Scene its own PhysicsScene2D and initializes it --- |
----------------------------------------------------------------------------------*/
bool CaledonEngine::SceneSubsystem::InitializeScene(Scene& scene)
{
	// Each Scene gets a PhysicsScene2D of its own (Unity: LocalPhysicsMode.Physics2D), so two loaded Scenes never collide
	if (m_pPhysics2D && scene.GetPhysicsScene2D() == nullptr)
	{
		scene.AdoptPhysicsScene2D(m_pPhysics2D->CreatePhysicsScene());
	}

	if (!scene.Initialize())
	{
		CE_LOG(*m_pContext, LogLevel::Error, "Scene", std::format("Scene '{}' failed to initialize", scene.GetName()));
		return false;
	}
	return true;
}

/*------------------------------------------------------------------------------------------------
| --- ActivateCurrentScene: Makes the current Scene's physics active and applies its gravity --- |
------------------------------------------------------------------------------------------------*/
void CaledonEngine::SceneSubsystem::ActivateCurrentScene()
{
	if (m_pPhysics2D == nullptr)
		return;

	m_pPhysics2D->SetActivePhysicsScene(m_pCurrentScene ? m_pCurrentScene->GetPhysicsScene2D() : nullptr);
	ApplyCurrentSceneGravity();
}