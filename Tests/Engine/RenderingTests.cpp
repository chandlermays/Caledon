/*------------------------------
| File: RenderingTests.cpp
| Author: Chandler Mays
------------------------------*/
/*--------------------------------------------------------------------------------------------------
| Test Suite: Rendering
| ------------------------------------
| Role:
|	Checks what the RenderingSubsystem draws, through a FakeRenderer given to its constructor.
|
| Responsibility:
|	Covers render target and clear order, letterboxing through the main camera, +y-up placement,
|	counter-clockwise rotation, pivots, culling, duplicate main cameras, Editor views, circle
|	radii, draw order by layer, reference resolution limits, and triangles mirrored by a negative
|	scale.
--------------------------------------------------------------------------------------------------*/
#include "Support/TestSupport.h"

#include "CaledonEngine/Systems/Rendering/Camera/Camera2D.h"
#include "CaledonEngine/Systems/Rendering/Camera/CameraView2D.h"
#include "CaledonEngine/Systems/Rendering/Components/SpriteComponent.h"
#include "CaledonEngine/Systems/Rendering/RenderingSubsystem.h"
#include "CaledonEngine/Systems/Rendering/Resources/Sprite.h"
#include "CaledonEngine/Systems/Scene/GameObject.h"
#include "CaledonEngine/Systems/Scene/Scene.h"
#include "CaledonEngine/Systems/Scene/Transform.h"

#include <gtest/gtest.h>

#include <algorithm>

using namespace CaledonEngine;
using namespace CaledonTests;

namespace
{
	/*--------------------------------------------------------------------------------------------------
	| RenderingTest
	| ------------------------------------
	| Role:
	|	Fixture: an engine with a FakeRenderer, a 1000x1000 target and a Scene holding one sprite.
	|
	| Responsibility:
	|	Gives each test the RenderingSubsystem, the fake it draws into, and a 1x1-unit square
	|	sprite at (1, 1).
	--------------------------------------------------------------------------------------------------*/
	class RenderingTest : public ::testing::Test
	{
	protected:
		TestEngine m_engine{ SimulationState::Edit, nullptr, true };
		FakeTexture m_target{ 1000, 1000 };
		Scene m_scene;
		GameObject* m_pSquare = nullptr;

		void SetUp() override
		{
			ASSERT_TRUE(m_engine.IsInitialized());
			ASSERT_NE(m_engine.pRendering, nullptr);
			m_pSquare = MakeObject(m_scene, "Square", { 1.0f, 1.0f });
			m_pSquare->AddComponent(std::make_unique<SpriteComponent>());
		}

		FakeRenderer& Fake() { return *m_engine.pRenderer; }

		GameObject* AddCamera(const char* name)
		{
			GameObject* pCamera = MakeObject(m_scene, name);
			pCamera->AddComponent(std::make_unique<Camera2D>());
			return pCamera;
		}

		static Vector2f Center(const std::vector<Vector2f>& corners) { return (corners[0] + corners[2]) * 0.5f; }
	};
}

// No camera: the target is cleared and nothing is drawn, then the window is restored
TEST_F(RenderingTest, WithoutACameraOnlyClears)
{
	const CameraRenderResult result = m_engine.pRendering->RenderMainCamera(m_scene, &m_target);
	EXPECT_EQ(result.pCamera, nullptr);
	EXPECT_TRUE(Fake().quads.empty());
	ASSERT_GE(Fake().log.size(), 3u);
	EXPECT_EQ(Fake().log.front(), "target");
	EXPECT_EQ(Fake().log[1], "clearColor");
	EXPECT_EQ(Fake().log.back(), "window");
}

