#include <game/client/ExUi/ExCardRegistry.h>
#include <game/client/ExUi/SettingsCardDeckLogic.h>
#include <game/client/ExUi/cards/ExCardCatalog.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace
{
	const std::vector<const char *> s_vTeeIds = {
		"deck:tee-identity",
		"deck:tee-skin-options",
		"deck:tee-skin-list",
		"deck:tee-skin-queue",
		"deck:tee-glow",
		"ex:skin_appearance",
	};

	constexpr const char *s_pModernTeeLayout =
		"deck:tee-skin-list|modern-tee|right|0;"
		"deck:tee-identity|modern-tee|right|1;"
		"deck:tee-glow|modern-tee|left|0;"
		"deck:tee-skin-options|modern-tee|left|1;"
		"deck:tee-skin-queue|modern-tee-effects|right|0;"
		"ex:skin_appearance|modern-tee-effects|right|1;";

	std::array<std::vector<std::string>, 3> DeckColumns(const ex_card_order::CModel &Model, const char *pTab, const std::vector<const char *> &vStableIds)
	{
		std::vector<int> vActive;
		for(const char *pStableId : vStableIds)
		{
			const int Index = Model.StateIndexForStableId(pStableId);
			EXPECT_GE(Index, 0) << pStableId;
			if(Index >= 0)
				vActive.push_back(Index);
		}
		const auto aIndices = BuildSettingsCardDeckColumnOrder(Model, pTab, vActive);
		std::array<std::vector<std::string>, 3> aIds;
		for(size_t Column = 0; Column < aIndices.size(); ++Column)
			for(const int Index : aIndices[Column])
				aIds[Column].emplace_back(Model.Entry(Index).m_pStableId);
		return aIds;
	}

	void ExpectBefore(const std::vector<std::string> &vIds, const char *pFirst, const char *pSecond)
	{
		const auto First = std::find(vIds.begin(), vIds.end(), pFirst);
		const auto Second = std::find(vIds.begin(), vIds.end(), pSecond);
		ASSERT_NE(First, vIds.end()) << pFirst;
		ASSERT_NE(Second, vIds.end()) << pSecond;
		EXPECT_LT(std::distance(vIds.begin(), First), std::distance(vIds.begin(), Second));
	}
}

TEST(ExCardTabRecovery, TeeCardsReappearInTheLegacyDeckProjection)
{
	ex_card_order::CModel Model;
	ASSERT_TRUE(Model.LoadMerged(s_pModernTeeLayout, ex_card_registry::BuildDefaultEntries()));
	const auto Before = DeckColumns(Model, "tee", s_vTeeIds);
	for(const auto &Column : Before)
		EXPECT_TRUE(Column.empty());

	ASSERT_TRUE(ex_card_registry::RepairRemovedModernTabs(Model));
	const auto After = DeckColumns(Model, "tee", s_vTeeIds);
	EXPECT_EQ(After[0].size() + After[1].size() + After[2].size(), s_vTeeIds.size());
	for(const char *pStableId : s_vTeeIds)
	{
		const int Index = Model.StateIndexForStableId(pStableId);
		ASSERT_GE(Index, 0);
		EXPECT_STREQ(Model.Entry(Index).m_pDefaultTab, "tee");
	}
}

TEST(ExCardTabRecovery, GeneralGraphicsAndSoundCardsReturnToTheirLegacyPageProjections)
{
	struct SPageCase
	{
		const char *m_pStableId;
		const char *m_pLegacyTab;
		const char *m_pSaved;
	};
	const SPageCase aCases[] = {
		{"deck:general-game", "general", "deck:general-game|modern-features-game|full|0;"},
		{"deck:graphics-display", "graphics", "deck:graphics-display|modern-visual-graphics|right|0;"},
		{"deck:sound-toggle", "sound", "deck:sound-toggle|modern-sound|left|0;"},
	};
	for(const auto &Case : aCases)
	{
		SCOPED_TRACE(Case.m_pStableId);
		ex_card_order::CModel Model;
		ASSERT_TRUE(Model.LoadMerged(Case.m_pSaved, ex_card_registry::BuildDefaultEntries()));
		const auto Before = DeckColumns(Model, Case.m_pLegacyTab, {Case.m_pStableId});
		for(const auto &Column : Before)
			EXPECT_TRUE(Column.empty());

		ASSERT_TRUE(ex_card_registry::RepairRemovedModernTabs(Model));
		const auto After = DeckColumns(Model, Case.m_pLegacyTab, {Case.m_pStableId});
		EXPECT_EQ(After[0].size() + After[1].size() + After[2].size(), 1u);
	}
}

