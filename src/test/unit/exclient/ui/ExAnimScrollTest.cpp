// ExAnim 行为测试：scroll。
// 请抬头享受阳光｜日子很好 我很我---------致咩子
#include <engine/shared/config.h>

#include <game/client/ExUi/ExAnim.h>
#include <game/client/ExUi/ExAnimCurves.h>
#include <game/client/ExUi/ExAnimResolve.h>
#include <game/client/ExUi/ExDropdown.h>
#include <game/client/ExUi/ExScroll.h>
#include <game/client/ExUi/ExTree.h>
#include <game/client/ExUi/SettingsCardGeometry.h>
#include <game/client/ExUi/SettingsPageLayout.h>
#include <game/client/ExUi/UiContext.h>
#include <game/client/ExUi/UiFormLogic.h>
#include <game/client/ExUi/UiForms.h>
#include <game/client/ExUi/UiMotion.h>
#include <game/client/ExUi/UiOverlays.h>
#include <game/client/ExUi/UiTheme.h>
#include <game/client/ExUi/UiTokens.h>
#include <game/client/components/exclient/scoreboard_scroll.h>
#include <game/client/components/scoreboard.h>
#include <game/client/ui_listbox.h>
#include <game/client/ui_rect.h>
#include <game/client/ui_scrollregion.h>

#include <gtest/gtest.h>
#include <test/test.h>

#include <array>
#include <cmath>

namespace
{
	// 测试环境的 g_Config 是零初始化：动效等级 0 等于关掉滚动动画。需要真实
	// 动画轨迹的用例用它临时切到生产默认档位，析构时还原（断言失败提前退出也不漏还原）。
	struct SMotionLevelScope
	{
		int m_Previous;
		explicit SMotionLevelScope(int Level) :
			m_Previous(g_Config.m_ExUiMotionLevel) { g_Config.m_ExUiMotionLevel = Level; }
		~SMotionLevelScope() { g_Config.m_ExUiMotionLevel = m_Previous; }
	};

	// 滚动手感同理：零初始化是 ORIGINAL（每档重置初速），而「换向不打断速度」是
	// SMOOTH 档的语义，用例必须显式选档，不能靠执行顺序留下来的全局状态。
	struct SScrollFeelScope
	{
		int m_Previous;
		explicit SScrollFeelScope(int Feel) :
			m_Previous(g_Config.m_ExUiScrollFeel) { g_Config.m_ExUiScrollFeel = Feel; }
		~SScrollFeelScope() { g_Config.m_ExUiScrollFeel = m_Previous; }
	};

	struct SScrollStepScope
	{
		int m_Previous;
		explicit SScrollStepScope(int Step) :
			m_Previous(g_Config.m_ExUiScrollStep) { g_Config.m_ExUiScrollStep = Step; }
		~SScrollStepScope() { g_Config.m_ExUiScrollStep = m_Previous; }
	};
}

TEST(UiV2ScrollPhysics, WheelImpulseDecaysAndClampsToRange)
{
	SExScrollMetrics Metrics;
	Metrics.m_ViewportSize = 100.0f;
	Metrics.m_ContentSize = 500.0f;

	SExScrollConfig Config;
	Config.m_WheelScale = 1.0f;
	Config.m_NativeWheelStep = false;
	Config.m_MaxOverscroll = 72.0f;

	CExScrollState State;
	State.AddWheelImpulse(-120.0f, Metrics, Config);
	EXPECT_GT(State.Offset(), 0.0f);
	EXPECT_GT(State.Velocity(), 0.0f);

	const float InitialOffset = State.Offset();
	State.Advance(0.2f, Metrics, Config);
	EXPECT_GT(State.Offset(), InitialOffset);
	EXPECT_LT(State.Offset(), Metrics.MaxOffset());
	EXPECT_GT(State.Velocity(), 0.0f);

	for(int i = 0; i < 240; ++i)
		State.Advance(1.0f / 60.0f, Metrics, Config);
	EXPECT_GE(State.Offset(), 0.0f);
	EXPECT_LE(State.Offset(), Metrics.MaxOffset());
	EXPECT_NEAR(State.Velocity(), 0.0f, 0.5f);
}
TEST(UiV2ScrollPhysics, NativeWheelStepMatchesDdnetScrollUnit)
{
	SExScrollMetrics Metrics;
	Metrics.m_ViewportSize = 100.0f;
	Metrics.m_ContentSize = 500.0f;
	SExScrollConfig Config;
	Config.m_WheelScale = 10.0f;
	Config.m_NativeWheelStep = true;
	Config.m_NativeWheelAnimationTime = 0.5f;

	CExScrollState State;
	State.AddWheelImpulse(-120.0f, Metrics, Config);

	EXPECT_NEAR(State.Offset(), 0.0f, 0.01f);
	EXPECT_NEAR(State.Velocity(), 60.0f, 0.01f);

	State.Advance(1.0f / 60.0f, Metrics, Config);
	EXPECT_GT(State.Offset(), 0.0f);
	EXPECT_LT(State.Offset(), 10.0f);
	EXPECT_GT(State.Velocity(), 0.0f);
	EXPECT_LT(State.Velocity(), 60.0f);

	for(int i = 0; i < 40; ++i)
		State.Advance(1.0f / 60.0f, Metrics, Config);
	EXPECT_NEAR(State.Offset(), 10.0f, 0.01f);
	EXPECT_NEAR(State.Velocity(), 0.0f, 0.01f);

	State.AddWheelImpulse(-120.0f, Metrics, Config);
	for(int i = 0; i < 40; ++i)
		State.Advance(1.0f / 60.0f, Metrics, Config);
	EXPECT_NEAR(State.Offset(), 20.0f, 0.01f);
	EXPECT_NEAR(State.Velocity(), 0.0f, 0.01f);
}
TEST(UiV2ScrollPhysics, RepeatedAndReversedWheelEventsPreservePositionAndVelocity)
{
	const SExScrollMetrics Metrics{100.0f, 500.0f};
	// g_Config 在测试里是零初始化，动效等级 0 等于关掉滚动动画（滚轮一档直接落位、
	// 速度为 0）。这条测的是「动画途中换向不打断速度」，必须显式用生产默认档位，
	// 并且手感要选 SMOOTH——只有 SMOOTH 会继承当前速度，ORIGINAL 每档重置初速。
	const SMotionLevelScope MotionLevel(2);
	const SScrollFeelScope ScrollFeel(static_cast<int>(EExScrollFeel::SMOOTH));
	const SExScrollConfig Config = ExNativeWheelScrollConfig(1.0f, 0.5f);
	CExScrollState State;
	State.SetOffset(100.0f, Metrics, Config);
	State.AddWheelImpulse(-120.0f, Metrics, Config);
	State.Advance(0.125f, Metrics, Config);
	for(const float WheelDelta : {-120.0f, 240.0f})
	{
		const float Before = State.Offset();
		const float Velocity = State.Velocity();
		ASSERT_GT(Velocity, 0.0f);
		State.AddWheelImpulse(WheelDelta, Metrics, Config);
		EXPECT_FLOAT_EQ(State.Offset(), Before);
		EXPECT_FLOAT_EQ(State.Velocity(), Velocity);
		State.Advance(0.0001f, Metrics, Config);
		EXPECT_NEAR((State.Offset() - Before) / 0.0001f, Velocity, 0.5f);
	}
	State.Advance(0.5f, Metrics, Config);
	EXPECT_FLOAT_EQ(State.Offset(), 100.0f);
	EXPECT_FLOAT_EQ(State.Velocity(), 0.0f);
	EXPECT_FALSE(State.Animating());
}

TEST(UiV2ScrollPhysics, RetargetedWheelTrajectoryDoesNotDependOnFramePartition)
{
	const SExScrollMetrics Metrics{100.0f, 500.0f};
	const SExScrollConfig Config = ExNativeWheelScrollConfig(1.0f, 0.5f);
	const auto Sample = [&](int RefreshRate) {
		CExScrollState State;
		State.SetOffset(100.0f, Metrics, Config);
		const auto AdvanceSpan = [&](float Seconds) {
			const int Frames = std::max(1, static_cast<int>(std::ceil(Seconds * RefreshRate)));
			for(int Frame = 0; Frame < Frames; ++Frame)
				State.Advance(Seconds / Frames, Metrics, Config);
		};
		State.AddWheelImpulse(-120.0f, Metrics, Config);
		AdvanceSpan(0.125f);
		State.AddWheelImpulse(-120.0f, Metrics, Config);
		AdvanceSpan(0.125f);
		State.AddWheelImpulse(240.0f, Metrics, Config);
		AdvanceSpan(0.15f);
		return std::array<float, 2>{State.Offset(), State.Velocity()};
	};
	const auto Expected = Sample(1);
	for(const int RefreshRate : {60, 144, 240, 360})
	{
		SCOPED_TRACE(RefreshRate);
		const auto Actual = Sample(RefreshRate);
		EXPECT_NEAR(Actual[0], Expected[0], 0.001f);
		EXPECT_NEAR(Actual[1], Expected[1], 0.01f);
	}
}

TEST(UiV2ScrollPhysics, WheelBoundsInstantModeAndDirectDragStopMomentum)
{
	const SExScrollMetrics Metrics{100.0f, 500.0f};
	SExScrollConfig Config = ExNativeWheelScrollConfig(1.0f, 0.5f);
	CExScrollState State;
	State.SetOffset(395.0f, Metrics, Config);
	State.AddWheelImpulse(-120.0f, Metrics, Config);
	State.Advance(0.1f, Metrics, Config);
	State.AddWheelImpulse(-1200.0f, Metrics, Config);
	for(int Frame = 0; Frame < 180; ++Frame)
	{
		State.Advance(1.0f / 360.0f, Metrics, Config);
		EXPECT_GE(State.Offset(), 0.0f);
		EXPECT_LE(State.Offset(), Metrics.MaxOffset());
		if(State.Offset() == Metrics.MaxOffset())
			EXPECT_FLOAT_EQ(State.Velocity(), 0.0f);
	}
	State.Advance(1.0f, Metrics, Config);
	EXPECT_FLOAT_EQ(State.Offset(), 400.0f);
	EXPECT_FLOAT_EQ(State.Velocity(), 0.0f);
	State.AddWheelImpulse(120.0f, Metrics, Config);
	State.Advance(0.1f, Metrics, Config);
	State.SetOffset(150.0f, Metrics, Config);
	State.Advance(0.1f, Metrics, Config);
	EXPECT_FLOAT_EQ(State.Offset(), 150.0f);
	EXPECT_FLOAT_EQ(State.Velocity(), 0.0f);
	EXPECT_FALSE(State.Animating());
	State.AddWheelImpulse(-120.0f, Metrics, Config);
	State.Advance(0.1f, Metrics, Config);
	Config.m_NativeWheelAnimationTime = 0.0f;
	State.AddWheelImpulse(-120.0f, Metrics, Config);
	EXPECT_FLOAT_EQ(State.Offset(), 170.0f);
	EXPECT_FLOAT_EQ(State.Velocity(), 0.0f);
	EXPECT_FALSE(State.Animating());
}

