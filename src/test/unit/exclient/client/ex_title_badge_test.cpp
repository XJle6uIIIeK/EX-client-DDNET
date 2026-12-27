#include <engine/shared/json.h>
#include <engine/shared/jsonwriter.h>

#include <game/client/components/exclient/ex_title_badge.h>
#include <game/client/components/exclient/exclient_utils.h>

#include <gtest/gtest.h>

#include <memory>

namespace
{
	using CJson = std::unique_ptr<json_value, decltype(&json_value_free)>;
	CJson ReadJson(const char *pText)
	{
		return CJson(json_parse(pText, str_length(pText)), json_value_free);
	}
}

TEST(ExTitleBadge, LargerLabelKeepsTheCapsuleHeight)
{
	EXPECT_FLOAT_EQ(ExTitleBadgeLabelFontSize(24.0f), 16.0f);
	const vec2 Size = ExTitleBadgeSize(96.0f, 16.0f);
	EXPECT_FLOAT_EQ(Size.x, 150.0f);
	EXPECT_FLOAT_EQ(Size.y, 24.0f);
	const vec2 Large = ExTitleBadgeSize(288.0f, 48.0f);
	EXPECT_FLOAT_EQ(Large.x, 450.0f);
	EXPECT_FLOAT_EQ(Large.y, 72.0f);
}

TEST(ExTitleBadge, DisplayTextKeepsLiteralBracketsInBothStyles)
{
	SExTitleAppearance Text;
	Text.m_BackdropEnabled = false;
	EXPECT_EQ(ExTitleDisplayText("猫", Text), "「猫」");
	EXPECT_EQ(ExTitleDisplayText("[猫]", Text), "「[猫]」");
	EXPECT_EQ(ExTitleDisplayText("[猫]", {}), "[猫]");
	EXPECT_TRUE(ExTitleDisplayText("", Text).empty());
	EXPECT_TRUE(ExTitleDisplayText(nullptr, Text).empty());
	Text.m_TextBrackets = false;
	EXPECT_EQ(ExTitleDisplayText("猫", Text), "猫");
	EXPECT_TRUE(ExTitleDisplayText("", Text).empty());
	EXPECT_TRUE(ExTitleDisplayText(nullptr, {}).empty());
}

TEST(ExTitleBadge, TextStylesKeepTheirPaletteWhenLocalWaveChanges)
{
	const unsigned aFirstColors[] = {0xff3636, 0x811d95, 0xffdc16, 0x00ffc8, 0x83efff};
	for(int Style = 1; Style <= 5; ++Style)
	{
		SCOPED_TRACE(Style);
		CTextCursor Still, Wave;
		Still.m_FontSize = Wave.m_FontSize = 12.0f;
		auto Appearance = ExLegacyTitleAppearance({EExTitleBadgeStyle::MOON, 0xa879e8, 100, Style});
		Appearance.m_TextShimmer = false;
		ExPrepareTitleTextCursor(Still, "「猫A」", Appearance, false, 0.0);
		ExPrepareTitleTextCursor(Wave, "「猫A」", Appearance, true, 0.5);
		ASSERT_FALSE(Still.m_vColorSplits.empty());
		EXPECT_EQ(Still.m_vColorSplits.front().m_Color.Pack(false), aFirstColors[Style - 1]);
		if(Style == 5)
			EXPECT_EQ(Still.m_vColorSplits.back().m_ColorEnd.Pack(false), 0x2437e6u);
		ASSERT_EQ(Still.m_vColorSplits.size(), Wave.m_vColorSplits.size());
		for(size_t i = 0; i < Still.m_vColorSplits.size(); ++i)
		{
			EXPECT_EQ(Still.m_vColorSplits[i].m_Color, Wave.m_vColorSplits[i].m_Color);
			EXPECT_EQ(Still.m_vColorSplits[i].m_ColorEnd, Wave.m_vColorSplits[i].m_ColorEnd);
		}
		EXPECT_TRUE(Still.m_vCharOffsets.empty());
		ASSERT_EQ(Wave.m_vCharOffsets.size(), 4u);
		EXPECT_EQ(Wave.m_vCharOffsets[2].m_CharIndex, str_length("「猫"));
		EXPECT_NE(Wave.m_vCharOffsets[0].m_YOffset, Wave.m_vCharOffsets[1].m_YOffset);
	}
}

