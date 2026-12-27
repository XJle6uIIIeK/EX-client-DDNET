#include <engine/shared/ex_background_refresh.h>

#include <gtest/gtest.h>

using namespace std::chrono_literals;

TEST(ExBackgroundRefresh, FollowDisplayUsesDetectedDisplayRate)
{
	EXPECT_EQ(ExResolveBackgroundRefreshRate(EExBackgroundRefreshMode::FOLLOW_DISPLAY, 144, 160, 0), 160);
	EXPECT_EQ(ExResolveBackgroundRefreshRate(EExBackgroundRefreshMode::FOLLOW_DISPLAY, 144, 1000, 0), 1000);
}

TEST(ExBackgroundRefresh, FollowDisplayFallsBackWhenDisplayRateIsUnusable)
{
	EXPECT_EQ(ExResolveBackgroundRefreshRate(EExBackgroundRefreshMode::FOLLOW_DISPLAY, 144, 0, 0), EX_BACKGROUND_REFRESH_FALLBACK_RATE);
	EXPECT_EQ(ExResolveBackgroundRefreshRate(EExBackgroundRefreshMode::FOLLOW_DISPLAY, 144, 5, 0), EX_BACKGROUND_REFRESH_FALLBACK_RATE);
	EXPECT_EQ(ExResolveBackgroundRefreshRate(EExBackgroundRefreshMode::FOLLOW_DISPLAY, 144, 1001, 0), EX_BACKGROUND_REFRESH_FALLBACK_RATE);
	EXPECT_EQ(ExResolveBackgroundRefreshRate(EExBackgroundRefreshMode::FOLLOW_DISPLAY, 144, -1, 0), EX_BACKGROUND_REFRESH_FALLBACK_RATE);
}

TEST(ExBackgroundRefresh, CustomUsesStoredInactiveRate)
{
	EXPECT_EQ(ExResolveBackgroundRefreshRate(EExBackgroundRefreshMode::CUSTOM, 144, 160, 0), 144);
	EXPECT_EQ(ExResolveBackgroundRefreshRate(EExBackgroundRefreshMode::CUSTOM, 0, 160, 0), 0);
	EXPECT_EQ(ExResolveBackgroundRefreshRate(EExBackgroundRefreshMode::CUSTOM, -5, 160, 0), 0);
}

TEST(ExBackgroundRefresh, UnlimitedIgnoresAllRates)
{
	EXPECT_EQ(ExResolveBackgroundRefreshRate(EExBackgroundRefreshMode::UNLIMITED, 144, 160, 120), 0);
	EXPECT_EQ(ExResolveBackgroundRefreshRate(EExBackgroundRefreshMode::UNLIMITED, 0, 0, 0), 0);
}

TEST(ExBackgroundRefresh, BackgroundNeverExceedsActiveUpdateRate)
{
	// 前台把更新频率压到 120 时，失焦后不能反而按 160 跑。
	EXPECT_EQ(ExResolveBackgroundRefreshRate(EExBackgroundRefreshMode::FOLLOW_DISPLAY, 0, 160, 120), 120);
	EXPECT_EQ(ExResolveBackgroundRefreshRate(EExBackgroundRefreshMode::CUSTOM, 200, 160, 144), 144);
	// 前台不限（0）时后台按自己的上限走。
	EXPECT_EQ(ExResolveBackgroundRefreshRate(EExBackgroundRefreshMode::FOLLOW_DISPLAY, 0, 160, 0), 160);
}

TEST(ExBackgroundRefresh, UnknownModeFallsBackToFollowDisplay)
{
	EXPECT_EQ(ExBackgroundRefreshModeFromConfig(-1), EExBackgroundRefreshMode::FOLLOW_DISPLAY);
	EXPECT_EQ(ExBackgroundRefreshModeFromConfig(3), EExBackgroundRefreshMode::FOLLOW_DISPLAY);
	EXPECT_EQ(ExBackgroundRefreshModeFromConfig(1), EExBackgroundRefreshMode::CUSTOM);
	EXPECT_EQ(ExBackgroundRefreshModeFromConfig(2), EExBackgroundRefreshMode::UNLIMITED);
}

TEST(ExBackgroundRefresh, ExpiredDeadlineSkipsBothWaits)
{
	for(const auto Delay : {0ns, -1ns})
	{
		ExWaitForWindowsIdle(Delay,
			[](int64_t, uint32_t) {
				ADD_FAILURE();
				return false;
			},
			[](uint32_t) { ADD_FAILURE(); });
	}
}

TEST(ExBackgroundRefresh, FractionalFrameUsesOneRelativeTimerWithFiniteTimeout)
{
	int Calls = 0;
	ExWaitForWindowsIdle(3547666ns,
		[&](int64_t DueTime, uint32_t TimeoutMs) {
			++Calls;
			EXPECT_EQ(DueTime, -35477);
			EXPECT_EQ(TimeoutMs, 4u);
			return true;
		},
		[](uint32_t) { ADD_FAILURE(); });
	EXPECT_EQ(Calls, 1);
}

TEST(ExBackgroundRefresh, TimerFailureFallsBackOnceEvenForSubTickWaits)
{
	int Sleeps = 0;
	ExWaitForWindowsIdle(1ns,
		[](int64_t DueTime, uint32_t TimeoutMs) {
			EXPECT_EQ(DueTime, -1);
			EXPECT_EQ(TimeoutMs, 1u);
			return false;
		},
		[&](uint32_t Milliseconds) {
			++Sleeps;
			EXPECT_EQ(Milliseconds, 1u);
		});
	EXPECT_EQ(Sleeps, 1);
}

TEST(ExBackgroundRefresh, ExcessiveDeadlineCannotExceedOneHertzFrame)
{
	int Calls = 0;
	ExWaitForWindowsIdle(std::chrono::nanoseconds::max(),
		[&](int64_t DueTime, uint32_t TimeoutMs) {
			++Calls;
			EXPECT_EQ(DueTime, -10000000);
			EXPECT_EQ(TimeoutMs, 1000u);
			return true;
		},
		[](uint32_t) { ADD_FAILURE(); });
	EXPECT_EQ(Calls, 1);
}
