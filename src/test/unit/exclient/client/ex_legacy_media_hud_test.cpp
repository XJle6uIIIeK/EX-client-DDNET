#include <game/client/ExUi/ExLegacyMediaHud.h>

#include <gtest/gtest.h>

#include <array>
#include <cstddef>

namespace
{
	void ExpectContained(const CUIRect &Outer, const CUIRect &Inner)
	{
		EXPECT_GT(Inner.w, 0.0f);
		EXPECT_GT(Inner.h, 0.0f);
		EXPECT_GE(Inner.x, Outer.x - 0.0001f);
		EXPECT_GE(Inner.y, Outer.y - 0.0001f);
		EXPECT_LE(Inner.x + Inner.w, Outer.x + Outer.w + 0.0001f);
		EXPECT_LE(Inner.y + Inner.h, Outer.y + Outer.h + 0.0001f);
	}

	void ExpectSeparate(const CUIRect &First, const CUIRect &Second)
	{
		EXPECT_TRUE(First.x + First.w <= Second.x || Second.x + Second.w <= First.x ||
			    First.y + First.h <= Second.y || Second.y + Second.h <= First.y);
	}

}

TEST(ExLegacyMediaHudContent, NoMetadataOrLyricsHidesThePanel)
{
	const auto Content = ExLegacyMediaHudContent(false, false, false, false);
	EXPECT_FALSE(Content.m_Visible);
	EXPECT_FALSE(Content.m_ShowMetadata);
	EXPECT_FALSE(Content.m_ShowArtist);
	EXPECT_FALSE(Content.m_ShowLyrics);
	const auto Layout = ExLegacyMediaHudLayout(25.0f, 50.0f, 400.0f, 300.0f, Content);
	EXPECT_FLOAT_EQ(Layout.m_Panel.w, 0.0f);
	EXPECT_FLOAT_EQ(Layout.m_Panel.h, 0.0f);
}

TEST(ExLegacyMediaHudContent, ArtistWithoutTitleUsesTheMainTextRow)
{
	const auto Content = ExLegacyMediaHudContent(false, true, false, false);
	ASSERT_TRUE(Content.m_Visible);
	EXPECT_TRUE(Content.m_ShowMetadata);
	EXPECT_FALSE(Content.m_ShowArtist);
	const auto Layout = ExLegacyMediaHudLayout(25.0f, 50.0f, 400.0f, 300.0f, Content);
	ExpectContained(Layout.m_Panel, Layout.m_Title);
	EXPECT_FLOAT_EQ(Layout.m_Artist.h, 0.0f);
	EXPECT_GT(Layout.m_Progress.w, 0.0f);
}

TEST(ExLegacyMediaHudContent, CurrentLyricAddsAnIndependentRowBelowMetadata)
{
	const auto Content = ExLegacyMediaHudContent(true, true, true, false);
	ASSERT_TRUE(Content.m_ShowMetadata);
	ASSERT_TRUE(Content.m_ShowLyrics);
	const auto Layout = ExLegacyMediaHudLayout(25.0f, 50.0f, 400.0f, 300.0f, Content);
	ExpectContained(Layout.m_Panel, Layout.m_Lyrics);
	EXPECT_GT(Layout.m_Lyrics.y, Layout.m_Progress.y + Layout.m_Progress.h);
}

TEST(ExLegacyMediaHudContent, ActiveLyricsReserveTheRowDuringAnInterludeWithoutMetadata)
{
	const auto CurrentContent = ExLegacyMediaHudContent(false, false, true, true);
	const auto InterludeContent = ExLegacyMediaHudContent(false, false, false, true);
	ASSERT_TRUE(InterludeContent.m_Visible);
	EXPECT_FALSE(InterludeContent.m_ShowMetadata);
	EXPECT_TRUE(InterludeContent.m_ShowLyrics);
	const auto Current = ExLegacyMediaHudLayout(25.0f, 50.0f, 400.0f, 300.0f, CurrentContent);
	const auto Interlude = ExLegacyMediaHudLayout(25.0f, 50.0f, 400.0f, 300.0f, InterludeContent);
	ExpectContained(Interlude.m_Panel, Interlude.m_Lyrics);
	EXPECT_FLOAT_EQ(Interlude.m_Panel.h, Current.m_Panel.h);
	EXPECT_FLOAT_EQ(Interlude.m_Lyrics.y, Current.m_Lyrics.y);
	EXPECT_FLOAT_EQ(Interlude.m_Cover.w, 0.0f);
}

