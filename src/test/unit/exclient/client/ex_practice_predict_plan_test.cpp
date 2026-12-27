#include <game/client/components/exclient/practice_predict_plan.h>
#include <game/client/prediction/entities/door.h>
#include <game/client/prediction/entities/dragger.h>

#include <gtest/gtest.h>

// 预测循环的 tick 范围与发布节拍。主循环按本地时钟推进，
// 视觉循环负责快速输入外推；两条循环共用这里的判定。
TEST(ExPracticePredictPlan, MainLoopCatchesUpEveryMissingTick)
{
	const SPracticePredictTickPlan Plan = ExBuildPracticePredictTickPlan(100, 104, 0, true);

	EXPECT_EQ(Plan.m_FirstTick, 101);
	EXPECT_EQ(Plan.m_FinalTickSelf, 104);
	EXPECT_EQ(Plan.m_FinalTickOthers, 104);
	EXPECT_EQ(Plan.StepCount(), 4);
	EXPECT_FALSE(Plan.Empty());
}

TEST(ExPracticePredictPlan, MainLoopWithNoMissingTicksRunsNothing)
{
	const SPracticePredictTickPlan SameTick = ExBuildPracticePredictTickPlan(100, 100, 0, true);
	EXPECT_TRUE(SameTick.Empty());
	EXPECT_EQ(SameTick.StepCount(), 0);

	// 目标 tick 落后于分支世界时同样不跑：重复推进会把世界推到未来。
	const SPracticePredictTickPlan Behind = ExBuildPracticePredictTickPlan(104, 100, 0, true);
	EXPECT_TRUE(Behind.Empty());
	EXPECT_EQ(Behind.StepCount(), 0);
}

TEST(ExPracticePredictPlan, MainLoopPublishesFinalOnlyAtThePredictedTick)
{
	const SPracticePredictTickPlan Plan = ExBuildPracticePredictTickPlan(100, 104, 0, true);

	for(int Tick = Plan.m_FirstTick; Tick <= Plan.m_FinalTickSelf; Tick++)
	{
		const bool Final = Tick == 104;
		EXPECT_EQ(Plan.PublishesSelfFinal(Tick), Final) << "tick " << Tick;
		EXPECT_EQ(Plan.PublishesOthersFinal(Tick), Final) << "tick " << Tick;
	}
}

TEST(ExPracticePredictPlan, VisualLoopExtendsPastTheRealFinalTick)
{
	const SPracticePredictTickPlan Plan = ExBuildPracticePredictTickPlan(104, 104, 6, true);

	EXPECT_EQ(Plan.m_FirstTick, 105);
	EXPECT_EQ(Plan.m_FinalTickSelf, 110);
	EXPECT_EQ(Plan.m_FinalTickOthers, 110);
	EXPECT_EQ(Plan.StepCount(), 6);
	EXPECT_FALSE(Plan.PublishesSelfFinal(104));
	EXPECT_TRUE(Plan.PublishesSelfFinal(110));
}

TEST(ExPracticePredictPlan, VisualLoopKeepsOtherPlayersAtTheRealFinalTick)
{
	// 关闭快速输入作用于他人时，他人最终 tick 落在循环范围之外。
	// 主循环已经发布过他人核心，外推帧不能再写他人。
	const SPracticePredictTickPlan Plan = ExBuildPracticePredictTickPlan(104, 104, 6, false);

	EXPECT_EQ(Plan.m_FinalTickOthers, 104);
	EXPECT_FALSE(Plan.Covers(Plan.m_FinalTickOthers));
	for(int Tick = Plan.m_FirstTick; Tick <= Plan.m_FinalTickSelf; Tick++)
	{
		EXPECT_FALSE(Plan.PublishesOthersFinal(Tick)) << "tick " << Tick;
		EXPECT_EQ(Plan.PublishesSelfFinal(Tick), Tick == 110) << "tick " << Tick;
	}
}

TEST(ExPracticePredictPlan, CoversMatchesTheExecutedRange)
{
	const SPracticePredictTickPlan Plan = ExBuildPracticePredictTickPlan(104, 104, 6, true);
	EXPECT_FALSE(Plan.Covers(104));
	EXPECT_TRUE(Plan.Covers(105));
	EXPECT_TRUE(Plan.Covers(110));
	EXPECT_FALSE(Plan.Covers(111));

	const SPracticePredictTickPlan Empty = ExBuildPracticePredictTickPlan(104, 100, 0, true);
	EXPECT_FALSE(Empty.Covers(100));
	EXPECT_FALSE(Empty.Covers(105));
}

