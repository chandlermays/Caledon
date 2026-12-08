/*------------------------------
| File: SandboxTests.cpp
| Author: Chandler Mays
------------------------------*/
/*--------------------------------------------------------------------------------------------------
| Test Suite: Sandbox Physics Scenarios
| ------------------------------------
| Role:
|	Plays the five Sandbox scenes (Tests/Fixtures/Sandbox, loaded through Sandbox.caledon) and
|	checks that the physics behaves the way each scene was built to show.
|
| Responsibility:
|	Loads each scene with no warnings and a main camera, then steps physics and the Scene:
|	1 drives a body with no gravity into a wall, 2 drops a ball onto a floor, 3 bounces it,
|	4 rolls it down a ramp with a marker child on its rim, and 5 launches a heavy ball (its
|	velocity set here, in C++) into a pyramid of bricks.
--------------------------------------------------------------------------------------------------*/
#include "Support/TestSupport.h"

#include "CaledonEngine/Systems/Physics/Components/RigidBody2D.h"
#include "CaledonEngine/Systems/Physics/Physics2DSubsystem.h"
#include "CaledonEngine/Systems/Project/Project.h"
#include "CaledonEngine/Systems/Rendering/Camera/Camera2D.h"
#include "CaledonEngine/Systems/Scene/GameObject.h"
#include "CaledonEngine/Systems/Scene/Scene.h"
#include "CaledonEngine/Systems/Scene/SceneSubsystem.h"
#include "CaledonEngine/Systems/Scene/Transform.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <memory>

using namespace CaledonEngine;
using namespace CaledonTests;

namespace
{
	constexpr float kStep = 1.0f / 60.0f;																// The fixed step, as the engine runs it
	constexpr float kRestingY = -2.7f;																	// A 0.5-radius ball on the floor (its top at -3.2)

	/*--------------------------------------------------------------------------------------------------
	| SandboxTest
	| ------------------------------------
	| Role:
	|	Fixture: the Sandbox project and a playing engine set up from its physics settings.
	|
	| Responsibility:
	|	Loads a Sandbox scene by number as the current scene (checking it loads cleanly with a
	|	main camera) and steps physics and the Scene together, as one engine frame would.
	--------------------------------------------------------------------------------------------------*/
	class SandboxTest : public ::testing::Test
	{
	protected:
		Project m_project;
		std::unique_ptr<TestEngine> m_pEngine;

		void SetUp() override
		{
			ASSERT_TRUE(m_project.Load(FixturePath("Sandbox/Sandbox.caledon")));
			ASSERT_TRUE(m_project.GetWarnings().empty());
			m_pEngine = std::make_unique<TestEngine>(SimulationState::Play, &m_project);
			ASSERT_TRUE(m_pEngine->IsInitialized());
		}

		Scene* Load(int number)
		{
			const AssetPath& path = m_project.GetScenes()[static_cast<std::size_t>(number - 1)];
			Scene* pScene = m_pEngine->pScenes->LoadScene(m_project.Resolve(path), m_project.GetRootDirectory());
			EXPECT_NE(pScene, nullptr) << path.GetString();
			if (pScene)
			{
				EXPECT_NE(Camera2D::FindMain(*pScene), nullptr) << path.GetString();
			}
			return pScene;
		}

		void Run(Scene& scene, int steps)
		{
			for (int i = 0; i < steps; ++i)
			{
				m_pEngine->pPhysics->Simulate(kStep);
				scene.Update(kStep);
			}
		}

		float GravityY() const { return m_pEngine->pPhysics->Settings().gravity.y; }
	};
}

// 1: No gravity. Pushed right at 2.5 units per second, the ball stops against the wall (inner face at x = 3.0)
TEST_F(SandboxTest, Scene1DrivesIntoAWallWithoutGravity)
{
	Scene* pScene = Load(1);
	ASSERT_NE(pScene, nullptr);
	EXPECT_FLOAT_EQ(GravityY(), 0.0f);

	GameObject* pPlayer = FindByName(*pScene, "Player");
	ASSERT_NE(pPlayer, nullptr);
	RigidBody2D* pBody = pPlayer->GetComponent<RigidBody2D>();
	ASSERT_NE(pBody, nullptr);

	for (int i = 0; i < 180; ++i)
	{
		pBody->SetLinearVelocity({ 2.5f, 0.0f });		// Held, like input would
		Run(*pScene, 1);
	}

	const Vector2f position = pPlayer->GetTransform().GetPosition();
	EXPECT_NEAR(position.x, 2.5f, 0.05f) << "Against the wall";
	EXPECT_NEAR(position.y, 0.0f, 1e-4f) << "No gravity";
}