TEST(UiV2ScrollPhysics, NativeWheelStepPreservesWheelMagnitude)
{
	SExScrollMetrics Metrics;
	Metrics.m_ViewportSize = 100.0f;
	Metrics.m_ContentSize = 500.0f;
	const SExScrollConfig Config = ExNativeWheelScrollConfig(1.0f, 0.0f);

	CExScrollState State;
	State.AddWheelImpulse(-360.0f, Metrics, Config);
	EXPECT_NEAR(State.Offset(), 30.0f, 0.01f);

	State.AddWheelImpulse(240.0f, Metrics, Config);
	EXPECT_NEAR(State.Offset(), 10.0f, 0.01f);
}
TEST(UiV2WheelOwnership, AltMagnitudeReachesNativeScrollStateOnce)
{
	CScrollWheelOwnership Router;
	ASSERT_TRUE(Router.BeginFrame(41, -120.0f, true));
	CExScrollState State;
	Router.Register(&State, EUiWheelOwnerPriority::PAGE, true);
	float Delta = 0.0f;
	ASSERT_TRUE(Router.TryConsume(&State, &Delta));
	SExScrollMetrics Metrics;
	Metrics.m_ViewportSize = 100.0f;
	Metrics.m_ContentSize = 500.0f;
	State.AddWheelImpulse(Delta, Metrics, ExNativeWheelScrollConfig(1.0f, 0.0f));
	EXPECT_NEAR(State.Offset(), 30.0f, 0.01f);
	EXPECT_FALSE(Router.TryConsume(&State, &Delta));
}
TEST(UiV2ScrollPhysics, NativeWheelAnimationMatchesScrollRegionEaseOut)
{
	SExScrollMetrics Metrics;
	Metrics.m_ViewportSize = 100.0f;
	Metrics.m_ContentSize = 500.0f;
	SExScrollConfig Config;
	Config.m_WheelScale = 10.0f;
	Config.m_NativeWheelStep = true;
	Config.m_NativeWheelAnimationTime = 0.5f;

	CExScrollState State;
	State.AddWheelImpulse(-120.0f, Metrics, Config);
	State.Advance(0.125f, Metrics, Config);
	EXPECT_NEAR(State.Offset(), 5.78125f, 0.001f);

	State.Advance(0.125f, Metrics, Config);
	EXPECT_NEAR(State.Offset(), 8.75f, 0.001f);

	State.Advance(0.25f, Metrics, Config);
	EXPECT_NEAR(State.Offset(), 10.0f, 0.001f);

	State.AddWheelImpulse(-120.0f, Metrics, Config);
	State.Advance(0.25f, Metrics, Config);
	EXPECT_NEAR(State.Offset(), 18.75f, 0.001f);
}
TEST(UiV2ScrollPhysics, NativeWheelAnimationPausesWhileModifierIsPressed)
{
	SExScrollMetrics Metrics;
	Metrics.m_ViewportSize = 100.0f;
	Metrics.m_ContentSize = 500.0f;
	SExScrollConfig Config;
	Config.m_WheelScale = 10.0f;
	Config.m_NativeWheelStep = true;
	Config.m_NativeWheelAnimationTime = 0.5f;

	CExScrollState State;
	State.AddWheelImpulse(-120.0f, Metrics, Config);
	State.Advance(0.125f, Metrics, Config);
	const float OffsetBeforeModifier = State.Offset();

	State.Advance(0.25f, Metrics, Config, true);
	EXPECT_NEAR(State.Offset(), OffsetBeforeModifier, 0.001f);

	State.Advance(0.125f, Metrics, Config);
	State.Advance(0.25f, Metrics, Config);
	EXPECT_NEAR(State.Offset(), 10.0f, 0.001f);
}
TEST(UiV2ScrollPhysics, NativeWheelAnimationConsumesLargeFrameDeltaLikeScrollRegion)
{
	SExScrollMetrics Metrics;
	Metrics.m_ViewportSize = 100.0f;
	Metrics.m_ContentSize = 500.0f;
	SExScrollConfig Config;
	Config.m_WheelScale = 10.0f;
	Config.m_NativeWheelStep = true;
	Config.m_NativeWheelAnimationTime = 0.5f;

	CExScrollState State;
	State.AddWheelImpulse(-120.0f, Metrics, Config);
	State.Advance(0.5f, Metrics, Config);

	EXPECT_NEAR(State.Offset(), 10.0f, 0.001f);
	EXPECT_NEAR(State.Velocity(), 0.0f, 0.01f);
}
TEST(UiV2ScrollContainer, ModifierDoesNotGloballySuppressWheelAndAltAcceleratesIt)
{
	CExScrollState State;
	CExScrollContainer Container;
	CUIRect View;
	View.x = 10.0f;
	View.y = 20.0f;
	View.w = 200.0f;
	View.h = 100.0f;

	SExScrollContainerInput Input;
	Input.m_Hovered = true;
	Input.m_ModifierPressed = true;
	Input.m_WheelDelta = -120.0f;
	const SExScrollContainerFrame ModifierFrame = Container.Update(State, View, 300.0f, 1.0f / 60.0f, Input);
	EXPECT_NEAR(ModifierFrame.m_Offset, 10.0f, 0.001f);

	Input.m_ModifierPressed = false;
	Input.m_AltPressed = true;
	const SExScrollContainerFrame WheelFrame = Container.Update(State, View, 300.0f, 0.5f, Input);
	EXPECT_NEAR(WheelFrame.m_Offset, 40.0f, 0.001f);

	Input.m_WheelDelta = 0.0f;
	const SExScrollContainerFrame DoneFrame = Container.Update(State, View, 300.0f, 0.5f, Input);
	EXPECT_NEAR(DoneFrame.m_Offset, 40.0f, 0.001f);
}
TEST(UiV2ScrollOwnership, PopupConsumesWheelWithoutLeakingToUnderlyingRegion)
{
	EXPECT_FALSE(ExScrollRegionCanConsumeWheel(true, false, true, false));
	EXPECT_TRUE(ExScrollRegionCanConsumeWheel(false, true, true, true));
	EXPECT_TRUE(ExScrollRegionCanConsumeWheel(false, true, false, false));
	EXPECT_TRUE(ExScrollRegionCanConsumeWheel(true, false, false, false));
}
TEST(UiV2WheelOwnership, HighestEligibleOwnerConsumesRawWheelOnce)
{
	CScrollWheelOwnership Router;
	ASSERT_TRUE(Router.BeginFrame(41, -120.0f, false));
	Router.Register(reinterpret_cast<void *>(1), EUiWheelOwnerPriority::PAGE, true);
	Router.Register(reinterpret_cast<void *>(2), EUiWheelOwnerPriority::POPUP, true);
	float Delta = 0.0f;
	EXPECT_FALSE(Router.TryConsume(reinterpret_cast<void *>(1), &Delta));
	EXPECT_TRUE(Router.TryConsume(reinterpret_cast<void *>(2), &Delta));
	EXPECT_FLOAT_EQ(Delta, -120.0f);
	EXPECT_FALSE(Router.TryConsume(reinterpret_cast<void *>(2), &Delta));
}
TEST(UiV2WheelOwnership, AltAcceleratesButOtherModifiersDoNotDiscardWheel)
{
	CScrollWheelOwnership Router;
	ASSERT_TRUE(Router.BeginFrame(41, -120.0f, true));
	Router.Register(reinterpret_cast<void *>(1), EUiWheelOwnerPriority::PAGE, true);
	float Delta = 0.0f;
	ASSERT_TRUE(Router.TryConsume(reinterpret_cast<void *>(1), &Delta));
	EXPECT_FLOAT_EQ(Delta, -360.0f);
}
TEST(UiV2WheelOwnership, LaterEqualPriorityOwnerWinsAndIneligibleOwnerCannotWin)
{
	CScrollWheelOwnership Router;
	int Outer = 0;
	int Inner = 0;
	int Disabled = 0;
	ASSERT_TRUE(Router.BeginFrame(41, 120.0f, false));
	Router.Register(&Outer, EUiWheelOwnerPriority::COMPOSITE_CONTROL, true);
	Router.Register(&Disabled, EUiWheelOwnerPriority::POPUP, false);
	Router.Register(&Inner, EUiWheelOwnerPriority::COMPOSITE_CONTROL, true);
	float Delta = 0.0f;
	EXPECT_FALSE(Router.TryConsume(&Outer, &Delta));
	EXPECT_FALSE(Router.TryConsume(&Disabled, &Delta));
	EXPECT_TRUE(Router.TryConsume(&Inner, &Delta));
}
TEST(UiV2WheelOwnership, BeginFrameIsIdempotentForOneProductionFrame)
{
	CScrollWheelOwnership Router;
	int Popup = 0;
	ASSERT_TRUE(Router.BeginFrame(41, -120.0f, false));
	Router.Register(&Popup, EUiWheelOwnerPriority::POPUP, true);
	EXPECT_FALSE(Router.BeginFrame(41, 120.0f, true));
	float Delta = 0.0f;
	ASSERT_TRUE(Router.TryConsume(&Popup, &Delta));
	EXPECT_FLOAT_EQ(Delta, -120.0f);
	EXPECT_TRUE(Router.BeginFrame(42, 120.0f, false));
	EXPECT_FALSE(Router.TryConsume(&Popup, &Delta));
}
TEST(UiV2WheelOwnership, CandidateOutsideHotRectCannotConsumeWheel)
{
	CScrollWheelOwnership Router;
	int Owner = 0;
	ASSERT_TRUE(Router.BeginFrame(41, -120.0f, false));
	ExRegisterWheelOwnerCandidate(Router, {&Owner, EUiWheelOwnerPriority::PAGE, {10.0f, 10.0f, 30.0f, 30.0f}, true}, {50.0f, 50.0f}, true);
	float Delta = 0.0f;
	EXPECT_FALSE(ExTryConsumeWheel(Router, &Owner, &Delta));
}
TEST(UiV2ScrollPolicy, ListBoxExplicitScrollbarMetricsOverridePolicyDefaults)
{
	EXPECT_NEAR(ExListBoxScrollbarMetric(20.0f, 15.0f, false), 20.0f, 0.001f);
	EXPECT_NEAR(ExListBoxScrollbarMetric(20.0f, 15.0f, true), 15.0f, 0.001f);
}
TEST(UiV2ScrollPolicy, ScrollbarReservationPreventsNestedListWidthJitter)
{
	EXPECT_FALSE(ExScrollRegionShouldReserveScrollbarSpace(false, false));
	EXPECT_TRUE(ExScrollRegionShouldReserveScrollbarSpace(false, true));
	EXPECT_TRUE(ExScrollRegionShouldReserveScrollbarSpace(true, false));
	EXPECT_TRUE(ExScrollRegionShouldReserveScrollbarSpace(true, true));
}
TEST(UiV2ScrollPolicy, ScrollbarOverflowIgnoresSubpixelLayoutRemainder)
{
	EXPECT_FALSE(ExScrollRegionContentOverflows(100.0f, 100.0f, 0.5f));
	EXPECT_FALSE(ExScrollRegionContentOverflows(100.125f, 100.0f, 0.5f));
	EXPECT_TRUE(ExScrollRegionContentOverflows(100.126f, 100.0f, 0.5f));
	EXPECT_FALSE(ExScrollRegionContentOverflows(100.0625f, 100.0f, 0.25f));
	EXPECT_TRUE(ExScrollRegionContentOverflows(100.0626f, 100.0f, 0.25f));
	// 长帧/重新出现时只能滚动本帧真正标记为选中的行，不能复用上一帧序号。
	EXPECT_TRUE(ExScrollRegionShouldRevealSelection(true, true));
	EXPECT_FALSE(ExScrollRegionShouldRevealSelection(true, false));
	EXPECT_FALSE(ExScrollRegionShouldRevealSelection(false, true));
	EXPECT_FALSE(ExListBoxShouldScrollToSelectionAfterRenderGap(false, true, 500, 1000, 7));
	EXPECT_FALSE(ExListBoxShouldScrollToSelectionAfterRenderGap(true, false, 500, 1000, 7));
	EXPECT_FALSE(ExListBoxShouldScrollToSelectionAfterRenderGap(true, true, 250, 1000, 7));
	EXPECT_FALSE(ExListBoxShouldScrollToSelectionAfterRenderGap(true, true, 500, 1000, -1));
	EXPECT_TRUE(ExListBoxShouldScrollToSelectionAfterRenderGap(true, true, 251, 1000, 7));
}
TEST(UiV2ScrollPolicy, ListBoxInitialSelectionRequestsOneAnimatedReveal)
{
	EXPECT_TRUE(ExListBoxShouldScrollToInitialSelection(true, 4));
	EXPECT_FALSE(ExListBoxShouldScrollToInitialSelection(true, -1));
	EXPECT_FALSE(ExListBoxShouldScrollToInitialSelection(false, 4));
	EXPECT_TRUE(ExListBoxInitialScrollRemainsPending(true, -1));
	EXPECT_FALSE(ExListBoxInitialScrollRemainsPending(true, 4));
	EXPECT_FALSE(ExListBoxInitialScrollRemainsPending(false, -1));
}
TEST(UiV2ScrollPolicy, ListBoxEntryAnimationStartsAfterAnInactiveGap)
{
	EXPECT_TRUE(ExListBoxShouldStartEntryAnimation(true, false, 0, 1000, 400));
	EXPECT_TRUE(ExListBoxShouldStartEntryAnimation(true, false, 500, 1000, 400));
	EXPECT_FALSE(ExListBoxShouldStartEntryAnimation(true, false, 600, 1000, 400));
	EXPECT_FALSE(ExListBoxShouldStartEntryAnimation(false, false, 0, 1000, 400));
	EXPECT_FALSE(ExListBoxShouldStartEntryAnimation(true, true, 0, 1000, 400));
	EXPECT_FALSE(ExListBoxEntryAnimationFinished(true, false, 0.08f, 0.24f));
	EXPECT_TRUE(ExListBoxEntryAnimationFinished(true, false, 0.16f, 0.16f));
	EXPECT_TRUE(ExListBoxEntryAnimationFinished(true, false, 0.20f, 0.16f));
	EXPECT_TRUE(ExListBoxEntryAnimationFinished(false, false, 0.0f, 0.16f));
	EXPECT_FALSE(ExListBoxEntryAnimationFinished(true, true, 0.20f, 0.16f));
}

