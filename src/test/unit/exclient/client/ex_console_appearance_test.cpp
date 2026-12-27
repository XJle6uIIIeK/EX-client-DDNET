#include <base/system.h>

#include <game/client/components/exclient/console_appearance.h>

#include <gtest/gtest.h>

TEST(ExConsoleAppearance, DefaultTerminalUsesDarkBackgroundAndLightText)
{
	const auto Palette = ExConsoleAppearance::ResolvePalette(0, 96, {});
	EXPECT_LT(Palette.m_aColors[ExConsoleAppearance::BACKGROUND].r, 0.1f);
	EXPECT_GT(Palette.m_aColors[ExConsoleAppearance::TEXT].r, 0.75f);
	EXPECT_FLOAT_EQ(Palette.m_aColors[ExConsoleAppearance::BACKGROUND].a, 0.96f);
	EXPECT_FLOAT_EQ(Palette.m_aColors[ExConsoleAppearance::TEXT].a, 1.0f);
}

TEST(ExConsoleAppearance, ClassicPresetUsesABlueBackground)
{
	const auto Palette = ExConsoleAppearance::ResolvePalette(1, 100, {});
	const auto Background = Palette.m_aColors[ExConsoleAppearance::BACKGROUND];
	EXPECT_GT(Background.b, Background.g);
	EXPECT_GT(Background.g, Background.r);
}

TEST(ExConsoleAppearance, CustomColorsKeepOpaqueTextAndIndependentBackgroundOpacity)
{
	std::array<unsigned, ExConsoleAppearance::COLOR_COUNT> aCustom{};
	aCustom.fill(ColorHSLA(0.5f, 0.75f, 0.6f, 1.0f).Pack(false));
	const auto Palette = ExConsoleAppearance::ResolvePalette(ExConsoleAppearance::CONFIG_CUSTOM_SCHEME, 50, aCustom);
	const auto Expected = color_cast<ColorRGBA>(ColorHSLA(aCustom[0]));
	EXPECT_EQ(Palette.m_aColors[ExConsoleAppearance::TEXT], Expected);
	EXPECT_FLOAT_EQ(Palette.m_aColors[ExConsoleAppearance::BACKGROUND].r, Expected.r);
	EXPECT_FLOAT_EQ(Palette.m_aColors[ExConsoleAppearance::BACKGROUND].a, 0.5f);
}

TEST(ExConsoleAppearance, InvalidExternalValuesHaveBoundedFallbacks)
{
	EXPECT_EQ(ExConsoleAppearance::ResolvePalette(99, 96, {}).m_aColors, ExConsoleAppearance::ResolvePalette(0, 96, {}).m_aColors);
	EXPECT_FLOAT_EQ(ExConsoleAppearance::ResolvePalette(0, -10, {}).m_aColors[0].a, 0.2f);
	EXPECT_FLOAT_EQ(ExConsoleAppearance::ResolvePalette(0, 200, {}).m_aColors[0].a, 1.0f);
	EXPECT_FLOAT_EQ(ExConsoleAppearance::FontSize(-1), 1.0f);
	EXPECT_FLOAT_EQ(ExConsoleAppearance::FontSize(100), 24.0f);
}

TEST(ExConsoleAppearance, ResetRestoresAppearanceAndPreservesLogFilters)
{
	CConfig Config{};
	Config.m_ExConsoleFilterMask = 2;
	Config.m_ExConsoleFontSize = 24;
	Config.m_ExConsoleColorScheme = 0;
	Config.m_ExConsoleOpacity = 20;
	Config.m_ExConsoleLineSpacing = 12;
	Config.m_ExConsoleHighlightCommands = 0;
	Config.m_ExConsoleBackgroundColor = 0x123456;
	Config.m_ExConsoleLinkHoverHueShift = 0;
	ExConsoleAppearance::Reset(Config);
	EXPECT_EQ(Config.m_ExConsoleFilterMask, 2);
	EXPECT_EQ(Config.m_ExConsoleFontSize, 9);
	EXPECT_EQ(Config.m_ExConsoleColorScheme, ExConsoleAppearance::CONFIG_CUSTOM_SCHEME);
	EXPECT_EQ(Config.m_ExConsoleOpacity, 80);
	EXPECT_EQ(Config.m_ExConsoleLineSpacing, 0);
	EXPECT_EQ(Config.m_ExConsoleHighlightCommands, 1);
	EXPECT_EQ(Config.m_ExConsoleBackgroundColor, 0x00002C);
	EXPECT_EQ(Config.m_ExConsoleLinkColor, DefaultConfig::ExConsoleLinkColor);
	EXPECT_EQ(Config.m_ExConsoleLinkHoverHueShift, 45);
	EXPECT_EQ(Config.m_ExConsoleSearchSelectedColor, DefaultConfig::ExConsoleSearchSelectedColor);
}

