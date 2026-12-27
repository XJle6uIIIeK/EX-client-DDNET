#include <game/client/components/exclient/practice_rescue.h>

#include <gtest/gtest.h>

TEST(ExPracticeRescue, GroundedAndNotFrozenAllowsSavingARescuePoint)
{
	EXPECT_TRUE(ExPracticeCanSetRescuePoint(false, false, true, false));
}

TEST(ExPracticeRescue, FreezeZoneBlocksSavingARescuePoint)
{
	EXPECT_FALSE(ExPracticeCanSetRescuePoint(true, false, true, false));
}

TEST(ExPracticeRescue, DeepFreezeBlocksSavingARescuePoint)
{
	EXPECT_FALSE(ExPracticeCanSetRescuePoint(false, true, true, false));
}

TEST(ExPracticeRescue, AirborneTeeCannotSaveARescuePoint)
{
	EXPECT_FALSE(ExPracticeCanSetRescuePoint(false, false, false, false));
}

TEST(ExPracticeRescue, FreezePickupRangeBlocksSavingARescuePoint)
{
	EXPECT_FALSE(ExPracticeCanSetRescuePoint(false, false, true, true));
}

TEST(ExPracticeRescue, FrozenOutsideFreezeTileStillBlocksRescueRefresh)
{
	// 水里/冻结后落到普通地面：m_IsInFreeze 可能已经为 false，但只要冻结计时
	// 还在，就不能把救援点覆盖到水里，否则 /r 只会原地解冻。
	EXPECT_TRUE(ExPracticeIsFrozenForRescue(50, false, false, 0));
	EXPECT_FALSE(ExPracticeCanRefreshRescuePoint(true, false, false, true, false));
}

TEST(ExPracticeRescue, NonFrozenSafeGroundKeepsRefreshingTheRescuePoint)
{
	EXPECT_FALSE(ExPracticeIsFrozenForRescue(0, false, false, 0));
	EXPECT_TRUE(ExPracticeCanRefreshRescuePoint(false, false, false, true, false));
}

TEST(ExPracticeRescue, DeepLiveAndFreezeEndStatesAllBlockRescueRefresh)
{
	EXPECT_TRUE(ExPracticeIsFrozenForRescue(0, true, false, 0));
	EXPECT_TRUE(ExPracticeIsFrozenForRescue(0, false, true, 0));
	EXPECT_TRUE(ExPracticeIsFrozenForRescue(0, false, false, -1));
	EXPECT_FALSE(ExPracticeCanRefreshRescuePoint(true, false, true, true, false));
	EXPECT_FALSE(ExPracticeCanRefreshRescuePoint(true, false, false, true, false));
}

TEST(ExPracticeRescue, FirstSafeGroundSeedsTheRescuePoint)
{
	const SExPracticeRescueRefreshPlan Plan = ExPlanPracticeRescueRefresh(true, false, false);
	EXPECT_TRUE(Plan.m_CaptureGround);
	EXPECT_TRUE(Plan.m_SeedRescue);
	EXPECT_FALSE(Plan.m_PromoteGround);
}

TEST(ExPracticeRescue, StandingOnANewPlatformDoesNotOverwriteTheRescuePoint)
{
	// 已经站在新平台上：只更新待定点，不覆盖 /r 的“上一个平台”。
	const SExPracticeRescueRefreshPlan Plan = ExPlanPracticeRescueRefresh(true, true, true);
	EXPECT_TRUE(Plan.m_CaptureGround);
	EXPECT_FALSE(Plan.m_SeedRescue);
	EXPECT_FALSE(Plan.m_PromoteGround);
}

TEST(ExPracticeRescue, LeavingGroundPromotesThePreviousPlatform)
{
	const SExPracticeRescueRefreshPlan JumpOff = ExPlanPracticeRescueRefresh(false, true, true);
	EXPECT_FALSE(JumpOff.m_CaptureGround);
	EXPECT_FALSE(JumpOff.m_SeedRescue);
	EXPECT_TRUE(JumpOff.m_PromoteGround);

	const SExPracticeRescueRefreshPlan AlreadyAirborne = ExPlanPracticeRescueRefresh(false, false, true);
	EXPECT_FALSE(AlreadyAirborne.m_PromoteGround);
}

