#include <game/client/ExUi/ExLegacyMediaHud.h>
#include <game/client/ExUi/ExLyricsHud.h>
#include <game/client/components/hud_editor.h>
#include <game/client/components/hud_media_island_logic.h>

#include <gtest/gtest.h>

TEST(ExLyricsHudLayout, DetachedIslandHasAGapBelowTheMainIsland)
{
	const CUIRect Main{150.0f, 10.0f, 80.0f, 12.0f};
	const auto Lyrics = ExLyricsIslandLayout(Main, 400.0f, 300.0f, 1);
	EXPECT_GT(Lyrics.y, Main.y + Main.h);
	EXPECT_FLOAT_EQ(Lyrics.w, Main.w);
	EXPECT_FLOAT_EQ(Lyrics.x + Lyrics.w * 0.5f, Main.x + Main.w * 0.5f);
}

TEST(ExLyricsHudLayout, DetachedWidthFollowsChangesToTheMainIsland)
{
	for(const float Width : {60.0f, 80.0f, 140.0f})
	{
		SCOPED_TRACE(Width);
		const CUIRect Main{100.0f, 10.0f, Width, 12.0f};
		const auto Lyrics = ExLyricsIslandLayout(Main, 400.0f, 300.0f, 1);
		EXPECT_FLOAT_EQ(Lyrics.x, Main.x);
		EXPECT_FLOAT_EQ(Lyrics.w, Width);
	}
}

TEST(ExLyricsHudLayout, BilingualRowsIncreaseHeightWithoutChangingWidthOrTop)
{
	const CUIRect Main{150.0f, 10.0f, 80.0f, 12.0f};
	const auto Single = ExLyricsIslandLayout(Main, 400.0f, 300.0f, 1);
	const auto Bilingual = ExLyricsIslandLayout(Main, 400.0f, 300.0f, 2);
	EXPECT_GT(Bilingual.h, Single.h);
	EXPECT_FLOAT_EQ(Bilingual.w, Single.w);
	EXPECT_FLOAT_EQ(Bilingual.y, Single.y);
}

TEST(ExLyricsHudLayout, NarrowViewportKeepsHorizontalAlignmentAndClampsOnlyHeight)
{
	const CUIRect Main{100.0f, 290.0f, 80.0f, 12.0f};
	const auto Lyrics = ExLyricsIslandLayout(Main, 80.0f, 300.0f, 2);
	EXPECT_FLOAT_EQ(Lyrics.x, Main.x);
	EXPECT_GE(Lyrics.y, 0.0f);
	EXPECT_FLOAT_EQ(Lyrics.w, Main.w);
	EXPECT_LE(Lyrics.y + Lyrics.h, 300.0f);
}

TEST(ExLyricsHudLayout, NarrowViewportDoesNotShrinkLyricsIndependently)
{
	const CUIRect Main{0.0f, 10.0f, 140.0f, 12.0f};
	const auto Lyrics = ExLyricsIslandLayout(Main, 80.0f, 300.0f, 2);
	EXPECT_FLOAT_EQ(Lyrics.w, Main.w);
}

TEST(ExLyricsHudLayout, FollowingKeepsBothEdgesAlignedWhenTheMainCapsuleCrossesScreenEdges)
{
	for(const float X : {-50.0f, 0.0f, 500.0f})
	{
		SCOPED_TRACE(X);
		const CUIRect Main{X, 10.0f, 140.0f, 12.0f};
		const auto Lyrics = ExLyricsIslandLayout(Main, 600.0f, 300.0f, 2, true);
		EXPECT_FLOAT_EQ(Lyrics.x, Main.x);
		EXPECT_FLOAT_EQ(Lyrics.x + Lyrics.w, Main.x + Main.w);
	}
}

