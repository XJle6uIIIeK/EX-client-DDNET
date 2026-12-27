#include <game/client/components/exclient/practice_commands.h>

#include <gtest/gtest.h>

namespace
{
	SExPracticeSavedTee MakeTee(vec2 Pos, int ActiveWeapon = WEAPON_HAMMER)
	{
		SExPracticeSavedTee Tee;
		Tee.m_Valid = true;
		Tee.m_Pos = Pos;
		Tee.m_ActiveWeapon = ActiveWeapon;
		Tee.m_aWeapons[ActiveWeapon].m_Got = true;
		return Tee;
	}
}

TEST(ExPracticeCommands, DeathWithoutAnAutoRescueSnapshotRecordsNothing)
{
	SExPracticeCommandRecords Records;
	EXPECT_FALSE(ExRecordPracticeDeath(Records, SExPracticeSavedTee{}));
	EXPECT_FALSE(Records.m_HasLastDeath);
}

TEST(ExPracticeCommands, DeathRecordsThePreDeathAutoRescueTee)
{
	SExPracticeCommandRecords Records;
	const SExPracticeSavedTee AutoTee = MakeTee(vec2(128.0f, 64.0f), WEAPON_LASER);

	EXPECT_TRUE(ExRecordPracticeDeath(Records, AutoTee));
	EXPECT_TRUE(Records.m_HasLastDeath);
	EXPECT_EQ(Records.m_LastDeathTee.m_Pos, AutoTee.m_Pos);
	EXPECT_EQ(Records.m_LastDeathTee.m_ActiveWeapon, WEAPON_LASER);
}

TEST(ExPracticeCommands, CommandTeleportKeepsTheBackRecordUntouched)
{
	SExPracticeCommandRecords Records;
	const SExPracticeSavedTee DeathTee = MakeTee(vec2(32.0f, 32.0f));
	ExRecordPracticeDeath(Records, DeathTee);

	ExRecordPracticeCommandTeleport(Records, MakeTee(vec2(320.0f, 160.0f), WEAPON_SHOTGUN));

	EXPECT_TRUE(Records.m_HasLastDeath);
	EXPECT_EQ(Records.m_LastDeathTee.m_Pos, DeathTee.m_Pos);
	EXPECT_TRUE(Records.m_HasLastTeleport);
	EXPECT_EQ(Records.m_LastTeleportTee.m_Pos, vec2(320.0f, 160.0f));
}

TEST(ExPracticeCommands, CommandTeleportRecordRequiresAValidTee)
{
	SExPracticeCommandRecords Records;
	ExRecordPracticeCommandTeleport(Records, SExPracticeSavedTee{});
	EXPECT_FALSE(Records.m_HasLastTeleport);
}

TEST(ExPracticeCommands, BackDoesNothingWithoutADeathRecord)
{
	const SExPracticeBackDecision Decision = ExEvaluatePracticeBack(false, true, false);
	EXPECT_FALSE(Decision.m_AssignRescueTee);
	EXPECT_FALSE(Decision.m_Teleport);
}

TEST(ExPracticeCommands, BackAssignsButDoesNotTeleportWithoutAModeSavePoint)
{
	// 服务器 ConBack 只赋值救援槽，改动不置位 m_aSetSavePos，手动模式没设过点时 Rescue() 失败。
	const SExPracticeBackDecision Decision = ExEvaluatePracticeBack(true, false, false);
	EXPECT_TRUE(Decision.m_AssignRescueTee);
	EXPECT_FALSE(Decision.m_Teleport);
}

TEST(ExPracticeCommands, BackAssignsButDoesNotTeleportWhileSuperOrInvincible)
{
	const SExPracticeBackDecision Decision = ExEvaluatePracticeBack(true, true, true);
	EXPECT_TRUE(Decision.m_AssignRescueTee);
	EXPECT_FALSE(Decision.m_Teleport);
}

