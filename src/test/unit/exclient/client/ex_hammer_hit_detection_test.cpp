#include <game/client/components/menus.h>
#include <game/client/prediction/gameworld.h>
// 请抬头享受阳光｜日子很好 我很我---------致咩子
#include <engine/shared/protocol.h>

#include <generated/protocol.h>

#include <game/client/components/exclient/hammer_hit_detection.h>
#include <game/teamscore.h>

#include <gtest/gtest.h>

namespace
{
	SExHammerAttackSample Attack(int ClientId, int AttackTick, vec2 Pos, vec2 Direction, int Team = 1, int Weapon = WEAPON_HAMMER)
	{
		SExHammerAttackSample Sample;
		Sample.m_ClientId = ClientId;
		Sample.m_AttackTick = AttackTick;
		Sample.m_Weapon = Weapon;
		Sample.m_PrevPos = Pos;
		Sample.m_CurPos = Pos;
		Sample.m_Direction = Direction;
		Sample.m_DDTeam = Team;
		return Sample;
	}

	SExHammerTargetSample Target(int ClientId, vec2 PrevPos, vec2 CurPos, int Team = 1)
	{
		SExHammerTargetSample Sample;
		Sample.m_ClientId = ClientId;
		Sample.m_PrevPos = PrevPos;
		Sample.m_CurPos = CurPos;
		Sample.m_DDTeam = Team;
		return Sample;
	}

	SExHammerHitRecord Hit(int AttackerId, int TargetId, int Tick, int Ordinal, int Connection = 0, bool TargetWoke = false)
	{
		return {AttackerId, TargetId, Tick, Ordinal, vec2((float)Ordinal, 0.0f), Connection, TargetWoke};
	}
}

TEST(ExHammerHitDetection, KeepsAttackerUnknownWhenMultipleHammerCentersArePhysicallyPossible)
{
	const SExHammerAttackSample aAttacks[] = {
		Attack(1, 100, vec2(0.0f, 0.0f), vec2(1.0f, 0.0f)),
		Attack(2, 100, vec2(30.0f, 0.0f), vec2(-1.0f, 0.0f)),
	};
	const SExHammerTargetSample aTargets[] = {Target(3, vec2(35.0f, 0.0f), vec2(45.0f, 0.0f))};

	const SExHammerHitMatch Match = ExMatchHammerHitEvent(vec2(21.0f, 0.0f), 100, aAttacks, 2, aTargets, 1);
	EXPECT_EQ(Match.m_AttackerId, -1);
	EXPECT_EQ(Match.m_TargetId, 3);
}

TEST(ExHammerHitDetection, UsesCollisionCompatibilityToResolveTheOnlyPossiblePair)
{
	const SExHammerAttackSample aAttacks[] = {
		Attack(1, 100, vec2(0.0f, 0.0f), vec2(1.0f, 0.0f), 1),
		Attack(2, 100, vec2(30.0f, 0.0f), vec2(-1.0f, 0.0f), 2),
	};
	const SExHammerTargetSample TargetSample = Target(3, vec2(35.0f, 0.0f), vec2(45.0f, 0.0f), 1);
	const SExHammerHitMatch Match = ExMatchHammerHitEvent(vec2(21.0f, 0.0f), 100, aAttacks, 2, &TargetSample, 1);
	EXPECT_EQ(Match.m_AttackerId, 1);
	EXPECT_EQ(Match.m_TargetId, 3);
}

TEST(ExHammerHitDetection, KeepsOnlyCommonIdsWhenPairsAreAmbiguous)
{
	const SExHammerAttackSample aAttacks[] = {
		Attack(1, 100, vec2(0.0f, 0.0f), vec2(1.0f, 0.0f)),
		Attack(2, 100, vec2(42.0f, 0.0f), vec2(-1.0f, 0.0f)),
	};
	const SExHammerTargetSample TargetSample = Target(3, vec2(21.0f, 0.0f), vec2(21.0f, 0.0f));

	const SExHammerHitMatch Match = ExMatchHammerHitEvent(vec2(21.0f, 0.0f), 100, aAttacks, 2, &TargetSample, 1);
	EXPECT_EQ(Match.m_AttackerId, -1);
	EXPECT_EQ(Match.m_TargetId, 3);
}

TEST(ExHammerHitDetection, RejectsStaleNonHammerAndHitDisabledAttacks)
{
	SExHammerAttackSample Disabled = Attack(3, 100, vec2(0.0f, 0.0f), vec2(1.0f, 0.0f));
	Disabled.m_HammerHitEnabled = false;
	const SExHammerAttackSample aAttacks[] = {
		// 事件缓冲跨快照后最多晚 3 tick 送达（实机日志证实 Age=2 常见），更旧的拒绝。
		Attack(1, 96, vec2(0.0f, 0.0f), vec2(1.0f, 0.0f)),
		Attack(2, 100, vec2(0.0f, 0.0f), vec2(1.0f, 0.0f), 1, WEAPON_GUN),
		Disabled,
	};
	const SExHammerTargetSample TargetSample = Target(4, vec2(21.0f, 0.0f), vec2(21.0f, 0.0f));

	const SExHammerHitMatch Match = ExMatchHammerHitEvent(vec2(21.0f, 0.0f), 100, aAttacks, 3, &TargetSample, 1);
	EXPECT_EQ(Match.m_AttackerId, -1);
}

