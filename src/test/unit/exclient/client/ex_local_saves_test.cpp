#include <game/client/components/exclient/local_saves.h>

#include <gtest/gtest.h>

TEST(ExLocalSaves, ParsesQuotedRowsAndPreservesOtherRecordsOnRemoval)
{
	const std::string Text = "Time,Players,Map,Code\n"
				 "2026,\"A, B\",Map,secret\n"
				 "2025,Other,OtherMap,secret\n"
				 "bad,row\n";
	const auto Entries = ExLocalSaves::ParseEntries(Text);
	ASSERT_EQ(Entries.size(), 2u);
	EXPECT_EQ(Entries[0].m_Players, "A, B");
	EXPECT_EQ(Entries[0].m_Code, "secret");
	std::string Updated;
	ASSERT_TRUE(ExLocalSaves::RemoveEntries(Text, "map", "secret", Updated));
	EXPECT_EQ(Updated, "Time,Players,Map,Code\n2025,Other,OtherMap,secret\nbad,row\n");
	std::string Unchanged;
	EXPECT_FALSE(ExLocalSaves::RemoveEntries(Updated, "Map", "secret", Unchanged));
}

TEST(ExLocalSaves, RejectsInvalidRepliesAndSelectsNewestDistinctCodes)
{
	EXPECT_EQ(ExLocalSaves::ParseReply("/ex Yes 2").m_Index, 2);
	EXPECT_EQ(ExLocalSaves::ParseReply("/ex No").m_Kind, ExLocalSaves::EReply::NO);
	EXPECT_EQ(ExLocalSaves::ParseReply("/ex Yes 0").m_Kind, ExLocalSaves::EReply::INVALID);
	EXPECT_EQ(ExLocalSaves::ParseReply("/qmore Yes").m_Kind, ExLocalSaves::EReply::NONE);
	const auto Entries = ExLocalSaves::ParseEntries(
		"Time,Players,Map,Code\n"
		"2024,\"Main, Dummy\",Map,old\n"
		"2025,\"Main, Dummy\",Map,new\n"
		"2023,\"Main, Dummy\",Map,new\n"
		"2026,\"Main, Dummy\",Other,other\n");
	const auto Candidates = ExLocalSaves::Candidates(Entries, "Map");
	ASSERT_EQ(Candidates.size(), 2u);
	EXPECT_EQ(Candidates[0].m_Code, "new");
	EXPECT_EQ(Candidates[1].m_Code, "old");
}

TEST(ExLocalSaves, KeepsRecordUntilConfirmedLoad)
{
	ExLocalSaves::CConfirmation Confirmation;
	ExLocalSaves::CConfirmation::SRequest Request;
	Request.m_Map = "Map";
	Request.m_Code = "secret";
	Request.m_Conn = 0;
	Request.m_Team = 1;
	Request.m_SentTick = 100;
	Request.m_Deadline = 500;
	Confirmation.Track(Request);
	EXPECT_EQ(Confirmation.Message(0, -1, "No such savegame for this map", "Map", 1, 200), ExLocalSaves::EResult::FAILED);
	EXPECT_EQ(Confirmation.Message(0, -1, "Loading successfully done", "Other", 1, 200), ExLocalSaves::EResult::NONE);
	EXPECT_EQ(Confirmation.Message(0, -1, "Loading successfully done", "Map", 1, 501), ExLocalSaves::EResult::NONE);
	EXPECT_EQ(Confirmation.Message(0, -1, "Loading successfully done", "Map", 1, 200), ExLocalSaves::EResult::SUCCESS);
	Confirmation.Reset();
	EXPECT_FALSE(Confirmation.Active());
}

TEST(ExLocalSaves, RemovalDeletesMatchingDuplicatesAndKeepsOtherCodes)
{
	const std::string Text = "Time,Players,Map,Code\n"
				 "2026,A,Map,secret\n"
				 "2025,A,map,secret\n"
				 "2024,A,Map,other\n"
				 "2023,A,Map,SECRET\n"
				 "2022,A,OtherMap,secret\n";
	const std::string Expected = "Time,Players,Map,Code\n"
				     "2024,A,Map,other\n"
				     "2023,A,Map,SECRET\n"
				     "2022,A,OtherMap,secret\n";
	std::string Updated;
	ASSERT_TRUE(ExLocalSaves::RemoveEntries(Text, "Map", "secret", Updated));
	EXPECT_EQ(Updated, Expected);
	std::string Repeated;
	EXPECT_FALSE(ExLocalSaves::RemoveEntries(Updated, "Map", "secret", Repeated));
	EXPECT_EQ(Repeated, Expected);
}

