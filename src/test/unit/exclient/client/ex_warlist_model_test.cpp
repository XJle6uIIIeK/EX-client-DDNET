#include <engine/shared/config.h>

#include <game/client/components/exclient/warlist_model.h>

#include <gtest/gtest.h>

class CExWarListModelTest : public ::testing::Test
{
	int m_PreviousAllowDuplicates = 0;

protected:
	CExWarListModel m_Model;
	void SetUp() override
	{
		m_PreviousAllowDuplicates = g_Config.m_ExWarListAllowDuplicates;
		g_Config.m_ExWarListAllowDuplicates = 1;
	}
	void TearDown() override
	{
		g_Config.m_ExWarListAllowDuplicates = m_PreviousAllowDuplicates;
	}
};

TEST_F(CExWarListModelTest, NameAndClanGradientsSurviveSnapshotAndReset)
{
	auto *pEnemy = m_Model.FindWarType("enemy");
	auto *pTeam = m_Model.FindWarType("team");
	ASSERT_NE(pEnemy, nullptr);
	ASSERT_NE(pTeam, nullptr);
	pEnemy->SetGradient({1, 0x123456, 50});
	pTeam->SetGradient({1, 0x654321, 25});
	CWarDataCache Cache;
	ASSERT_TRUE(Cache.Reset(m_Model.m_WarTypes.size()));
	Cache.ApplyMatch(CWarEntry(pEnemy), true);
	Cache.ApplyMatch(CWarEntry(pTeam), false);
	EXPECT_EQ(Cache.m_NameGradient.m_EndColor, 0x123456u);
	EXPECT_EQ(Cache.m_NameGradient.m_Speed, 50);
	EXPECT_EQ(Cache.m_ClanGradient.m_Speed, 25);
	ASSERT_TRUE(Cache.Reset(m_Model.m_WarTypes.size()));
	EXPECT_FALSE(Cache.m_NameGradient.m_Gradient);
	EXPECT_FALSE(Cache.m_ClanGradient.m_Gradient);
}

TEST_F(CExWarListModelTest, OverridingNameRebuildsLookupAndInvalidatesUiRevision)
{
	m_Model.AddWarEntry("Alice", "", "old", "enemy");
	ASSERT_TRUE(m_Model.RebuildWarEntryLookup());
	ASSERT_EQ(m_Model.m_WarEntriesByName.count("Alice"), 1u);
	const uint64_t Before = m_Model.Revision();
	m_Model.UpdateWarEntry(0, "Bob", "", "new", m_Model.FindWarType("team"));
	EXPECT_NE(m_Model.Revision(), Before);
	ASSERT_TRUE(m_Model.RebuildWarEntryLookup());
	EXPECT_EQ(m_Model.m_WarEntriesByName.count("Alice"), 0u);
	ASSERT_EQ(m_Model.m_WarEntriesByName.count("Bob"), 1u);
	const auto *pEntry = m_Model.m_WarEntriesByName.at("Bob").front();
	EXPECT_STREQ(pEntry->m_aReason, "new");
	EXPECT_EQ(pEntry->m_pWarType, m_Model.FindWarType("team"));
}

TEST_F(CExWarListModelTest, SwitchingNameToClanMovesLookupDomain)
{
	m_Model.AddWarEntry("Alice", "", "", "enemy");
	ASSERT_TRUE(m_Model.RebuildWarEntryLookup());
	m_Model.UpdateWarEntry(0, "", "Clan", "", m_Model.FindWarType("enemy"));
	ASSERT_TRUE(m_Model.RebuildWarEntryLookup());
	EXPECT_TRUE(m_Model.m_WarEntriesByName.empty());
	EXPECT_EQ(m_Model.m_WarEntriesByClan.count("Clan"), 1u);
}

TEST_F(CExWarListModelTest, ConsoleAppendAndRemovalInvalidateCachedEntryAddresses)
{
	m_Model.AddWarEntry("Alice", "", "", "enemy");
	ASSERT_TRUE(m_Model.RebuildWarEntryLookup());
	const uint64_t BeforeAppend = m_Model.Revision();
	m_Model.AddWarEntry("Bob", "", "", "team");
	EXPECT_NE(m_Model.Revision(), BeforeAppend);
	ASSERT_TRUE(m_Model.RebuildWarEntryLookup());
	EXPECT_EQ(m_Model.m_WarEntriesByName.at("Alice").front(), &m_Model.m_vWarEntries.front());
	const uint64_t BeforeRemove = m_Model.Revision();
	m_Model.RemoveWarEntry(&m_Model.m_vWarEntries.front());
	EXPECT_NE(m_Model.Revision(), BeforeRemove);
	ASSERT_TRUE(m_Model.RebuildWarEntryLookup());
	EXPECT_EQ(m_Model.m_WarEntriesByName.count("Alice"), 0u);
	EXPECT_EQ(m_Model.m_WarEntriesByName.at("Bob").front(), &m_Model.m_vWarEntries.front());
}

