#include <generated/protocol.h>

#include <game/client/components/exclient/modes.h>
#include <game/client/components/exclient/weapon_animation.h>

#include <gtest/gtest.h>
#include <test/test.h>

TEST(ExGoresMode, ManualGuideRevealOverridesAutomaticGuideHiding)
{
	EXPECT_TRUE(ShouldHideGoresGuide(true, true, false));
	EXPECT_FALSE(ShouldHideGoresGuide(true, true, true));
	EXPECT_FALSE(ShouldHideGoresGuide(true, false, false));
	EXPECT_FALSE(ShouldHideGoresGuide(false, true, false));
}

TEST(ExGoresMode, DebugRouteDoesNotUseHideGuidesGate)
{
	EXPECT_TRUE(ShouldRenderGoresDebugRoute(true, true, true));
	EXPECT_FALSE(ShouldRenderGoresDebugRoute(false, true, true));
	EXPECT_FALSE(ShouldRenderGoresDebugRoute(true, false, true));
	EXPECT_FALSE(ShouldRenderGoresDebugRoute(true, true, false));
}

TEST(ExGoresMode, MovingWaterTilesRequireAxiomOrGoresContext)
{
	EXPECT_TRUE(ShouldEnableExMovingWaterTiles("Gores", "", "", ""));
	EXPECT_TRUE(ShouldEnableExMovingWaterTiles("", "DDNet Gores", "", ""));
	EXPECT_TRUE(ShouldEnableExMovingWaterTiles("", "", "axiom-cn", ""));
	EXPECT_TRUE(ShouldEnableExMovingWaterTiles("", "", "", "Axiom"));
	EXPECT_FALSE(ShouldEnableExMovingWaterTiles("DDRaceNetwork", "DDNet", "kog", "DDNet"));
	EXPECT_FALSE(ShouldEnableExMovingWaterTiles(nullptr, nullptr, nullptr, nullptr));
}

TEST(ExGoresMode, LinkedFastInputTemporarilyOverridesAndRestoresThePreviousValue)
{
	SExFocusConfigOverrideState State;
	bool Changed = false;
	EXPECT_EQ(ApplyExGoresLinkedConfig(State, true, true, 0, Changed), 1);
	EXPECT_TRUE(Changed);
	EXPECT_EQ(ApplyExGoresLinkedConfig(State, true, true, 1, Changed), 1);
	EXPECT_FALSE(Changed);
	EXPECT_EQ(ApplyExGoresLinkedConfig(State, false, true, 1, Changed), 0);
	EXPECT_TRUE(Changed);
}

TEST(ExGoresMode, LinkedFastInputKeepsManualChangesMadeDuringGores)
{
	SExFocusConfigOverrideState State;
	bool Changed = false;
	EXPECT_EQ(ApplyExGoresLinkedConfig(State, true, true, 0, Changed), 1);
	EXPECT_EQ(ApplyExGoresLinkedConfig(State, true, true, 0, Changed), 0);
	EXPECT_FALSE(Changed);
	EXPECT_EQ(ApplyExGoresLinkedConfig(State, false, true, 0, Changed), 0);
	EXPECT_FALSE(Changed);
}

TEST(ExGoresMode, LinkedFastInputKeepsManualReenableMadeDuringGores)
{
	SExFocusConfigOverrideState State;
	bool Changed = false;
	EXPECT_EQ(ApplyExGoresLinkedConfig(State, true, true, 0, Changed), 1);
	EXPECT_EQ(ApplyExGoresLinkedConfig(State, true, true, 0, Changed), 0);
	EXPECT_EQ(ApplyExGoresLinkedConfig(State, true, true, 1, Changed), 1);
	EXPECT_EQ(ApplyExGoresLinkedConfig(State, false, true, 1, Changed), 1);
	EXPECT_FALSE(Changed);
}

TEST(ExGoresMode, DisablingLinkedFastInputRestoresOnlyAutomaticChanges)
{
	SExFocusConfigOverrideState State;
	bool Changed = false;
	EXPECT_EQ(ApplyExGoresLinkedConfig(State, true, true, 0, Changed), 1);
	EXPECT_EQ(ApplyExGoresLinkedConfig(State, true, false, 1, Changed), 0);
	EXPECT_TRUE(Changed);
}

