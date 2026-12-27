#include <base/fs_path.h>

#include <game/client/components/menus.h>

#include <gtest/gtest.h>
#include <test/test.h>

#include <filesystem>

TEST(ExDemoCutOutputDirectory, UsesConfiguredDemoDirectoryWhileBrowsingScreenshots)
{
	CTestInfo Info;
	const auto pStorage = Info.CreateTestStorage();
	ASSERT_NE(pStorage, nullptr);
	CConfig Config{};
	str_copy(Config.m_ExDemoDirectory, "clips");

	const auto ExpectedPath = (std::filesystem::absolute(fs_path_from_utf8(Info.StoragePath())) / "clips").generic_u8string();
	const std::string Expected(reinterpret_cast<const char *>(ExpectedPath.data()), ExpectedPath.size());

	EXPECT_EQ(exclient::demo_browser::DemoCutOutputDirectory(*pStorage, Config, "screenshots", true), Expected);
}

TEST(ExDemoCutOutputDirectory, KeepsCurrentDemoSubdirectory)
{
	CTestInfo Info;
	const auto pStorage = Info.CreateTestStorage();
	ASSERT_NE(pStorage, nullptr);
	const CConfig Config{};

	EXPECT_EQ(exclient::demo_browser::DemoCutOutputDirectory(*pStorage, Config, "demos/runs", false), "demos/runs");
}

TEST(ExDemoCutOutputDirectory, UsesDemoRootAtStorageSelection)
{
	CTestInfo Info;
	const auto pStorage = Info.CreateTestStorage();
	ASSERT_NE(pStorage, nullptr);
	const CConfig Config{};

	EXPECT_EQ(exclient::demo_browser::DemoCutOutputDirectory(*pStorage, Config, "", false), "demos");
}
