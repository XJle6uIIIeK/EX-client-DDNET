#include <game/client/components/exclient/auto_vote.h>

#include <gtest/gtest.h>

TEST(ExAutoVote, UnknownCallerFollowsConfiguredChoice)
{
	EXPECT_EQ(ExAutoVoteChoice(1, -1, 2, false, 4, 0), -1);
	EXPECT_EQ(ExAutoVoteChoice(2, -1, 2, false, 4, 0), 1);
	EXPECT_EQ(ExAutoVoteChoice(0, -1, 2, false, 4, 0), 0);
}

TEST(ExAutoVote, KnownSelfAndFriendAreExempt)
{
	EXPECT_EQ(ExAutoVoteChoice(1, 2, 2, false, 0, 0), 0);
	EXPECT_EQ(ExAutoVoteChoice(2, 3, 2, true, 0, 0), 0);
}

TEST(ExAutoVote, OnlyTheSameNonzeroRaceTeamIsExempt)
{
	EXPECT_EQ(ExAutoVoteChoice(1, 3, 2, false, 4, 4), 0);
	EXPECT_EQ(ExAutoVoteChoice(1, 3, 2, false, 0, 0), -1);
	EXPECT_EQ(ExAutoVoteChoice(2, 3, 2, false, 4, 5), 1);
}

TEST(ExAutoVote, InvalidCallerDoesNotApplyExemptions)
{
	EXPECT_EQ(ExAutoVoteChoice(1, MAX_CLIENTS, 2, true, 4, 4), -1);
	EXPECT_EQ(ExAutoVoteChoice(2, -1, 2, true, 4, 4), 1);
}