TEST(ExCardTabRecovery, RecoveryPreservesCustomColumnsAndEachSourceColumnsRelativeOrder)
{
	ex_card_order::CModel Model;
	ASSERT_TRUE(Model.LoadMerged(s_pModernTeeLayout, ex_card_registry::BuildDefaultEntries()));
	ASSERT_TRUE(ex_card_registry::RepairRemovedModernTabs(Model));

	const auto Columns = DeckColumns(Model, "tee", s_vTeeIds);
	EXPECT_TRUE(Columns[0].empty());
	EXPECT_EQ(Columns[1], (std::vector<std::string>{"deck:tee-glow", "deck:tee-skin-options"}));
	ASSERT_EQ(Columns[2].size(), 4u);
	ExpectBefore(Columns[2], "deck:tee-skin-list", "deck:tee-identity");
	ExpectBefore(Columns[2], "deck:tee-skin-queue", "ex:skin_appearance");
}

TEST(ExCardTabRecovery, RepeatedRecoveryAndSavingReloadingKeepTheSameDeckProjection)
{
	const auto vDefaults = ex_card_registry::BuildDefaultEntries();
	ex_card_order::CModel Model;
	ASSERT_TRUE(Model.LoadMerged(s_pModernTeeLayout, vDefaults));
	ASSERT_TRUE(ex_card_registry::RepairRemovedModernTabs(Model));
	const auto Before = DeckColumns(Model, "tee", s_vTeeIds);
	char aSaved[32768];
	ASSERT_TRUE(Model.Serialize(aSaved, sizeof(aSaved)));

	EXPECT_FALSE(ex_card_registry::RepairRemovedModernTabs(Model));
	EXPECT_FALSE(ex_card_registry::RepairRemovedModernTabs(Model));
	char aRepeated[32768];
	ASSERT_TRUE(Model.Serialize(aRepeated, sizeof(aRepeated)));
	EXPECT_STREQ(aRepeated, aSaved);

	ex_card_order::CModel Reloaded;
	ASSERT_TRUE(Reloaded.LoadMerged(aSaved, vDefaults));
	EXPECT_FALSE(ex_card_registry::RepairRemovedModernTabs(Reloaded));
	EXPECT_EQ(DeckColumns(Reloaded, "tee", s_vTeeIds), Before);
	char aReloaded[32768];
	ASSERT_TRUE(Reloaded.Serialize(aReloaded, sizeof(aReloaded)));
	EXPECT_STREQ(aReloaded, aSaved);
}

TEST(ExCardTabRecovery, ValidLegacyPlacementsRemainUnchangedWhileAnotherCardRecovers)
{
	ex_card_order::CModel Model;
	ASSERT_TRUE(Model.LoadMerged(
		"deck:tee-skin-list|tee|right|0;"
		"deck:tee-skin-options|tee|right|1;"
		"deck:tee-identity|modern-tee|left|0;"
		"deck:general-game|graphics|full|0;",
		ex_card_registry::BuildDefaultEntries()));
	const auto TeeRightBefore = Model.StableIdOrder("", "tee", 2);
	const int MovedGameIndex = Model.StateIndexForStableId("deck:general-game");
	ASSERT_GE(MovedGameIndex, 0);
	const int GameColumnBefore = Model.Entry(MovedGameIndex).m_Column;
	const int GameOrderBefore = Model.Entry(MovedGameIndex).m_OrderInColumn;

	ASSERT_TRUE(ex_card_registry::RepairRemovedModernTabs(Model));
	EXPECT_EQ(Model.StableIdOrder("", "tee", 2), TeeRightBefore);
	const int GameIndexAfter = Model.StateIndexForStableId("deck:general-game");
	ASSERT_GE(GameIndexAfter, 0);
	EXPECT_STREQ(Model.Entry(GameIndexAfter).m_pDefaultTab, "graphics");
	EXPECT_EQ(Model.Entry(GameIndexAfter).m_Column, GameColumnBefore);
	EXPECT_EQ(Model.Entry(GameIndexAfter).m_OrderInColumn, GameOrderBefore);
	EXPECT_EQ(DeckColumns(Model, "tee", {"deck:tee-identity"})[1], (std::vector<std::string>{"deck:tee-identity"}));
}

