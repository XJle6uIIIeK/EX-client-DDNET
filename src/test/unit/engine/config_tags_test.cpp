#include <engine/shared/config_tags.h>

#include <gtest/gtest.h>

TEST(ConfigTags, MigratedNamesKeepPrefixSpecificCategories)
{
	const CConfigTagsManager Tags;
	const struct
	{
		const char *m_pName;
		EConfigTag m_Tag;
	} aCases[] = {
		{"ex_frozen_tees_text", EConfigTag::VISUAL},
		{"ex_custom_font", EConfigTag::VISUAL},
		{"ex_color_freeze", EConfigTag::VISUAL},
		{"ex_show_chat_client", EConfigTag::HUD},
		{"ex_show_local_time_seconds", EConfigTag::HUD},
		{"ex_prediction_margin_smooth", EConfigTag::GAMEPLAY},
	};
	for(const auto &Case : aCases)
		EXPECT_TRUE(Tags.HasTag(Case.m_pName, Case.m_Tag)) << Case.m_pName;
}

TEST(ConfigTags, MigratedNamesKeepMultipleCategoriesWithoutDuplicates)
{
	const CConfigTagsManager Tags;
	EXPECT_TRUE(Tags.HasTag("ex_antiping_improved", EConfigTag::VISUAL));
	EXPECT_TRUE(Tags.HasTag("ex_antiping_improved", EConfigTag::GAMEPLAY));
	EXPECT_EQ(Tags.GetTagsForVariable("ex_antiping_improved").size(), 2u);
	EXPECT_TRUE(Tags.HasTag("ex_show_chat_client", EConfigTag::HUD));
	EXPECT_TRUE(Tags.HasTag("ex_show_chat_client", EConfigTag::CHAT));
	EXPECT_EQ(Tags.GetTagsForVariable("ex_show_chat_client").size(), 2u);
}

TEST(ConfigTags, LegacyAliasesUseTheSameCategoriesAsCanonicalNames)
{
	const CConfigTagsManager Tags;
	const struct
	{
		const char *m_pLegacyName;
		const char *m_pCanonicalName;
	} aCases[] = {
		{"tc_frozen_tees_text", "ex_frozen_tees_text"},
		{"tc_show_chat_client", "ex_show_chat_client"},
		{"TC_ANTIPING_IMPROVED", "ex_antiping_improved"},
		{"tc_prediction_margin_smooth", "ex_prediction_margin_smooth"},
	};
	for(const auto &Case : aCases)
		EXPECT_EQ(Tags.GetTagsForVariable(Case.m_pLegacyName), Tags.GetTagsForVariable(Case.m_pCanonicalName)) << Case.m_pLegacyName;
}

TEST(ConfigTags, UpstreamAndExistingExCategoriesRemainAvailable)
{
	const CConfigTagsManager Tags;
	EXPECT_TRUE(Tags.HasTag("cl_showhud", EConfigTag::HUD));
	EXPECT_TRUE(Tags.HasTag("cl_mouse_max_distance", EConfigTag::INPUT));
	EXPECT_TRUE(Tags.HasTag("ex_warlist", EConfigTag::VISUAL));
	EXPECT_TRUE(Tags.HasTag("ex_warlist", EConfigTag::SOCIAL));
	EXPECT_TRUE(Tags.GetTagsForVariable("ex_translate_tc_secret_id").empty());
	EXPECT_TRUE(Tags.GetTagsForVariable("tc_unknown_future_option").empty());
}
