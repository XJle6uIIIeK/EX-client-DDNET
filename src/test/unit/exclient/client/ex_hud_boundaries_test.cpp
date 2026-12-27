#include <game/client/components/hud.h>
#include <game/client/components/hud_editor.h>
#include <game/client/components/hud_frozen_tee_state.h>
#include <game/client/components/infomessages.h>

#include <gtest/gtest.h>

#include <limits>
#include <memory>

TEST(ExHudMiniDebug, MissingLocalClientHidesDebugInfo)
{
	EXPECT_FALSE(ExHudMiniDebugTarget(false, -1, 0).has_value());
}

TEST(ExHudMiniDebug, PlayingUsesLocalClient)
{
	EXPECT_EQ(ExHudMiniDebugTarget(false, 0, SPEC_FREEVIEW), 0);
}

TEST(ExHudMiniDebug, FollowingUsesSpectatedClient)
{
	EXPECT_EQ(ExHudMiniDebugTarget(true, 0, MAX_CLIENTS - 1), MAX_CLIENTS - 1);
}

TEST(ExHudMiniDebug, FreeViewShowsCoordinatesWithoutAClient)
{
	EXPECT_EQ(ExHudMiniDebugTarget(true, -1, SPEC_FREEVIEW), SPEC_FREEVIEW);
}

TEST(ExHudMiniDebug, InvalidFollowTargetHidesDebugInfo)
{
	EXPECT_FALSE(ExHudMiniDebugTarget(true, 0, MAX_CLIENTS).has_value());
}

TEST(ExHudBoundaries, PersonalRecordRequiresAnIndexForTheLocalClient)
{
	EXPECT_FALSE(ExHudHasClientTarget(-1));
	EXPECT_FALSE(ExHudHasClientTarget(MAX_CLIENTS));
	EXPECT_TRUE(ExHudHasClientTarget(0));
}

TEST(ExHudBoundaries, SnapshotSpeedKeepsThePreviousSampleUntilTheNextTick)
{
	EXPECT_EQ(ExHudSnapshotSpeed(-4, 9, 0.75f), 4u);
	EXPECT_EQ(ExHudSnapshotSpeed(-4, 9, 1.0f), 9u);
}

TEST(ExHudBoundaries, SnapshotSpeedCanRepresentTheMagnitudeOfAnyVelocity)
{
	const int Lowest = std::numeric_limits<int>::min();
	const int Highest = std::numeric_limits<int>::max();
	EXPECT_EQ(ExHudSnapshotSpeed(Lowest, Highest, 0.0f), static_cast<uint32_t>(static_cast<int64_t>(Highest) + 1));
	EXPECT_EQ(ExHudSnapshotSpeed(Lowest, Highest, 1.0f), static_cast<uint32_t>(Highest));
}

TEST(ExHudBoundaries, NinjaProgressClipsExpiredAndFullBars)
{
	EXPECT_FLOAT_EQ(ExHudNinjaProgress(10, 20, 20), 0.0f);
	EXPECT_FLOAT_EQ(ExHudNinjaProgress(30, 20, 20), 0.5f);
	EXPECT_FLOAT_EQ(ExHudNinjaProgress(50, 20, 20), 1.0f);
	EXPECT_FLOAT_EQ(ExHudNinjaProgress(50, 20, 0), 0.0f);
}

TEST(ExHudBoundaries, NinjaProgressIncludesAnExpirationPastTheLastIntTick)
{
	const int Current = std::numeric_limits<int>::max();
	EXPECT_FLOAT_EQ(ExHudNinjaProgress(static_cast<int64_t>(Current) + 10, Current, 20), 0.5f);
}

TEST(ExHudBoundaries, RaceEffectHoldsForFourSecondsAndFadesForTwo)
{
	EXPECT_FLOAT_EQ(ExHudRaceEffectAlpha(250, 50, 50), 1.0f);
	EXPECT_FLOAT_EQ(ExHudRaceEffectAlpha(300, 50, 50), 0.5f);
	EXPECT_FLOAT_EQ(ExHudRaceEffectAlpha(350, 50, 50), 0.0f);
}

TEST(ExHudBoundaries, RaceEffectStillFadesCloseToTheLastIntTick)
{
	const int Current = std::numeric_limits<int>::max();
	EXPECT_FLOAT_EQ(ExHudRaceEffectAlpha(Current, Current - 250, 50), 0.5f);
}

TEST(ExHudBoundaries, ScoreHudRecreatesUnchangedTextAfterAtlasInvalidation)
{
	auto pRevision = std::make_shared<uint64_t>(1);
	STextContainerIndex Index;
	Index.m_Index = 0;
	Index.m_UseCount->BindGlyphAtlas(pRevision);

	EXPECT_FALSE(SScoreInfo::NeedsTextContainer(Index, "42"));
	++*pRevision;
	EXPECT_TRUE(SScoreInfo::NeedsTextContainer(Index, "42"));
}

TEST(ExHudBoundaries, ScoreHudSkipsRecreationForEmptyText)
{
	const STextContainerIndex Index;
	EXPECT_FALSE(SScoreInfo::NeedsTextContainer(Index, ""));
}

