#include <game/client/components/exclient/scoreboard_skin.h>

#include <gtest/gtest.h>

TEST(ExScoreboardSkin, CopiesMainAndDummyConfiguration)
{
	CConfig Config;
	Config.m_ClDummy = 0;
	ASSERT_TRUE(ExCopyScoreboardSkin(Config, false, "tw", 1, 10, 20));
	EXPECT_STREQ(Config.m_ClPlayerSkin, "tw");
	EXPECT_EQ(Config.m_ClPlayerColorBody, 10);
	EXPECT_EQ(Config.m_ClPlayerColorFeet, 20);
	Config.m_ClDummy = 1;
	ASSERT_TRUE(ExCopyScoreboardSkin(Config, false, "dummy", 0, 30, 40));
	EXPECT_STREQ(Config.m_ClDummySkin, "dummy");
	EXPECT_EQ(Config.m_ClDummyColorBody, 30);
}

TEST(ExScoreboardSkin, RejectsSixupAndEmptyNames)
{
	CConfig Config;
	EXPECT_FALSE(ExCopyScoreboardSkin(Config, true, "tw", 1, 1, 1));
	EXPECT_FALSE(ExCopyScoreboardSkin(Config, false, "", 1, 1, 1));
}
