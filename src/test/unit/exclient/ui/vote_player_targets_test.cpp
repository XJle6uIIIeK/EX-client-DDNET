#include <game/client/ExUi/ExVoteMenu.h>

#include <gtest/gtest.h>

TEST(ExVotePlayerTargets, KickAllowsOtherPlayersAndSpectatorsButRejectsSelfAndMissingPlayers)
{
	EXPECT_TRUE(ExVotePlayerEligible(EExVoteMenuPage::KICK, 2, 1, true, false));
	EXPECT_TRUE(ExVotePlayerEligible(EExVoteMenuPage::KICK, 2, 1, true, true));
	EXPECT_FALSE(ExVotePlayerEligible(EExVoteMenuPage::KICK, 1, 1, true, false));
	EXPECT_FALSE(ExVotePlayerEligible(EExVoteMenuPage::KICK, 2, 1, false, false));
}

TEST(ExVotePlayerTargets, SpectateExcludesPlayersAlreadySpectating)
{
	EXPECT_TRUE(ExVotePlayerEligible(EExVoteMenuPage::SPECTATE, 2, 1, true, false));
	EXPECT_FALSE(ExVotePlayerEligible(EExVoteMenuPage::SPECTATE, 2, 1, true, true));
	EXPECT_FALSE(ExVotePlayerEligible(EExVoteMenuPage::SPECTATE, 1, 1, true, false));
}

TEST(ExVotePlayerTargets, OptionsPageAndInvalidIdsNeverAcceptPlayerActions)
{
	EXPECT_FALSE(ExVotePlayerEligible(EExVoteMenuPage::OPTIONS, 2, 1, true, false));
	EXPECT_FALSE(ExVotePlayerEligible(EExVoteMenuPage::KICK, -1, 1, true, false));
	EXPECT_FALSE(ExVotePlayerEligible(EExVoteMenuPage::KICK, MAX_CLIENTS, 1, true, false));
}
