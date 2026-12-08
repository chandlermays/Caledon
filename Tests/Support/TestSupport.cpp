/*------------------------------
| File: TestSupport.cpp
| Author: Chandler Mays
------------------------------*/
#include "TestSupport.h"

#include "CaledonEngine/Systems/Engine/LoggingSubsystem.h"
#include "CaledonEngine/Systems/Module/ComponentRegistry.h"
#include "CaledonEngine/Systems/Physics/Physics2DSubsystem.h"
#include "CaledonEngine/Systems/Project/Project.h"
#include "CaledonEngine/Systems/Rendering/RenderingSubsystem.h"
#include "CaledonEngine/Systems/Scene/GameObject.h"
#include "CaledonEngine/Systems/Scene/Scene.h"
#include "CaledonEngine/Systems/Scene/SceneSubsystem.h"
#include "CaledonEngine/Systems/Scene/Transform.h"
#include "CaledonEngine/Utilities/FileSystem/PathText.h"

#include <gtest/gtest.h>

#include <random>
#include <system_error>

#ifndef CALEDON_TESTS_DIR
#error "CALEDON_TESTS_DIR must name the Tests folder (CaledonTests.vcxproj defines it)"
#endif

namespace
{
	/*--------------------------------------------------------------------------------
	| --- FindIn: Searches a GameObject and its children for a name, depth-first --- |
	--------------------------------------------------------------------------------*/
	CaledonEngine::GameObject* FindIn(CaledonEngine::GameObject& gameObject, std::string_view name)
	{
		if (gameObject.GetName() == name)
			return &gameObject;

		for (const auto& pChild : gameObject.GetChildren())
		{
			if (pChild)
			{
				if (CaledonEngine::GameObject* pFound = FindIn(*pChild, name))
					return pFound;
			}
		}
		return nullptr;
	}
}

/*-------------------------------------
| --- Public Function Definitions --- |
-------------------------------------*/
/*-------------------------------------------------------------------------------------------
| --- FixturePath: Returns a path inside Tests/Fixtures (CALEDON_TESTS_DIR is the Tests --- |
| ---              folder, set by the project file)                                     --- |
-------------------------------------------------------------------------------------------*/
std::filesystem::path CaledonTests::FixturePath(std::string_view relativePath)
{
	using CaledonEngine::PathText::FromText;
	return (FromText(CALEDON_TESTS_DIR) / "Fixtures" / FromText(std::string{ relativePath })).lexically_normal();
}

/*------------------------------------------------------------------------------------
| --- MakeObject: Adds a named GameObject to a Scene at a position (local to the --- |
| ---             parent)                                                        --- |
------------------------------------------------------------------------------------*/
CaledonEngine::GameObject* CaledonTests::MakeObject(CaledonEngine::Scene& scene, const std::string& name, const CaledonEngine::Vector2f& position, CaledonEngine::GameObject* pParent)
{
	auto pGameObject = std::make_unique<CaledonEngine::GameObject>();
	pGameObject->SetName(name);
	CaledonEngine::GameObject* pAdded = scene.AddGameObject(std::move(pGameObject), pParent);
	pAdded->GetTransform().SetLocalPosition(position);
	return pAdded;
}

/*-----------------------------------------------------------------------------------------
| --- FindByName: Returns the first GameObject with the name (searching children too) --- |
-----------------------------------------------------------------------------------------*/
CaledonEngine::GameObject* CaledonTests::FindByName(const CaledonEngine::Scene& scene, std::string_view name)
{
	for (const auto& pObject : scene.GetGameObjects())
	{
		if (pObject)
		{
			if (CaledonEngine::GameObject* pFound = FindIn(*pObject, name))
				return pFound;
		}
	}
	return nullptr;
}

/*-----------------------------------
| --- Public Method Definitions --- |
-----------------------------------*/
/*------------------------------------------------------------------------------
| --- TempFolder: Makes <temp>/CaledonTests/<suite>.<test>-<random>, empty --- |
------------------------------------------------------------------------------*/
CaledonTests::TempFolder::TempFolder()
{
	std::string name = "Test";
	if (const ::testing::TestInfo* pInfo = ::testing::UnitTest::GetInstance()->current_test_info())
		name = std::string{ pInfo->test_suite_name() } + "." + pInfo->name();

	std::random_device device;
	name += "-" + std::to_string(device() % 100000);

	std::error_code error;
	m_path = std::filesystem::temp_directory_path(error) / "CaledonTests" / name;
	std::filesystem::remove_all(m_path, error);
	if (!std::filesystem::create_directories(m_path, error))
		m_path.clear();
}

/*----------------------------------------------------------
| --- ~TempFolder: Removes the folder and its contents --- |
----------------------------------------------------------*/
CaledonTests::TempFolder::~TempFolder()
{
	std::error_code error;
	if (!m_path.empty())
		std::filesystem::remove_all(m_path, error);
}

/*----------------------------------------------------------
| --- ClearRecords: Forgets everything recorded so far --- |
----------------------------------------------------------*/
void CaledonTests::FakeRenderer::ClearRecords()
{
	log.clear();
	quads.clear();
	triangles.clear();
	circles.clear();
	rects.clear();
}

/*-------------------------------------------------------------------------
| --- CreateRenderTarget: Makes a FakeTexture of the size as a target --- |
-------------------------------------------------------------------------*/
std::shared_ptr<CaledonEngine::Texture> CaledonTests::FakeRenderer::CreateRenderTarget(int width, int height)
{
	++targetsCreated;
	return std::make_shared<FakeTexture>(width, height);
}

