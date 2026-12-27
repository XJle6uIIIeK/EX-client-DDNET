#include <game/client/components/exclient/chat_gradient.h>

#include <gtest/gtest.h>

#include <array>

TEST(ExChatGradient, EveryMessageCategoryReadsItsOwnPaletteAndGeometry)
{
	CConfig Config{};
	const std::array<char *, 6> apPalettes = {Config.m_ClMessageSystemGradient, Config.m_ClMessageClientGradient,
		Config.m_ClMessageHighlightGradient, Config.m_ClMessageTeamGradient, Config.m_ClMessageFriendGradient, Config.m_ClMessageGradient};
	const std::array<SExGradientGeometryBinding, 6> aSettings = {{
		{&Config.m_ExChatSystemGradientType, &Config.m_ExChatSystemGradientAngle, &Config.m_ExChatSystemGradientCenterX, &Config.m_ExChatSystemGradientCenterY, &Config.m_ExChatSystemGradientRange, &Config.m_ExChatSystemGradientReverse},
		{&Config.m_ExChatClientGradientType, &Config.m_ExChatClientGradientAngle, &Config.m_ExChatClientGradientCenterX, &Config.m_ExChatClientGradientCenterY, &Config.m_ExChatClientGradientRange, &Config.m_ExChatClientGradientReverse},
		{&Config.m_ExChatHighlightGradientType, &Config.m_ExChatHighlightGradientAngle, &Config.m_ExChatHighlightGradientCenterX, &Config.m_ExChatHighlightGradientCenterY, &Config.m_ExChatHighlightGradientRange, &Config.m_ExChatHighlightGradientReverse},
		{&Config.m_ExChatTeamGradientType, &Config.m_ExChatTeamGradientAngle, &Config.m_ExChatTeamGradientCenterX, &Config.m_ExChatTeamGradientCenterY, &Config.m_ExChatTeamGradientRange, &Config.m_ExChatTeamGradientReverse},
		{&Config.m_ExChatFriendGradientType, &Config.m_ExChatFriendGradientAngle, &Config.m_ExChatFriendGradientCenterX, &Config.m_ExChatFriendGradientCenterY, &Config.m_ExChatFriendGradientRange, &Config.m_ExChatFriendGradientReverse},
		{&Config.m_ExChatNormalGradientType, &Config.m_ExChatNormalGradientAngle, &Config.m_ExChatNormalGradientCenterX, &Config.m_ExChatNormalGradientCenterY, &Config.m_ExChatNormalGradientRange, &Config.m_ExChatNormalGradientReverse},
	}};
	const std::array<const char *, 6> apColors = {"FF0000,FFFFFF", "00FF00,FFFFFF", "0000FF,FFFFFF",
		"FFFF00,FFFFFF", "00FFFF,FFFFFF", "FF00FF,FFFFFF"};
	const std::array<ColorRGBA, 6> aFirstColors = {ColorRGBA(1, 0, 0), ColorRGBA(0, 1, 0), ColorRGBA(0, 0, 1),
		ColorRGBA(1, 1, 0), ColorRGBA(0, 1, 1), ColorRGBA(1, 0, 1)};
	for(int i = 0; i < 6; ++i)
	{
		ExChatGradientBinding(Config, static_cast<EExChatGradientRole>(i)).Reset();
		str_copy(apPalettes[i], apColors[i], sizeof(Config.m_ClMessageGradient));
		*aSettings[i].m_pType = i % 5;
		*aSettings[i].m_pAngle = 90;
		*aSettings[i].m_pCenterX = 30 + i * 10;
		*aSettings[i].m_pCenterY = 75 - i * 5;
		*aSettings[i].m_pRange = 125 + i * 5;
		*aSettings[i].m_pReverse = i % 2;
	}
	for(int i = 0; i < 6; ++i)
	{
		SCOPED_TRACE(i);
		const auto Value = ExChatGradientStyle(Config, static_cast<EExChatGradientRole>(i), ColorRGBA(1, 1, 1, 0.5f));
		EXPECT_EQ(Value.m_Type, static_cast<EExGradientType>(i % 5));
		EXPECT_FLOAT_EQ(Value.m_Direction.x, 0.0f);
		EXPECT_FLOAT_EQ(Value.m_Direction.y, 1.0f);
		EXPECT_FLOAT_EQ(Value.m_Center.x, (30 + i * 10) / 100.0f);
		EXPECT_FLOAT_EQ(Value.m_Center.y, (75 - i * 5) / 100.0f);
		EXPECT_FLOAT_EQ(Value.m_Range, (125 + i * 5) / 100.0f);
		EXPECT_EQ(Value.m_Reverse, i % 2 != 0);
		EXPECT_EQ(Value.m_NumColors, 2);
		EXPECT_NEAR(Value.m_aColors[0].r, aFirstColors[i].r, 0.02f);
		EXPECT_NEAR(Value.m_aColors[0].g, aFirstColors[i].g, 0.02f);
		EXPECT_NEAR(Value.m_aColors[0].b, aFirstColors[i].b, 0.02f);
		EXPECT_FLOAT_EQ(Value.m_aColors[0].a, 0.5f);
	}
}