TEST(ExConsoleAppearance, DefaultConfigUsesCurrentConsoleLook)
{
	EXPECT_EQ(DefaultConfig::ExConsoleFontSize, 9);
	EXPECT_EQ(DefaultConfig::ExConsoleColorScheme, ExConsoleAppearance::CONFIG_CUSTOM_SCHEME);
	EXPECT_EQ(DefaultConfig::ExConsoleOpacity, 80);
	EXPECT_EQ(DefaultConfig::ExConsoleBackgroundColor, 0x00002C);
	EXPECT_EQ(DefaultConfig::ExConsoleLinkHoverHueShift, 45);
}

TEST(ExConsoleAppearance, LinkHoverRotatesHueWithoutChangingSaturationLightnessOrAlpha)
{
	const ColorRGBA Link = color_cast<ColorRGBA>(ColorHSLA(0.60f, 0.80f, 0.55f, 0.70f));
	const ColorRGBA Hover = ExConsoleAppearance::LinkHoverColor(Link, 45);
	const ColorHSLA LinkHsla = color_cast<ColorHSLA>(Link);
	const ColorHSLA HoverHsla = color_cast<ColorHSLA>(Hover);
	EXPECT_NE(Hover, Link);
	EXPECT_NEAR(HoverHsla.h, LinkHsla.h + 45.0f / 360.0f, 0.001f);
	EXPECT_NEAR(HoverHsla.s, LinkHsla.s, 0.001f);
	EXPECT_NEAR(HoverHsla.l, LinkHsla.l, 0.001f);
	EXPECT_NEAR(HoverHsla.a, LinkHsla.a, 0.001f);
	EXPECT_EQ(ExConsoleAppearance::LinkHoverColor(Link, 0), Link);
}

TEST(ExConsoleAppearance, LinkHoverWrapsHueAcrossTheColorWheel)
{
	const ColorRGBA Link = color_cast<ColorRGBA>(ColorHSLA(0.95f, 0.80f, 0.55f, 1.0f));
	const ColorHSLA Hover = color_cast<ColorHSLA>(ExConsoleAppearance::LinkHoverColor(Link, 45));
	EXPECT_NEAR(Hover.h, 0.075f, 0.001f);
}

TEST(ExConsoleAppearance, FontSizeAllowsOneThroughSevenWithoutClampingToEight)
{
	for(int Size = 1; Size <= 7; ++Size)
		EXPECT_FLOAT_EQ(ExConsoleAppearance::FontSize(Size), static_cast<float>(Size));
}

TEST(ExConsoleAppearance, CustomBackgroundChangesBorderAndShadowColors)
{
	std::array<unsigned, ExConsoleAppearance::COLOR_COUNT> aCustom{};
	aCustom.fill(ColorHSLA(0.0f, 0.0f, 0.9f, 1.0f).Pack(false));
	aCustom[ExConsoleAppearance::BACKGROUND] = ColorHSLA(0.0f, 0.8f, 0.4f, 1.0f).Pack(false);
	const auto Red = ExConsoleAppearance::ResolvePalette(ExConsoleAppearance::CONFIG_CUSTOM_SCHEME, 80, aCustom);
	aCustom[ExConsoleAppearance::BACKGROUND] = ColorHSLA(0.6f, 0.8f, 0.4f, 1.0f).Pack(false);
	const auto Blue = ExConsoleAppearance::ResolvePalette(ExConsoleAppearance::CONFIG_CUSTOM_SCHEME, 80, aCustom);
	EXPECT_NE(Red.m_Border, Blue.m_Border);
	EXPECT_GT(Red.m_Border.r, Red.m_Border.b);
	EXPECT_GT(Blue.m_Border.b, Blue.m_Border.r);
	EXPECT_GT(Red.m_Shadow.r, Red.m_Shadow.b);
	EXPECT_GT(Blue.m_Shadow.b, Blue.m_Shadow.r);
	for(const auto &Palette : {Red, Blue})
	{
		const auto Background = Palette.m_aColors[ExConsoleAppearance::BACKGROUND];
		EXPECT_FLOAT_EQ(Palette.m_Shadow.r, Background.r);
		EXPECT_FLOAT_EQ(Palette.m_Shadow.g, Background.g);
		EXPECT_FLOAT_EQ(Palette.m_Shadow.b, Background.b);
	}
}