TEST(ExPracticeCommands, BackTeleportsWhenTheModeHasASavedPoint)
{
	const SExPracticeBackDecision Decision = ExEvaluatePracticeBack(true, true, false);
	EXPECT_TRUE(Decision.m_AssignRescueTee);
	EXPECT_TRUE(Decision.m_Teleport);
}

TEST(ExPracticeCommands, TeleOutIndexPicksAnyExitWithinRange)
{
	EXPECT_EQ(ExPracticeTeleOutIndex(0, 0), -1);
	EXPECT_EQ(ExPracticeTeleOutIndex(1, 7), 0);
	EXPECT_EQ(ExPracticeTeleOutIndex(3, 0), 0);
	EXPECT_EQ(ExPracticeTeleOutIndex(3, 2), 2);
	EXPECT_EQ(ExPracticeTeleOutIndex(3, 4), 1);
	// 负值只可能来自外部输入，退化成第 0 个出口而不是越界。
	EXPECT_EQ(ExPracticeTeleOutIndex(3, -5), 0);
}

TEST(ExPracticeCommands, LastTeleportRecordRestoresTheSavedTee)
{
	CCharacterCore Source{};
	Source.m_Pos = vec2(512.0f, 256.0f);
	Source.m_ActiveWeapon = WEAPON_GRENADE;
	Source.m_aWeapons[WEAPON_GRENADE].m_Got = true;

	SExPracticeSavedTee Tee;
	ExCapturePracticeRescueCore(Source, 1000, Tee);

	SExPracticeCommandRecords Records;
	ExRecordPracticeCommandTeleport(Records, Tee);
	ASSERT_TRUE(Records.m_HasLastTeleport);

	CCharacterCore Target{};
	ExApplyPracticeRescueCore(Target, 1000, Records.m_LastTeleportTee);

	EXPECT_EQ(Target.m_Pos, Source.m_Pos);
	EXPECT_EQ(Target.m_ActiveWeapon, WEAPON_GRENADE);
	EXPECT_TRUE(Target.m_aWeapons[WEAPON_GRENADE].m_Got);
}

TEST(ExPracticeCommands, LastTeleportRecordDropsWeaponsPickedUpAfterwards)
{
	CCharacterCore Source{};
	Source.m_ActiveWeapon = WEAPON_HAMMER;
	Source.m_aWeapons[WEAPON_HAMMER].m_Got = true;

	SExPracticeSavedTee Tee;
	ExCapturePracticeRescueCore(Source, 1000, Tee);

	SExPracticeCommandRecords Records;
	ExRecordPracticeCommandTeleport(Records, Tee);

	CCharacterCore Target{};
	Target.m_ActiveWeapon = WEAPON_LASER;
	Target.m_aWeapons[WEAPON_LASER].m_Got = true;
	ExApplyPracticeRescueCore(Target, 1000, Records.m_LastTeleportTee);

	EXPECT_TRUE(Target.m_aWeapons[WEAPON_HAMMER].m_Got);
	EXPECT_FALSE(Target.m_aWeapons[WEAPON_LASER].m_Got);
	EXPECT_EQ(Target.m_ActiveWeapon, WEAPON_HAMMER);
}

TEST(ExPracticeCommands, SwitchIndexAcceptsTheHighestNumberLikeTheServer)
{
	// 服务器 in_range(Switch, size-1) 是闭区间：size 为 2 时编号 0 与 1 都能设。
	EXPECT_TRUE(ExPracticeSwitchIndexValid(0, 2));
	EXPECT_TRUE(ExPracticeSwitchIndexValid(1, 2));
	EXPECT_FALSE(ExPracticeSwitchIndexValid(2, 2));
}

TEST(ExPracticeCommands, SwitchIndexRejectsNegativeAndEmptyTables)
{
	EXPECT_FALSE(ExPracticeSwitchIndexValid(-1, 2));
	EXPECT_FALSE(ExPracticeSwitchIndexValid(0, 0));
}
