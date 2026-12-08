/*------------------------------
| File: SceneDocumentTests.cpp
| Author: Chandler Mays
------------------------------*/
/*--------------------------------------------------------------------------------------------------
| Test Suite: Scene Document and Play Mode
| ------------------------------------
| Role:
|	Checks the open scene's life cycle in the SceneDocument: New, Save As, Open, and the Play
|	copy that Play and Stop make and destroy.
|
| Responsibility:
|	Covers New Scene's clean Main Camera, saving and reopening, and Play mode: the copy keeps IDs
|	and current values, owns the active physics, takes edits without recording or dirtying them,
|	refuses Undo, Redo, Save, Save As and Open, and Stop returns to the untouched open scene with
|	its history, dirty state and selection intact. Untitled scenes play, New ends Play, and a
|	second Stop is harmless.
--------------------------------------------------------------------------------------------------*/
#include "Support/EditorTestSupport.h"

#include "Editor/EditorCommands.h"
#include "Editor/EditorSelection.h"

#include "CaledonEngine/Systems/Assets/AssetPath.h"
#include "CaledonEngine/Systems/Physics/Components/RigidBody2D.h"
#include "CaledonEngine/Systems/Physics/Physics2DSubsystem.h"
#include "CaledonEngine/Systems/Rendering/Components/SpriteComponent.h"
#include "CaledonEngine/Systems/Scene/GameObject.h"
#include "CaledonEngine/Systems/Scene/Scene.h"
#include "CaledonEngine/Systems/Scene/SceneSubsystem.h"
#include "CaledonEngine/Systems/Scene/Transform.h"

#include <memory>

using namespace CaledonEngine;
using namespace CaledonEditor;
using namespace CaledonTests;

namespace
{
	/*--------------------------------------------------------------------------------------------------
	| DestroyWatch
	| ------------------------------------
	| Role:
	|	Reports when the Scene holding it is destroyed.
	|
	| Responsibility:
	|	Sets a flag from its destructor. Tests check the flag instead of looking up a destroyed
	|	Scene's address, which the allocator may already have given to a new Scene.
	--------------------------------------------------------------------------------------------------*/
	class DestroyWatch final : public Component
	{
	private:
		bool* m_pIsDestroyed;																			// Set when this Component is destroyed

	public:
		explicit DestroyWatch(bool* pIsDestroyed) : m_pIsDestroyed{ pIsDestroyed } {}					// Constructor
		~DestroyWatch() override { *m_pIsDestroyed = true; }											// Destructor: sets the flag

		const std::string& GetTypeName() const override { static const std::string name = "DestroyWatch"; return name; }
	};

	/*---------------------------------------------------------------------------------------
	| --- WatchScene: Adds a DestroyWatch to a new GameObject in the Scene; returns the --- |
	| ---             flag it sets when the Scene is destroyed                          --- |
	---------------------------------------------------------------------------------------*/
	std::shared_ptr<bool> WatchScene(Scene& scene)
	{
		auto pIsDestroyed = std::make_shared<bool>(false);
		MakeObject(scene, "Watch")->AddComponent(std::make_unique<DestroyWatch>(pIsDestroyed.get()));
		return pIsDestroyed;
	}

	/*--------------------------------------------------------------------------------------------------
	| PlayTest
	| ------------------------------------
	| Role:
	|	Fixture: a saved scene with a falling body A at (1, 1), moved to (2, 1) by one recorded
	|	edit, ready to Play.
	|
	| Responsibility:
	|	Gives each test the open scene, A's ID, and the undo step's name before Play.
	--------------------------------------------------------------------------------------------------*/
	class PlayTest : public DocumentTest
	{
	protected:
		Scene* m_pEditScene = nullptr;
		GameObject* m_pA = nullptr;
		std::uint64_t m_idA = 0;
		std::string m_undoName;