TEST(ExPracticePredictPlan, PublishActionsOnlyFireInsideThePlannedTicks)
{
	const SPracticePredictTickPlan Plan = ExBuildPracticePredictTickPlan(100, 104, 0, true);

	const SPracticePublishActions BeforeRange = ExResolvePracticePublishActions(Plan, 100);
	EXPECT_FALSE(BeforeRange.m_CopyPrevWorld);
	EXPECT_FALSE(BeforeRange.m_PublishPrevRole);
	EXPECT_FALSE(BeforeRange.m_PublishPrevOthers);
	EXPECT_FALSE(BeforeRange.m_PublishPredRole);
	EXPECT_FALSE(BeforeRange.m_PublishPredOthers);

	const SPracticePublishActions AfterRange = ExResolvePracticePublishActions(Plan, 105);
	EXPECT_FALSE(AfterRange.m_CopyPrevWorld);
	EXPECT_FALSE(AfterRange.m_PublishPredRole);
	EXPECT_FALSE(AfterRange.m_PublishPredOthers);
}

TEST(ExPracticePredictPlan, NewPredictedTickConsumesEachAdvancedTickOnce)
{
	int LastConsumedTick = 104;

	EXPECT_TRUE(ExPracticeConsumeNewPredictedTick(105, LastConsumedTick));
	EXPECT_EQ(LastConsumedTick, 105);
	// 同一 tick 在分身/本体两个槽位回放时不能重复触发音效。
	EXPECT_FALSE(ExPracticeConsumeNewPredictedTick(105, LastConsumedTick));
	EXPECT_EQ(LastConsumedTick, 105);

	EXPECT_TRUE(ExPracticeConsumeNewPredictedTick(106, LastConsumedTick));
	EXPECT_EQ(LastConsumedTick, 106);
}

TEST(ExPracticePredictPlan, NewPredictedTickStartsAtZeroAndRejectsRegression)
{
	// 进入对局后的首批预测 tick 从 0 开始，初始哨兵为 -1。
	int LastConsumedTick = -1;
	EXPECT_TRUE(ExPracticeConsumeNewPredictedTick(0, LastConsumedTick));
	EXPECT_EQ(LastConsumedTick, 0);
	EXPECT_FALSE(ExPracticeConsumeNewPredictedTick(0, LastConsumedTick));

	// 乱序或回退的 tick 不消费，也不改记录。
	EXPECT_FALSE(ExPracticeConsumeNewPredictedTick(-1, LastConsumedTick));
	EXPECT_EQ(LastConsumedTick, 0);
	EXPECT_TRUE(ExPracticeConsumeNewPredictedTick(1, LastConsumedTick));
	EXPECT_FALSE(ExPracticeConsumeNewPredictedTick(0, LastConsumedTick));
	EXPECT_EQ(LastConsumedTick, 1);
}

// 分支时钟只允许前进。切换 cl_dummy 后分身连接的预测 tick 仍是 0，
// 若直接对齐，下一帧会从 0 一路补算到当前时间。
TEST(ExPracticeClock, AdvancesWithoutNetworkTicksAndKeepsFraction)
{
	CPracticeClock Clock;
	const int64_t Start = 10 * time_freq();
	Clock.Start(4800, Start);
	EXPECT_FALSE(Clock.Advance(Start + time_freq() / 100, 50));
	EXPECT_EQ(Clock.Tick(), 4800);
	EXPECT_FLOAT_EQ(Clock.IntraTick(), 0.5f);

	EXPECT_TRUE(Clock.Advance(Start + time_freq() / 4, 50));
	EXPECT_EQ(Clock.Tick(), 4812);
	EXPECT_FLOAT_EQ(Clock.IntraTick(), 0.5f);
	EXPECT_FALSE(Clock.Advance(Start + time_freq() / 4, 50));
	EXPECT_TRUE(Clock.Advance(Start + time_freq(), 50));
	EXPECT_EQ(Clock.Tick(), 4850);
	EXPECT_FLOAT_EQ(Clock.IntraTick(), 0.0f);
}

TEST(ExPracticeClock, ReentryDropsPreviousTimeAndIgnoresOlderSamples)
{
	CPracticeClock Clock;
	Clock.Start(10000, 0);
	ASSERT_TRUE(Clock.Advance(time_freq() / 4, 50));
	Clock.Start(230, 5 * time_freq());
	EXPECT_FALSE(Clock.Advance(4 * time_freq(), 50));
	EXPECT_EQ(Clock.Tick(), 230);
	EXPECT_FLOAT_EQ(Clock.IntraTick(), 0.0f);
	EXPECT_TRUE(Clock.Advance(5 * time_freq() + time_freq() / 50, 50));
	EXPECT_EQ(Clock.Tick(), 231);
}

TEST(ExPracticeClock, LongLocalSuspensionDoesNotCreateSimulationBacklog)
{
	CPracticeClock Clock;
	Clock.Start(800, 0);
	EXPECT_FALSE(Clock.Advance(60 * time_freq(), 50));
	EXPECT_EQ(Clock.Tick(), 800);
	EXPECT_TRUE(Clock.Advance(60 * time_freq() + time_freq() / 50, 50));
	EXPECT_EQ(Clock.Tick(), 801);
}

