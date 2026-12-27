// 请抬头享受阳光｜日子很好 我很我---------致咩子
#include <engine/graphics.h>
#include <engine/shared/config.h>

#include <game/client/components/hud_frozen_tee_state.h>
#include <game/client/components/hud_media_island_logic.h>
#include <game/client/components/tclient/pet.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace
{
	int StepCount(float Seconds, float FrameSeconds)
	{
		if(Seconds <= 0.0f)
			return 0;
		return static_cast<int>(Seconds / FrameSeconds + 0.999f);
	}
	float StepBlobSpring(SHudMediaIslandBlobSpring &Spring, bool TargetVisible, float Seconds, float FrameSeconds = 1.0f / 60.0f)
	{
		const float Period = ExHudMediaIslandBlobSpringWindowSeconds();
		const int Steps = StepCount(Seconds, FrameSeconds);
		for(int i = 0; i < Steps; ++i)
			ExHudMediaIslandBlobSpringAdvance(Spring, FrameSeconds, Period, TargetVisible);
		return ExHudMediaIslandBlobProgress(Spring);
	}
}

TEST(ExHudMediaIslandSatellite, SortsByTypeThenTriggerOrder)
{
	std::array<SHudMediaIslandCountdownInput, 6> aInputs = {{
		{EHudMediaIslandCountdownType::MUTE, 0, 10, 70, 60},
		{EHudMediaIslandCountdownType::SWITCH, 4, 30, 80, 50},
		{EHudMediaIslandCountdownType::SWAP, 1, 20, 50, 30},
		{EHudMediaIslandCountdownType::SWITCH, 2, 12, 62, 50},
		{EHudMediaIslandCountdownType::SWAP, 0, 5, 35, 30},
		{EHudMediaIslandCountdownType::SWITCH, 9, 30, 90, 60},
	}};

	ExHudSortMediaIslandCountdowns(aInputs.data(), aInputs.size());

	EXPECT_EQ(aInputs[0].m_Type, EHudMediaIslandCountdownType::SWAP);
	EXPECT_EQ(aInputs[0].m_Id, 0);
	EXPECT_EQ(aInputs[1].m_Type, EHudMediaIslandCountdownType::SWAP);
	EXPECT_EQ(aInputs[1].m_Id, 1);
	EXPECT_EQ(aInputs[2].m_Type, EHudMediaIslandCountdownType::SWITCH);
	EXPECT_EQ(aInputs[2].m_Id, 2);
	EXPECT_EQ(aInputs[3].m_Type, EHudMediaIslandCountdownType::SWITCH);
	EXPECT_EQ(aInputs[3].m_Id, 4);
	EXPECT_EQ(aInputs[4].m_Type, EHudMediaIslandCountdownType::SWITCH);
	EXPECT_EQ(aInputs[4].m_Id, 9);
	EXPECT_EQ(aInputs[5].m_Type, EHudMediaIslandCountdownType::MUTE);
}

TEST(ExHudMediaIslandSatellite, ProgressClampsAtLifecycleBounds)
{
	const SHudMediaIslandCountdownInput Input{EHudMediaIslandCountdownType::SWAP, 0, 100, 400, 300};

	EXPECT_FLOAT_EQ(ExHudMediaIslandCountdownProgress(Input, 50), 1.0f);
	EXPECT_FLOAT_EQ(ExHudMediaIslandCountdownProgress(Input, 250), 0.5f);
	EXPECT_FLOAT_EQ(ExHudMediaIslandCountdownProgress(Input, 450), 0.0f);
}

TEST(ExHudMediaIslandSatellite, MultipleItemsKeepThreePixelEdgeGap)
{
	EXPECT_FLOAT_EQ(ExHudMediaIslandSatelliteWidth(0, 16.0f, 3.0f), 0.0f);
	EXPECT_FLOAT_EQ(ExHudMediaIslandSatelliteWidth(1, 16.0f, 3.0f), 16.0f);
	EXPECT_FLOAT_EQ(ExHudMediaIslandSatelliteWidth(2, 16.0f, 3.0f), 35.0f);
	EXPECT_FLOAT_EQ(ExHudMediaIslandSatelliteWidth(3, 16.0f, 3.0f), 54.0f);
}