		void SetUp() override
		{
			DocumentTest::SetUp();
			if (HasFatalFailure())
				return;

			m_pEditScene = &EditScene();
			m_pA = MakeObject(*m_pEditScene, "A", { 1.0f, 1.0f });
			m_pA->AddComponent(std::make_unique<SpriteComponent>());
			m_pA->AddComponent(std::make_unique<RigidBody2D>());
			m_idA = m_pA->GetID();
			ASSERT_TRUE(Document().SaveAs(AssetPath{ "Assets/Scenes/P.scene" }, m_error)) << m_error;

			ASSERT_TRUE(Document().Execute(std::make_unique<PropertyCommand>(ComponentRef::Of(m_pA->GetTransform()), "Position",
				PropertyValue{ Vector2f{ 1.0f, 1.0f } }, PropertyValue{ Vector2f{ 2.0f, 1.0f } })));
			m_undoName = Document().GetHistory().GetUndoName();
		}
	};
}

// New Scene holds only a clean Main Camera
TEST_F(DocumentTest, NewSceneHasACleanMainCamera)
{
	ASSERT_EQ(EditScene().GetGameObjects().size(), 1u);
	EXPECT_EQ(EditScene().GetGameObjects()[0]->GetName(), "Main Camera");
	EXPECT_FALSE(Document().IsDirty());
	EXPECT_FALSE(Document().HasFile());
}

// Save As writes the file, and Open reads it back with the same objects
TEST_F(DocumentTest, SavesAndReopens)
{
	GameObject* pObject = MakeObject(EditScene(), "Saved", { 3.0f, 4.0f });
	const std::uint64_t id = pObject->GetID();
	Document().MarkSceneDirty();
	ASSERT_TRUE(Document().SaveAs(AssetPath{ "Assets/Scenes/One.scene" }, m_error)) << m_error;
	EXPECT_TRUE(std::filesystem::exists(m_project.Resolve(AssetPath{ "Assets/Scenes/One.scene" })));
	EXPECT_FALSE(Document().IsDirty());
	EXPECT_EQ(Document().GetDisplayName(), "One");

	Document().New();
	EXPECT_EQ(EditScene().FindGameObject(id), nullptr);

	ASSERT_TRUE(Document().Open(AssetPath{ "Assets/Scenes/One.scene" }, m_error)) << m_error;
	GameObject* pReopened = EditScene().FindGameObject(id);
	ASSERT_NE(pReopened, nullptr);
	EXPECT_FLOAT_EQ(pReopened->GetTransform().GetPosition().x, 3.0f);
}

// Play makes a copy with the same IDs and current values, and its physics is the active one
TEST_F(PlayTest, PlayCopiesTheScene)
{
	ASSERT_TRUE(Document().BeginPlay(m_error)) << m_error;
	Scene* pPlayScene = Document().GetScene();
	EXPECT_TRUE(Document().IsPlaying());
	EXPECT_NE(pPlayScene, m_pEditScene);
	EXPECT_EQ(Document().GetEditScene(), m_pEditScene);
	EXPECT_EQ(m_pEngine->pScenes->GetCurrentScene(), pPlayScene);
	EXPECT_NE(pPlayScene->GetPhysicsScene2D(), m_pEditScene->GetPhysicsScene2D());
	EXPECT_EQ(&m_pEngine->pPhysics->GetActivePhysicsScene(), pPlayScene->GetPhysicsScene2D());

	GameObject* pPlayA = pPlayScene->FindGameObject(m_idA);
	ASSERT_NE(pPlayA, nullptr);
	EXPECT_NE(pPlayA, m_pA);
	EXPECT_FLOAT_EQ(pPlayA->GetTransform().GetPosition().x, 2.0f);
}