// The main camera (size 5) letterboxes 16:9 into the square target, and +y is up
TEST_F(RenderingTest, MainCameraLetterboxesAndPlacesWithYUp)
{
	AddCamera("Camera");
	const CameraRenderResult result = m_engine.pRendering->RenderMainCamera(m_scene, &m_target);
	ASSERT_NE(result.pCamera, nullptr);
	EXPECT_EQ(result.mainCameraCount, 1);

	EXPECT_EQ(std::count(Fake().log.begin(), Fake().log.end(), std::string{ "clip" }), 1);
	EXPECT_FALSE(Fake().clip.has_value()) << "The clip is lifted afterwards";
	ASSERT_EQ(Fake().rects.size(), 1u);
	EXPECT_NEAR(Fake().rects[0].m_y, 219.0f, 1.0f);
	EXPECT_NEAR(Fake().rects[0].m_height, 563.0f, 1.0f);
	EXPECT_NEAR(Fake().rects[0].m_width, 1000.0f, 1.0f);

	// 563 / 10 = 56.3 pixels per unit; the view's center is (500, 500.5), so (1, 1) lands at (556.3, 444.2)
	ASSERT_EQ(Fake().quads.size(), 1u);
	const Vector2f center = Center(Fake().quads[0]);
	EXPECT_NEAR(center.x, 556.3f, 0.05f);
	EXPECT_NEAR(center.y, 444.2f, 0.05f);
	EXPECT_NEAR(Fake().quads[0][1].x - Fake().quads[0][0].x, 56.3f, 0.05f) << "One unit wide";
}

// A positive rotation is counter-clockwise: the top-left corner swings to the bottom-left
TEST_F(RenderingTest, RotationIsCounterClockwise)
{
	AddCamera("Camera");
	m_pSquare->GetTransform().SetLocalRotation(90.0f);
	m_engine.pRendering->RenderMainCamera(m_scene, &m_target);

	ASSERT_EQ(Fake().quads.size(), 1u);
	const Vector2f offset = Fake().quads[0][0] - Center(Fake().quads[0]);
	EXPECT_LT(offset.x, 0.0f);
	EXPECT_GT(offset.y, 0.0f);
}

// A (0, 0) pivot puts the sprite's bottom-left corner on the position
TEST_F(RenderingTest, PivotAnchorsTheSprite)
{
	AddCamera("Camera");
	m_pSquare->GetComponent<SpriteComponent>()->GetSprite()->SetPivot({ 0.0f, 0.0f });
	m_engine.pRendering->RenderMainCamera(m_scene, &m_target);

	ASSERT_EQ(Fake().quads.size(), 1u);
	EXPECT_NEAR(Fake().quads[0][3].x, 556.3f, 0.05f);
	EXPECT_NEAR(Fake().quads[0][3].y, 444.2f, 0.05f);
}

// A sprite far outside the view is culled
TEST_F(RenderingTest, CullsOffscreenSprites)
{
	AddCamera("Camera");
	m_pSquare->GetTransform().SetLocalPosition({ 100.0f, 0.0f });
	m_engine.pRendering->RenderMainCamera(m_scene, &m_target);
	EXPECT_TRUE(Fake().quads.empty());
}

// Two main cameras: the first in hierarchy order is used, and both are counted
TEST_F(RenderingTest, ReportsDuplicateMainCameras)
{
	GameObject* pFirst = AddCamera("Camera");
	AddCamera("Camera2");
	const CameraRenderResult result = m_engine.pRendering->RenderMainCamera(m_scene, &m_target);
	EXPECT_EQ(result.mainCameraCount, 2);
	EXPECT_EQ(result.pCamera, pFirst->GetComponent<Camera2D>());
}

// The Editor's view clears to its own color and places sprites at 100 pixels per unit
TEST_F(RenderingTest, RenderViewUsesTheGivenView)
{
	const CameraView2D view{ { 0.0f, 0.0f }, 100.0f, RectFloat{ 0.0f, 0.0f, 400.0f, 300.0f } };
	m_engine.pRendering->RenderView(m_scene, view, Color{ 1, 2, 3, 255 }, &m_target);

	EXPECT_EQ(Fake().log.front(), "target");
	EXPECT_EQ(Fake().log[1], "clearColor");
	EXPECT_EQ(Fake().clearColor.r, 1);
	EXPECT_EQ(Fake().log.back(), "window");
	ASSERT_EQ(Fake().quads.size(), 1u);
	EXPECT_NEAR(Center(Fake().quads[0]).x, 300.0f, 1e-3f);
	EXPECT_NEAR(Center(Fake().quads[0]).y, 50.0f, 1e-3f);
}

