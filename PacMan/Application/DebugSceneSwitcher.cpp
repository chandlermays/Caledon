/*------------------------------
| File: DebugSceneSwitcher.cpp
| Author: Chandler Mays
------------------------------*/
#include "DebugSceneSwitcher.h"

#include "CaledonEngine/Systems/Engine/EngineContext.h"
#include "CaledonEngine/Systems/Engine/LoggingSubsystem.h"
#include "CaledonEngine/Systems/Input/InputAction.h"
#include "CaledonEngine/Systems/Input/InputActionMap.h"
#include "CaledonEngine/Systems/Input/InputActions.h"
#include "CaledonEngine/Systems/Input/InputSubsystem.h"
#include "CaledonEngine/Systems/Module/ComponentRegistry.h"
#include "CaledonEngine/Systems/Scene/Scene.h"
#include "CaledonEngine/Systems/Scene/SceneSerializer.h"
#include "CaledonEngine/Systems/Scene/SceneSubsystem.h"
#include "CaledonEngine/Systems/Window/Window.h"
#include "CaledonEngine/Systems/Window/WindowSubsystem.h"

#include <algorithm>
#include <array>
#include <string>
#include <utility>

namespace
{
	constexpr const char* kActionMapName = "Debug";
	constexpr const char* kActionPrefix = "LoadScene";											// LoadScene1..LoadScene9

	// The key for each scene, in manifest order
	constexpr std::array<CaledonEngine::KeyCode, 9> kSceneKeys
	{
		CaledonEngine::KeyCode::k1, CaledonEngine::KeyCode::k2, CaledonEngine::KeyCode::k3,
		CaledonEngine::KeyCode::k4, CaledonEngine::KeyCode::k5, CaledonEngine::KeyCode::k6,
		CaledonEngine::KeyCode::k7, CaledonEngine::KeyCode::k8, CaledonEngine::KeyCode::k9
	};
}

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*-------------------------------------------------------------------------------
| --- Constructor: Constructs the DebugSceneSwitcher for a project's scenes --- |
-------------------------------------------------------------------------------*/
Game::DebugSceneSwitcher::DebugSceneSwitcher(CaledonEngine::Project project)
	: m_project{ std::move(project) }
	, m_pContext{ nullptr }
	, m_pInputActions{ nullptr }
	, m_pScene{ nullptr }
	, m_sceneIndex{ -1 }
	, m_requestedIndex{ -1 }
{ }

/*-------------------------------------------------------------------------------
| --- Destructor: Removes the scene keys if Shutdown hasn't already done it --- |
-------------------------------------------------------------------------------*/
Game::DebugSceneSwitcher::~DebugSceneSwitcher()
{
	Shutdown();
}

/*--------------------------------------------
| --- Name: Returns the Subsystem's name --- |
--------------------------------------------*/
std::string_view Game::DebugSceneSwitcher::Name() const noexcept
{
	return kName;
}

/*-------------------------------------------------------------------------------------------------
| --- Initialize: Logs the manifest's warnings, adds a LoadScene action for each scene (up to --- |
| ---             9) to the InputSubsystem and loads the first scene. Fails if it can't load  --- |
-------------------------------------------------------------------------------------------------*/
bool Game::DebugSceneSwitcher::Initialize(CaledonEngine::EngineContext& context)
{
	using namespace CaledonEngine;

	InputSubsystem* pInput = context.Get<InputSubsystem>();
	if (!context.Get<SceneSubsystem>() || !context.Get<ComponentRegistry>() || !pInput)
	{
		CE_LOG(context, LogLevel::Error, "DebugSceneSwitcher", "Needs the Input, Scene and ComponentRegistry subsystems. Register it after them");
		return false;
	}

	m_pContext = &context;

	for (const std::string& warning : m_project.GetWarnings())
	{
		CE_LOG(context, LogLevel::Warning, "DebugSceneSwitcher", "{}: {}", m_project.GetManifestPath().filename().string(), warning);
	}

	// One button action per scene key
	m_pInputActions = std::make_unique<InputActions>("DebugSceneSwitcher");
	m_pInputActions->AddActionMap(kActionMapName);
	InputActionMap* pActionMap = m_pInputActions->GetActionMapByName(kActionMapName);
	const int sceneCount = std::min(static_cast<int>(m_project.GetScenes().size()), kMaxSceneKeys);
	for (int i = 0; pActionMap && i < sceneCount; ++i)
	{
		const std::string actionName = kActionPrefix + std::to_string(i + 1);
		pActionMap->AddAction(actionName, ActionType::kButton);
		if (InputAction* pAction = pActionMap->GetActionByName(actionName))
		{
			pAction->AddBinding(kSceneKeys[static_cast<std::size_t>(i)]);
			pAction->OnPerformed(this, &DebugSceneSwitcher::OnLoadScene);
		}
	}
	// An InputActionMap starts disabled, and the InputSubsystem skips disabled maps
	if (pActionMap)
	{
		pActionMap->Enable();
	}
	pInput->AddInputActions(m_pInputActions.get());

	return LoadScene(0);
}

