#include <game/client/components/exclient/recent_tee_skins.h>
#include <game/client/components/exclient/tee_skin_apply.h>

#include <gtest/gtest.h>

TEST(RecentTeeSkins, ReapplyingAnAppearanceMovesItToTheFront)
{
	CExRecentTeeSkins History;
	const SExRecentTeeSkin First{"default", true, 123, 456};
	const SExRecentTeeSkin Second{"bluekitty", false};
	ASSERT_TRUE(History.Record(First));
	ASSERT_TRUE(History.Record(Second));
	ASSERT_TRUE(History.Record(First));
	ASSERT_EQ(History.Entries().size(), 2u);
	EXPECT_EQ(History.Entries()[0], First);
	EXPECT_EQ(History.Entries()[1], Second);
	const uint64_t Revision = History.Revision();
	EXPECT_FALSE(History.Record(First));
	EXPECT_EQ(History.Revision(), Revision);
}

TEST(RecentTeeSkins, SameSkinWithDifferentCustomColorsKeepsBothAppearances)
{
	CExRecentTeeSkins History;
	History.Record({"default", true, 123, 456});
	History.Record({"default", true, 789, 456});
	History.Record({"default", false, 789, 456});
	ASSERT_EQ(History.Entries().size(), 3u);
	EXPECT_FALSE(History.Entries()[0].m_UseCustomColor);
	EXPECT_EQ(History.Entries()[1].m_ColorBody, 789u);
	EXPECT_EQ(History.Entries()[2].m_ColorBody, 123u);
}

TEST(RecentTeeSkins, DisabledColorsDoNotCreateDuplicateRecords)
{
	CExRecentTeeSkins History;
	ASSERT_TRUE(History.Record({"default", false, 123, 456}));
	EXPECT_FALSE(History.Record({"default", false, 987, 654}));
	ASSERT_EQ(History.Entries().size(), 1u);
	EXPECT_EQ(History.Entries()[0].m_ColorBody, 0u);
	EXPECT_EQ(History.Entries()[0].m_ColorFeet, 0u);
}

TEST(RecentTeeSkins, CapacityEvictsTheLeastRecentlyAppliedAppearance)
{
	CExRecentTeeSkins History;
	for(int Index = 0; Index < 20; ++Index)
		ASSERT_TRUE(History.Record({"skin" + std::to_string(Index), false}));
	History.Record({"skin0", false});
	History.Record({"skin20", false});
	ASSERT_EQ(History.Entries().size(), 20u);
	EXPECT_EQ(History.Entries().front().m_Name, "skin20");
	EXPECT_EQ(History.Entries()[1].m_Name, "skin0");
	EXPECT_EQ(History.Entries().back().m_Name, "skin2");
}

TEST(RecentTeeSkins, InvalidNamesLeaveExistingHistoryUnchanged)
{
	CExRecentTeeSkins History;
	History.Record({"default", false});
	const uint64_t Revision = History.Revision();
	for(const std::string &Name : {std::string{}, std::string("../default"), std::string("bad\nname"), std::string(MAX_SKIN_LENGTH, 'a')})
	{
		SCOPED_TRACE(Name);
		EXPECT_FALSE(History.Record({Name, false}));
	}
	EXPECT_EQ(History.Revision(), Revision);
	ASSERT_EQ(History.Entries().size(), 1u);
	EXPECT_EQ(History.Entries().front().m_Name, "default");
}

TEST(RecentTeeSkins, SavedEntriesReplayInTheSameOrderWithColors)
{
	CExRecentTeeSkins History;
	History.Record({"default", false});
	History.Record({"bluekitty", true, 0x123456, 0xabcdef});
	History.Record({"default", true, 0x123456, 0x654321});
	CExRecentTeeSkins Restored;
	History.ForEachSavedEntry([&](const SExRecentTeeSkin &Entry) { Restored.Record(Entry); });
	EXPECT_EQ(Restored.Entries(), History.Entries());
	History.ForEachSavedEntry([&](const SExRecentTeeSkin &Entry) { Restored.Record(Entry); });
	EXPECT_EQ(Restored.Entries(), History.Entries());
}

TEST(RecentTeeSkins, ClearRemovesSavedRecordsAndAllowsRecordingAgain)
{
	CExRecentTeeSkins History;
	History.Record({"default", false});
	const uint64_t Revision = History.Revision();
	History.Clear();
	EXPECT_TRUE(History.Entries().empty());
	EXPECT_GT(History.Revision(), Revision);
	int SavedCount = 0;
	History.ForEachSavedEntry([&](const SExRecentTeeSkin &) { ++SavedCount; });
	EXPECT_EQ(SavedCount, 0);
	const uint64_t ClearedRevision = History.Revision();
	History.Clear();
	EXPECT_EQ(History.Revision(), ClearedRevision);
	EXPECT_TRUE(History.Record({"default", false}));
}