TEST(UiV2ScrollPolicy, ResolvesSharedVisualAndInteractionProfiles)
{
	SExScrollRequest Settings;
	Settings.m_Profile = EExScrollProfile::SETTINGS_OUTER;
	const SExResolvedScrollPolicy SettingsPolicy = ExResolveScrollPolicy(Settings, 1.0f, 0.5f);
	EXPECT_NEAR(SettingsPolicy.m_Style.m_ScrollbarWidth, 20.0f, 0.01f);
	EXPECT_NEAR(SettingsPolicy.m_Style.m_ScrollbarMargin, 5.0f, 0.01f);
	EXPECT_TRUE(SettingsPolicy.m_Style.m_ReserveScrollbarSpace);
	EXPECT_TRUE(SettingsPolicy.m_ScrollbarAlwaysReserved);
	EXPECT_NEAR(SettingsPolicy.m_Config.m_WheelScale, 120.0f, 0.01f);
	EXPECT_NEAR(SettingsPolicy.m_AltMultiplier, 3.0f, 0.01f);
	EXPECT_EQ(SettingsPolicy.m_RailVisibility, EExScrollRailVisibility::AUTO);

	SExScrollRequest FilterGrid;
	FilterGrid.m_Profile = EExScrollProfile::FILTER_GRID;
	FilterGrid.m_RowExtent = 18.0f;
	const SExResolvedScrollPolicy FilterPolicy = ExResolveScrollPolicy(FilterGrid, 1.0f, 0.0f);
	EXPECT_EQ(FilterPolicy.m_RailVisibility, EExScrollRailVisibility::HIDDEN);
	EXPECT_NEAR(FilterPolicy.m_Config.m_WheelScale, 36.0f, 0.01f);
	EXPECT_FALSE(FilterPolicy.m_ContentDragAllowed);

	SExScrollRequest Grid;
	Grid.m_Profile = EExScrollProfile::SETTINGS_GRID;
	Grid.m_RowExtent = 18.0f;
	Grid.m_RowsPerStep = 1;
	const SExResolvedScrollPolicy GridPolicy = ExResolveScrollPolicy(Grid, 1.0f, 0.0f);
	EXPECT_EQ(GridPolicy.m_RailVisibility, EExScrollRailVisibility::AUTO);
	EXPECT_NEAR(GridPolicy.m_Config.m_WheelScale, 18.0f, 0.01f);
	EXPECT_FALSE(GridPolicy.m_ContentDragAllowed);

	SExScrollRequest Popup;
	Popup.m_Profile = EExScrollProfile::POPUP_LIST;
	Popup.m_RowExtent = 20.0f;
	const SExResolvedScrollPolicy PopupPolicy = ExResolveScrollPolicy(Popup, 1.0f, 0.0f);
	EXPECT_EQ(PopupPolicy.m_MaxVisibleItems, EX_POPUP_LIST_MAX_VISIBLE_ITEMS);
	EXPECT_NEAR(PopupPolicy.m_Config.m_WheelScale, 60.0f, 0.01f);
	EXPECT_FLOAT_EQ(PopupPolicy.m_Style.m_ScrollbarWidth, ui_token::list::SCROLLBAR_WIDTH);
}

TEST(UiV2ScrollPolicy, GlobalStepIsTheSingleDistanceScaleForEverySurface)
{
	{
		const SScrollStepScope StepScope(10);
		EXPECT_FLOAT_EQ(ExWheelStepScale(), 1.0f);
		EXPECT_FLOAT_EQ(ExNativeWheelScrollConfig(1.0f, 0.0f).m_WheelScale, 10.0f);
		EXPECT_FLOAT_EQ(ExSettingsScrollConfig(1.0f, 0.0f).m_WheelScale, 120.0f);
		EXPECT_EQ(ExResolveWheelLineCount(3, ExWheelStepScale(), 20, 8), 3);
	}

	{
		const SScrollStepScope StepScope(20);
		EXPECT_FLOAT_EQ(ExWheelStepScale(), 2.0f);
		EXPECT_FLOAT_EQ(ExNativeWheelScrollConfig(1.0f, 0.0f).m_WheelScale, 20.0f);
		EXPECT_FLOAT_EQ(ExSettingsScrollConfig(1.0f, 0.0f).m_WheelScale, 240.0f);
		EXPECT_EQ(ExResolveWheelLineCount(3, ExWheelStepScale(), 20, 8), 6);

		SExScrollRequest ListRequest;
		ListRequest.m_Profile = EExScrollProfile::MENU_LIST;
		ListRequest.m_RowExtent = 24.0f;
		ListRequest.m_RowsPerStep = 2;
		EXPECT_FLOAT_EQ(ExResolveScrollPolicy(ListRequest).m_Config.m_WheelScale, 96.0f);
	}
}

TEST(UiV2ScrollPolicy, InvalidGlobalStepFallsBackAndClamps)
{
	{
		const SScrollStepScope StepScope(0);
		EXPECT_FLOAT_EQ(ExWheelStepScale(), 1.0f);
	}
	{
		const SScrollStepScope StepScope(1);
		EXPECT_FLOAT_EQ(ExWheelStepScale(), 0.2f);
	}
	{
		const SScrollStepScope StepScope(1000);
		EXPECT_FLOAT_EQ(ExWheelStepScale(), 10.0f);
	}
}

