#include <game/client/components/hud_editor.h>
#include <game/client/components/exclient/map_progress.h>

#include <gtest/gtest.h>
#include <test/test.h>

namespace
{
	ExMapProgress::CMap MakeProgressLine(int Width)
	{
		ExMapProgress::CMap Map(Width, 1);
		for(int Index = 0; Index < Width; ++Index)
			Map.SetTile(Index, ExMapProgress::MakeTile(Index == 0 ? TILE_START : (Index == Width - 1 ? TILE_FINISH : TILE_AIR)));
		return Map;
	}

	ExMapProgress::SEstimate MoveProgressPlayer(ExMapProgress::CPlayer &Player, const ExMapProgress::CMap &Map, int Index, int TeleCheckpoint = 0, bool UseTimeCheckpoints = true)
	{
		Player.Observe(Map.Tile(Index), Index);
		// 小地图也分多次推进，以覆盖换段和回传后重建距离场的行为。
		for(int Step = 0; Step < 128; ++Step)
			Player.Update(Map, Index, TeleCheckpoint, 128, UseTimeCheckpoints);
		return Player.Estimate();
	}
}

TEST(ExMapProgressTarget, ExplicitSpectatorTargetTakesPriorityOverLocalPlayer)
{
	EXPECT_EQ(ExMapProgress::ResolveClientId(3, true, 17), 17);
	EXPECT_EQ(ExMapProgress::ResolveClientId(-1, true, 17), 17);
	EXPECT_EQ(ExMapProgress::ResolveClientId(3, true, 18), 18);
}

TEST(ExMapProgressTarget, FreeviewAndInvalidTargetsKeepTheLocalPlayer)
{
	for(const int SpectatorId : std::array<int, 3>{-1, MAX_CLIENTS, MAX_CLIENTS + 1})
	{
		SCOPED_TRACE(SpectatorId);
		EXPECT_EQ(ExMapProgress::ResolveClientId(3, true, SpectatorId), 3);
	}
	EXPECT_EQ(ExMapProgress::ResolveClientId(3, false, 17), 3);
}

TEST(ExMapProgressPosition, FullCharacterTakesPriorityOverSpectatorCoordinates)
{
	const auto Position = ExMapProgress::ResolvePosition(vec2(16, 32), vec2(48, 64), vec2(80, 96));
	ASSERT_TRUE(Position);
	EXPECT_EQ(*Position, vec2(16, 32));
}

TEST(ExMapProgressPosition, MissingFullCharacterUsesSpecCharacter)
{
	const auto Position = ExMapProgress::ResolvePosition(std::nullopt, vec2(48, 64), vec2(80, 96));
	ASSERT_TRUE(Position);
	EXPECT_EQ(*Position, vec2(48, 64));
}

TEST(ExMapProgressPosition, SpectatorCoordinatesRemainUsableWithoutCharacterSnapshots)
{
	const auto Position = ExMapProgress::ResolvePosition(std::nullopt, std::nullopt, vec2(0, 0));
	ASSERT_TRUE(Position);
	EXPECT_EQ(*Position, vec2(0, 0));
}

TEST(ExMapProgressPosition, MissingAllSourcesStaysUnknown)
{
	EXPECT_FALSE(ExMapProgress::ResolvePosition(std::nullopt, std::nullopt, std::nullopt));
}

TEST(ExMapProgressPosition, SpectatorCoordinatesDriveProgressAndRouteFromTheSameTile)
{
	auto Map = MakeProgressLine(11);
	Map.Finalize();
	const auto Position = ExMapProgress::ResolvePosition(std::nullopt, std::nullopt, vec2(6 * 32 + 16, 16));
	ASSERT_TRUE(Position);
	ExMapProgress::CPlayer Player;
	const auto Estimate = MoveProgressPlayer(Player, Map, (int)(Position->x / 32), 0, false);
	ASSERT_TRUE(Estimate.m_Valid);
	EXPECT_FLOAT_EQ(Estimate.m_Progress, 0.6f);
	std::vector<int> vRoute;
	ASSERT_TRUE(Player.BuildRoute(vRoute));
	ASSERT_FALSE(vRoute.empty());
	EXPECT_EQ(vRoute.front(), 6);
	EXPECT_EQ(vRoute.back(), 10);
}

