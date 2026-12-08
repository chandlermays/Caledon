/*------------------------------
| File: UtilityTests.cpp
| Author: Chandler Mays
------------------------------*/
/*--------------------------------------------------------------------------------------------------
| Test Suite: Utilities
| ------------------------------------
| Role:
|	Checks the small helpers the engine and hosts share.
|
| Responsibility:
|	Covers PathText's forward-slash, UTF-8 round trip, Ray2D's construction, where log files
|	land, and the per-user folders Platform reports.
--------------------------------------------------------------------------------------------------*/
#include "Support/TestSupport.h"

#include "CaledonEngine/Systems/Engine/LoggingSubsystem.h"
#include "CaledonEngine/Systems/Platform/Platform.h"
#include "CaledonEngine/Utilities/FileSystem/PathText.h"
#include "CaledonEngine/Utilities/Math/Ray2D.h"

#include <gtest/gtest.h>

using namespace CaledonEngine;

// Paths are written with forward slashes and read back as the same native path
TEST(PathText, RoundTripsWithForwardSlashes)
{
	const std::filesystem::path path = std::filesystem::path{ "Assets" } / "Scenes" / "Main.scene";
	EXPECT_EQ(PathText::ToText(path), "Assets/Scenes/Main.scene");
	EXPECT_EQ(PathText::FromText("Assets/Scenes/Main.scene"), path);

	const std::string accented = "Caf\xC3\xA9/M\xC3\xBCller.scene";
	EXPECT_EQ(PathText::ToText(PathText::FromText(accented)), accented) << "UTF-8 survives";
}

// A ray starts at its origin and walks along its direction
TEST(Ray2D, ConstructsAndWalks)
{
	const Ray2D up;
	EXPECT_EQ(up.GetPoint(2.0f), (Vector2f{ 0.0f, 2.0f }));

	const Ray2D ray{ { 1.0f, 2.0f }, { 1.0f, 0.0f } };
	EXPECT_EQ(ray.GetPoint(3.0f), (Vector2f{ 4.0f, 2.0f }));
}

// A relative log file goes in the Caledon Logs folder; an absolute one stays where it is
TEST(LoggingSubsystem, ResolvesLogFilesIntoTheLogsFolder)
{
	const std::filesystem::path logs = Platform::GetLogDirectory();
	EXPECT_EQ(logs.filename(), "Logs");
	EXPECT_EQ(logs.parent_path().filename(), "Caledon");
	EXPECT_TRUE(std::filesystem::is_directory(logs));
	EXPECT_EQ(logs.parent_path(), Platform::GetUserDataDirectory());

	EXPECT_EQ(LoggingSubsystem::ResolveLogFilePath("Game.txt"), logs / "Game.txt");
	EXPECT_TRUE(LoggingSubsystem::ResolveLogFilePath("").empty());

	const std::filesystem::path absolute = std::filesystem::temp_directory_path() / "Elsewhere.txt";
	EXPECT_EQ(LoggingSubsystem::ResolveLogFilePath(PathText::ToText(absolute)), absolute);
}