TEST(ExLyricsHudLayout, EntranceAnimationFollowsTheCurrentMainWidthAndHudScale)
{
	const CUIRect Target{100.0f, 10.0f, 120.0f, 12.0f};
	const CUIRect Transform{0.0f, 0.0f, 240.0f, 30.0f};
	for(const float Progress : {0.0f, 0.25f, 0.5f, 0.9f, 1.0f})
	{
		SCOPED_TRACE(Progress);
		const auto Pose = ExHudMediaIslandEntrancePose(Target, 6.0f, ColorRGBA(0.0f, 0.0f, 0.0f, 1.0f), Progress);
		for(const float Scale : {0.5f, 1.0f, 1.5f, 4.0f})
		{
			SCOPED_TRACE(Scale);
			const auto Anchor = ExLyricsHudAnchor(Pose.m_Rect, Transform,
				{10.0f, 20.0f, Transform.w * Scale, Transform.h * Scale});
			for(const int Rows : {1, 2})
			{
				SCOPED_TRACE(Rows);
				const auto Lyrics = ExLyricsIslandLayout(Anchor, 600.0f, 300.0f, Rows);
				EXPECT_NEAR(Lyrics.w, Pose.m_Rect.w * Scale, 0.0001f);
			}
		}
	}
}

TEST(ExLyricsHudLayout, SavedLyricsScaleCannotChangeTheFinalWidth)
{
	const CUIRect Main{100.0f, 10.0f, 120.0f, 12.0f};
	for(const int SavedScale : {25, 75, 100, 110, 150, 200, 400})
	{
		SCOPED_TRACE(SavedScale);
		const auto Lyrics = ExLyricsIslandLayout(Main, 600.0f, 300.0f, 2);
		const float Scale = ExHudEditor::ResolveScale(SavedScale, false);
		EXPECT_FLOAT_EQ(Lyrics.w * Scale, Main.w);
	}
}

TEST(ExLyricsHudLayout, DefaultAnchorFollowsTheEditedMainIslandTransform)
{
	const auto Anchor = ExLyricsHudAnchor({20.0f, 10.0f, 100.0f, 12.0f},
		{0.0f, 0.0f, 200.0f, 20.0f}, {100.0f, 50.0f, 400.0f, 40.0f});
	EXPECT_FLOAT_EQ(Anchor.x, 140.0f);
	EXPECT_FLOAT_EQ(Anchor.y, 70.0f);
	EXPECT_FLOAT_EQ(Anchor.w, 200.0f);
	EXPECT_FLOAT_EQ(Anchor.h, 24.0f);
	const auto Lyrics = ExLyricsIslandLayout(Anchor, 600.0f, 300.0f, 2);
	EXPECT_FLOAT_EQ(Lyrics.x, Anchor.x);
	EXPECT_FLOAT_EQ(Lyrics.w, Anchor.w);
}

TEST(ExLyricsHudLayout, SatelliteBoundsDoNotIncreaseTheFollowedMainWidth)
{
	const CUIRect Main{100.0f, 10.0f, 120.0f, 12.0f};
	const auto Anchor = ExLyricsHudAnchor(Main,
		{60.0f, 10.0f, 220.0f, 12.0f}, {10.0f, 20.0f, 330.0f, 18.0f});
	const auto Lyrics = ExLyricsIslandLayout(Anchor, 600.0f, 300.0f, 2, true);
	EXPECT_FLOAT_EQ(Lyrics.w, 180.0f);
}

TEST(ExLyricsHudLayout, DisablingFollowingRestoresIndependentWidthAndScaling)
{
	const auto Lyrics = ExLyricsIslandLayout({100.0f, 10.0f, 80.0f, 12.0f}, 600.0f, 300.0f, 2, false);
	EXPECT_FLOAT_EQ(Lyrics.w, 105.0f);
	EXPECT_FLOAT_EQ(Lyrics.w * ExHudEditor::ResolveScale(150, true), 157.5f);
}