TEST(ExGoresMode, AutoEnableOnlyRunsOnModeEntryAndRestoresOnExit)
{
	SExFocusConfigOverrideState State;
	bool Changed = false;
	EXPECT_EQ(ApplyExGoresAutoEnableConfig(State, true, false, true, 0, Changed), 1);
	EXPECT_EQ(ApplyExGoresAutoEnableConfig(State, false, false, true, 1, Changed), 1);
	EXPECT_FALSE(Changed);
	EXPECT_EQ(ApplyExGoresAutoEnableConfig(State, false, true, true, 1, Changed), 0);
	EXPECT_TRUE(Changed);
}

TEST(ExGoresMode, AutoEnableRespectsManualDisable)
{
	SExFocusConfigOverrideState State;
	bool Changed = false;
	EXPECT_EQ(ApplyExGoresAutoEnableConfig(State, true, false, true, 0, Changed), 1);
	EXPECT_EQ(ApplyExGoresAutoEnableConfig(State, false, false, true, 0, Changed), 0);
	EXPECT_FALSE(Changed);
	// 用户中途手动关闭后离开 Gores 服务器：仍恢复进入前的值（本来就是关，结果不变）。
	EXPECT_EQ(ApplyExGoresAutoEnableConfig(State, false, true, true, 0, Changed), 0);
	EXPECT_TRUE(Changed);
}

TEST(ExGoresMode, AutoEnableTurnsOffWhenLeavingGameModeEvenAfterManualToggles)
{
	// 自动启用是位置相关的一次性语义：进 Gores 服自动开，离开一律恢复进入前的值，
	// 期间的手动开关（关了又开）不阻止自动关。
	SExFocusConfigOverrideState State;
	bool Changed = false;
	EXPECT_EQ(ApplyExGoresAutoEnableConfig(State, true, false, true, 0, Changed), 1);
	EXPECT_TRUE(Changed);
	EXPECT_EQ(ApplyExGoresAutoEnableConfig(State, false, false, true, 0, Changed), 0);
	EXPECT_FALSE(Changed);
	EXPECT_EQ(ApplyExGoresAutoEnableConfig(State, false, false, true, 1, Changed), 1);
	EXPECT_FALSE(Changed);
	EXPECT_EQ(ApplyExGoresAutoEnableConfig(State, false, true, true, 1, Changed), 0);
	EXPECT_TRUE(Changed);
}

TEST(ExGoresMode, AutoEnableAndFastInputLinkComposeWithoutLockingTheUserToggle)
{
	SExFocusConfigOverrideState GoresState;
	SExFocusConfigOverrideState FastInputState;
	bool GoresChanged = false;
	bool FastInputChanged = false;

	int Gores = ApplyExGoresAutoEnableConfig(GoresState, true, false, true, 0, GoresChanged);
	EXPECT_EQ(Gores, 1);
	EXPECT_TRUE(GoresChanged);
	int FastInput = ApplyExGoresLinkedConfig(FastInputState, Gores != 0, true, 0, FastInputChanged);
	EXPECT_EQ(FastInput, 1);
	EXPECT_TRUE(FastInputChanged);

	// 用户在 Gores 模式中关闭快速输入后，联动层必须放弃恢复责任。
	FastInput = ApplyExGoresLinkedConfig(FastInputState, true, true, 0, FastInputChanged);
	EXPECT_EQ(FastInput, 0);
	EXPECT_FALSE(FastInputChanged);

	Gores = ApplyExGoresAutoEnableConfig(GoresState, false, true, true, Gores, GoresChanged);
	EXPECT_EQ(Gores, 0);
	EXPECT_TRUE(GoresChanged);
	FastInput = ApplyExGoresLinkedConfig(FastInputState, false, true, FastInput, FastInputChanged);
	EXPECT_EQ(FastInput, 0);
	EXPECT_FALSE(FastInputChanged);
}

TEST(ExGoresMode, DisconnectResetRestoresAutomaticValuesAndClearsState)
{
	SExFocusConfigOverrideState State;
	bool Changed = false;
	EXPECT_EQ(ApplyExGoresLinkedConfig(State, true, true, 0, Changed), 1);

	EXPECT_EQ(ResetExConfigOverride(State, 1, 1, Changed), 0);
	EXPECT_TRUE(Changed);
	EXPECT_FALSE(State.m_WasActive);
	EXPECT_FALSE(State.m_AutoChangedValue);
}