TEST(ExMapProgressDistance, MidRunObservationUsesRemainingDistanceAndCanMoveBackwards)
{
	const auto MidRun = ExMapProgress::EstimateDistance(40, 100);
	ASSERT_TRUE(MidRun.m_Valid);
	EXPECT_FLOAT_EQ(MidRun.m_Progress, 0.6f);
	EXPECT_FLOAT_EQ(ExMapProgress::EstimateDistance(70, 100).m_Progress, 0.3f);
	EXPECT_FLOAT_EQ(ExMapProgress::EstimateDistance(0, 100).m_Progress, 1.0f);
	EXPECT_FLOAT_EQ(ExMapProgress::EstimateDistance(100, 100).m_Progress, 0.0f);
	EXPECT_FLOAT_EQ(ExMapProgress::EstimateDistance(150, 100).m_Progress, 0.0f);
}

TEST(ExMapProgressDistance, MissingRouteOrStartDistanceStaysUnknown)
{
	EXPECT_FALSE(ExMapProgress::EstimateDistance(ExMapProgress::INF, 100).m_Valid);
	EXPECT_FALSE(ExMapProgress::EstimateDistance(-1, 100).m_Valid);
	EXPECT_FALSE(ExMapProgress::EstimateDistance(40, -1).m_Valid);
	EXPECT_FALSE(ExMapProgress::EstimateDistance(40, 0).m_Valid);
	EXPECT_FALSE(ExMapProgress::EstimateDistance(40, ExMapProgress::INF).m_Valid);
}

TEST(ExMapProgress, SpectatorUsesDistanceToFinishWithoutCheckpointHistory)
{
	auto Map = MakeProgressLine(11);
	Map.SetTile(2, ExMapProgress::MakeTile(TILE_TIME_CHECKPOINT_FIRST));
	Map.SetTile(8, ExMapProgress::MakeTile(TILE_TIME_CHECKPOINT_FIRST + 1));
	Map.Finalize();
	ExMapProgress::CPlayer Player;
	const auto MidRun = MoveProgressPlayer(Player, Map, 6, 0, false);
	ASSERT_TRUE(MidRun.m_Valid);
	EXPECT_FLOAT_EQ(MidRun.m_Progress, 0.6f);
	MoveProgressPlayer(Player, Map, 8, 0, false);
	EXPECT_FLOAT_EQ(MoveProgressPlayer(Player, Map, 5, 0, false).m_Progress, 0.5f);
	EXPECT_FLOAT_EQ(MoveProgressPlayer(Player, Map, 2, 0, false).m_Progress, 0.2f);
	EXPECT_FLOAT_EQ(MoveProgressPlayer(Player, Map, 1, 0, false).m_Progress, 0.1f);
	EXPECT_FALSE(Player.UsesSegmentRoute());
}

TEST(ExMapProgress, DragThroughFreezeUsesRouteLengthAndCanGoBack)
{
	auto Map = MakeProgressLine(11);
	for(int Index = 4; Index <= 6; ++Index)
		Map.SetTile(Index, ExMapProgress::MakeTile(TILE_FREEZE));
	Map.Finalize();
	ExMapProgress::CPlayer Player;
	EXPECT_FLOAT_EQ(MoveProgressPlayer(Player, Map, 0).m_Progress, 0.0f);
	const auto InWater = MoveProgressPlayer(Player, Map, 5);
	ASSERT_TRUE(InWater.m_Valid);
	EXPECT_FLOAT_EQ(InWater.m_Progress, 0.5f);
	EXPECT_FLOAT_EQ(MoveProgressPlayer(Player, Map, 7).m_Progress, 0.7f);
	EXPECT_FLOAT_EQ(MoveProgressPlayer(Player, Map, 3).m_Progress, 0.3f);
	EXPECT_FLOAT_EQ(MoveProgressPlayer(Player, Map, 10).m_Progress, 1.0f);
	EXPECT_FLOAT_EQ(MoveProgressPlayer(Player, Map, 0).m_Progress, 0.0f);
}

TEST(ExMapProgress, SafeDetourStillWinsButPenaltyDoesNotBecomeLength)
{
	ExMapProgress::CMap Map(5, 2);
	for(int Index = 0; Index < 10; ++Index)
		Map.SetTile(Index, ExMapProgress::MakeTile(TILE_AIR));
	Map.SetTile(0, ExMapProgress::MakeTile(TILE_START));
	Map.SetTile(4, ExMapProgress::MakeTile(TILE_FINISH));
	Map.SetTile(1, ExMapProgress::MakeTile(TILE_FREEZE));
	Map.SetTile(2, ExMapProgress::MakeTile(TILE_FREEZE));
	Map.Finalize();
	ExMapProgress::CField Field;
	Field.Start(Map, 0);
	while(!Field.Complete())
		Field.Step(Map, 1);
	EXPECT_EQ(Field.Length(0), 6);
	EXPECT_EQ(Field.Next(0), 5);
}