TEST(UiV2ScrollController, SettingsGridShowsRailOnlyWhenContentOverflows)
{
	const SExResolvedScrollPolicy Policy = ExResolveScrollPolicy({EExScrollProfile::SETTINGS_GRID, EExScrollAxis::VERTICAL, 40.0f, 2});
	CExScrollController Controller;
	CExScrollState State;
	const CUIRect View{0.0f, 0.0f, 200.0f, 100.0f};
	const SExScrollContainerFrame Fits = Controller.PreviewFrame(State, View, 100.0f, Policy.m_Style);
	EXPECT_FALSE(Fits.m_Scrollable);
	EXPECT_FALSE(Fits.m_ScrollbarVisible);
	EXPECT_FLOAT_EQ(Fits.m_ClipRect.w, View.w);

	const SExScrollContainerFrame Overflows = Controller.PreviewFrame(State, View, 101.0f, Policy.m_Style);
	EXPECT_TRUE(Overflows.m_Scrollable);
	EXPECT_TRUE(Overflows.m_ScrollbarVisible);
	EXPECT_LT(Overflows.m_ClipRect.w, View.w);
	EXPECT_EQ(Policy.m_RailVisibility, EExScrollRailVisibility::AUTO);
	EXPECT_FALSE(Policy.m_ContentDragAllowed);
}
TEST(UiV2ScrollController, SettingsOuterReservesSlotBeforeOverflowIsKnown)
{
	const SExResolvedScrollPolicy Policy = ExResolveScrollPolicy({EExScrollProfile::SETTINGS_OUTER});
	CExScrollController Controller;
	CExScrollState State;
	const SExScrollContainerFrame Frame = Controller.PreviewFrame(State, {0.0f, 0.0f, 200.0f, 100.0f}, 100.0f, Policy.m_Style);
	EXPECT_FALSE(Frame.m_Scrollable);
	EXPECT_FALSE(Frame.m_ScrollbarVisible);
	EXPECT_FLOAT_EQ(Frame.m_ClipRect.w, 180.0f);
}
TEST(UiV2ScrollPolicy, NonCardMenuListAndFilterGridUseResolvedSteps)
{
	SExScrollRequest ListRequest;
	ListRequest.m_Profile = EExScrollProfile::MENU_LIST;
	ListRequest.m_RowExtent = 24.0f;
	ListRequest.m_RowsPerStep = 3;
	const SExResolvedScrollPolicy List = ExResolveScrollPolicy(ListRequest, 1.0f, 0.0f);
	EXPECT_FLOAT_EQ(List.m_Config.m_WheelScale, 72.0f);
	EXPECT_EQ(List.m_RailVisibility, EExScrollRailVisibility::AUTO);
	EXPECT_FLOAT_EQ(List.m_AltMultiplier, 3.0f);

	SExScrollRequest GridRequest;
	GridRequest.m_Profile = EExScrollProfile::FILTER_GRID;
	GridRequest.m_RowExtent = 30.0f;
	GridRequest.m_RowsPerStep = 2;
	const SExResolvedScrollPolicy Grid = ExResolveScrollPolicy(GridRequest, 1.0f, 0.0f);
	EXPECT_FLOAT_EQ(Grid.m_Config.m_WheelScale, 60.0f);
	EXPECT_EQ(Grid.m_RailVisibility, EExScrollRailVisibility::HIDDEN);
	EXPECT_FALSE(Grid.m_ContentDragAllowed);
}
TEST(UiV2ScrollPolicy, FinalPresetMatrixCoversLargeMediumSmallAndHorizontal)
{
	const SExResolvedScrollPolicy Outer = ExResolveScrollPolicy({EExScrollProfile::SETTINGS_OUTER, EExScrollAxis::VERTICAL, 0.0f, 0}, 0.78f, 0.12f);
	const SExResolvedScrollPolicy Medium = ExResolveScrollPolicy({EExScrollProfile::MENU_LIST, EExScrollAxis::VERTICAL, 24.0f, 3}, 0.78f, 0.0f);
	const SExResolvedScrollPolicy Small = ExResolveScrollPolicy({EExScrollProfile::POPUP_LIST, EExScrollAxis::VERTICAL, 24.0f, 1}, 1.0f, 0.0f);
	const SExResolvedScrollPolicy Horizontal = ExResolveScrollPolicy({EExScrollProfile::POPUP_LIST, EExScrollAxis::HORIZONTAL, 24.0f, 1}, 1.0f, 0.0f);

	EXPECT_FLOAT_EQ(Outer.m_Style.m_ScrollbarWidth, 20.0f);
	EXPECT_FLOAT_EQ(Outer.m_Style.m_ScrollbarMargin, 5.0f);
	EXPECT_GT(Outer.m_Style.m_ScrollbarWidth, Medium.m_Style.m_ScrollbarWidth);
	EXPECT_GT(Medium.m_Style.m_ScrollbarWidth, Small.m_Style.m_ScrollbarWidth);
	EXPECT_EQ(Horizontal.m_Style.m_Axis, EExScrollAxis::HORIZONTAL);
	EXPECT_EQ(Small.m_MaxVisibleItems, 8);
	EXPECT_FLOAT_EQ(Medium.m_AltMultiplier, 3.0f);
}
TEST(UiV2ScrollController, HiddenRailKeepsScrollableContentAtFullWidth)
{
	CExScrollState State;
	CExScrollController Controller;
	SExScrollRequest Request;
	Request.m_Profile = EExScrollProfile::FILTER_GRID;
	Request.m_RowExtent = 20.0f;
	CUIRect View{10.0f, 20.0f, 200.0f, 100.0f};
	SExScrollContainerInput Input;
	Input.m_Hovered = true;
	Input.m_WheelDelta = -120.0f;
	const SExScrollContainerFrame Frame = Controller.Update(State, View, 300.0f, 0.0f, Input, Request, 1.0f, 0.0f);
	EXPECT_TRUE(Frame.m_Scrollable);
	EXPECT_FALSE(Frame.m_ScrollbarVisible);
	EXPECT_NEAR(Frame.m_ClipRect.w, View.w, 0.001f);
	EXPECT_GT(Frame.m_Offset, 0.0f);
}
TEST(UiV2ScrollPhysics, PresetsExposeSharedSmallMediumLargeGeometry)
{
	// 预设里的平滑时长走动效等级缩放；零初始化的 0 档会把 0.5 秒压成 0，
	// 这里显式要生产默认档，断言才是在测「预设值」而不是「当前动效等级」。
	const SMotionLevelScope MotionLevel(2);
	const SExScrollContainerStyle Small = ExScrollContainerStyleForSize(EExScrollSize::SMALL, 1.0f);
	EXPECT_NEAR(Small.m_ScrollbarWidth, 10.0f, 0.01f);
	EXPECT_NEAR(Small.m_ScrollbarMargin, 2.0f, 0.01f);
	EXPECT_NEAR(Small.m_MinThumbHeight, 36.0f, 0.01f);

	const SExScrollContainerStyle Medium = ExScrollContainerStyleForSize(EExScrollSize::MEDIUM, 1.0f);
	EXPECT_NEAR(Medium.m_ScrollbarWidth, 20.0f, 0.01f);
	EXPECT_NEAR(Medium.m_ScrollbarMargin, 5.0f, 0.01f);
	EXPECT_NEAR(Medium.m_MinThumbHeight, 42.0f, 0.01f);

	const SExScrollContainerStyle Large = ExScrollContainerStyleForSize(EExScrollSize::LARGE, 1.0f);
	EXPECT_NEAR(Large.m_ScrollbarWidth, 28.0f, 0.01f);
	EXPECT_NEAR(Large.m_ScrollbarMargin, 8.0f, 0.01f);
	EXPECT_NEAR(Large.m_MinThumbHeight, 48.0f, 0.01f);

	const SExScrollConfig NativeWheel = ExNativeWheelScrollConfig(1.0f, 0.5f);
	EXPECT_NEAR(NativeWheel.m_WheelScale, 10.0f, 0.01f);
	EXPECT_TRUE(NativeWheel.m_NativeWheelStep);
	EXPECT_NEAR(NativeWheel.m_NativeWheelAnimationTime, 0.5f, 0.01f);
	EXPECT_NEAR(NativeWheel.m_MaxOverscroll, 0.0f, 0.01f);

	const SExScrollConfig ScaledNativeWheel = ExNativeWheelScrollConfig(2.0f, 0.5f);
	EXPECT_NEAR(ScaledNativeWheel.m_WheelScale, 10.0f, 0.01f);

	const SExScrollConfig InstantNativeWheel = ExNativeWheelScrollConfig(1.0f, 0.0f);
	EXPECT_NEAR(InstantNativeWheel.m_NativeWheelAnimationTime, 0.0f, 0.01f);

	const SExScrollConfig SettingsWheel = ExSettingsScrollConfig(1.0f, 0.5f);
	EXPECT_NEAR(SettingsWheel.m_WheelScale, 120.0f, 0.01f);
	EXPECT_TRUE(SettingsWheel.m_NativeWheelStep);
	EXPECT_NEAR(SettingsWheel.m_NativeWheelAnimationTime, 0.5f, 0.01f);
}
TEST(UiV2ScrollPhysics, ScrollRegionParamsUseSharedExScrollPreset)
{
	const SExScrollContainerStyle Medium = ExScrollContainerStyleForSize(EExScrollSize::MEDIUM, 1.0f);
	const CScrollRegionParams Params = ExScrollRegionParamsForSize(EExScrollSize::MEDIUM, 1.0f);
	const CScrollRegionParams DefaultParams;

	EXPECT_NEAR(Params.m_ScrollbarThickness, Medium.m_ScrollbarWidth, 0.01f);
	EXPECT_NEAR(Params.m_ScrollbarMargin, Medium.m_ScrollbarMargin, 0.01f);
	EXPECT_NEAR(Params.m_SliderMinSize, Medium.m_MinThumbHeight, 0.01f);
	EXPECT_NEAR(Params.m_ScrollUnit, ExNativeWheelScrollConfig(1.0f, 0.0f).m_WheelScale * ExPanelWheelStepMultiplier(), 0.01f);
	EXPECT_FALSE(Params.m_ScrollHorizontal);
	EXPECT_NEAR(DefaultParams.m_ScrollbarThickness, Medium.m_ScrollbarWidth, 0.01f);
	EXPECT_NEAR(DefaultParams.m_ScrollbarMargin, Medium.m_ScrollbarMargin, 0.01f);
	EXPECT_NEAR(DefaultParams.m_SliderMinSize, 25.0f, 0.01f);
	EXPECT_NEAR(DefaultParams.m_ScrollUnit, ExNativeWheelScrollConfig(1.0f, 0.0f).m_WheelScale, 0.01f);

	const CScrollRegionParams Horizontal = ExScrollRegionParamsForSize(EExScrollSize::SMALL, 1.0f, EExScrollAxis::HORIZONTAL);
	EXPECT_TRUE(Horizontal.m_ScrollHorizontal);
	EXPECT_NEAR(Horizontal.m_ScrollbarThickness, ExScrollContainerStyleForSize(EExScrollSize::SMALL, 1.0f).m_ScrollbarWidth, 0.01f);
}
TEST(UiV2ScrollPhysics, OverscrollSpringsBackIntoRange)
{
	SExScrollMetrics Metrics;
	Metrics.m_ViewportSize = 100.0f;
	Metrics.m_ContentSize = 300.0f;
	SExScrollConfig Config;
	Config.m_NativeWheelStep = false;
	Config.m_MaxOverscroll = 72.0f;

	CExScrollState State;
	State.SetOffset(Metrics.MaxOffset() + 40.0f, Metrics, Config, true);

	State.Advance(0.1f, Metrics, Config);
	EXPECT_GT(State.Offset(), Metrics.MaxOffset());
	EXPECT_LT(State.Offset(), Metrics.MaxOffset() + 40.0f);

	for(int i = 0; i < 240; ++i)
		State.Advance(1.0f / 60.0f, Metrics, Config);
	EXPECT_NEAR(State.Offset(), Metrics.MaxOffset(), 0.75f);
	EXPECT_NEAR(State.Velocity(), 0.0f, 0.75f);
}
TEST(UiV2ScrollPhysics, BounceCompressesPastEndAndSpringsBack)
{
	SExScrollMetrics Metrics{100.0f, 300.0f};
	SExScrollConfig Config;
	Config.m_NativeWheelStep = true;
	Config.m_NativeWheelAnimationTime = 0.2f;
	Config.m_MaxOverscroll = 48.0f;

	CExScrollState State;
	// 渐进阻力 f(o)=B·o/(o+B)：请求越界 48px 只能得到一半，推得越远越沉。
	State.SetOffset(Metrics.MaxOffset() + 48.0f, Metrics, Config, true);
	EXPECT_GT(State.Offset(), Metrics.MaxOffset());
	EXPECT_NEAR(State.Offset(), Metrics.MaxOffset() + 24.0f, 1.0f);

	// 松手后由阻尼振子回位，不越界。
	for(int i = 0; i < 240; ++i)
		State.Advance(1.0f / 60.0f, Metrics, Config);
	EXPECT_NEAR(State.Offset(), Metrics.MaxOffset(), 0.75f);
	EXPECT_NEAR(State.Velocity(), 0.0f, 0.75f);
}
TEST(UiV2ScrollPhysics, WheelPushesPastEndThenSpringsBackAfterHold)
{
	SExScrollMetrics Metrics{100.0f, 300.0f};
	SExScrollConfig Config;
	Config.m_WheelScale = 10.0f;
	Config.m_NativeWheelStep = true;
	Config.m_NativeWheelAnimationTime = 0.2f;
	Config.m_Feel = EExScrollFeel::SPRING;
	Config.m_SpringResponse = 0.20f;
	Config.m_SpringDamping = 0.90f;
	Config.m_MaxOverscroll = 48.0f;

	CExScrollState State;
	State.SetOffset(Metrics.MaxOffset(), Metrics, Config);
	// 触底后继续滚：内容被推进橡皮筋区而不是硬停，位移由渐进阻力压缩。
	State.AddWheelImpulse(-120.0f, Metrics, Config);
	for(int i = 0; i < 5; ++i)
		State.Advance(1.0f / 60.0f, Metrics, Config);
	EXPECT_GT(State.Offset(), Metrics.MaxOffset());
	EXPECT_LT(State.Offset(), Metrics.MaxOffset() + Config.m_MaxOverscroll);

	// 停止滚动后保持计时耗尽，目标回到边界，弹簧把内容拉回原位。
	for(int i = 0; i < 120; ++i)
		State.Advance(1.0f / 60.0f, Metrics, Config);
	EXPECT_NEAR(State.Offset(), Metrics.MaxOffset(), 0.5f);
	EXPECT_FALSE(State.Animating());
}
TEST(UiV2ScrollPhysics, ReversingWheelLeavesBounceZoneImmediately)
{
	SExScrollMetrics Metrics{100.0f, 300.0f};
	SExScrollConfig Config;
	Config.m_WheelScale = 10.0f;
	Config.m_NativeWheelStep = true;
	Config.m_NativeWheelAnimationTime = 0.2f;
	Config.m_Feel = EExScrollFeel::SPRING;
	Config.m_SpringResponse = 0.20f;
	Config.m_SpringDamping = 0.90f;
	Config.m_MaxOverscroll = 48.0f;

	CExScrollState State;
	State.SetOffset(Metrics.MaxOffset(), Metrics, Config);
	State.AddWheelImpulse(-120.0f, Metrics, Config);
	for(int i = 0; i < 4; ++i)
		State.Advance(1.0f / 60.0f, Metrics, Config);
	EXPECT_GT(State.Offset(), Metrics.MaxOffset());

	// 在橡皮筋区反向滚一档：起点按边界算，而不是先消化越界量，否则头几档看起来没反应。
	State.AddWheelImpulse(120.0f, Metrics, Config);
	for(int i = 0; i < 60; ++i)
		State.Advance(1.0f / 60.0f, Metrics, Config);
	EXPECT_LE(State.Offset(), Metrics.MaxOffset());
	EXPECT_NEAR(State.Offset(), Metrics.MaxOffset() - Config.m_WheelScale, 0.75f);
}
TEST(UiV2ScrollPhysics, BounceOffKeepsWheelOnHardStop)
{
	SExScrollMetrics Metrics{100.0f, 300.0f};
	SExScrollConfig Config;
	Config.m_WheelScale = 10.0f;
	Config.m_NativeWheelStep = true;
	Config.m_NativeWheelAnimationTime = 0.2f;
	Config.m_Feel = EExScrollFeel::SPRING;
	Config.m_SpringResponse = 0.20f;
	Config.m_SpringDamping = 0.90f;
	Config.m_MaxOverscroll = 0.0f;

	CExScrollState State;
	State.SetOffset(Metrics.MaxOffset(), Metrics, Config);
	for(int i = 0; i < 10; ++i)
	{
		State.AddWheelImpulse(-120.0f, Metrics, Config);
		State.Advance(1.0f / 60.0f, Metrics, Config);
		EXPECT_LE(State.Offset(), Metrics.MaxOffset() + 0.001f);
	}
	EXPECT_NEAR(State.Offset(), Metrics.MaxOffset(), 0.75f);
}
TEST(UiV2ScrollPhysics, FlingGlideDistanceIsIndependentOfFrameRate)
{
	// 指数摩擦的闭式积分：一步内的位移恰为 (v_old - v_new)/friction，滑行总距离
	// 收敛到 v0/friction。旧实现用衰减后的速度乘 dt，60fps 下会短 7.3%，同一手势
	// 在不同刷新率上滑出的距离不同。
	SExScrollMetrics Metrics;
	Metrics.m_ViewportSize = 100.0f;
	Metrics.m_ContentSize = 100000.0f;
	SExScrollConfig Config;
	Config.m_NativeWheelStep = false;
	Config.m_MaxOverscroll = 0.0f;
	Config.m_Friction = 9.0f;
	Config.m_RestVelocity = 0.25f;

	const float StartVelocity = 2000.0f;
	const float Expected = StartVelocity / Config.m_Friction;
	const float aFrameRates[] = {1.0f / 60.0f, 1.0f / 144.0f, 1.0f / 240.0f};
	for(const float Dt : aFrameRates)
	{
		CExScrollState State;
		State.Fling(StartVelocity, Metrics);
		for(int i = 0; i < 4000 && State.Velocity() != 0.0f; ++i)
			State.Advance(Dt, Metrics, Config);
		EXPECT_NEAR(State.Offset(), Expected, 1.0f) << "Dt=" << Dt;
	}
}
TEST(UiV2ScrollPhysics, LongFrameConsumesFullElapsedTimeLikeAnimationBackend)
{
	// 时间基准与动画后端一致：一个长帧就是一段真实经过的时间，不是被截断成 1/15。
	// 截断会让长帧期间的滚动落后于同一帧里已经跳到终点的 UI 动画。
	SExScrollMetrics Metrics;
	Metrics.m_ViewportSize = 100.0f;
	Metrics.m_ContentSize = 100000.0f;
	SExScrollConfig Config;
	Config.m_NativeWheelStep = false;
	Config.m_Friction = 9.0f;
	Config.m_RestVelocity = 0.25f;

	CExScrollState State;
	State.Fling(2000.0f, Metrics);
	State.Advance(1.0f, Metrics, Config);

	// 1s 足以让 2000px/s 的甩动衰减到静止速度以下。
	EXPECT_NEAR(State.Offset(), 2000.0f / Config.m_Friction, 1.0f);
	EXPECT_EQ(State.Velocity(), 0.0f);
}
TEST(UiV2ScrollPhysics, SpringFeelSettlesOnAccumulatedWheelTarget)
{
	SExScrollMetrics Metrics;
	Metrics.m_ViewportSize = 100.0f;
	Metrics.m_ContentSize = 500.0f;
	SExScrollConfig Config;
	Config.m_WheelScale = 10.0f;
	Config.m_NativeWheelStep = true;
	Config.m_NativeWheelAnimationTime = 0.25f;
	Config.m_Feel = EExScrollFeel::SPRING;

	CExScrollState State;
	// 同一帧内连续三档：目标逐档累加，不会因为每档重置而丢距离。
	State.AddWheelImpulse(-120.0f, Metrics, Config);
	State.AddWheelImpulse(-120.0f, Metrics, Config);
	State.AddWheelImpulse(-120.0f, Metrics, Config);
	EXPECT_TRUE(State.Animating());

	for(int i = 0; i < 240; ++i)
		State.Advance(1.0f / 60.0f, Metrics, Config);

	EXPECT_NEAR(State.Offset(), 30.0f, 0.5f);
	EXPECT_NEAR(State.Velocity(), 0.0f, 0.01f);
	EXPECT_FALSE(State.Animating());
}

TEST(UiV2ScrollPhysics, SpringProgrammaticScrollWorksWithoutWheelAnimationTime)
{
	SMotionLevelScope Motion(2);
	SScrollFeelScope Feel(static_cast<int>(EExScrollFeel::SPRING));
	SExScrollMetrics Metrics;
	Metrics.m_ViewportSize = 100.0f;
	Metrics.m_ContentSize = 500.0f;
	// 设置页等面板按设计传 0；弹簧档不能因此静默退化成直接落位。
	const SExScrollConfig Config = ExNativeWheelScrollConfig(1.0f, 0.0f);
	ASSERT_EQ(Config.m_NativeWheelAnimationTime, 0.0f);
	ASSERT_GT(Config.m_SpringResponse, 0.0f);

	CExScrollState State;
	State.ScrollTo(120.0f, Metrics, Config);
	EXPECT_TRUE(State.Animating());
	EXPECT_NEAR(State.Offset(), 0.0f, 0.5f);
	State.Advance(1.0f / 60.0f, Metrics, Config);
	EXPECT_GT(State.Offset(), 0.0f);
	EXPECT_LT(State.Offset(), 120.0f);

	for(int i = 0; i < 240; ++i)
		State.Advance(1.0f / 60.0f, Metrics, Config);
	EXPECT_NEAR(State.Offset(), 120.0f, 0.5f);
	EXPECT_FALSE(State.Animating());
}

TEST(UiV2ScrollPhysics, SpringProgrammaticScrollSnapsWhenResponseDisabled)
{
	SMotionLevelScope Motion(0);
	SScrollFeelScope Feel(static_cast<int>(EExScrollFeel::SPRING));
	SExScrollMetrics Metrics;
	Metrics.m_ViewportSize = 100.0f;
	Metrics.m_ContentSize = 500.0f;
	const SExScrollConfig Config = ExNativeWheelScrollConfig(1.0f, 0.0f);
	ASSERT_EQ(Config.m_SpringResponse, 0.0f);

	CExScrollState State;
	State.ScrollTo(120.0f, Metrics, Config);
	EXPECT_FALSE(State.Animating());
	EXPECT_NEAR(State.Offset(), 120.0f, 0.01f);
}

