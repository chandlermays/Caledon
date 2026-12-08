/*------------------------------
| File: SerializationTests.cpp
| Author: Chandler Mays
------------------------------*/
/*--------------------------------------------------------------------------------------------------
| Test Suite: Scene Serialization
| ------------------------------------
| Role:
|	Checks that SceneSerializer writes and reads scenes without losing or changing anything.
|
| Responsibility:
|	Covers byte-identical round trips through text and files, kept IDs, hierarchy, tags, layers,
|	active flags and property values of every kind (enums by name, short floats), skipped
|	transient values and destroyed objects, game Components from a registered type, and bad
|	input: each problem is a warning and the rest still loads, unknown types survive as
|	MissingComponents, and unreadable text is refused.
--------------------------------------------------------------------------------------------------*/
#include "Support/TestSupport.h"

#include "CaledonEngine/Systems/Module/ComponentRegistry.h"
#include "CaledonEngine/Systems/Physics/Components/BoxCollider2D.h"
#include "CaledonEngine/Systems/Physics/Components/CircleCollider2D.h"
#include "CaledonEngine/Systems/Physics/Components/RigidBody2D.h"
#include "CaledonEngine/Systems/Reflection/BuiltInComponents.h"
#include "CaledonEngine/Systems/Reflection/ComponentTypeDescriptor.h"
#include "CaledonEngine/Systems/Rendering/Components/SpriteComponent.h"
#include "CaledonEngine/Systems/Scene/GameObject.h"
#include "CaledonEngine/Systems/Scene/MissingComponent.h"
#include "CaledonEngine/Systems/Scene/Scene.h"
#include "CaledonEngine/Systems/Scene/SceneSerializer.h"
#include "CaledonEngine/Systems/Scene/Transform.h"

#include <gtest/gtest.h>

#include <functional>

using namespace CaledonEngine;
using namespace CaledonTests;

namespace
{
	/*--------------------------------------------------------------------------------------------------
	| Mover
	| ------------------------------------
	| Role:
	|	Stands in for a game module's Component in serialization tests.
	|
	| Responsibility:
	|	Exposes a float and a Vector2f property through a registered descriptor.
	--------------------------------------------------------------------------------------------------*/
	class Mover final : public Component
	{
	public:
		float speed = 250.0f;
		Vector2f direction{ 0.0f, 0.0f };

		const std::string& GetTypeName() const override { static const std::string name = "Mover"; return name; }
		float GetSpeed() const { return speed; }
		void SetSpeed(float value) { speed = value; }
		const Vector2f& GetDirection() const { return direction; }
		void SetDirection(const Vector2f value) { direction = value; }
	};

	/*--------------------------------------------------------------------------------------------------
	| SerializationTest
	| ------------------------------------
	| Role:
	|	Fixture: a registry with the built-in types and Mover, and a serializer over it.
	|
	| Responsibility:
	|	Builds a scene that touches every property kind, nesting, an inactive object and
	|	Component, and an object waiting to be destroyed.
	--------------------------------------------------------------------------------------------------*/
	class SerializationTest : public ::testing::Test
	{
	protected:
		ComponentRegistry m_registry;
		std::unique_ptr<SceneSerializer> m_pSerializer;

		void SetUp() override
		{
			RegisterBuiltInComponents(m_registry);

			ComponentTypeDescriptor descriptor;
			descriptor.name = "Mover";
			descriptor.create = []() -> Component* { return new Mover(); };
			ComponentTypeBuilder<Mover> builder{ descriptor };
			builder.Property<float>("Speed", &Mover::GetSpeed, &Mover::SetSpeed);
			builder.Property<Vector2f>("Direction", &Mover::GetDirection, &Mover::SetDirection);
			m_registry.Register(std::move(descriptor));

			m_pSerializer = std::make_unique<SceneSerializer>(m_registry);
		}

		bool HasWarning(std::string_view text) const
		{
			for (const std::string& warning : m_pSerializer->GetWarnings())
			{
				if (warning.find(text) != std::string::npos)
					return true;
			}
			return false;
		}

		static int CountObjects(const Scene& scene)
		{
			int count = 0;
			std::function<void(const GameObject&)> visit = [&](const GameObject& gameObject)
				{
					++count;
					for (const auto& pChild : gameObject.GetChildren())
						visit(*pChild);
				};
			for (const auto& pObject : scene.GetGameObjects())
				visit(*pObject);
			return count;
		}