// Edits in Play apply to the copy only, are not recorded, and Undo, Redo and file operations are refused
TEST_F(PlayTest, PlayEditsAreUnrecorded)
{
	ASSERT_TRUE(Document().BeginPlay(m_error)) << m_error;
	GameObject* pPlayA = Document().GetScene()->FindGameObject(m_idA);
	ASSERT_NE(pPlayA, nullptr);

	ASSERT_TRUE(Document().Execute(std::make_unique<PropertyCommand>(ComponentRef::Of(pPlayA->GetTransform()), "Position",
		PropertyValue{ Vector2f{ 2.0f, 1.0f } }, PropertyValue{ Vector2f{ 9.0f, 9.0f } })));
	EXPECT_FLOAT_EQ(pPlayA->GetTransform().GetPosition().x, 9.0f);
	EXPECT_FLOAT_EQ(m_pA->GetTransform().GetPosition().x, 2.0f);
	EXPECT_EQ(Document().GetHistory().GetUndoName(), m_undoName);
	EXPECT_FALSE(Document().GetHistory().CanRedo());

	Document().PushApplied(std::make_unique<PropertyCommand>(ComponentRef::Of(pPlayA->GetTransform()), "Position",
		PropertyValue{ Vector2f{ 9.0f, 9.0f } }, PropertyValue{ Vector2f{ 9.0f, 9.0f } }));
	EXPECT_EQ(Document().GetHistory().GetUndoName(), m_undoName) << "PushApplied is dropped too";

	EXPECT_FALSE(Document().Undo());
	EXPECT_FALSE(Document().Redo());
	EXPECT_FALSE(Document().Save(m_error));
	EXPECT_EQ(m_error, "Stop Play mode first");
	EXPECT_FALSE(Document().SaveAs(AssetPath{ "Assets/Scenes/Q.scene" }, m_error));
	EXPECT_FALSE(Document().Open(AssetPath{ "Assets/Scenes/P.scene" }, m_error));
	EXPECT_FALSE(std::filesystem::exists(m_project.Resolve(AssetPath{ "Assets/Scenes/Q.scene" })));
}

// Physics steps the copy only: it falls while the open scene stays still
TEST_F(PlayTest, PhysicsStepsTheCopyOnly)
{
	ASSERT_TRUE(Document().BeginPlay(m_error)) << m_error;
	GameObject* pPlayA = Document().GetScene()->FindGameObject(m_idA);
	ASSERT_NE(pPlayA, nullptr);

	for (int i = 0; i < 30; ++i)
		m_pEngine->pPhysics->Simulate(1.0f / 60.0f);

	EXPECT_LT(pPlayA->GetTransform().GetPosition().y, 1.0f);
	EXPECT_FLOAT_EQ(m_pA->GetTransform().GetPosition().y, 1.0f);
}

// Stop destroys the copy and restores the open scene, its physics, history, dirty state and selection
TEST_F(PlayTest, StopRestoresTheOpenScene)
{
	EditorSelection selection;
	selection.Select(m_idA);

	ASSERT_TRUE(Document().BeginPlay(m_error)) << m_error;
	Scene* pPlayScene = Document().GetScene();
	const std::shared_ptr<bool> pIsCopyDestroyed = WatchScene(*pPlayScene);
	GameObject* pMade = MakeObject(*pPlayScene, "Made");
	selection.Toggle(pMade->GetID());

	Document().EndPlay();
	selection.Prune(Document().GetScene());

	EXPECT_FALSE(Document().IsPlaying());
	EXPECT_EQ(Document().GetScene(), m_pEditScene);
	EXPECT_EQ(m_pEngine->pScenes->GetCurrentScene(), m_pEditScene);
	EXPECT_EQ(&m_pEngine->pPhysics->GetActivePhysicsScene(), m_pEditScene->GetPhysicsScene2D());
	EXPECT_TRUE(*pIsCopyDestroyed) << "The copy is destroyed";
	EXPECT_EQ(selection.GetIDs(), (std::vector<std::uint64_t>{ m_idA })) << "Objects made in Play leave the selection";

	EXPECT_FLOAT_EQ(m_pA->GetTransform().GetPosition().x, 2.0f);
	EXPECT_TRUE(Document().IsDirty());
	EXPECT_EQ(Document().GetHistory().GetUndoName(), m_undoName);
	ASSERT_TRUE(Document().Undo());
	EXPECT_FLOAT_EQ(m_pA->GetTransform().GetPosition().x, 1.0f);
}

// An untitled scene plays, New ends Play, and Stop twice is harmless
TEST_F(DocumentTest, PlayEdgeCases)
{
	ASSERT_TRUE(Document().BeginPlay(m_error)) << m_error;
	EXPECT_TRUE(Document().IsPlaying());
	const std::shared_ptr<bool> pIsCopyDestroyed = WatchScene(*Document().GetScene());

	Document().New();
	EXPECT_FALSE(Document().IsPlaying());
	EXPECT_TRUE(*pIsCopyDestroyed) << "New destroys the Play copy";
	EXPECT_EQ(m_pEngine->pScenes->GetCurrentScene(), Document().GetScene());

	ASSERT_TRUE(Document().BeginPlay(m_error)) << m_error;
	Document().EndPlay();
	Document().EndPlay();
	EXPECT_FALSE(Document().IsPlaying());
}
