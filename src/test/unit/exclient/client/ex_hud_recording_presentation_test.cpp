#include <game/client/components/hud_media_island_logic.h>

#include <gtest/gtest.h>

TEST(ExHudPracticeIslandText, TimerDropsCentisecondsAndKeepsCommands)
{
	const auto Text = ExHudPracticeIslandText(true, true, 18924, "Fast practice", "Available practice commands: ");
	EXPECT_STREQ(Text.m_aPrimary, "Fast practice · 03:09");
	EXPECT_STREQ(Text.m_aSecondary, "Available practice commands: /tc /invincible");
	EXPECT_EQ(Text.m_RowCount, 2);
}

TEST(ExHudPracticeIslandText, TimerDisabledKeepsTitleOnly)
{
	const auto Text = ExHudPracticeIslandText(true, false, 18924, "Fast practice", "Available practice commands: ");
	EXPECT_STREQ(Text.m_aPrimary, "Fast practice");
	EXPECT_STREQ(Text.m_aSecondary, "Available practice commands: /tc /invincible");
	EXPECT_EQ(Text.m_RowCount, 2);
}

TEST(ExHudPracticeIslandText, DisabledPracticeProducesNoRows)
{
	const auto Text = ExHudPracticeIslandText(false, true, 18924, "Fast practice", "Available practice commands: ");
	EXPECT_EQ(Text.m_RowCount, 0);
	EXPECT_STREQ(Text.m_aPrimary, "");
	EXPECT_STREQ(Text.m_aSecondary, "");
}

TEST(ExHudRecordingPresentation, OpenScoreboardKeepsClockInsteadOfReplacingItWithRecording)
{
	for(const bool Time : {false, true})
		for(const bool Frozen : {false, true})
		{
			SCOPED_TRACE(Time);
			SCOPED_TRACE(Frozen);
			const auto Open = ExHudRecordingPresentation(true, true, Time, Frozen);
			EXPECT_TRUE(Open.m_ShowRecordingText);
			// 录像详情并入信息栈，不再独占状态区：三者任一存在就保留状态区，
			// 本地时间因此不会在计分板展开时消失。
			EXPECT_TRUE(Open.m_ShowInfoStack);
			EXPECT_FLOAT_EQ(Open.RecordingTextAlpha(1.0f), 1.0f);
		}
}

TEST(ExHudRecordingPresentation, ClosedScoreboardHidesRecordingTextButKeepsClock)
{
	const auto ClosedWithClock = ExHudRecordingPresentation(true, false, true, false);
	EXPECT_TRUE(ClosedWithClock.m_ShowInfoStack);
	EXPECT_FALSE(ClosedWithClock.m_ShowRecordingText);
	EXPECT_FLOAT_EQ(ClosedWithClock.RecordingTextAlpha(1.0f), 0.0f);

	const auto ClosedBare = ExHudRecordingPresentation(true, false, false, false);
	EXPECT_FALSE(ClosedBare.m_ShowInfoStack);
	EXPECT_FALSE(ClosedBare.m_ShowRecordingText);
}

TEST(ExHudRecordingPresentation, RapidReopenCannotBorrowInfoTextAlpha)
{
	const auto Info = ExHudRecordingPresentation(false, true, true, false);
	EXPECT_TRUE(Info.m_ShowInfoStack);
	EXPECT_FLOAT_EQ(Info.RecordingTextAlpha(1.0f), 0.0f);
	for(const bool Expanded : {true, false, true, false})
	{
		SCOPED_TRACE(Expanded);
		const auto Frame = ExHudRecordingPresentation(true, Expanded, true, false);
		EXPECT_EQ(Frame.m_ShowRecordingText, Expanded);
		EXPECT_TRUE(Frame.m_ShowInfoStack);
		EXPECT_FLOAT_EQ(Frame.RecordingTextAlpha(0.8f), Expanded ? 0.8f : 0.0f);
	}
}

TEST(ExHudRecordingPresentation, StoppedRecordingRestoresInfoAndSuppressesOutgoingRecordingText)
{
	const auto Recording = ExHudRecordingPresentation(true, true, true, true);
	ASSERT_TRUE(Recording.m_ShowRecordingText);
	const auto Stopped = ExHudRecordingPresentation(false, true, true, true);
	EXPECT_TRUE(Stopped.m_ShowInfoStack);
	EXPECT_FALSE(Stopped.m_ShowRecordingText);
	EXPECT_FLOAT_EQ(Stopped.RecordingTextAlpha(1.0f), 0.0f);
}

TEST(ExHudInfoStackLines, TimeStaysPrimaryWhenRecordingJoins)
{
	const auto Lines = ExHudInfoStackLines("13:22", "", "Auto 00:20");
	ASSERT_NE(Lines.m_pPrimary, nullptr);
	EXPECT_STREQ(Lines.m_pPrimary, "13:22");
	EXPECT_TRUE(Lines.m_HasSecondary);
	EXPECT_STREQ(Lines.m_aSecondary, "Auto 00:20");
}

TEST(ExHudInfoStackLines, FrozenSummaryRanksAfterTimeAndBeforeRecording)
{
	const auto Both = ExHudInfoStackLines("13:22", "12/16", "Auto 00:20");
	EXPECT_STREQ(Both.m_pPrimary, "13:22");
	EXPECT_TRUE(Both.m_HasSecondary);
	EXPECT_STREQ(Both.m_aSecondary, "12/16 · Auto 00:20");

	const auto FrozenOnly = ExHudInfoStackLines("", "12/16", "Auto 00:20");
	EXPECT_STREQ(FrozenOnly.m_pPrimary, "12/16");
	EXPECT_TRUE(FrozenOnly.m_HasSecondary);
	EXPECT_STREQ(FrozenOnly.m_aSecondary, "Auto 00:20");
}

TEST(ExHudInfoStackLines, SingleEntryStaysOnOneLine)
{
	const auto RecordingOnly = ExHudInfoStackLines("", "", "Auto 00:20");
	EXPECT_STREQ(RecordingOnly.m_pPrimary, "Auto 00:20");
	EXPECT_FALSE(RecordingOnly.m_HasSecondary);

	const auto FrozenOnly = ExHudInfoStackLines("", "12/16", "");
	EXPECT_STREQ(FrozenOnly.m_pPrimary, "12/16");
	EXPECT_FALSE(FrozenOnly.m_HasSecondary);

	const auto Empty = ExHudInfoStackLines("", "", "");
	EXPECT_EQ(Empty.m_pPrimary, nullptr);
	EXPECT_FALSE(Empty.m_HasSecondary);
}