TEST(ExPracticeRescue, CollisionBoxCatchesWaterThatOnlyTouchesTheBody)
{
	// 水面只在中心上方：只看中心会漏掉，碰撞盒上沿必须命中水体。
	auto IsWaterAboveCenter = [](vec2 Pos) { return Pos.y <= -5.0f; };
	EXPECT_FALSE(IsWaterAboveCenter(vec2(0.0f, 0.0f)));
	EXPECT_TRUE(ExPracticeBoxTouchesPenaltyVolume(vec2(0.0f, 0.0f), 28.0f, IsWaterAboveCenter));
	EXPECT_FALSE(ExPracticeBoxTouchesPenaltyVolume(vec2(0.0f, 100.0f), 28.0f, IsWaterAboveCenter));
}

TEST(ExPracticeRescue, AutoModeTeleportsToTheSavedPoint)
{
	const SExPracticeRescueDecision Decision = ExEvaluatePracticeRescue(false, false, true, false);
	EXPECT_FALSE(Decision.m_SavePoint);
	EXPECT_TRUE(Decision.m_Teleport);
}

TEST(ExPracticeRescue, AutoModeDoesNothingWithoutASavedPoint)
{
	const SExPracticeRescueDecision Decision = ExEvaluatePracticeRescue(false, false, false, false);
	EXPECT_FALSE(Decision.m_SavePoint);
	EXPECT_FALSE(Decision.m_Teleport);
}

TEST(ExPracticeRescue, AutoModeDoesNotTeleportWhileSuperOrInvincible)
{
	const SExPracticeRescueDecision Decision = ExEvaluatePracticeRescue(false, false, true, true);
	EXPECT_FALSE(Decision.m_SavePoint);
	EXPECT_FALSE(Decision.m_Teleport);
}

TEST(ExPracticeRescue, ManualModeSavesInPlaceInsteadOfTeleporting)
{
	const SExPracticeRescueDecision Decision = ExEvaluatePracticeRescue(true, true, true, false);
	EXPECT_TRUE(Decision.m_SavePoint);
	EXPECT_FALSE(Decision.m_Teleport);
}

TEST(ExPracticeRescue, ManualModeStillSavesWhileTeleportIsBlocked)
{
	const SExPracticeRescueDecision Decision = ExEvaluatePracticeRescue(true, true, true, true);
	EXPECT_TRUE(Decision.m_SavePoint);
	EXPECT_FALSE(Decision.m_Teleport);
}

TEST(ExPracticeRescue, ManualModeTeleportsWhenItCannotSetAndAPointExists)
{
	const SExPracticeRescueDecision Decision = ExEvaluatePracticeRescue(true, false, true, false);
	EXPECT_FALSE(Decision.m_SavePoint);
	EXPECT_TRUE(Decision.m_Teleport);
}

TEST(ExPracticeRescue, ManualModeDoesNothingWhenItCannotSetAndHasNoPoint)
{
	const SExPracticeRescueDecision Decision = ExEvaluatePracticeRescue(true, false, false, false);
	EXPECT_FALSE(Decision.m_SavePoint);
	EXPECT_FALSE(Decision.m_Teleport);
}

TEST(ExPracticeRescue, ManualModeDoesNotTeleportWhileSuperOrInvincible)
{
	const SExPracticeRescueDecision Decision = ExEvaluatePracticeRescue(true, false, true, true);
	EXPECT_FALSE(Decision.m_SavePoint);
	EXPECT_FALSE(Decision.m_Teleport);
}