TEST(ExHammerHitDetection, AcceptsAttackDeliveredAcrossSnapshotBoundaries)
{
	// 快照 tick 落后挥锤 tick 2-3 tick 时攻击者仍可被推断（实机数据：Age=2 常见）。
	const SExHammerAttackSample aAttacks[] = {
		Attack(1, 97, vec2(0.0f, 0.0f), vec2(1.0f, 0.0f)),
		Attack(2, 98, vec2(0.0f, 0.0f), vec2(1.0f, 0.0f)),
	};
	const SExHammerTargetSample TargetSample = Target(4, vec2(21.0f, 0.0f), vec2(21.0f, 0.0f));

	const SExHammerHitMatch Match = ExMatchHammerHitEvent(vec2(21.0f, 0.0f), 100, aAttacks, 2, &TargetSample, 1);
	EXPECT_EQ(Match.m_AttackerId, -1); // 两个候选都合法，归属歧义仍保持保守
	EXPECT_EQ(ExMatchHammerHitEvent(vec2(21.0f, 0.0f), 100, aAttacks, 1, &TargetSample, 1).m_AttackerId, 1);
}

TEST(ExHammerHitDetection, MatchesOneTickOldAttackWithoutTrustingCurrentAim)
{
	SExHammerAttackSample AttackSample = Attack(1, 99, vec2(0.0f, 0.0f), vec2(-1.0f, 0.0f));
	AttackSample.m_CurPos = vec2(8.0f, 0.0f);
	const SExHammerTargetSample TargetSample = Target(3, vec2(35.0f, 0.0f), vec2(45.0f, 0.0f));
	const SExHammerHitMatch Match = ExMatchHammerHitEvent(vec2(21.0f, 0.0f), 100, &AttackSample, 1, &TargetSample, 1);
	EXPECT_EQ(Match.m_AttackerId, 1);
	EXPECT_EQ(Match.m_TargetId, 3);
}

TEST(ExHammerHitDetection, MatchesTargetAcrossNormalSnapshotMovement)
{
	const SExHammerAttackSample AttackSample = Attack(1, 100, vec2(0.0f, 0.0f), vec2(1.0f, 0.0f));
	const SExHammerTargetSample aTargets[] = {
		Target(3, vec2(35.0f, 0.0f), vec2(55.0f, 0.0f)),
		Target(4, vec2(21.0f, 80.0f), vec2(21.0f, 90.0f)),
	};

	const SExHammerHitMatch Match = ExMatchHammerHitEvent(vec2(21.0f, 0.0f), 100, &AttackSample, 1, aTargets, 2);
	EXPECT_EQ(Match.m_TargetId, 3);
}

TEST(ExHammerHitDetection, DoesNotTreatTeleportAsContinuousMovement)
{
	const SExHammerAttackSample AttackSample = Attack(1, 100, vec2(79.0f, 0.0f), vec2(1.0f, 0.0f));
	const SExHammerTargetSample TeleportingTarget = Target(3, vec2(0.0f, 0.0f), vec2(200.0f, 0.0f));
	const SExHammerHitMatch Match = ExMatchHammerHitEvent(vec2(100.0f, 0.0f), 100, &AttackSample, 1, &TeleportingTarget, 1);
	EXPECT_EQ(Match.m_TargetId, -1);
}

TEST(ExHammerHitDetection, EnforcesTeamAndSoloCollisionCompatibility)
{
	const SExHammerAttackSample AttackSample = Attack(1, 100, vec2(0.0f, 0.0f), vec2(1.0f, 0.0f), 1);
	SExHammerTargetSample OtherTeam = Target(2, vec2(21.0f, 0.0f), vec2(21.0f, 0.0f), 2);
	SExHammerTargetSample SameTeam = Target(3, vec2(30.0f, 0.0f), vec2(30.0f, 0.0f), 1);
	const SExHammerTargetSample aTargets[] = {OtherTeam, SameTeam};

	EXPECT_EQ(ExMatchHammerHitEvent(vec2(21.0f, 0.0f), 100, &AttackSample, 1, aTargets, 2).m_TargetId, 3);
	SameTeam.m_Solo = true;
	EXPECT_EQ(ExMatchHammerHitEvent(vec2(21.0f, 0.0f), 100, &AttackSample, 1, &SameTeam, 1).m_TargetId, -1);
}

TEST(ExHammerHitDetection, SupportsCurrentAndLegacySuperTeams)
{
	EXPECT_TRUE(ExIsHammerSuperTeam(TEAM_SUPER, false));
	EXPECT_FALSE(ExIsHammerSuperTeam(VANILLA_TEAM_SUPER, false));
	EXPECT_TRUE(ExIsHammerSuperTeam(VANILLA_TEAM_SUPER, true));
	EXPECT_FALSE(ExIsHammerSuperTeam(TEAM_SUPER, true));
	EXPECT_TRUE(ExIsHammerSuperTeam(VANILLA_TEAM_SUPER, VANILLA_MAX_CLIENTS + 1));
	EXPECT_TRUE(ExIsHammerSuperTeam(LEGACY_TEAM_SUPER, LEGACY_MAX_CLIENTS + 1));
	EXPECT_TRUE(ExIsHammerSuperTeam(TEAM_SUPER, NUM_DDRACE_TEAMS));
	EXPECT_FALSE(ExIsHammerSuperTeam(TEAM_SUPER, 0));

	SExHammerAttackSample SuperAttack = Attack(1, 100, vec2(0.0f, 0.0f), vec2(1.0f, 0.0f), TEAM_SUPER);
	SuperAttack.m_Super = true;
	const SExHammerTargetSample OtherTeam = Target(2, vec2(21.0f, 0.0f), vec2(21.0f, 0.0f), 2);
	EXPECT_EQ(ExMatchHammerHitEvent(vec2(21.0f, 0.0f), 100, &SuperAttack, 1, &OtherTeam, 1).m_TargetId, 2);
}

