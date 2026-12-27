#include <game/client/components/spectator.h>

#include <gtest/gtest.h>

TEST(ExSpectatorDemoRow, RankMemberDoesNotReadTheDemoPlayerSnapshot)
{
	bool SnapshotRead = false;
	EXPECT_FALSE(ExSpectatorSelection::ShouldDimDemoPlayer(true, true, [&] {
		SnapshotRead = true;
		return false;
	}));
	EXPECT_FALSE(SnapshotRead);
}

TEST(ExSpectatorDemoRow, OrdinaryDemoStillDimsInactivePlayers)
{
	EXPECT_TRUE(ExSpectatorSelection::ShouldDimDemoPlayer(true, false, [] { return false; }));
	EXPECT_FALSE(ExSpectatorSelection::ShouldDimDemoPlayer(true, false, [] { return true; }));
}
