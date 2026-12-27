#include <engine/client/ex_storage_mode.h>
#include <engine/storage.h>

#include <gtest/gtest.h>
#include <test/test.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>

TEST(ExStoragePath, BuildsCandidatesRelativeToExecutable)
{
	char aPath[IO_MAX_PATH_LENGTH];
	EXPECT_TRUE(StoragePathFromExecutable("C:\\ExClient\\DDNet.exe", "data/mapres", aPath, sizeof(aPath)));
	EXPECT_STREQ(aPath, "C:\\exclient/data/mapres");
	EXPECT_TRUE(StoragePathFromExecutable("/opt/exclient/DDNet", "storage.cfg", aPath, sizeof(aPath)));
	EXPECT_STREQ(aPath, "/opt/exclient/storage.cfg");
	EXPECT_FALSE(StoragePathFromExecutable("DDNet.exe", "data", aPath, sizeof(aPath)));
}

TEST(ExStoragePath, RejectsTruncatedExecutableRelativeProfile)
{
	char aPath[8];
	EXPECT_FALSE(StoragePathFromExecutable("E:/Games/ExClient/DDNet.exe", "profile", aPath, sizeof(aPath)));
	EXPECT_STREQ(aPath, "");
	EXPECT_FALSE(StoragePathFromExecutable(nullptr, "profile", aPath, sizeof(aPath)));
}

TEST(ExStoragePath, BuildModeSelectsPortableUserOrIsolatedDefaults)
{
	EXPECT_EQ(ExClientStorageModeForBuild(true), IStorage::EInitializationType::CLIENT_PORTABLE);
	EXPECT_EQ(ExClientStorageModeForBuild(false), IStorage::EInitializationType::CLIENT);
	EXPECT_EQ(ExClientStorageModeForBuild(false, true), IStorage::EInitializationType::CLIENT_TEST);
}

TEST(ExStoragePath, BundledResourcePathIgnoresUserShadowAndRejectsEscape)
{
	CTestInfo Info;
	auto pStorage = Info.CreateTestStorage();
	ASSERT_NE(pStorage, nullptr);
	const auto Root = std::filesystem::absolute(Info.StoragePath());
	std::filesystem::create_directories(Root / "data/mapres");
	std::filesystem::create_directories(Root / "data/fonts");
	std::filesystem::create_directories(Root / "fonts");
	std::ofstream(Root / "data/fonts/index.json") << "bundled";
	std::ofstream(Root / "fonts/index.json") << "stale-user";
	const std::string Executable = (Root / "client.exe").string();
	const char *apArgs[] = {Executable.c_str()};
	pStorage = CreateTempStorage(Info.StoragePath(), 1, apArgs);
	ASSERT_NE(pStorage, nullptr);
	char aPath[IO_MAX_PATH_LENGTH];
	ASSERT_TRUE(pStorage->GetDataPath("fonts/index.json", aPath, sizeof(aPath)));
	char *pText = pStorage->ReadFileStr(aPath, IStorage::TYPE_ABSOLUTE);
	ASSERT_NE(pText, nullptr);
	EXPECT_STREQ(pText, "bundled");
	free(pText);
	for(const char *pInvalid : {"../fonts/index.json", "..\\fonts/index.json", "..", "/fonts/index.json"})
	{
		SCOPED_TRACE(pInvalid);
		EXPECT_FALSE(pStorage->GetDataPath(pInvalid, aPath, sizeof(aPath)));
		EXPECT_STREQ(aPath, "");
	}
	char aSmall[4];
	EXPECT_FALSE(pStorage->GetDataPath("fonts/index.json", aSmall, sizeof(aSmall)));
	EXPECT_STREQ(aSmall, "");
	EXPECT_FALSE(pStorage->GetDataPath(nullptr, aPath, sizeof(aPath)));
}