TEST(ExCardTabRecovery, UnknownRegistryIdsAndNonModernTabNamesAreNotReassigned)
{
	auto vDefaults = ex_card_registry::BuildDefaultEntries();
	// 扩展模块条目通过真实载入保留下来，验证修复不会改写注册表不认识的 ID。
	vDefaults.push_back({"external:layout-placeholder", "extension", 2, 0});
	ex_card_order::CModel Model;
	ASSERT_TRUE(Model.LoadMerged(
		"external:layout-placeholder|modern-extension|right|0;"
		"deck:sound-volume|personal-audio|full|0;"
		"deck:graphics-icons|modernity-theme|left|0;",
		vDefaults));
	ASSERT_GE(Model.StateIndexForStableId("external:layout-placeholder"), 0);
	char aBefore[32768];
	ASSERT_TRUE(Model.Serialize(aBefore, sizeof(aBefore)));

	EXPECT_FALSE(ex_card_registry::RepairRemovedModernTabs(Model));
	char aAfter[32768];
	ASSERT_TRUE(Model.Serialize(aAfter, sizeof(aAfter)));
	EXPECT_STREQ(aAfter, aBefore);
}

TEST(ExCardTabRecovery, SavedVisualChatBubbleAppearsInChatPage)
{
	for(const char *pSaved : {
		    "ex:chat_bubble|visual|left|0;",
		    "ex:chat_bubble|visual|right|5;",
		    "ex:chat_bubble|visual|full|0;",
	    })
	{
		SCOPED_TRACE(pSaved);
		ex_card_order::CModel Model;
		ASSERT_TRUE(Model.LoadMerged(pSaved, ex_card_registry::BuildDefaultEntries()));
		const auto &vChatIds = ex_card_catalog::CatalogPageStableIds("appearance-chat");
		const auto Before = DeckColumns(Model, "appearance-chat", vChatIds);
		// 气泡卡保存的是视觉页归属：修复前聊天页不应出现它，其余卡片保持默认两列。
		for(const auto &Column : Before)
			EXPECT_EQ(std::count(Column.begin(), Column.end(), "ex:chat_bubble"), 0);
		size_t ExpectedBeforeCards = 0;
		for(const char *pStableId : vChatIds)
			if(std::string(pStableId) != "ex:chat_bubble")
				++ExpectedBeforeCards;
		EXPECT_EQ(Before[0].size() + Before[1].size() + Before[2].size(), ExpectedBeforeCards);

		ASSERT_TRUE(ex_card_registry::RepairLegacyChatBubbleTab(Model));
		const auto After = DeckColumns(Model, "appearance-chat", vChatIds);
		// 修复只把气泡卡追加到"默认所在列"的末尾，其他列顺序不变。
		const ex_card_order::SEntry *pBubblePlacement = ex_card_registry::FindDefaultPlacement("ex:chat_bubble");
		ASSERT_NE(pBubblePlacement, nullptr);
		const size_t BubbleColumn = static_cast<size_t>(pBubblePlacement->m_Column);
		for(size_t Column = 0; Column < After.size(); ++Column)
		{
			auto vExpected = Before[Column];
			if(Column == BubbleColumn)
				vExpected.emplace_back("ex:chat_bubble");
			EXPECT_EQ(After[Column], vExpected) << Column;
		}
		const auto Visual = DeckColumns(Model, "visual", ex_card_catalog::VisualCardStableIds());
		for(const auto &Column : Visual)
			EXPECT_EQ(std::count(Column.begin(), Column.end(), "ex:chat_bubble"), 0);
	}
}