TEST(ExChatGradient, ResettingOneCategoryLeavesTheOtherCategoriesAlone)
{
	CConfig Config{};
	Config.m_ExChatSystemGradientType = 2;
	Config.m_ExChatSystemGradientRange = 175;
	const auto Normal = ExChatGradientBinding(Config, EExChatGradientRole::NORMAL);
	*Normal.m_pType = 4;
	*Normal.m_pAngle = 90;
	*Normal.m_pCenterX = 25;
	*Normal.m_pCenterY = 75;
	*Normal.m_pRange = 10;
	*Normal.m_pReverse = 1;
	Normal.Reset();
	EXPECT_EQ(Config.m_ExChatNormalGradientType, 0);
	EXPECT_EQ(Config.m_ExChatNormalGradientAngle, 0);
	EXPECT_EQ(Config.m_ExChatNormalGradientCenterX, 50);
	EXPECT_EQ(Config.m_ExChatNormalGradientCenterY, 50);
	EXPECT_EQ(Config.m_ExChatNormalGradientRange, 100);
	EXPECT_EQ(Config.m_ExChatNormalGradientReverse, 0);
	EXPECT_EQ(Config.m_ExChatSystemGradientType, 2);
	EXPECT_EQ(Config.m_ExChatSystemGradientRange, 175);
}

TEST(ExChatGradient, AnEmptyPalettePreservesTheConfiguredSingleColor)
{
	CConfig Config{};
	ExChatGradientBinding(Config, EExChatGradientRole::NORMAL).Reset();
	const auto Value = ExChatGradientStyle(Config, EExChatGradientRole::NORMAL, ColorRGBA(0.2f, 0.3f, 0.4f, 0.5f));
	EXPECT_EQ(Value.m_NumColors, 1);
	EXPECT_FLOAT_EQ(Value.Sample(vec2(0.5f, 0.5f)).r, 0.2f);
	EXPECT_FLOAT_EQ(Value.Sample(vec2(0.5f, 0.5f)).a, 0.5f);
}

TEST(ExChatGradient, AShortMessageStartsItsGradientAfterTheNamePrefix)
{
	CTextCursor Start;
	Start.SetPosition(vec2(10, 100));
	Start.m_X = 40;
	CTextCursor Measured = Start;
	Measured.m_X = 110;
	Measured.m_HasVisualBoundingBox = true;
	Measured.m_VisualTop = 102;
	Measured.m_VisualBottom = 112;
	const CUIRect Bounds = ExChatGradientBounds(Start, Measured);
	EXPECT_FLOAT_EQ(Bounds.x, 40);
	EXPECT_FLOAT_EQ(Bounds.y, 102);
	EXPECT_FLOAT_EQ(Bounds.w, 70);
	EXPECT_FLOAT_EQ(Bounds.h, 10);
}

TEST(ExChatGradient, AWrappedMessageUsesOneGradientAcrossTheWholeTextBlock)
{
	CTextCursor Start;
	Start.SetPosition(vec2(10, 100));
	Start.m_X = 40;
	CTextCursor Measured = Start;
	Measured.m_LineCount = 3;
	Measured.m_LongestLineWidth = 100;
	Measured.m_HasVisualBoundingBox = true;
	Measured.m_VisualTop = 102;
	Measured.m_VisualBottom = 134;
	const CUIRect Bounds = ExChatGradientBounds(Start, Measured);
	EXPECT_FLOAT_EQ(Bounds.x, 10);
	EXPECT_FLOAT_EQ(Bounds.y, 102);
	EXPECT_FLOAT_EQ(Bounds.w, 100);
	EXPECT_FLOAT_EQ(Bounds.h, 32);
}

TEST(ExChatGradient, DegenerateTextBoundsRemainUsableForSampling)
{
	CTextCursor Start;
	Start.SetPosition(vec2(10, 20));
	const CUIRect Bounds = ExChatGradientBounds(Start, Start);
	EXPECT_FLOAT_EQ(Bounds.x, 10);
	EXPECT_FLOAT_EQ(Bounds.y, 20);
	EXPECT_GT(Bounds.w, 0);
	EXPECT_GT(Bounds.h, 0);
}

TEST(ExChatGradient, EveryMessageCategoryPreservesItsStopOpacity)
{
	CConfig Config{};
	const std::array<char *, 6> apPalettes = {Config.m_ClMessageSystemGradient, Config.m_ClMessageClientGradient,
		Config.m_ClMessageHighlightGradient, Config.m_ClMessageTeamGradient, Config.m_ClMessageFriendGradient, Config.m_ClMessageGradient};
	for(int i = 0; i < 6; ++i)
	{
		SCOPED_TRACE(i);
		const auto Role = static_cast<EExChatGradientRole>(i);
		ExChatGradientBinding(Config, Role).Reset();
		str_copy(apPalettes[i], "FF000040,0000FFC0", sizeof(Config.m_ClMessageGradient));
		const auto Value = ExChatGradientStyle(Config, Role, ColorRGBA(1, 1, 1, 0.5f));
		EXPECT_FLOAT_EQ(Value.Sample(vec2(0, 0.5f)).a, (64.0f / 255.0f) * 0.5f);
		EXPECT_FLOAT_EQ(Value.Sample(vec2(1, 0.5f)).a, (192.0f / 255.0f) * 0.5f);
	}
}