TEST(ExLyricsHudLayout, DisablingFollowingRestoresSavedHorizontalPosition)
{
	const CUIRect Main{200.0f, 10.0f, 140.0f, 12.0f};
	for(const bool Follow : {true, false, true})
	{
		SCOPED_TRACE(Follow);
		const auto Lyrics = ExLyricsIslandLayout(Main, 600.0f, 300.0f, 2, Follow);
		const float Scale = ExHudEditor::ResolveScale(150, !Follow);
		const auto Mode = Follow ? ExHudEditor::EHorizontalPlacement::DefaultPosition : ExHudEditor::EHorizontalPlacement::VisibleBounds;
		const auto Placement = ExHudEditor::ResolveHorizontalPlacement(Mode, true, 0.25f, Lyrics.x, Lyrics.w * Scale, 0.0f, 0.0f, 600.0f);
		EXPECT_FLOAT_EQ(Placement.m_Position, Follow ? Main.x : 150.0f);
		EXPECT_FLOAT_EQ(Lyrics.w * Scale, Follow ? Main.w : 157.5f);
	}
}

TEST(ExLyricsHudLayout, TwoLyricRowsReserveSpaceAfterIncomingSwapRequests)
{
	const auto Rows = ExHudMediaIslandSwapRows(3, true, true, 2);
	EXPECT_EQ(Rows.m_InlineSwapCount, 1);
	EXPECT_EQ(Rows.m_LyricsLineIndex, 2);
	EXPECT_EQ(Rows.m_BottomLineCount, 4);
}

TEST(ExLyricsHudLayout, LegacyBilingualLyricsKeepMetadataInPlace)
{
	const auto Single = ExLegacyMediaHudLayout(10, 40, 400, 300, ExLegacyMediaHudContent(true, true, true, true, 1));
	const auto Bilingual = ExLegacyMediaHudLayout(10, 40, 400, 300, ExLegacyMediaHudContent(true, true, true, true, 2));
	EXPECT_FLOAT_EQ(Single.m_Cover.y, Bilingual.m_Cover.y);
	EXPECT_FLOAT_EQ(Single.m_Title.y, Bilingual.m_Title.y);
	EXPECT_GT(Bilingual.m_Panel.h, Single.m_Panel.h);
}

TEST(ExLyricsScroll, PlaybackProgressMovesFromTheBeginningToTheEnd)
{
	EXPECT_FLOAT_EQ(ExLyricsScrollOffset(300.0f, 100.0f, 0.0f), 0.0f);
	EXPECT_FLOAT_EQ(ExLyricsScrollOffset(300.0f, 100.0f, 0.5f), 100.0f);
	EXPECT_FLOAT_EQ(ExLyricsScrollOffset(300.0f, 100.0f, 1.0f), 200.0f);
}

TEST(ExLyricsScroll, SeekingBackwardsReturnsToTheCorrespondingText)
{
	const float Later = ExLyricsScrollOffset(300.0f, 100.0f, 0.8f);
	const float Earlier = ExLyricsScrollOffset(300.0f, 100.0f, 0.3f);
	EXPECT_LT(Earlier, Later);
	EXPECT_FLOAT_EQ(Earlier, ExLyricsScrollOffset(300.0f, 100.0f, 0.3f));
}

TEST(ExLyricsScroll, MissingTimingAndShortRowsDoNotScroll)
{
	EXPECT_FLOAT_EQ(ExLyricsScrollOffset(300.0f, 100.0f, -1.0f), 0.0f);
	EXPECT_FLOAT_EQ(ExLyricsScrollOffset(80.0f, 100.0f, 0.8f), 0.0f);
	EXPECT_FLOAT_EQ(ExLyricsScrollOffset(300.0f, 0.0f, 0.8f), 0.0f);
}

