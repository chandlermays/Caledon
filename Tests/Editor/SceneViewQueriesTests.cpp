/*------------------------------
| File: SceneViewQueriesTests.cpp
| Author: Chandler Mays
------------------------------*/
/*--------------------------------------------------------------------------------------------------
| Test Suite: Scene View Queries
| ------------------------------------
| Role:
|	Checks the Scene view's picking, box selection, move snapping and framing bounds without
|	ImGui (the panel's wiring is checked by hand).
|
| Responsibility:
|	Covers icons picked before sprites, higher layers over lower ones, rotated sprites tested in
|	local space, circles as ellipses, boxes that touch sprites and icons, axis-locked and
|	grid-snapped moves, and the bounds a selection frames.
--------------------------------------------------------------------------------------------------*/
#include "Support/TestSupport.h"

#include "Editor/SceneViewQueries.h"

#include "CaledonEngine/Systems/Rendering/Camera/Camera2D.h"
#include "CaledonEngine/Systems/Rendering/Camera/CameraView2D.h"
#include "CaledonEngine/Systems/Rendering/Components/SpriteComponent.h"
#include "CaledonEngine/Systems/Scene/GameObject.h"
#include "CaledonEngine/Systems/Scene/Scene.h"
#include "CaledonEngine/Systems/Scene/Transform.h"

#include <gtest/gtest.h>

#include <algorithm>

using namespace CaledonEngine;
using namespace CaledonEditor;
using namespace CaledonTests;
namespace Queries = CaledonEditor::SceneViewQueries;

namespace
{
	/*--------------------------------------------------------------------------------------------------
	| QueryTest
	| ------------------------------------
	| Role:
	|	Fixture: a scene seen at 100 pixels per unit, centered on the origin, in an 800x600 view.
	|
	| Responsibility:
	|	Holds a Main Camera at the origin (an icon), A (a 1x1 square at the origin), B (a square
	|	at (3, 0) on layer 1) and E (an empty object at (-3, 1), so an icon), and converts world
	|	points to the view's pixels.
	--------------------------------------------------------------------------------------------------*/
	class QueryTest : public ::testing::Test
	{
	protected:
		Scene m_scene;
		CameraView2D m_view{ { 0.0f, 0.0f }, 100.0f, RectFloat{ 0.0f, 0.0f, 800.0f, 600.0f } };
		GameObject* m_pCamera = nullptr;
		GameObject* m_pA = nullptr;
		GameObject* m_pB = nullptr;
		GameObject* m_pE = nullptr;

		void SetUp() override
		{
			m_pCamera = m_scene.AddGameObject(Camera2D::CreateMainCameraObject());
			m_pA = MakeObject(m_scene, "A");
			m_pA->AddComponent(std::make_unique<SpriteComponent>());
			m_pB = MakeObject(m_scene, "B", { 3.0f, 0.0f });
			m_pB->AddComponent(std::make_unique<SpriteComponent>());
			m_pB->GetComponent<SpriteComponent>()->SetLayer(1);
			m_pE = MakeObject(m_scene, "E", { -3.0f, 1.0f });
		}

		Vector2f Screen(const Vector2f& world) const { return m_view.WorldToScreenPoint(world); }
		std::uint64_t PickAt(const Vector2f& world, bool includeIcons = true) const { return Queries::Pick(m_scene, m_view, Screen(world), includeIcons); }
		std::vector<std::uint64_t> BoxBetween(const Vector2f& a, const Vector2f& b) const { return Queries::FindInBox(m_scene, m_view, Screen(a), Screen(b), true); }

		static bool Has(const std::vector<std::uint64_t>& ids, const GameObject* pObject)
		{
			return std::find(ids.begin(), ids.end(), pObject->GetID()) != ids.end();
		}
	};
}

// Sprites are picked where they are drawn; empty space picks nothing
TEST_F(QueryTest, PicksSprites)
{
	EXPECT_EQ(PickAt({ 0.2f, 0.1f }), m_pA->GetID());
	EXPECT_EQ(PickAt({ 3.0f, 0.0f }), m_pB->GetID());
	EXPECT_EQ(PickAt({ 1.5f, 2.5f }), 0u);
}

// Icons (objects with no sprite) are drawn on top, so they are picked first
TEST_F(QueryTest, PicksIconsFirst)
{
	EXPECT_EQ(PickAt({ -3.0f, 1.0f }), m_pE->GetID());
	EXPECT_EQ(PickAt({ 0.0f, 0.0f }), m_pCamera->GetID()) << "The camera's icon is over A";
	EXPECT_EQ(PickAt({ 0.0f, 0.0f }, false), m_pA->GetID()) << "With icons hidden, A is under the cursor";
}

// Overlapping sprites: the higher layer wins
TEST_F(QueryTest, PicksTheHigherLayer)
{
	m_pB->GetTransform().SetLocalPosition({ 0.3f, 0.0f });
	EXPECT_EQ(PickAt({ 0.4f, -0.3f }), m_pB->GetID());
}