TEST_F(CExWarListModelTest, GroupRenameInvalidatesFilterAndKeepsEntryAssociation)
{
	m_Model.AddWarEntry("Alice", "", "", "custom");
	CWarType *pType = m_Model.FindWarType("custom");
	m_Model.RefreshWarTypeIndices();
	const uint64_t Before = m_Model.Revision();
	m_Model.UpsertWarType(pType->m_Index, "renamed", ColorRGBA(0, 1, 0, 1));
	EXPECT_NE(m_Model.Revision(), Before);
	EXPECT_EQ(m_Model.FindWarType("renamed"), pType);
	EXPECT_EQ(m_Model.m_vWarEntries.front().m_pWarType, pType);
}

TEST_F(CExWarListModelTest, LoadingAGroupAtIndexZeroKeepsTheFallbackGroup)
{
	const CWarType *pNone = m_Model.m_pWarTypeNone;
	const ColorRGBA NoneColor = pNone->m_Color;
	const uint64_t Before = m_Model.Revision();

	ASSERT_TRUE(m_Model.LoadWarType(WARLIST_BUILTIN_GROUP_NONE, "custom", ColorRGBA(1, 0, 0, 1)));

	EXPECT_STREQ(pNone->m_aWarName, "none");
	EXPECT_EQ(pNone->m_Color, NoneColor);
	EXPECT_EQ(m_Model.Revision(), Before);
	EXPECT_FALSE(m_Model.ConfigIncomplete());
}

TEST_F(CExWarListModelTest, RemovingGroupMovesEntriesToNone)
{
	m_Model.AddWarEntry("Alice", "", "", "custom");
	const uint64_t Before = m_Model.Revision();
	m_Model.RemoveWarType("custom");
	EXPECT_NE(m_Model.Revision(), Before);
	EXPECT_EQ(m_Model.m_vWarEntries.front().m_pWarType, m_Model.m_pWarTypeNone);
	m_Model.RefreshWarTypeIndices();
	EXPECT_EQ(m_Model.m_pWarTypeNone->m_Index, WARLIST_BUILTIN_GROUP_NONE);
}

TEST_F(CExWarListModelTest, DuplicateReplacementRefreshesLookup)
{
	g_Config.m_ExWarListAllowDuplicates = 0;
	m_Model.AddWarEntry("Alice", "", "old", "enemy");
	ASSERT_TRUE(m_Model.RebuildWarEntryLookup());
	m_Model.AddWarEntry("Alice", "", "new", "team");
	ASSERT_TRUE(m_Model.RebuildWarEntryLookup());
	ASSERT_EQ(m_Model.m_vWarEntries.size(), 1u);
	ASSERT_EQ(m_Model.m_WarEntriesByName.at("Alice").size(), 1u);
	EXPECT_STREQ(m_Model.m_WarEntriesByName.at("Alice").front()->m_aReason, "new");
}

TEST_F(CExWarListModelTest, AddingAPlayerWithAClanReplacesTheExistingClanEntry)
{
	g_Config.m_ExWarListAllowDuplicates = 0;
	ASSERT_TRUE(m_Model.AddWarEntry("", "Clan", "old", "enemy"));
	ASSERT_TRUE(m_Model.MatchesEnemy("Bob", "Clan"));

	ASSERT_TRUE(m_Model.AddWarEntry("Alice", "Clan", "new", "team"));

	EXPECT_FALSE(m_Model.MatchesEnemy("Bob", "Clan"));
	ASSERT_EQ(m_Model.m_vWarEntries.size(), 1u);
	const auto *pEntry = m_Model.FindWarEntry("", "Clan", "team");
	ASSERT_NE(pEntry, nullptr);
	EXPECT_STREQ(pEntry->m_aReason, "new");
}

TEST_F(CExWarListModelTest, DuplicateReplacementUsesTheStoredNameAfterTruncation)
{
	g_Config.m_ExWarListAllowDuplicates = 0;
	constexpr char aName[] = "LongPlayerNameFromConsole";
	static_assert(sizeof(aName) > MAX_NAME_LENGTH);
	ASSERT_TRUE(m_Model.AddWarEntry(aName, "", "old", "enemy"));

	ASSERT_TRUE(m_Model.AddWarEntry(aName, "", "new", "team"));

	ASSERT_EQ(m_Model.m_vWarEntries.size(), 1u);
	const auto *pEntry = m_Model.FindWarEntry(aName, "", "team");
	ASSERT_NE(pEntry, nullptr);
	EXPECT_STREQ(pEntry->m_aReason, "new");
}