TEST(ExHudMediaIslandSatellite, KeepsLatestVisibleSwitchesAndSeparatesTeamIdentity)
{
	EXPECT_EQ(ExHudMediaIslandVisibleSuffixStart(5, 3), 2);
	EXPECT_EQ(ExHudMediaIslandVisibleSuffixStart(3, 3), 0);
	EXPECT_EQ(ExHudMediaIslandVisibleSuffixStart(2, 0), 2);
	EXPECT_NE(ExHudMediaIslandSwitchInstanceId(1, 7), ExHudMediaIslandSwitchInstanceId(2, 7));
	EXPECT_EQ(ExHudMediaIslandSwitchInstanceId(2, 7) & 0xff, 7);
}

TEST(ExHudSwitchCountdown, SelectsTheLatestThreeActiveTriggersAndKeepsTheirOwners)
{
	const std::array<SHudSwitchCountdownEntry, 5> aEntries = {{
		{1, 4, 11, 0, 10, 90, 50},
		{1, 7, 12, 1, 40, 100, 55},
		{2, 3, 11, 0, 30, 110, 50},
		{2, 9, 12, 1, 60, 45, 50},
		{1, 8, 11, 0, 50, 120, 50},
	}};
	std::array<SHudSwitchCountdownEntry, 3> aSelected{};

	const int Count = ExHudSelectLatestSwitchCountdowns(aEntries.data(), aEntries.size(), aSelected.data(), aSelected.size());

	ASSERT_EQ(Count, 3);
	EXPECT_EQ(aSelected[0].m_Number, 8);
	EXPECT_EQ(aSelected[0].m_ClientId, 11);
	EXPECT_EQ(aSelected[1].m_Number, 7);
	EXPECT_EQ(aSelected[1].m_ClientId, 12);
	EXPECT_EQ(aSelected[2].m_Number, 3);
	EXPECT_EQ(aSelected[2].m_ClientId, 11);
}

TEST(ExHudSwitchCountdown, FollowTargetsDefaultLeftAndStayOppositeThePet)
{
	const vec2 TeePosition(100.0f, 200.0f);
	EXPECT_EQ(ExHudSwitchCountdownFollowSide(TeePosition.x, false, 0.0f), -1);
	EXPECT_EQ(ExHudSwitchCountdownFollowSide(TeePosition.x, true, 60.0f), 1);
	EXPECT_EQ(ExHudSwitchCountdownFollowSide(TeePosition.x, true, 140.0f), -1);

	const vec2 NearestLeft = ExHudSwitchCountdownFollowTarget(TeePosition, -1, 0, 0.0f);
	const vec2 OlderLeft = ExHudSwitchCountdownFollowTarget(TeePosition, -1, 1, 0.0f);
	const vec2 NearestRight = ExHudSwitchCountdownFollowTarget(TeePosition, 1, 0, 0.0f);
	const vec2 OlderRight = ExHudSwitchCountdownFollowTarget(TeePosition, 1, 1, 0.0f);
	EXPECT_GT(NearestLeft.x, OlderLeft.x);
	EXPECT_LT(NearestRight.x, OlderRight.x);
	EXPECT_LT(NearestLeft.y, TeePosition.y);
	EXPECT_FLOAT_EQ(NearestLeft.y, OlderLeft.y);
}

