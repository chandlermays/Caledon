/*------------------------------
| File: SceneSubsystemTests.cpp
| Author: Chandler Mays
------------------------------*/
/*--------------------------------------------------------------------------------------------------
| Test Suite: Scenes, Per-Scene Physics and Stepping
| ------------------------------------
| Role:
|	Checks how the SceneSubsystem owns Scenes and their physics, how a host loads its startup
|	scene, and how the engine steps while Paused.
|
| Responsibility:
|	Covers each Scene getting its own PhysicsScene2D, the current Scene's physics being the one
|	that steps and answers queries, gravity overrides following the current Scene, LoadScene
|	swapping scenes (and leaving the old one on failure), and a Paused step running exactly one
|	fixed step and one simulating Update.
--------------------------------------------------------------------------------------------------*/
#include "Support/TestSupport.h"

#include "CaledonEngine/Systems/Engine/EngineContext.h"
#include "CaledonEngine/Systems/Engine/IFixedUpdatable.h"
#include "CaledonEngine/Systems/Engine/IUpdatable.h"
#include "CaledonEngine/Systems/Module/ComponentRegistry.h"
#include "CaledonEngine/Systems/Physics/Components/BoxCollider2D.h"
#include "CaledonEngine/Systems/Physics/Components/RigidBody2D.h"
#include "CaledonEngine/Systems/Physics/Physics2DSubsystem.h"
#include "CaledonEngine/Systems/Project/Project.h"
#include "CaledonEngine/Systems/Scene/GameObject.h"
#include "CaledonEngine/Systems/Scene/Scene.h"
#include "CaledonEngine/Systems/Scene/SceneSerializer.h"
#include "CaledonEngine/Systems/Scene/SceneSubsystem.h"
#include "CaledonEngine/Systems/Scene/Transform.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace CaledonEngine;
using namespace CaledonTests;

namespace
{
	/*----------------------------------------------------------------------------------
	| --- AddBox: Adds a GameObject with a box collider and a (static) RigidBody2D --- |
	----------------------------------------------------------------------------------*/
	GameObject* AddBox(Scene& scene, const char* name, Vector2f position, bool isDynamic)
	{
		GameObject* pObject = MakeObject(scene, name, position);
		auto pBody = std::make_unique<RigidBody2D>();
		pBody->SetBodyType(isDynamic ? BodyType2D::Dynamic : BodyType2D::Static);
		pObject->AddComponent(std::move(pBody));
		pObject->AddComponent(std::make_unique<BoxCollider2D>());
		return pObject;
	}

	/*--------------------------------------------------------------------------------------------------
	| StepCounter
	| ------------------------------------
	| Role:
	|	Counts the engine's ticks to check Paused stepping.
	|
	| Responsibility:
	|	Counts Updates, fixed steps and simulating Updates, keeps the last simulating delta time,
	|	and asks for one step on its first Update.
	--------------------------------------------------------------------------------------------------*/
	class StepCounter final : public ISubsystem, public IUpdatable, public IFixedUpdatable
	{
	public:
		static constexpr std::string_view kName = "StepCounter";

		EngineContext* pContext = nullptr;
		int updates = 0;
		int fixedSteps = 0;
		int simulatingUpdates = 0;
		float lastDeltaTime = 0.0f;

		std::string_view Name() const noexcept override { return kName; }
		bool Initialize(EngineContext& context) override { pContext = &context; return true; }
		void Shutdown() noexcept override { }

		void Update(float deltaTime) override
		{
			if (updates++ == 0)
				pContext->RequestStep();

			if (pContext->IsSimulating())
			{
				++simulatingUpdates;
				lastDeltaTime = deltaTime;
			}
		}

		void FixedUpdate(float) override { ++fixedSteps; }
	};

	/*--------------------------------------------------------------------------------------------------
	| StepCounts
	| ------------------------------------
	| Role:
	|	Holds what a StepCounter counted, after its engine is gone.
	|
	| Responsibility:
	|	Copies the counts out of the engine-owned StepCounter.
	--------------------------------------------------------------------------------------------------*/
	struct StepCounts
	{
		int updates = 0;
		int fixedSteps = 0;
		int simulatingUpdates = 0;
		float lastDeltaTime = 0.0f;
	};

	/*---------------------------------------------------------------------------------------
	| --- RunCounter: Runs an engine with only a StepCounter for some frames in a state --- |
	---------------------------------------------------------------------------------------*/
	StepCounts RunCounter(SimulationState state, std::uint64_t frames)
	{
		EngineConfig config;
		config.simulationState = state;
		config.maxFrames = frames;
		config.targetFps = 0;
		config.logFilePath.clear();

		EngineManager engine{ config };
		auto pCounter = std::make_unique<StepCounter>();
		StepCounter* pRaw = pCounter.get();
		engine.RegisterSubsystem(std::move(pCounter));
		engine.Initialize();
		engine.Run();

		StepCounts result;
		result.updates = pRaw->updates;
		result.fixedSteps = pRaw->fixedSteps;
		result.simulatingUpdates = pRaw->simulatingUpdates;
		result.lastDeltaTime = pRaw->lastDeltaTime;
		engine.Shutdown();
		return result;
	}
}