TEST_F(CExWarListModelTest, InvalidEntryIndexDoesNotMutateModel)
{
	const uint64_t Before = m_Model.Revision();
	m_Model.UpdateWarEntry(-1, "Alice", "", "", m_Model.m_pWarTypeNone);
	m_Model.UpdateWarEntry(0, "Alice", "", "", m_Model.m_pWarTypeNone);
	EXPECT_EQ(m_Model.Revision(), Before);
	EXPECT_TRUE(m_Model.m_vWarEntries.empty());
}

TEST_F(CExWarListModelTest, EnemyNameMatchesAcrossClans)
{
	m_Model.AddWarEntry("Alice", "", "", "enemy");
	EXPECT_TRUE(m_Model.MatchesEnemy("Alice", "One"));
	EXPECT_TRUE(m_Model.MatchesEnemy("Alice", "Two"));
	EXPECT_FALSE(m_Model.MatchesEnemy("Bob", "One"));
	EXPECT_FALSE(m_Model.MatchesEnemy("", ""));
}

TEST_F(CExWarListModelTest, EnemyClanMatchesCurrentMembers)
{
	m_Model.AddWarEntry("", "Clan", "", "enemy");
	EXPECT_TRUE(m_Model.MatchesEnemy("Alice", "Clan"));
	EXPECT_TRUE(m_Model.MatchesEnemy("Bob", "Clan"));
	EXPECT_FALSE(m_Model.MatchesEnemy("Alice", "Other"));
	EXPECT_FALSE(m_Model.MatchesEnemy("Alice", ""));
}

TEST_F(CExWarListModelTest, TeamAndCustomGroupsDoNotMatchEnemies)
{
	m_Model.AddWarEntry("Alice", "", "", "team");
	m_Model.AddWarEntry("", "Clan", "", "custom");
	EXPECT_FALSE(m_Model.MatchesEnemy("Alice", "Clan"));
	m_Model.AddWarEntry("Alice", "", "", "enemy");
	EXPECT_TRUE(m_Model.MatchesEnemy("Alice", "Clan"));
}

TEST_F(CExWarListModelTest, EntryOverrideImmediatelyChangesEnemyMatch)
{
	m_Model.AddWarEntry("Alice", "", "", "enemy");
	const CExWarListModel &Model = m_Model;
	ASSERT_TRUE(Model.MatchesEnemy("Alice", ""));
	m_Model.UpdateWarEntry(0, "Bob", "", "", m_Model.FindWarType("enemy"));
	EXPECT_FALSE(Model.MatchesEnemy("Alice", ""));
	EXPECT_TRUE(Model.MatchesEnemy("Bob", ""));
}

TEST_F(CExWarListModelTest, RemovingEntryImmediatelyRestoresVisibility)
{
	m_Model.AddWarEntry("Alice", "", "", "enemy");
	ASSERT_TRUE(m_Model.MatchesEnemy("Alice", ""));
	m_Model.RemoveWarEntry("Alice", "", "enemy");
	EXPECT_FALSE(m_Model.MatchesEnemy("Alice", ""));
	m_Model.AddWarEntry("Alice", "", "", "enemy");
	EXPECT_TRUE(m_Model.MatchesEnemy("Alice", ""));
}

TEST_F(CExWarListModelTest, DuplicateReplacementWithTeamStopsEnemyMatch)
{
	g_Config.m_ExWarListAllowDuplicates = 0;
	m_Model.AddWarEntry("Alice", "", "", "enemy");
	ASSERT_TRUE(m_Model.MatchesEnemy("Alice", ""));
	m_Model.AddWarEntry("Alice", "", "", "team");
	EXPECT_FALSE(m_Model.MatchesEnemy("Alice", ""));
}

TEST_F(CExWarListModelTest, RenamingBuiltInEnemyGroupKeepsEnemyMatch)
{
	ASSERT_TRUE(m_Model.AddWarEntry("Alice", "", "", "enemy"));
	ASSERT_TRUE(m_Model.AddWarEntry("Bob", "", "", "team"));
	const CWarType *pEnemy = m_Model.FindWarType("enemy");
	ASSERT_TRUE(m_Model.MatchesEnemy("Alice", ""));
	ASSERT_TRUE(m_Model.UpsertWarType(WARLIST_BUILTIN_GROUP_ENEMY, "blocked", ColorRGBA(1, 0, 0, 1)));
	EXPECT_EQ(m_Model.FindWarType("blocked"), pEnemy);
	EXPECT_EQ(m_Model.m_vWarEntries.front().m_pWarType, pEnemy);
	EXPECT_TRUE(m_Model.MatchesEnemy("Alice", ""));
	EXPECT_FALSE(m_Model.MatchesEnemy("Bob", ""));
}