TEST(UiV2ScrollPhysics, SpringFeelIsFrameRateIndependent)
{
	SExScrollMetrics Metrics;
	Metrics.m_ViewportSize = 100.0f;
	Metrics.m_ContentSize = 500.0f;
	SExScrollConfig Config;
	Config.m_WheelScale = 10.0f;
	Config.m_NativeWheelStep = true;
	Config.m_NativeWheelAnimationTime = 0.25f;
	Config.m_Feel = EExScrollFeel::SPRING;

	const float Elapsed = 0.05f;
	CExScrollState BigStep;
	BigStep.AddWheelImpulse(-120.0f, Metrics, Config);
	BigStep.Advance(Elapsed, Metrics, Config);

	CExScrollState SubStepped;
	SubStepped.AddWheelImpulse(-120.0f, Metrics, Config);
	for(int i = 0; i < 10; ++i)
		SubStepped.Advance(Elapsed / 10.0f, Metrics, Config);

	// 解析解与步长无关：一次大步与十次小步必须落到同一位置。
	EXPECT_NEAR(SubStepped.Offset(), BigStep.Offset(), 0.01f);
}
TEST(UiV2ScrollPhysics, SpringFeelKeepsOffsetInsideRangeWhileReversing)
{
	SExScrollMetrics Metrics;
	Metrics.m_ViewportSize = 100.0f;
	Metrics.m_ContentSize = 500.0f;
	SExScrollConfig Config;
	Config.m_WheelScale = 10.0f;
	Config.m_NativeWheelStep = true;
	Config.m_NativeWheelAnimationTime = 0.25f;
	Config.m_Feel = EExScrollFeel::SPRING;

	CExScrollState State;
	State.AddWheelImpulse(-120.0f, Metrics, Config);
	for(int i = 0; i < 6; ++i)
		State.Advance(1.0f / 60.0f, Metrics, Config);
	EXPECT_GT(State.Offset(), 0.0f);

	// 反向滚轮：定位目标回到顶部，弹簧先减速再反向，全程不得越出可视范围。
	State.AddWheelImpulse(120.0f, Metrics, Config);
	for(int i = 0; i < 240; ++i)
	{
		State.Advance(1.0f / 60.0f, Metrics, Config);
		EXPECT_GE(State.Offset(), 0.0f);
		EXPECT_LE(State.Offset(), Metrics.MaxOffset());
	}
	EXPECT_NEAR(State.Offset(), 0.0f, 0.5f);
}
TEST(UiV2ScrollPhysics, SpringFeelReadsItsOwnResponseInsteadOfTheTweenDuration)
{
	SExScrollMetrics Metrics;
	Metrics.m_ViewportSize = 100.0f;
	Metrics.m_ContentSize = 500.0f;

	SExScrollConfig Base;
	Base.m_WheelScale = 10.0f;
	Base.m_NativeWheelStep = true;
	Base.m_Feel = EExScrollFeel::SPRING;
	Base.m_SpringResponse = 0.20f;
	Base.m_SpringDamping = 0.90f;

	// 平滑时长是固定时长动画的结束时刻，弹簧的固有周期与它无关：只改这一项，
	// 轨迹必须逐位相同。此前弹簧周期由平滑时长按系数推导，改设置会连带改手感。
	SExScrollConfig ShortTween = Base;
	ShortTween.m_NativeWheelAnimationTime = 0.02f;
	SExScrollConfig LongTween = Base;
	LongTween.m_NativeWheelAnimationTime = 0.80f;

	CExScrollState ShortState;
	CExScrollState LongState;
	ShortState.AddWheelImpulse(-120.0f, Metrics, ShortTween);
	LongState.AddWheelImpulse(-120.0f, Metrics, LongTween);
	for(int i = 0; i < 10; ++i)
	{
		ShortState.Advance(1.0f / 60.0f, Metrics, ShortTween);
		LongState.Advance(1.0f / 60.0f, Metrics, LongTween);
	}
	EXPECT_FLOAT_EQ(ShortState.Offset(), LongState.Offset());
	EXPECT_FLOAT_EQ(ShortState.Velocity(), LongState.Velocity());
}
TEST(UiV2ScrollPhysics, ShorterSpringResponseReachesTheTargetSooner)
{
	SExScrollMetrics Metrics;
	Metrics.m_ViewportSize = 100.0f;
	Metrics.m_ContentSize = 500.0f;
	SExScrollConfig Fast;
	Fast.m_WheelScale = 10.0f;
	Fast.m_NativeWheelStep = true;
	Fast.m_Feel = EExScrollFeel::SPRING;
	Fast.m_SpringResponse = 0.10f;
	Fast.m_SpringDamping = 0.90f;
	SExScrollConfig Slow = Fast;
	Slow.m_SpringResponse = 0.40f;

	CExScrollState FastState;
	CExScrollState SlowState;
	FastState.AddWheelImpulse(-120.0f, Metrics, Fast);
	SlowState.AddWheelImpulse(-120.0f, Metrics, Slow);
	// 阻尼比相同、只差响应周期：0.12s 后快者必须先到位，这是"速度"旋钮的作用。
	for(int i = 0; i < 8; ++i)
	{
		FastState.Advance(1.0f / 60.0f, Metrics, Fast);
		SlowState.Advance(1.0f / 60.0f, Metrics, Slow);
	}
	EXPECT_GT(FastState.Offset(), SlowState.Offset());
	EXPECT_NEAR(FastState.Offset(), 10.0f, 1.0f);

	// 足够长的时间后两者收敛到同一目标：响应周期只改变过程，不改变终点。
	for(int i = 0; i < 600; ++i)
	{
		FastState.Advance(1.0f / 60.0f, Metrics, Fast);
		SlowState.Advance(1.0f / 60.0f, Metrics, Slow);
	}
	EXPECT_NEAR(FastState.Offset(), 10.0f, 0.05f);
	EXPECT_NEAR(SlowState.Offset(), 10.0f, 0.05f);
}
TEST(UiV2ScrollPhysics, ZeroSpringResponseSnapsWithoutStayingAnimating)
{
	SExScrollMetrics Metrics;
	Metrics.m_ViewportSize = 100.0f;
	Metrics.m_ContentSize = 500.0f;
	SExScrollConfig Config;
	Config.m_WheelScale = 10.0f;
	Config.m_NativeWheelStep = true;
	Config.m_NativeWheelAnimationTime = 0.25f;
	Config.m_Feel = EExScrollFeel::SPRING;
	Config.m_SpringResponse = 0.30f;
	Config.m_SpringDamping = 0.90f;

	CExScrollState State;
	State.AddWheelImpulse(-120.0f, Metrics, Config);
	State.Advance(1.0f / 60.0f, Metrics, Config);
	// 弹簧走了一小段，尚未到目标。
	EXPECT_GT(State.Offset(), 0.0f);
	EXPECT_LT(State.Offset(), 10.0f);

	// 运行中把响应周期压到 0（动效等级切到 0 的语义）：下一帧直接落位，
	// 不能留下半程弹簧让 Animating() 永远为真、按需重绘无法空闲。
	SExScrollConfig Instant = Config;
	Instant.m_SpringResponse = 0.0f;
	State.Advance(1.0f / 60.0f, Metrics, Instant);
	EXPECT_FLOAT_EQ(State.Offset(), 10.0f);
	EXPECT_FLOAT_EQ(State.Velocity(), 0.0f);
	EXPECT_FALSE(State.Animating());
}
TEST(UiV2ScrollPhysics, TopOverscrollSurvivesSmallContentShrink)
{
	SExScrollMetrics Metrics{100.0f, 300.0f};
	SExScrollMetrics SlightlyShorter{100.0f, 297.0f};
	SExScrollConfig Config;
	Config.m_WheelScale = 10.0f;
	Config.m_NativeWheelStep = true;
	Config.m_NativeWheelAnimationTime = 0.2f;
	Config.m_Feel = EExScrollFeel::SPRING;
	Config.m_SpringResponse = 0.20f;
	Config.m_SpringDamping = 0.90f;
	Config.m_MaxOverscroll = 48.0f;

	CExScrollState State;
	State.SetOffset(0.0f, Metrics, Config);
	State.AddWheelImpulse(120.0f, Metrics, Config);
	for(int i = 0; i < 4; ++i)
		State.Advance(1.0f / 60.0f, Metrics, Config);
	EXPECT_LT(State.Offset(), 0.0f);

	// 内容高度测量抖一下（滚动区域的 m_ContentSize 逐 rect 累积，会带少量噪声）：
	// 只要越界量还在橡皮筋上限内，就属于合法状态，不能据此归零。旧行为是
	// "offset < 0 且 MaxOffset 变小"就清零，弹簧从 0 重新起步 → 顶部越界逐帧抖动；
	// 底部因为同样的测量噪声会让 MaxOffset 变大而不触发，才显得只有向上抖。
	State.Advance(1.0f / 60.0f, SlightlyShorter, Config);
	EXPECT_LT(State.Offset(), 0.0f);
	EXPECT_TRUE(State.Animating());
}
TEST(UiV2ScrollPhysics, BottomOverscrollSurvivesSmallContentShrink)
{
	SExScrollMetrics Metrics{100.0f, 300.0f};
	SExScrollMetrics SlightlyShorter{100.0f, 297.0f};
	SExScrollConfig Config;
	Config.m_WheelScale = 10.0f;
	Config.m_NativeWheelStep = true;
	Config.m_NativeWheelAnimationTime = 0.2f;
	Config.m_Feel = EExScrollFeel::SPRING;
	Config.m_SpringResponse = 0.20f;
	Config.m_SpringDamping = 0.90f;
	Config.m_MaxOverscroll = 48.0f;

	CExScrollState State;
	State.SetOffset(Metrics.MaxOffset(), Metrics, Config);
	State.AddWheelImpulse(-120.0f, Metrics, Config);
	for(int i = 0; i < 4; ++i)
		State.Advance(1.0f / 60.0f, Metrics, Config);
	EXPECT_GT(State.Offset(), Metrics.MaxOffset());

	// 底部分支同样只能回收"超出橡皮筋上限"的部分。旧条件是 offset 刚超过
	// 新 MaxOffset 就夹回并清掉动画目标，内容高度波动一下就会把回弹打断。
	State.Advance(1.0f / 60.0f, SlightlyShorter, Config);
	EXPECT_GT(State.Offset(), SlightlyShorter.MaxOffset());
	EXPECT_TRUE(State.Animating());
}
TEST(UiV2ScrollPhysics, NonScrollableContentResetsState)
{
	SExScrollMetrics ScrollableMetrics;
	ScrollableMetrics.m_ViewportSize = 100.0f;
	ScrollableMetrics.m_ContentSize = 500.0f;
	SExScrollMetrics NonScrollableMetrics;
	NonScrollableMetrics.m_ViewportSize = 300.0f;
	NonScrollableMetrics.m_ContentSize = 120.0f;
	SExScrollConfig Config;
	Config.m_WheelScale = 1.0f;
	Config.m_NativeWheelStep = false;
	Config.m_MaxOverscroll = 72.0f;

	CExScrollState State;
	State.SetOffset(80.0f, ScrollableMetrics);
	State.AddWheelImpulse(-120.0f, ScrollableMetrics, Config);
	EXPECT_GT(State.Offset(), 0.0f);
	EXPECT_GT(State.Velocity(), 0.0f);

	State.Advance(0.0f, NonScrollableMetrics, Config);
	EXPECT_NEAR(State.Offset(), 0.0f, 1e-6f);
	EXPECT_NEAR(State.Velocity(), 0.0f, 1e-6f);

	State.SetOffset(80.0f, ScrollableMetrics);
	State.AddWheelImpulse(-120.0f, ScrollableMetrics, Config);
	EXPECT_GT(State.Offset(), 0.0f);
	EXPECT_GT(State.Velocity(), 0.0f);

	State.Advance(0.2f, NonScrollableMetrics, Config);
	EXPECT_NEAR(State.Offset(), 0.0f, 1e-6f);
	EXPECT_NEAR(State.Velocity(), 0.0f, 1e-6f);
}
TEST(UiV2ScrollPhysics, ShrinkingScrollableContentClampsOffsetToNewRange)
{
	SExScrollMetrics TallMetrics;
	TallMetrics.m_ViewportSize = 100.0f;
	TallMetrics.m_ContentSize = 500.0f;
	SExScrollMetrics ShortMetrics;
	ShortMetrics.m_ViewportSize = 100.0f;
	ShortMetrics.m_ContentSize = 220.0f;

	CExScrollState State;
	State.SetOffset(400.0f, TallMetrics);
	EXPECT_NEAR(State.Offset(), TallMetrics.MaxOffset(), 1e-6f);

	State.Advance(0.0f, ShortMetrics);
	EXPECT_NEAR(State.Offset(), ShortMetrics.MaxOffset(), 1e-6f);
	EXPECT_NEAR(State.Velocity(), 0.0f, 1e-6f);

	State.SetOffset(400.0f, TallMetrics);
	State.AddWheelImpulse(-120.0f, TallMetrics);
	EXPECT_GT(State.Offset(), ShortMetrics.MaxOffset());

	State.Advance(1.0f / 60.0f, ShortMetrics);
	EXPECT_LE(State.Offset(), ShortMetrics.MaxOffset());
}
TEST(UiV2ScrollContainer, ComputesContentRectAndScrollbarVisibility)
{
	CExScrollState State;
	CExScrollContainer Container;
	CUIRect View;
	View.x = 10.0f;
	View.y = 20.0f;
	View.w = 200.0f;
	View.h = 100.0f;

	Container.ScrollByWheel(State, -120.0f, View.h, 300.0f);
	const SExScrollContainerFrame Frame = Container.Update(State, View, 300.0f, 1.0f / 60.0f);

	EXPECT_TRUE(Frame.m_ScrollbarVisible);
	EXPECT_NEAR(Frame.m_ClipRect.x, View.x, 1e-6f);
	EXPECT_NEAR(Frame.m_ClipRect.y, View.y, 1e-6f);
	EXPECT_NEAR(Frame.m_ClipRect.w, View.w - SExScrollContainerStyle().m_ScrollbarWidth, 1e-6f);
	EXPECT_NEAR(Frame.m_ClipRect.h, View.h, 1e-6f);
	EXPECT_NEAR(Frame.m_ContentRect.x, View.x, 1e-6f);
	EXPECT_LT(Frame.m_ContentRect.y, View.y);
	EXPECT_NEAR(Frame.m_ContentRect.w, View.w - SExScrollContainerStyle().m_ScrollbarWidth, 1e-6f);
	EXPECT_NEAR(Frame.m_ContentRect.h, 300.0f, 1e-6f);
	EXPECT_GT(Frame.m_Offset, 0.0f);

	State.Reset();
	const SExScrollContainerFrame NonOverflowFrame = Container.Update(State, View, 80.0f, 0.0f);
	EXPECT_FALSE(NonOverflowFrame.m_ScrollbarVisible);
	EXPECT_NEAR(NonOverflowFrame.m_ClipRect.w, View.w, 1e-6f);
}
TEST(UiV2ScrollContainer, DefaultWheelInputUsesDdnetNativeStep)
{
	CExScrollState State;
	CExScrollContainer Container;
	CUIRect View;
	View.x = 10.0f;
	View.y = 20.0f;
	View.w = 200.0f;
	View.h = 100.0f;

	Container.ScrollByWheel(State, -120.0f, View.h, 300.0f);
	const SExScrollContainerFrame FirstFrame = Container.Update(State, View, 300.0f, 0.0f);
	EXPECT_NEAR(FirstFrame.m_Offset, 10.0f, 0.001f);
	EXPECT_NEAR(State.Velocity(), 0.0f, 0.001f);
}
TEST(UiV2ScrollContainer, ExplicitDdnetSmoothTimeUsesEaseOutStep)
{
	CExScrollState State;
	CExScrollContainer Container;
	CUIRect View;
	View.x = 10.0f;
	View.y = 20.0f;
	View.w = 200.0f;
	View.h = 100.0f;
	const SExScrollConfig Config = ExNativeWheelScrollConfig(1.0f, 0.5f);

	Container.ScrollByWheel(State, -120.0f, View.h, 300.0f, Config);
	const SExScrollContainerFrame FirstFrame = Container.Update(State, View, 300.0f, 0.0f, Config);
	EXPECT_NEAR(FirstFrame.m_Offset, 0.0f, 0.001f);

	const SExScrollContainerFrame HalfFrame = Container.Update(State, View, 300.0f, 0.25f, Config);
	EXPECT_NEAR(HalfFrame.m_Offset, 8.75f, 0.001f);

	const SExScrollContainerFrame DoneFrame = Container.Update(State, View, 300.0f, 0.25f, Config);
	EXPECT_NEAR(DoneFrame.m_Offset, 10.0f, 0.001f);

	Container.ScrollByWheel(State, -360.0f, View.h, 300.0f, Config);
	Container.Update(State, View, 300.0f, 0.5f, Config);
	Container.Update(State, View, 300.0f, 0.125f, Config);
	Container.Update(State, View, 300.0f, 0.25f, Config);
	Container.Update(State, View, 300.0f, 0.25f, Config);
	EXPECT_NEAR(State.Offset(), 40.0f, 0.001f);
	EXPECT_NEAR(State.Velocity(), 0.0f, 0.001f);
}
TEST(UiV2ScrollContainer, NonScrollableContentKeepsContentAtViewOrigin)
{
	CExScrollState State;
	CExScrollContainer Container;
	CUIRect View;
	View.x = 4.0f;
	View.y = 8.0f;
	View.w = 180.0f;
	View.h = 120.0f;

	const SExScrollConfig Config = ExNativeWheelScrollConfig(1.0f, 0.0f);
	Container.ScrollByWheel(State, -120.0f, View.h, 400.0f, Config);
	EXPECT_GT(State.Offset(), 0.0f);

	const SExScrollContainerFrame Frame = Container.Update(State, View, 80.0f, 0.0f, Config);
	EXPECT_FALSE(Frame.m_ScrollbarVisible);
	EXPECT_NEAR(Frame.m_Offset, 0.0f, 1e-6f);
	EXPECT_NEAR(Frame.m_ContentRect.x, View.x, 1e-6f);
	EXPECT_NEAR(Frame.m_ContentRect.y, View.y, 1e-6f);
	EXPECT_NEAR(Frame.m_ContentRect.w, View.w, 1e-6f);
	EXPECT_NEAR(Frame.m_ContentRect.h, 80.0f, 1e-6f);
	EXPECT_NEAR(State.Offset(), 0.0f, 1e-6f);
}
TEST(UiV2ScrollContainer, WheelInputOnlyMovesWhenHovered)
{
	CExScrollState State;
	CExScrollContainer Container;
	CUIRect View;
	View.x = 10.0f;
	View.y = 20.0f;
	View.w = 200.0f;
	View.h = 100.0f;

	SExScrollContainerInput Input;
	Input.m_Hovered = false;
	Input.m_WheelDelta = -120.0f;
	SExScrollContainerFrame Frame = Container.Update(State, View, 300.0f, 1.0f / 60.0f, Input);
	EXPECT_NEAR(Frame.m_Offset, 0.0f, 1e-6f);

	Input.m_Hovered = true;
	Frame = Container.Update(State, View, 300.0f, 1.0f / 60.0f, Input);
	EXPECT_GT(Frame.m_Offset, 0.0f);
	EXPECT_LT(Frame.m_ContentRect.y, View.y);
}
TEST(UiV2ScrollContainer, ComputesScrollbarTrackAndThumbGeometry)
{
	CExScrollState State;
	CExScrollContainer Container;
	CUIRect View;
	View.x = 10.0f;
	View.y = 20.0f;
	View.w = 200.0f;
	View.h = 100.0f;

	SExScrollContainerStyle Style;
	Style.m_ScrollbarWidth = 8.0f;
	Style.m_ScrollbarMargin = 2.0f;
	Style.m_MinThumbHeight = 24.0f;

	SExScrollContainerInput Input;
	Input.m_Hovered = true;
	Input.m_WheelDelta = -120.0f;
	const SExScrollContainerFrame Frame = Container.Update(State, View, 400.0f, 1.0f / 60.0f, Input, Style);

	EXPECT_TRUE(Frame.m_ScrollbarVisible);
	EXPECT_NEAR(Frame.m_ClipRect.w, View.w - Style.m_ScrollbarWidth, 1e-6f);
	EXPECT_NEAR(Frame.m_ScrollbarTrackRect.x, View.x + View.w - Style.m_ScrollbarWidth + Style.m_ScrollbarMargin, 1e-6f);
	EXPECT_NEAR(Frame.m_ScrollbarTrackRect.y, View.y + Style.m_ScrollbarMargin, 1e-6f);
	EXPECT_NEAR(Frame.m_ScrollbarTrackRect.w, Style.m_ScrollbarWidth - Style.m_ScrollbarMargin * 2.0f, 1e-6f);
	EXPECT_NEAR(Frame.m_ScrollbarTrackRect.h, View.h - Style.m_ScrollbarMargin * 2.0f, 1e-6f);
	EXPECT_GE(Frame.m_ScrollbarThumbRect.h, Style.m_MinThumbHeight);
	EXPECT_GE(Frame.m_ScrollbarThumbRect.y, Frame.m_ScrollbarTrackRect.y);
	EXPECT_LE(Frame.m_ScrollbarThumbRect.y + Frame.m_ScrollbarThumbRect.h, Frame.m_ScrollbarTrackRect.y + Frame.m_ScrollbarTrackRect.h);
}

