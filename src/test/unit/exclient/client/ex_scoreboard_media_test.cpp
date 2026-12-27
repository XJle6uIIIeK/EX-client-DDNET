#include <game/client/components/exclient/scoreboard_media_controls.h>

#include <gtest/gtest.h>

TEST(ExScoreboardMedia, RightRailFitsNarrowAndWideScreens)
{
	for(const float Width : {400.0f, 710.0f, 1066.0f})
	{
		const float BoardWidth = ExScoreboardMediaMaxWidth(Width, true);
		const CUIRect Board{(Width - BoardWidth) * 0.5f, 75.0f, BoardWidth, 385.0f};
		const CUIRect Rail = ExScoreboardMediaRail(Board, {0.0f, 0.0f, Width, 600.0f});
		EXPECT_FLOAT_EQ(Rail.x - (Board.x + Board.w), ExScoreboardMediaRailGap);
		EXPECT_LE(Rail.x + Rail.w + ExScoreboardMediaRailScreenMargin, Width + 0.001f);
		EXPECT_GE(Rail.y, Board.y);
		EXPECT_LE(Rail.y + Rail.h, Board.y + Board.h);
	}
}

TEST(ExScoreboardMedia, RailAnchorsToPanelNotItsInsetContent)
{
	// 内容区左右各内缩一档面板圆角；媒体条若挂在内容区右缘会压进面板。
	const CUIRect Panel{300.0f, 75.0f, 860.0f, 385.0f};
	const CUIRect Content{Panel.x + ui_token::radius::CARD, Panel.y, Panel.w - 2.0f * ui_token::radius::CARD, Panel.h};
	const CUIRect Screen{0.0f, 0.0f, 1460.0f, 600.0f};
	EXPECT_LT(ExScoreboardMediaRail(Content, Screen).x, Panel.x + Panel.w);
	EXPECT_GE(ExScoreboardMediaRail(Panel, Screen).x, Panel.x + Panel.w);
}

TEST(ExScoreboardMedia, VolumeTrackMapsTopToMaximumAndClampsDrag)
{
	const CUIRect Track{10.0f, 20.0f, 4.0f, 100.0f};
	EXPECT_FLOAT_EQ(ExScoreboardMediaVolumeAt(20.0f, Track), 1.0f);
	EXPECT_FLOAT_EQ(ExScoreboardMediaVolumeAt(70.0f, Track), 0.5f);
	EXPECT_FLOAT_EQ(ExScoreboardMediaVolumeAt(120.0f, Track), 0.0f);
	EXPECT_FLOAT_EQ(ExScoreboardMediaVolumeAt(-20.0f, Track), 1.0f);
	EXPECT_FLOAT_EQ(ExScoreboardMediaVolumeAt(200.0f, Track), 0.0f);
}

TEST(ExScoreboardMedia, LargeUiScaleKeepsWholeVolumeControlOnScreen)
{
	const CUIRect Screen{0.0f, 0.0f, 400.0f, 300.0f};
	const CUIRect Board{38.0f, 75.0f, 324.0f, 385.0f};
	const CUIRect Rail = ExScoreboardMediaRail(Board, Screen);
	EXPECT_GE(Rail.y, Screen.y);
	EXPECT_LE(Rail.y + Rail.h, Screen.y + Screen.h);
}