TEST(ExHudSwitchCountdown, LocationModeKeepsLegacyValuesAndAllowsBothSurfaces)
{
	const int FollowTee = static_cast<int>(EExSwitchCountdownMode::FOLLOW_TEE);
	const int MediaIsland = static_cast<int>(EExSwitchCountdownMode::MEDIA_ISLAND);
	const int Both = static_cast<int>(EExSwitchCountdownMode::BOTH);

	EXPECT_TRUE(ExHudSwitchCountdownShowsFollowTee(FollowTee));
	EXPECT_FALSE(ExHudSwitchCountdownShowsMediaIsland(FollowTee));
	EXPECT_FALSE(ExHudSwitchCountdownShowsFollowTee(MediaIsland));
	EXPECT_TRUE(ExHudSwitchCountdownShowsMediaIsland(MediaIsland));
	EXPECT_TRUE(ExHudSwitchCountdownShowsFollowTee(Both));
	EXPECT_TRUE(ExHudSwitchCountdownShowsMediaIsland(Both));

	EXPECT_EQ(ExHudSwitchCountdownModeFromLocations(true, false, MediaIsland), FollowTee);
	EXPECT_EQ(ExHudSwitchCountdownModeFromLocations(false, true, FollowTee), MediaIsland);
	EXPECT_EQ(ExHudSwitchCountdownModeFromLocations(true, true, FollowTee), Both);
	EXPECT_EQ(ExHudSwitchCountdownModeFromLocations(false, false, FollowTee), FollowTee);
	EXPECT_EQ(ExHudSwitchCountdownModeFromLocations(false, false, MediaIsland), MediaIsland);
	EXPECT_EQ(ExHudSwitchCountdownModeFromLocations(false, false, Both), Both);
}

TEST(ExHudMediaIslandSatellite, LiquidProgressSnapsUnderReducedMotionAndResolvesOnTarget)
{
	SHudMediaIslandBlobSpring Spring;
	// motion level 0：直接落到目标位姿。
	ExHudMediaIslandBlobSetBinary(Spring, true);
	EXPECT_FLOAT_EQ(ExHudMediaIslandBlobPose(Spring).m_Travel, 1.0f);
	EXPECT_FLOAT_EQ(ExHudMediaIslandBlobProgress(Spring), 1.0f);
	ExHudMediaIslandBlobSetBinary(Spring, false);
	EXPECT_FLOAT_EQ(ExHudMediaIslandBlobPose(Spring).m_Travel, 0.0f);
	EXPECT_FLOAT_EQ(ExHudMediaIslandBlobProgress(Spring), 0.0f);

	// 退出与进入共用同一窗口，只是方向相反，且同样精确收敛到 0。
	SHudMediaIslandBlobSpring Exiting;
	StepBlobSpring(Exiting, true, ExHudMediaIslandBlobSpringWindowSeconds() * 2.5f);
	EXPECT_FLOAT_EQ(ExHudMediaIslandBlobPose(Exiting).m_Travel, 1.0f);
	StepBlobSpring(Exiting, false, ExHudMediaIslandBlobSpringWindowSeconds() * 2.5f);
	EXPECT_FLOAT_EQ(ExHudMediaIslandBlobPose(Exiting).m_Travel, 0.0f);
	EXPECT_FLOAT_EQ(ExHudMediaIslandBlobProgress(Exiting), 0.0f);
}

TEST(ExHudMediaIslandSatellite, AdvanceIsIdempotentWithinTheSameTick)
{
	SHudMediaIslandBlobSpring Spring;
	int64_t LastTick = 0;
	ExHudAdvanceMediaIslandLiquidProgress(Spring, LastTick, 100, true, true);
	const SHudMediaIslandBlobPose First = ExHudMediaIslandBlobPose(Spring);
	// 同一 tick 内再次调用不得重复推进（卫星在同帧会被采样两次）。
	ExHudAdvanceMediaIslandLiquidProgress(Spring, LastTick, 100, true, true);
	const SHudMediaIslandBlobPose Second = ExHudMediaIslandBlobPose(Spring);
	EXPECT_FLOAT_EQ(First.m_Travel, Second.m_Travel);
	EXPECT_EQ(LastTick, 100);
}

TEST(ExHudMediaIslandSatellite, FullSatelliteStripStillSelectsNearestIncomingSwapAndBreaksTiesByOrder)
{
	const std::vector<SSwapCountdownState> vSwaps{
		{"outgoing", 510, 1, true},
		{"later", 900, 2, false},
		{"first", 600, 3, false},
		{"second", 600, 4, false},
		{"ready", 500, 5, false}};
	std::array<SHudMediaIslandCountdownInput, 2> aInputs{};
	const auto Selection = ExHudMediaIslandCollectSwaps(vSwaps, 1, 2000, 0.5f, 50, aInputs);

	ASSERT_EQ(Selection.m_Count, 2);
	EXPECT_EQ(aInputs[0].m_Id, *ExSwapCountdownDisplayId(1, 1));
	EXPECT_TRUE(aInputs[0].m_SwapOutgoing);
	EXPECT_EQ(aInputs[1].m_Id, *ExSwapCountdownDisplayId(2, 1));
	EXPECT_EQ(Selection.m_IncomingIndex, 3);
}