TEST(ExHammerHitDetection, HammerWakeupRequiresFreezeToOutliveEventTick)
{
	EXPECT_TRUE(ExIsHammerWakeupTransition(-1, 0, 100));
	EXPECT_TRUE(ExIsHammerWakeupTransition(101, 0, 100));
	EXPECT_FALSE(ExIsHammerWakeupTransition(100, 0, 100));
	EXPECT_FALSE(ExIsHammerWakeupTransition(99, 0, 100));
	EXPECT_FALSE(ExIsHammerWakeupTransition(101, 102, 100));
	EXPECT_FALSE(ExIsHammerWakeupTransition(101, 0, -1));
}

TEST(ExHammerHitDetection, KeepsAttackerKnownForOneSwingWithAmbiguousTargets)
{
	const SExHammerAttackSample AttackSample = Attack(1, 100, vec2(0.0f, 0.0f), vec2(1.0f, 0.0f));
	const SExHammerTargetSample aTargets[] = {
		Target(2, vec2(20.0f, 0.0f), vec2(20.0f, 0.0f)),
		Target(3, vec2(22.0f, 0.0f), vec2(22.0f, 0.0f)),
	};
	const SExHammerHitMatch Match = ExMatchHammerHitEvent(vec2(21.0f, 0.0f), 100, &AttackSample, 1, aTargets, 2);
	EXPECT_EQ(Match.m_AttackerId, 1);
	EXPECT_EQ(Match.m_TargetId, -1);
}

TEST(ExHammerHitEffect, KeepsBothSimultaneousMutualHits)
{
	const SExHammerHitRecord First = Hit(1, 2, 100, 4);
	const SExHammerHitRecord Second = Hit(2, 1, 100, 5);

	EXPECT_FALSE(ExIsDuplicateHammerHitEffect(First, Second, 0));
}

TEST(ExHammerHitEffect, KeepsBothSimultaneousHitsWhenOwnershipIsAmbiguous)
{
	const SExHammerHitRecord First = Hit(-1, -1, 100, 4);
	const SExHammerHitRecord Second = Hit(-1, -1, 100, 5);

	EXPECT_FALSE(ExIsDuplicateHammerHitEffect(First, Second, 0));
}

TEST(ExHammerHitEffect, KeepsDistinctEventsFromTheSameConnection)
{
	const SExHammerHitRecord First = Hit(1, 2, 100, 4);

	EXPECT_FALSE(ExIsDuplicateHammerHitEffect(First, Hit(1, 2, 100, 5), 0));
	EXPECT_FALSE(ExIsDuplicateHammerHitEffect(First, Hit(1, 2, 102, 5), 20000000));
}

TEST(ExHammerHitEffect, KeepsOppositeHitAfterConnectionSwitch)
{
	const SExHammerHitRecord First = Hit(1, 2, 100, 4, 0);
	const SExHammerHitRecord Second = Hit(2, 1, 102, 5, 1);

	EXPECT_FALSE(ExIsDuplicateHammerHitEffect(First, Second, 20000000));
}

TEST(ExHammerHitEffect, KeepsDifferentTargetAfterConnectionSwitch)
{
	const SExHammerHitRecord First = Hit(1, 2, 100, 4, 0);
	const SExHammerHitRecord Second = Hit(1, 3, 102, 5, 1);

	EXPECT_FALSE(ExIsDuplicateHammerHitEffect(First, Second, 20000000));
}

TEST(ExHammerHitEffect, RequiresKnownOwnershipOnBothConnections)
{
	const SExHammerHitRecord First = Hit(1, 2, 100, 4, 0);
	const SExHammerHitRecord Second = Hit(1, 2, 102, 5, 1);

	EXPECT_FALSE(ExIsDuplicateHammerHitEffect(First, Hit(-1, 2, 102, 5, 1), 20000000));
	EXPECT_FALSE(ExIsDuplicateHammerHitEffect(First, Hit(1, -1, 102, 5, 1), 20000000));
	EXPECT_FALSE(ExIsDuplicateHammerHitEffect(Hit(-1, 2, 100, 4, 0), Second, 20000000));
	EXPECT_FALSE(ExIsDuplicateHammerHitEffect(Hit(1, -1, 100, 4, 0), Second, 20000000));
}

TEST(ExHammerHitEffect, SuppressesKnownHitRedeliveredByOtherConnection)
{
	const SExHammerHitRecord First = Hit(1, 2, 100, 4, 0);
	const SExHammerHitRecord Second = Hit(1, 2, 102, 5, 1);

	EXPECT_TRUE(ExIsDuplicateHammerHitEffect(First, Second, 20000000));
	EXPECT_FALSE(ExIsDuplicateHammerHitEffect(SExHammerHitRecord(), Second, 20000000));
}

TEST(ExHammerHitEffect, RepeatedDeliveryMustStayInsideTimeTickAndPositionWindows)
{
	const SExHammerHitRecord First = Hit(1, 2, 100, 4, 0);
	SExHammerHitRecord Second = Hit(1, 2, 103, 5, 1);
	Second.m_Pos = First.m_Pos + vec2(31.0f, 0.0f);

	EXPECT_TRUE(ExIsDuplicateHammerHitEffect(First, Second, 99999999));
	EXPECT_FALSE(ExIsDuplicateHammerHitEffect(First, Second, 100000000));
	EXPECT_FALSE(ExIsDuplicateHammerHitEffect(First, Second, -1));
	Second.m_SnapshotTick = 104;
	EXPECT_FALSE(ExIsDuplicateHammerHitEffect(First, Second, 20000000));
	Second.m_SnapshotTick = 99;
	EXPECT_FALSE(ExIsDuplicateHammerHitEffect(First, Second, 20000000));
	Second.m_SnapshotTick = 102;
	Second.m_Pos = First.m_Pos + vec2(32.0f, 0.0f);
	EXPECT_FALSE(ExIsDuplicateHammerHitEffect(First, Second, 20000000));
}