TEST(ExLocalSaves, RemovalPreservesBomLineEndingsAndUnterminatedRecords)
{
	const std::string Text = "\xef\xbb\xbfTime,Players,Map,Code\r\n"
				 "2026,A,Map,secret\r\n"
				 "2025,B,OtherMap,keep\r\n"
				 "bad,row";
	std::string Updated;
	ASSERT_TRUE(ExLocalSaves::RemoveEntries(Text, "Map", "secret", Updated));
	EXPECT_EQ(Updated, "\xef\xbb\xbfTime,Players,Map,Code\r\n2025,B,OtherMap,keep\r\nbad,row");
}

TEST(ExLocalSaves, PlayerChatCannotConfirmLoad)
{
	ExLocalSaves::CConfirmation Confirmation;
	Confirmation.Track({"Map", "secret", 0, 1, 100, false, 500});
	EXPECT_EQ(Confirmation.Message(0, 2, "Loading successfully done", "Map", 1, 200), ExLocalSaves::EResult::NONE);
	EXPECT_EQ(Confirmation.Message(0, -1, "Loading successfully done", "Map", 2, 200), ExLocalSaves::EResult::NONE);
	EXPECT_EQ(Confirmation.Message(0, -1, "存档载入成功", "Map", 1, 200), ExLocalSaves::EResult::SUCCESS);
}

TEST(ExLocalSaves, OverlappingLoadCodesCannotConfirmWhichRecordWasConsumed)
{
	ExLocalSaves::CConfirmation Confirmation;
	Confirmation.Track({"Map", "first", 0, 1, 200, false, 500});
	Confirmation.Track({"Map", "second", 0, 1, 201, false, 500});
	EXPECT_EQ(Confirmation.Message(0, -1, "Loading successfully done", "Map", 1, 250), ExLocalSaves::EResult::FAILED);
	EXPECT_FALSE(Confirmation.RestoredRace("Map", 1, 250, 50, 50, 250));
}

TEST(ExLocalSaves, RestoredClockConfirmsLoadOnlyForPreviouslyIdleRace)
{
	ExLocalSaves::CConfirmation Confirmation;
	Confirmation.Track({"Map", "secret", 0, 1, 200, false, 500});
	EXPECT_FALSE(Confirmation.RestoredRace("Map", 1, 199, 50, 50, 250));
	EXPECT_FALSE(Confirmation.RestoredRace("Map", 1, 250, 200, 50, 250));
	EXPECT_FALSE(Confirmation.RestoredRace("Map", 1, 250, 50, 50, 501));
	EXPECT_TRUE(Confirmation.RestoredRace("Map", 1, 250, 50, 50, 250));
	Confirmation.Reset();
	EXPECT_FALSE(Confirmation.RestoredRace("Map", 1, 250, 50, 50, 250));
	Confirmation.Track({"Map", "secret", 0, 1, 200, true, 500});
	EXPECT_FALSE(Confirmation.RestoredRace("Map", 1, 250, 50, 50, 250));
}

TEST(ExLocalSaves, RestoreWaitsForBothPlayersAndRejectsForeignTeamMember)
{
	ExLocalSaves::CRestore Restore;
	ExLocalSaves::SEntry Entry{"2026", "Main, Dummy", "Map", "secret"};
	Restore.Begin(Entry, {"Main", "Dummy"}, 100, 10);
	ExLocalSaves::CRestore::SWorld World;
	World.m_Map = "Map";
	World.m_Online = true;
	EXPECT_EQ(Restore.Update(World, 100, 10), ExLocalSaves::EAction::CONNECT);
	World.m_DummyConnected = true;
	World.m_PlayersReady = true;
	World.m_CharactersReady = true;
	World.m_aNames = {"Main", "Dummy"};
	EXPECT_EQ(Restore.Update(World, 110, 10), ExLocalSaves::EAction::JOIN_MAIN);
	const int Team = Restore.Team();
	ASSERT_GT(Team, 0);
	World.m_aTeams[0] = Team;
	World.m_aTeamSizes[Team] = 2;
	EXPECT_EQ(Restore.Update(World, 120, 10), ExLocalSaves::EAction::FAILED);
	Restore.Reset();
	EXPECT_FALSE(Restore.Active());
}