TEST(ExHudMediaIslandSatellite, SwapStripSkipsInvalidAndExpiredRequestsAndShowsIncomingAtTenSeconds)
{
	std::array<SHudMediaIslandCountdownInput, 4> aInputs{};
	const std::vector<SSwapCountdownState> vSwaps{
		{"expired", 1000, 1, false},
		{"invalid", 2700, 0, false},
		{"future", 4100, 2, false},
		{"incoming", 3001, 3, false}};
	const auto Before = ExHudMediaIslandCollectSwaps(vSwaps, 0, 4000, 0.5f, 50, aInputs);
	EXPECT_EQ(Before.m_Count, 1);
	EXPECT_EQ(Before.m_IncomingIndex, -1);
	const auto AtBoundary = ExHudMediaIslandCollectSwaps(vSwaps, 0, 4000, 1.0f, 50, aInputs);
	EXPECT_EQ(AtBoundary.m_IncomingIndex, 3);
	EXPECT_EQ(ExHudMediaIslandCollectSwaps(vSwaps, 0, 4000, 0.0f, 0, aInputs).m_Count, 0);
	EXPECT_EQ(ExHudMediaIslandCollectSwaps({}, 0, 4000, 0.0f, 50, aInputs).m_IncomingIndex, -1);
}

TEST(ExHudMediaIslandSatellite, SwapCompletionKeepsIdentityAndDoesNotRestartProgressRing)
{
	constexpr int64_t StartTick = 100;
	constexpr int TickSpeed = 50;
	const SHudMediaIslandSwapLifecycle Countdown = ExHudMediaIslandSwapLifecycle(StartTick, StartTick + 30 * TickSpeed - 1, TickSpeed);
	const SHudMediaIslandSwapLifecycle Ready = ExHudMediaIslandSwapLifecycle(StartTick, StartTick + 30 * TickSpeed, TickSpeed);
	const SHudMediaIslandCountdownInput CountdownSwap = ExHudMediaIslandSwapCountdownInput(1, StartTick, Countdown, false);
	const SHudMediaIslandCountdownInput ReadySwap = ExHudMediaIslandSwapCountdownInput(1, StartTick, Ready, false);

	EXPECT_TRUE(Countdown.m_Visible);
	EXPECT_FALSE(Countdown.m_Completed);
	EXPECT_EQ(Countdown.m_SecondsLeft, 1);
	EXPECT_GT(CountdownSwap.m_Progress, 0.0f);
	EXPECT_TRUE(Ready.m_Visible);
	EXPECT_TRUE(Ready.m_Completed);
	EXPECT_FLOAT_EQ(ReadySwap.m_Progress, 0.0f);
	EXPECT_EQ(ReadySwap.m_Type, CountdownSwap.m_Type);
	EXPECT_EQ(ReadySwap.m_Id, CountdownSwap.m_Id);
	EXPECT_TRUE(ReadySwap.m_Completed);
}

TEST(ExHudMediaIslandSatellite, SwapReadyStateExpiresAtSixtySeconds)
{
	constexpr int64_t StartTick = 100;
	constexpr int TickSpeed = 50;
	const SHudMediaIslandSwapLifecycle LastReadyTick = ExHudMediaIslandSwapLifecycle(StartTick, StartTick + 60 * TickSpeed - 1, TickSpeed);
	const SHudMediaIslandSwapLifecycle Expired = ExHudMediaIslandSwapLifecycle(StartTick, StartTick + 60 * TickSpeed, TickSpeed);

	EXPECT_TRUE(LastReadyTick.m_Visible);
	EXPECT_TRUE(LastReadyTick.m_Completed);
	EXPECT_FALSE(Expired.m_Visible);
}