TEST(UiV2ScrollContainer, GridScrollbarThumbLengthReflectsCatalogScale)
{
	SExScrollRequest Request;
	Request.m_Profile = EExScrollProfile::SETTINGS_GRID;
	Request.m_RowExtent = 50.0f;
	Request.m_RowsPerStep = 2;
	const SExResolvedScrollPolicy Policy = ExResolveScrollPolicy(Request, 1.0f, 0.0f);
	EXPECT_FLOAT_EQ(Policy.m_Style.m_MinThumbHeight, Policy.m_Style.m_ScrollbarWidth);
	EXPECT_FLOAT_EQ(Policy.m_Style.m_ThumbSizeExponent, 0.5f);
	const CScrollRegionParams Params = ExScrollRegionParamsFromPolicy(Policy);
	EXPECT_FLOAT_EQ(Params.m_SliderSizeExponent, 0.5f);

	CExScrollState State;
	CExScrollController Controller;
	const CUIRect View{0.0f, 0.0f, 800.0f, 300.0f};
	constexpr float ViewportHeight = 300.0f;
	constexpr float TrackHeight = ViewportHeight - 2.0f * 2.0f;
	const auto ThumbHeight = [&](int Items, int Columns) {
		const int Rows = (Items + Columns - 1) / Columns;
		const float ContentHeight = ui_token::list::RowsHeight(Rows, Request.m_RowExtent, 0.0f);
		const SExScrollContainerFrame Frame = Controller.PreviewFrame(State, View, ContentHeight, Policy.m_Style);
		EXPECT_TRUE(Frame.m_ScrollbarVisible);
		const float Resolved = ExResolveScrollThumbSize(ViewportHeight, ContentHeight, TrackHeight, Params.m_SliderMinSize, Params.m_SliderSizeExponent);
		EXPECT_NEAR(Frame.m_ScrollbarThumbRect.h, Resolved, 0.01f);
		EXPECT_NEAR(ExResolveScrollThumbSize(ViewportHeight, ContentHeight, TrackHeight, Params.m_SliderMinSize, 1.0f), Params.m_SliderMinSize, 0.01f);
		return Resolved;
	};

	const float CommunityThumb = ThumbHeight(1171, 5);
	const float DdStatsThumb = ThumbHeight(7046, 5);
	EXPECT_GT(CommunityThumb, DdStatsThumb + 10.0f);
}