TEST(ExPracticePredictPlan, ClockTargetKeepsBranchTickWhenPredTickUninitialized)
{
	EXPECT_EQ(ExPracticeClockTarget(0, 60000), 60000);
	EXPECT_EQ(ExPracticeClockTarget(60010, 60000), 60010);
	EXPECT_EQ(ExPracticeClockTarget(60000, 60000), 60000);
	EXPECT_EQ(ExPracticeClockTarget(-1, 0), 0);
}

// 两秒以内的缺口逐 tick 补算；更大缺口必须走平移，避免主线程被数万 tick 卡死。
TEST(ExPracticePredictPlan, CatchUpShiftOnlyForGapsBeyondTwoSeconds)
{
	EXPECT_FALSE(ExPracticeCatchUpNeedsShift(1, 50));
	EXPECT_FALSE(ExPracticeCatchUpNeedsShift(100, 50));
	EXPECT_TRUE(ExPracticeCatchUpNeedsShift(101, 50));
	EXPECT_TRUE(ExPracticeCatchUpNeedsShift(60000, 50));
}

TEST(ExPracticeMechanismRender, DoorEndpointUsesCollisionLengthAndFallsBackToSnapshot)
{
	const vec2 Pos(32.0f, 64.0f);
	const vec2 Direction(0.0f, 1.0f);
	const vec2 End = ExPracticeDoorRenderEnd(Pos, vec2(0.0f, 0.0f), Direction, 96);
	EXPECT_FLOAT_EQ(End.x, 32.0f);
	EXPECT_FLOAT_EQ(End.y, 160.0f);

	const vec2 SnapshotEnd(12.0f, 34.0f);
	const vec2 Fallback = ExPracticeDoorRenderEnd(Pos, SnapshotEnd, Direction, 0);
	EXPECT_FLOAT_EQ(Fallback.x, SnapshotEnd.x);
	EXPECT_FLOAT_EQ(Fallback.y, SnapshotEnd.y);

	// 关门折叠到 hub：端点回到门的固定端，而不是留下整条挡路激光。
	const vec2 Closed = ExPracticeDoorRenderEnd(Pos, SnapshotEnd, Direction, 96, false);
	EXPECT_FLOAT_EQ(Closed.x, Pos.x);
	EXPECT_FLOAT_EQ(Closed.y, Pos.y);
	const vec2 Open = ExPracticeDoorRenderEnd(Pos, SnapshotEnd, Direction, 96, true);
	EXPECT_FLOAT_EQ(Open.y, 160.0f);
}

TEST(ExPracticeMechanismRender, DraggerSubtypeMatchesServerSnapEncoding)
{
	EXPECT_EQ(ExPracticeDraggerSubtype(1.0f, false), 0);
	EXPECT_EQ(ExPracticeDraggerSubtype(1.0f, true), 1);
	EXPECT_EQ(ExPracticeDraggerSubtype(3.0f, false), 4);
	EXPECT_EQ(ExPracticeDraggerSubtype(3.0f, true), 5);
	// 越界强度按服务端 Snap 的 clamp 收口到三档。
	EXPECT_EQ(ExPracticeDraggerSubtype(0.0f, false), 0);
	EXPECT_EQ(ExPracticeDraggerSubtype(8.0f, false), 4);
}

TEST(ExPracticeMechanismRender, SwitchActiveRequiresKnownTeamAndOpenSwitch)
{
	EXPECT_TRUE(ExPracticeSwitchActive(false, 0, -1, 0, false));
	EXPECT_TRUE(ExPracticeSwitchActive(true, 0, -1, 0, false));
	EXPECT_FALSE(ExPracticeSwitchActive(true, 3, 2, 4, false));
	EXPECT_FALSE(ExPracticeSwitchActive(true, 3, -1, 4, true));
	// 快照里编号越界不参与 Inactive 判定，按开启处理，避免整只机关消失。
	EXPECT_TRUE(ExPracticeSwitchActive(true, 4, 2, 4, true));
	EXPECT_TRUE(ExPracticeSwitchActive(true, 3, 2, 4, true));
}

TEST(ExPracticeMechanismRender, SnapshotHubDedupeUsesTwoPixelTolerance)
{
	const vec2 Hub(100.0f, 100.0f);
	EXPECT_TRUE(ExPracticeLaserHubMatches(vec2(101.9f, 100.0f), Hub));
	EXPECT_FALSE(ExPracticeLaserHubMatches(vec2(102.0f, 100.0f), Hub));
	EXPECT_FALSE(ExPracticeLaserHubMatches(vec2(98.0f, 100.0f), Hub));
}