TEST(ExConsoleAppearance, CustomTextChangesBorderWithoutChangingShadow)
{
	std::array<unsigned, ExConsoleAppearance::COLOR_COUNT> aCustom{};
	aCustom.fill(ColorHSLA(0.0f, 0.0f, 0.4f, 1.0f).Pack(false));
	aCustom[ExConsoleAppearance::TEXT] = ColorHSLA(0.0f, 0.0f, 0.1f, 1.0f).Pack(false);
	const auto DarkText = ExConsoleAppearance::ResolvePalette(ExConsoleAppearance::CONFIG_CUSTOM_SCHEME, 80, aCustom);
	aCustom[ExConsoleAppearance::TEXT] = ColorHSLA(0.0f, 0.0f, 0.9f, 1.0f).Pack(false);
	const auto LightText = ExConsoleAppearance::ResolvePalette(ExConsoleAppearance::CONFIG_CUSTOM_SCHEME, 80, aCustom);
	const auto Background = LightText.m_aColors[ExConsoleAppearance::BACKGROUND];
	EXPECT_LT(DarkText.m_Border.r, Background.r);
	EXPECT_GT(LightText.m_Border.r, Background.r);
	EXPECT_LT(LightText.m_Border.r, LightText.m_aColors[ExConsoleAppearance::TEXT].r);
	EXPECT_LT(LightText.m_Border.r - Background.r, Background.r - DarkText.m_aColors[ExConsoleAppearance::TEXT].r);
	EXPECT_EQ(DarkText.m_Shadow, LightText.m_Shadow);
}

TEST(ExConsoleAppearance, OpacityChangesDecorationAlphaWithoutChangingRgb)
{
	for(int Scheme : {0, 1, 2})
	{
		SCOPED_TRACE(Scheme);
		std::array<unsigned, ExConsoleAppearance::COLOR_COUNT> aCustom{};
		aCustom.fill(ColorHSLA(0.3f, 0.7f, 0.5f, 1.0f).Pack(false));
		const auto Translucent = ExConsoleAppearance::ResolvePalette(Scheme, 20, aCustom);
		const auto Opaque = ExConsoleAppearance::ResolvePalette(Scheme, 100, aCustom);
		EXPECT_LT(Translucent.m_Border.a, Opaque.m_Border.a);
		EXPECT_LT(Translucent.m_Shadow.a, Opaque.m_Shadow.a);
		for(const auto &Palette : {Translucent, Opaque})
		{
			EXPECT_FLOAT_EQ(Palette.m_Border.a, Palette.m_aColors[ExConsoleAppearance::BACKGROUND].a);
			EXPECT_GT(Palette.m_Shadow.a, 0.0f);
			EXPECT_LT(Palette.m_Shadow.a, Palette.m_aColors[ExConsoleAppearance::BACKGROUND].a);
		}
		EXPECT_EQ(Translucent.m_Border.WithAlpha(1.0f), Opaque.m_Border.WithAlpha(1.0f));
		EXPECT_EQ(Translucent.m_Shadow.WithAlpha(1.0f), Opaque.m_Shadow.WithAlpha(1.0f));
		const auto BelowMinimum = ExConsoleAppearance::ResolvePalette(Scheme, -10, aCustom);
		const auto AboveMaximum = ExConsoleAppearance::ResolvePalette(Scheme, 200, aCustom);
		EXPECT_EQ(BelowMinimum.m_Border, Translucent.m_Border);
		EXPECT_EQ(BelowMinimum.m_Shadow, Translucent.m_Shadow);
		EXPECT_EQ(AboveMaximum.m_Border, Opaque.m_Border);
		EXPECT_EQ(AboveMaximum.m_Shadow, Opaque.m_Shadow);
	}
}

