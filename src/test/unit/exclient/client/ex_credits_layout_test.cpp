#include <engine/console.h>
#include <engine/kernel.h>
#include <engine/shared/config.h>
#include <engine/storage.h>

#include <game/client/ExUi/ExCardRegistry.h>
#include <game/client/ExUi/SettingsCardDeckLogic.h>

#include <gtest/gtest.h>
#include <test/test.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

TEST(ExCreditsLayout, PartialLegacyLayoutRestoresExCardsToVisibleColumns)
{
	ex_card_order::CModel Model;
	ASSERT_TRUE(Model.LoadMerged(
		"deck:exclient-contributors-community|exclient-contributors|left|0;"
		"deck:exclient-contributors-title|exclient-contributors|left|1;"
		"deck:exclient-contributors-sponsors|exclient-contributors-ddnet|right|0;"
		"deck:tclient-profiles-actions|tclient-profiles|bad|0;",
		ex_card_registry::BuildDefaultEntries()));
	const std::vector<int> vActive{
		Model.FindByStableId("deck:exclient-contributors-community"),
		Model.FindByStableId("deck:exclient-contributors-title"),
		Model.FindByStableId("deck:exclient-contributors-sponsors"),
	};
	for(const int Index : vActive)
		ASSERT_GE(Index, 0);
	const auto Before = BuildSettingsCardDeckColumnOrder(Model, "credits-exclient", vActive);
	EXPECT_TRUE(Before[1].empty());
	EXPECT_TRUE(Before[2].empty());

	ASSERT_TRUE(ex_card_registry::RepairLegacyCreditsTabs(Model));
	// 修复目标 = 当前默认布局（列/序由注册表瀑布分配），不再写死某张卡回到哪一列。
	ex_card_order::CModel DefaultModel;
	DefaultModel.SetEntries(ex_card_registry::BuildDefaultEntries());
	const std::vector<int> vDefaultActive{
		DefaultModel.FindByStableId("deck:exclient-contributors-community"),
		DefaultModel.FindByStableId("deck:exclient-contributors-title"),
		DefaultModel.FindByStableId("deck:exclient-contributors-sponsors"),
	};
	const auto aDefault = BuildSettingsCardDeckColumnOrder(DefaultModel, "credits-exclient", vDefaultActive);
	const auto After = BuildSettingsCardDeckColumnOrder(Model, "credits-exclient", vActive);
	for(int Column = 0; Column < 3; ++Column)
		EXPECT_EQ(After[Column], aDefault[Column]) << Column;
	EXPECT_EQ(Model.StableIdOrder("deck:", "credits-links", 1), (std::vector<std::string>{"deck:credits-friend-links", "deck:tclient-info-developers"}));
}

TEST(ExCreditsLayout, LegacyUpstreamCardsBecomeVisibleOnOtherTab)
{
	ex_card_order::CModel Model;
	ASSERT_TRUE(Model.LoadMerged(
		"deck:exclient-contributors-ddnet|exclient-contributors-ddnet|full|0;"
		"deck:tclient-info-developers|tclient-info|right|0;",
		ex_card_registry::BuildDefaultEntries()));
	const std::vector<int> vActive{
		Model.FindByStableId("deck:exclient-contributors-ddnet"),
		Model.FindByStableId("deck:tclient-info-developers"),
	};
	for(const int Index : vActive)
		ASSERT_GE(Index, 0);

	ASSERT_TRUE(ex_card_registry::RepairLegacyCreditsTabs(Model));
	const auto Columns = BuildSettingsCardDeckColumnOrder(Model, "credits-links", vActive);
	EXPECT_EQ(Columns[2], (std::vector<int>{vActive[0]}));
	EXPECT_EQ(Columns[1], (std::vector<int>{vActive[1]}));
	for(const int Index : vActive)
	{
		const auto *pDefault = ex_card_registry::FindByStableId(Model.Entry(Index).m_pStableId);
		ASSERT_NE(pDefault, nullptr);
		EXPECT_STREQ(ex_card_registry::ResolveCardNavigationTarget(*pDefault, Model).m_pTab, "credits-links");
	}
}

TEST(ExCreditsLayout, UnifiedLegacyPageSplitsIntoCurrentTabs)
{
	ex_card_order::CModel Model;
	ASSERT_TRUE(Model.LoadMerged(
		"deck:exclient-contributors-community|exclient-contributors|right|2;"
		"deck:exclient-contributors-title|exclient-contributors|left|3;"
		"deck:exclient-contributors-sponsors|exclient-contributors|right|1;"
		"deck:exclient-contributors-ddnet|exclient-contributors|left|0;"
		"deck:tclient-info-developers|exclient-contributors|right|0;"
		"deck:tclient-info-files|exclient-contributors|left|2;",
		ex_card_registry::BuildDefaultEntries()));

	ASSERT_TRUE(ex_card_registry::RepairLegacyCreditsTabs(Model));
	// 修复后三个位置域都回到各自的默认布局。
	ex_card_order::CModel DefaultModel;
	DefaultModel.SetEntries(ex_card_registry::BuildDefaultEntries());
	for(const char *pTab : {"credits-exclient", "credits-links", "general"})
	{
		SCOPED_TRACE(pTab);
		for(int Column = 0; Column < 3; ++Column)
			EXPECT_EQ(Model.StableIdOrder("deck:", pTab, Column), DefaultModel.StableIdOrder("deck:", pTab, Column)) << pTab;
	}
	const int FilesIndex = Model.FindByStableId("deck:tclient-info-files");
	ASSERT_GE(FilesIndex, 0);
	EXPECT_STREQ(Model.Entry(FilesIndex).m_pDefaultTab, "general");
}