TEST_F(CExWarListModelTest, RemovingEnemyGroupDoesNotPromoteTeamToEnemy)
{
	ASSERT_TRUE(m_Model.AddWarEntry("Alice", "", "", "enemy"));
	ASSERT_TRUE(m_Model.AddWarEntry("Bob", "", "", "team"));
	ASSERT_TRUE(m_Model.MatchesEnemy("Alice", ""));
	const CWarType *pTeam = m_Model.FindWarType("team");
	m_Model.RemoveWarType("enemy");
	ASSERT_EQ(m_Model.m_WarTypes.size(), 2u);
	EXPECT_EQ(m_Model.m_WarTypes[1], pTeam);
	EXPECT_EQ(m_Model.m_vWarEntries.front().m_pWarType, m_Model.m_pWarTypeNone);
	EXPECT_FALSE(m_Model.MatchesEnemy("Alice", ""));
	EXPECT_FALSE(m_Model.MatchesEnemy("Bob", ""));
}

TEST_F(CExWarListModelTest, RemovingTeamAndEnemyLeavesOnlyNoneAndQueriesRemainValid)
{
	ASSERT_TRUE(m_Model.AddWarEntry("Alice", "", "", "enemy"));
	ASSERT_TRUE(m_Model.AddWarEntry("Bob", "", "", "team"));
	ASSERT_TRUE(m_Model.MatchesEnemy("Alice", ""));
	m_Model.RemoveWarType("team");
	ASSERT_EQ(m_Model.m_WarTypes.size(), 2u);
	EXPECT_EQ(m_Model.m_vWarEntries[1].m_pWarType, m_Model.m_pWarTypeNone);
	EXPECT_TRUE(m_Model.MatchesEnemy("Alice", ""));
	EXPECT_FALSE(m_Model.MatchesEnemy("Bob", ""));
	m_Model.RemoveWarType("enemy");
	ASSERT_EQ(m_Model.m_WarTypes.size(), 1u);
	EXPECT_EQ(m_Model.m_WarTypes.front(), m_Model.m_pWarTypeNone);
	EXPECT_FALSE(m_Model.MatchesEnemy("Alice", ""));
	EXPECT_FALSE(m_Model.MatchesEnemy("Bob", ""));
	EXPECT_FALSE(m_Model.MatchesEnemy("", ""));
}

TEST_F(CExWarListModelTest, ReorderingGroupsKeepsTheBuiltInEnemyIdentity)
{
	ASSERT_TRUE(m_Model.AddWarEntry("Alice", "", "", "enemy"));
	ASSERT_TRUE(m_Model.AddWarEntry("Bob", "", "", "team"));
	ASSERT_TRUE(m_Model.AddWarEntry("", "Clan", "", "custom"));
	const CWarType *pEnemy = m_Model.FindWarType("enemy");
	ASSERT_TRUE(m_Model.MatchesEnemy("Alice", ""));
	m_Model.MoveWarType(WARLIST_BUILTIN_GROUP_ENEMY, 3);
	m_Model.RefreshWarTypeIndices();
	ASSERT_EQ(m_Model.m_WarTypes.size(), 4u);
	EXPECT_EQ(m_Model.m_WarTypes[3], pEnemy);
	EXPECT_EQ(pEnemy->m_Index, 3);
	EXPECT_EQ(m_Model.m_vWarEntries.front().m_pWarType, pEnemy);
	EXPECT_TRUE(m_Model.MatchesEnemy("Alice", "Clan"));
	EXPECT_FALSE(m_Model.MatchesEnemy("Bob", "Clan"));
	EXPECT_FALSE(m_Model.MatchesEnemy("Other", "Clan"));
}

TEST_F(CExWarListModelTest, AppendingEntriesKeepsExistingEnemyQueriesValid)
{
	m_Model.AddWarEntry("Alice", "", "", "enemy");
	ASSERT_TRUE(m_Model.MatchesEnemy("Alice", ""));
	for(int i = 0; i < 32; ++i)
	{
		char aName[32];
		str_format(aName, sizeof(aName), "Player%d", i);
		m_Model.AddWarEntry(aName, "", "", "team");
	}
	EXPECT_TRUE(m_Model.MatchesEnemy("Alice", ""));
	EXPECT_FALSE(m_Model.MatchesEnemy("Player31", ""));
}