TEST(ExPracticeRescue, CoreSnapshotRestoresTheSavedTeeState)
{
	CCharacterCore Source{};
	Source.m_Pos = vec2(320.0f, 640.0f);
	Source.m_ActiveWeapon = WEAPON_LASER;
	Source.m_aWeapons[WEAPON_LASER].m_Got = true;
	Source.m_aWeapons[WEAPON_LASER].m_Ammocost = 12;
	Source.m_aWeapons[WEAPON_LASER].m_AmmoRegenStart = 7;
	Source.m_Jumps = 3;
	Source.m_Jumped = 1;
	Source.m_JumpedTotal = 2;
	Source.m_Jetpack = true;
	Source.m_EndlessHook = true;
	Source.m_DeepFrozen = true;
	Source.m_LiveFrozen = true;
	Source.m_HammerHitDisabled = true;
	Source.m_HasTelegunGun = true;

	SExPracticeSavedTee Tee;
	ExCapturePracticeRescueCore(Source, 1000, Tee);

	CCharacterCore Target{};
	ExApplyPracticeRescueCore(Target, 1000, Tee);

	EXPECT_EQ(Target.m_Pos, Source.m_Pos);
	EXPECT_EQ(Target.m_ActiveWeapon, WEAPON_LASER);
	EXPECT_TRUE(Target.m_aWeapons[WEAPON_LASER].m_Got);
	EXPECT_EQ(Target.m_aWeapons[WEAPON_LASER].m_Ammocost, 12);
	EXPECT_EQ(Target.m_aWeapons[WEAPON_LASER].m_AmmoRegenStart, 7);
	EXPECT_EQ(Target.m_aWeapons[WEAPON_LASER].m_Ammo, -1);
	EXPECT_EQ(Target.m_Jumps, 3);
	EXPECT_EQ(Target.m_Jumped, 1);
	EXPECT_EQ(Target.m_JumpedTotal, 2);
	EXPECT_TRUE(Target.m_Jetpack);
	EXPECT_TRUE(Target.m_EndlessHook);
	EXPECT_TRUE(Target.m_DeepFrozen);
	EXPECT_TRUE(Target.m_LiveFrozen);
	EXPECT_TRUE(Target.m_HammerHitDisabled);
	EXPECT_TRUE(Target.m_HasTelegunGun);
}

TEST(ExPracticeRescue, RestoringDropsWeaponsPickedUpAfterTheSnapshot)
{
	CCharacterCore Source{};
	Source.m_ActiveWeapon = WEAPON_HAMMER;
	Source.m_aWeapons[WEAPON_HAMMER].m_Got = true;

	SExPracticeSavedTee Tee;
	ExCapturePracticeRescueCore(Source, 1000, Tee);

	CCharacterCore Target{};
	Target.m_ActiveWeapon = WEAPON_LASER;
	Target.m_aWeapons[WEAPON_LASER].m_Got = true;
	ExApplyPracticeRescueCore(Target, 1000, Tee);

	EXPECT_TRUE(Target.m_aWeapons[WEAPON_HAMMER].m_Got);
	EXPECT_FALSE(Target.m_aWeapons[WEAPON_LASER].m_Got);
	EXPECT_EQ(Target.m_ActiveWeapon, WEAPON_HAMMER);
}

TEST(ExPracticeRescue, RestoringClearsVelocityHookAndPendingEvents)
{
	CCharacterCore Source{};
	Source.m_Pos = vec2(10.0f, 20.0f);

	SExPracticeSavedTee Tee;
	ExCapturePracticeRescueCore(Source, 100, Tee);

	CCharacterCore Target{};
	Target.m_Vel = vec2(9.0f, 9.0f);
	Target.m_HookState = HOOK_GRABBED;
	Target.m_NewHook = true;
	Target.m_TriggeredEvents = COREEVENT_HOOK_ATTACH_PLAYER;
	ExApplyPracticeRescueCore(Target, 100, Tee);

	EXPECT_EQ(Target.m_Vel, vec2(0.0f, 0.0f));
	EXPECT_EQ(Target.m_HookState, HOOK_IDLE);
	EXPECT_FALSE(Target.m_NewHook);
	EXPECT_EQ(Target.HookedPlayer(), -1);
	EXPECT_TRUE(Target.m_AttachedPlayers.empty());
	EXPECT_EQ(Target.m_TriggeredEvents, 0);
}