TEST(UiV2ScrollContainer, ComputesHorizontalContentRectAndScrollbarGeometry)
{
	CExScrollState State;
	CExScrollContainer Container;
	CUIRect View;
	View.x = 10.0f;
	View.y = 20.0f;
	View.w = 200.0f;
	View.h = 100.0f;

	SExScrollContainerStyle Style;
	Style.m_Axis = EExScrollAxis::HORIZONTAL;
	Style.m_ScrollbarWidth = 8.0f;
	Style.m_ScrollbarMargin = 2.0f;
	Style.m_MinThumbHeight = 24.0f;

	SExScrollContainerInput Input;
	Input.m_Hovered = true;
	Input.m_WheelDelta = -120.0f;
	const SExScrollContainerFrame Frame = Container.Update(State, View, 500.0f, 1.0f / 60.0f, Input, Style);

	EXPECT_TRUE(Frame.m_ScrollbarVisible);
	EXPECT_NEAR(Frame.m_ClipRect.x, View.x, 1e-6f);
	EXPECT_NEAR(Frame.m_ClipRect.y, View.y, 1e-6f);
	EXPECT_NEAR(Frame.m_ClipRect.w, View.w, 1e-6f);
	EXPECT_NEAR(Frame.m_ClipRect.h, View.h - Style.m_ScrollbarWidth, 1e-6f);
	EXPECT_LT(Frame.m_ContentRect.x, View.x);
	EXPECT_NEAR(Frame.m_ContentRect.y, View.y, 1e-6f);
	EXPECT_NEAR(Frame.m_ContentRect.w, 500.0f, 1e-6f);
	EXPECT_NEAR(Frame.m_ContentRect.h, View.h - Style.m_ScrollbarWidth, 1e-6f);
	EXPECT_NEAR(Frame.m_ScrollbarTrackRect.x, View.x + Style.m_ScrollbarMargin, 1e-6f);
	EXPECT_NEAR(Frame.m_ScrollbarTrackRect.y, View.y + View.h - Style.m_ScrollbarWidth + Style.m_ScrollbarMargin, 1e-6f);
	EXPECT_NEAR(Frame.m_ScrollbarTrackRect.w, View.w - Style.m_ScrollbarMargin * 2.0f, 1e-6f);
	EXPECT_NEAR(Frame.m_ScrollbarTrackRect.h, Style.m_ScrollbarWidth - Style.m_ScrollbarMargin * 2.0f, 1e-6f);
	EXPECT_GE(Frame.m_ScrollbarThumbRect.w, Style.m_MinThumbHeight);
	EXPECT_GE(Frame.m_ScrollbarThumbRect.x, Frame.m_ScrollbarTrackRect.x);
	EXPECT_LE(Frame.m_ScrollbarThumbRect.x + Frame.m_ScrollbarThumbRect.w, Frame.m_ScrollbarTrackRect.x + Frame.m_ScrollbarTrackRect.w);
}
TEST(UiV2ScrollContainer, OverscrollKeepsScrollbarThumbInsideTrack)
{
	CExScrollState State;
	CExScrollContainer Container;
	CUIRect View;
	View.x = 10.0f;
	View.y = 20.0f;
	View.w = 200.0f;
	View.h = 100.0f;

	SExScrollContainerStyle Style;
	Style.m_ScrollbarWidth = 8.0f;
	Style.m_ScrollbarMargin = 2.0f;
	Style.m_MinThumbHeight = 24.0f;

	SExScrollContainerInput Input;
	Input.m_Hovered = true;
	Input.m_WheelDelta = 1000.0f;
	SExScrollConfig Config;
	Config.m_WheelScale = 1.0f;
	Config.m_NativeWheelStep = false;
	Config.m_MaxOverscroll = 72.0f;
	SExScrollContainerFrame Frame = Container.Update(State, View, 400.0f, 1.0f / 60.0f, Input, Style, Config);
	EXPECT_LT(Frame.m_Offset, 0.0f);
	EXPECT_GE(Frame.m_ScrollbarThumbRect.y, Frame.m_ScrollbarTrackRect.y);

	State.Reset();
	Input.m_WheelDelta = -100000.0f;
	Frame = Container.Update(State, View, 400.0f, 1.0f / 60.0f, Input, Style, Config);
	EXPECT_GT(Frame.m_Offset, 300.0f);
	EXPECT_LE(Frame.m_ScrollbarThumbRect.y + Frame.m_ScrollbarThumbRect.h, Frame.m_ScrollbarTrackRect.y + Frame.m_ScrollbarTrackRect.h);
}
TEST(UiV2ScrollContainer, DraggingScrollbarThumbMapsMouseToOffset)
{
	CExScrollState State;
	CExScrollContainer Container;
	CUIRect View;
	View.x = 10.0f;
	View.y = 20.0f;
	View.w = 200.0f;
	View.h = 100.0f;

	SExScrollContainerStyle Style;
	Style.m_ScrollbarWidth = 8.0f;
	Style.m_ScrollbarMargin = 2.0f;
	Style.m_MinThumbHeight = 24.0f;

	SExScrollContainerInput Input;
	Input.m_Hovered = true;
	SExScrollContainerFrame Frame = Container.Update(State, View, 400.0f, 0.0f, Input, Style);
	ASSERT_TRUE(Frame.m_ScrollbarVisible);

	Input.m_MouseY = Frame.m_ScrollbarThumbRect.y + Frame.m_ScrollbarThumbRect.h * 0.5f;
	Input.m_MousePressed = true;
	Input.m_MouseDown = true;
	Input.m_ThumbHovered = true;
	Frame = Container.Update(State, View, 400.0f, 0.0f, Input, Style);
	EXPECT_TRUE(Container.ScrollbarDragActive(State));

	Input.m_MousePressed = false;
	Input.m_MouseY = Frame.m_ScrollbarTrackRect.y + Frame.m_ScrollbarTrackRect.h - Frame.m_ScrollbarThumbRect.h * 0.5f;
	Frame = Container.Update(State, View, 400.0f, 0.0f, Input, Style);
	EXPECT_NEAR(Frame.m_Offset, 300.0f, 1.0f);

	Input.m_MouseDown = false;
	Container.Update(State, View, 400.0f, 0.0f, Input, Style);
	EXPECT_FALSE(Container.ScrollbarDragActive(State));
}
TEST(UiV2ScrollContainer, DraggingHorizontalScrollbarThumbMapsMouseToOffset)
{
	CExScrollState State;
	CExScrollContainer Container;
	CUIRect View;
	View.x = 10.0f;
	View.y = 20.0f;
	View.w = 200.0f;
	View.h = 100.0f;

	SExScrollContainerStyle Style;
	Style.m_Axis = EExScrollAxis::HORIZONTAL;
	Style.m_ScrollbarWidth = 8.0f;
	Style.m_ScrollbarMargin = 2.0f;
	Style.m_MinThumbHeight = 24.0f;

	SExScrollContainerInput Input;
	Input.m_Hovered = true;
	SExScrollContainerFrame Frame = Container.Update(State, View, 500.0f, 0.0f, Input, Style);
	ASSERT_TRUE(Frame.m_ScrollbarVisible);

	Input.m_MouseX = Frame.m_ScrollbarThumbRect.x + Frame.m_ScrollbarThumbRect.w * 0.5f;
	Input.m_MouseY = Frame.m_ScrollbarThumbRect.y + Frame.m_ScrollbarThumbRect.h * 0.5f;
	Input.m_MousePressed = true;
	Input.m_MouseDown = true;
	Input.m_ThumbHovered = true;
	Frame = Container.Update(State, View, 500.0f, 0.0f, Input, Style);
	EXPECT_TRUE(Container.ScrollbarDragActive(State));

	Input.m_MousePressed = false;
	Input.m_MouseX = Frame.m_ScrollbarTrackRect.x + Frame.m_ScrollbarTrackRect.w - Frame.m_ScrollbarThumbRect.w * 0.5f;
	Frame = Container.Update(State, View, 500.0f, 0.0f, Input, Style);
	EXPECT_NEAR(Frame.m_Offset, 300.0f, 1.0f);

	Input.m_MouseDown = false;
	Container.Update(State, View, 500.0f, 0.0f, Input, Style);
	EXPECT_FALSE(Container.ScrollbarDragActive(State));
}
TEST(UiV2ScrollContainer, ClickingScrollbarTrackPagesTowardMouse)
{
	CExScrollState State;
	CExScrollContainer Container;
	CUIRect View;
	View.x = 10.0f;
	View.y = 20.0f;
	View.w = 200.0f;
	View.h = 100.0f;

	SExScrollContainerStyle Style;
	Style.m_ScrollbarWidth = 8.0f;
	Style.m_ScrollbarMargin = 2.0f;
	Style.m_MinThumbHeight = 24.0f;

	SExScrollContainerInput Input;
	Input.m_Hovered = true;
	SExScrollContainerFrame Frame = Container.Update(State, View, 400.0f, 0.0f, Input, Style);
	ASSERT_TRUE(Frame.m_ScrollbarVisible);

	Input.m_MouseY = Frame.m_ScrollbarTrackRect.y + Frame.m_ScrollbarTrackRect.h - 2.0f;
	Input.m_MousePressed = true;
	Input.m_MouseDown = true;
	Input.m_TrackHovered = true;
	Frame = Container.Update(State, View, 400.0f, 0.0f, Input, Style);

	EXPECT_NEAR(Frame.m_Offset, 100.0f, 1e-6f);
	EXPECT_TRUE(Container.ScrollbarDragActive(State));
}
TEST(UiV2ScrollState, ProgrammaticTargetSharesNativeAnimationAndClampsAfterContentShrink)
{
	SExScrollMetrics TallMetrics;
	TallMetrics.m_ViewportSize = 100.0f;
	TallMetrics.m_ContentSize = 600.0f;
	SExScrollMetrics ShortMetrics;
	ShortMetrics.m_ViewportSize = 100.0f;
	ShortMetrics.m_ContentSize = 180.0f;
	SExScrollConfig Config = ExNativeWheelScrollConfig(1.0f, 0.5f);

	CExScrollState State;
	State.ScrollTo(300.0f, TallMetrics, Config);
	EXPECT_TRUE(State.Animating());
	State.Advance(0.25f, TallMetrics, Config);
	EXPECT_GT(State.Offset(), 0.0f);
	EXPECT_LT(State.Offset(), 300.0f);

	State.Advance(0.0f, ShortMetrics, Config);
	EXPECT_NEAR(State.Offset(), ShortMetrics.MaxOffset(), 1e-6f);
	EXPECT_FALSE(State.Animating());
}
TEST(UiV2ScrollState, DeferredProgrammaticTargetUsesFinalContentMetrics)
{
	SExScrollMetrics TallMetrics;
	TallMetrics.m_ViewportSize = 100.0f;
	TallMetrics.m_ContentSize = 600.0f;
	SExScrollMetrics FinalMetrics;
	FinalMetrics.m_ViewportSize = 100.0f;
	FinalMetrics.m_ContentSize = 300.0f;
	const SExScrollConfig Config = ExNativeWheelScrollConfig(1.0f, 0.5f);

	CExScrollState State;
	State.SetOffset(40.0f, TallMetrics, Config);
	State.RequestScrollTo(900.0f);
	State.Advance(0.0f, FinalMetrics, Config);

	EXPECT_TRUE(State.Animating());
	State.Advance(0.5f, FinalMetrics, Config);
	EXPECT_NEAR(State.Offset(), FinalMetrics.MaxOffset(), 1e-6f);
}
TEST(UiV2ScrollState, UserWheelSupersedesDeferredProgrammaticTarget)
{
	SExScrollMetrics Metrics;
	Metrics.m_ViewportSize = 100.0f;
	Metrics.m_ContentSize = 600.0f;
	const SExScrollConfig Config = ExNativeWheelScrollConfig(1.0f, 0.5f);

	CExScrollState State;
	State.SetOffset(100.0f, Metrics, Config);
	State.RequestScrollTo(400.0f);
	State.AddWheelImpulse(-120.0f, Metrics, Config);
	State.Advance(0.0f, Metrics, Config);

	State.Advance(0.5f, Metrics, Config);
	EXPECT_NEAR(State.Offset(), 100.0f + Config.m_WheelScale, 1e-6f);
}
TEST(UiV2ScrollState, NonScrollableResetPreservesActiveThumbGrabUntilRelease)
{
	SExScrollMetrics Metrics;
	Metrics.m_ViewportSize = 100.0f;
	Metrics.m_ContentSize = 500.0f;

	CExScrollState State;
	State.SetOffset(80.0f, Metrics);
	State.BeginThumbDrag(12.0f);
	State.ResetForNonScrollableContent(true);
	EXPECT_NEAR(State.Offset(), 0.0f, 1e-6f);
	EXPECT_TRUE(State.ThumbDragActive());
	EXPECT_NEAR(State.ThumbDragGrabOffset(), 12.0f, 1e-6f);

	State.ResetForNonScrollableContent(false);
	EXPECT_FALSE(State.ThumbDragActive());
	EXPECT_NEAR(State.ThumbDragGrabOffset(), 0.0f, 1e-6f);
}
TEST(UiV2ScrollContainer, PreviewFrameDoesNotCancelActiveScrollbarDrag)
{
	CExScrollState State;
	CExScrollContainer Container;
	CUIRect View;
	View.x = 10.0f;
	View.y = 20.0f;
	View.w = 200.0f;
	View.h = 100.0f;

	SExScrollContainerStyle Style;
	Style.m_ScrollbarWidth = 8.0f;
	Style.m_ScrollbarMargin = 2.0f;
	Style.m_MinThumbHeight = 24.0f;

	SExScrollContainerInput Input;
	Input.m_Hovered = true;
	SExScrollContainerFrame Frame = Container.Update(State, View, 400.0f, 0.0f, Input, Style);
	ASSERT_TRUE(Frame.m_ScrollbarVisible);

	Input.m_MouseY = Frame.m_ScrollbarThumbRect.y + Frame.m_ScrollbarThumbRect.h * 0.5f;
	Input.m_MousePressed = true;
	Input.m_MouseDown = true;
	Input.m_ThumbHovered = true;
	Frame = Container.Update(State, View, 400.0f, 0.0f, Input, Style);
	ASSERT_TRUE(Container.ScrollbarDragActive(State));

	const SExScrollContainerFrame Preview = Container.PreviewFrame(State, View, 400.0f, Style);
	EXPECT_TRUE(Preview.m_ScrollbarVisible);
	EXPECT_TRUE(Container.ScrollbarDragActive(State));

	Input.m_MousePressed = false;
	Input.m_ThumbHovered = false;
	Input.m_MouseY = Frame.m_ScrollbarTrackRect.y + Frame.m_ScrollbarTrackRect.h - Frame.m_ScrollbarThumbRect.h * 0.5f;
	Frame = Container.Update(State, View, 400.0f, 0.0f, Input, Style);
	EXPECT_NEAR(Frame.m_Offset, 300.0f, 1.0f);
}
TEST(UiV2ScrollContainer, DraggingContentMovesOffsetWithPointer)
{
	CExScrollState State;
	CExScrollContainer Container;
	CUIRect View;
	View.x = 10.0f;
	View.y = 20.0f;
	View.w = 200.0f;
	View.h = 100.0f;

	SExScrollContainerInput Input;
	Input.m_Hovered = true;
	Input.m_MouseY = 70.0f;
	Input.m_MousePressed = true;
	Input.m_MouseDown = true;
	Input.m_ContentDragAllowed = true;
	SExScrollContainerFrame Frame = Container.Update(State, View, 400.0f, 0.0f, Input);
	EXPECT_FALSE(Container.ContentDragActive(State));
	EXPECT_NEAR(Frame.m_Offset, 0.0f, 1e-6f);

	Input.m_MousePressed = false;
	Input.m_MouseY = 67.0f;
	Frame = Container.Update(State, View, 400.0f, 0.0f, Input);
	EXPECT_FALSE(Container.ContentDragActive(State));
	EXPECT_NEAR(Frame.m_Offset, 0.0f, 1e-6f);

	Input.m_MouseY = 40.0f;
	Frame = Container.Update(State, View, 400.0f, 0.0f, Input);
	EXPECT_NEAR(Frame.m_Offset, 30.0f, 1e-6f);
	EXPECT_TRUE(Container.ContentDragActive(State));

	Input.m_MouseDown = false;
	Container.Update(State, View, 400.0f, 0.0f, Input);
	EXPECT_FALSE(Container.ContentDragActive(State));
}
TEST(UiV2ScrollContainer, DraggingHorizontalContentUsesPointerX)
{
	CExScrollState State;
	CExScrollContainer Container;
	CUIRect View;
	View.x = 10.0f;
	View.y = 20.0f;
	View.w = 200.0f;
	View.h = 100.0f;

	SExScrollContainerStyle Style;
	Style.m_Axis = EExScrollAxis::HORIZONTAL;

	SExScrollContainerInput Input;
	Input.m_Hovered = true;
	Input.m_MouseX = 80.0f;
	Input.m_MouseY = 70.0f;
	Input.m_MousePressed = true;
	Input.m_MouseDown = true;
	Input.m_ContentDragAllowed = true;
	SExScrollContainerFrame Frame = Container.Update(State, View, 500.0f, 0.0f, Input, Style);
	EXPECT_FALSE(Container.ContentDragActive(State));
	EXPECT_NEAR(Frame.m_Offset, 0.0f, 1e-6f);

	Input.m_MousePressed = false;
	Input.m_MouseX = 76.0f;
	Input.m_MouseY = 30.0f;
	Frame = Container.Update(State, View, 500.0f, 0.0f, Input, Style);
	EXPECT_FALSE(Container.ContentDragActive(State));
	EXPECT_NEAR(Frame.m_Offset, 0.0f, 1e-6f);

	Input.m_MouseX = 40.0f;
	Frame = Container.Update(State, View, 500.0f, 0.0f, Input, Style);
	EXPECT_NEAR(Frame.m_Offset, 40.0f, 1e-6f);
	EXPECT_TRUE(Container.ContentDragActive(State));
	EXPECT_LT(Frame.m_ContentRect.x, View.x);
	EXPECT_NEAR(Frame.m_ContentRect.y, View.y, 1e-6f);

	Input.m_MouseDown = false;
	Container.Update(State, View, 500.0f, 0.0f, Input, Style);
	EXPECT_FALSE(Container.ContentDragActive(State));
}
TEST(UiV2ScrollContainer, ScrollbarDragDoesNotStartContentDrag)
{
	CExScrollState State;
	CExScrollContainer Container;
	CUIRect View;
	View.x = 10.0f;
	View.y = 20.0f;
	View.w = 200.0f;
	View.h = 100.0f;

	SExScrollContainerStyle Style;
	Style.m_ScrollbarWidth = 8.0f;
	Style.m_ScrollbarMargin = 2.0f;
	Style.m_MinThumbHeight = 24.0f;

	SExScrollContainerInput Input;
	Input.m_Hovered = true;
	Input.m_ContentDragAllowed = true;
	SExScrollContainerFrame Frame = Container.Update(State, View, 400.0f, 0.0f, Input, Style);
	ASSERT_TRUE(Frame.m_ScrollbarVisible);

	Input.m_MouseY = Frame.m_ScrollbarThumbRect.y + Frame.m_ScrollbarThumbRect.h * 0.5f;
	Input.m_MousePressed = true;
	Input.m_MouseDown = true;
	Input.m_ThumbHovered = true;
	Container.Update(State, View, 400.0f, 0.0f, Input, Style);

	EXPECT_TRUE(Container.ScrollbarDragActive(State));
	EXPECT_FALSE(Container.ContentDragActive(State));
}
TEST(UiV2ScrollContainer, BlockedContentDragDoesNotMoveOffset)
{
	CExScrollState State;
	CExScrollContainer Container;
	CUIRect View;
	View.x = 10.0f;
	View.y = 20.0f;
	View.w = 200.0f;
	View.h = 100.0f;

	SExScrollContainerInput Input;
	Input.m_Hovered = true;
	Input.m_MouseY = 70.0f;
	Input.m_MousePressed = true;
	Input.m_MouseDown = true;
	Input.m_ContentDragAllowed = true;
	Input.m_ContentDragBlocked = true;
	SExScrollContainerFrame Frame = Container.Update(State, View, 400.0f, 0.0f, Input);

	EXPECT_FALSE(Container.ContentDragActive(State));
	EXPECT_NEAR(Frame.m_Offset, 0.0f, 1e-6f);

	Input.m_MousePressed = false;
	Input.m_MouseY = 40.0f;
	Frame = Container.Update(State, View, 400.0f, 0.0f, Input);
	EXPECT_FALSE(Container.ContentDragActive(State));
	EXPECT_NEAR(Frame.m_Offset, 0.0f, 1e-6f);
}
TEST(UiV2ScrollContainer, BlockedContentDragCancelsPendingCandidate)
{
	CExScrollState State;
	CExScrollContainer Container;
	CUIRect View;
	View.x = 10.0f;
	View.y = 20.0f;
	View.w = 200.0f;
	View.h = 100.0f;

	SExScrollContainerInput Input;
	Input.m_Hovered = true;
	Input.m_MouseY = 70.0f;
	Input.m_MousePressed = true;
	Input.m_MouseDown = true;
	Input.m_ContentDragAllowed = true;
	SExScrollContainerFrame Frame = Container.Update(State, View, 400.0f, 0.0f, Input);
	EXPECT_FALSE(Container.ContentDragActive(State));
	EXPECT_NEAR(Frame.m_Offset, 0.0f, 1e-6f);

	Input.m_MousePressed = false;
	Input.m_ContentDragBlocked = true;
	Input.m_MouseY = 40.0f;
	Frame = Container.Update(State, View, 400.0f, 0.0f, Input);
	EXPECT_FALSE(Container.ContentDragActive(State));
	EXPECT_NEAR(Frame.m_Offset, 0.0f, 1e-6f);

	Input.m_ContentDragBlocked = false;
	Input.m_MouseY = 20.0f;
	Frame = Container.Update(State, View, 400.0f, 0.0f, Input);
	EXPECT_FALSE(Container.ContentDragActive(State));
	EXPECT_NEAR(Frame.m_Offset, 0.0f, 1e-6f);
}