TEST(ExCardTabRecovery, ChatBubbleRepairPreservesOtherCardsCustomOrder)
{
	ex_card_order::CModel Model;
	ASSERT_TRUE(Model.LoadMerged(
		"ex:chat_bubble|visual|right|5;"
		"ex:camera_view|visual|right|0;"
		"ex:focus_mode|visual|right|6;"
		"deck:appearance-chat-preview|appearance-chat|left|0;"
		"deck:appearance-chat-settings|appearance-chat|left|1;",
		ex_card_registry::BuildDefaultEntries()));
	const auto VisualBefore = DeckColumns(Model, "visual", ex_card_catalog::VisualCardStableIds());
	const auto ChatBefore = DeckColumns(Model, "appearance-chat", ex_card_catalog::CatalogPageStableIds("appearance-chat"));
	const auto GeneralBefore = Model.StableIdOrder("", "general", 1);

	ASSERT_TRUE(ex_card_registry::RepairLegacyChatBubbleTab(Model));
	EXPECT_EQ(DeckColumns(Model, "visual", ex_card_catalog::VisualCardStableIds()), VisualBefore);
	const auto ChatAfter = DeckColumns(Model, "appearance-chat", ex_card_catalog::CatalogPageStableIds("appearance-chat"));
	// 气泡卡进入的是它默认所在的那一列，且追加在末尾；其他列保持用户自定顺序。
	const ex_card_order::SEntry *pBubblePlacement = ex_card_registry::FindDefaultPlacement("ex:chat_bubble");
	ASSERT_NE(pBubblePlacement, nullptr);
	const size_t BubbleColumn = static_cast<size_t>(pBubblePlacement->m_Column);
	for(size_t Column = 0; Column < ChatAfter.size(); ++Column)
	{
		auto vExpected = ChatBefore[Column];
		if(Column == BubbleColumn)
			vExpected.emplace_back("ex:chat_bubble");
		EXPECT_EQ(ChatAfter[Column], vExpected) << Column;
	}
	EXPECT_EQ(Model.StableIdOrder("", "general", 1), GeneralBefore);
}

TEST(ExCardTabRecovery, ChatBubbleAlreadyInChatKeepsUserPlacement)
{
	ex_card_order::CModel Model;
	ASSERT_TRUE(Model.LoadMerged("ex:chat_bubble|appearance-chat|right|0;", ex_card_registry::BuildDefaultEntries()));
	char aBefore[32768];
	ASSERT_TRUE(Model.Serialize(aBefore, sizeof(aBefore)));
	const uint64_t Revision = Model.LayoutRevision();

	EXPECT_FALSE(ex_card_registry::RepairLegacyChatBubbleTab(Model));
	EXPECT_EQ(Model.LayoutRevision(), Revision);
	char aAfter[32768];
	ASSERT_TRUE(Model.Serialize(aAfter, sizeof(aAfter)));
	EXPECT_STREQ(aAfter, aBefore);
}

