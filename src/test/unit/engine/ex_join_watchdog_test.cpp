#include <engine/shared/ex_join_watchdog.h>

#include <gtest/gtest.h>

namespace
{
	constexpr int64_t TEST_FREQUENCY = 1000;
	constexpr int TEST_TIMEOUT_MS = 5000;
}

TEST(ExJoinWatchdog, DisabledDoesNotFire)
{
	CExJoinWatchdog Watchdog;
	EXPECT_EQ(Watchdog.Update(true, 0, TEST_FREQUENCY, false, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::NONE);
	EXPECT_EQ(Watchdog.Update(true, 60000, TEST_FREQUENCY, false, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::NONE);
	EXPECT_EQ(Watchdog.Retries(), 0);
}

TEST(ExJoinWatchdog, StartsTimerOnlyWhileWaitingForInitialMapInfo)
{
	CExJoinWatchdog Watchdog;
	EXPECT_EQ(Watchdog.Update(false, 0, TEST_FREQUENCY, true, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::NONE);
	EXPECT_EQ(Watchdog.Update(true, 0, TEST_FREQUENCY, true, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::NONE);
	EXPECT_EQ(Watchdog.Update(true, TEST_TIMEOUT_MS - 1, TEST_FREQUENCY, true, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::NONE);
	EXPECT_EQ(Watchdog.Update(true, TEST_TIMEOUT_MS, TEST_FREQUENCY, true, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::RETRY);
	EXPECT_EQ(Watchdog.Retries(), 1);
}

TEST(ExJoinWatchdog, LeavesInitialStageResetsTimer)
{
	CExJoinWatchdog Watchdog;
	EXPECT_EQ(Watchdog.Update(true, 0, TEST_FREQUENCY, true, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::NONE);
	EXPECT_EQ(Watchdog.Update(false, TEST_TIMEOUT_MS - 1, TEST_FREQUENCY, true, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::NONE);
	EXPECT_EQ(Watchdog.Update(true, TEST_TIMEOUT_MS, TEST_FREQUENCY, true, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::NONE);
	EXPECT_EQ(Watchdog.Update(true, TEST_TIMEOUT_MS * 2 - 1, TEST_FREQUENCY, true, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::NONE);
	EXPECT_EQ(Watchdog.Update(true, TEST_TIMEOUT_MS * 2, TEST_FREQUENCY, true, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::RETRY);
}

TEST(ExJoinWatchdog, RetriesUpToLimitThenAborts)
{
	CExJoinWatchdog Watchdog;
	EXPECT_EQ(Watchdog.Update(true, 0, TEST_FREQUENCY, true, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::NONE);
	EXPECT_EQ(Watchdog.Update(true, TEST_TIMEOUT_MS, TEST_FREQUENCY, true, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::RETRY);
	EXPECT_EQ(Watchdog.Update(true, TEST_TIMEOUT_MS * 2, TEST_FREQUENCY, true, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::RETRY);
	EXPECT_EQ(Watchdog.Update(true, TEST_TIMEOUT_MS * 3, TEST_FREQUENCY, true, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::ABORT);
	EXPECT_EQ(Watchdog.Retries(), 2);
}

TEST(ExJoinWatchdog, ZeroRetriesAbortsAfterTimeout)
{
	CExJoinWatchdog Watchdog;
	EXPECT_EQ(Watchdog.Update(true, 0, TEST_FREQUENCY, true, TEST_TIMEOUT_MS, 0), EExJoinWatchdogAction::NONE);
	EXPECT_EQ(Watchdog.Update(true, TEST_TIMEOUT_MS, TEST_FREQUENCY, true, TEST_TIMEOUT_MS, 0), EExJoinWatchdogAction::ABORT);
	EXPECT_EQ(Watchdog.Retries(), 0);
}

TEST(ExJoinWatchdog, ResetClearsRetriesAndWaitingTimer)
{
	CExJoinWatchdog Watchdog;
	EXPECT_EQ(Watchdog.Update(true, 0, TEST_FREQUENCY, true, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::NONE);
	EXPECT_EQ(Watchdog.Update(true, TEST_TIMEOUT_MS, TEST_FREQUENCY, true, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::RETRY);
	Watchdog.Reset();
	EXPECT_EQ(Watchdog.Retries(), 0);
	EXPECT_EQ(Watchdog.Update(true, TEST_TIMEOUT_MS * 2, TEST_FREQUENCY, true, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::NONE);
	EXPECT_EQ(Watchdog.Update(true, TEST_TIMEOUT_MS * 3, TEST_FREQUENCY, true, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::RETRY);
}

TEST(ExJoinWatchdog, OnlineResetsPendingRetries)
{
	CExJoinWatchdog Watchdog;
	EXPECT_EQ(Watchdog.Update(true, 0, TEST_FREQUENCY, true, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::NONE);
	EXPECT_EQ(Watchdog.Update(true, TEST_TIMEOUT_MS, TEST_FREQUENCY, true, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::RETRY);
	Watchdog.OnOnline();
	EXPECT_EQ(Watchdog.Retries(), 0);
}

TEST(ExJoinWatchdog, FrequencyIsTreatedAsTicksPerSecond)
{
	CExJoinWatchdog Watchdog;
	EXPECT_EQ(Watchdog.Update(true, 0, 10000, true, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::NONE);
	EXPECT_EQ(Watchdog.Update(true, 49999, 10000, true, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::NONE);
	EXPECT_EQ(Watchdog.Update(true, 50000, 10000, true, TEST_TIMEOUT_MS, 2), EExJoinWatchdogAction::RETRY);
}