TEST(ExCreditsLayout, CurrentCustomPlacementsAreNotReset)
{
	ex_card_order::CModel Model;
	ASSERT_TRUE(Model.LoadMerged(
		"deck:exclient-contributors-community|credits-exclient|right|0;"
		"deck:exclient-contributors-title|credits-exclient|right|1;"
		"deck:exclient-contributors-sponsors|credits-exclient|left|0;"
		"deck:exclient-contributors-ddnet|credits-links|right|0;"
		"deck:tclient-info-developers|credits-links|left|0;"
		"deck:tclient-info-files|general|left|0;"
		"deck:general-game|hud|left|0;",
		ex_card_registry::BuildDefaultEntries()));
	char aBefore[sizeof(g_Config.m_ExGlobalCardOrder)];
	ASSERT_TRUE(Model.Serialize(aBefore, sizeof(aBefore)));
	const uint64_t Revision = Model.LayoutRevision();

	EXPECT_FALSE(ex_card_registry::RepairLegacyCreditsTabs(Model));
	EXPECT_FALSE(Model.IsDirty());
	EXPECT_EQ(Model.LayoutRevision(), Revision);
	char aAfter[sizeof(g_Config.m_ExGlobalCardOrder)];
	ASSERT_TRUE(Model.Serialize(aAfter, sizeof(aAfter)));
	EXPECT_STREQ(aAfter, aBefore);
}

TEST(ExCreditsLayout, RepairedLayoutSurvivesReloadWithoutRepeatedMigration)
{
	ex_card_order::CModel Model;
	const auto Defaults = ex_card_registry::BuildDefaultEntries();
	ASSERT_TRUE(Model.LoadMerged("deck:exclient-contributors-title|exclient-contributors|left|0;", Defaults));
	ASSERT_TRUE(ex_card_registry::RepairLegacyCreditsTabs(Model));
	EXPECT_TRUE(Model.IsDirty());
	char aSerialized[sizeof(g_Config.m_ExGlobalCardOrder)];
	ASSERT_TRUE(Model.Serialize(aSerialized, sizeof(aSerialized)));

	ex_card_order::CModel Reloaded;
	ASSERT_TRUE(Reloaded.LoadMerged(aSerialized, Defaults));
	EXPECT_FALSE(ex_card_registry::RepairLegacyCreditsTabs(Reloaded));
	EXPECT_FALSE(Reloaded.IsDirty());
	// 重载后的贡献者页必须与修复结果逐列一致（而不是回到某个手写列序）。
	for(int Column = 0; Column < 3; ++Column)
		EXPECT_EQ(Reloaded.StableIdOrder("deck:", "credits-exclient", Column), Model.StableIdOrder("deck:", "credits-exclient", Column)) << Column;
}

TEST(ExCreditsLayout, CompletedMigrationVersionSurvivesConfigReload)
{
	struct SConfigRestore
	{
		std::unique_ptr<CConfig> m_pConfig = std::make_unique<CConfig>(g_Config);
		~SConfigRestore() { g_Config = *m_pConfig; }
	} ConfigRestore;
	CTestInfo TestInfo;
	std::unique_ptr<IStorage> pStorage = TestInfo.CreateTestStorage();
	ASSERT_NE(pStorage, nullptr);

	for(int Session = 0; Session < 2; ++Session)
	{
		std::unique_ptr<IKernel> pKernel(IKernel::Create());
		pKernel->RegisterInterface(pStorage.get(), false);
		IConsole *pConsole = CreateConsole(CFGFLAG_CLIENT).release();
		pKernel->RegisterInterface(pConsole);
		IConfigManager *pConfigManager = CreateConfigManager();
		pKernel->RegisterInterface(pConfigManager);
		pConsole->Init();
		pConfigManager->Init();
		if(Session == 0)
		{
			g_Config.m_ClSaveSettings = 1;
			g_Config.m_ExCardLayoutVersion = 13;
			ASSERT_TRUE(pConfigManager->Save());
		}
		else
		{
			ASSERT_TRUE(pConsole->ExecuteFile(s_aConfigDomains[ConfigDomain::EXCLIENT].m_aConfigPath, IConsole::CLIENT_ID_UNSPECIFIED, true, IStorage::TYPE_SAVE));
			EXPECT_EQ(g_Config.m_ExCardLayoutVersion, 13);
		}
	}
}

TEST(ExCreditsLayout, PreviousOtherTabMigratesToVisibleLinksAndKeepsCurrentCustomPlacements)
{
	ex_card_order::CModel Model;
	ASSERT_TRUE(Model.LoadMerged("deck:exclient-contributors-ddnet|credits-other|left|0;deck:tclient-info-developers|credits-other|right|0;deck:credits-friend-links|credits-links|right|1;", ex_card_registry::BuildDefaultEntries()));
	ASSERT_TRUE(ex_card_registry::RepairLegacyCreditsTabs(Model));
	EXPECT_STREQ(Model.Entry(Model.FindByStableId("deck:exclient-contributors-ddnet")).m_pDefaultTab, "credits-links");
	EXPECT_STREQ(Model.Entry(Model.FindByStableId("deck:tclient-info-developers")).m_pDefaultTab, "credits-links");
	EXPECT_EQ(Model.Entry(Model.FindByStableId("deck:credits-friend-links")).m_Column, 2);
	EXPECT_FALSE(ex_card_registry::RepairLegacyCreditsTabs(Model));
}