TEST(ExMapProgress, OneWetTileNeverWinsAgainstAnEntirelyDryDetour)
{
	ExMapProgress::CMap Map(3, 7);
	Map.SetTile(0, ExMapProgress::MakeTile(TILE_START));
	Map.SetTile(1, ExMapProgress::MakeTile(TILE_FREEZE));
	Map.SetTile(2, ExMapProgress::MakeTile(TILE_FINISH));
	for(int Row = 1; Row < 6; ++Row)
		Map.SetTile(3 * Row + 1, ExMapProgress::MakeTile(TILE_SOLID));
	Map.Finalize();
	ExMapProgress::CField Field;
	Field.Start(Map, 0);
	while(!Field.Complete())
		Field.Step(Map, 1);
	EXPECT_EQ(Field.Cost(0).m_Risk, 0);
	EXPECT_EQ(Field.Length(0), 14);
	EXPECT_EQ(Field.Next(0), 3);
}

TEST(ExMapProgress, StandingCorridorUnderDeathRemainsReachableAndRiskDoesNotStack)
{
	ExMapProgress::CMap Map(5, 3);
	for(int X = 0; X < 5; ++X)
	{
		Map.SetTile(X, ExMapProgress::MakeTile(TILE_AIR, TILE_DEATH));
		Map.SetTile(10 + X, ExMapProgress::MakeTile(TILE_NOHOOK));
	}
	Map.SetTile(5, ExMapProgress::MakeTile(TILE_START));
	Map.SetTile(7, ExMapProgress::MakeTile(TILE_AIR, TILE_FREEZE));
	Map.SetTile(9, ExMapProgress::MakeTile(TILE_FINISH));
	Map.Finalize();
	EXPECT_TRUE(Map.Tile(6).m_Grounded);
	EXPECT_TRUE(Map.Tile(6).m_NearDeath);
	EXPECT_FALSE(Map.Tile(7).m_Grounded);
	ExMapProgress::CField Field;
	Field.Start(Map, 0);
	while(!Field.Complete())
		Field.Step(Map, 1);
	EXPECT_EQ(Field.Cost(5).m_Risk, 4);
	EXPECT_EQ(Field.Cost(5).m_Water, 1);
	EXPECT_EQ(Field.Length(5), 4);
	EXPECT_EQ(Field.Next(5), 6);
	EXPECT_EQ(Field.Length(0), -1);
}

TEST(ExMapProgress, EqualExposurePrefersDryAndThenGroundedRoutes)
{
	for(bool Hazards : {false, true})
	{
		SCOPED_TRACE(Hazards);
		ExMapProgress::CMap Map(5, 6);
		for(int Index = 0; Index < Map.Size(); ++Index)
			Map.SetTile(Index, ExMapProgress::MakeTile(TILE_SOLID));
		for(int Index : {6, 7, 8, 16, 17, 18})
			Map.SetTile(Index, ExMapProgress::MakeTile(TILE_AIR));
		Map.SetTile(11, ExMapProgress::MakeTile(TILE_START));
		Map.SetTile(13, ExMapProgress::MakeTile(TILE_FINISH));
		if(Hazards)
		{
			// 同为一格风险时，让干路多绕两步，且下面没有地面，以区分各项优先级。
			Map.SetTile(7, ExMapProgress::MakeTile(TILE_FREEZE));
			Map.SetTile(17, ExMapProgress::MakeTile(TILE_SOLID));
			Map.SetTile(25, ExMapProgress::MakeTile(TILE_DEATH));
			for(int Index : {21, 22, 23, 26, 27, 28})
				Map.SetTile(Index, ExMapProgress::MakeTile(TILE_AIR));
		}
		Map.Finalize();
		ExMapProgress::CField Field;
		Field.Start(Map, 0);
		while(!Field.Complete())
			Field.Step(Map, 1);
		EXPECT_EQ(Field.Cost(11).m_Risk, Hazards ? 1 : 0);
		EXPECT_EQ(Field.Cost(11).m_Water, 0);
		EXPECT_EQ(Field.Length(11), Hazards ? 6 : 4);
		EXPECT_EQ(Field.Next(11), 16);
	}
}

