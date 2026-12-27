#include <game/client/components/exclient/favorite_map_vote.h>

#include <gtest/gtest.h>

TEST(ExFavoriteMapVote, OnlineDoubleClickVotesForTheExactMap)
{
	EXPECT_EQ(ExFavoriteMapVoteCommand("Tee Legends 3", true, true), "/map \"Tee Legends 3\"");
	EXPECT_EQ(ExFavoriteMapVoteCommand("地图", true, true), "/map \"地图\"");
	EXPECT_EQ(ExFavoriteMapVoteCommand("A\\B\"C", true, true), "/map \"A\\\\B\\\"C\"");
}

TEST(ExFavoriteMapVote, SingleClickAndOfflineDoubleClickDoNotVote)
{
	EXPECT_TRUE(ExFavoriteMapVoteCommand("ATLAS", true, false).empty());
	EXPECT_TRUE(ExFavoriteMapVoteCommand("ATLAS", false, true).empty());
	EXPECT_TRUE(ExFavoriteMapVoteCommand("ATLAS", false, false).empty());
}

TEST(ExFavoriteMapVote, InvalidNamesDoNotSendPartialCommands)
{
	EXPECT_TRUE(ExFavoriteMapVoteCommand("", true, true).empty());
	EXPECT_TRUE(ExFavoriteMapVoteCommand("Map\nOther", true, true).empty());
	EXPECT_TRUE(ExFavoriteMapVoteCommand(std::string("Map\0Other", 9), true, true).empty());
	EXPECT_TRUE(ExFavoriteMapVoteCommand(std::string(MAX_MAP_LENGTH, 'a'), true, true).empty());
	EXPECT_TRUE(ExFavoriteMapVoteCommand(std::string(MAX_MAP_LENGTH - 1, '"'), true, true).empty());
	const std::string LongName(MAX_MAP_LENGTH - 1, 'a');
	EXPECT_EQ(ExFavoriteMapVoteCommand(LongName, true, true), "/map \"" + LongName + "\"");
}