TEST(ExPracticeRescue, NinjaActivationKeepsItsRemainingDuration)
{
	CCharacterCore Source{};
	Source.m_Ninja.m_ActivationTick = 900;
	Source.m_Ninja.m_CurrentMoveTime = 12;

	SExPracticeSavedTee Tee;
	ExCapturePracticeRescueCore(Source, 1000, Tee);

	CCharacterCore Target{};
	ExApplyPracticeRescueCore(Target, 1050, Tee);

	// 保存时还剩 100 tick，50 tick 之后再使用仍然剩 100 tick。
	EXPECT_EQ(Target.m_Ninja.m_ActivationTick, 950);
	EXPECT_EQ(Target.m_Ninja.m_CurrentMoveTime, 12);
}

TEST(ExPracticeRescue, FreezeStartKeepsItsRemainingDuration)
{
	CCharacterCore Source{};
	Source.m_FreezeStart = 960;

	SExPracticeSavedTee Tee;
	ExCapturePracticeRescueCore(Source, 1000, Tee);

	CCharacterCore Target{};
	ExApplyPracticeRescueCore(Target, 1020, Tee);

	EXPECT_EQ(Target.m_FreezeStart, 980);
}

TEST(ExPracticeRescue, RestoringClearsTheStaleDeepFreezeRenderState)
{
	// 救援点只能在家园以外的安全状态下保存，所以恢复后必须回到"未冻结"。
	// FreezeEnd 是渲染层判断冻结皮肤的依据（-1 = 深冻），服务端不保存它，
	// 恢复时必须现算，否则 /deep 后 /r 会留下"能动却画成冻结"的状态。
	CCharacterCore Source{};
	Source.m_Pos = vec2(10.0f, 20.0f);

	SExPracticeSavedTee Tee;
	ExCapturePracticeRescueCore(Source, 100, Tee);

	CCharacterCore Target{};
	Target.m_DeepFrozen = true;
	Target.m_FreezeStart = 90;
	Target.m_FreezeEnd = -1;
	ExApplyPracticeRescueCore(Target, 200, Tee);

	EXPECT_FALSE(Target.m_DeepFrozen);
	EXPECT_EQ(Target.m_FreezeStart, 0);
	EXPECT_EQ(Target.m_FreezeEnd, 0);
}

TEST(ExPracticeRescue, RestoringUsesTheRemainingFreezeDurationForFreezeEnd)
{
	SExPracticeSavedTee Tee;
	Tee.m_Valid = true;
	Tee.m_FreezeTime = 60;

	CCharacterCore Target{};
	Target.m_FreezeEnd = 0;
	ExApplyPracticeRescueCore(Target, 200, Tee);

	EXPECT_EQ(Target.m_FreezeEnd, 260);
}

TEST(ExDuoPracticeRescue, FiresOnlyAfterMoreThanOneHundredSharedFrozenTicks)
{
	CExDuoPracticeRescue Rescue;
	EXPECT_FALSE(Rescue.Observe(50, false));
	EXPECT_FALSE(Rescue.Observe(200, true));
	EXPECT_FALSE(Rescue.Observe(300, true));
	EXPECT_TRUE(Rescue.Observe(301, true));
	EXPECT_FALSE(Rescue.Observe(301, true));
	EXPECT_FALSE(Rescue.Observe(600, true));
	EXPECT_FALSE(Rescue.Observe(601, false));
	EXPECT_FALSE(Rescue.Observe(602, true));
	EXPECT_TRUE(Rescue.Observe(704, true));
}

TEST(ExDuoPracticeRescue, InterruptionOrNewPracticeSessionDiscardsElapsedTicks)
{
	CExDuoPracticeRescue Rescue;
	EXPECT_FALSE(Rescue.Observe(1, true));
	EXPECT_FALSE(Rescue.Observe(100, false));
	EXPECT_FALSE(Rescue.Observe(102, true));
	EXPECT_FALSE(Rescue.Observe(200, true));
	Rescue.Reset();
	EXPECT_FALSE(Rescue.Observe(204, true));
	EXPECT_FALSE(Rescue.Observe(304, true));
	EXPECT_TRUE(Rescue.Observe(305, true));
}

