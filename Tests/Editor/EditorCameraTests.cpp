/*------------------------------
| File: EditorCameraTests.cpp
| Author: Chandler Mays
------------------------------*/
/*--------------------------------------------------------------------------------------------------
| Test Suite: Editor Camera and Settings
| ------------------------------------
| Role:
|	Checks the Scene view's camera math and the per-project Editor settings file.
|
| Responsibility:
|	Covers zooming at the cursor (the world point under it stays put), zoom limits, panning with
|	+y up, framing bounds with a margin, the JSON round trip that ignores bad values, and
|	EditorSettings sections that save without disturbing each other.
--------------------------------------------------------------------------------------------------*/
#include "Support/TestSupport.h"

#include "Editor/EditorCamera.h"
#include "Editor/EditorSettings.h"

#include "CaledonEngine/Systems/Project/Project.h"

#include <gtest/gtest.h>

#include <algorithm>

using namespace CaledonEngine;
using namespace CaledonEditor;
using namespace CaledonTests;

namespace
{
	const RectFloat kViewport{ 0.0f, 0.0f, 800.0f, 600.0f };											// The Scene view's render target
}

// Zooming at a point keeps the world point under it in place
TEST(EditorCamera, ZoomsAtTheCursor)
{
	EditorCamera camera;
	camera.SetCenter({ 1.0f, 2.0f });
	const Vector2f cursor{ 650.0f, 120.0f };
	const Vector2f before = camera.MakeView(kViewport).ScreenToWorldPoint(cursor);

	camera.ZoomAt(cursor, kViewport, 3.0f);
	const Vector2f after = camera.MakeView(kViewport).ScreenToWorldPoint(cursor);
	EXPECT_NEAR(after.x, before.x, 1e-3f);
	EXPECT_NEAR(after.y, before.y, 1e-3f);
	EXPECT_NEAR(camera.GetZoom(), EditorCamera::kZoomStep * EditorCamera::kZoomStep * EditorCamera::kZoomStep, 1e-4f);

	camera.ZoomAt(cursor, kViewport, -100.0f);
	EXPECT_FLOAT_EQ(camera.GetZoom(), EditorCamera::kMinZoom);
	camera.ZoomAt(cursor, kViewport, 100.0f);
	EXPECT_FLOAT_EQ(camera.GetZoom(), EditorCamera::kMaxZoom);
}

// Dragging right by one unit's pixels moves the view left one unit; dragging down moves it up (+y up)
TEST(EditorCamera, PansWithTheMouse)
{
	EditorCamera camera;
	const float pixelsPerUnit = camera.GetPixelsPerUnit();
	EXPECT_FLOAT_EQ(pixelsPerUnit, EditorCamera::kBasePixelsPerUnit);

	camera.Pan({ pixelsPerUnit, 0.0f });
	EXPECT_NEAR(camera.GetCenter().x, -1.0f, 1e-4f);
	camera.Pan({ 0.0f, pixelsPerUnit });
	EXPECT_NEAR(camera.GetCenter().y, 1.0f, 1e-4f);
}

// Framing centers the bounds and fits them, with a margin, in the smaller side of the viewport
TEST(EditorCamera, FramesBounds)
{
	EditorCamera camera;
	camera.Frame({ 2.5f, -0.5f }, { 3.5f, 0.5f }, kViewport);
	EXPECT_NEAR(camera.GetCenter().x, 3.0f, 1e-4f);
	EXPECT_NEAR(camera.GetCenter().y, 0.0f, 1e-4f);
	EXPECT_NEAR(camera.GetPixelsPerUnit(), 600.0f / EditorCamera::kFrameMargin, 1.0f);
}

// The center and zoom round-trip through JSON; bad values keep the defaults
TEST(EditorCamera, RoundTripsThroughJson)
{
	EditorCamera camera;
	camera.SetCenter({ 7.0f, -2.0f });
	camera.SetZoom(2.0f);

	EditorCamera loaded;
	loaded.FromJson(camera.ToJson());
	EXPECT_FLOAT_EQ(loaded.GetCenter().x, 7.0f);
	EXPECT_FLOAT_EQ(loaded.GetCenter().y, -2.0f);
	EXPECT_FLOAT_EQ(loaded.GetZoom(), 2.0f);

	EditorCamera fresh;
	fresh.FromJson(Json{ { "center", "nowhere" }, { "zoom", -4 } });
	EXPECT_FLOAT_EQ(fresh.GetCenter().x, 0.0f);
	EXPECT_GT(fresh.GetZoom(), 0.0f);
}

// Sections save independently, and a missing section reads as an empty object
TEST(EditorSettings, SavesSectionsIndependently)
{
	TempFolder folder;
	Project project;
	std::string error;
	ASSERT_TRUE(Project::Create(folder.Path(), "Settings", project, error)) << error;

	EXPECT_TRUE(EditorSettings::Load(project, "sceneView").empty());

	EditorSettings::Save(project, "sceneView", Json{ { "grid", false }, { "snapSize", 0.5f } });
	EditorSettings::Save(project, "playMode", Json{ { "tint", Json::array({ 1, 2, 3, 4 }) } });

	const Json sceneView = EditorSettings::Load(project, "sceneView");
	EXPECT_EQ(sceneView["grid"], false);
	EXPECT_FLOAT_EQ(sceneView["snapSize"].get<float>(), 0.5f);
	EXPECT_EQ(EditorSettings::Load(project, "playMode")["tint"].size(), 4u);
}
