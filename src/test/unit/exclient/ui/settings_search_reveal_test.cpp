#include <game/client/ExUi/SettingsSearchHighlight.h>
#include <game/client/ExUi/SettingsSearchReveal.h>
#include <game/client/ExUi/UiSurfaceText.h>

#include <gtest/gtest.h>

// 点击定位时旧结果卡仍可能继续绘制；下一次进入目标卡才绑定定位请求。
TEST(SettingsSearchReveal, LocateRevokesThePreviewAndTheNextCardUsesTheTargetKeys)
{
	ex_settings_reveal::Clear();
	ex_settings_reveal::SetPreviews({{"ex:card", {"row-a"}}});
	ex_settings_reveal::BeginCard("ex:card", nullptr, false);
	ASSERT_TRUE(ex_settings_reveal::ShouldReveal("row-a", nullptr));

	ASSERT_TRUE(ex_settings_reveal::Request("ex:card", {"row-b"}));

	EXPECT_FALSE(ex_settings_reveal::ShouldReveal("row-a", nullptr));
	EXPECT_FALSE(ex_settings_reveal::ShouldReveal("row-b", nullptr));
	ex_settings_reveal::EndCard();
	ex_settings_reveal::BeginCard("ex:card", nullptr, false);
	EXPECT_FALSE(ex_settings_reveal::ShouldReveal("row-a", nullptr));
	EXPECT_TRUE(ex_settings_reveal::ShouldReveal("row-b", nullptr));

	ex_settings_reveal::EndCard();
	EXPECT_FALSE(ex_settings_reveal::ShouldReveal("row-b", nullptr));
	ex_settings_reveal::Clear();
}

TEST(SettingsSearchReveal, ATitleOnlyLocateHighlightsOnlyItsTargetCardUntilExpiry)
{
	ex_settings_reveal::Clear();
	EXPECT_TRUE(ex_settings_reveal::PublishRequest("deck:tclient-configs-actions", {}));
	EXPECT_TRUE(ex_settings_reveal::TargetsCard("deck:tclient-configs-actions"));
	EXPECT_FALSE(ex_settings_reveal::TargetsCard("tclient:cursor"));
	{
		const ex_settings_reveal::CCardScope Card("deck:tclient-configs-actions", nullptr, true);
		EXPECT_FALSE(ex_settings_reveal::ShouldReveal("Config Filters", nullptr));
	}
	ex_settings_reveal::State().m_ExpireSeconds = ex_settings_reveal::NowSeconds() - 1.0;
	EXPECT_FALSE(ex_settings_reveal::TargetsCard("deck:tclient-configs-actions"));
	ex_settings_reveal::Clear();
}

TEST(SettingsSearchReveal, ReplacingPreviewsDoesNotLeaveDanglingKeys)
{
	ex_settings_reveal::Clear();
	ex_settings_reveal::SetPreviews({{"ex:card", {"row-a"}}});
	ex_settings_reveal::BeginCard("ex:card", nullptr, false);
	ASSERT_TRUE(ex_settings_reveal::ShouldReveal("row-a", nullptr));

	// 预览整体替换后，旧指针必须失效；BeginCard 下一次重新绑定新预览。
	ex_settings_reveal::SetPreviews({{"ex:card", {"row-b"}}});
	EXPECT_FALSE(ex_settings_reveal::ShouldReveal("row-a", nullptr));

	ex_settings_reveal::EndCard();
	ex_settings_reveal::BeginCard("ex:card", nullptr, false);
	EXPECT_FALSE(ex_settings_reveal::ShouldReveal("row-a", nullptr));
	EXPECT_TRUE(ex_settings_reveal::ShouldReveal("row-b", nullptr));
	ex_settings_reveal::EndCard();
	ex_settings_reveal::Clear();
}

TEST(SettingsSearchHighlight, MiddleGraySurfaceFallsBackToReadableForeground)
{
	const ColorRGBA Surface{0.70f, 0.70f, 0.70f, 1.0f};
	CUiScopedSurfaceText Scope(nullptr, Surface);
	const ColorRGBA Match = ex_settings_highlight::ResolveMatchColor();
	const float Contrast = ex_settings_highlight::ContrastRatio(Surface, Match);
	EXPECT_GE(Contrast, 4.5f);
}

TEST(SettingsSearchHighlight, OppositeEndsKeepTheYellowMatchTokens)
{
	{
		const ColorRGBA Surface{1.0f, 1.0f, 1.0f, 1.0f};
		CUiScopedSurfaceText Scope(nullptr, Surface);
		const ColorRGBA Match = ex_settings_highlight::ResolveMatchColor();
		EXPECT_EQ(Match, ui_token::color::SEARCH_MATCH_ON_LIGHT);
	}
	{
		const ColorRGBA Surface{0.02f, 0.02f, 0.02f, 1.0f};
		CUiScopedSurfaceText Scope(nullptr, Surface);
		const ColorRGBA Match = ex_settings_highlight::ResolveMatchColor();
		EXPECT_EQ(Match, ui_token::color::SEARCH_MATCH_ON_DARK);
	}
}
