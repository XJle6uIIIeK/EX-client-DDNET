#include <game/client/components/exclient/screenshot_manager.h>

#include <gtest/gtest.h>

TEST(ExScreenshotWatermarkText, ComposeKeepsEnabledPartsInStableOrder)
{
	EXPECT_EQ(CExScreenshotManager::ComposeWatermarkText("2026-09-27 12:34:56", "dm1", "我的截图"), "2026-09-27 12:34:56 | MAP: dm1 | 我的截图");
	EXPECT_EQ(CExScreenshotManager::ComposeWatermarkText(nullptr, "dm1", "我的截图"), "MAP: dm1 | 我的截图");
}

TEST(ExScreenshotWatermarkText, ComposeOmitsEmptyPartsWithoutDanglingSeparators)
{
	EXPECT_TRUE(CExScreenshotManager::ComposeWatermarkText(nullptr, nullptr, "").empty());
	EXPECT_EQ(CExScreenshotManager::ComposeWatermarkText("", "", "只保留这段"), "只保留这段");
}
