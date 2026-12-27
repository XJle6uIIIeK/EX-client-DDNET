// ExNewUi 菜单源码合同：设置外观颜色域：颜色选择器独立 alpha、Ex 本地化色标、默认表面不透明度。
// 运行时行为保留在 ex_new_ui_menu_branch_test.cpp。
#include <engine/client/backend/vulkan/backend_vulkan.h>
#include <engine/client/backend_sdl.h>
#include <engine/client/plausible_sizes.h>
#include <engine/client/rounded_rect_geometry.h>
#include <engine/storage.h>

#include <game/client/ExUi/UiSurface.h>
#include <game/client/components/camera.h>
#include <game/client/components/controls.h>
#include <game/client/components/menus.h>
#include <game/client/components/nameplate_text_effects.h>
#include <game/client/components/nameplates.h>
#include <game/client/components/exclient/axiom_auto_login.h>
#include <game/client/components/tclient/statusbar.h>
#include <game/client/components/tooltips.h>
#include <game/client/prediction/gameworld.h>
#include <game/client/ui.h>
#include <game/localization.h>

#include <gtest/gtest.h>
#include <test/support/exclient_source_contract_test.h>
#include <test/test.h>

TEST(ExNewUiMenuSettingsColorsContract, LegacyTranslateUiColorsStayRemoved)
{
	const std::string Config = ReadTextFile("src/engine/shared/config_variables_exclient.h");
	for(const char *pKey : {
		    "ExTranslateBtnColorDisabled",
		    "ExTranslateBtnColorEnabled",
		    "ExTranslateMenuBgColor",
		    "ExTranslateMenuOptionSelected",
		    "ExTranslateMenuOptionNormal",
		    "ExTranslateColorAlphaMigrated",
	    })
		EXPECT_EQ(Config.find(pKey), std::string::npos) << pKey;
}

TEST(ExNewUiMenuSettingsColorsContract, LegacyUiSurfaceOptionsRemainCompatible)
{
	const std::string ExConfigSource = ReadTextFile("src/engine/shared/config_variables_exclient.h");
	const std::string ConfigSource = ReadTextFile("src/engine/shared/config_variables.h");

	EXPECT_EQ(ExConfigSource.find("MACRO_CONFIG_COL(ExMapBrowserColor, ex_map_browser_color"), std::string::npos);
	EXPECT_EQ(ExConfigSource.find("MACRO_CONFIG_INT(ExMapBrowserOpacity, ex_map_browser_opacity"), std::string::npos);

	// 兼容合同约束配置名和类型，默认颜色属于可调整的用户体验而非存档格式。
	EXPECT_NE(ConfigSource.find("MACRO_CONFIG_COL(UiColor, ui_color,"), std::string::npos);
	EXPECT_NE(ConfigSource.find("MACRO_CONFIG_COL(ClMenuPanelColor, cl_menu_panel_color, 0x000000"), std::string::npos);
	EXPECT_NE(ConfigSource.find("MACRO_CONFIG_INT(ClMenuPanelOpacity, cl_menu_panel_opacity, 30"), std::string::npos);
	EXPECT_NE(ConfigSource.find("MACRO_CONFIG_INT(ClMenuPanelElevatedOpacity, cl_menu_panel_elevated_opacity, 30"), std::string::npos);
	EXPECT_NE(ConfigSource.find("MACRO_CONFIG_INT(ClSettingsTabbarOpacity, cl_settings_tabbar_opacity, 30"), std::string::npos);
}

TEST(ExNewUiMenuSettingsColorsContract, ColorPickerUsesIndependentPointerCapture)
{
	const std::string Source = ReadTextFile("src/game/client/ui.cpp");
	const std::string Picker = FunctionBody(Source, "EEditState CUi::DoPickerLogic(");
	ASSERT_FALSE(Picker.empty());

	EXPECT_NE(Picker.find("const bool Inside = MouseHovered(pRect);"), std::string::npos);
	EXPECT_NE(Picker.find("if(Inside && MouseButtonClicked(0))"), std::string::npos);
	EXPECT_NE(Picker.find("if(!CheckActiveItem(pId))"), std::string::npos);
	EXPECT_NE(Picker.find("if(!MouseButton(0))"), std::string::npos);
	EXPECT_EQ(Picker.find("m_pLastEditingItem"), std::string::npos);
}

// 弹层输入深度由 CExPopupInputScope 保证，生产行为测试见 ExAnimDropdownTest.cpp。