		static std::unique_ptr<Scene> BuildScene()
		{
			auto pScene = std::make_unique<Scene>();
			pScene->SetName("Sandbox5");
			pScene->SetGravityOverride({ 0.0f, -15.0f });

			GameObject* pPlayer = MakeObject(*pScene, "Player", { 1.2f, -2.3f });
			pPlayer->SetTag("Player");
			pPlayer->SetLayer(3);
			pPlayer->GetTransform().SetLocalRotation(12.5f);
			{
				auto pSprite = std::make_unique<SpriteComponent>();
				pSprite->SetShapeType(ShapeType::kCircle);
				pSprite->SetShapeColor(Color{ 255, 255, 0, 255 });
				pSprite->SetColor(Color{ 200, 210, 220, 128 });
				pSprite->SetLayer(2);
				pSprite->SetTexturePath("Assets/ball.png");
				pPlayer->AddComponent(std::move(pSprite));
			}
			{
				auto pCollider = std::make_unique<CircleCollider2D>();
				pCollider->SetRadius(0.5f);
				pCollider->SetBounciness(0.8f);
				pCollider->SetFriction(0.1f);
				pCollider->SetFrictionCombine(PhysicsMaterialCombine2D::Maximum);
				pCollider->SetOffset({ 0.5f, -0.25f });
				pPlayer->AddComponent(std::move(pCollider));
			}
			{
				auto pBody = std::make_unique<RigidBody2D>();
				pBody->SetMass(30.0f);
				pBody->SetGravityScale(1.5f);
				pBody->SetLinearDamping(0.37f);
				pBody->SetSleepMode(BodySleepMode2D::StartAsleep);
				pBody->SetLinearVelocity({ 12.0f, 0.0f });
				pPlayer->AddComponent(std::move(pBody));
			}
			{
				auto pMover = std::make_unique<Mover>();
				pMover->speed = 333.25f;
				pMover->direction = { 1.0f, 0.0f };
				pPlayer->AddComponent(std::move(pMover));
			}

			GameObject* pMarker = MakeObject(*pScene, "RollMarker", { 0.0f, -0.4f }, pPlayer);
			pMarker->SetActive(false);
			MakeObject(*pScene, "Deep", {}, pMarker);

			GameObject* pFloor = MakeObject(*pScene, "Floor", { 0.0f, -3.4f });
			pFloor->GetTransform().SetLocalScale({ 12.8f, 0.4f });
			{
				auto pBox = std::make_unique<BoxCollider2D>();
				pBox->SetEdgeRadius(0.05f);
				pBox->SetActive(false);
				pFloor->AddComponent(std::move(pBox));
			}

			MakeObject(*pScene, "Doomed")->Destroy();
			return pScene;
		}
	};
}

// Save -> load -> save is byte-identical
TEST_F(SerializationTest, RoundTripIsByteIdentical)
{
	const std::unique_ptr<Scene> pOriginal = BuildScene();
	std::string first;
	ASSERT_TRUE(m_pSerializer->SaveToString(*pOriginal, first));
	EXPECT_TRUE(m_pSerializer->GetWarnings().empty());

	const std::unique_ptr<Scene> pLoaded = m_pSerializer->LoadFromString(first);
	ASSERT_NE(pLoaded, nullptr);
	EXPECT_TRUE(m_pSerializer->GetWarnings().empty()) << (m_pSerializer->GetWarnings().empty() ? "" : m_pSerializer->GetWarnings().front());

	std::string second;
	ASSERT_TRUE(m_pSerializer->SaveToString(*pLoaded, second));
	EXPECT_EQ(first, second);
	EXPECT_EQ(CountObjects(*pLoaded), CountObjects(*pOriginal) - 1) << "Everything but the destroyed object";
}

// What the text holds: no destroyed objects or transient velocities, enums by name, short floats
TEST_F(SerializationTest, WritesReadableText)
{
	std::string text;
	ASSERT_TRUE(m_pSerializer->SaveToString(*BuildScene(), text));
	EXPECT_EQ(text.find("Doomed"), std::string::npos);
	EXPECT_EQ(text.find("LinearVelocity"), std::string::npos);
	EXPECT_EQ(text.find("AngularVelocity"), std::string::npos);
	EXPECT_NE(text.find("\"FrictionCombine\": \"Maximum\""), std::string::npos);
	EXPECT_NE(text.find("\"Shape\": \"Circle\""), std::string::npos);
	EXPECT_NE(text.find("0.37"), std::string::npos);
	EXPECT_EQ(text.find("0.3700000"), std::string::npos);
}