TEST(ExMapProgress, StandingOnStopperAndDeathProximityAtMapEdge)
{
	ExMapProgress::CMap Map(3, 2);
	Map.SetTile(2, ExMapProgress::MakeTile(TILE_DEATH));
	Map.SetTile(3, ExMapProgress::MakeTile(TILE_AIR, TILE_AIR, 0, 0, CANTMOVE_DOWN));
	Map.Finalize();
	EXPECT_FALSE(Map.Tile(3).m_NearDeath);
	EXPECT_TRUE(Map.Tile(4).m_NearDeath);
	EXPECT_TRUE(Map.Tile(3).m_Grounded);
	EXPECT_FALSE(Map.Tile(4).m_Grounded);
}

TEST(ExMapProgress, DeepFreezeIsPassableButDeathAndSolidAreNot)
{
	for(const int Tile : {TILE_DFREEZE, TILE_LFREEZE, TILE_DEATH, TILE_SOLID, TILE_NOHOOK})
	{
		auto Map = MakeProgressLine(5);
		Map.SetTile(2, ExMapProgress::MakeTile(Tile));
		Map.Finalize();
		ExMapProgress::CField Field;
		Field.Start(Map, 0);
		while(!Field.Complete())
			Field.Step(Map, 1);
		EXPECT_EQ(Field.Length(0), Tile == TILE_DFREEZE || Tile == TILE_LFREEZE ? 4 : -1);
	}
}

TEST(ExMapProgress, DirectTeleportLinksRoomsWithoutCountingItsWorldDistance)
{
	auto Map = MakeProgressLine(9);
	Map.SetTile(2, ExMapProgress::MakeTile(TILE_AIR, TILE_AIR, TILE_TELEINEVIL, 17));
	Map.SetTile(3, ExMapProgress::MakeTile(TILE_SOLID));
	Map.SetTile(6, ExMapProgress::MakeTile(TILE_AIR, TILE_AIR, TILE_TELEOUT, 17));
	Map.Finalize();
	ExMapProgress::CField Field;
	Field.Start(Map, 0);
	while(!Field.Complete())
		Field.Step(Map, 1);
	EXPECT_EQ(Field.Length(0), 4);
	EXPECT_EQ(Field.Next(2), 6);
	EXPECT_EQ(Field.Length(2), Field.Length(6));
}

TEST(ExMapProgress, TeleportLandingCountsRiskButNotDistance)
{
	auto Map = MakeProgressLine(9);
	Map.SetTile(2, ExMapProgress::MakeTile(TILE_AIR, TILE_AIR, TILE_TELEIN, 17));
	Map.SetTile(3, ExMapProgress::MakeTile(TILE_SOLID));
	Map.SetTile(6, ExMapProgress::MakeTile(TILE_AIR, TILE_FREEZE, TILE_TELEOUT, 17));
	Map.Finalize();
	ExMapProgress::CField Field;
	Field.Start(Map, 0);
	while(!Field.Complete())
		Field.Step(Map, 1);
	EXPECT_EQ(Field.Cost(0).m_Risk, 1);
	EXPECT_EQ(Field.Cost(2).m_Water, 1);
	EXPECT_EQ(Field.Length(2), Field.Length(6));
	EXPECT_EQ(Field.Next(2), 6);
}

TEST(ExMapProgress, CheckpointReturnUsesRecordedNumberAndFallsBackToEarlierExit)
{
	auto Map = MakeProgressLine(9);
	Map.SetTile(1, ExMapProgress::MakeTile(ENTITY_OFFSET + ENTITY_SPAWN));
	Map.SetTile(2, ExMapProgress::MakeTile(TILE_AIR, TILE_AIR, TILE_TELECHECKINEVIL, 0));
	Map.SetTile(3, ExMapProgress::MakeTile(TILE_SOLID));
	Map.SetTile(6, ExMapProgress::MakeTile(TILE_AIR, TILE_AIR, TILE_TELECHECKOUT, 2));
	Map.Finalize();
	ExMapProgress::CField Field;
	Field.Start(Map, 4);
	while(!Field.Complete())
		Field.Step(Map, 1);
	EXPECT_EQ(Field.Next(2), 6);
	EXPECT_EQ(Field.Length(0), 4);
	Field.Start(Map, 1);
	while(!Field.Complete())
		Field.Step(Map, 1);
	EXPECT_EQ(Field.Length(0), -1);
}

