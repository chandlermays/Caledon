/*------------------------------
| File: CameraTests.cpp
| Author: Chandler Mays
------------------------------*/
/*--------------------------------------------------------------------------------------------------
| Test Suite: Cameras
| ------------------------------------
| Role:
|	Checks world/screen conversion (CameraView2D), main camera lookup (Camera2D) and sprite
|	bounds in world units.
|
| Responsibility:
|	Covers +y-up mapping, round trips, view bounds, orthographic sizing, letterboxing and
|	pillarboxing, FindMain's hierarchy order and active rules, and pixels-per-unit sizing.
--------------------------------------------------------------------------------------------------*/
#include "Support/TestSupport.h"

#include "CaledonEngine/Systems/Rendering/Camera/Camera2D.h"
#include "CaledonEngine/Systems/Rendering/Camera/CameraView2D.h"
#include "CaledonEngine/Systems/Rendering/Components/SpriteComponent.h"
#include "CaledonEngine/Systems/Scene/GameObject.h"
#include "CaledonEngine/Systems/Scene/Scene.h"

#include <gtest/gtest.h>

using namespace CaledonEngine;
using CaledonTests::MakeObject;

// The view's center maps to the viewport's middle, and +y in the world is up on screen
TEST(CameraView2D, MapsWorldToScreenWithYUp)
{
	const CameraView2D view{ { 2.0f, 1.0f }, 100.0f, RectFloat{ 0.0f, 0.0f, 800.0f, 600.0f } };

	const Vector2f center = view.WorldToScreenPoint({ 2.0f, 1.0f });
	EXPECT_NEAR(center.x, 400.0f, 1e-3f);
	EXPECT_NEAR(center.y, 300.0f, 1e-3f);

	const Vector2f upRight = view.WorldToScreenPoint({ 3.0f, 2.0f });
	EXPECT_NEAR(upRight.x, 500.0f, 1e-3f);
	EXPECT_NEAR(upRight.y, 200.0f, 1e-3f);
}

// Screen -> world -> screen comes back to the same pixel
TEST(CameraView2D, RoundTripsScreenPoints)
{
	const CameraView2D view{ { 2.0f, 1.0f }, 100.0f, RectFloat{ 0.0f, 0.0f, 800.0f, 600.0f } };
	const Vector2f back = view.WorldToScreenPoint(view.ScreenToWorldPoint({ 123.0f, 456.0f }));
	EXPECT_NEAR(back.x, 123.0f, 1e-3f);
	EXPECT_NEAR(back.y, 456.0f, 1e-3f);
}

// The world corners the viewport shows
TEST(CameraView2D, ReportsWorldBounds)
{
	const CameraView2D view{ { 2.0f, 1.0f }, 100.0f, RectFloat{ 0.0f, 0.0f, 800.0f, 600.0f } };
	EXPECT_NEAR(view.GetWorldMin().x, -2.0f, 1e-3f);
	EXPECT_NEAR(view.GetWorldMin().y, -2.0f, 1e-3f);
	EXPECT_NEAR(view.GetWorldMax().x, 6.0f, 1e-3f);
	EXPECT_NEAR(view.GetWorldMax().y, 4.0f, 1e-3f);
}

// An orthographic size of 5 fits 10 units in the viewport's height
TEST(CameraView2D, OrthographicFitsTwiceTheSize)
{
	const CameraView2D view = CameraView2D::Orthographic({ 0.0f, 0.0f }, 5.0f, RectFloat{ 0.0f, 0.0f, 1920.0f, 1080.0f });
	EXPECT_NEAR(view.GetPixelsPerUnit(), 108.0f, 1e-3f);
}

// A wide aspect in a square area letterboxes; a wide area pillarboxes
TEST(CameraView2D, LetterboxesAndPillarboxes)
{
	const RectFloat letterbox = CameraView2D::Letterbox(1000.0f, 1000.0f, 16.0f / 9.0f);
	EXPECT_NEAR(letterbox.m_x, 0.0f, 1e-3f);
	EXPECT_NEAR(letterbox.m_width, 1000.0f, 1e-3f);
	EXPECT_NEAR(letterbox.m_height, 562.5f, 1e-3f);
	EXPECT_NEAR(letterbox.m_y, 218.75f, 1e-3f);

	const RectFloat pillarbox = CameraView2D::Letterbox(2000.0f, 500.0f, 16.0f / 9.0f);
	EXPECT_NEAR(pillarbox.m_height, 500.0f, 1e-3f);
	EXPECT_NEAR(pillarbox.m_width, 888.889f, 0.01f);
	EXPECT_NEAR(pillarbox.m_x, 555.555f, 0.01f);
}

