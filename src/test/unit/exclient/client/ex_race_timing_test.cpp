#include <game/client/components/exclient/race_timing.h>

#include <gtest/gtest.h>

#include <limits>

namespace
{
	constexpr int MIN_TICK = std::numeric_limits<int>::min();
	constexpr int MAX_TICK = std::numeric_limits<int>::max();
}

TEST(ExRaceTiming, UnrepresentableWarmupHasNoStartTick)
{
	EXPECT_FALSE(ex_race_timing::DecodeStartTick(MIN_TICK));
}

TEST(ExRaceTiming, RepresentableWarmupBoundariesKeepTheirMeaning)
{
	EXPECT_EQ(ex_race_timing::DecodeStartTick(MIN_TICK + 1), MAX_TICK);
	EXPECT_EQ(ex_race_timing::DecodeStartTick(0), 0);
	EXPECT_EQ(ex_race_timing::DecodeStartTick(MAX_TICK), -MAX_TICK);
	EXPECT_EQ(ex_race_timing::DecodeStartTick(2), -2);
}

TEST(ExRaceTiming, InvalidInitialWarmupKeepsInactiveHistory)
{
	EXPECT_EQ(ex_race_timing::UpdateLastTick(-1, true, MIN_TICK), -1);
}

TEST(ExRaceTiming, BadUpdatePreservesHistoryUntilValidRecovery)
{
	int Last = ex_race_timing::UpdateLastTick(-1, true, -100);
	ASSERT_EQ(Last, 100);
	Last = ex_race_timing::UpdateLastTick(Last, true, MIN_TICK);
	EXPECT_EQ(Last, 100);
	Last = ex_race_timing::UpdateLastTick(Last, true, -150);
	EXPECT_EQ(Last, 150);
	EXPECT_EQ(ex_race_timing::UpdateLastTick(Last, true, -150), 150);
}

TEST(ExRaceTiming, RemovingRaceFlagClearsHistoryEvenForInvalidWarmup)
{
	EXPECT_EQ(ex_race_timing::UpdateLastTick(100, false, MIN_TICK), -1);
	EXPECT_EQ(ex_race_timing::UpdateLastTick(100, false, -150), -1);
}

TEST(ExRaceTiming, InvalidWarmupDoesNotTriggerServerStart)
{
	EXPECT_FALSE(ex_race_timing::IsNewServerStart(-1, ex_race_timing::DecodeStartTick(MIN_TICK), 100, 50));
}

TEST(ExRaceTiming, UnchangedStartDoesNotRestartRecording)
{
	EXPECT_FALSE(ex_race_timing::IsNewServerStart(100, 100, 101, 50));
}

TEST(ExRaceTiming, ServerStartWindowRemainsStrictlyLessThanOneSecond)
{
	EXPECT_TRUE(ex_race_timing::IsNewServerStart(-1, 100, 149, 50));
	EXPECT_FALSE(ex_race_timing::IsNewServerStart(-1, 100, 150, 50));
}

TEST(ExRaceTiming, FutureStartRetainsExistingServerComparison)
{
	EXPECT_TRUE(ex_race_timing::IsNewServerStart(-1, 150, 100, 50));
}

TEST(ExRaceTiming, DistantStartDoesNotWrapIntoRecentWindow)
{
	EXPECT_FALSE(ex_race_timing::IsNewServerStart(-1, -MAX_TICK, MAX_TICK, 50));
	EXPECT_EQ(ex_race_timing::TickDifference(MAX_TICK, -MAX_TICK), 4294967294LL);
}

TEST(ExRaceTiming, InactiveHistoryHasNoElapsedTime)
{
	EXPECT_EQ(ex_race_timing::ElapsedSeconds(100, -1, 50), 0);
	EXPECT_EQ(ex_race_timing::ElapsedSeconds(100, -2, 50), 0);
}

TEST(ExRaceTiming, InvalidTickSpeedDoesNotDivide)
{
	EXPECT_EQ(ex_race_timing::ElapsedSeconds(100, 0, 0), 0);
	EXPECT_EQ(ex_race_timing::ElapsedSeconds(100, 0, -1), 0);
}

TEST(ExRaceTiming, ElapsedTimeKeepsWholeSecondTruncation)
{
	EXPECT_EQ(ex_race_timing::ElapsedSeconds(249, 100, 50), 2);
	EXPECT_EQ(ex_race_timing::ElapsedSeconds(250, 100, 50), 3);
	EXPECT_EQ(ex_race_timing::ElapsedSeconds(51, 100, 50), 0);
	EXPECT_EQ(ex_race_timing::ElapsedSeconds(50, 100, 50), -1);
}

TEST(ExRaceTiming, ExtremeElapsedTimeUsesWideDifference)
{
	EXPECT_EQ(ex_race_timing::ElapsedSeconds(MIN_TICK, MAX_TICK, 50), -85899345);
	EXPECT_EQ(ex_race_timing::ElapsedSeconds(MAX_TICK, 0, 50), 42949672);
}

TEST(ExRaceTiming, ElapsedTimeClampsOnlyUnrepresentableSeconds)
{
	EXPECT_EQ(ex_race_timing::ElapsedSeconds(MIN_TICK, MAX_TICK, 1), MIN_TICK);
	EXPECT_EQ(ex_race_timing::ElapsedSeconds(MAX_TICK, 0, 1), MAX_TICK);
}