/*---------------------------------------------------------------------------
| --- Shutdown: Removes the scene keys (the SceneSubsystem owns scenes) --- |
---------------------------------------------------------------------------*/
void Game::DebugSceneSwitcher::Shutdown() noexcept
{
	if (m_pContext && m_pInputActions)
	{
		if (CaledonEngine::InputSubsystem* pInput = m_pContext->Get<CaledonEngine::InputSubsystem>())
		{
			pInput->RemoveInputActions(m_pInputActions.get());
		}
	}

	m_pInputActions.reset();
	m_pScene = nullptr;
	m_sceneIndex = -1;
	m_requestedIndex = -1;
	m_pContext = nullptr;
}

/*--------------------------------------------------------------------------------------------------
| --- Update: Loads the scene a key asked for. The key's callback only records the request, so --- |
| ---         the switch happens here, outside the InputSubsystem's pass over the actions      --- |
--------------------------------------------------------------------------------------------------*/
void Game::DebugSceneSwitcher::Update([[maybe_unused]] float deltaTime)
{
	if (m_requestedIndex < 0)
		return;

	const int index = m_requestedIndex;
	m_requestedIndex = -1;
	LoadScene(index);
}

/*------------------------------------
| --- Private Method Definitions --- |
------------------------------------*/
/*--------------------------------------------------------------------------------------------------
| --- LoadScene: Loads the manifest's scene at index (resolved against the manifest's folder), --- |
| ---            makes it current and only then removes the old one, so a failed load leaves   --- |
| ---            the old scene playing. Loading the playing scene's index reloads it           --- |
--------------------------------------------------------------------------------------------------*/
bool Game::DebugSceneSwitcher::LoadScene(int index)
{
	using namespace CaledonEngine;

	const std::vector<AssetPath>& scenes = m_project.GetScenes();
	if (index < 0 || index >= static_cast<int>(scenes.size()))
		return false;

	SceneSubsystem* pScenes = m_pContext->Get<SceneSubsystem>();
	SceneSerializer serializer{ *m_pContext->Get<ComponentRegistry>(), m_pContext->Get<LoggingSubsystem>() };
	serializer.SetAssetRoot(m_project.GetRootDirectory());

	const AssetPath& path = scenes[static_cast<std::size_t>(index)];
	std::unique_ptr<Scene> pScene = serializer.LoadFromFile(m_project.Resolve(path));
	if (!pScene)
	{
		CE_LOG(*m_pContext, LogLevel::Error, "DebugSceneSwitcher", "'{}' could not be loaded (see the warnings above)", path.GetString());
		return false;
	}

	Scene* pNewScene = pScene.get();
	if (!pScenes->AddScene(std::move(pScene)))
	{
		CE_LOG(*m_pContext, LogLevel::Error, "DebugSceneSwitcher", "'{}' failed to initialize", path.GetString());
		return false;
	}

	// New first, then current, then the old one goes: the physics never points at a destroyed scene
	pScenes->SetCurrentScene(pNewScene);
	if (m_pScene)
	{
		pScenes->RemoveScene(m_pScene);
	}

	m_pScene = pNewScene;
	m_sceneIndex = index;

	if (WindowSubsystem* pWindows = m_pContext->Get<WindowSubsystem>(); pWindows && pWindows->GetWindow())
	{
		pWindows->GetWindow()->SetTitle(m_project.GetName() + " - " + pNewScene->GetName());
	}

	CE_LOG(*m_pContext, LogLevel::Display, "DebugSceneSwitcher", "Playing '{}' (key {})", path.GetString(), index + 1);
	return true;
}

/*---------------------------------------------------------------------------------------------------
| --- OnLoadScene: A LoadScene action was pressed: its number (LoadScene1 = the first scene) is --- |
| ---              remembered and loaded in Update                                              --- |
---------------------------------------------------------------------------------------------------*/
void Game::DebugSceneSwitcher::OnLoadScene(const CaledonEngine::Context& context)
{
	if (!context.m_pAction)
		return;

	const std::string& name = context.m_pAction->GetName();
	const std::string prefix{ kActionPrefix };
	if (name.size() > prefix.size() && name.compare(0, prefix.size(), prefix) == 0)
	{
		m_requestedIndex = std::stoi(name.substr(prefix.size())) - 1;
	}
}