TEST(ExCardTabRecovery, ChatBubbleRepairSurvivesReloadAndSearchTargetsChat)
{
	const auto vDefaults = ex_card_registry::BuildDefaultEntries();
	ex_card_order::CModel Model;
	ASSERT_TRUE(Model.LoadMerged("ex:chat_bubble|visual|right|5;", vDefaults));
	ASSERT_TRUE(ex_card_registry::RepairLegacyChatBubbleTab(Model));
	const uint64_t Revision = Model.LayoutRevision();
	EXPECT_FALSE(ex_card_registry::RepairLegacyChatBubbleTab(Model));
	EXPECT_EQ(Model.LayoutRevision(), Revision);
	char aSaved[32768];
	ASSERT_TRUE(Model.Serialize(aSaved, sizeof(aSaved)));

	ex_card_order::CModel Reloaded;
	ASSERT_TRUE(Reloaded.LoadMerged(aSaved, vDefaults));
	EXPECT_FALSE(ex_card_registry::RepairLegacyChatBubbleTab(Reloaded));
	EXPECT_EQ(DeckColumns(Reloaded, "appearance-chat", ex_card_catalog::CatalogPageStableIds("appearance-chat")),
		DeckColumns(Model, "appearance-chat", ex_card_catalog::CatalogPageStableIds("appearance-chat")));
	const auto Results = ex_card_registry::SearchCards("ex_chat_bubble", Reloaded);
	const auto It = std::find_if(Results.begin(), Results.end(), [](const auto &Result) {
		return std::string(Result.m_pStableId) == "ex:chat_bubble";
	});
	ASSERT_NE(It, Results.end());
	EXPECT_STREQ(It->m_Target.m_pTab, "appearance-chat");
}

TEST(ExCardTabRecovery, SavedKeyBindsMovesToControlsAfterExistingCards)
{
	const auto vDefaults = ex_card_registry::BuildDefaultEntries();
	const auto &vControlIds = ex_card_catalog::ControlsCardStableIds();
	const ex_card_order::SEntry *pPlacement = ex_card_registry::FindDefaultPlacement("ex:key_binds");
	ASSERT_NE(pPlacement, nullptr);
	ASSERT_STREQ(pPlacement->m_pDefaultTab, "controls");
	for(const char *pSaved : {
		    "ex:key_binds|function|left|0;",
		    "ex:key_binds|function|right|5;",
		    "ex:key_binds|function|full|0;",
	    })
	{
		SCOPED_TRACE(pSaved);
		ex_card_order::CModel Model;
		ASSERT_TRUE(Model.LoadMerged(pSaved, vDefaults));
		const auto Before = DeckColumns(Model, "controls", vControlIds);
		for(const auto &Column : Before)
			EXPECT_EQ(std::count(Column.begin(), Column.end(), "ex:key_binds"), 0);

		ASSERT_TRUE(ex_card_registry::RepairLegacyKeyBindsTab(Model));
		const auto After = DeckColumns(Model, "controls", vControlIds);
		// 迁入卡追加到默认列末尾，控制页其他卡片与原有列序保持不变。
		auto Expected = Before;
		Expected[static_cast<size_t>(pPlacement->m_Column)].emplace_back("ex:key_binds");
		EXPECT_EQ(After, Expected);
		const int Index = Model.FindByStableId("ex:key_binds");
		ASSERT_GE(Index, 0);
		EXPECT_STREQ(Model.Entry(Index).m_pDefaultTab, "controls");
	}
}

TEST(ExCardTabRecovery, KeyBindsInControlsKeepsPlacementAndRepairSurvivesReload)
{
	const auto vDefaults = ex_card_registry::BuildDefaultEntries();
	ex_card_order::CModel AlreadyInControls;
	ASSERT_TRUE(AlreadyInControls.LoadMerged("ex:key_binds|controls|right|0;", vDefaults));
	char aBefore[32768];
	ASSERT_TRUE(AlreadyInControls.Serialize(aBefore, sizeof(aBefore)));
	const uint64_t Revision = AlreadyInControls.LayoutRevision();
	EXPECT_FALSE(ex_card_registry::RepairLegacyKeyBindsTab(AlreadyInControls));
	EXPECT_EQ(AlreadyInControls.LayoutRevision(), Revision);
	char aAfter[32768];
	ASSERT_TRUE(AlreadyInControls.Serialize(aAfter, sizeof(aAfter)));
	EXPECT_STREQ(aAfter, aBefore);

	ex_card_order::CModel Model;
	ASSERT_TRUE(Model.LoadMerged("ex:key_binds|function|left|0;", vDefaults));
	ASSERT_TRUE(ex_card_registry::RepairLegacyKeyBindsTab(Model));
	char aSaved[32768];
	ASSERT_TRUE(Model.Serialize(aSaved, sizeof(aSaved)));
	ex_card_order::CModel Reloaded;
	ASSERT_TRUE(Reloaded.LoadMerged(aSaved, vDefaults));
	EXPECT_FALSE(ex_card_registry::RepairLegacyKeyBindsTab(Reloaded));
	EXPECT_EQ(DeckColumns(Reloaded, "controls", ex_card_catalog::ControlsCardStableIds()),
		DeckColumns(Model, "controls", ex_card_catalog::ControlsCardStableIds()));

	const auto Results = ex_card_registry::SearchCards("Gap aim rescue", Reloaded);
	const auto It = std::find_if(Results.begin(), Results.end(), [](const auto &Result) {
		return Result.m_pStableId != nullptr && std::string(Result.m_pStableId) == "ex:key_binds";
	});
	ASSERT_NE(It, Results.end());
	EXPECT_STREQ(It->m_Target.m_pTab, "controls");
}