TEST(ExChatGradient, ARemainingTransparentStopSamplesWithoutMeasuringText)
{
	CConfig Config{};
	ExChatGradientBinding(Config, EExChatGradientRole::NORMAL).Reset();
	str_copy(Config.m_ClMessageGradient, "FF000080");
	const auto Value = ExChatGradientStyle(Config, EExChatGradientRole::NORMAL, ColorRGBA(1, 1, 1, 0.5f));
	CTextCursor Cursor;
	Cursor.m_Flags = TEXTFLAG_RENDER;
	const auto PreviousSampler = +[](vec2, const void *) { return ColorRGBA(0, 1, 0, 1); };
	int PreviousContext = 0;
	Cursor.m_pfnColorSampler = PreviousSampler;
	Cursor.m_pColorSamplerContext = &PreviousContext;
	Cursor.m_ColorSamplerColumns = 3;
	Cursor.m_ColorSamplerRows = 4;
	{
		const CExChatGradientPaint Paint(nullptr, Cursor, "text", &Value);
		ASSERT_NE(Cursor.m_pfnColorSampler, nullptr);
		ASSERT_NE(Cursor.m_pfnColorSampler, PreviousSampler);
		EXPECT_EQ(Cursor.m_ColorSamplerColumns, 1);
		EXPECT_EQ(Cursor.m_ColorSamplerRows, 1);
		for(vec2 Point : {vec2(0, 0), vec2(500, 100)})
		{
			const auto Color = Cursor.m_pfnColorSampler(Point, Cursor.m_pColorSamplerContext);
			EXPECT_NEAR(Color.r, 1.0f, 0.02f);
			EXPECT_FLOAT_EQ(Color.a, (128.0f / 255.0f) * 0.5f);
		}
	}
	EXPECT_EQ(Cursor.m_pfnColorSampler, PreviousSampler);
	EXPECT_EQ(Cursor.m_pColorSamplerContext, &PreviousContext);
	EXPECT_EQ(Cursor.m_ColorSamplerColumns, 3);
	EXPECT_EQ(Cursor.m_ColorSamplerRows, 4);
}

TEST(ExChatGradient, EmptyAndInvalidPalettesKeepTheExistingTextSampler)
{
	for(const char *pPalette : {"", "invalid"})
	{
		SCOPED_TRACE(pPalette);
		CConfig Config{};
		str_copy(Config.m_ClMessageGradient, pPalette);
		const auto Value = ExChatGradientStyle(Config, EExChatGradientRole::NORMAL, ColorRGBA(1, 1, 1, 0.5f));
		CTextCursor Cursor;
		Cursor.m_Flags = TEXTFLAG_RENDER;
		const CExChatGradientPaint Paint(nullptr, Cursor, "text", &Value);
		EXPECT_EQ(Cursor.m_pfnColorSampler, nullptr);
		EXPECT_EQ(Cursor.m_pColorSamplerContext, nullptr);
	}
}

TEST(ExChatGradient, NestedSingleStopPaintRestoresTheOuterOpacity)
{
	const auto Outer = SExColorGradient::FromConfig("FF000080", ColorRGBA(1, 1, 1, 1), 0, 0, 50, 50, 100, false);
	const auto Inner = SExColorGradient::FromConfig("0000FF00", ColorRGBA(1, 1, 1, 1), 0, 0, 50, 50, 100, false);
	CTextCursor Cursor;
	Cursor.m_Flags = TEXTFLAG_RENDER;
	{
		const CExChatGradientPaint OuterPaint(nullptr, Cursor, "outer", &Outer);
		ASSERT_NE(Cursor.m_pfnColorSampler, nullptr);
		const void *pOuterContext = Cursor.m_pColorSamplerContext;
		{
			const CExChatGradientPaint InnerPaint(nullptr, Cursor, "inner", &Inner);
			ASSERT_NE(Cursor.m_pfnColorSampler, nullptr);
			EXPECT_FLOAT_EQ(Cursor.m_pfnColorSampler(vec2(0, 0), Cursor.m_pColorSamplerContext).a, 0.0f);
		}
		EXPECT_EQ(Cursor.m_pColorSamplerContext, pOuterContext);
		EXPECT_FLOAT_EQ(Cursor.m_pfnColorSampler(vec2(0, 0), Cursor.m_pColorSamplerContext).a, 128.0f / 255.0f);
	}
	EXPECT_EQ(Cursor.m_pfnColorSampler, nullptr);
	EXPECT_EQ(Cursor.m_pColorSamplerContext, nullptr);
}