TEST(ExDuoPracticeRescue, TemporaryIneligibilityBreaksTimingButDoesNotRearm)
{
	CExDuoPracticeRescue Rescue;
	EXPECT_FALSE(Rescue.Observe(10, true));
	Rescue.Suspend();
	EXPECT_FALSE(Rescue.Observe(120, true));
	EXPECT_TRUE(Rescue.Observe(221, true));
	Rescue.Suspend();
	EXPECT_FALSE(Rescue.Observe(400, true));
	EXPECT_FALSE(Rescue.Observe(501, true));
	EXPECT_FALSE(Rescue.Observe(502, false));
	EXPECT_FALSE(Rescue.Observe(503, true));
	EXPECT_TRUE(Rescue.Observe(604, true));
}

TEST(ExDuoPracticeRescue, ClockRollbackCannotCarryElapsedTimeOrRepeatRescue)
{
	CExDuoPracticeRescue Rescue;
	EXPECT_FALSE(Rescue.Observe(100, true));
	EXPECT_FALSE(Rescue.Observe(160, true));
	EXPECT_FALSE(Rescue.Observe(140, true));
	EXPECT_FALSE(Rescue.Observe(201, true));
	EXPECT_TRUE(Rescue.Observe(241, true));
	EXPECT_FALSE(Rescue.Observe(210, true));
	EXPECT_FALSE(Rescue.Observe(400, true));
}

TEST(ExDuoPracticeRescue, RequiresExactlyTheTwoLocalPlayersInOneTeam)
{
	CTeamsCore Teams;
	CNetObj_PlayerInfo Player{};
	const CNetObj_PlayerInfo *apPlayers[MAX_CLIENTS]{};
	apPlayers[1] = apPlayers[2] = &Player;
	Teams.Team(1, 3);
	Teams.Team(2, TEAM_FLOCK);
	EXPECT_FALSE(ExIsDuoPracticeTeam(Teams, apPlayers, 1, -1));
	EXPECT_FALSE(ExIsDuoPracticeTeam(Teams, apPlayers, 1, 1));
	EXPECT_FALSE(ExIsDuoPracticeTeam(Teams, apPlayers, 1, 2));
	Teams.Team(2, 3);
	EXPECT_TRUE(ExIsDuoPracticeTeam(Teams, apPlayers, 1, 2));
	apPlayers[4] = &Player;
	Teams.Team(4, 3);
	EXPECT_FALSE(ExIsDuoPracticeTeam(Teams, apPlayers, 1, 2));
	Teams.Team(4, 4);
	EXPECT_TRUE(ExIsDuoPracticeTeam(Teams, apPlayers, 1, 2));
	apPlayers[2] = nullptr;
	EXPECT_FALSE(ExIsDuoPracticeTeam(Teams, apPlayers, 1, 2));
}

TEST(ExDuoPracticeRescue, ServerNeedsPracticeFlagAndActualFreeze)
{
	CNetObj_DDNetCharacter Character{};
	Character.m_FreezeEnd = 120;
	EXPECT_FALSE(ExIsFrozenPracticeTee(Character));
	Character.m_Flags = CHARACTERFLAG_PRACTICE_MODE;
	EXPECT_TRUE(ExIsFrozenPracticeTee(Character));
	Character.m_FreezeEnd = -1;
	EXPECT_TRUE(ExIsFrozenPracticeTee(Character));
	Character.m_FreezeEnd = 0;
	Character.m_Flags |= CHARACTERFLAG_IN_FREEZE;
	EXPECT_FALSE(ExIsFrozenPracticeTee(Character));
	Character.m_Flags |= CHARACTERFLAG_MOVEMENTS_DISABLED;
	EXPECT_TRUE(ExIsFrozenPracticeTee(Character));
}
