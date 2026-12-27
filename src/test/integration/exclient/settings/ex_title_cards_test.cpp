#include <game/client/ExUi/ExCardRegistry.h>
#include <game/client/ExUi/cards/ExCardCatalog.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <string>

namespace
{
	constexpr const char *SPONSOR_CARD = "deck:exclient-contributors-title";
	constexpr const char *DISPLAY_CARD = "deck:exclient-contributors-title-display";
}

TEST(ExTitleCards, SinglePlayerTitleCardBelongsWithSponsors)
{
	const auto &vIds = ex_card_catalog::TitleCardStableIds();
	ASSERT_EQ(vIds.size(), 1u);
	EXPECT_STREQ(vIds.front(), SPONSOR_CARD);
	EXPECT_TRUE(ex_card_catalog::HasCardModule(SPONSOR_CARD));
	EXPECT_FALSE(ex_card_catalog::HasCardModule(DISPLAY_CARD));
	const auto *pCard = ex_card_registry::FindByStableId(SPONSOR_CARD);
	ASSERT_NE(pCard, nullptr);
	EXPECT_STREQ(pCard->m_pTitle, "Player titles");
	EXPECT_STREQ(pCard->m_pDefaultTab, "credits-exclient");
	EXPECT_EQ(ex_card_registry::FindByStableId(DISPLAY_CARD), nullptr);
}

TEST(ExTitleCards, ProfileAndStyleSearchesFindTheSameInteractiveCard)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	const char *apQueries[] = {
		"玩家头衔",
		"Player titles",
		"赞助头衔",
		"Sponsor title",
		"头衔样式",
		"头衔显示",
		"Title display",
		"Fluid",
		"流体",
		"液体",
		"ex_sponsor_chat_style",
		"ex_nameplate_title_scale",
		"头衔大小",
		"ex_show_nameplate_title",
		"ex_show_main_title",
		"ex_show_dummy_title",
		"ex_chat_sponsor_badges",
		"Show sponsor badges in chat",
		"显示聊天赞助徽章",
		"ex_developer_title",
		"Developer title",
		"开发者头衔",
		"ex_title_badge_style",
		"ex_title_badge_color",
		"ex_title_opacity",
		"Moon",
		"Sun",
		"月亮",
		"太阳",
		"地球",
		"晨星",
		"黑洞",
		"无框星雾",
		"星轨地平",
		"围巾兔徽记",
		"文字掠光",
		"ex_title_backdrop_enabled",
		"ex_title_backdrop_shape",
		"ex_title_show_logo",
		"ex_title_text_color_mode",
		"ex_title_text_color",
		"ex_title_text_shimmer",
		"ex_title_text_brackets",
		"ex_title_text_style",
		"ex_title_text_wave",
		"文字1",
		"Text 3",
		"文字5",
		"逐字波动",
	};
	for(const char *pQuery : apQueries)
	{
		SCOPED_TRACE(pQuery);
		const auto vResults = ex_card_registry::SearchCards(pQuery, Model);
		const auto It = std::find_if(vResults.begin(), vResults.end(), [](const auto &Result) { return std::string(Result.m_pStableId) == SPONSOR_CARD; });
		ASSERT_NE(It, vResults.end());
		EXPECT_STREQ(It->m_Target.m_pTab, "credits-exclient");
		EXPECT_STREQ(It->m_Target.m_pStableId, SPONSOR_CARD);
		EXPECT_TRUE(ex_card_catalog::HasCardModule(It->m_pStableId));
	}
}

TEST(ExTitleCards, SavedTwoCardLayoutKeepsTheCustomSponsorPlacementAfterReload)
{
	const auto vDefaults = ex_card_registry::BuildDefaultEntries();
	ex_card_order::CModel Model;
	ASSERT_TRUE(Model.LoadMerged(
		"deck:exclient-contributors-title|hud|full|0;"
		"deck:exclient-contributors-title-display|appearance-name-plate|right|1;",
		vDefaults));
	char aSerialized[32768];
	ASSERT_TRUE(Model.Serialize(aSerialized, sizeof(aSerialized)));
	ex_card_order::CModel Reloaded;
	ASSERT_TRUE(Reloaded.LoadMerged(aSerialized, vDefaults));
	const int Index = Reloaded.FindByStableId(SPONSOR_CARD);
	ASSERT_GE(Index, 0);
	EXPECT_STREQ(Reloaded.Entry(Index).m_pDefaultTab, "hud");
	EXPECT_EQ(Reloaded.Entry(Index).m_Column, 0);
	EXPECT_LT(Reloaded.FindByStableId(DISPLAY_CARD), 0);
}