// Two copies of one scene, at the same place, never touch: each has its own physics
TEST(SceneSubsystem, GivesEachSceneItsOwnPhysics)
{
	TestEngine engine;
	ASSERT_TRUE(engine.IsInitialized());

	auto pOwnedA = std::make_unique<Scene>();
	Scene* pA = pOwnedA.get();
	GameObject* pBodyA = AddBox(*pA, "Body", { 0.0f, 2.0f }, true);
	AddBox(*pA, "Floor", { 0.0f, 0.0f }, false);
	ASSERT_TRUE(engine.pScenes->AddScene(std::move(pOwnedA)));
	ASSERT_NE(pA->GetPhysicsScene2D(), nullptr);
	EXPECT_NE(pA->GetPhysicsScene2D(), &engine.pPhysics->GetDefaultPhysicsScene());
	EXPECT_EQ(&engine.pPhysics->GetActivePhysicsScene(), pA->GetPhysicsScene2D());

	SceneSerializer serializer{ *engine.pRegistry };
	std::string text;
	ASSERT_TRUE(serializer.SaveToString(*pA, text));
	auto pOwnedB = serializer.LoadFromString(text);
	Scene* pB = pOwnedB.get();
	ASSERT_TRUE(engine.pScenes->AddScene(std::move(pOwnedB)));
	EXPECT_NE(pB->GetPhysicsScene2D(), pA->GetPhysicsScene2D());

	GameObject* pBodyB = pB->FindGameObject(pBodyA->GetID());
	ASSERT_NE(pBodyB, nullptr) << "The copy keeps the IDs";
	EXPECT_NE(pBodyB, pBodyA);

	engine.pScenes->SetCurrentScene(pB);
	EXPECT_EQ(&engine.pPhysics->GetActivePhysicsScene(), pB->GetPhysicsScene2D());
	for (int i = 0; i < 120; ++i)
		engine.pPhysics->Simulate(1.0f / 60.0f);

	EXPECT_FLOAT_EQ(pBodyA->GetTransform().GetPosition().y, 2.0f) << "A's physics didn't step";
	EXPECT_LT(pBodyB->GetTransform().GetPosition().y, 1.2f);
	EXPECT_GT(pBodyB->GetTransform().GetPosition().y, 0.8f) << "B fell onto its own floor";

	const auto hits = engine.pPhysics->OverlapPointAll({ 0.0f, 0.0f });
	ASSERT_EQ(hits.size(), 1u) << "Queries see only the current scene";
	EXPECT_TRUE(pB->Contains(hits[0]->GetOwner()));

	engine.pScenes->SetCurrentScene(pA);
	engine.pScenes->RemoveScene(pB);
	EXPECT_EQ(&engine.pPhysics->GetActivePhysicsScene(), pA->GetPhysicsScene2D()) << "Removing another scene leaves the current one's physics active";
	engine.pScenes->RemoveScene(pA);
	EXPECT_EQ(&engine.pPhysics->GetActivePhysicsScene(), &engine.pPhysics->GetDefaultPhysicsScene());
}

// A scene's gravity override applies while it is current; the project's gravity otherwise
TEST(SceneSubsystem, GravityFollowsTheCurrentScene)
{
	TestEngine engine;
	ASSERT_TRUE(engine.IsInitialized());

	auto pOwnedA = std::make_unique<Scene>();
	Scene* pA = pOwnedA.get();
	auto pOwnedB = std::make_unique<Scene>();
	Scene* pB = pOwnedB.get();
	pB->SetGravityOverride({ 0.0f, 5.0f });
	engine.pScenes->AddScene(std::move(pOwnedA));
	engine.pScenes->AddScene(std::move(pOwnedB));

	engine.pScenes->SetCurrentScene(pB);
	EXPECT_FLOAT_EQ(engine.pPhysics->Settings().gravity.y, 5.0f);
	engine.pScenes->SetCurrentScene(pA);
	EXPECT_FLOAT_EQ(engine.pPhysics->Settings().gravity.y, engine.pScenes->GetProjectGravity().y);
}

// LoadScene swaps in a scene file; a file that won't load leaves the current scene alone
TEST(SceneSubsystem, LoadSceneSwapsTheCurrentScene)
{
	Project project;
	ASSERT_TRUE(project.Load(FixturePath("Sandbox/Sandbox.caledon")));
	TestEngine engine{ SimulationState::Edit, &project };
	ASSERT_TRUE(engine.IsInitialized());

	Scene* pFirst = engine.pScenes->LoadScene(project.Resolve(project.GetScenes()[0]), project.GetRootDirectory());
	ASSERT_NE(pFirst, nullptr);
	EXPECT_EQ(pFirst->GetName(), "Sandbox1");
	EXPECT_EQ(engine.pScenes->GetCurrentScene(), pFirst);

	Scene* pSecond = engine.pScenes->LoadScene(project.Resolve(project.GetScenes()[1]), project.GetRootDirectory());
	ASSERT_NE(pSecond, nullptr);
	EXPECT_EQ(engine.pScenes->GetCurrentScene(), pSecond);
	EXPECT_EQ(engine.pScenes->GetSceneIndex(pFirst), -1) << "The old scene was removed";

	EXPECT_EQ(engine.pScenes->LoadScene(project.Resolve(std::string_view{ "Assets/Scenes/Missing.scene" }), project.GetRootDirectory()), nullptr);
	EXPECT_EQ(engine.pScenes->GetCurrentScene(), pSecond);
}

// Paused: one requested step runs one fixed step and one simulating Update at the fixed delta
TEST(EngineManager, StepsOnceWhilePaused)
{
	const StepCounts counter = RunCounter(SimulationState::Paused, 4);
	EXPECT_EQ(counter.updates, 4);
	EXPECT_EQ(counter.fixedSteps, 1);
	EXPECT_EQ(counter.simulatingUpdates, 1);
	EXPECT_NEAR(counter.lastDeltaTime, 1.0f / 60.0f, 1e-6f);
}

// Edit: a step request is ignored
TEST(EngineManager, IgnoresStepsInEdit)
{
	const StepCounts counter = RunCounter(SimulationState::Edit, 3);
	EXPECT_EQ(counter.fixedSteps, 0);
	EXPECT_EQ(counter.simulatingUpdates, 0);
}