// A rotated sprite is tested in its own space: a 45-degree square is a diamond
TEST_F(QueryTest, PicksRotatedSpritesInLocalSpace)
{
	m_pA->GetTransform().SetLocalRotation(45.0f);
	m_pA->GetTransform().SetLocalPosition({ 0.0f, -2.0f });
	EXPECT_EQ(PickAt({ 0.45f, -1.55f }), 0u) << "The old corner is outside the diamond";
	EXPECT_EQ(PickAt({ 0.0f, -1.35f }), m_pA->GetID()) << "The diamond's top tip";
}

// A circle sprite is picked inside the circle, not in its bounding square's corners
TEST_F(QueryTest, PicksCirclesAsEllipses)
{
	m_pB->GetComponent<SpriteComponent>()->SetShapeType(ShapeType::kCircle);
	EXPECT_EQ(PickAt({ 3.0f, 0.45f }), m_pB->GetID());
	EXPECT_EQ(PickAt({ 3.45f, 0.45f }), 0u);
}

// A box takes every sprite and icon it touches
TEST_F(QueryTest, BoxSelectsWhatItTouches)
{
	const std::vector<std::uint64_t> found = BoxBetween({ -0.8f, 0.8f }, { 3.2f, -0.8f });
	EXPECT_EQ(found.size(), 3u);
	EXPECT_TRUE(Has(found, m_pA));
	EXPECT_TRUE(Has(found, m_pB));
	EXPECT_TRUE(Has(found, m_pCamera));

	const std::vector<std::uint64_t> iconOnly = BoxBetween({ -3.3f, 1.3f }, { -2.7f, 0.7f });
	ASSERT_EQ(iconOnly.size(), 1u);
	EXPECT_EQ(iconOnly[0], m_pE->GetID());

	EXPECT_TRUE(BoxBetween({ 1.2f, 2.5f }, { 1.8f, 2.0f }).empty());
}

// Axis handles lock a move to one axis; snapping lands the moved point on the grid
TEST(SceneViewQueries, ConstrainsAndSnapsMoves)
{
	using Queries::MoveAxis;

	const Vector2f free = Queries::ConstrainMove({ 0.0f, 0.0f }, { 0.3f, 0.37f }, MoveAxis::Free, 0.0f);
	EXPECT_FLOAT_EQ(free.x, 0.3f);
	EXPECT_FLOAT_EQ(free.y, 0.37f);

	const Vector2f alongX = Queries::ConstrainMove({ 0.0f, 0.0f }, { 0.3f, 0.37f }, MoveAxis::X, 0.0f);
	EXPECT_FLOAT_EQ(alongX.y, 0.0f);

	const Vector2f snappedY = Queries::ConstrainMove({ 0.0f, 0.0f }, { 0.3f, 0.37f }, MoveAxis::Y, 0.25f);
	EXPECT_FLOAT_EQ(snappedY.x, 0.0f);
	EXPECT_FLOAT_EQ(snappedY.y, 0.25f);

	// Off-grid start: the destination, not the delta, is rounded
	const Vector2f snappedFree = Queries::ConstrainMove({ 0.1f, 0.0f }, { 0.3f, 0.2f }, MoveAxis::Free, 0.5f);
	EXPECT_NEAR(snappedFree.x, 0.4f, 1e-5f);
	EXPECT_NEAR(snappedFree.y, 0.0f, 1e-5f);
}

// The framed bounds cover each object's position and drawn sprite corners
TEST_F(QueryTest, MeasuresSelectionBounds)
{
	Vector2f min;
	Vector2f max;
	EXPECT_FALSE(Queries::SelectionBounds({}, min, max));

	ASSERT_TRUE(Queries::SelectionBounds({ m_pB }, min, max));
	EXPECT_NEAR(min.x, 2.5f, 1e-4f);
	EXPECT_NEAR(min.y, -0.5f, 1e-4f);
	EXPECT_NEAR(max.x, 3.5f, 1e-4f);
	EXPECT_NEAR(max.y, 0.5f, 1e-4f);

	ASSERT_TRUE(Queries::SelectionBounds({ m_pB, m_pE }, min, max));
	EXPECT_NEAR(min.x, -3.0f, 1e-4f) << "E adds only its position";
	EXPECT_NEAR(max.y, 1.0f, 1e-4f);
}

// The distance from a point to a segment (used for the gizmo's axis handles)
TEST(SceneViewQueries, MeasuresDistanceToSegments)
{
	EXPECT_NEAR(Queries::DistanceToSegment({ 5.0f, 3.0f }, { 0.0f, 0.0f }, { 10.0f, 0.0f }), 3.0f, 1e-5f);
	EXPECT_NEAR(Queries::DistanceToSegment({ -4.0f, 3.0f }, { 0.0f, 0.0f }, { 10.0f, 0.0f }), 5.0f, 1e-5f) << "Past the end";
	EXPECT_NEAR(Queries::DistanceToSegment({ 3.0f, 4.0f }, { 0.0f, 0.0f }, { 0.0f, 0.0f }), 5.0f, 1e-5f) << "A zero-length segment";
}
