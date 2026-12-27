#include <game/client/components/exclient/practice_hook_input.h>

#include <gtest/gtest.h>

TEST(ExPracticeHookInput, EnteringPracticeStillWaitsForTheInitialHeldHookToRelease)
{
	CExPracticeHookInput State;
	State.Capture(1);
	EXPECT_EQ(State.Filter(1, 1), 0);
	EXPECT_EQ(State.Filter(0, 0), 0);
	EXPECT_EQ(State.Filter(1, 1), 1);
}

TEST(ExPracticeHookInput, ReturningFromFreeSpectatingKeepsTheHeldHook)
{
	CExPracticeHookInput State;
	State.Capture(1, true);
	EXPECT_EQ(State.Filter(1, 1), 1);
	EXPECT_EQ(State.Filter(1, 1), 1);
}

TEST(ExPracticeHookInput, ReleasingTheHookWhilePausedStillReleasesItOnReturn)
{
	CExPracticeHookInput State;
	State.Capture(1, true);
	EXPECT_EQ(State.Filter(0, 0), 0);
	EXPECT_EQ(State.Filter(1, 1), 1);
}

TEST(ExPracticeHookInput, RepeatedPauseFramesDoNotRearmTheReleaseGate)
{
	CExPracticeHookInput State;
	for(int Frame = 0; Frame < 3; ++Frame)
	{
		State.Capture(1, true);
		EXPECT_EQ(State.Filter(1, 1), 1);
	}
}

TEST(ExPracticeHookInput, ANewPracticeEntryRestoresItsInitialReleaseRequirement)
{
	CExPracticeHookInput State;
	State.Capture(1, true);
	EXPECT_EQ(State.Filter(1, 1), 1);
	State.Capture(1);
	EXPECT_EQ(State.Filter(1, 1), 0);
}