// A circle's radius scales with the pixels per unit (0.5 units = 50 pixels)
TEST_F(RenderingTest, CircleRadiusScales)
{
	m_pSquare->GetComponent<SpriteComponent>()->SetShapeType(ShapeType::kCircle);
	const CameraView2D view{ { 0.0f, 0.0f }, 100.0f, RectFloat{ 0.0f, 0.0f, 400.0f, 300.0f } };
	m_engine.pRendering->RenderView(m_scene, view, Color{}, &m_target);
	ASSERT_EQ(Fake().circles.size(), 1u);
	EXPECT_NEAR(Fake().circles[0].radius, 50.0f, 1e-3f);
}

// A triangle points up; a negative Y scale mirrors it to point down (the apex below the base)
TEST_F(RenderingTest, NegativeYScaleMirrorsTriangles)
{
	m_pSquare->GetComponent<SpriteComponent>()->SetShapeType(ShapeType::kTriangle);
	const CameraView2D view{ { 0.0f, 0.0f }, 100.0f, RectFloat{ 0.0f, 0.0f, 400.0f, 300.0f } };

	m_engine.pRendering->RenderView(m_scene, view, Color{}, &m_target);
	ASSERT_EQ(Fake().triangles.size(), 1u);
	const std::vector<Vector2f> upright = Fake().triangles[0];
	EXPECT_LT(upright[0].y, upright[1].y) << "Apex above the base on screen";

	Fake().ClearRecords();
	m_pSquare->GetTransform().SetLocalScale({ 1.0f, -1.0f });
	m_engine.pRendering->RenderView(m_scene, view, Color{}, &m_target);
	ASSERT_EQ(Fake().triangles.size(), 1u);
	const std::vector<Vector2f> mirrored = Fake().triangles[0];
	EXPECT_GT(mirrored[0].y, mirrored[1].y) << "Apex below the base on screen";
	EXPECT_NEAR(mirrored[0].x, upright[0].x, 1e-3f);
	EXPECT_NEAR(mirrored[0].y, upright[1].y, 1e-3f) << "The apex lands where the base was";
	EXPECT_NEAR(mirrored[1].y, upright[0].y, 1e-3f);
}

// Sprites draw by layer first, then in hierarchy order
TEST(RenderingSubsystem, GathersSpritesByLayer)
{
	Scene scene;
	GameObject* pP = MakeObject(scene, "P");
	GameObject* pQ = MakeObject(scene, "Q");
	pP->AddComponent(std::make_unique<SpriteComponent>());
	pQ->AddComponent(std::make_unique<SpriteComponent>());
	pP->GetComponent<SpriteComponent>()->SetLayer(5);

	std::vector<const SpriteComponent*> sprites;
	RenderingSubsystem::GatherSprites(scene, sprites);
	ASSERT_EQ(sprites.size(), 2u);
	EXPECT_EQ(sprites[0]->GetOwner(), pQ);
	EXPECT_EQ(sprites[1]->GetOwner(), pP);
}

// Reference resolution: at least 1x1, and the aspect follows it; the Editor can switch automatic drawing off
TEST(RenderingSubsystem, ClampsTheReferenceResolution)
{
	RenderingSubsystem rendering;
	rendering.SetReferenceResolution(0, -5);
	EXPECT_EQ(rendering.GetReferenceWidth(), 1);
	EXPECT_EQ(rendering.GetReferenceHeight(), 1);

	rendering.SetReferenceResolution(800, 600);
	EXPECT_NEAR(rendering.GetReferenceAspect(), 4.0f / 3.0f, 1e-5f);

	rendering.SetDrawingCurrentScene(false);
	EXPECT_FALSE(rendering.IsDrawingCurrentScene());
}