namespace
{
	class CScoreboardInputObserver
	{
	public:
		int m_Count = 0;
		IInput::CEvent m_Event{};
		bool OnInput(const IInput::CEvent &Event)
		{
			++m_Count;
			m_Event = Event;
			return false;
		}
	};
}

TEST(ExScoreboardInput, UnlockedScoreboardForwardsWheelPressAndReleaseToUi)
{
	CScoreboardInputObserver Ui;
	for(const int Key : {KEY_MOUSE_WHEEL_UP, KEY_MOUSE_WHEEL_DOWN})
	{
		for(const int Flags : {IInput::FLAG_PRESS, IInput::FLAG_RELEASE})
		{
			IInput::CEvent Event{};
			Event.m_Key = Key;
			Event.m_Flags = Flags;
			const int PreviousCount = Ui.m_Count;
			EXPECT_TRUE(ExScoreboardUiInput(Ui, true, Event));
			EXPECT_EQ(Ui.m_Count, PreviousCount + 1);
			EXPECT_EQ(Ui.m_Event.m_Key, Key);
			EXPECT_EQ(Ui.m_Event.m_Flags, Flags);
		}
	}
}

TEST(ExScoreboardInput, InactiveOrLockedScoreboardLeavesWheelForGameInput)
{
	CScoreboardInputObserver Ui;
	IInput::CEvent Event{};
	Event.m_Key = KEY_MOUSE_WHEEL_DOWN;
	Event.m_Flags = IInput::FLAG_PRESS;
	EXPECT_FALSE(ExScoreboardUiInput(Ui, false, Event));
	EXPECT_EQ(Ui.m_Count, 0);
	EXPECT_TRUE(ExScoreboardUiInput(Ui, true, Event));
	EXPECT_FALSE(ExScoreboardUiInput(Ui, false, Event));
	EXPECT_EQ(Ui.m_Count, 1);
}

TEST(ExScoreboardScroll, ContentHeightIncludesTeamTextAndModeIcons)
{
	EXPECT_FLOAT_EQ(ScoreboardRowsHeight(17, 0, 0, 20.0f, 0.0f, 8.0f, 12.0f), 340.0f);
	EXPECT_FLOAT_EQ(ScoreboardRowsHeight(17, 2, 1, 20.0f, 0.0f, 8.0f, 12.0f), 360.0f);
	EXPECT_FLOAT_EQ(ScoreboardRowsHeight(17, 17, 17, 20.0f, 0.0f, 8.0f, 12.0f), 544.0f);
}

TEST(ExScoreboardScroll, EmptyAndInconsistentTeamCountsKeepContentHeightBounded)
{
	EXPECT_FLOAT_EQ(ScoreboardRowsHeight(0, 8, 8, 20.0f, 0.0f, 8.0f, 12.0f), 0.0f);
	EXPECT_FLOAT_EQ(ScoreboardRowsHeight(17, -2, 8, 20.0f, 0.0f, 8.0f, 12.0f), 340.0f);
	EXPECT_FLOAT_EQ(ScoreboardRowsHeight(17, 40, 80, 20.0f, 0.0f, 8.0f, 12.0f), 544.0f);
}

TEST(ExScoreboardScroll, SharedListPolicyMovesContentContinuouslyBetweenRows)
{
	SExScrollRequest Request;
	Request.m_Profile = EExScrollProfile::MENU_LIST;
	Request.m_RowExtent = 20.0f;
	Request.m_RowsPerStep = 2;

	// g_Config 在测试里是零初始化，动效等级 0 等于关闭滚动动画，
	// 会让滚轮一档直接落到目标位置。这里显式用生产默认档位（全额动效）。
	const int OldMotionLevel = g_Config.m_ExUiMotionLevel;
	g_Config.m_ExUiMotionLevel = 2;
	const auto Policy = ExResolveScrollPolicy(Request, 1.0f, 0.25f);
	const SExScrollMetrics Metrics{333.0f, ScoreboardRowsHeight(64, 0, 0, 20.0f, 0.0f, 8.0f, 12.0f)};
	CExScrollState State;
	State.AddWheelImpulse(-120.0f, Metrics, Policy.m_Config);
	State.Advance(1.0f / 60.0f, Metrics, Policy.m_Config);
	EXPECT_GT(State.Offset(), 0.0f);
	EXPECT_LT(State.Offset(), Request.m_RowExtent);
	const float FirstOffset = State.Offset();
	State.Advance(1.0f / 60.0f, Metrics, Policy.m_Config);
	EXPECT_GT(State.Offset(), FirstOffset);
	for(int Frame = 0; Frame < 60; ++Frame)
		State.Advance(1.0f / 60.0f, Metrics, Policy.m_Config);
	EXPECT_FLOAT_EQ(State.Offset(), 40.0f);
	EXPECT_FALSE(State.Animating());
	g_Config.m_ExUiMotionLevel = OldMotionLevel;
}

TEST(ExScoreboardScroll, ShrinkingPlayerCountClampsBeforeDrawingAndResetRestoresTop)
{
	const auto Config = ExNativeWheelScrollConfig(1.0f, 0.25f);
	SExScrollMetrics Metrics{333.0f, ScoreboardRowsHeight(64, 0, 0, 20.0f, 0.0f, 8.0f, 12.0f)};
	CExScrollState State;
	State.SetOffset(Metrics.MaxOffset(), Metrics, Config);
	State.AddWheelImpulse(120.0f, Metrics, Config);
	State.Advance(1.0f / 60.0f, Metrics, Config);
	Metrics.m_ContentSize = ScoreboardRowsHeight(17, 0, 0, 20.0f, 0.0f, 8.0f, 12.0f);
	State.Advance(0.0f, Metrics, Config);
	EXPECT_FLOAT_EQ(State.Offset(), Metrics.MaxOffset());
	EXPECT_FALSE(State.Animating());
	State.BeginThumbDrag(3.0f);
	State.Reset();
	EXPECT_FLOAT_EQ(State.Offset(), 0.0f);
	EXPECT_FALSE(State.Animating());
	EXPECT_FALSE(State.ThumbDragActive());
}

TEST(ExScoreboardScroll, ClosingAlphaFadesRailAndEveryThumbStateToZero)
{
	for(const float Alpha : {1.0f, 0.5f, 0.01f, 0.0f})
	{
		SCOPED_TRACE(Alpha);
		CScrollRegionParams Params;
		const CScrollRegionParams Original;
		ExScoreboardScrollAlpha(Params, Alpha);
		EXPECT_FLOAT_EQ(Params.m_RailBgColor.a, Original.m_RailBgColor.a * Alpha);
		EXPECT_FLOAT_EQ(Params.SliderColor(false, false).a, Original.SliderColor(false, false).a * Alpha);
		EXPECT_FLOAT_EQ(Params.SliderColor(false, true).a, Original.SliderColor(false, true).a * Alpha);
		EXPECT_FLOAT_EQ(Params.SliderColor(true, true).a, Original.SliderColor(true, true).a * Alpha);
		EXPECT_FLOAT_EQ(Params.m_SliderColor.r, Original.m_SliderColor.r);
	}
}

TEST(ExScoreboardInput, ReservedShortcutBypassesUiAndAllowsFollowingInput)
{
	CScoreboardInputObserver Ui;
	IInput::CEvent Event{};
	Event.m_Key = KEY_C;
	Event.m_Flags = IInput::FLAG_PRESS;
	EXPECT_FALSE(ExScoreboardUiInput(Ui, true, Event, true));
	EXPECT_EQ(Ui.m_Count, 0);
	Event.m_Key = KEY_MOUSE_1;
	EXPECT_TRUE(ExScoreboardUiInput(Ui, true, Event, false));
	EXPECT_EQ(Ui.m_Count, 1);
}