TEST(ExTitleBadge, NameplateScaleChangesTheWholeCapsuleAndCanReturnToDefault)
{
	const float NameFontSize = 30.0f;
	for(const int Scale : {100, 50, 200, 125, 100})
	{
		SCOPED_TRACE(Scale);
		const float Height = ExNameplateTitleHeight(NameFontSize, Scale);
		const float LabelFontSize = ExTitleBadgeLabelFontSize(Height);
		const vec2 Size = ExTitleBadgeSize(LabelFontSize * 4.0f, LabelFontSize);
		EXPECT_FLOAT_EQ(Size.y, 24.0f * Scale / 100.0f);
		EXPECT_FLOAT_EQ(Size.x, 118.0f * Scale / 100.0f);
	}
}

TEST(ExTitleBadge, NameplateScaleClampsToSupportedRange)
{
	EXPECT_FLOAT_EQ(ExNameplateTitleHeight(30.0f, 0), 12.0f);
	EXPECT_FLOAT_EQ(ExNameplateTitleHeight(30.0f, 300), 48.0f);
	EXPECT_FLOAT_EQ(ExNameplateTitleHeight(-1.0f, 100), 0.0f);
}

TEST(ExTitleBadge, ShortTextKeepsTheIconAndPadding)
{
	EXPECT_FLOAT_EQ(ExTitleBadgeSize(8.0f, 16.0f).x, 66.0f);
	EXPECT_FLOAT_EQ(ExTitleBadgeSize(0.0f, 16.0f).x, 66.0f);
	EXPECT_FLOAT_EQ(ExTitleBadgeSize(-1.0f, -1.0f).y, 0.0f);
}

TEST(ExTitleBadge, VisibleGlyphsAreCenteredDespiteDifferentFontBearings)
{
	const CUIRect Rect{10.0f, 20.0f, 150.0f, 24.0f};
	for(const CUIRect Bounds : {CUIRect{0.0f, 2.0f, 96.0f, 12.0f}, CUIRect{1.0f, 5.0f, 38.0f, 8.0f}, CUIRect{-1.0f, 3.0f, 48.0f, 16.0f}})
	{
		SCOPED_TRACE(::testing::Message() << "Bearing " << Bounds.x << ", " << Bounds.y);
		const vec2 Position = ExTitleBadgeTextPosition(Rect, Bounds);
		EXPECT_FLOAT_EQ(Position.x + Bounds.x + Bounds.w * 0.5f, 84.5f);
		EXPECT_FLOAT_EQ(Position.y + Bounds.y + Bounds.h * 0.5f, 32.0f);
	}
}

TEST(ExTitleBadge, ScaledCapsuleKeepsGlyphsCenteredInItsTextArea)
{
	const CUIRect Bounds{0.5f, 1.0f, 47.0f, 6.0f};
	const vec2 Position = ExTitleBadgeTextPosition({5.0f, 7.0f, 67.5f, 12.0f}, Bounds);
	EXPECT_FLOAT_EQ(Position.x + Bounds.x + Bounds.w * 0.5f, 38.5f);
	EXPECT_FLOAT_EQ(Position.y + Bounds.y + Bounds.h * 0.5f, 13.0f);
}

TEST(ExTitleBadge, VisualBoundsAreRelativeToTheBakedTextOrigin)
{
	CTextCursor Cursor;
	Cursor.SetPosition(vec2(10.0f, 20.0f));
	Cursor.m_HasVisualBoundingBox = true;
	Cursor.m_VisualLeft = 12.0f;
	Cursor.m_VisualRight = 62.0f;
	Cursor.m_VisualTop = 23.0f;
	Cursor.m_VisualBottom = 37.0f;
	const CUIRect Bounds = ExTitleBadgeVisualBounds(Cursor);
	EXPECT_FLOAT_EQ(Bounds.x, 2.0f);
	EXPECT_FLOAT_EQ(Bounds.y, 3.0f);
	EXPECT_FLOAT_EQ(Bounds.w, 50.0f);
	EXPECT_FLOAT_EQ(Bounds.h, 14.0f);
}