TEST(ExGoresMode, DisconnectResetDoesNotOverwriteUserValue)
{
	SExFocusConfigOverrideState State;
	bool Changed = false;
	EXPECT_EQ(ApplyExGoresLinkedConfig(State, true, true, 0, Changed), 1);

	EXPECT_EQ(ResetExConfigOverride(State, 0, 1, Changed), 0);
	EXPECT_FALSE(Changed);
	EXPECT_FALSE(State.m_WasActive);
	EXPECT_FALSE(State.m_AutoChangedValue);
}

TEST(ExGoresMode, DummyHammerIsClearedOnceOnGoresEntry)
{
	// 进入 Gores 模式的那一帧按选项一次性关闭分身锤；期间帧不接管，用户改值即释放接管。
	SExFocusConfigOverrideState State;
	bool Changed = false;
	EXPECT_EQ(ApplyExGoresDummyHammerConfig(State, true, false, true, 1, Changed), 0);
	EXPECT_TRUE(Changed);

	// 用户重新打开：保持打开，接管随之释放，退出 Gores 模式时不再恢复。
	EXPECT_EQ(ApplyExGoresDummyHammerConfig(State, false, false, true, 1, Changed), 1);
	EXPECT_FALSE(Changed);
	EXPECT_EQ(ApplyExGoresDummyHammerConfig(State, false, true, true, 1, Changed), 1);
	EXPECT_FALSE(Changed);

	// 已经关闭时不重复写入；未开启该选项时不干预。
	EXPECT_EQ(ApplyExGoresDummyHammerConfig(State, true, false, true, 0, Changed), 0);
	EXPECT_FALSE(Changed);
	EXPECT_EQ(ApplyExGoresDummyHammerConfig(State, true, false, false, 1, Changed), 1);
	EXPECT_FALSE(Changed);
}

TEST(ExGoresMode, DummyHammerRestoresWhenLeavingGoresMode)
{
	// 接管未被用户动过：退出 Gores 模式恢复进入前的值，并可再次进入/退出。
	SExFocusConfigOverrideState State;
	bool Changed = false;
	EXPECT_EQ(ApplyExGoresDummyHammerConfig(State, true, false, true, 1, Changed), 0);
	EXPECT_TRUE(Changed);
	EXPECT_EQ(ApplyExGoresDummyHammerConfig(State, false, true, true, 0, Changed), 1);
	EXPECT_TRUE(Changed);
	EXPECT_EQ(ApplyExGoresDummyHammerConfig(State, true, false, true, 1, Changed), 0);
	EXPECT_TRUE(Changed);
	EXPECT_EQ(ApplyExGoresDummyHammerConfig(State, false, true, true, 0, Changed), 1);
	EXPECT_TRUE(Changed);
}

TEST(ExGoresMode, HammerSwitchAnimationCanBeSkipped)
{
	// 只有选项开启、Gores 武器循环确实接管武器、并且这次切换涉及锤子时才跳过动画。
	EXPECT_TRUE(ExShouldSkipGoresHammerSwitchAnimation(true, true, WEAPON_GUN, WEAPON_HAMMER));
	EXPECT_TRUE(ExShouldSkipGoresHammerSwitchAnimation(true, true, WEAPON_HAMMER, WEAPON_GUN));
	EXPECT_FALSE(ExShouldSkipGoresHammerSwitchAnimation(true, true, WEAPON_GUN, WEAPON_LASER));
	EXPECT_FALSE(ExShouldSkipGoresHammerSwitchAnimation(false, true, WEAPON_GUN, WEAPON_HAMMER));
	EXPECT_FALSE(ExShouldSkipGoresHammerSwitchAnimation(true, false, WEAPON_GUN, WEAPON_HAMMER));
	// 首次观察到该玩家时上一次武器为 -1：切到锤子仍算涉及锤子，切到别的武器不算。
	EXPECT_TRUE(ExShouldSkipGoresHammerSwitchAnimation(true, true, -1, WEAPON_HAMMER));
	EXPECT_FALSE(ExShouldSkipGoresHammerSwitchAnimation(true, true, -1, WEAPON_GUN));
}

TEST(ExGoresMode, HammerWakeupRequiresHeldHammerAndExternalWakeup)
{
	EXPECT_TRUE(ShouldTriggerExGoresHammerWakeup(true, true, true));
	EXPECT_FALSE(ShouldTriggerExGoresHammerWakeup(false, true, true));
	EXPECT_FALSE(ShouldTriggerExGoresHammerWakeup(true, false, true));
	EXPECT_FALSE(ShouldTriggerExGoresHammerWakeup(true, true, false));
}

