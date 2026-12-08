/*------------------------------
| File: CommandTests.cpp
| Author: Chandler Mays
------------------------------*/
/*--------------------------------------------------------------------------------------------------
| Test Suite: Editor Commands and Undo
| ------------------------------------
| Role:
|	Checks every EditorCommand through the SceneDocument's undo history.
|
| Responsibility:
|	Covers property and field changes with undo, redo and the save point, delete and restore
|	with the same IDs and places, duplicates with fresh IDs that redo identically, reparenting
|	that keeps the world pose, adding and removing Components (MissingComponents included),
|	enabling Components, compound commands and their rollback, top-most selection, and Open
|	clearing the history.
--------------------------------------------------------------------------------------------------*/
#include "Support/EditorTestSupport.h"

#include "Editor/EditorCommands.h"
#include "Editor/EditorSelection.h"

#include "CaledonEngine/Systems/Assets/AssetPath.h"
#include "CaledonEngine/Systems/Module/ComponentRegistry.h"
#include "CaledonEngine/Systems/Physics/Components/BoxCollider2D.h"
#include "CaledonEngine/Systems/Physics/Components/RigidBody2D.h"
#include "CaledonEngine/Systems/Rendering/Components/SpriteComponent.h"
#include "CaledonEngine/Systems/Scene/GameObject.h"
#include "CaledonEngine/Systems/Scene/MissingComponent.h"
#include "CaledonEngine/Systems/Scene/Scene.h"
#include "CaledonEngine/Systems/Scene/SceneSerializer.h"
#include "CaledonEngine/Systems/Scene/Transform.h"

#include <cmath>

using namespace CaledonEngine;
using namespace CaledonEditor;
using namespace CaledonTests;

namespace
{
	/*-------------------------------------------------------------------------
	| --- RootNames: Returns the scene's live root names, comma-separated --- |
	-------------------------------------------------------------------------*/
	std::string RootNames(const Scene& scene)
	{
		std::string names;
		for (const auto& pObject : scene.GetGameObjects())
		{
			if (!pObject->IsPendingDestroy())
				names += pObject->GetName() + ",";
		}
		return names;
	}

	/*---------------------------------------------------------------
	| --- IsNear: Compares two vectors within a small tolerance --- |
	---------------------------------------------------------------*/
	bool IsNear(const Vector2f& a, const Vector2f& b)
	{
		return std::abs(a.x - b.x) < 1e-3f && std::abs(a.y - b.y) < 1e-3f;
	}

	/*--------------------------------------------------------------------------------------------------
	| CommandTest
	| ------------------------------------
	| Role:
	|	Fixture: a document whose scene has roots A (with children A1 and A2), B and C.
	|
	| Responsibility:
	|	Builds the hierarchy after the New Scene's Main Camera, so A is at index 1.
	--------------------------------------------------------------------------------------------------*/
	class CommandTest : public DocumentTest
	{
	protected:
		GameObject* m_pA = nullptr;
		GameObject* m_pA1 = nullptr;
		GameObject* m_pB = nullptr;
		GameObject* m_pC = nullptr;

		void SetUp() override
		{
			DocumentTest::SetUp();
			if (HasFatalFailure())
				return;

			m_pA = MakeObject(EditScene(), "A");
			m_pB = MakeObject(EditScene(), "B");
			m_pC = MakeObject(EditScene(), "C");
			m_pA1 = MakeObject(EditScene(), "A1", {}, m_pA);
			MakeObject(EditScene(), "A2", {}, m_pA);
		}
	};
}

// A property change applies, undoes back to clean, and redoes; the step is named for the property
TEST_F(CommandTest, PropertyChangeUndoesAndRedoes)
{
	EXPECT_FALSE(Document().IsDirty());
	Transform& transform = m_pA->GetTransform();
	ASSERT_TRUE(Document().Execute(std::make_unique<PropertyCommand>(ComponentRef::Of(transform), "Position",
		PropertyValue{ transform.GetLocalPosition() }, PropertyValue{ Vector2f{ 5.0f, 6.0f } })));

	EXPECT_TRUE(IsNear(transform.GetLocalPosition(), { 5.0f, 6.0f }));
	EXPECT_TRUE(Document().IsDirty());
	EXPECT_TRUE(EditScene().IsDirty());
	EXPECT_EQ(Document().GetHistory().GetUndoName(), "Change Position");

	ASSERT_TRUE(Document().Undo());
	EXPECT_TRUE(IsNear(transform.GetLocalPosition(), { 0.0f, 0.0f }));
	EXPECT_FALSE(Document().IsDirty());
	EXPECT_FALSE(EditScene().IsDirty());

	ASSERT_TRUE(Document().Redo());
	EXPECT_TRUE(IsNear(transform.GetLocalPosition(), { 5.0f, 6.0f }));
}