TEST(RecentTeeSkins, VisibleOrderKeepsASecondClickOnTheSameAppearance)
{
	const SExRecentTeeSkin First{"default", false};
	const SExRecentTeeSkin Second{"bluekitty", false};
	const SExRecentTeeSkin New{"default", true, 123, 456};
	const std::vector<SExRecentTeeSkin> Visible{First, Second};
	EXPECT_EQ(ExStableRecentTeeSkinOrder({Second, First}, Visible), Visible);
	EXPECT_EQ(ExStableRecentTeeSkinOrder({New, Second}, Visible), (std::vector<SExRecentTeeSkin>{New, Second}));
	EXPECT_EQ(ExStableRecentTeeSkinOrder({Second, First}, {}), (std::vector<SExRecentTeeSkin>{Second, First}));
	EXPECT_TRUE(ExStableRecentTeeSkinOrder({}, Visible).empty());
}

TEST(RecentTeeSkins, MainAndDummyShareHistoryWithoutChangingTheControlledCharacter)
{
	CConfig Config{};
	str_copy(Config.m_ClPlayerSkin, "default");
	str_copy(Config.m_ClDummySkin, "bluekitty");
	Config.m_ClPlayerUseCustomColor = 1;
	Config.m_ClPlayerColorBody = 0x123456;
	Config.m_ClPlayerColorFeet = 0xabcdef;
	Config.m_ClDummyUseCustomColor = 0;
	Config.m_ClDummy = 0;
	const SExRecentTeeSkin Main = ExCurrentTeeSkin(Config, false);
	const SExRecentTeeSkin Dummy = ExCurrentTeeSkin(Config, true);
	CExRecentTeeSkins History;
	History.Record(Main);
	History.Record(Dummy);
	ASSERT_EQ(History.Entries().size(), 2u);
	const SExRecentTeeSkin Saved = History.Entries()[1];
	ExApplyTeeSkinToTarget(Config, ETeeSkinApplyTarget::DUMMY, Saved.m_Name.c_str(), true, Saved.m_UseCustomColor, Saved.m_ColorBody, Saved.m_ColorFeet);
	EXPECT_EQ(ExCurrentTeeSkin(Config, true), Main);
	EXPECT_EQ(ExCurrentTeeSkin(Config, false), Main);
	EXPECT_EQ(Config.m_ClDummy, 0);
	Config.m_ClPlayerSkin[0] = '\0';
	EXPECT_EQ(ExCurrentTeeSkin(Config, false).m_Name, "default");
}

TEST(RecentTeeSkins, ContinuousEditsCommitOnlyTheLastAppearance)
{
	CExRecentTeeSkins History;
	History.Stage({"default", true, 123, 456});
	History.Stage({"default", true, 789, 456});
	EXPECT_TRUE(History.Entries().empty());
	History.CommitPending();
	ASSERT_EQ(History.Entries().size(), 1u);
	EXPECT_EQ(History.Entries().front().m_ColorBody, 789u);
	History.CommitPending();
	EXPECT_EQ(History.Entries().size(), 1u);
}

TEST(RecentTeeSkins, ClearingHistoryDiscardsAnUncommittedEdit)
{
	CExRecentTeeSkins History;
	History.Record({"default", false});
	History.Stage({"bluekitty", true, 123, 456});
	History.Clear();
	History.CommitPending();
	EXPECT_TRUE(History.Entries().empty());
}

TEST(RecentTeeSkins, NoOpPendingCommitDoesNotReapplyAnOlderAppearanceLater)
{
	CExRecentTeeSkins History;
	ASSERT_TRUE(History.Record({"default"}));
	const uint64_t Revision = History.Revision();
	History.Stage({"default"});
	History.CommitPending();
	EXPECT_EQ(History.Revision(), Revision);
	ASSERT_TRUE(History.Record({"bluekitty"}));
	const uint64_t LaterRevision = History.Revision();
	History.CommitPending();
	EXPECT_EQ(History.Revision(), LaterRevision);
	EXPECT_EQ(History.Entries().front().m_Name, "bluekitty");
}

TEST(RecentTeeSkins, CommittedStageAppearsOnceInSavedReplay)
{
	CExRecentTeeSkins History;
	ASSERT_TRUE(History.Record({"default"}));
	History.Stage({"bluekitty", true, 0x123456, 0xabcdef});
	History.CommitPending();
	History.CommitPending();
	CExRecentTeeSkins Restored;
	History.ForEachSavedEntry([&](const SExRecentTeeSkin &Entry) { Restored.Record(Entry); });
	EXPECT_EQ(Restored.Entries(), History.Entries());
	ASSERT_EQ(Restored.Entries().size(), 2u);
	EXPECT_EQ(Restored.Entries().front().m_Name, "bluekitty");
	EXPECT_EQ(Restored.Entries().front().m_ColorFeet, 0xabcdefu);
}