TEST(ExTitleBadge, MissingVisualBoundsUsesTheMeasuredCursorHeight)
{
	CTextCursor Cursor;
	Cursor.SetPosition(vec2(10.0f, 20.0f));
	Cursor.m_LongestLineWidth = 55.0f;
	Cursor.m_LineCount = 3;
	Cursor.m_AlignedFontSize = 14.0f;
	Cursor.m_AlignedLineSpacing = 2.0f;
	const CUIRect Bounds = ExTitleBadgeVisualBounds(Cursor);
	EXPECT_FLOAT_EQ(Bounds.x, 0.0f);
	EXPECT_FLOAT_EQ(Bounds.y, 0.0f);
	EXPECT_FLOAT_EQ(Bounds.w, 55.0f);
	EXPECT_FLOAT_EQ(Bounds.h, 48.0f);
}

TEST(ExTitleBadge, ExtremeThemeColorsKeepDarkSurfacesAndReadableText)
{
	const auto Luminance = [](ColorRGBA Color) {
		const auto Linear = [](float Channel) {
			return Channel <= 0.04045f ? Channel / 12.92f : std::pow((Channel + 0.055f) / 1.055f, 2.4f);
		};
		return Linear(Color.r) * 0.2126f + Linear(Color.g) * 0.7152f + Linear(Color.b) * 0.0722f;
	};
	for(size_t Style = 0; Style < EX_TITLE_BADGE_THEMES.size(); ++Style)
	{
		for(unsigned Rgb : {0xffffffu, 0x000000u, 0xffff00u, 0x78797au})
		{
			SCOPED_TRACE(Rgb);
			const auto P = ExTitleBadgePalette({static_cast<EExTitleBadgeStyle>(Style), Rgb, 40}, 0.5f);
			EXPECT_LT(Luminance(P.m_BgDeep), Luminance(P.m_BgGlow));
			EXPECT_GT((Luminance(P.m_TextOnBgEnd) + 0.05f) / (Luminance(P.m_BgGlow) + 0.05f), 4.5f);
			EXPECT_GT((Luminance(P.m_TextNoBgEnd) + 0.05f) / 0.05f, 4.5f);
			for(const ColorRGBA Color : {P.m_BgDeep, P.m_BgGlow, P.m_NebulaDeep, P.m_Border, P.m_BorderBright, P.m_Accent,
				    P.m_CoreBright, P.m_TextOnBgStart, P.m_TextOnBgEnd, P.m_TextNoBgStart, P.m_TextNoBgEnd})
			{
				EXPECT_FLOAT_EQ(Color.a, 0.2f);
				if(Rgb != 0xffff00)
					EXPECT_LT(color_cast<ColorHSLA>(Color).s, 0.06f);
			}
		}
	}
}

TEST(ExTitleBadge, ThemeChangesOnlyReplaceDefaultConfigColor)
{
	const auto Moon = EExTitleBadgeStyle::MOON;
	const auto Earth = EExTitleBadgeStyle::EARTH;
	EXPECT_EQ(ExTitleThemeConfigColor(Moon), 0xbcb4b1u);
	EXPECT_EQ(ExTitleThemeRgb(Earth, ExTitleThemeConfigAfterStyleChange(Moon, Earth, ExTitleThemeConfigColor(Moon))), 0x3fa0e8u);
	EXPECT_EQ(ExTitleThemeConfigAfterStyleChange(Moon, Earth, 0x3c9980u), 0x3c9980u);
}