TEST(ExHammerHitTracker, DeduplicatesRawSnapshotEventIdentity)
{
	CExHammerHitTracker Tracker;
	Tracker.Reset();
	EXPECT_TRUE(Tracker.Record(Hit(1, 3, 120, 4)));
	EXPECT_FALSE(Tracker.Record(Hit(1, 3, 120, 4)));
	EXPECT_TRUE(Tracker.Record(Hit(1, 4, 120, 5)));
	EXPECT_TRUE(Tracker.FindLatest(1, 3, 120));
	EXPECT_FALSE(Tracker.FindLatest(2, 3, 120));
}

TEST(ExHammerHitTracker, SeparatesObservationConnectionsButAllowsExplicitSharedView)
{
	CExHammerHitTracker Tracker;
	Tracker.Reset();
	EXPECT_TRUE(Tracker.Record(Hit(1, 3, 200, 1, 0)));
	EXPECT_TRUE(Tracker.Record(Hit(2, 4, 200, 1, 1)));
	EXPECT_TRUE(Tracker.FindLatest(1, 3, 200, nullptr, 0));
	EXPECT_FALSE(Tracker.FindLatest(1, 3, 200, nullptr, 1));
	EXPECT_TRUE(Tracker.FindLatest(1, 3, 200, nullptr, CExHammerHitTracker::ANY_CONNECTION));
}

TEST(ExHammerHitTracker, ReturnsLatestHitForEveryTargetInOneScan)
{
	CExHammerHitTracker Tracker;
	Tracker.Reset();
	EXPECT_TRUE(Tracker.Record(Hit(1, 2, 300, 1)));
	EXPECT_TRUE(Tracker.Record(Hit(1, 2, 301, 2)));
	EXPECT_TRUE(Tracker.Record(Hit(1, 3, 301, 3)));
	SExHammerHitRecord aHits[MAX_CLIENTS];
	const int NumHits = Tracker.FindLatestTargets(1, 300, aHits, MAX_CLIENTS);
	ASSERT_EQ(NumHits, 2);
	EXPECT_EQ(aHits[0].m_TargetId, 2);
	EXPECT_EQ(aHits[0].m_SnapshotTick, 301);
	EXPECT_EQ(aHits[1].m_TargetId, 3);
}

TEST(ExHammerHitTracker, WakeupLookupRequiresExactSnapshotTickAndKeepsAllAttackers)
{
	CExHammerHitTracker Tracker;
	Tracker.Reset();
	EXPECT_TRUE(Tracker.Record(Hit(1, 3, 400, 1, 0, true)));
	EXPECT_TRUE(Tracker.Record(Hit(2, 3, 400, 2, 0, true)));
	SExHammerHitRecord aHits[MAX_CLIENTS];
	EXPECT_EQ(Tracker.FindTargetHitsAtTick(3, 399, aHits, MAX_CLIENTS), 0);
	EXPECT_EQ(Tracker.FindTargetHitsAtTick(3, 400, aHits, MAX_CLIENTS), 2);
}

TEST(ExHammerHitTracker, ClassifiesCounterpartAndExternalHits)
{
	SExHammerHitRecord Record = Hit(11, 10, 500, 1);
	EXPECT_EQ(ExClassifyHammerHitRelation(&Record, 10, 10, 11), EExHammerHitRelation::COUNTERPART);
	Record.m_AttackerId = 42;
	EXPECT_EQ(ExClassifyHammerHitRelation(&Record, 10, 10, 11), EExHammerHitRelation::EXTERNAL);
	EXPECT_EQ(ExClassifyHammerHitRelation(&Record, 9, 10, 11), EExHammerHitRelation::NONE);
}

TEST(ExHammerWakeupDecision, ActiveExternalWakeupTriggersOnlyActiveUiActions)
{
	SExHammerWakeupDecisionInput Input;
	Input.m_aWasInFreeze[0] = true;
	Input.m_aInFreeze[0] = false;
	Input.m_aExternalHammerWakeup[0] = true;
	Input.m_ActiveConnection = 0;
	Input.m_aSpectating[0] = true;
	Input.m_ChatActive = true;
	Input.m_ShowPopup = true;
	Input.m_AutoUnspec = true;
	Input.m_AutoCloseChat = true;
	const SExHammerWakeupDecision Decision = ExDecideHammerWakeupActions(Input);
	EXPECT_TRUE(Decision.m_aShowPopup[0]);
	EXPECT_TRUE(Decision.m_aUnspec[0]);
	EXPECT_FALSE(Decision.m_aUnspec[1]);
	EXPECT_TRUE(Decision.m_CloseChat);
	EXPECT_EQ(Decision.m_SwitchToConnection, -1);
}