TEST(ExCardTabRecovery, RetiredCardsFollowTheSavedHostWithoutRenderingAnotherCard)
{
	ex_card_order::CModel Model;
	const auto vDefaults = ex_card_registry::BuildDefaultEntries();
	ASSERT_TRUE(Model.LoadMerged("tclient:cursor|tclient|full|0;deck:controls-mouse|controls|right|0;", vDefaults));
	ASSERT_TRUE(ex_card_registry::RepairMisplacedCardTabs(Model));
	const auto aColumns = DeckColumns(Model, "controls", ex_card_catalog::CatalogPageStableIds("controls"));
	ASSERT_FALSE(aColumns[2].empty());
	EXPECT_EQ(aColumns[2].front(), "deck:controls-mouse");

	struct SCase
	{
		const char *m_pAlias;
		const char *m_pHost;
		const char *m_pTab;
	};
	const SCase aCases[] = {
		{"ex:steam", "deck:general-client", "general"},
		{"tclient:execute-on-join", "deck:ddnet-miscellaneous", "ddnet"},
		{"tclient:visual-nameplates", "deck:appearance-name-plate-settings", "appearance-name-plate"},
		{"tclient:cursor", "deck:controls-mouse", "controls"},
		{"ex:tooltip", "deck:graphics-interaction", "graphics-visual"},
		{"deck:tclient-chat-binds-kaomoji", "deck:tclient-bind-wheel-editor", "tclient-bind-wheel"},
		{"deck:tclient-chat-binds-warlist", "deck:tclient-bind-wheel-editor", "tclient-bind-wheel"},
		{"deck:tclient-chat-binds-other", "deck:tclient-bind-wheel-editor", "tclient-bind-wheel"},
		{"deck:controls-voting", "deck:controls-miscellaneous", "controls"},
		{"tclient:auto-reply", "ex:qiafen", "ex-gameplay"},
	};
	for(const auto &Case : aCases)
	{
		SCOPED_TRACE(Case.m_pAlias);
		const auto *pAlias = ex_card_registry::FindByStableId(Case.m_pAlias);
		ASSERT_NE(pAlias, nullptr);
		EXPECT_GE(Model.FindByStableId(Case.m_pAlias), 0);
		EXPECT_FALSE(ex_card_catalog::HasCardModule(Case.m_pAlias));
		const auto Target = ex_card_registry::ResolveCardNavigationTarget(*pAlias, Model);
		EXPECT_STREQ(Target.m_pTab, Case.m_pTab);
		EXPECT_STREQ(Target.m_pStableId, Case.m_pHost);
		const auto vResults = ex_card_registry::SearchCards(pAlias->m_pTitle, Model);
		EXPECT_EQ(std::count_if(vResults.begin(), vResults.end(), [&Case](const auto &Result) {
			return str_comp(Result.m_pStableId, Case.m_pHost) == 0;
		}),
			1);
	}
}