TEST(ExTitleBadge, ExplicitTextColorsAndShimmerKeepTheirOwnLayer)
{
	SExTitleAppearance Appearance;
	Appearance.m_TextShimmer = false;
	Appearance.m_TextColorMode = EExTitleTextColorMode::FOLLOW_SOLID;
	CTextCursor On, Off, Custom, Lit;
	ExPrepareTitleTextCursor(On, "星", Appearance, false, 0.0);
	Appearance.m_BackdropEnabled = false;
	ExPrepareTitleTextCursor(Off, "星", Appearance, false, 0.0);
	const auto Palette = ExTitleBadgePalette(Appearance);
	ASSERT_EQ(On.m_vColorSplits.size(), 1u);
	ASSERT_EQ(Off.m_vColorSplits.size(), 1u);
	EXPECT_EQ(On.m_vColorSplits[0].m_Color, Palette.m_TextOnBgStart);
	EXPECT_EQ(Off.m_vColorSplits[0].m_Color, Palette.m_TextNoBgEnd);
	Appearance.m_TextColorMode = EExTitleTextColorMode::CUSTOM;
	Appearance.m_TextColor = 0x003366;
	ExPrepareTitleTextCursor(Custom, "星", Appearance, false, 0.0);
	Appearance.m_Style = EExTitleBadgeStyle::SUN;
	Appearance.m_TextShimmer = true;
	ExPrepareTitleTextCursor(Lit, "星", Appearance, false, 0.0);
	ASSERT_EQ(Custom.m_vColorSplits.size(), 1u);
	ASSERT_EQ(Lit.m_vColorSplits.size(), 1u);
	EXPECT_EQ(Custom.m_vColorSplits[0].m_Color, ColorRGBA(0x003366));
	EXPECT_GT(Lit.m_vColorSplits[0].m_Color.b, Custom.m_vColorSplits[0].m_Color.b);
	EXPECT_FLOAT_EQ(Lit.m_vColorSplits[0].m_Color.a, Custom.m_vColorSplits[0].m_Color.a);
}

TEST(ExTitleBadge, TextStyleFitsBesideTheNameWithoutCapsulePadding)
{
	CTextCursor Cursor;
	Cursor.m_FontSize = 12.0f;
	Cursor.m_LineWidth = 70.0f;
	Cursor.m_X = 28.0f;
	SExTitleAppearance Appearance;
	Appearance.m_BackdropEnabled = false;
	const CUIRect Rect = ExLayoutTitleBadge(Cursor, 36.0f, Appearance);
	EXPECT_EQ(Cursor.m_LineCount, 1);
	EXPECT_FLOAT_EQ(Rect.x, 28.0f);
	EXPECT_FLOAT_EQ(Rect.w, 36.0f);
	EXPECT_FLOAT_EQ(Rect.h, 12.0f);
	EXPECT_FLOAT_EQ(Cursor.m_X, 65.8f);
}

TEST(ExTitleBadge, InlinePlacementKeepsTheWholeCapsuleBeforeTheNickname)
{
	CTextCursor Cursor;
	Cursor.SetPosition(vec2(10.0f, 20.0f));
	Cursor.m_FontSize = 24.0f;
	const CUIRect Rect = ExLayoutTitleBadge(Cursor, 96.0f);
	EXPECT_FLOAT_EQ(Rect.x, 10.0f);
	EXPECT_FLOAT_EQ(Rect.y, 20.0f);
	EXPECT_FLOAT_EQ(Rect.w, 150.0f);
	EXPECT_FLOAT_EQ(Rect.h, 24.0f);
	EXPECT_GT(Cursor.m_X, Rect.x + Rect.w);
}

TEST(ExTitleBadge, InsufficientWidthWrapsTheWholeCapsule)
{
	CTextCursor Cursor;
	Cursor.SetPosition(vec2(10.0f, 20.0f));
	Cursor.m_X = 80.0f;
	Cursor.m_LineWidth = 150.0f;
	Cursor.m_FontSize = 24.0f;
	Cursor.m_AlignedFontSize = 26.0f;
	Cursor.m_AlignedLineSpacing = 2.0f;
	const CUIRect Rect = ExLayoutTitleBadge(Cursor, 96.0f);
	EXPECT_EQ(Cursor.m_LineCount, 2);
	EXPECT_FLOAT_EQ(Rect.x, 10.0f);
	EXPECT_FLOAT_EQ(Cursor.m_Y, 48.0f);
}