TEST(ExHammerWakeupDecision, InactiveExternalWakeupSwitchesOnlyAfterBothWereFrozen)
{
	SExHammerWakeupDecisionInput Input;
	Input.m_aWasInFreeze[0] = true;
	Input.m_aWasInFreeze[1] = true;
	Input.m_aInFreeze[0] = false;
	Input.m_aInFreeze[1] = true;
	Input.m_aExternalHammerWakeup[0] = true;
	Input.m_ActiveConnection = 1;
	Input.m_ChatActive = true;
	Input.m_ShowPopup = true;
	Input.m_AutoSwitch = true;
	Input.m_AutoCloseChat = true;
	const SExHammerWakeupDecision Decision = ExDecideHammerWakeupActions(Input);
	EXPECT_TRUE(Decision.m_aShowPopup[0]);
	EXPECT_FALSE(Decision.m_CloseChat);
	EXPECT_EQ(Decision.m_SwitchToConnection, 0);

	Input.m_aWasInFreeze[1] = false;
	EXPECT_EQ(ExDecideHammerWakeupActions(Input).m_SwitchToConnection, -1);
}

TEST(ExHammerWakeupDecision, NaturalUnfreezeLeavesPauseAndClosesChatWithoutHammerPopup)
{
	SExHammerWakeupDecisionInput Input;
	Input.m_aWasInFreeze[0] = true;
	Input.m_aWasInFreeze[1] = true;
	Input.m_aInFreeze[0] = false;
	Input.m_aInFreeze[1] = false;
	Input.m_ActiveConnection = 0;
	Input.m_aSpectating[0] = true;
	Input.m_ChatActive = true;
	Input.m_ShowPopup = true;
	Input.m_AutoUnspec = true;
	Input.m_AutoSwitch = true;
	Input.m_AutoCloseChat = true;
	const SExHammerWakeupDecision Decision = ExDecideHammerWakeupActions(Input);
	EXPECT_FALSE(Decision.m_aShowPopup[0]);
	EXPECT_TRUE(Decision.m_aUnspec[0]);
	EXPECT_TRUE(Decision.m_CloseChat);
	EXPECT_EQ(Decision.m_SwitchToConnection, -1);
}

TEST(ExHammerWakeupDecision, ExternalFlagWithoutFreezeTransitionDoesNotTrigger)
{
	SExHammerWakeupDecisionInput Input;
	Input.m_aExternalHammerWakeup[0] = true;
	Input.m_ActiveConnection = 0;
	Input.m_aSpectating[0] = true;
	Input.m_ChatActive = true;
	Input.m_ShowPopup = true;
	Input.m_AutoUnspec = true;
	Input.m_AutoCloseChat = true;
	const SExHammerWakeupDecision Decision = ExDecideHammerWakeupActions(Input);
	EXPECT_FALSE(Decision.m_aShowPopup[0]);
	EXPECT_FALSE(Decision.m_aUnspec[0]);
	EXPECT_FALSE(Decision.m_CloseChat);
}

TEST(ExHammerWakeupDecision, EitherExternalWakeupUnspecsBothRegardlessOfActiveConnection)
{
	for(int Active = 0; Active < 2; ++Active)
	{
		for(int Woken = 0; Woken < 2; ++Woken)
		{
			SCOPED_TRACE(::testing::Message() << "active=" << Active << " woken=" << Woken);
			SExHammerWakeupDecisionInput Input;
			Input.m_ActiveConnection = Active;
			Input.m_aWasInFreeze[Woken] = true;
			Input.m_aExternalHammerWakeup[Woken] = true;
			Input.m_aSpectating[0] = true;
			Input.m_aSpectating[1] = true;
			Input.m_AutoUnspecBoth = true;
			Input.m_ChatActive = true;
			Input.m_AutoCloseChat = true;
			const SExHammerWakeupDecision Decision = ExDecideHammerWakeupActions(Input);
			EXPECT_TRUE(Decision.m_aUnspec[0]);
			EXPECT_TRUE(Decision.m_aUnspec[1]);
			EXPECT_EQ(Decision.m_CloseChat, Active == Woken);
			EXPECT_EQ(Decision.m_SwitchToConnection, -1);
		}
	}
}

TEST(ExHammerWakeupDecision, BothUnspecLeavesPlayingConnectionsUntouched)
{
	for(int Spectating = 0; Spectating < 2; ++Spectating)
	{
		SCOPED_TRACE(Spectating);
		SExHammerWakeupDecisionInput Input;
		Input.m_aWasInFreeze[0] = true;
		Input.m_aExternalHammerWakeup[0] = true;
		Input.m_aSpectating[Spectating] = true;
		Input.m_AutoUnspecBoth = true;
		const SExHammerWakeupDecision Decision = ExDecideHammerWakeupActions(Input);
		EXPECT_TRUE(Decision.m_aUnspec[Spectating]);
		EXPECT_FALSE(Decision.m_aUnspec[Spectating ^ 1]);
	}
}

TEST(ExHammerWakeupDecision, BothUnspecIsDisabledByDefault)
{
	SExHammerWakeupDecisionInput Input;
	Input.m_aWasInFreeze[0] = true;
	Input.m_aExternalHammerWakeup[0] = true;
	Input.m_aSpectating[0] = true;
	Input.m_aSpectating[1] = true;
	const SExHammerWakeupDecision Decision = ExDecideHammerWakeupActions(Input);
	EXPECT_FALSE(Decision.m_aUnspec[0]);
	EXPECT_FALSE(Decision.m_aUnspec[1]);
}

TEST(ExHammerWakeupDecision, OriginalUnspecStillOnlyHandlesActiveExternalWakeup)
{
	for(int Active = 0; Active < 2; ++Active)
	{
		for(int Woken = 0; Woken < 2; ++Woken)
		{
			SCOPED_TRACE(::testing::Message() << "active=" << Active << " woken=" << Woken);
			SExHammerWakeupDecisionInput Input;
			Input.m_ActiveConnection = Active;
			Input.m_aWasInFreeze[Woken] = true;
			Input.m_aExternalHammerWakeup[Woken] = true;
			Input.m_aSpectating[0] = true;
			Input.m_aSpectating[1] = true;
			Input.m_AutoUnspec = true;
			const SExHammerWakeupDecision Decision = ExDecideHammerWakeupActions(Input);
			EXPECT_EQ(Decision.m_aUnspec[Active], Active == Woken);
			EXPECT_FALSE(Decision.m_aUnspec[Active ^ 1]);
		}
	}
}