TEST(ExHudInfoMessages, ShiftTheWholeFeedBelowTheRenderedTeeList)
{
	const CUIRect Feed{2840.0f, 30.0f, 350.0f, 138.0f};
	for(const CUIRect &List : {CUIRect{313.0f, 0.0f, 216.0f, 15.0f}, CUIRect{370.0f, 16.0f, 150.0f, 54.0f}})
	{
		const vec2 Offset = ExInfoMessages::AvoidFrozenTees(Feed, List);
		EXPECT_FLOAT_EQ(Offset.x, 0.0f);
		EXPECT_GT(Feed.y + Offset.y, (List.y + List.h) * 6.0f);
		EXPECT_LE(Feed.y + Offset.y + Feed.h, 1800.0f);
	}
}

TEST(ExHudInfoMessages, ClearedOrMovedTeeListReleasesTheOriginalPosition)
{
	const CUIRect Feed{2840.0f, 30.0f, 350.0f, 92.0f};
	for(const CUIRect &List : {CUIRect{}, CUIRect{25.0f, 0.0f, 200.0f, 30.0f}, CUIRect{420.0f, 70.0f, 100.0f, 30.0f}})
	{
		const vec2 Offset = ExInfoMessages::AvoidFrozenTees(Feed, List);
		EXPECT_FLOAT_EQ(Offset.x, 0.0f);
		EXPECT_FLOAT_EQ(Offset.y, 0.0f);
	}
}

TEST(ExHudInfoMessages, ExistingMonitoringAndPacketLossSpaceIsNotAddedTwice)
{
	const CUIRect Feed{2840.0f, 230.0f, 350.0f, 46.0f};
	EXPECT_FLOAT_EQ(ExInfoMessages::AvoidFrozenTees(Feed, {390.0f, 0.0f, 140.0f, 18.0f}).y, 0.0f);
	const vec2 Offset = ExInfoMessages::AvoidFrozenTees(Feed, {390.0f, 0.0f, 140.0f, 48.0f});
	EXPECT_GT(Feed.y + Offset.y, 288.0f);
	EXPECT_LT(Feed.y + Offset.y, 340.0f);
}

TEST(ExHudInfoMessages, OnlyLongerMessagesReachAListNearTheCenter)
{
	const CUIRect List{320.0f, 0.0f, 90.0f, 18.0f};
	EXPECT_FLOAT_EQ(ExInfoMessages::AvoidFrozenTees({2890.0f, 30.0f, 300.0f, 46.0f}, List).y, 0.0f);
	EXPECT_GT(ExInfoMessages::AvoidFrozenTees({2390.0f, 30.0f, 800.0f, 46.0f}, List).y, 0.0f);
}

TEST(ExHudInfoMessages, TallListLeavesTheFeedVisibleOnItsLeft)
{
	const CUIRect Feed{2800.0f, 30.0f, 390.0f, 230.0f};
	const CUIRect List{300.0f, 0.0f, 220.0f, 270.0f};
	const vec2 Offset = ExInfoMessages::AvoidFrozenTees(Feed, List);
	EXPECT_FLOAT_EQ(Offset.y, 0.0f);
	EXPECT_GE(Feed.x + Offset.x, 0.0f);
	EXPECT_LT(Feed.x + Feed.w + Offset.x, List.x * 6.0f);
}

TEST(ExHudInfoMessages, FullWidthListLeavesSpaceForAllMessagesAtEitherEdge)
{
	for(const float StartY : {30.0f, 130.0f, 330.0f})
	{
		SCOPED_TRACE(StartY);
		const CUIRect Feed{2800.0f, StartY, 390.0f, 230.0f};
		for(const int StoredY : {0, 800, 1600, 3200, 10000})
		{
			SCOPED_TRACE(StoredY);
			const ExHudEditor::SElementState State{true, 10000, StoredY, 380};
			auto Layout = ExHudFrozenTeeLayout(533.0f, 300.0f, 64, 15.0f, 6, false, 0.0f, State.Scale());
			Layout.LimitHeight(ExInfoMessages::MaxFrozenHudHeight(State.AnchorY(300.0f), StartY) / State.Scale());
			ASSERT_GT(Layout.Capacity(), 0);
			const float Width = Layout.m_Rect.w * State.Scale();
			const float Height = Layout.m_Rect.h * State.Scale();
			const float Y = ExHudEditor::RestoreAxisAnchor(StoredY / (float)ExHudEditor::POSITION_SCALE, Height, 0.0f, 300.0f, 0.0f);
			const CUIRect List{533.0f - Width, Y, Width, Height};
			const vec2 Offset = ExInfoMessages::AvoidFrozenTees(Feed, List);
			const float Top = Feed.y + Offset.y;
			EXPECT_GE(Top, StartY);
			EXPECT_LE(Top + Feed.h, 1800.0f);
			EXPECT_TRUE(Top >= (List.y + List.h) * 6.0f || Top + Feed.h <= List.y * 6.0f);
		}
	}
}