TEST(ExMapProgress, CheckpointReturnWithoutExitGoesToSpawn)
{
	auto Map = MakeProgressLine(9);
	Map.SetTile(2, ExMapProgress::MakeTile(TILE_AIR, TILE_AIR, TILE_TELECHECKIN, 0));
	Map.SetTile(3, ExMapProgress::MakeTile(TILE_SOLID));
	Map.SetTile(6, ExMapProgress::MakeTile(ENTITY_OFFSET + ENTITY_SPAWN));
	Map.Finalize();
	ExMapProgress::CField Field;
	Field.Start(Map, 0);
	while(!Field.Complete())
		Field.Step(Map, 1);
	EXPECT_EQ(Field.Next(2), 6);
	EXPECT_EQ(Field.Length(0), 4);
}

TEST(ExMapProgress, TimeCheckpointsDivideStagesAndBacktrackingDecreasesProgress)
{
	auto Map = MakeProgressLine(11);
	Map.SetTile(2, ExMapProgress::MakeTile(TILE_AIR, TILE_TIME_CHECKPOINT_FIRST));
	Map.SetTile(8, ExMapProgress::MakeTile(TILE_TIME_CHECKPOINT_FIRST + 1));
	Map.Finalize();
	ASSERT_EQ(Map.CheckpointCount(), 2);
	ExMapProgress::CPlayer Player;
	MoveProgressPlayer(Player, Map, 0);
	EXPECT_NEAR(MoveProgressPlayer(Player, Map, 2).m_Progress, 1.0f / 3.0f, 0.001f);
	EXPECT_NEAR(MoveProgressPlayer(Player, Map, 5).m_Progress, 0.5f, 0.001f);
	EXPECT_NEAR(MoveProgressPlayer(Player, Map, 8).m_Progress, 2.0f / 3.0f, 0.001f);
	EXPECT_NEAR(MoveProgressPlayer(Player, Map, 9).m_Progress, 5.0f / 6.0f, 0.001f);
	MoveProgressPlayer(Player, Map, 8);
	EXPECT_NEAR(MoveProgressPlayer(Player, Map, 7).m_Progress, 11.0f / 18.0f, 0.001f);
	EXPECT_NEAR(MoveProgressPlayer(Player, Map, 3).m_Progress, 7.0f / 18.0f, 0.001f);
	MoveProgressPlayer(Player, Map, 2);
	EXPECT_NEAR(MoveProgressPlayer(Player, Map, 1).m_Progress, 1.0f / 6.0f, 0.001f);
}

TEST(ExMapProgress, MissingAndReversedCheckpointOrderFallBackToWholeMap)
{
	for(const bool Reversed : {false, true})
	{
		auto Map = MakeProgressLine(11);
		Map.SetTile(2, ExMapProgress::MakeTile(TILE_TIME_CHECKPOINT_FIRST + 1));
		if(Reversed)
			Map.SetTile(8, ExMapProgress::MakeTile(TILE_TIME_CHECKPOINT_FIRST));
		Map.Finalize();
		ExMapProgress::CPlayer Player;
		MoveProgressPlayer(Player, Map, 0);
		const auto Estimate = MoveProgressPlayer(Player, Map, 5);
		ASSERT_TRUE(Estimate.m_Valid);
		EXPECT_FLOAT_EQ(Estimate.m_Progress, 0.5f);
	}
}

TEST(ExMapProgress, MidRunEnableCanEstimateWithoutHavingSeenStart)
{
	auto Map = MakeProgressLine(11);
	Map.Finalize();
	ExMapProgress::CPlayer Player;
	const auto Estimate = MoveProgressPlayer(Player, Map, 6);
	ASSERT_TRUE(Estimate.m_Valid);
	EXPECT_FLOAT_EQ(Estimate.m_Progress, 0.6f);
}

TEST(ExMapProgress, MainAndDummyCheckpointStatesAreIndependent)
{
	auto Map = MakeProgressLine(9);
	Map.SetTile(1, ExMapProgress::MakeTile(ENTITY_OFFSET + ENTITY_SPAWN));
	Map.SetTile(2, ExMapProgress::MakeTile(TILE_AIR, TILE_AIR, TILE_TELECHECKIN, 0));
	Map.SetTile(3, ExMapProgress::MakeTile(TILE_SOLID));
	Map.SetTile(6, ExMapProgress::MakeTile(TILE_AIR, TILE_AIR, TILE_TELECHECKOUT, 2));
	Map.Finalize();
	ExMapProgress::CPlayer Main;
	ExMapProgress::CPlayer Dummy;
	EXPECT_TRUE(MoveProgressPlayer(Main, Map, 1, 2).m_Valid);
	EXPECT_FALSE(MoveProgressPlayer(Dummy, Map, 1, 0).m_Valid);
	EXPECT_FALSE(MoveProgressPlayer(Main, Map, 1, 0).m_Valid);
	EXPECT_TRUE(MoveProgressPlayer(Dummy, Map, 1, 2).m_Valid);
}