/*------------------------------------------------------------------------------
| --- SetRenderTarget: Records the target ("target", or "window" for null) --- |
------------------------------------------------------------------------------*/
void CaledonTests::FakeRenderer::SetRenderTarget(CaledonEngine::Texture* pNewTarget)
{
	pTarget = pNewTarget;
	log.push_back(pNewTarget ? "target" : "window");
}

/*-------------------------------------------------------------------------------
| --- GetOutputSize: Returns the target's size, or a 1280x720 window's size --- |
-------------------------------------------------------------------------------*/
bool CaledonTests::FakeRenderer::GetOutputSize(int& outWidth, int& outHeight) const
{
	outWidth = pTarget ? pTarget->GetWidth() : 1280;
	outHeight = pTarget ? pTarget->GetHeight() : 720;
	return true;
}

/*--------------------------------------------------------------
| --- SetClipRect: Records the clip rectangle (or its end) --- |
--------------------------------------------------------------*/
void CaledonTests::FakeRenderer::SetClipRect(const CaledonEngine::RectInt* pRect)
{
	if (pRect)
		clip = *pRect;
	else
		clip.reset();
	log.push_back(pRect ? "clip" : "noclip");
}

/*-----------------------------------------
| --- DrawRect: Records the rectangle --- |
-----------------------------------------*/
void CaledonTests::FakeRenderer::DrawRect(const CaledonEngine::RectFloat& rect, const CaledonEngine::Color&, bool)
{
	rects.push_back(rect);
	log.push_back("rect");
}

/*----------------------------------------
| --- DrawCircle: Records the circle --- |
----------------------------------------*/
void CaledonTests::FakeRenderer::DrawCircle(float centerX, float centerY, float radius, const CaledonEngine::Color&, bool)
{
	circles.push_back(Circle{ CaledonEngine::Vector2f{ centerX, centerY }, radius });
	log.push_back("circle");
}

/*------------------------------------------------------
| --- DrawTriangle: Records the triangle's corners --- |
------------------------------------------------------*/
void CaledonTests::FakeRenderer::DrawTriangle(const CaledonEngine::Vector2f& v1, const CaledonEngine::Vector2f& v2, const CaledonEngine::Vector2f& v3, const CaledonEngine::Color&, bool)
{
	triangles.push_back({ v1, v2, v3 });
	log.push_back("triangle");
}

/*----------------------------------------------
| --- DrawQuad: Records the quad's corners --- |
----------------------------------------------*/
void CaledonTests::FakeRenderer::DrawQuad(const CaledonEngine::Vector2f& v1, const CaledonEngine::Vector2f& v2, const CaledonEngine::Vector2f& v3, const CaledonEngine::Vector2f& v4, const CaledonEngine::Color&, bool)
{
	quads.push_back({ v1, v2, v3, v4 });
	log.push_back("quad");
}

/*-------------------------------------------------------------------------------------------
| --- TestEngine: Registers Logging, Physics2D, ComponentRegistry, Scene (and Rendering --- |
| ---             around a FakeRenderer when asked) and initializes them                --- |
-------------------------------------------------------------------------------------------*/
CaledonTests::TestEngine::TestEngine(CaledonEngine::SimulationState state, const CaledonEngine::Project* pProject, bool withRenderer)
	: m_engine{ [state]
		{
			CaledonEngine::EngineConfig config;
			config.simulationState = state;
			config.logFilePath = "CaledonTests.txt";		// In %LOCALAPPDATA%\Caledon\Logs
			config.targetFps = 0;
			return config;
		}() }
	, m_isInitialized{ false }
{
	using namespace CaledonEngine;

	auto pNewLogging = std::make_unique<LoggingSubsystem>();
	auto pNewPhysics = std::make_unique<Physics2DSubsystem>();
	auto pNewRegistry = std::make_unique<ComponentRegistry>();
	auto pNewScenes = std::make_unique<SceneSubsystem>();
	if (pProject)
	{
		pNewPhysics->SetSettings(pProject->GetPhysicsSettings());
		pNewScenes->SetProjectGravity(pProject->GetPhysicsSettings().gravity);
	}

	pLogging = pNewLogging.get();
	pPhysics = pNewPhysics.get();
	pRegistry = pNewRegistry.get();
	pScenes = pNewScenes.get();

	bool isRegistered = m_engine.RegisterSubsystem(std::move(pNewLogging))
		&& m_engine.RegisterSubsystem(std::move(pNewPhysics))
		&& m_engine.RegisterSubsystem(std::move(pNewRegistry))
		&& m_engine.RegisterSubsystem(std::move(pNewScenes));

	if (isRegistered && withRenderer)
	{
		auto pFake = std::make_unique<FakeRenderer>();
		pRenderer = pFake.get();
		auto pNewRendering = std::make_unique<RenderingSubsystem>(std::move(pFake));
		pRendering = pNewRendering.get();
		isRegistered = m_engine.RegisterSubsystem(std::move(pNewRendering));
	}

	m_isInitialized = isRegistered && m_engine.Initialize();
}

/*--------------------------------------------------------
| --- ~TestEngine: Shuts the engine down (any state) --- |
--------------------------------------------------------*/
CaledonTests::TestEngine::~TestEngine()
{
	m_engine.Shutdown();
}
