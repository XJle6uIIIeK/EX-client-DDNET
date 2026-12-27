// 连接质量图标独立颜色策略：档位语义色 / 跟随全局图标色 / 自定义色三模式。
// 根因回归：DrawExIcon 内部用全局图标色覆盖调用方颜色，hud 按网络档位传的
// 语义色（白/琥珀/暗灰）被架空；策略必须把着色决定权交还配置模式。
#include <engine/shared/config.h>

#include <game/client/ex_icon.h>

#include <gtest/gtest.h>

namespace
{
	class CExSignalIconColorTest : public ::testing::Test
	{
		int m_Mode = g_Config.m_ExHudIslandSignalColorMode;
		unsigned m_Custom = g_Config.m_ExHudIslandSignalColor;
		int m_Preset = g_Config.m_ExUiIconColor;
		int m_CustomEnabled = g_Config.m_ExUiIconCustomColorEnabled;
		unsigned m_GlobalCustom = g_Config.m_ExUiIconCustomColor;

	protected:
		void TearDown() override
		{
			g_Config.m_ExHudIslandSignalColorMode = m_Mode;
			g_Config.m_ExHudIslandSignalColor = m_Custom;
			g_Config.m_ExUiIconColor = m_Preset;
			g_Config.m_ExUiIconCustomColorEnabled = m_CustomEnabled;
			g_Config.m_ExUiIconCustomColor = m_GlobalCustom;
		}
	};
}

TEST_F(CExSignalIconColorTest, QualityModeKeepsCallerTierColor)
{
	g_Config.m_ExHudIslandSignalColorMode = EX_SIGNAL_COLOR_QUALITY;
	const ColorRGBA Tier(1.0f, 0.72f, 0.30f, 0.85f);
	EXPECT_EQ(ConfiguredExSignalIconColor(Tier, Tier), Tier);
	// 非法配置值回退档位模式。
	g_Config.m_ExHudIslandSignalColorMode = 0;
	EXPECT_EQ(ConfiguredExSignalIconColor(Tier, Tier), Tier);
	g_Config.m_ExHudIslandSignalColorMode = 99;
	EXPECT_EQ(ConfiguredExSignalIconColor(Tier, Tier), Tier);
}

TEST_F(CExSignalIconColorTest, GlobalModeFollowsUiIconPresetAndKeepsTierAlpha)
{
	g_Config.m_ExHudIslandSignalColorMode = EX_SIGNAL_COLOR_GLOBAL;
	const ColorRGBA Tier(1.0f, 0.72f, 0.30f, 0.85f);
	g_Config.m_ExUiIconColor = 1;
	EXPECT_FLOAT_EQ(ConfiguredExSignalIconColor(Tier, Tier).r, 1.0f);
	EXPECT_FLOAT_EQ(ConfiguredExSignalIconColor(Tier, Tier).g, 1.0f);
	EXPECT_FLOAT_EQ(ConfiguredExSignalIconColor(Tier, Tier).b, 1.0f);
	EXPECT_FLOAT_EQ(ConfiguredExSignalIconColor(Tier, Tier).a, 0.85f);
	g_Config.m_ExUiIconColor = 2;
	const ColorRGBA Black = ConfiguredExSignalIconColor(Tier, Tier);
	EXPECT_FLOAT_EQ(Black.r, 0.0f);
	EXPECT_FLOAT_EQ(Black.g, 0.0f);
	EXPECT_FLOAT_EQ(Black.b, 0.0f);
	EXPECT_FLOAT_EQ(Black.a, 0.85f);
	// 全局自定义开关打开时采用全局自定义色。
	g_Config.m_ExUiIconCustomColorEnabled = 1;
	g_Config.m_ExUiIconCustomColor = ColorHSLA(0.37f, 0.8f, 0.45f).Pack(false);
	const ColorRGBA Expected = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ExUiIconCustomColor)).WithAlpha(0.85f);
	EXPECT_EQ(ConfiguredExSignalIconColor(Tier, Tier), Expected);
}

TEST_F(CExSignalIconColorTest, CustomModeUsesDedicatedConfigColor)
{
	g_Config.m_ExHudIslandSignalColorMode = EX_SIGNAL_COLOR_CUSTOM;
	g_Config.m_ExHudIslandSignalColor = ColorHSLA(0.0f, 1.0f, 0.5f).Pack(false);
	const ColorRGBA Tier(0.6f, 0.64f, 0.70f, 0.42f);
	const ColorRGBA Actual = ConfiguredExSignalIconColor(Tier, Tier);
	const ColorRGBA Expected = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ExHudIslandSignalColor));
	EXPECT_FLOAT_EQ(Actual.r, Expected.r);
	EXPECT_FLOAT_EQ(Actual.g, Expected.g);
	EXPECT_FLOAT_EQ(Actual.b, Expected.b);
	// alpha 沿用档位色的动画透明度，不被配置覆盖。
	EXPECT_FLOAT_EQ(Actual.a, 0.42f);
	// 自定义模式不受全局预设影响。
	g_Config.m_ExUiIconColor = 4;
	EXPECT_EQ(ConfiguredExSignalIconColor(Tier, Tier), Actual);
}

TEST_F(CExSignalIconColorTest, ModeIndexMatchesConfigValue)
{
	g_Config.m_ExHudIslandSignalColorMode = 2;
	EXPECT_EQ(ExSignalIconColorMode(), EX_SIGNAL_COLOR_GLOBAL);
	g_Config.m_ExHudIslandSignalColorMode = 3;
	EXPECT_EQ(ExSignalIconColorMode(), EX_SIGNAL_COLOR_CUSTOM);
}