TEST(ExTitleBadge, NarrowLineScalesTheWholeCapsuleProportionally)
{
	CTextCursor Cursor;
	Cursor.m_FontSize = 24.0f;
	Cursor.m_LineWidth = 30.0f;
	const CUIRect Rect = ExLayoutTitleBadge(Cursor, 96.0f);
	EXPECT_LE(Rect.w, 30.0f);
	EXPECT_NEAR(Rect.w / Rect.h, 150.0f / 24.0f, 0.00001f);
	EXPECT_FLOAT_EQ(Cursor.m_X, 30.0f);
}

TEST(ExTitleBadge, ServerProfilePreservesBlackAndFullyTransparentAppearance)
{
	const auto Json = ReadJson(R"({"style":"sun","color":0,"opacity":0})");
	SExTitleAppearance Appearance;
	ASSERT_TRUE(ParseExTitleAppearance(Json.get(), Appearance));
	EXPECT_EQ(Appearance.m_Style, EExTitleBadgeStyle::SUN);
	EXPECT_EQ(Appearance.m_Color, 0u);
	EXPECT_EQ(Appearance.m_Opacity, 0);
}

TEST(ExTitleBadge, ProfilesKeepLegacyCapsulesAndDetectTextStyleSupport)
{
	SExTitleAppearance Appearance;
	bool TextStyleSupported = true;
	bool ExtendedSupported = true;
	const auto Legacy = ReadJson(R"({"style":"sun","color":0,"opacity":0})");
	ASSERT_TRUE(ParseExTitleAppearance(Legacy.get(), Appearance, &TextStyleSupported, &ExtendedSupported));
	EXPECT_FALSE(TextStyleSupported);
	EXPECT_FALSE(ExtendedSupported);
	EXPECT_EQ(Appearance.m_TextStyle, 0);
	for(const int Style : {0, 1, 2, 3, 4, 5})
	{
		SCOPED_TRACE(Style);
		char aJson[128];
		str_format(aJson, sizeof(aJson), R"({"style":"sun","color":0,"opacity":0,"text_style":%d})", Style);
		const auto Profile = ReadJson(aJson);
		ASSERT_TRUE(ParseExTitleAppearance(Profile.get(), Appearance, &TextStyleSupported, &ExtendedSupported));
		EXPECT_TRUE(TextStyleSupported);
		EXPECT_FALSE(ExtendedSupported);
		EXPECT_EQ(Appearance.m_BackdropEnabled, Style == 0);
		EXPECT_EQ(Appearance.m_TextColorMode, Style > 0 ? EExTitleTextColorMode::CLASSIC : EExTitleTextColorMode::FOLLOW_GRADIENT);
		EXPECT_EQ(Appearance.m_TextStyle, Style);
		EXPECT_EQ(Appearance.m_Style, EExTitleBadgeStyle::SUN);
	}
}

TEST(ExTitleBadge, InvalidOrMissingAppearanceFallsBackAsOneUnit)
{
	for(const char *pJson : {"null", "[]", R"({"style":"sun","color":-1,"opacity":80})",
		    R"({"style":"sun","color":16777216,"opacity":80})", R"({"style":"moon","color":1,"opacity":101})",
		    R"({"style":"unknown","color":1,"opacity":80})", R"({"style":"sun","color":1.5,"opacity":80})",
		    R"({"style":"sun","color":1})", R"({"style":"moon","color":1,"opacity":80,"text_style":-1})",
		    R"({"style":"moon","color":1,"opacity":80,"text_style":6})", R"({"style":"sun","color":1,"opacity":80,"text_style":"1"})",
		    R"({"style":"sun","color":1,"opacity":80,"text_style":null})",
		    R"({"style":"sun","color":1,"opacity":80,"backdrop_enabled":1})",
		    R"({"style":"sun","color":1,"opacity":80,"backdrop_shape":"crest"})",
		    R"({"style":"sun","color":1,"opacity":80,"text_style":0,"text_color_mode":"classic"})",
		    R"({"style":"sun","color":1,"opacity":80,"text_style":5,"text_color_mode":"custom"})",
		    R"({"style":"sun","color":1,"opacity":80,"text_color":16777216})",
		    R"({"style":"sun","color":1,"opacity":80,"text_shimmer":null})"})
	{
		SCOPED_TRACE(pJson);
		const auto Json = ReadJson(pJson);
		SExTitleAppearance Appearance{EExTitleBadgeStyle::SUN, 0, 0};
		EXPECT_FALSE(ParseExTitleAppearance(Json.get(), Appearance));
		EXPECT_EQ(Appearance, SExTitleAppearance{});
	}
}