TEST(ExGoresMode, KeepsHammerRequestWhileFrozen)
{
	EXPECT_TRUE(ShouldKeepExGoresHammerInFreeze(true, true, true));
	EXPECT_FALSE(ShouldKeepExGoresHammerInFreeze(false, true, true));
	EXPECT_FALSE(ShouldKeepExGoresHammerInFreeze(true, false, true));
	EXPECT_FALSE(ShouldKeepExGoresHammerInFreeze(true, true, false));
}

TEST(ExGoresMode, HammerWakeupFireStateCreatesNewPressWhileHeld)
{
	EXPECT_EQ(ExGoresHammerWakeupFireState(0), 1);
	EXPECT_EQ(ExGoresHammerWakeupFireState(1), 3);
	EXPECT_EQ(ExGoresHammerWakeupFireState(2), 3);
	EXPECT_EQ(ExGoresHammerWakeupFireState(3), 5);
}

TEST(ExGoresMode, HammerWakeupReleaseClearsOnlyPendingAutomaticPress)
{
	EXPECT_TRUE(ShouldReleaseExGoresHammerWakeupFire(true, 1));
	EXPECT_TRUE(ShouldReleaseExGoresHammerWakeupFire(true, 3));
	EXPECT_FALSE(ShouldReleaseExGoresHammerWakeupFire(false, 1));
	EXPECT_FALSE(ShouldReleaseExGoresHammerWakeupFire(true, 2));
	EXPECT_EQ(ExGoresHammerWakeupReleaseFireState(1), 2);
	EXPECT_EQ(ExGoresHammerWakeupReleaseFireState(3), 4);
}

TEST(ExGoresMode, RestoreWeaponAfterHammerUsesRecordedWeapon)
{
	EXPECT_EQ(GoresRestoreWeaponAfterHammer(WEAPON_LASER, true), WEAPON_LASER);
	EXPECT_EQ(GoresRestoreWeaponAfterHammer(WEAPON_GRENADE, true), WEAPON_GRENADE);
	EXPECT_EQ(GoresRestoreWeaponAfterHammer(WEAPON_GUN, false), WEAPON_GUN);
}

TEST(ExGoresMode, FireKeydownPulseRequiresActiveCycleAndNonHammerWeapon)
{
	EXPECT_TRUE(ShouldPulseGoresHammerOnFire(true, true, false, false));
	EXPECT_FALSE(ShouldPulseGoresHammerOnFire(false, true, false, false));
	EXPECT_FALSE(ShouldPulseGoresHammerOnFire(true, false, false, false));
	EXPECT_FALSE(ShouldPulseGoresHammerOnFire(true, true, true, false));
	EXPECT_FALSE(ShouldPulseGoresHammerOnFire(true, true, false, true));
}

TEST(ExGoresMode, RestoresRecordedWeaponEvenWhenTwoWeaponCycleIsInactive)
{
	EXPECT_TRUE(ShouldRestoreGoresWeaponAfterHammer(true, true));
	EXPECT_FALSE(ShouldRestoreGoresWeaponAfterHammer(false, true));
	EXPECT_FALSE(ShouldRestoreGoresWeaponAfterHammer(true, false));
}

TEST(ExGoresMode, BudgetedWorkConsumesAtMostBudget)
{
	int Cursor = 0;
	EXPECT_TRUE(ConsumeExBudgetedWork(Cursor, 10, 3));
	EXPECT_EQ(Cursor, 3);
	EXPECT_TRUE(ConsumeExBudgetedWork(Cursor, 10, 4));
	EXPECT_EQ(Cursor, 7);
	EXPECT_FALSE(ConsumeExBudgetedWork(Cursor, 10, 8));
	EXPECT_EQ(Cursor, 10);
}

TEST(ExGoresMode, BudgetedWorkDoesNotAdvanceWithoutPositiveBudget)
{
	int Cursor = 2;
	EXPECT_TRUE(ConsumeExBudgetedWork(Cursor, 5, 0));
	EXPECT_EQ(Cursor, 2);
	EXPECT_TRUE(ConsumeExBudgetedWork(Cursor, 5, -4));
	EXPECT_EQ(Cursor, 2);
	EXPECT_FALSE(ConsumeExBudgetedWork(Cursor, 2, 10));
}
