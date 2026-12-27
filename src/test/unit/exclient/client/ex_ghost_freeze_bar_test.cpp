#include <game/client/components/exclient/ghost_freeze_bar.h>

#include <gtest/gtest.h>

#include <limits>
#include <vector>

namespace
{
	std::vector<unsigned char> FrozenMask(std::initializer_list<int> Values)
	{
		std::vector<unsigned char> vMask;
		for(const int Value : Values)
			vMask.push_back(Value != 0 ? 1 : 0);
		return vMask;
	}
}

// 连续冻结帧是同一个冻结段，播放头落在段内时进度单调递减到 0。
TEST(ExGhostFreezeBar, ConsecutiveFrozenFramesFormOneSpanWithCountdownProgress)
{
	std::vector<SGhostFreezeSpan> vSpans;
	ExCollectGhostFreezeSpans({10, 12, 14, 16, 20}, FrozenMask({0, 1, 1, 1, 0}), vSpans);

	ASSERT_EQ(vSpans.size(), 1u);
	EXPECT_EQ(vSpans[0].m_StartTick, 12);
	EXPECT_EQ(vSpans[0].m_EndTick, 16);

	EXPECT_FLOAT_EQ(ExGhostFreezeProgress(vSpans, 12), 1.0f);
	EXPECT_FLOAT_EQ(ExGhostFreezeProgress(vSpans, 14), 0.5f);
	EXPECT_FLOAT_EQ(ExGhostFreezeProgress(vSpans, 16), 0.0f);
}

// 冻结→解冻→再冻结是同一次回放里的两个独立区间，区间外不画条。
TEST(ExGhostFreezeBar, SeparateFreezeRunsProduceIndependentSpans)
{
	std::vector<SGhostFreezeSpan> vSpans;
	ExCollectGhostFreezeSpans({1, 2, 3, 4, 5, 6, 7}, FrozenMask({1, 1, 0, 0, 1, 1, 1}), vSpans);

	ASSERT_EQ(vSpans.size(), 2u);
	EXPECT_EQ(vSpans[0].m_StartTick, 1);
	EXPECT_EQ(vSpans[0].m_EndTick, 2);
	EXPECT_EQ(vSpans[1].m_StartTick, 5);
	EXPECT_EQ(vSpans[1].m_EndTick, 7);

	EXPECT_FLOAT_EQ(ExGhostFreezeProgress(vSpans, 3), -1.0f);
	EXPECT_FLOAT_EQ(ExGhostFreezeProgress(vSpans, 6), 0.5f);
}

// 单帧冻结没有可信时长：保留区间但不画条，避免画出一根满格假进度。
TEST(ExGhostFreezeBar, SingleFrameFreezeIsKeptButHasNoDrawableProgress)
{
	std::vector<SGhostFreezeSpan> vSpans;
	ExCollectGhostFreezeSpans({4, 5, 6}, FrozenMask({0, 1, 0}), vSpans);

	ASSERT_EQ(vSpans.size(), 1u);
	EXPECT_EQ(vSpans[0].m_StartTick, 5);
	EXPECT_EQ(vSpans[0].m_EndTick, 5);
	EXPECT_FLOAT_EQ(ExGhostFreezeProgress(vSpans, 5), -1.0f);
}

// 轨迹段之间 tick 不连续（录制断段）：区间按帧位置跨过空档，进度仍按 tick 计算。
TEST(ExGhostFreezeBar, SparseFrameTicksKeepTheRunAsOneSpan)
{
	std::vector<SGhostFreezeSpan> vSpans;
	ExCollectGhostFreezeSpans({100, 130, 160}, FrozenMask({1, 1, 1}), vSpans);

	ASSERT_EQ(vSpans.size(), 1u);
	EXPECT_EQ(vSpans[0].m_StartTick, 100);
	EXPECT_EQ(vSpans[0].m_EndTick, 160);
	EXPECT_FLOAT_EQ(ExGhostFreezeProgress(vSpans, 130), 0.5f);
}

TEST(ExGhostFreezeBar, EmptyPathProducesNoSpans)
{
	std::vector<SGhostFreezeSpan> vSpans;
	ExCollectGhostFreezeSpans({}, {}, vSpans);
	EXPECT_TRUE(vSpans.empty());
}

TEST(ExGhostFreezeBar, CountdownSpanningTheSignedTickRangeKeepsItsMidpoint)
{
	const std::vector<SGhostFreezeSpan> vSpans{{std::numeric_limits<int>::min(), std::numeric_limits<int>::max()}};
	EXPECT_FLOAT_EQ(ExGhostFreezeProgress(vSpans, 0), 0.5f);
	EXPECT_FLOAT_EQ(ExGhostFreezeProgress(vSpans, std::numeric_limits<int>::max()), 0.0f);
}

// 显式标记把“明确未冻结”和旧文件的“无标记”区分开：新文件里的真实忍者帧
// 不再被当成冻结，旧文件仍保留历史判定。
TEST(ExGhostFreezeBar, ExplicitMarkerSeparatesGenuineNinjaFromFreeze)
{
	const int NotFrozen = ExEncodeGhostFreezeMarker(0);
	const int Frozen = ExEncodeGhostFreezeMarker(37);

	EXPECT_EQ(ExDecodeGhostFreezeMarker(NotFrozen), 0);
	EXPECT_EQ(ExDecodeGhostFreezeMarker(Frozen), 37);
	EXPECT_EQ(ExDecodeGhostFreezeMarker(0), -1);
	EXPECT_EQ(ExDecodeGhostFreezeMarker(12345), -1);

	EXPECT_FALSE(ExGhostFrameFrozen(NotFrozen, true));
	EXPECT_TRUE(ExGhostFrameFrozen(Frozen, false));
	EXPECT_TRUE(ExGhostFrameFrozen(0, true));
	EXPECT_FALSE(ExGhostFrameFrozen(0, false));
}

// 剩余 tick 截到 16 位，防止超长冻结污染标记位。
TEST(ExGhostFreezeBar, MarkerClampsRemainingTicksTo16Bits)
{
	EXPECT_EQ(ExDecodeGhostFreezeMarker(ExEncodeGhostFreezeMarker(70000)), 0xFFFF);
	EXPECT_EQ(ExDecodeGhostFreezeMarker(ExEncodeGhostFreezeMarker(-5)), 0);
}

// 冻结结束 tick 的三种状态：深度冻结无结束时间、正常倒计时、已过期不算冻结。
TEST(ExGhostFreezeBar, FreezeEndConvertsToRemainingTicks)
{
	EXPECT_EQ(ExGhostFreezeTicksFromEnd(0, 100), 0);
	EXPECT_EQ(ExGhostFreezeTicksFromEnd(-1, 100), 1);
	EXPECT_EQ(ExGhostFreezeTicksFromEnd(137, 100), 37);
	EXPECT_EQ(ExGhostFreezeTicksFromEnd(100, 100), 0);
	EXPECT_EQ(ExGhostFreezeTicksFromEnd(90, 100), 0);
}