// Saving sets the save point; undoing away from it is dirty, and a new branch makes it unreachable
TEST_F(CommandTest, TracksTheSavePoint)
{
	Transform& transform = m_pA->GetTransform();
	Document().Execute(std::make_unique<PropertyCommand>(ComponentRef::Of(transform), "Position",
		PropertyValue{ transform.GetLocalPosition() }, PropertyValue{ Vector2f{ 5.0f, 6.0f } }));
	ASSERT_TRUE(Document().SaveAs(AssetPath{ "Assets/Scenes/T.scene" }, m_error)) << m_error;
	EXPECT_FALSE(Document().IsDirty());

	Document().Undo();
	EXPECT_TRUE(Document().IsDirty());
	Document().Redo();
	EXPECT_FALSE(Document().IsDirty());

	Document().Undo();
	Document().Execute(std::make_unique<GameObjectFieldCommand>(m_pA->GetID(), GameObjectFieldCommand::Field::Name,
		PropertyValue{ std::string{ "A" } }, PropertyValue{ std::string{ "A!" } }));
	Document().Undo();
	EXPECT_TRUE(Document().IsDirty()) << "The saved state is on a discarded branch";
}

// Deleting a subtree and undoing brings back the same IDs, place and Component values
TEST_F(CommandTest, DeleteRestoresIdsAndPlaces)
{
	{
		auto pBox = std::make_unique<BoxCollider2D>();
		pBox->SetSize({ 3.0f, 4.0f });
		m_pA1->AddComponent(std::move(pBox));
	}
	const std::uint64_t idA = m_pA->GetID();
	const std::uint64_t idA1 = m_pA1->GetID();
	const int indexA = m_pA->GetSiblingIndex();

	ASSERT_TRUE(Document().Execute(std::make_unique<DeleteObjectsCommand>(std::vector<std::uint64_t>{ idA })));
	EXPECT_EQ(EditScene().FindGameObject(idA), nullptr);
	EXPECT_EQ(EditScene().FindGameObject(idA1), nullptr);

	ASSERT_TRUE(Document().Undo());
	GameObject* pA = EditScene().FindGameObject(idA);
	GameObject* pA1 = EditScene().FindGameObject(idA1);
	ASSERT_TRUE(pA && pA1);
	EXPECT_EQ(pA1->GetParent(), pA);
	EXPECT_EQ(pA->GetSiblingIndex(), indexA);
	ASSERT_NE(pA1->GetComponent<BoxCollider2D>(), nullptr);
	EXPECT_TRUE(IsNear(pA1->GetComponent<BoxCollider2D>()->GetSize(), { 3.0f, 4.0f }));

	ASSERT_TRUE(Document().Redo());
	EXPECT_EQ(EditScene().FindGameObject(idA), nullptr);
}

// Deleting several roots and undoing keeps their order
TEST_F(CommandTest, MultiDeleteKeepsOrder)
{
	const std::string before = RootNames(EditScene());
	Document().Execute(std::make_unique<DeleteObjectsCommand>(std::vector<std::uint64_t>{ m_pA->GetID(), m_pC->GetID() }));
	EXPECT_NE(RootNames(EditScene()), before);
	Document().Undo();
	EXPECT_EQ(RootNames(EditScene()), before);
}

// A duplicate gets fresh IDs (children too), lands after the original, and redo recreates the same IDs
TEST_F(CommandTest, DuplicateUsesFreshIds)
{
	SceneSerializer serializer{ *m_pEngine->pRegistry };
	std::string snapshot;
	ASSERT_TRUE(serializer.SaveGameObjectsToString({ m_pA }, snapshot));

	auto pCommand = std::make_unique<CreateObjectsCommand>("Duplicate", snapshot, 0, m_pA->GetSiblingIndex() + 1, true);
	CreateObjectsCommand* pRaw = pCommand.get();
	ASSERT_TRUE(Document().Execute(std::move(pCommand)));

	const std::vector<std::uint64_t> ids = pRaw->GetCreatedIDs();
	ASSERT_EQ(ids.size(), 1u);
	EXPECT_NE(ids[0], m_pA->GetID());
	GameObject* pCopy = EditScene().FindGameObject(ids[0]);
	ASSERT_NE(pCopy, nullptr);
	EXPECT_EQ(pCopy->GetSiblingIndex(), m_pA->GetSiblingIndex() + 1);
	ASSERT_EQ(pCopy->GetChildren().size(), 2u);
	EXPECT_NE(pCopy->GetChildren()[0]->GetID(), m_pA1->GetID());
	const std::uint64_t childId = pCopy->GetChildren()[0]->GetID();

	Document().Undo();
	EXPECT_EQ(EditScene().FindGameObject(ids[0]), nullptr);
	Document().Redo();
	EXPECT_NE(EditScene().FindGameObject(ids[0]), nullptr);
	EXPECT_NE(EditScene().FindGameObject(childId), nullptr);
}