TEST(ExHammerWakeupDecision, SimultaneousExternalWakeupsMergeBothUnspecOptions)
{
	SExHammerWakeupDecisionInput Input;
	Input.m_aWasInFreeze[0] = true;
	Input.m_aWasInFreeze[1] = true;
	Input.m_aExternalHammerWakeup[0] = true;
	Input.m_aExternalHammerWakeup[1] = true;
	Input.m_aSpectating[0] = true;
	Input.m_aSpectating[1] = true;
	Input.m_AutoUnspec = true;
	Input.m_AutoUnspecBoth = true;
	const SExHammerWakeupDecision Decision = ExDecideHammerWakeupActions(Input);
	EXPECT_TRUE(Decision.m_aUnspec[0]);
	EXPECT_TRUE(Decision.m_aUnspec[1]);
}

TEST(ExHammerWakeupDecision, BothUnspecIgnoresUnfreezeWithoutExternalHammer)
{
	SExHammerWakeupDecisionInput Input;
	Input.m_aWasInFreeze[0] = true;
	Input.m_aWasInFreeze[1] = true;
	Input.m_aSpectating[0] = true;
	Input.m_aSpectating[1] = true;
	Input.m_AutoUnspecBoth = true;
	const SExHammerWakeupDecision Decision = ExDecideHammerWakeupActions(Input);
	EXPECT_FALSE(Decision.m_aUnspec[0]);
	EXPECT_FALSE(Decision.m_aUnspec[1]);
}

TEST(ExHammerWakeupDecision, BothUnspecRequiresActualFreezeTransition)
{
	for(int Woken = 0; Woken < 2; ++Woken)
	{
		for(int WasFrozen = 0; WasFrozen < 2; ++WasFrozen)
		{
			SCOPED_TRACE(::testing::Message() << "woken=" << Woken << " wasFrozen=" << WasFrozen);
			SExHammerWakeupDecisionInput Input;
			Input.m_aWasInFreeze[Woken] = WasFrozen != 0;
			Input.m_aInFreeze[Woken] = WasFrozen != 0;
			Input.m_aExternalHammerWakeup[Woken] = true;
			Input.m_aSpectating[0] = true;
			Input.m_aSpectating[1] = true;
			Input.m_AutoUnspecBoth = true;
			const SExHammerWakeupDecision Decision = ExDecideHammerWakeupActions(Input);
			EXPECT_FALSE(Decision.m_aUnspec[0]);
			EXPECT_FALSE(Decision.m_aUnspec[1]);
		}
	}
}

TEST(ExHammerWakeupActionTracker, SwappingControlDoesNotRepeatUnspecForSameSnapshot)
{
	CExHammerWakeupActionTracker Tracker;
	SExHammerWakeupDecisionInput Input;
	Input.m_aWasInFreeze[0] = true;
	Input.m_aWasInFreeze[1] = true;
	Input.m_aInFreeze[0] = true;
	Input.m_aExternalHammerWakeup[1] = true;
	Input.m_aSpectating[0] = true;
	Input.m_aSpectating[1] = true;
	Input.m_AutoUnspec = true;
	Input.m_AutoUnspecBoth = true;
	Input.m_AutoSwitch = true;
	const SExHammerWakeupDecision First = Tracker.Decide(Input, 100);
	EXPECT_TRUE(First.m_aUnspec[0]);
	EXPECT_TRUE(First.m_aUnspec[1]);
	ASSERT_EQ(First.m_SwitchToConnection, 1);

	Input.m_ActiveConnection = First.m_SwitchToConnection;
	Input.m_ChatActive = true;
	Input.m_AutoCloseChat = true;
	const SExHammerWakeupDecision Reloaded = Tracker.Decide(Input, 100);
	EXPECT_FALSE(Reloaded.m_aUnspec[0]);
	EXPECT_FALSE(Reloaded.m_aUnspec[1]);
	EXPECT_TRUE(Reloaded.m_CloseChat);
}

TEST(ExHammerWakeupActionTracker, LaterWakeupCanUnspecAgainButOlderSnapshotCannot)
{
	CExHammerWakeupActionTracker Tracker;
	SExHammerWakeupDecisionInput Input;
	Input.m_aWasInFreeze[0] = true;
	Input.m_aExternalHammerWakeup[0] = true;
	Input.m_aSpectating[0] = true;
	Input.m_aSpectating[1] = true;
	Input.m_AutoUnspecBoth = true;
	EXPECT_TRUE(Tracker.Decide(Input, 100).m_aUnspec[0]);
	const SExHammerWakeupDecision Older = Tracker.Decide(Input, 99);
	EXPECT_FALSE(Older.m_aUnspec[0]);
	EXPECT_FALSE(Older.m_aUnspec[1]);
	const SExHammerWakeupDecision Later = Tracker.Decide(Input, 110);
	EXPECT_TRUE(Later.m_aUnspec[0]);
	EXPECT_TRUE(Later.m_aUnspec[1]);
}

