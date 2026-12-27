#include <game/client/components/exclient/video_preset_labels.h>

#include <gtest/gtest.h>

// 上游 libx264 固定 preset 名称序列：0=ultrafast … 9=placebo。
TEST(ExVideoPresetLabels, PresetNamesMatchUpstreamSequence)
{
	EXPECT_STREQ(ex_video_encode::ExVideoPresetName(0), "ultrafast");
	EXPECT_STREQ(ex_video_encode::ExVideoPresetName(1), "superfast");
	EXPECT_STREQ(ex_video_encode::ExVideoPresetName(2), "veryfast");
	EXPECT_STREQ(ex_video_encode::ExVideoPresetName(3), "faster");
	EXPECT_STREQ(ex_video_encode::ExVideoPresetName(4), "fast");
	EXPECT_STREQ(ex_video_encode::ExVideoPresetName(5), "medium");
	EXPECT_STREQ(ex_video_encode::ExVideoPresetName(6), "slow");
	EXPECT_STREQ(ex_video_encode::ExVideoPresetName(7), "slower");
	EXPECT_STREQ(ex_video_encode::ExVideoPresetName(8), "veryslow");
	EXPECT_STREQ(ex_video_encode::ExVideoPresetName(9), "placebo");
}

// 越界输入钳制到合法区间，不越界访问。
TEST(ExVideoPresetLabels, PresetNameClampsOutOfRange)
{
	EXPECT_STREQ(ex_video_encode::ExVideoPresetName(-1), "ultrafast");
	EXPECT_STREQ(ex_video_encode::ExVideoPresetName(-100), "ultrafast");
	EXPECT_STREQ(ex_video_encode::ExVideoPresetName(10), "placebo");
	EXPECT_STREQ(ex_video_encode::ExVideoPresetName(1000), "placebo");
}

// 提示键未加载语言库时回退英文源键；推荐档 medium 说明含推荐标记，placebo 标注仅供测试。
TEST(ExVideoPresetLabels, PresetHintKeys)
{
	EXPECT_STREQ(ex_video_encode::ExVideoPresetHint(5), "Balanced (recommended)");
	EXPECT_STREQ(ex_video_encode::ExVideoPresetHint(9), "Extremely slow, for testing only");
	EXPECT_STREQ(ex_video_encode::ExVideoPresetHint(0), "Fastest encode, largest files");
	// 越界输入钳制后回退到合法键，不为空指针。
	EXPECT_STREQ(ex_video_encode::ExVideoPresetHint(-1), "Fastest encode, largest files");
	EXPECT_STREQ(ex_video_encode::ExVideoPresetHint(10), "Extremely slow, for testing only");
}

// CRF 默认 18 落在高（推荐）档位；档位区间 0-15 / 16-23 / 24-31 / 32+ 正确分界。
TEST(ExVideoPresetLabels, CrfDefaultFallsIntoRecommendedTier)
{
	EXPECT_EQ(ex_video_encode::CRF_DEFAULT, 18);
	EXPECT_EQ(ex_video_encode::PRESET_RECOMMENDED, 5);

	EXPECT_STREQ(ex_video_encode::ExVideoCrfTierLabel(0), "Very high");
	EXPECT_STREQ(ex_video_encode::ExVideoCrfTierLabel(15), "Very high");
	EXPECT_STREQ(ex_video_encode::ExVideoCrfTierLabel(16), "High (recommended)");
	EXPECT_STREQ(ex_video_encode::ExVideoCrfTierLabel(ex_video_encode::CRF_DEFAULT), "High (recommended)");
	EXPECT_STREQ(ex_video_encode::ExVideoCrfTierLabel(23), "High (recommended)");
	EXPECT_STREQ(ex_video_encode::ExVideoCrfTierLabel(24), "Medium");
	EXPECT_STREQ(ex_video_encode::ExVideoCrfTierLabel(31), "Medium");
	EXPECT_STREQ(ex_video_encode::ExVideoCrfTierLabel(32), "Low");
	EXPECT_STREQ(ex_video_encode::ExVideoCrfTierLabel(51), "Low");
}