// 2: Gravity -15 drops the ball onto the floor, where it rests
TEST_F(SandboxTest, Scene2RestsOnTheFloor)
{
	Scene* pScene = Load(2);
	ASSERT_NE(pScene, nullptr);
	EXPECT_FLOAT_EQ(GravityY(), -15.0f);

	GameObject* pPlayer = FindByName(*pScene, "Player");
	ASSERT_NE(pPlayer, nullptr);
	Run(*pScene, 240);
	EXPECT_NEAR(pPlayer->GetTransform().GetPosition().y, kRestingY, 0.05f);
}

// 3: A bouncy ball and floor: it comes back up after landing, then settles
TEST_F(SandboxTest, Scene3BouncesThenSettles)
{
	Scene* pScene = Load(3);
	ASSERT_NE(pScene, nullptr);
	GameObject* pPlayer = FindByName(*pScene, "Player");
	ASSERT_NE(pPlayer, nullptr);

	float peakAfterLanding = -10.0f;
	bool hasLanded = false;
	for (int i = 0; i < 600; ++i)
	{
		Run(*pScene, 1);
		const float y = pPlayer->GetTransform().GetPosition().y;
		hasLanded = hasLanded || y < kRestingY + 0.1f;
		if (hasLanded)
			peakAfterLanding = std::max(peakAfterLanding, y);
	}

	EXPECT_GT(peakAfterLanding, -1.0f) << "Bounced back up";
	EXPECT_NEAR(pPlayer->GetTransform().GetPosition().y, kRestingY, 0.1f) << "Settled";
}

// 4: The ball rolls down the ramp, spinning, and its RollMarker child stays on the rim
TEST_F(SandboxTest, Scene4RollsDownTheRamp)
{
	Scene* pScene = Load(4);
	ASSERT_NE(pScene, nullptr);
	GameObject* pPlayer = FindByName(*pScene, "Player");
	ASSERT_NE(pPlayer, nullptr);
	ASSERT_EQ(pPlayer->GetChildren().size(), 1u);
	const GameObject& marker = *pPlayer->GetChildren()[0];
	EXPECT_EQ(marker.GetName(), "RollMarker");

	Run(*pScene, 180);
	const Vector2f ballPosition = pPlayer->GetTransform().GetPosition();
	EXPECT_GT(std::abs(pPlayer->GetTransform().GetRotation()), 45.0f) << "It rolled";
	EXPECT_NEAR((marker.GetTransform().GetPosition() - ballPosition).Magnitude(), 0.35f, 0.01f);
	EXPECT_NE(ballPosition.x, 0.0f) << "It moved sideways";
}

// 5: The heavy ball, launched at 12 units per second, knocks the pyramid over
TEST_F(SandboxTest, Scene5KnocksThePyramidOver)
{
	Scene* pScene = Load(5);
	ASSERT_NE(pScene, nullptr);
	GameObject* pBall = FindByName(*pScene, "Ball");
	GameObject* pTopBrick = FindByName(*pScene, "Brick14");
	ASSERT_TRUE(pBall && pTopBrick);

	RigidBody2D* pBody = pBall->GetComponent<RigidBody2D>();
	ASSERT_NE(pBody, nullptr);
	EXPECT_FLOAT_EQ(pBody->GetMass(), 30.0f);
	EXPECT_FLOAT_EQ(pBody->GetLinearVelocity().x, 0.0f) << "At rest as loaded";
	pBody->SetLinearVelocity({ 12.0f, 0.0f });

	const Vector2f start = pTopBrick->GetTransform().GetPosition();
	Run(*pScene, 180);
	EXPECT_GT((pTopBrick->GetTransform().GetPosition() - start).Magnitude(), 0.3f);
}