TEST(ExHudMediaIslandSatellite, SwapDirectionAndConnectionStayBoundToTheirInstance)
{
	const SHudMediaIslandSwapLifecycle Lifecycle = ExHudMediaIslandSwapLifecycle(100, 200, 50);
	const SHudMediaIslandCountdownInput Incoming = ExHudMediaIslandSwapCountdownInput(0, 100, Lifecycle, false);
	const SHudMediaIslandCountdownInput Outgoing = ExHudMediaIslandSwapCountdownInput(1, 100, Lifecycle, true);

	EXPECT_FALSE(Incoming.m_SwapOutgoing);
	EXPECT_TRUE(Outgoing.m_SwapOutgoing);
	EXPECT_TRUE(ExHudMediaIslandSwapVisibleForConnection(Incoming.m_Id, 0));
	EXPECT_FALSE(ExHudMediaIslandSwapVisibleForConnection(Incoming.m_Id, 1));
	EXPECT_TRUE(ExHudMediaIslandSwapVisibleForConnection(Outgoing.m_Id, 1));
	EXPECT_FALSE(ExHudMediaIslandSwapVisibleForConnection(Outgoing.m_Id, 0));
}

TEST(ExHudMediaIslandSatellite, SdfCircleUsesNegativeInsideAndPositiveOutside)
{
	EXPECT_LT(ExHudMediaIslandSdfCircle(vec2(0.0f, 0.0f), vec2(0.0f, 0.0f), 2.0f), 0.0f);
	EXPECT_NEAR(ExHudMediaIslandSdfCircle(vec2(2.0f, 0.0f), vec2(0.0f, 0.0f), 2.0f), 0.0f, 0.0001f);
	EXPECT_GT(ExHudMediaIslandSdfCircle(vec2(3.0f, 0.0f), vec2(0.0f, 0.0f), 2.0f), 0.0f);
}

TEST(ExHudMediaIslandSatellite, SdfSmoothUnionFallsBackToMinimumWhenBlendIsDisabled)
{
	EXPECT_FLOAT_EQ(ExHudMediaIslandSdfSmoothUnion(0.4f, -0.2f, 0.0f), -0.2f);
	EXPECT_LT(ExHudMediaIslandSdfSmoothUnion(0.4f, 0.4f, 1.0f), 0.4f);
}

TEST(ExHudMediaIslandSatellite, SdfRoundedRectKeepsMainIslandCornersRounded)
{
	const CUIRect MainIsland = {0.0f, 0.0f, 20.0f, 16.0f};

	EXPECT_LT(ExHudMediaIslandSdfRoundedRect(vec2(10.0f, 8.0f), MainIsland, 8.0f, IGraphics::CORNER_ALL), 0.0f);
	EXPECT_GT(ExHudMediaIslandSdfRoundedRect(vec2(0.0f, 0.0f), MainIsland, 8.0f, IGraphics::CORNER_ALL), 0.0f);
	EXPECT_NEAR(ExHudMediaIslandSdfRoundedRect(vec2(0.0f, 8.0f), MainIsland, 8.0f, IGraphics::CORNER_ALL), 0.0f, 0.0001f);
	EXPECT_NEAR(ExHudMediaIslandSdfRoundedRect(vec2(0.0f, 0.0f), MainIsland, 8.0f, IGraphics::CORNER_R), 0.0f, 0.0001f);
	EXPECT_GT(ExHudMediaIslandSdfRoundedRect(vec2(0.0f, 0.0f), MainIsland, 8.0f, IGraphics::CORNER_NONE, 8.0f), 0.0f);
}