// Reparenting keeps the world pose; undo restores the exact local values and place
TEST_F(CommandTest, ReparentKeepsTheWorldPose)
{
	m_pA->GetTransform().SetLocalPosition({ 1.0f, 0.0f });
	m_pA->GetTransform().SetLocalRotation(30.0f);
	m_pA->GetTransform().SetLocalScale({ 2.0f, 2.0f });
	m_pB->GetTransform().SetLocalPosition({ 0.1f, 0.2f });
	m_pB->GetTransform().SetLocalRotation(5.0f);
	const Vector2f worldPosition = m_pB->GetTransform().GetPosition();
	const float worldRotation = m_pB->GetTransform().GetRotation();
	const int indexB = m_pB->GetSiblingIndex();

	ASSERT_TRUE(Document().Execute(std::make_unique<ReparentCommand>(m_pB->GetID(), m_pA->GetID(), 0)));
	EXPECT_EQ(m_pB->GetParent(), m_pA);
	EXPECT_EQ(m_pB->GetSiblingIndex(), 0);
	EXPECT_TRUE(IsNear(m_pB->GetTransform().GetPosition(), worldPosition));
	EXPECT_NEAR(m_pB->GetTransform().GetRotation(), worldRotation, 1e-3f);

	ASSERT_TRUE(Document().Undo());
	EXPECT_EQ(m_pB->GetParent(), nullptr);
	EXPECT_TRUE(IsNear(m_pB->GetTransform().GetLocalPosition(), { 0.1f, 0.2f }));
	EXPECT_FLOAT_EQ(m_pB->GetTransform().GetLocalRotation(), 5.0f);
	EXPECT_EQ(m_pB->GetSiblingIndex(), indexB);
}

// Add and Remove Component undo; a removed Component comes back in its place; the Transform stays
TEST_F(CommandTest, AddsAndRemovesComponents)
{
	ASSERT_TRUE(Document().Execute(std::make_unique<AddComponentCommand>(m_pB->GetID(), "RigidBody2D")));
	EXPECT_NE(m_pB->GetComponent<RigidBody2D>(), nullptr);
	Document().Undo();
	EXPECT_EQ(m_pB->GetComponent<RigidBody2D>(), nullptr);

	m_pC->AddComponent(std::make_unique<BoxCollider2D>());
	auto pOwnedSprite = std::make_unique<SpriteComponent>();
	pOwnedSprite->SetTexturePath("Assets/x.png");
	m_pC->AddComponent(std::move(pOwnedSprite), 1);
	SpriteComponent* pSprite = m_pC->GetComponent<SpriteComponent>();
	ASSERT_EQ(m_pC->GetAllComponents()[1].get(), pSprite);

	ASSERT_TRUE(Document().Execute(std::make_unique<RemoveComponentCommand>(ComponentRef::Of(*pSprite))));
	EXPECT_TRUE(m_pC->GetComponents<SpriteComponent>().empty());
	Document().Undo();
	const std::vector<SpriteComponent*> sprites = m_pC->GetComponents<SpriteComponent>();
	ASSERT_EQ(sprites.size(), 1u);
	EXPECT_EQ(sprites[0]->GetTexturePath(), "Assets/x.png");
	EXPECT_EQ(m_pC->GetAllComponents()[1].get(), sprites[0]) << "Back in its place";

	EXPECT_FALSE(Document().Execute(std::make_unique<RemoveComponentCommand>(ComponentRef::Of(m_pC->GetTransform()))));
}