TEST(ExMapProgress, OneWayRestrictionsAreRespectedAndEmptyMapsStayUnknown)
{
	auto Map = MakeProgressLine(5);
	Map.SetTile(2, ExMapProgress::MakeTile(TILE_AIR, TILE_AIR, 0, 0, CANTMOVE_RIGHT));
	Map.Finalize();
	ExMapProgress::CField Field;
	Field.Start(Map, 0);
	while(!Field.Complete())
		Field.Step(Map, 1);
	EXPECT_EQ(Field.Length(0), -1);
	ExMapProgress::CMap Empty(1, 1);
	Empty.Finalize();
	ExMapProgress::CPlayer Player;
	EXPECT_FALSE(MoveProgressPlayer(Player, Empty, 0).m_Valid);
}

TEST(ExMapTerrain, CubicFalloffUsesExactEuclideanDistanceAndInclusiveRadius)
{
	ExMapProgress::CMap Map(25, 6);
	Map.SetTile(0, ExMapProgress::MakeTile(TILE_AIR, TILE_FREEZE));
	Map.Finalize();
	EXPECT_EQ(Map.Tile(0).m_Penalty, 500000);
	EXPECT_EQ(Map.Tile(1).m_Penalty, 100000);
	EXPECT_EQ(Map.Tile(26).m_Penalty, 88081);
	EXPECT_EQ(Map.Tile(27).m_Penalty, 67313);
	EXPECT_EQ(Map.Tile(4 * 25 + 3).m_Penalty, 21600);
	EXPECT_EQ(Map.Tile(10).m_Penalty, 100);
	EXPECT_EQ(Map.Tile(25 + 10).m_Penalty, 0);
}

TEST(ExMapTerrain, StrongestHazardWinsWithoutStackingOrDoubleCountingRisk)
{
	ExMapProgress::CMap Map(24, 3);
	Map.SetTile(0, ExMapProgress::MakeTile(TILE_DEATH));
	Map.SetTile(1, ExMapProgress::MakeTile(TILE_LFREEZE));
	Map.SetTile(24, ExMapProgress::MakeTile(TILE_DFREEZE));
	Map.SetTile(26, ExMapProgress::MakeTile(TILE_NOHOOK));
	Map.Finalize();
	EXPECT_EQ(Map.Tile(1).m_Penalty, 1000000);
	EXPECT_EQ(Map.Tile(24).m_Penalty, 1000000);
	EXPECT_EQ(Map.Tile(20).m_Penalty, 125);
	EXPECT_EQ(Map.Tile(21).m_Penalty, 0);

	auto Line = MakeProgressLine(5);
	Line.SetTile(1, ExMapProgress::MakeTile(TILE_FREEZE));
	Line.SetTile(3, ExMapProgress::MakeTile(TILE_AIR, TILE_DFREEZE));
	Line.Finalize();
	EXPECT_EQ(Line.Tile(2).m_Penalty, 100000);
}

TEST(ExMapTerrain, FloorsDoNotRepelAndCeilingsAndSideWallsDo)
{
	ExMapProgress::CMap Map(10, 3);
	Map.SetTile(10, ExMapProgress::MakeTile(TILE_START));
	Map.SetTile(19, ExMapProgress::MakeTile(TILE_FINISH));
	for(int X = 0; X < 10; ++X)
		Map.SetTile(20 + X, ExMapProgress::MakeTile(X % 2 ? TILE_SOLID : TILE_NOHOOK));
	Map.Finalize();
	ExMapProgress::CField Field;
	Field.Start(Map, 0);
	Field.Step(Map, 100);
	EXPECT_EQ(Field.Cost(10).m_Effort, 9000);
	EXPECT_EQ(Field.Cost(10).m_Unsupported, 0);
	EXPECT_EQ(Field.Length(10), 9);

	ExMapProgress::CMap Wall(10, 3);
	Wall.SetTile(10, ExMapProgress::MakeTile(TILE_AIR, TILE_NOHOOK));
	Wall.Finalize();
	EXPECT_EQ(Wall.Tile(0).m_Penalty, 0);
	EXPECT_EQ(Wall.Tile(1).m_Penalty, 0);
	EXPECT_EQ(Wall.Tile(11).m_Penalty, 10000);
	EXPECT_EQ(Wall.Tile(20).m_Penalty, 10000);
	EXPECT_EQ(Wall.Tile(15).m_Penalty, 80);
	EXPECT_EQ(Wall.Tile(16).m_Penalty, 0);
}

