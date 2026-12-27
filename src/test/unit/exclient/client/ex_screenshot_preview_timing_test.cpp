#include <game/client/components/exclient/screenshot_preview_timing.h>

#include <gtest/gtest.h>

using namespace std::chrono_literals;

TEST(ExScreenshotPreviewTiming, FadesAndExpiresOneSecondAfterCaptureWithoutInput)
{
	CExScreenshotPreviewTiming Timing;
	Timing.Start(5s);
	EXPECT_FLOAT_EQ(Timing.Alpha(5500ms), 1.0f);
	EXPECT_GT(Timing.Alpha(5900ms), 0.0f);
	EXPECT_LT(Timing.Alpha(5900ms), 1.0f);
	EXPECT_FLOAT_EQ(Timing.Alpha(6s), 0.0f);
}

TEST(ExScreenshotPreviewTiming, FirstFrameAfterLongPauseSkipsExpiredPreview)
{
	CExScreenshotPreviewTiming Timing;
	Timing.Start(5s);
	EXPECT_FLOAT_EQ(Timing.Alpha(8s), 0.0f);
}

TEST(ExScreenshotPreviewTiming, ManualDismissCanOnlyShortenLifetime)
{
	CExScreenshotPreviewTiming Timing;
	Timing.Start(5s);
	Timing.Dismiss(5400ms);
	Timing.Dismiss(5500ms);
	EXPECT_FLOAT_EQ(Timing.Alpha(5620ms), 0.0f);

	Timing.Start(8s);
	Timing.Dismiss(8900ms);
	EXPECT_FLOAT_EQ(Timing.Alpha(9s), 0.0f);
}

TEST(ExScreenshotPreviewTiming, ReplacementGetsItsOwnFullLifetime)
{
	CExScreenshotPreviewTiming Timing;
	Timing.Start(5s);
	Timing.Dismiss(5500ms);
	Timing.Start(5600ms);
	EXPECT_FLOAT_EQ(Timing.ElapsedSeconds(5600ms), 0.0f);
	EXPECT_FLOAT_EQ(Timing.Alpha(6s), 1.0f);
	EXPECT_FLOAT_EQ(Timing.Alpha(6600ms), 0.0f);
}