// A MissingComponent can be removed and restored with its data
TEST_F(CommandTest, RemovesAndRestoresMissingComponents)
{
	m_pC->AddComponent(std::make_unique<MissingComponent>("Fancy", "{\"type\":\"Fancy\",\"properties\":{\"x\":1}}"));
	MissingComponent* pMissing = m_pC->GetComponent<MissingComponent>();
	ASSERT_NE(pMissing, nullptr);

	ASSERT_TRUE(Document().Execute(std::make_unique<RemoveComponentCommand>(ComponentRef::Of(*pMissing))));
	EXPECT_EQ(m_pC->GetComponent<MissingComponent>(), nullptr);
	Document().Undo();
	pMissing = m_pC->GetComponent<MissingComponent>();
	ASSERT_NE(pMissing, nullptr);
	EXPECT_EQ(pMissing->GetOriginalTypeName(), "Fancy");
	EXPECT_NE(pMissing->GetSerializedData().find("\"x\":1"), std::string::npos);
}

// A compound command is one undo step; enabling a Component undoes
TEST_F(CommandTest, CompoundIsOneStep)
{
	auto pCompound = std::make_unique<CompoundCommand>("Set Inactive");
	pCompound->Add(std::make_unique<GameObjectFieldCommand>(m_pA->GetID(), GameObjectFieldCommand::Field::Active, PropertyValue{ true }, PropertyValue{ false }));
	pCompound->Add(std::make_unique<GameObjectFieldCommand>(m_pB->GetID(), GameObjectFieldCommand::Field::Active, PropertyValue{ true }, PropertyValue{ false }));
	ASSERT_TRUE(Document().Execute(std::move(pCompound)));
	EXPECT_FALSE(m_pA->IsActive());
	EXPECT_FALSE(m_pB->IsActive());
	Document().Undo();
	EXPECT_TRUE(m_pA->IsActive());
	EXPECT_TRUE(m_pB->IsActive());

	m_pC->AddComponent(std::make_unique<SpriteComponent>());
	SpriteComponent* pSprite = m_pC->GetComponent<SpriteComponent>();
	Document().Execute(std::make_unique<ComponentActiveCommand>(ComponentRef::Of(*pSprite), false));
	EXPECT_FALSE(pSprite->IsActive());
	Document().Undo();
	EXPECT_TRUE(pSprite->IsActive());
}

// A compound command whose part fails rolls back the parts that ran
TEST_F(CommandTest, CompoundRollsBackOnFailure)
{
	auto pCompound = std::make_unique<CompoundCommand>("Rename");
	pCompound->Add(std::make_unique<GameObjectFieldCommand>(m_pA->GetID(), GameObjectFieldCommand::Field::Name, PropertyValue{ m_pA->GetName() }, PropertyValue{ std::string{ "Z" } }));
	pCompound->Add(std::make_unique<GameObjectFieldCommand>(999, GameObjectFieldCommand::Field::Name, PropertyValue{ std::string{} }, PropertyValue{ std::string{ "Q" } }));
	EXPECT_FALSE(Document().Execute(std::move(pCompound)));
	EXPECT_EQ(m_pA->GetName(), "A");
	EXPECT_FALSE(Document().GetHistory().CanUndo());
}

// Top-most selection skips selected descendants; Prune drops destroyed objects
TEST_F(CommandTest, SelectionFindsTopMostAndPrunes)
{
	EditorSelection selection;
	selection.Set({ m_pA->GetID(), m_pA1->GetID(), m_pC->GetID() });
	const std::vector<GameObject*> topMost = selection.GetTopMost(EditScene());
	ASSERT_EQ(topMost.size(), 2u);
	EXPECT_EQ(topMost[0], m_pA);
	EXPECT_EQ(topMost[1], m_pC);

	m_pA1->Destroy();
	EditScene().FlushPendingChanges();
	selection.Prune(&EditScene());
	EXPECT_EQ(selection.GetIDs().size(), 2u);
}

// Opening a scene clears the history and starts clean
TEST_F(CommandTest, OpenClearsTheHistory)
{
	ASSERT_TRUE(Document().SaveAs(AssetPath{ "Assets/Scenes/T.scene" }, m_error)) << m_error;
	Document().Execute(std::make_unique<GameObjectFieldCommand>(m_pA->GetID(), GameObjectFieldCommand::Field::Name,
		PropertyValue{ std::string{ "A" } }, PropertyValue{ std::string{ "A!" } }));
	ASSERT_TRUE(Document().Open(AssetPath{ "Assets/Scenes/T.scene" }, m_error)) << m_error;
	EXPECT_FALSE(Document().GetHistory().CanUndo());
	EXPECT_FALSE(Document().IsDirty());
}