TEST(ExConsoleAppearance, SwitchingBackToPresetsRestoresDecorations)
{
	std::array<unsigned, ExConsoleAppearance::COLOR_COUNT> aCustom{};
	aCustom.fill(ColorHSLA(0.3f, 0.8f, 0.6f, 1.0f).Pack(false));
	const auto Custom = ExConsoleAppearance::ResolvePalette(ExConsoleAppearance::CONFIG_CUSTOM_SCHEME, 96, aCustom);
	for(int Scheme : {0, 1})
	{
		SCOPED_TRACE(Scheme);
		const auto Restored = ExConsoleAppearance::ResolvePalette(Scheme, 96, aCustom);
		const auto Preset = ExConsoleAppearance::ResolvePalette(Scheme, 96, {});
		EXPECT_EQ(Restored.m_Border, Preset.m_Border);
		EXPECT_EQ(Restored.m_Shadow, Preset.m_Shadow);
		EXPECT_NE(Restored.m_Border, Custom.m_Border);
		EXPECT_NE(Restored.m_Shadow, Custom.m_Shadow);
		EXPECT_GT(Restored.m_Border.r, Restored.m_aColors[ExConsoleAppearance::BACKGROUND].r);
		EXPECT_LT(Restored.m_Border.r, Restored.m_aColors[ExConsoleAppearance::TEXT].r);
	}
	const auto Fallback = ExConsoleAppearance::ResolvePalette(99, 96, aCustom);
	const auto Default = ExConsoleAppearance::ResolvePalette(0, 96, {});
	EXPECT_EQ(Fallback.m_Border, Default.m_Border);
	EXPECT_EQ(Fallback.m_Shadow, Default.m_Shadow);
}

TEST(ExConsoleAppearance, ResetRestoresDefaultDecorations)
{
	CConfig Config{};
	ExConsoleAppearance::Reset(Config);
	const auto Default = ExConsoleAppearance::Palette(Config);
	Config.m_ExConsoleColorScheme = 2;
	Config.m_ExConsoleOpacity = 20;
	Config.m_ExConsoleBackgroundColor = ColorHSLA(0.3f, 0.8f, 0.6f, 1.0f).Pack(false);
	Config.m_ExConsoleTextColor = ColorHSLA(0.0f, 0.0f, 0.1f, 1.0f).Pack(false);
	const auto Custom = ExConsoleAppearance::Palette(Config);
	EXPECT_NE(Custom.m_Border, Default.m_Border);
	EXPECT_NE(Custom.m_Shadow, Default.m_Shadow);
	ExConsoleAppearance::Reset(Config);
	const auto Restored = ExConsoleAppearance::Palette(Config);
	EXPECT_EQ(Restored.m_Border, Default.m_Border);
	EXPECT_EQ(Restored.m_Shadow, Default.m_Shadow);
}

// 内置方案必须真的接管背景与前景：选中 Campbell 后不是原来的现代终端配色。
TEST(ExConsoleAppearance, BuiltinSchemeReplacesBackgroundAndText)
{
	const int CampbellIndex = ExConsoleAppearance::k_BuiltinSchemeBase + [] {
		for(int i = 0; i < ExConsoleSchemes::Count(); ++i)
			if(str_comp(ExConsoleSchemes::At(i).m_pName, "Campbell") == 0)
				return i;
		return -1;
	}();
	ASSERT_GT(CampbellIndex, ExConsoleAppearance::k_BuiltinSchemeBase - 1);
	const auto Palette = ExConsoleAppearance::ResolvePalette(CampbellIndex, 96, {});
	// Campbell 背景 #0C0C0C、前景 #CCCCCC。
	EXPECT_NEAR(Palette.m_aColors[ExConsoleAppearance::BACKGROUND].r, 0x0C / 255.0f, 1e-4f);
	EXPECT_NEAR(Palette.m_aColors[ExConsoleAppearance::TEXT].r, 0xCC / 255.0f, 1e-4f);
	EXPECT_NE(Palette.m_aColors[ExConsoleAppearance::BACKGROUND], ExConsoleAppearance::ResolvePalette(0, 96, {}).m_aColors[ExConsoleAppearance::BACKGROUND]);
}