TEST(ExMapTerrain, UnfreezeTilesAndStopperDoNotAddTerrainCost)
{
	auto Map = MakeProgressLine(5);
	Map.SetTile(1, ExMapProgress::MakeTile(TILE_UNFREEZE, TILE_DUNFREEZE));
	Map.SetTile(2, ExMapProgress::MakeTile(TILE_LUNFREEZE, TILE_AIR, 0, 0, CANTMOVE_DOWN));
	Map.Finalize();
	ExMapProgress::CField Field;
	Field.Start(Map, 0);
	Field.Step(Map, 10);
	EXPECT_EQ(Field.Cost(0).m_Effort, 4000);
	EXPECT_EQ(Field.Cost(0).m_Unsupported, 3);
}

TEST(ExMapTerrain, SlightlyLongerDryRouteAvoidsTheWaterEdge)
{
	ExMapProgress::CMap Map(9, 3);
	Map.SetTile(9, ExMapProgress::MakeTile(TILE_START));
	Map.SetTile(17, ExMapProgress::MakeTile(TILE_FINISH));
	for(int X = 1; X < 8; ++X)
		Map.SetTile(X, ExMapProgress::MakeTile(TILE_FREEZE));
	Map.Finalize();
	ExMapProgress::CField Field;
	Field.Start(Map, 0);
	Field.Step(Map, 128);
	EXPECT_EQ(Field.Length(9), 10);
	EXPECT_EQ(Field.Next(9), 18);
	EXPECT_EQ(Field.Cost(9).m_Risk, 0);
	EXPECT_EQ(Field.Cost(9).m_Water, 0);
}

TEST(ExMapTerrain, WideCorridorMovesAwayFromBothBanksAcrossBudgetsAndBlockEdges)
{
	constexpr int Width = 530;
	const auto MakeCorridor = [] {
		ExMapProgress::CMap Map(Width, 13);
		for(int X = 0; X < Width; ++X)
		{
			Map.SetTile(X, ExMapProgress::MakeTile(TILE_FREEZE));
			Map.SetTile(12 * Width + X, ExMapProgress::MakeTile(TILE_LFREEZE));
		}
		Map.SetTile(Width, ExMapProgress::MakeTile(TILE_START));
		Map.SetTile(2 * Width - 1, ExMapProgress::MakeTile(TILE_FINISH));
		return Map;
	};
	auto Map = MakeCorridor();
	auto Sliced = MakeCorridor();
	Map.Finalize();
	for(int I = 0; I < Sliced.Size() * 4 && !Sliced.Finalized(); ++I)
		Sliced.FinalizeStep(1);
	ASSERT_TRUE(Sliced.Ready());
	ExMapProgress::CField Full, Partial;
	Full.Start(Map, 0);
	Partial.Start(Sliced, 0);
	Full.Step(Map, Map.Size() * 5);
	for(int I = 0; I < Sliced.Size() * 5 && !Partial.Complete(); ++I)
		Partial.Step(Sliced, 1);
	std::vector<int> vFull, vPartial;
	ASSERT_TRUE(Full.BuildRoute(Width, vFull));
	ASSERT_TRUE(Partial.BuildRoute(Width, vPartial));
	EXPECT_EQ(vFull, vPartial);
	EXPECT_EQ(Full.Cost(Width), Partial.Cost(Width));
	EXPECT_NE(std::find(vFull.begin(), vFull.end(), 6 * Width + 256), vFull.end());
	EXPECT_EQ(Full.Length(Width), Width - 1 + 10);
}