// IDs, names, tags, layers, hierarchy, active flags and every value come back
TEST_F(SerializationTest, KeepsIdsHierarchyAndValues)
{
	const std::unique_ptr<Scene> pOriginal = BuildScene();
	std::string text;
	ASSERT_TRUE(m_pSerializer->SaveToString(*pOriginal, text));
	const std::unique_ptr<Scene> pLoaded = m_pSerializer->LoadFromString(text);
	ASSERT_NE(pLoaded, nullptr);

	EXPECT_EQ(pLoaded->GetName(), "Sandbox5");
	ASSERT_TRUE(pLoaded->GetGravityOverride().has_value());
	EXPECT_FLOAT_EQ(pLoaded->GetGravityOverride()->y, -15.0f);

	GameObject* pPlayer = pLoaded->FindGameObject(pOriginal->GetGameObjects()[0]->GetID());
	ASSERT_NE(pPlayer, nullptr);
	EXPECT_EQ(pPlayer->GetName(), "Player");
	EXPECT_EQ(pPlayer->GetTag(), "Player");
	EXPECT_EQ(pPlayer->GetLayer(), 3);
	EXPECT_FLOAT_EQ(pPlayer->GetTransform().GetLocalRotation(), 12.5f);

	ASSERT_EQ(pPlayer->GetChildren().size(), 1u);
	const GameObject& marker = *pPlayer->GetChildren()[0];
	EXPECT_EQ(marker.GetName(), "RollMarker");
	EXPECT_FALSE(marker.IsActive());
	EXPECT_EQ(marker.GetChildren().size(), 1u);

	const RigidBody2D* pBody = pPlayer->GetComponent<RigidBody2D>();
	ASSERT_NE(pBody, nullptr);
	EXPECT_FLOAT_EQ(pBody->GetMass(), 30.0f);
	EXPECT_FLOAT_EQ(pBody->GetGravityScale(), 1.5f);
	EXPECT_EQ(pBody->GetSleepMode(), BodySleepMode2D::StartAsleep);
	EXPECT_FLOAT_EQ(pBody->GetLinearVelocity().x, 0.0f) << "Velocity is transient";

	const SpriteComponent* pSprite = pPlayer->GetComponent<SpriteComponent>();
	ASSERT_NE(pSprite, nullptr);
	EXPECT_EQ(pSprite->GetShapeType(), ShapeType::kCircle);
	EXPECT_EQ(pSprite->GetShapeColor().g, 255);
	EXPECT_EQ(pSprite->GetColor().a, 128);
	EXPECT_EQ(pSprite->GetTexturePath(), "Assets/ball.png");
	EXPECT_EQ(pSprite->GetLayer(), 2);

	const Mover* pMover = pPlayer->GetComponent<Mover>();
	ASSERT_NE(pMover, nullptr);
	EXPECT_FLOAT_EQ(pMover->speed, 333.25f);
	EXPECT_FLOAT_EQ(pMover->direction.x, 1.0f);

	const GameObject* pFloor = FindByName(*pLoaded, "Floor");
	ASSERT_NE(pFloor, nullptr);
	EXPECT_FALSE(pFloor->GetComponent<BoxCollider2D>()->IsActive());
	EXPECT_FLOAT_EQ(pFloor->GetTransform().GetLocalScale().x, 12.8f);
}

// Files are written through a temporary file, and the path is recorded on load
TEST_F(SerializationTest, SavesAndLoadsFiles)
{
	TempFolder folder;
	ASSERT_FALSE(folder.Path().empty());
	const std::filesystem::path path = folder.Path() / "Test.scene";

	const std::unique_ptr<Scene> pScene = BuildScene();
	ASSERT_TRUE(m_pSerializer->SaveToFile(*pScene, path));
	EXPECT_TRUE(std::filesystem::exists(path));
	EXPECT_FALSE(std::filesystem::exists(folder.Path() / "Test.scene.tmp"));

	const std::unique_ptr<Scene> pLoaded = m_pSerializer->LoadFromFile(path);
	ASSERT_NE(pLoaded, nullptr);
	EXPECT_EQ(pLoaded->GetName(), "Test") << "A file's scene is named after the file";
	EXPECT_EQ(CountObjects(*pLoaded), CountObjects(*pScene) - 1);

	EXPECT_EQ(m_pSerializer->LoadFromFile(folder.Path() / "Missing.scene"), nullptr);
	EXPECT_FALSE(m_pSerializer->GetWarnings().empty());
}