TEST(ExLyricsIslandVisibility, PauseAtTenSecondsClosesAndPlaybackReopensFromTheCurrentPose)
{
	SExLyricsIslandVisibility State;
	constexpr float Dt = 1.0f / 16.0f;
	State.Update(true, true, false, Dt, 2);
	EXPECT_GT(State.m_Presence, 0);
	EXPECT_LT(State.m_Presence, 1);
	for(int i = 0; i < 159; ++i)
		State.Update(true, false, false, Dt, 2);
	EXPECT_TRUE(State.m_TargetVisible);
	EXPECT_FLOAT_EQ(State.m_Presence, 1);
	State.Update(true, false, false, Dt, 2);
	EXPECT_FALSE(State.m_TargetVisible);
	EXPECT_GT(State.m_Presence, 0);
	EXPECT_LT(State.m_Presence, 1);
	const float Before = State.m_Position, Velocity = State.m_Velocity;
	State.Update(true, true, false, 0, 2);
	EXPECT_TRUE(State.m_TargetVisible);
	EXPECT_EQ(State.m_PausedSeconds, 0.0);
	EXPECT_FLOAT_EQ(State.m_Position, Before);
	EXPECT_FLOAT_EQ(State.m_Velocity, Velocity);
	for(int i = 0; i < 24; ++i)
		State.Update(true, true, false, Dt, 2);
	EXPECT_FLOAT_EQ(State.m_Presence, 1);
}

TEST(ExLyricsIslandVisibility, LyricsTextUsesPixelAlignmentOnceTheEntranceSettles)
{
	SExLyricsIslandVisibility State;
	constexpr float Dt = 1.0f / 60.0f;
	State.Update(true, true, false, Dt, 2);
	EXPECT_TRUE(ExLyricsIslandTextIsAnimating(State.m_Position));
	// 过冲时 Alpha 已经为 1，但面板仍在缩放和位移。
	EXPECT_TRUE(ExLyricsIslandTextIsAnimating(1.02f));
	for(int Frame = 0; Frame < 120; ++Frame)
		State.Update(true, true, false, Dt, 2);
	EXPECT_FALSE(ExLyricsIslandTextIsAnimating(State.m_Position));
}

TEST(ExLyricsIslandVisibility, MissingLyricsKeepOwnedRowsUntilExitFinishes)
{
	SExLyricsIslandVisibility State;
	char aLine[] = "first";
	const char *apRows[] = {aLine, "translation"};
	State.CacheRows(apRows, 2, 0.42f);
	State.Update(true, true, false, 0, 0);
	aLine[0] = 'x';
	State.CacheRows(apRows, 0, -1);
	State.Update(false, false, false, 0.04f, 2);
	EXPECT_FALSE(State.m_TargetVisible);
	EXPECT_GT(State.m_Presence, 0);
	ASSERT_EQ(State.m_CachedRowCount, 2);
	EXPECT_STREQ(State.m_aaCachedRows[0], "first");
	EXPECT_STREQ(State.m_aaCachedRows[1], "translation");
	EXPECT_FLOAT_EQ(State.m_CachedProgress, 0.42f);
	for(int i = 0; i < 20; ++i)
		State.Update(false, false, false, 0.05f, 2);
	EXPECT_EQ(State.m_CachedRowCount, 0);
	EXPECT_FLOAT_EQ(State.m_Presence, 0);
}

TEST(ExLyricsIslandVisibility, EditorAndMotionOffApplyTheCurrentTargetImmediately)
{
	SExLyricsIslandVisibility State;
	for(int i = 0; i < 161; ++i)
		State.Update(true, false, false, 0.0625f, 0);
	EXPECT_FLOAT_EQ(State.m_Presence, 0);
	State.Update(false, false, true, 0.0625f, 0);
	EXPECT_FLOAT_EQ(State.m_Presence, 1);
	EXPECT_EQ(State.m_PausedSeconds, 0.0);
	State.Update(false, false, false, 0, 0);
	EXPECT_FLOAT_EQ(State.m_Presence, 0);
	EXPECT_FLOAT_EQ(State.m_Velocity, 0);
}
