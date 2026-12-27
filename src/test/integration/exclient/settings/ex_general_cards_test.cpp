#include <base/detect.h>

#include <game/client/ExUi/ExCardRegistry.h>
#include <game/client/ExUi/cards/ExCardCatalog.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <string>

TEST(ExGeneralCards, InternalSettingsCanFindTheirSharedCardBeforeOpeningThePage)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	struct SCase
	{
		const char *m_pQuery;
		const char *m_pCard;
	};
	const SCase aCases[] = {
		{"cl_dyncam", "deck:general-game"},
		{"Switch weapon when out of ammo", "deck:general-game"},
		{"动态镜头", "deck:general-game"},
		{"cl_languagefile", "deck:general-language"},
		{"cl_refresh_rate", "deck:graphics-display"},
		{"省电", "deck:graphics-display"},
		{"ex_net_qos", "deck:ddnet-prediction"},
		{"cl_auto_demo_max", "deck:general-recording"},
		{"Automatically take statboard screenshot", "deck:general-recording"},
		{"自动录像", "deck:general-recording"},
#if defined(CONF_FAMILY_WINDOWS)
		{"ex_screenshot_clipboard", "deck:general-recording"},
		{"Automatically copy manual screenshots to clipboard", "deck:general-recording"},
		{"剪贴板", "deck:general-recording"},
#endif
		{"Chat Binds", "deck:tclient-info-files"},
		{"Export configuration package", "deck:tclient-info-files"},
		{"导出配置包", "deck:tclient-info-files"},
		{"配置文件", "deck:tclient-info-files"},
	};
	for(const auto &Case : aCases)
	{
		SCOPED_TRACE(Case.m_pQuery);
		const auto Results = ex_card_registry::SearchCards(Case.m_pQuery, Model);
		const auto It = std::find_if(Results.begin(), Results.end(), [&](const auto &Result) {
			return std::string(Result.m_pStableId) == Case.m_pCard;
		});
		ASSERT_NE(It, Results.end());
		EXPECT_TRUE(ex_card_catalog::HasCardModule(It->m_pStableId));
		EXPECT_STREQ(It->m_Target.m_pStableId, Case.m_pCard);
	}
}

TEST(ExGeneralCards, SearchKeepsTheUsersSavedCardLocation)
{
	const auto Defaults = ex_card_registry::BuildDefaultEntries();
	ex_card_order::CModel Model;
	Model.SetEntries(Defaults);
	Model.MoveToTab("deck:graphics-display", "function", 2, 0);
	char aSaved[32768];
	ASSERT_TRUE(Model.Serialize(aSaved, sizeof(aSaved)));
	ex_card_order::CModel Reloaded;
	ASSERT_TRUE(Reloaded.LoadMerged(aSaved, Defaults));
	const auto Results = ex_card_registry::SearchCards("cl_refresh_rate", Reloaded);
	const auto It = std::find_if(Results.begin(), Results.end(), [](const auto &Result) {
		return std::string(Result.m_pStableId) == "deck:graphics-display";
	});
	ASSERT_NE(It, Results.end());
	EXPECT_STREQ(It->m_Target.m_pTab, "function");
	EXPECT_TRUE(ex_card_catalog::HasCardModule(It->m_pStableId));
}