TEST(ExCardTabRecovery, ReorganizedTabsRestoreSavedCardsOnceAtTheirNewWidths)
{
	const auto vDefaults = ex_card_registry::BuildDefaultEntries();
	ex_card_order::CModel Model;
	ASSERT_TRUE(Model.LoadMerged(
		"ex:appearance_preset|visual|right|0;"
		"ex:weapon_animation|visual|left|0;"
		"ex:voice|hud|full|0;"
		"ex:coords|hud|right|0;"
		"ex:gores|function|left|0;"
		"ex:mini_features|function|right|0;"
		"tclient:tee-trails|tclient|full|0;"
		"tclient:font|tclient|right|0;"
		"tclient:visual-font-cursor|tclient|left|0;"
		"deck:tclient-configs-actions|tclient-configs|left|0;"
		"deck:graphics-icons|graphics-visual|right|0;"
		"deck:graphics-theme|graphics-visual|right|1;",
		vDefaults));
	ASSERT_TRUE(ex_card_registry::RepairMisplacedCardTabs(Model));

	struct SMove
	{
		const char *m_pStableId;
		const char *m_pTab;
		bool m_FullWidth = false;
	};
	const SMove aMoves[] = {
		{"ex:appearance_preset", "graphics-visual", true},
		{"ex:weapon_animation", "tee-effects"},
		{"ex:coords", "appearance-name-plate"},
		{"ex:gores", "ex-gameplay"},
		{"ex:mini_features", "ex-gameplay"},
		{"tclient:tee-trails", "tee-effects"},
		{"tclient:font", "graphics-visual"},
		{"deck:tclient-configs-actions", "controls-configs", true},
	};
	for(const auto &Move : aMoves)
	{
		SCOPED_TRACE(Move.m_pStableId);
		const auto aColumns = DeckColumns(Model, Move.m_pTab, ex_card_catalog::CatalogPageStableIds(Move.m_pTab));
		const auto Occurrences = [&](int Column) { return std::count(aColumns[Column].begin(), aColumns[Column].end(), Move.m_pStableId); };
		EXPECT_EQ(Occurrences(0), Move.m_FullWidth ? 1 : 0);
		EXPECT_EQ(Occurrences(0) + Occurrences(1) + Occurrences(2), 1);
	}
	const auto Graphics = DeckColumns(Model, "graphics-visual", ex_card_catalog::CatalogPageStableIds("graphics-visual"));
	ASSERT_FALSE(Graphics[0].empty());
	EXPECT_EQ(Graphics[0].front(), "ex:appearance_preset");
	ExpectBefore(Graphics[2], "deck:graphics-icons", "deck:graphics-theme");
	for(int Column = 0; Column < 3; ++Column)
	{
		EXPECT_TRUE(Model.ColumnIndices("tclient", Column).empty());
		EXPECT_TRUE(Model.ColumnIndices("function", Column).empty());
		EXPECT_TRUE(Model.ColumnIndices("tclient-configs", Column).empty());
	}
	char aSaved[32768];
	ASSERT_TRUE(Model.Serialize(aSaved, sizeof(aSaved)));
	ex_card_order::CModel Reloaded;
	ASSERT_TRUE(Reloaded.LoadMerged(aSaved, vDefaults));
	EXPECT_FALSE(ex_card_registry::RepairMisplacedCardTabs(Reloaded));
	char aReloaded[32768];
	ASSERT_TRUE(Reloaded.Serialize(aReloaded, sizeof(aReloaded)));
	EXPECT_STREQ(aSaved, aReloaded);
}

TEST(ExSettings, RetiredTabsFollowCardDefaults)
{
	ex_card_order::CModel Model;
	ASSERT_TRUE(Model.LoadMerged("ex:emoticons|ex-social|left|0;ex:better_scoreboard|ex-tools|right|0;ex:mini_features|ex-tools|left|1;", ex_card_registry::BuildDefaultEntries()));
	for(const auto &[pId, pTab] : {std::pair{"ex:emoticons", "visual"}, std::pair{"ex:better_scoreboard", "hud"}, std::pair{"ex:mini_features", "ex-gameplay"}})
	{
		const int Index = Model.StateIndexForStableId(pId);
		ASSERT_GE(Index, 0);
		EXPECT_STREQ(Model.Entry(Index).m_pDefaultTab, pTab);
	}
}