TEST(ExLegacyMediaHudContent, DisablingLyricsRestoresTheCompactMetadataPanel)
{
	const auto Expanded = ExLegacyMediaHudLayout(25.0f, 50.0f, 400.0f, 300.0f, ExLegacyMediaHudContent(true, true, true, true));
	const auto CompactContent = ExLegacyMediaHudContent(true, true, false, false);
	ASSERT_TRUE(CompactContent.m_Visible);
	EXPECT_FALSE(CompactContent.m_ShowLyrics);
	const auto Compact = ExLegacyMediaHudLayout(25.0f, 50.0f, 400.0f, 300.0f, CompactContent);
	EXPECT_LT(Compact.m_Panel.h, Expanded.m_Panel.h);
	EXPECT_FLOAT_EQ(Compact.m_Lyrics.h, 0.0f);
	EXPECT_FLOAT_EQ(Compact.m_Title.y, Expanded.m_Title.y);
	EXPECT_FLOAT_EQ(Compact.m_Artist.y, Expanded.m_Artist.y);
}

TEST(ExLegacyMediaHudLayout, CoverMetadataProgressAndLyricsHaveSeparateRegions)
{
	const auto Layout = ExLegacyMediaHudLayout(25.0f, 50.0f, 400.0f, 300.0f, ExLegacyMediaHudContent(true, true, true, true));
	const std::array<CUIRect, 5> aRegions = {Layout.m_Cover, Layout.m_Title, Layout.m_Artist, Layout.m_Progress, Layout.m_Lyrics};
	for(size_t First = 0; First < aRegions.size(); ++First)
	{
		SCOPED_TRACE(First);
		ExpectContained(Layout.m_Panel, aRegions[First]);
		for(size_t Second = First + 1; Second < aRegions.size(); ++Second)
		{
			SCOPED_TRACE(Second);
			ExpectSeparate(aRegions[First], aRegions[Second]);
		}
	}
}

TEST(ExLegacyMediaHudLayout, AddingLyricsKeepsTheCoverAtItsMetadataAnchor)
{
	const auto Compact = ExLegacyMediaHudLayout(25.0f, 60.0f, 400.0f, 300.0f, ExLegacyMediaHudContent(true, true, false, false));
	const auto Expanded = ExLegacyMediaHudLayout(25.0f, 60.0f, 400.0f, 300.0f, ExLegacyMediaHudContent(true, true, true, true));
	EXPECT_FLOAT_EQ(Expanded.m_Cover.x, Compact.m_Cover.x);
	EXPECT_FLOAT_EQ(Expanded.m_Cover.y, Compact.m_Cover.y);
	EXPECT_FLOAT_EQ(Expanded.m_Cover.w, Compact.m_Cover.w);
	EXPECT_FLOAT_EQ(Expanded.m_Cover.h, Compact.m_Cover.h);
	EXPECT_GT(Expanded.m_Panel.h, Compact.m_Panel.h);
}

TEST(ExLegacyMediaHudLayout, OffscreenAnchorsAndSmallViewportsKeepEveryRegionInsideTheScreen)
{
	struct SCase
	{
		float m_AnchorX;
		float m_CenterY;
		float m_Width;
		float m_Height;
	};
	const SCase aCases[] = {
		{-200.0f, -100.0f, 400.0f, 300.0f},
		{500.0f, 350.0f, 400.0f, 300.0f},
		{30.0f, 20.0f, 60.0f, 300.0f},
		{300.0f, 50.0f, 400.0f, 20.0f},
		{10.0f, 10.0f, 1.0f, 1.0f},
	};
	for(const auto &Case : aCases)
	{
		SCOPED_TRACE(::testing::Message() << Case.m_Width << " x " << Case.m_Height << " at " << Case.m_AnchorX << ", " << Case.m_CenterY);
		const auto Layout = ExLegacyMediaHudLayout(Case.m_AnchorX, Case.m_CenterY, Case.m_Width, Case.m_Height, ExLegacyMediaHudContent(true, true, true, true));
		ExpectContained({0.0f, 0.0f, Case.m_Width, Case.m_Height}, Layout.m_Panel);
		for(const auto &Region : {Layout.m_Cover, Layout.m_Title, Layout.m_Artist, Layout.m_Progress, Layout.m_Lyrics})
			ExpectContained(Layout.m_Panel, Region);
		EXPECT_FLOAT_EQ(Layout.m_Cover.w, Layout.m_Cover.h);
	}
}