TEST(ExMapTerrain, OneWayPassageThroughFreezeCountsOnlyEnteredTiles)
{
	auto Map = MakeProgressLine(5);
	Map.SetTile(1, ExMapProgress::MakeTile(TILE_AIR, TILE_AIR, 0, 0, CANTMOVE_LEFT));
	Map.SetTile(2, ExMapProgress::MakeTile(TILE_DFREEZE));
	Map.Finalize();
	ExMapProgress::CField Field;
	Field.Start(Map, 0);
	Field.Step(Map, 32);
	EXPECT_EQ(Field.Length(0), 4);
	EXPECT_EQ(Field.Cost(0).m_Water, 1);
	EXPECT_EQ(Field.Cost(1).m_Effort - Field.Cost(2).m_Effort, 501000);
	EXPECT_EQ(Field.Cost(2).m_Effort - Field.Cost(3).m_Effort, 101000);
	EXPECT_EQ(Field.Cost(2).m_Risk, 0);
	EXPECT_EQ(Field.Cost(4), ExMapProgress::SRouteCost::Zero());
}

TEST(ExMapTerrain, MultiExitTeleportPaysOnlyLandingPenaltyAndCannotWalkPastInput)
{
	auto Map = MakeProgressLine(15);
	Map.SetTile(1, ExMapProgress::MakeTile(TILE_AIR, TILE_AIR, TILE_TELEIN, 3));
	Map.SetTile(2, ExMapProgress::MakeTile(TILE_FINISH));
	Map.SetTile(3, ExMapProgress::MakeTile(TILE_SOLID));
	Map.SetTile(4, ExMapProgress::MakeTile(TILE_AIR, TILE_AIR, TILE_TELEOUT, 3));
	Map.SetTile(8, ExMapProgress::MakeTile(TILE_FREEZE, TILE_AIR, TILE_TELEOUT, 3));
	Map.Finalize();
	ExMapProgress::CField Field;
	Field.Start(Map, 0);
	for(int I = 0; I < 64 && !Field.Complete(); ++I)
		Field.Step(Map, 1);
	ASSERT_EQ(Field.Next(1), 8);
	EXPECT_EQ(Field.Cost(1).m_Effort - Field.Cost(8).m_Effort, 500000);
	EXPECT_EQ(Field.Length(1), Field.Length(8));
	EXPECT_EQ(Field.Length(0), 7);
}

TEST(ExMapTerrain, EffortAndLengthSaturateBeforeOverflow)
{
	using ExMapProgress::SRouteCost;
	const SRouteCost Infinite;
	EXPECT_EQ(Infinite.AddTile(false, false, 0, true), Infinite);
	auto Cost = SRouteCost::Zero();
	Cost.m_Effort = ExMapProgress::EFFORT_INF - 1000;
	EXPECT_EQ(Cost.AddTile(false, false, 0, false), Infinite);
	EXPECT_EQ(Cost.AddTile(false, false, 0, false, true), Cost);
	Cost = SRouteCost::Zero();
	Cost.m_Length = ExMapProgress::INF - 1;
	EXPECT_EQ(Cost.AddTile(false, false, 0, true), Infinite);
	Cost = SRouteCost::Zero();
	for(int I = 0; I < 5000; ++I)
		Cost = Cost.AddTile(true, true, 1000000, false);
	EXPECT_EQ(Cost.m_Effort, 5005000000LL);
	EXPECT_EQ(Cost.m_Risk, 5000);
	EXPECT_EQ(Cost.m_Water, 5000);
}

TEST(ExMapProgress, SparseScanKeepsDefaultAirAcrossUnwrittenRowsAndRestarts)
{
	constexpr int Width = 2101;
	ExMapProgress::CMap Map(Width, 1);
	Map.SetTile(4, ExMapProgress::MakeTile(TILE_FINISH));
	Map.SetTile(0, ExMapProgress::MakeTile(TILE_START));
	EXPECT_FALSE(Map.Tile(Width - 1).Blocked());
	Map.FinalizeStep(5);
	ASSERT_FALSE(Map.Finalized());
	Map.Finalize();
	ASSERT_TRUE(Map.Ready());

	ExMapProgress::CField Field;
	Field.Start(Map, 0);
	Field.Step(Map, Width);
	ASSERT_TRUE(Field.Settled(Width - 1));
	EXPECT_EQ(Field.Length(Width - 1), Width - 5);
	Field.Start(Map, 1);
	EXPECT_FALSE(Field.Settled(Width - 1));
	EXPECT_EQ(Field.Next(Width - 1), -1);
	Field.Step(Map, 8);
	EXPECT_TRUE(Field.Settled(4));
	EXPECT_EQ(Field.Length(Width - 1), -1);
	Field.Step(Map, Width);
	std::vector<int> vRoute;
	ASSERT_TRUE(Field.BuildRoute(Width - 1, vRoute));
	EXPECT_EQ(vRoute.size(), (size_t)Width - 4);
	EXPECT_EQ(vRoute.back(), 4);
}