TEST(ExHammerWakeupActionTracker, EachSpectatingConnectionClaimsItsOwnUnspec)
{
	CExHammerWakeupActionTracker Tracker;
	SExHammerWakeupDecisionInput Input;
	Input.m_aWasInFreeze[0] = true;
	Input.m_aExternalHammerWakeup[0] = true;
	Input.m_aSpectating[0] = true;
	Input.m_AutoUnspecBoth = true;
	const SExHammerWakeupDecision First = Tracker.Decide(Input, 100);
	EXPECT_TRUE(First.m_aUnspec[0]);
	EXPECT_FALSE(First.m_aUnspec[1]);
	Input.m_aSpectating[1] = true;
	const SExHammerWakeupDecision OtherObservation = Tracker.Decide(Input, 100);
	EXPECT_FALSE(OtherObservation.m_aUnspec[0]);
	EXPECT_TRUE(OtherObservation.m_aUnspec[1]);
}

TEST(ExHammerWakeupActionTracker, ResetAllowsSameSnapshotTickInNewSession)
{
	CExHammerWakeupActionTracker Tracker;
	SExHammerWakeupDecisionInput Input;
	Input.m_aWasInFreeze[0] = true;
	Input.m_aExternalHammerWakeup[0] = true;
	Input.m_aSpectating[0] = true;
	Input.m_AutoUnspecBoth = true;
	EXPECT_TRUE(Tracker.Decide(Input, 100).m_aUnspec[0]);
	EXPECT_FALSE(Tracker.Decide(Input, 100).m_aUnspec[0]);
	Tracker.Reset();
	EXPECT_TRUE(Tracker.Decide(Input, 100).m_aUnspec[0]);
}

TEST(ExHammerWakeupActionTracker, InvalidTickDoesNotConsumeWakeup)
{
	CExHammerWakeupActionTracker Tracker;
	SExHammerWakeupDecisionInput Input;
	Input.m_aWasInFreeze[0] = true;
	Input.m_aExternalHammerWakeup[0] = true;
	Input.m_aSpectating[0] = true;
	Input.m_AutoUnspecBoth = true;
	EXPECT_FALSE(Tracker.Decide(Input, -1).m_aUnspec[0]);
	EXPECT_TRUE(Tracker.Decide(Input, 0).m_aUnspec[0]);
}