// A zero scale is floored, so conversions never divide by zero
TEST(CameraView2D, FloorsZeroScale)
{
	const CameraView2D view{ { 0.0f, 0.0f }, 0.0f, RectFloat{ 0.0f, 0.0f, 10.0f, 10.0f } };
	EXPECT_GT(view.GetPixelsPerUnit(), 0.0f);
}

// FindMain takes the first main camera in hierarchy order and counts them all
TEST(Camera2D, FindMainUsesHierarchyOrder)
{
	Scene scene;
	GameObject* pA = MakeObject(scene, "A");
	GameObject* pB = MakeObject(scene, "B");
	GameObject* pB1 = MakeObject(scene, "B1", {}, pB);
	EXPECT_EQ(Camera2D::FindMain(scene), nullptr);

	pB1->AddComponent(std::make_unique<Camera2D>());
	pA->AddComponent(std::make_unique<Camera2D>());
	Camera2D* pCameraA = pA->GetComponent<Camera2D>();
	Camera2D* pCameraB1 = pB1->GetComponent<Camera2D>();

	int count = 0;
	EXPECT_EQ(Camera2D::FindMain(scene, &count), pCameraA);
	EXPECT_EQ(count, 2);

	pA->SetActive(false);
	EXPECT_EQ(Camera2D::FindMain(scene, &count), pCameraB1);
	EXPECT_EQ(count, 1);

	pB->SetActive(false);
	EXPECT_EQ(Camera2D::FindMain(scene, &count), nullptr) << "An inactive parent hides its child's camera";
	EXPECT_EQ(count, 0);

	pB->SetActive(true);
	pCameraB1->SetMain(false);
	pA->SetActive(true);
	pCameraA->SetActive(false);
	EXPECT_EQ(Camera2D::FindMain(scene), nullptr) << "A disabled camera, or one not marked main, is skipped";
}

// Size limits, view size for an aspect, and the New Scene camera object
TEST(Camera2D, SizesAndCreatesTheMainCameraObject)
{
	Camera2D camera;
	camera.SetOrthographicSize(-3.0f);
	EXPECT_FLOAT_EQ(camera.GetOrthographicSize(), Camera2D::kMinOrthographicSize);

	camera.SetOrthographicSize(2.0f);
	const Vector2f viewSize = camera.GetViewSize(2.0f);
	EXPECT_NEAR(viewSize.x, 8.0f, 1e-3f);
	EXPECT_NEAR(viewSize.y, 4.0f, 1e-3f);

	const std::unique_ptr<GameObject> pCameraObject = Camera2D::CreateMainCameraObject();
	EXPECT_EQ(pCameraObject->GetName(), "Main Camera");
	EXPECT_EQ(pCameraObject->GetTag(), "MainCamera");
	ASSERT_NE(pCameraObject->GetComponent<Camera2D>(), nullptr);
	EXPECT_TRUE(pCameraObject->GetComponent<Camera2D>()->IsMain());
}

// 100 pixels at 100 pixels per unit is one unit, centered on the pivot
TEST(SpriteComponent, SizesInWorldUnits)
{
	SpriteComponent sprite;
	RectFloat bounds = sprite.GetLocalBounds();
	EXPECT_NEAR(bounds.m_x, -0.5f, 1e-3f);
	EXPECT_NEAR(bounds.m_y, -0.5f, 1e-3f);
	EXPECT_NEAR(bounds.m_width, 1.0f, 1e-3f);
	EXPECT_NEAR(bounds.m_height, 1.0f, 1e-3f);

	sprite.SetPixelsPerUnit(50);
	EXPECT_NEAR(sprite.GetLocalBounds().m_width, 2.0f, 1e-3f);

	sprite.SetSize({ 300.0f, 100.0f });
	EXPECT_EQ(sprite.GetPixelsPerUnit(), 50) << "Resizing keeps the pixels per unit";
	EXPECT_NEAR(sprite.GetLocalBounds().m_width, 6.0f, 1e-3f);

	sprite.SetPixelsPerUnit(0);
	EXPECT_EQ(sprite.GetPixelsPerUnit(), 1);
}