TEST(ExHudMediaIslandSatellite, ParsesOwnSpamProtectionMuteOnly)
{
	int Seconds = 0;
	EXPECT_EQ(ExHudParseSpamProtectionMute("'Main' has been muted for 60 seconds (Spam protection)", "Main", "Dummy", Seconds), EHudMediaIslandMuteMessage::SPAM_BROADCAST);
	EXPECT_EQ(Seconds, 60);
	EXPECT_EQ(ExHudParseSpamProtectionMute("'Other' has been muted for 60 seconds (Spam protection)", "Main", "Dummy", Seconds), EHudMediaIslandMuteMessage::NONE);
	EXPECT_EQ(ExHudParseSpamProtectionMute("'Main' has been muted for 60 seconds (manual)", "Main", "Dummy", Seconds), EHudMediaIslandMuteMessage::NONE);
	EXPECT_EQ(ExHudParseSpamProtectionMute("'O'Brien' has been muted for 45 seconds (Spam protection)", "O'Brien", "Dummy", Seconds), EHudMediaIslandMuteMessage::SPAM_BROADCAST);
	EXPECT_EQ(Seconds, 45);
}

TEST(ExHudMediaIslandSatellite, ParsesActiveMuteRemainingMessageSeparately)
{
	int Seconds = 0;
	EXPECT_EQ(ExHudParseSpamProtectionMute("You are not permitted to talk for the next 17 seconds.", "Main", "Dummy", Seconds), EHudMediaIslandMuteMessage::REMAINING);
	EXPECT_EQ(Seconds, 17);
	EXPECT_EQ(ExHudParseSpamProtectionMute("This server has an initial chat delay, you will be able to talk in 17 seconds.", "Main", "Dummy", Seconds), EHudMediaIslandMuteMessage::NONE);
}

TEST(ExHudMediaIslandSatellite, ParsesChineseServerMuteMessages)
{
	int Seconds = 0;
	EXPECT_EQ(ExHudParseSpamProtectionMute("你在接下来的 17 秒内不能发言。", "Main", "Dummy", Seconds), EHudMediaIslandMuteMessage::REMAINING);
	EXPECT_EQ(Seconds, 17);

	EXPECT_EQ(ExHudParseSpamProtectionMute("'Main' 已被禁言 60 秒（Spam protection）", "Main", "Dummy", Seconds), EHudMediaIslandMuteMessage::SPAM_BROADCAST);
	EXPECT_EQ(Seconds, 60);
	EXPECT_EQ(ExHudParseSpamProtectionMute("'O'Brien' 已被禁言 45 秒（Spam protection）", "O'Brien", "Dummy", Seconds), EHudMediaIslandMuteMessage::SPAM_BROADCAST);
	EXPECT_EQ(Seconds, 45);

	// 分身名字同样要能命中。
	EXPECT_EQ(ExHudParseSpamProtectionMute("'Dummy' 已被禁言 30 秒（Spam protection）", "Main", "Dummy", Seconds), EHudMediaIslandMuteMessage::SPAM_BROADCAST);
	EXPECT_EQ(Seconds, 30);
}

TEST(ExHudMediaIslandSatellite, IgnoresChineseServerMuteMessagesForOtherCauses)
{
	int Seconds = 0;
	EXPECT_EQ(ExHudParseSpamProtectionMute("'Other' 已被禁言 60 秒（Spam protection）", "Main", "Dummy", Seconds), EHudMediaIslandMuteMessage::NONE);
	EXPECT_EQ(ExHudParseSpamProtectionMute("'Main' 已被禁言 60 秒（manual）", "Main", "Dummy", Seconds), EHudMediaIslandMuteMessage::NONE);
	// 无原因后缀的广播（服务端不带 pReason 时的分支）不视为刷屏禁言。
	EXPECT_EQ(ExHudParseSpamProtectionMute("'Main' 已被禁言 60 秒", "Main", "Dummy", Seconds), EHudMediaIslandMuteMessage::NONE);
	// 初始聊天延迟提示不算禁言，与英文侧一致。
	EXPECT_EQ(ExHudParseSpamProtectionMute("本服务器有初始聊天延迟，你将在 17 秒后可以发言。", "Main", "Dummy", Seconds), EHudMediaIslandMuteMessage::NONE);
	// 前缀命中但秒数缺失，必须返回 NONE 而不是落进刷屏禁言分支。
	EXPECT_EQ(ExHudParseSpamProtectionMute("你在接下来的 秒内不能发言。", "Main", "Dummy", Seconds), EHudMediaIslandMuteMessage::NONE);
	EXPECT_EQ(Seconds, 0);
}