// 语法层级在任意内置方案下都保持强弱关系：命令/链接/搜索都要与正文区分开。
TEST(ExConsoleAppearance, EveryBuiltinSchemeKeepsSyntaxColorsDistinctFromBodyText)
{
	for(int Index = 0; Index < ExConsoleSchemes::Count(); ++Index)
	{
		SCOPED_TRACE(ExConsoleSchemes::At(Index).m_pName);
		const auto Palette = ExConsoleAppearance::ResolvePalette(ExConsoleAppearance::k_BuiltinSchemeBase + Index, 96, {});
		const auto Text = Palette.m_aColors[ExConsoleAppearance::TEXT];
		for(int Color : {ExConsoleAppearance::COMMAND, ExConsoleAppearance::PARAMETER, ExConsoleAppearance::STRING,
			    ExConsoleAppearance::NUMBER, ExConsoleAppearance::LINK})
		{
			EXPECT_NE(Palette.m_aColors[Color], Text);
		}
		// 搜索高亮必须与正文可区分，否则命中看不出来。
		EXPECT_NE(Palette.m_aColors[ExConsoleAppearance::SEARCH], Text);
		// 部分方案的黄色与正文相同，此时"当前命中"改成能与命中色区分的色。
		EXPECT_NE(Palette.m_aColors[ExConsoleAppearance::SEARCH], Palette.m_aColors[ExConsoleAppearance::SEARCH_SELECTED]);
		// 内置方案全部不透明，背景透明度仍由 Opacity 单独控制。
		EXPECT_FLOAT_EQ(Palette.m_aColors[ExConsoleAppearance::BACKGROUND].a, 0.96f);
		EXPECT_FLOAT_EQ(Palette.m_aColors[ExConsoleAppearance::TEXT].a, 1.0f);
	}
}

// 方案编号越界时退回现代终端，不能让界面崩或画面全黑。
TEST(ExConsoleAppearance, UnknownSchemeValueFallsBackToTheDefaultPalette)
{
	const auto Default = ExConsoleAppearance::ResolvePalette(0, 96, {});
	EXPECT_EQ(ExConsoleAppearance::ResolvePalette(ExConsoleAppearance::k_BuiltinSchemeBase + ExConsoleSchemes::Count(), 96, {}).m_aColors, Default.m_aColors);
	EXPECT_EQ(ExConsoleAppearance::ResolvePalette(9999, 96, {}).m_aColors, Default.m_aColors);
	EXPECT_FALSE(ExConsoleAppearance::IsBuiltinScheme(2));
	EXPECT_FALSE(ExConsoleAppearance::IsBuiltinScheme(ExConsoleAppearance::k_BuiltinSchemeBase + ExConsoleSchemes::Count()));
	EXPECT_TRUE(ExConsoleAppearance::IsBuiltinScheme(ExConsoleAppearance::k_BuiltinSchemeBase));
}

// 透明度对外置方案同样只作用于背景，不改变文字与语法色。
TEST(ExConsoleAppearance, BuiltinSchemeOpacityOnlyAffectsBackgroundAlpha)
{
	const int Scheme = ExConsoleAppearance::k_BuiltinSchemeBase;
	const auto Opaque = ExConsoleAppearance::ResolvePalette(Scheme, 100, {});
	const auto Translucent = ExConsoleAppearance::ResolvePalette(Scheme, 40, {});
	for(int Color = 1; Color < ExConsoleAppearance::COLOR_COUNT; ++Color)
		EXPECT_EQ(Opaque.m_aColors[Color], Translucent.m_aColors[Color]);
	EXPECT_FLOAT_EQ(Translucent.m_aColors[ExConsoleAppearance::BACKGROUND].a, 0.4f);
	EXPECT_EQ(Opaque.m_aColors[ExConsoleAppearance::BACKGROUND].WithAlpha(1.0f), Translucent.m_aColors[ExConsoleAppearance::BACKGROUND].WithAlpha(1.0f));
}

TEST(ExConsoleAppearance, CustomSchemeIsTheOnlyConfigValueUsingPlayerColors)
{
	// 渲染、布局与测量共用这一个判断：只有配置值 2 走玩家的九项取色。
	EXPECT_TRUE(ExConsoleAppearance::IsCustomScheme(ExConsoleAppearance::CONFIG_CUSTOM_SCHEME));
	EXPECT_FALSE(ExConsoleAppearance::IsCustomScheme(0));
	EXPECT_FALSE(ExConsoleAppearance::IsCustomScheme(1));
	EXPECT_FALSE(ExConsoleAppearance::IsCustomScheme(3));
}
