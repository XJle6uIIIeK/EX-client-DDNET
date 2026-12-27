#include <game/client/components/exclient/replay_session.h>

#include <gtest/gtest.h>

using namespace exclient::replay;

TEST(ExReplaySession, NoSessionIsReportedInactive)
{
	const SReplaySessionStatus Status = ExResolveReplaySessionStatus({});
	EXPECT_EQ(Status.m_Kind, EReplaySessionKind::NONE);
	EXPECT_FALSE(Status.m_Active);
	EXPECT_FALSE(Status.m_Playing);
	EXPECT_EQ(Status.m_Tick, 0);
	EXPECT_EQ(Status.m_EndTick, 0);
	EXPECT_FLOAT_EQ(Status.m_Speed, 1.0f);
}

TEST(ExReplaySession, ManualGhostPlaybackForwardsPlayheadState)
{
	SReplaySessionInputs Inputs;
	Inputs.m_ManualActive = true;
	Inputs.m_ManualPlaying = true;
	Inputs.m_ManualTick = 120;
	Inputs.m_ManualEndTick = 900;
	Inputs.m_ManualSpeed = 0.5f;
	const SReplaySessionStatus Status = ExResolveReplaySessionStatus(Inputs);
	EXPECT_EQ(Status.m_Kind, EReplaySessionKind::GHOST_MANUAL);
	EXPECT_TRUE(Status.m_Active);
	EXPECT_TRUE(Status.m_Playing);
	EXPECT_EQ(Status.m_Tick, 120);
	EXPECT_EQ(Status.m_EndTick, 900);
	EXPECT_FLOAT_EQ(Status.m_Speed, 0.5f);
}

TEST(ExReplaySession, ViewModeTakesPrecedenceOverManualPlayback)
{
	SReplaySessionInputs Inputs;
	Inputs.m_ViewModeActive = true;
	Inputs.m_ManualActive = true;
	Inputs.m_ManualPlaying = true;
	Inputs.m_ManualTick = 30;
	Inputs.m_ManualEndTick = 600;
	const SReplaySessionStatus Status = ExResolveReplaySessionStatus(Inputs);
	EXPECT_EQ(Status.m_Kind, EReplaySessionKind::VIEW_MODE);
	EXPECT_TRUE(Status.m_Active);
	EXPECT_EQ(Status.m_Tick, 30);
	EXPECT_EQ(Status.m_EndTick, 600);
}

TEST(ExReplaySession, ViewModeWithoutPlaybackIsActiveButPaused)
{
	SReplaySessionInputs Inputs;
	Inputs.m_ViewModeActive = true;
	Inputs.m_ManualActive = false;
	const SReplaySessionStatus Status = ExResolveReplaySessionStatus(Inputs);
	EXPECT_EQ(Status.m_Kind, EReplaySessionKind::VIEW_MODE);
	EXPECT_TRUE(Status.m_Active);
	EXPECT_FALSE(Status.m_Playing);
}

TEST(ExReplaySession, PausedManualPlaybackIsStillAnActiveSession)
{
	SReplaySessionInputs Inputs;
	Inputs.m_ManualActive = true;
	Inputs.m_ManualPlaying = false;
	const SReplaySessionStatus Status = ExResolveReplaySessionStatus(Inputs);
	EXPECT_EQ(Status.m_Kind, EReplaySessionKind::GHOST_MANUAL);
	EXPECT_TRUE(Status.m_Active);
	EXPECT_FALSE(Status.m_Playing);
}
