#include <engine/shared/ex_default_profile.h>

#include <game/client/ExUi/cards/ExAppearancePreset.h>

#include <gtest/gtest.h>

#include <memory>

TEST(ExAppearancePreset, AppliesFixedAppearanceValuesWithoutChangingAccountOrGameplaySettings)
{
	auto pConfig = std::make_unique<CConfig>();
	str_copy(pConfig->m_PlayerName, "kept name");
	str_copy(pConfig->m_UiServerAddress, "localhost:8303");
	str_copy(pConfig->m_ExCustomFontIcons, "kept icons");
	pConfig->m_ClPredict = 1;
	pConfig->m_BrFilterLogin = 0;
	ASSERT_TRUE(ExAppearancePreset::Apply(*pConfig, "LXGW WenKai Regular"));
	EXPECT_STREQ(pConfig->m_ExCustomFont, "LXGW WenKai Regular");
	EXPECT_STREQ(pConfig->m_ExCustomFontCjk, "LXGW WenKai Regular");
	EXPECT_EQ(pConfig->m_ExCustomFontWeight, 400);
	EXPECT_EQ(pConfig->m_ExUiScale, 100);
	EXPECT_EQ(pConfig->m_UiColor, 0x4D000000u);
	EXPECT_EQ(pConfig->m_ClMenuPanelOpacity, 30);
	EXPECT_STREQ(pConfig->m_PlayerName, "kept name");
	EXPECT_STREQ(pConfig->m_UiServerAddress, "localhost:8303");
	EXPECT_STREQ(pConfig->m_ExCustomFontIcons, "kept icons");
	EXPECT_EQ(pConfig->m_ClPredict, 1);
	EXPECT_EQ(pConfig->m_BrFilterLogin, 0);
	ASSERT_TRUE(ExAppearancePreset::Apply(*pConfig, "LXGW WenKai Regular"));
	EXPECT_EQ(pConfig->m_ExUiScale, 100);
	EXPECT_STREQ(pConfig->m_PlayerName, "kept name");
}

TEST(ExAppearancePreset, MissingFontPreservesBothFacesAndWeightsWhileApplyingOtherAppearance)
{
	auto pConfig = std::make_unique<CConfig>();
	str_copy(pConfig->m_ExCustomFont, "existing Latin");
	str_copy(pConfig->m_ExCustomFontCjk, "existing CJK");
	pConfig->m_ExCustomFontWeight = 600;
	pConfig->m_ExCustomFontWeightCjk = 500;
	pConfig->m_ExUiScale = 150;
	EXPECT_FALSE(ExAppearancePreset::Apply(*pConfig, nullptr));
	EXPECT_STREQ(pConfig->m_ExCustomFont, "existing Latin");
	EXPECT_STREQ(pConfig->m_ExCustomFontCjk, "existing CJK");
	EXPECT_EQ(pConfig->m_ExCustomFontWeight, 600);
	EXPECT_EQ(pConfig->m_ExCustomFontWeightCjk, 500);
	EXPECT_EQ(pConfig->m_ExUiScale, 100);
	EXPECT_EQ(pConfig->m_ExGaussianBlur, 1);
}

TEST(ExDefaultProfile, FreshConfigKeepsDeclaredDefaultsAndDoesNotApplyRecommendedPreset)
{
	auto pConfig = std::make_unique<CConfig>();
	pConfig->m_UiColor = DefaultConfig::UiColor;
	pConfig->m_BrFilterLogin = DefaultConfig::BrFilterLogin;
	str_copy(pConfig->m_ExCustomFont, DefaultConfig::ExCustomFont);
	EXPECT_TRUE(ExInitializeDefaultProfile(*pConfig, false, [](const char *) { return false; }));
	EXPECT_EQ(pConfig->m_UiColor, 0xE4A046AFu);
	EXPECT_EQ(pConfig->m_BrFilterLogin, 1);
	EXPECT_STREQ(pConfig->m_ExCustomFont, "");
	EXPECT_EQ(pConfig->m_ExDefaultsProfileVersion, EX_DEFAULTS_PROFILE_VERSION);
}

TEST(ExDefaultProfile, OldConfigKeepsOmittedPreviousDefaultsAndMigrationIsOneShot)
{
	auto pConfig = std::make_unique<CConfig>();
	pConfig->m_UiColor = DefaultConfig::UiColor;
	pConfig->m_BrFilterLogin = DefaultConfig::BrFilterLogin;
	EXPECT_TRUE(ExInitializeDefaultProfile(*pConfig, true, [](const char *) { return false; }));
	EXPECT_EQ(pConfig->m_UiColor, 0x4D000000u);
	EXPECT_EQ(pConfig->m_BrFilterLogin, 0);
	EXPECT_STREQ(pConfig->m_ExCustomFont, "Source Han Sans SC");
	pConfig->m_UiColor = 123;
	EXPECT_FALSE(ExInitializeDefaultProfile(*pConfig, true, [](const char *) { return false; }));
	EXPECT_EQ(pConfig->m_UiColor, 123u);
}

TEST(ExDefaultProfile, ReplayPrefetchIsOnByDefault)
{
	// 回放列表的「时长 / 标记 / 地图」三列依赖批量预读，界面上已没有开关：
	// 默认必须是开，否则列表整列显示 0。
	EXPECT_EQ(DefaultConfig::BrDemoFetchInfo, 1);
}

TEST(ExDefaultProfile, ExplicitOldUserValuesAreNeverReplacedByDefaultMigration)
{
	auto pConfig = std::make_unique<CConfig>();
	pConfig->m_UiColor = 123;
	pConfig->m_BrFilterLogin = 1;
	str_copy(pConfig->m_ExCustomFont, "chosen font");
	EXPECT_TRUE(ExInitializeDefaultProfile(*pConfig, true, [](const char *) { return true; }));
	EXPECT_EQ(pConfig->m_UiColor, 123u);
	EXPECT_EQ(pConfig->m_BrFilterLogin, 1);
	EXPECT_STREQ(pConfig->m_ExCustomFont, "chosen font");
}