TEST(ExNewUiMenuGameplayPredictionContract, HammerHitPredictionMatchingUsesOwnerDistanceAndOneToOneConsumption)
{
	std::vector<CGameWorld::CPredictedEvent> vPredictedEvents;
	CGameWorld::CPredictedEvent Near(NETEVENTTYPE_HAMMERHIT, vec2(100.0f, 100.0f), 3, 100, 4);
	Near.m_Handled = true;
	vPredictedEvents.push_back(Near);
	EXPECT_FALSE(ExCheckPredictedHammerHitHandled(vPredictedEvents, CGameWorld::CPredictedEvent(NETEVENTTYPE_HAMMERHIT, vec2(124.0f, 100.0f), 4, 102, 4)));
	EXPECT_EQ(vPredictedEvents.size(), 1u);
	EXPECT_TRUE(ExCheckPredictedHammerHitHandled(vPredictedEvents, CGameWorld::CPredictedEvent(NETEVENTTYPE_HAMMERHIT, vec2(132.0f, 100.0f), 3, 102, 4)));
	ASSERT_EQ(vPredictedEvents.size(), 1u);
	EXPECT_TRUE(vPredictedEvents.front().m_ServerConfirmed);
	EXPECT_TRUE(ExCheckPredictedHammerHitHandled(vPredictedEvents, CGameWorld::CPredictedEvent(NETEVENTTYPE_HAMMERHIT, vec2(132.0f, 100.0f), 3, 102, 4)));

	CGameWorld::CPredictedEvent First(NETEVENTTYPE_HAMMERHIT, vec2(100.0f, 100.0f), 3, 100, 4);
	CGameWorld::CPredictedEvent Second(NETEVENTTYPE_HAMMERHIT, vec2(130.0f, 100.0f), 3, 100, 5);
	First.m_Handled = true;
	Second.m_Handled = true;
	vPredictedEvents = {First, Second};
	EXPECT_TRUE(ExCheckPredictedHammerHitHandled(vPredictedEvents, CGameWorld::CPredictedEvent(NETEVENTTYPE_HAMMERHIT, vec2(101.0f, 100.0f), 3, 102, 4)));
	EXPECT_EQ(vPredictedEvents.size(), 2u);
	EXPECT_TRUE(ExCheckPredictedHammerHitHandled(vPredictedEvents, CGameWorld::CPredictedEvent(NETEVENTTYPE_HAMMERHIT, vec2(131.0f, 100.0f), 3, 102, 5)));
	EXPECT_EQ(vPredictedEvents.size(), 2u);

	CGameWorld::CPredictedEvent TargetA(NETEVENTTYPE_HAMMERHIT, vec2(200.0f, 100.0f), 3, 200, 4);
	CGameWorld::CPredictedEvent TargetB(NETEVENTTYPE_HAMMERHIT, vec2(202.0f, 100.0f), 3, 200, 5);
	TargetA.m_Handled = true;
	TargetB.m_Handled = true;
	vPredictedEvents = {TargetA, TargetB};
	EXPECT_TRUE(ExCheckPredictedHammerHitHandled(vPredictedEvents, CGameWorld::CPredictedEvent(NETEVENTTYPE_HAMMERHIT, vec2(201.0f, 100.0f), 3, 202, 5)));
	EXPECT_EQ(vPredictedEvents.size(), 2u);
	EXPECT_EQ(vPredictedEvents.front().m_ExtraInfo, 4);
	vPredictedEvents.clear();

	CGameWorld::CPredictedEvent Far(NETEVENTTYPE_HAMMERHIT, vec2(100.0f, 100.0f), 3, 100, 4);
	Far.m_Handled = true;
	vPredictedEvents.push_back(Far);
	EXPECT_FALSE(ExCheckPredictedHammerHitHandled(vPredictedEvents, CGameWorld::CPredictedEvent(NETEVENTTYPE_HAMMERHIT, vec2(133.0f, 100.0f), 3, 102, 4)));
	EXPECT_EQ(vPredictedEvents.size(), 1u);
	EXPECT_FALSE(ExCheckPredictedHammerHitHandled(vPredictedEvents, CGameWorld::CPredictedEvent(NETEVENTTYPE_HAMMERHIT, vec2(100.0f, 100.0f), 3, 100 + SERVER_TICK_SPEED + 1, 4)));
	EXPECT_TRUE(ExCheckPredictedHammerHitHandled(vPredictedEvents, CGameWorld::CPredictedEvent(NETEVENTTYPE_HAMMERHIT, vec2(132.0f, 100.0f), 3, 102, 4)));
	EXPECT_EQ(vPredictedEvents.size(), 1u);

	CGameWorld::CPredictedEvent Future(NETEVENTTYPE_HAMMERHIT, vec2(600.0f, 100.0f), 3, 110, 4);
	Future.m_Handled = true;
	vPredictedEvents.push_back(Future);
	EXPECT_FALSE(ExCheckPredictedHammerHitHandled(vPredictedEvents, CGameWorld::CPredictedEvent(NETEVENTTYPE_HAMMERHIT, vec2(600.0f, 100.0f), 3, 102, 4)));
	EXPECT_EQ(vPredictedEvents.size(), 2u);
	vPredictedEvents.clear();

	vPredictedEvents.clear();
	CGameWorld::CPredictedEvent UnknownOwner(NETEVENTTYPE_HAMMERHIT, vec2(200.0f, 100.0f), 7, 200, 8);
	UnknownOwner.m_Handled = true;
	vPredictedEvents.push_back(UnknownOwner);
	EXPECT_FALSE(ExCheckPredictedHammerHitHandled(vPredictedEvents, CGameWorld::CPredictedEvent(NETEVENTTYPE_HAMMERHIT, vec2(201.0f, 100.0f), -1, 202, 8)));

	CGameWorld::CPredictedEvent AmbiguousA(NETEVENTTYPE_HAMMERHIT, vec2(300.0f, 100.0f), 7, 300, 9);
	CGameWorld::CPredictedEvent AmbiguousB(NETEVENTTYPE_HAMMERHIT, vec2(302.0f, 100.0f), 8, 300, 9);
	AmbiguousA.m_Handled = true;
	AmbiguousB.m_Handled = true;
	vPredictedEvents = {AmbiguousA, AmbiguousB};
	EXPECT_FALSE(ExCheckPredictedHammerHitHandled(vPredictedEvents, CGameWorld::CPredictedEvent(NETEVENTTYPE_HAMMERHIT, vec2(301.0f, 100.0f), -1, 302, 9)));
	EXPECT_EQ(vPredictedEvents.size(), 2u);

	vPredictedEvents.clear();
	CGameWorld::CPredictedEvent Boundary(NETEVENTTYPE_HAMMERHIT, vec2(400.0f, 100.0f), 3, 400, 4);
	Boundary.m_Handled = true;
	vPredictedEvents.push_back(Boundary);
	EXPECT_TRUE(ExCheckPredictedHammerHitHandled(vPredictedEvents, CGameWorld::CPredictedEvent(NETEVENTTYPE_HAMMERHIT, vec2(432.0f, 100.0f), 3, 402, 4)));
	EXPECT_TRUE(ExCheckPredictedHammerHitHandled(vPredictedEvents, CGameWorld::CPredictedEvent(NETEVENTTYPE_HAMMERHIT, vec2(432.0f, 100.0f), 3, 402, 4)));

	CGameWorld::CPredictedEvent Earlier(NETEVENTTYPE_HAMMERHIT, vec2(500.0f, 100.0f), 3, 500, 4);
	CGameWorld::CPredictedEvent Later(NETEVENTTYPE_HAMMERHIT, vec2(520.0f, 100.0f), 3, 516, 4);
	Earlier.m_Handled = true;
	Later.m_Handled = true;
	vPredictedEvents = {Earlier, Later};
	EXPECT_TRUE(ExCheckPredictedHammerHitHandled(vPredictedEvents, CGameWorld::CPredictedEvent(NETEVENTTYPE_HAMMERHIT, vec2(501.0f, 100.0f), 3, 517, 4)));
	EXPECT_EQ(vPredictedEvents.size(), 2u);
	EXPECT_EQ(vPredictedEvents.back().m_Tick, 517);
	vPredictedEvents.clear();
	CGameWorld::CPredictedEvent Single(NETEVENTTYPE_HAMMERHIT, vec2(550.0f, 100.0f), 3, 600, 4);
	Single.m_Handled = true;
	vPredictedEvents.push_back(Single);
	EXPECT_TRUE(ExCheckPredictedHammerHitHandled(vPredictedEvents, CGameWorld::CPredictedEvent(NETEVENTTYPE_HAMMERHIT, vec2(550.0f, 100.0f), 3, 601, 4)));
	EXPECT_FALSE(ExCheckPredictedHammerHitHandled(vPredictedEvents, CGameWorld::CPredictedEvent(NETEVENTTYPE_HAMMERHIT, vec2(550.0f, 100.0f), 3, 603, 4)));
}
