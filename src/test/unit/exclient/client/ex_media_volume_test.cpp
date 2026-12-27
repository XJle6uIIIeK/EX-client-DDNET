#include <game/client/components/exclient/media_volume_logic.h>

#include <gtest/gtest.h>

#include <limits>

TEST(ExMediaVolume, MatchesPackagedAndExecutablePlayerIdentitiesExactly)
{
	EXPECT_TRUE(ExMediaVolume::MatchesPlayer("Player.Package!App", "Player.Package!App", ""));
	EXPECT_TRUE(ExMediaVolume::MatchesPlayer("Music.EXE", "", "C:\\Apps\\music.exe"));
	EXPECT_FALSE(ExMediaVolume::MatchesPlayer("music.exe", "", "C:\\Apps\\othermusic.exe"));
	EXPECT_FALSE(ExMediaVolume::MatchesPlayer("", "", ""));
}

TEST(ExMediaVolume, NormalizesExecutablePathsAndAnOptionalExeSuffix)
{
	EXPECT_TRUE(ExMediaVolume::MatchesPlayer("music", "", "C:\\Apps\\music.exe"));
	EXPECT_TRUE(ExMediaVolume::MatchesPlayer("c:/apps/Music.EXE", "", "C:\\Apps\\music.exe"));
	EXPECT_TRUE(ExMediaVolume::MatchesPlayer("C:\\Apps\\music", "", "C:\\Apps\\Music.exe"));
	EXPECT_FALSE(ExMediaVolume::MatchesPlayer("D:\\Other\\music.exe", "", "C:\\Apps\\music.exe"));
	EXPECT_FALSE(ExMediaVolume::MatchesPlayer("package!music", "", "C:\\Apps\\music.exe"));
}

TEST(ExMediaVolume, SliderUpdatesCoalesceAndClamp)
{
	ExMediaVolume::CPendingVolume Pending;
	Pending.Set(4, 0.2f);
	Pending.Set(4, 1.5f);
	const auto Request = Pending.Take(4);
	ASSERT_TRUE(Request);
	EXPECT_FLOAT_EQ(Request->m_Level, 1.0f);
	EXPECT_FALSE(Pending.Take(4));
	Pending.Set(4, -1.0f);
	EXPECT_FLOAT_EQ(Pending.Take(4)->m_Level, 0.0f);
}

TEST(ExMediaVolume, PlayerSwitchDropsOldVolumeRequest)
{
	ExMediaVolume::CPendingVolume Pending;
	Pending.Set(4, 0.9f);
	EXPECT_FALSE(Pending.Take(5));
	EXPECT_FALSE(Pending.Take(4));
	Pending.Set(5, 0.3f);
	Pending.Reset();
	EXPECT_FALSE(Pending.Take(5));
}

TEST(ExMediaVolume, InvalidVolumeDoesNotReplacePendingValue)
{
	ExMediaVolume::CPendingVolume Pending;
	Pending.Set(4, 0.4f);
	Pending.Set(4, std::numeric_limits<float>::quiet_NaN());
	Pending.Set(0, 0.8f);
	EXPECT_FLOAT_EQ(Pending.Take(4)->m_Level, 0.4f);
}