// Each problem is a warning; the rest loads, and an unknown type survives as a MissingComponent
TEST_F(SerializationTest, BadInputWarnsAndKeepsTheRest)
{
	const char* pText = R"({
		"formatVersion": 1, "name": "Bad",
		"gameObjects": [
			{ "id": "00000000000000aa", "name": "A", "components": [
				{ "type": "Transform", "properties": { "Position": [1, 2], "Rotation": "x", "Bogus": 3 } },
				{ "type": "CircleCollider2D", "properties": { "Radius": 2.5, "FrictionCombine": "Sideways" } },
				{ "type": "CircleCollider2D", "properties": { "Radius": 1 } },
				{ "type": "RigidBody2D", "properties": { "Mass": 4 } },
				{ "type": "RigidBody2D", "properties": { "Mass": 9 } },
				{ "type": "LaserComponent", "active": false, "properties": { "Power": 9000 } } ] },
			{ "id": "00000000000000aa", "name": "DuplicateOfA", "components": [] },
			{ "name": "NoId", "parentId": "00000000000000aa" },
			{ "id": "00000000000000bb", "name": "Orphan", "parentId": "00000000000000ff" },
			{ "id": "00000000000000c1", "name": "C1", "parentId": "00000000000000c2" },
			{ "id": "00000000000000c2", "name": "C2", "parentId": "00000000000000c1" }
		] })";

	const std::unique_ptr<Scene> pScene = m_pSerializer->LoadFromString(pText);
	ASSERT_NE(pScene, nullptr);
	for (const char* pWarning : { "no property 'Bogus'", "a second RigidBody2D", "LaserComponent is not a registered", "duplicate id 00000000000000aa",
		"parent 00000000000000ff not found", "loop back" })
	{
		EXPECT_TRUE(HasWarning(pWarning)) << pWarning;
	}

	GameObject* pA = pScene->FindGameObject(0xaa);
	ASSERT_NE(pA, nullptr);
	EXPECT_FLOAT_EQ(pA->GetTransform().GetLocalPosition().x, 1.0f);
	EXPECT_EQ(pA->GetComponents<CircleCollider2D>().size(), 2u) << "Colliders allow more than one";
	EXPECT_FLOAT_EQ(pA->GetComponent<CircleCollider2D>()->GetRadius(), 2.5f);
	EXPECT_FLOAT_EQ(pA->GetComponent<RigidBody2D>()->GetMass(), 4.0f) << "The first RigidBody2D is kept";

	const MissingComponent* pMissing = pA->GetComponent<MissingComponent>();
	ASSERT_NE(pMissing, nullptr);
	EXPECT_EQ(pMissing->GetOriginalTypeName(), "LaserComponent");

	GameObject* pC1 = pScene->FindGameObject(0xc1);
	GameObject* pC2 = pScene->FindGameObject(0xc2);
	ASSERT_TRUE(pC1 && pC2);
	EXPECT_EQ(pC1->GetParent(), nullptr) << "The loop is broken at the first object";
	EXPECT_EQ(pC2->GetParent(), pC1);

	// The MissingComponent is written back unchanged, through any number of round trips
	std::string first;
	std::string second;
	ASSERT_TRUE(m_pSerializer->SaveToString(*pScene, first));
	EXPECT_NE(first.find("9000"), std::string::npos);
	const std::unique_ptr<Scene> pAgain = m_pSerializer->LoadFromString(first);
	ASSERT_NE(pAgain, nullptr);
	ASSERT_TRUE(m_pSerializer->SaveToString(*pAgain, second));
	EXPECT_EQ(first, second);
}

// Text that isn't a scene is refused
TEST_F(SerializationTest, RefusesUnreadableText)
{
	EXPECT_EQ(m_pSerializer->LoadFromString("{ not json"), nullptr);
	EXPECT_EQ(m_pSerializer->LoadFromString("{\"name\":\"x\"}"), nullptr) << "No formatVersion";
	EXPECT_EQ(m_pSerializer->LoadFromString("{\"formatVersion\":99}"), nullptr) << "A newer format";
}
