/*------------------------------
| File: ProjectTests.cpp
| Author: Chandler Mays
------------------------------*/
/*--------------------------------------------------------------------------------------------------
| Test Suite: Projects
| ------------------------------------
| Role:
|	Checks the .caledon manifest: creating, saving, reloading and reading bad values.
|
| Responsibility:
|	Covers New Project's defaults and starter scene (a clean "Main Camera"), the reference
|	resolution round trip and its limits, a bad value warning instead of failing, and the
|	Sandbox fixture manifest's scenes and physics settings.
--------------------------------------------------------------------------------------------------*/
#include "Support/TestSupport.h"

#include "CaledonEngine/Systems/Module/ComponentRegistry.h"
#include "CaledonEngine/Systems/Project/Project.h"
#include "CaledonEngine/Systems/Rendering/Camera/Camera2D.h"
#include "CaledonEngine/Systems/Scene/GameObject.h"
#include "CaledonEngine/Systems/Scene/Scene.h"
#include "CaledonEngine/Systems/Scene/SceneSerializer.h"
#include "CaledonEngine/Systems/Serialization/JsonFile.h"

#include <gtest/gtest.h>

using namespace CaledonEngine;
using namespace CaledonTests;

// New Project writes a 1920x1080 manifest and a starter scene holding only the main camera
TEST(Project, CreatesWithDefaultsAndAStarterScene)
{
	TempFolder folder;
	Project project;
	std::string error;
	ASSERT_TRUE(Project::Create(folder.Path(), "Demo", project, error)) << error;
	EXPECT_EQ(project.GetReferenceWidth(), 1920);
	EXPECT_EQ(project.GetReferenceHeight(), 1080);

	std::string text;
	ASSERT_TRUE(JsonFile::ReadText(project.GetManifestPath(), text, error));
	EXPECT_NE(text.find("\"referenceResolution\": [1920, 1080]"), std::string::npos);

	TestEngine engine;
	ASSERT_TRUE(engine.IsInitialized());
	SceneSerializer serializer{ *engine.pRegistry };
	const std::unique_ptr<Scene> pScene = serializer.LoadFromFile(project.GetStartupScenePath());
	ASSERT_NE(pScene, nullptr);
	EXPECT_TRUE(serializer.GetWarnings().empty());
	ASSERT_EQ(pScene->GetGameObjects().size(), 1u);

	const GameObject& camera = *pScene->GetGameObjects()[0];
	EXPECT_EQ(camera.GetName(), "Main Camera");
	EXPECT_NE(camera.GetID(), 0u);
	const Camera2D* pCamera = camera.GetComponent<Camera2D>();
	ASSERT_NE(pCamera, nullptr);
	EXPECT_TRUE(pCamera->IsMain());
	EXPECT_FLOAT_EQ(pCamera->GetOrthographicSize(), 5.0f);
	EXPECT_EQ(pCamera->GetBackgroundColor(), Camera2D::kDefaultBackgroundColor);
}

// The reference resolution saves and reloads; zero or negative sizes are refused
TEST(Project, SavesTheReferenceResolution)
{
	TempFolder folder;
	Project project;
	std::string error;
	ASSERT_TRUE(Project::Create(folder.Path(), "Demo", project, error)) << error;

	EXPECT_TRUE(project.SetReferenceResolution(640, 480));
	EXPECT_FALSE(project.SetReferenceResolution(0, 4));
	EXPECT_EQ(project.GetReferenceWidth(), 640);
	ASSERT_TRUE(project.Save());

	Project reloaded;
	ASSERT_TRUE(reloaded.Load(project.GetManifestPath()));
	EXPECT_EQ(reloaded.GetReferenceWidth(), 640);
	EXPECT_EQ(reloaded.GetReferenceHeight(), 480);
	EXPECT_TRUE(reloaded.GetWarnings().empty());
}

// A bad value is a warning, and the default is used
TEST(Project, WarnsAboutBadValues)
{
	TempFolder folder;
	Project project;
	std::string error;
	ASSERT_TRUE(Project::Create(folder.Path(), "Demo", project, error)) << error;

	std::string text;
	ASSERT_TRUE(JsonFile::ReadText(project.GetManifestPath(), text, error));
	const std::size_t at = text.find("[1920, 1080]");
	ASSERT_NE(at, std::string::npos);
	text.replace(at, 12, "[0, \"x\"]");
	ASSERT_TRUE(JsonFile::WriteTextAtomically(project.GetManifestPath(), text, error));

	Project reloaded;
	ASSERT_TRUE(reloaded.Load(project.GetManifestPath()));
	EXPECT_EQ(reloaded.GetReferenceWidth(), 1920);
	EXPECT_EQ(reloaded.GetWarnings().size(), 1u);
}

// The Sandbox fixture: five scenes, no module, and a raised spin limit for the rolling balls
TEST(Project, LoadsTheSandboxFixture)
{
	Project project;
	ASSERT_TRUE(project.Load(FixturePath("Sandbox/Sandbox.caledon")));
	EXPECT_TRUE(project.GetWarnings().empty());
	EXPECT_EQ(project.GetName(), "Sandbox");
	EXPECT_FALSE(project.HasModule());
	EXPECT_EQ(project.GetScenes().size(), 5u);
	EXPECT_FLOAT_EQ(project.GetPhysicsSettings().maxRotationSpeed, 3000.0f);
	EXPECT_NEAR(project.GetPhysicsSettings().gravity.y, -9.81f, 1e-5f);
}