TEST(ExTitleBadge, PresenceCarriesAppearanceForMainAndDummy)
{
	const auto Json = ReadJson(R"({"server_time":1000,"presences":[
		{"server_address":"test:8303","player_id":3,"player_name":"Main","title":"自选文字","appearance":{"style":"sun","color":1193046,"opacity":35,"text_style":5},"issued_at":1000,"expires_at":1015},
		{"server_address":"test:8303","player_id":4,"player_name":"Dummy","title":"Legacy","issued_at":1000,"expires_at":1015}
	]})");
	SExTitlePresenceParseResult Result;
	ASSERT_TRUE(ParseExTitlePresencesJson(Json.get(), "test:8303", Result));
	const auto &Presences = Result.m_vPresences;
	ASSERT_EQ(Presences.size(), 2u);
	EXPECT_EQ(Presences[0].m_Appearance, ExLegacyTitleAppearance({EExTitleBadgeStyle::SUN, 0x123456, 35, 5}));
	EXPECT_EQ(Presences[0].m_Title, "自选文字");
	EXPECT_EQ(Presences[1].m_Appearance, SExTitleAppearance{});
	SExTitlePresenceParseResult Other;
	ASSERT_TRUE(ParseExTitlePresencesJson(Json.get(), "other:8303", Other));
	EXPECT_TRUE(Other.m_vPresences.empty());
}

TEST(ExTitleBadge, ExtendedAppearanceRoundTripsAcrossEveryThemeAndMode)
{
	for(size_t Style = 0; Style < EX_TITLE_BADGE_THEMES.size(); ++Style)
	{
		for(size_t Mode = 0; Mode < EX_TITLE_TEXT_COLOR_IDS.size(); ++Mode)
		{
			SExTitleAppearance Original{static_cast<EExTitleBadgeStyle>(Style), 0x123456, 35};
			Original.m_BackdropShape = static_cast<EExTitleBackdropShape>((Style + Mode) % EX_TITLE_BACKDROP_IDS.size());
			Original.m_BackdropEnabled = Style % 2 == 0;
			Original.m_ShowLogo = false;
			Original.m_TextColorMode = static_cast<EExTitleTextColorMode>(Mode);
			Original.m_TextStyle = Original.m_TextColorMode == EExTitleTextColorMode::CLASSIC ? 4 : 0;
			Original.m_TextColor = 0x234567;
			Original.m_TextBrackets = false;
			Original.m_TextShimmer = false;
			CJsonStringWriter Writer;
			WriteExTitleAppearance(Writer, Original, true, true);
			const auto Json = ReadJson(Writer.GetOutputString().c_str());
			bool Extended = false;
			SExTitleAppearance Actual;
			ASSERT_TRUE(ParseExTitleAppearance(Json.get(), Actual, nullptr, &Extended));
			EXPECT_TRUE(Extended);
			EXPECT_EQ(Original, Actual);
		}
	}
}

TEST(ExTitleBadge, LegacySerializationDoesNotClaimExtendedSupport)
{
	auto Original = ExLegacyTitleAppearance({EExTitleBadgeStyle::SUN, 0x123456, 35, 2});
	EXPECT_FALSE(ExTitleNeedsExtendedAppearance(Original));
	CJsonStringWriter Writer;
	WriteExTitleAppearance(Writer, Original, true, false);
	const auto Json = ReadJson(Writer.GetOutputString().c_str());
	bool Extended = true;
	SExTitleAppearance Actual;
	ASSERT_TRUE(ParseExTitleAppearance(Json.get(), Actual, nullptr, &Extended));
	EXPECT_FALSE(Extended);
	EXPECT_EQ(Actual, Original);
	Original.m_BackdropEnabled = true;
	EXPECT_TRUE(ExTitleNeedsExtendedAppearance(Original));
}
