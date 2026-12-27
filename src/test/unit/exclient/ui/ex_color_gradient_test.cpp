#include <game/client/ExUi/ExColorGradient.h>
#include <game/client/ExUi/ExImeAppearance.h>
#include <game/client/ExUi/cards/ExColorGradientEditor.h>

#include <gtest/gtest.h>

#include <cmath>

namespace
{
	SExColorGradient Gradient(int Type = 0, int Angle = 0, int CenterX = 50, int CenterY = 50, int Range = 100, bool Reverse = false)
	{
		return SExColorGradient::FromConfig("FF0000,00FF00,0000FF", ColorRGBA(1.0f, 1.0f, 1.0f, 0.4f), Type, Angle, CenterX, CenterY, Range, Reverse);
	}
}

TEST(ExColorGradient, EmptyAndMalformedPalettesPreserveTheSingleColor)
{
	for(const char *pColors : {"", "invalid,garbage"})
	{
		const auto Value = SExColorGradient::FromConfig(pColors, ColorRGBA(0.2f, 0.3f, 0.4f, 0.5f), 4, 90, 10, 20, 50, true);
		EXPECT_EQ(Value.m_NumColors, 1);
		const auto Color = Value.Sample(vec2(0.1f, 0.8f));
		EXPECT_FLOAT_EQ(Color.r, 0.2f);
		EXPECT_FLOAT_EQ(Color.g, 0.3f);
		EXPECT_FLOAT_EQ(Color.b, 0.4f);
		EXPECT_FLOAT_EQ(Color.a, 0.5f);
	}
}

TEST(ExColorGradient, LinearDirectionCanRunLeftToRightOrRightToLeft)
{
	const auto Forward = Gradient();
	const auto Backward = Gradient(0, 180);
	EXPECT_FLOAT_EQ(Forward.Position(vec2(0.0f, 0.5f)), 0.0f);
	EXPECT_FLOAT_EQ(Forward.Position(vec2(1.0f, 0.5f)), 1.0f);
	EXPECT_NEAR(Backward.Position(vec2(0.0f, 0.5f)), 1.0f, 0.00001f);
	EXPECT_NEAR(Backward.Position(vec2(1.0f, 0.5f)), 0.0f, 0.00001f);
}

TEST(ExColorGradient, RotationSupportsVerticalAndDiagonalDirections)
{
	const auto Vertical = Gradient(0, 90);
	EXPECT_NEAR(Vertical.Position(vec2(0.5f, 0.0f)), 0.0f, 0.00001f);
	EXPECT_NEAR(Vertical.Position(vec2(0.5f, 1.0f)), 1.0f, 0.00001f);
	const auto Diagonal = Gradient(0, 45);
	EXPECT_NEAR(Diagonal.Position(vec2(0.0f, 0.0f)), 0.0f, 0.00001f);
	EXPECT_NEAR(Diagonal.Position(vec2(1.0f, 1.0f)), 1.0f, 0.00001f);
}

TEST(ExColorGradient, MovingTheCenterAndChangingRangeMovesTheColorTransition)
{
	EXPECT_NEAR(Gradient(0, 0, 25, 50).Position(vec2(0.25f, 0.5f)), 0.5f, 0.00001f);
	EXPECT_FLOAT_EQ(Gradient(0, 0, 50, 50, 50).Position(vec2(0.75f, 0.5f)), 1.0f);
	EXPECT_FLOAT_EQ(Gradient(0, 0, 50, 50, 200).Position(vec2(0.75f, 0.5f)), 0.625f);
}

TEST(ExColorGradient, RadialGradientSpreadsFromAnAdjustableCenter)
{
	const auto Value = Gradient(1, 0, 25, 75);
	EXPECT_FLOAT_EQ(Value.Position(vec2(0.25f, 0.75f)), 0.0f);
	EXPECT_FLOAT_EQ(Value.Position(vec2(0.75f, 0.75f)), 1.0f);
	EXPECT_FLOAT_EQ(Value.Position(vec2(0.25f, 0.25f)), 1.0f);
}

TEST(ExColorGradient, AngularGradientRotatesItsStartingRay)
{
	const auto Value = Gradient(2);
	EXPECT_FLOAT_EQ(Value.Position(vec2(1.0f, 0.5f)), 0.0f);
	EXPECT_NEAR(Value.Position(vec2(0.5f, 1.0f)), 0.25f, 0.00001f);
	EXPECT_NEAR(Value.Position(vec2(0.5f, 0.0f)), 0.75f, 0.00001f);
	EXPECT_NEAR(Gradient(2, 90).Position(vec2(0.5f, 1.0f)), 0.0f, 0.00001f);
}

TEST(ExColorGradient, ReflectedGradientMirrorsBothSidesOfTheCenter)
{
	const auto Value = Gradient(3);
	EXPECT_FLOAT_EQ(Value.Position(vec2(0.5f, 0.5f)), 0.0f);
	EXPECT_FLOAT_EQ(Value.Position(vec2(0.25f, 0.5f)), 0.5f);
	EXPECT_FLOAT_EQ(Value.Position(vec2(0.75f, 0.5f)), 0.5f);
	EXPECT_FLOAT_EQ(Value.Position(vec2(0.0f, 0.5f)), 1.0f);
	EXPECT_NEAR(Gradient(3, 90).Position(vec2(0.5f, 0.0f)), 1.0f, 0.00001f);
}

TEST(ExColorGradient, DiamondGradientHasDiamondShapedEqualColorContours)
{
	const auto Value = Gradient(4);
	EXPECT_FLOAT_EQ(Value.Position(vec2(0.5f, 0.5f)), 0.0f);
	EXPECT_FLOAT_EQ(Value.Position(vec2(0.75f, 0.75f)), 1.0f);
	EXPECT_FLOAT_EQ(Value.Position(vec2(1.0f, 0.5f)), 1.0f);
	EXPECT_NEAR(Gradient(4, 45).Position(vec2(0.75f, 0.75f)), std::sqrt(0.5f), 0.00001f);
}

TEST(ExColorGradient, ReverseSwapsTheBeginningAndEndForAllFiveTypes)
{
	for(int Type = 0; Type <= 4; ++Type)
	{
		SCOPED_TRACE(Type);
		const vec2 Point(0.7f, 0.6f);
		EXPECT_FLOAT_EQ(Gradient(Type).Position(Point) + Gradient(Type, 0, 50, 50, 100, true).Position(Point), 1.0f);
	}
}

TEST(ExColorGradient, SevenStopsKeepTheirOrderAndTheConfiguredOpacity)
{
	const auto Value = SExColorGradient::FromConfig("FF0000,00FF00,0000FF,FFFF00,00FFFF,FF00FF,FFFFFF,000000",
		ColorRGBA(0.0f, 0.0f, 0.0f, 0.4f), 0, 0, 50, 50, 100, false);
	ASSERT_EQ(Value.m_NumColors, 7);
	for(int i = 0; i < 7; ++i)
	{
		SCOPED_TRACE(i);
		const auto Color = Value.Sample(vec2(i / 6.0f, 0.5f));
		EXPECT_NEAR(Color.r, Value.m_aColors[i].r, 0.00001f);
		EXPECT_NEAR(Color.g, Value.m_aColors[i].g, 0.00001f);
		EXPECT_NEAR(Color.b, Value.m_aColors[i].b, 0.00001f);
		EXPECT_FLOAT_EQ(Color.a, 0.4f);
	}
}

TEST(ExColorGradient, InvalidConfigValuesAreClampedToFiniteSamplingParameters)
{
	const auto Value = Gradient(100, -100, -10, 120, 0);
	EXPECT_EQ(Value.m_Type, EExGradientType::DIAMOND);
	EXPECT_FLOAT_EQ(Value.m_Center.x, 0.0f);
	EXPECT_FLOAT_EQ(Value.m_Center.y, 1.0f);
	EXPECT_FLOAT_EQ(Value.m_Range, 0.1f);
	EXPECT_TRUE(std::isfinite(Value.Position(vec2(0.5f, 0.5f))));
}

TEST(ExColorGradient, TextPaintSamplesPhysicalCoordinatesAndPreservesAlpha)
{
	const auto Value = Gradient();
	const SExGradientTextPaint Paint{&Value, vec2(10.0f, 20.0f), vec2(80.0f, 16.0f), 0.5f};
	const auto Left = SExGradientTextPaint::Sample(vec2(10.0f, 28.0f), &Paint);
	const auto Middle = SExGradientTextPaint::Sample(vec2(50.0f, 28.0f), &Paint);
	const auto Right = SExGradientTextPaint::Sample(vec2(90.0f, 28.0f), &Paint);
	EXPECT_NEAR(Left.r, 1.0f, 0.02f);
	EXPECT_NEAR(Middle.g, 1.0f, 0.02f);
	EXPECT_NEAR(Right.b, 1.0f, 0.02f);
	EXPECT_FLOAT_EQ(Middle.a, 0.2f);
}

TEST(ExImeAppearance, ColorRolesKeepIndependentPalettesAndGeometry)
{
	CConfig Config{};
	Config.m_ExImeBgColor = DefaultConfig::ExImeBgColor;
	Config.m_ExImeTextColor = DefaultConfig::ExImeTextColor;
	Config.m_ExImeSelectedTextColor = DefaultConfig::ExImeSelectedTextColor;
	Config.m_ExImeSelectedColor = DefaultConfig::ExImeSelectedColor;
	Config.m_ExImeFontSize = DefaultConfig::ExImeFontSize;
	Config.m_ExImeOpacity = DefaultConfig::ExImeOpacity;
	Config.m_ExImeTextGradientRange = 100;
	Config.m_ExImeTextGradientCenterX = Config.m_ExImeTextGradientCenterY = 50;
	str_copy(Config.m_ExImeBgGradient, "FF0000,0000FF");
	Config.m_ExImeBgGradientType = 1;
	Config.m_ExImeBgGradientCenterX = 25;
	str_copy(Config.m_ExImeTextGradient, "00FF00,FFFFFF");
	Config.m_ExImeTextGradientAngle = 180;
	const auto Appearance = ExImeAppearance(Config);
	EXPECT_EQ(Appearance.m_Background.m_Type, EExGradientType::RADIAL);
	EXPECT_FLOAT_EQ(Appearance.m_Background.m_Center.x, 0.25f);
	EXPECT_EQ(Appearance.m_Text.m_Type, EExGradientType::LINEAR);
	EXPECT_NEAR(Appearance.m_Text.Position(vec2(0.0f, 0.5f)), 1.0f, 0.00001f);
	EXPECT_EQ(Appearance.m_SelectedText.m_NumColors, 1);
	EXPECT_EQ(Appearance.m_Selection.m_NumColors, 1);
}

TEST(ExColorGradient, VerticalTextPaintChangesColorFromTopToBottom)
{
	const auto Value = Gradient(0, 90);
	const SExGradientTextPaint Paint{&Value, vec2(10.0f, 20.0f), vec2(16.0f, 16.0f), 1.0f};
	EXPECT_NEAR(SExGradientTextPaint::Sample(vec2(18.0f, 20.0f), &Paint).r, 1.0f, 0.02f);
	EXPECT_NEAR(SExGradientTextPaint::Sample(vec2(18.0f, 36.0f), &Paint).b, 1.0f, 0.02f);
}

TEST(ExColorGradient, LongHorizontalMessagesDoNotNeedAnEightByEightGridForEveryGlyph)
{
	const auto Value = SExColorGradient::FromConfig("FF0000,00FF00,0000FF,FFFF00,00FFFF,FF00FF,FFFFFF",
		ColorRGBA(1, 1, 1, 1), 0, 0, 50, 50, 100, false);
	const auto LongText = ExGradientTextGrid(Value, vec2(1000, 12), 12);
	EXPECT_EQ(LongText[0], 1);
	EXPECT_EQ(LongText[1], 1);
	const auto SingleGlyph = ExGradientTextGrid(Value, vec2(12, 12), 12);
	EXPECT_EQ(SingleGlyph[0], 8);
	EXPECT_EQ(SingleGlyph[1], 1);
}

TEST(ExColorGradient, TextGridTracksTheDirectionAndKeepsTheMaximumBudgetBounded)
{
	const auto Vertical = ExGradientTextGrid(Gradient(0, 90), vec2(1000, 12), 12);
	EXPECT_EQ(Vertical[0], 1);
	EXPECT_GT(Vertical[1], 1);
	for(int Type = 0; Type < 5; ++Type)
	{
		SCOPED_TRACE(Type);
		const auto Grid = ExGradientTextGrid(Gradient(Type, 45, 50, 50, 10), vec2(0, 0), 200);
		EXPECT_GE(Grid[0], 1);
		EXPECT_GE(Grid[1], 1);
		EXPECT_LE(Grid[0] * Grid[1], 64);
	}
}

TEST(ExGradientPalette, EditingAnImeColorPreservesHueAndOverallOpacity)
{
	unsigned BaseColor = color_cast<ColorHSLA>(ColorRGBA(1.0f, 0.0f, 0.0f, 0.56f)).Pack(true);
	const unsigned OriginalAlpha = BaseColor & 0xff000000u;
	char aPalette[128] = "";
	const SExGradientPaletteBinding Binding{&BaseColor, aPalette, sizeof(aPalette), true};
	unsigned aColors[CMessageGradient::MAX_COLORS];
	ASSERT_EQ(Binding.Load(aColors), 1);
	aColors[0] = color_cast<ColorHSLA>(ColorRGBA(0.0f, 1.0f, 0.66f, 1.0f)).Pack(true);
	Binding.Store(aColors, 1);
	const auto Color = color_cast<ColorRGBA>(ColorHSLA(BaseColor, true));
	EXPECT_NEAR(Color.r, 0.0f, 0.02f);
	EXPECT_NEAR(Color.g, 1.0f, 0.02f);
	EXPECT_NEAR(Color.b, 0.66f, 0.02f);
	EXPECT_EQ(BaseColor & 0xff000000u, OriginalAlpha);
	EXPECT_STREQ(aPalette, "");
	ASSERT_EQ(Binding.Load(aColors), 1);
	EXPECT_EQ(aColors[0], color_cast<ColorHSLA>(Color).WithAlpha(1.0f).Pack(true));
}

TEST(ExGradientPalette, OverallOpacityChangesWithoutChangingColorOrStops)
{
	unsigned BaseColor = color_cast<ColorHSLA>(ColorRGBA(0.0f, 1.0f, 0.66f, 0.56f)).Pack(true);
	const unsigned OriginalColor = BaseColor & 0x00ffffffu;
	char aPalette[128] = "00FFA800,0000FF80";
	const SExGradientPaletteBinding Binding{&BaseColor, aPalette, sizeof(aPalette), true};
	EXPECT_EQ(Binding.Opacity(), 56);
	for(int Opacity : {0, 25, 100, 56})
	{
		SCOPED_TRACE(Opacity);
		Binding.SetOpacity(Opacity);
		EXPECT_EQ(Binding.Opacity(), Opacity);
		EXPECT_EQ(BaseColor & 0x00ffffffu, OriginalColor);
		EXPECT_STREQ(aPalette, "00FFA800,0000FF80");
	}
}

TEST(ExGradientPalette, RemovingTheLastStopKeepsItsTransparencyUntilMadeOpaque)
{
	unsigned BaseColor = color_cast<ColorHSLA>(ColorRGBA(1.0f, 1.0f, 1.0f, 0.5f)).Pack(true);
	char aPalette[128] = "FF000080,0000FF00";
	const SExGradientPaletteBinding Binding{&BaseColor, aPalette, sizeof(aPalette), true};
	unsigned aColors[CMessageGradient::MAX_COLORS];
	ASSERT_EQ(Binding.Load(aColors), 2);
	Binding.Store(aColors, 1);
	ASSERT_EQ(Binding.Load(aColors), 1);
	EXPECT_NEAR(ColorHSLA(aColors[0], true).a, 128.0f / 255.0f, 0.00001f);
	EXPECT_EQ(Binding.Opacity(), 50);
	aColors[0] = ColorHSLA(aColors[0], true).WithAlpha(1.0f).Pack(true);
	Binding.Store(aColors, 1);
	EXPECT_STREQ(aPalette, "");
	EXPECT_EQ(Binding.Opacity(), 50);
}

TEST(ExGradientPalette, AddingCopiesTheLastStopUntilThePaletteIsFull)
{
	unsigned aColors[] = {0x10, 0x20, 0x30, 0x40, 0x50};
	const std::array<unsigned *, 5> apColors = {&aColors[0], &aColors[1], &aColors[2], &aColors[3], &aColors[4]};
	int Count = 2;
	const SExGradientPaletteStops Stops{apColors, Count};

	ASSERT_TRUE(Stops.Add());
	EXPECT_EQ(Count, 3);
	EXPECT_EQ(aColors[2], 0x20u);
	aColors[2] = 0x33;
	ASSERT_TRUE(Stops.Add());
	ASSERT_TRUE(Stops.Add());
	EXPECT_FALSE(Stops.Add());
	EXPECT_EQ(Count, 5);
	EXPECT_EQ(aColors[0], 0x10u);
	EXPECT_EQ(aColors[3], 0x33u);
	EXPECT_EQ(aColors[4], 0x33u);
}

TEST(ExGradientPalette, RemovingStopsRetainsTheFirstEditableColor)
{
	unsigned aColors[] = {0x10, 0x20, 0x30};
	const std::array<unsigned *, 3> apColors = {&aColors[0], &aColors[1], &aColors[2]};
	int Count = 3;
	const SExGradientPaletteStops Stops{apColors, Count};

	ASSERT_TRUE(Stops.Remove());
	EXPECT_EQ(Count, 2);
	EXPECT_EQ(aColors[1], 0x20u);
	ASSERT_TRUE(Stops.Remove());
	EXPECT_FALSE(Stops.Remove());
	EXPECT_EQ(Count, 1);
	EXPECT_EQ(aColors[0], 0x10u);
}

TEST(ExGradientPalette, FiveSwatchesAndBothActionsFitInANarrowRow)
{
	const CUIRect Row{10.0f, 20.0f, 45.0f, 18.0f};
	const auto Layout = ResolveExGradientPaletteRow(Row, 24.0f, 5.0f, 5);

	float Right = Row.x;
	for(int Index = 0; Index < 5; ++Index)
	{
		const CUIRect Swatch = Layout.Swatch(Index);
		EXPECT_GE(Swatch.x, Right);
		EXPECT_GT(Swatch.w, 0.0f);
		EXPECT_FLOAT_EQ(Swatch.w, Swatch.h);
		EXPECT_GE(Swatch.y, Row.y);
		EXPECT_LE(Swatch.y + Swatch.h, Row.y + Row.h);
		Right = Swatch.x + Swatch.w;
	}
	EXPECT_LE(Right, Layout.m_Remove.x);
	EXPECT_GT(Layout.m_Remove.w, 0.0f);
	EXPECT_LE(Layout.m_Remove.x + Layout.m_Remove.w, Layout.m_Add.x);
	EXPECT_GT(Layout.m_Add.w, 0.0f);
	EXPECT_FLOAT_EQ(Layout.m_Add.x + Layout.m_Add.w, Row.x + Row.w);
}

TEST(ExGradientPalette, ChatBaseColorKeepsItsRgbWhenAStopBecomesTransparent)
{
	unsigned BaseColor = color_cast<ColorHSLA>(ColorRGBA(1.0f, 0.0f, 0.0f)).Pack(false);
	char aPalette[128] = "";
	const SExGradientPaletteBinding Binding{&BaseColor, aPalette, sizeof(aPalette), false};
	unsigned aColors[CMessageGradient::MAX_COLORS];
	ASSERT_EQ(Binding.Load(aColors), 1);
	aColors[0] = ColorHSLA(aColors[0], true).WithAlpha(0.0f).Pack(true);
	Binding.Store(aColors, 1);
	const auto Persisted = color_parse<ColorRGBA>(aPalette);
	ASSERT_TRUE(Persisted.has_value());
	EXPECT_NEAR(Persisted->r, 1.0f, 0.02f);
	EXPECT_FLOAT_EQ(Persisted->a, 0.0f);
	const auto Color = color_cast<ColorRGBA>(ColorHSLA(BaseColor));
	EXPECT_NEAR(Color.r, 1.0f, 0.02f);
	EXPECT_NEAR(Color.g, 0.0f, 0.02f);
	ASSERT_EQ(Binding.Load(aColors), 1);
	EXPECT_FLOAT_EQ(ColorHSLA(aColors[0], true).a, 0.0f);
}

TEST(ExGradientPalette, InlinePreviewsAlignAcrossShorterPalettes)
{
	const CUIRect Row{10.0f, 20.0f, 480.0f, 20.0f};
	const auto ThreeColors = ResolveExGradientPaletteRow(Row, 20.0f, 8.0f, 3);
	const auto FiveColors = ResolveExGradientPaletteRow(Row, 20.0f, 8.0f, 5);
	ASSERT_GT(ThreeColors.m_Preview.w, 0.0f);
	EXPECT_FLOAT_EQ(ThreeColors.m_Preview.x, FiveColors.m_Preview.x);
	EXPECT_FLOAT_EQ(ThreeColors.m_Preview.w, FiveColors.m_Preview.w);
	EXPECT_FLOAT_EQ(FiveColors.m_Preview.y, FiveColors.Swatch(4).y);
	EXPECT_FLOAT_EQ(FiveColors.m_Preview.h, FiveColors.Swatch(4).h);
}

TEST(ExGradientPalette, AnInlinePreviewFitsBetweenAllSevenSwatchesAndTheActions)
{
	const CUIRect Row{10.0f, 20.0f, 360.0f, 20.0f};
	const auto Layout = ResolveExGradientPaletteRow(Row, 20.0f, 8.0f, CMessageGradient::MAX_COLORS);
	const CUIRect LastSwatch = Layout.Swatch(CMessageGradient::MAX_COLORS - 1);
	ASSERT_GT(Layout.m_Preview.w, 0.0f);
	EXPECT_GT(Layout.m_Preview.x, LastSwatch.x + LastSwatch.w);
	EXPECT_LT(Layout.m_Preview.x + Layout.m_Preview.w, Layout.m_Remove.x);
}

TEST(ExGradientPalette, AnInlinePreviewYieldsWhenTheSwatchesFillTheRow)
{
	const CUIRect Row{10.0f, 20.0f, 64.0f, 20.0f};
	const auto Layout = ResolveExGradientPaletteRow(Row, 20.0f, 8.0f, CMessageGradient::MAX_COLORS);
	const CUIRect LastSwatch = Layout.Swatch(CMessageGradient::MAX_COLORS - 1);
	EXPECT_FLOAT_EQ(Layout.m_Preview.w, 0.0f);
	EXPECT_LT(LastSwatch.x + LastSwatch.w, Layout.m_Remove.x);
	EXPECT_GT(Layout.m_Add.w, 0.0f);
}

TEST(ExColorGradient, TransparentStopsSurvivePackingAndReloading)
{
	unsigned aColors[CMessageGradient::MAX_COLORS];
	ASSERT_EQ(CMessageGradient::Unpack("FF000000,00FF0080,0000FF", aColors, CMessageGradient::MAX_COLORS), 3);
	EXPECT_FLOAT_EQ(ColorHSLA(aColors[0], true).a, 0.0f);
	EXPECT_FLOAT_EQ(ColorHSLA(aColors[1], true).a, 128.0f / 255.0f);
	EXPECT_FLOAT_EQ(ColorHSLA(aColors[2], true).a, 1.0f);
	char aPalette[128];
	CMessageGradient::Pack(aColors, 3, aPalette, sizeof(aPalette));
	unsigned aReloaded[CMessageGradient::MAX_COLORS];
	ASSERT_EQ(CMessageGradient::Unpack(aPalette, aReloaded, CMessageGradient::MAX_COLORS), 3);
	for(int i = 0; i < 3; ++i)
		EXPECT_EQ(aColors[i], aReloaded[i]);
}

TEST(ExColorGradient, MixedLegacyAndAlphaColorsSkipMalformedStops)
{
	const auto Value = SExColorGradient::FromConfig("invalid;#F008 $00FF00;0000FF40 garbage",
		ColorRGBA(1.0f, 1.0f, 1.0f, 0.5f), 0, 0, 50, 50, 100, false);
	ASSERT_EQ(Value.m_NumColors, 3);
	EXPECT_NEAR(Value.m_aColors[0].r, 1.0f, 0.02f);
	EXPECT_FLOAT_EQ(Value.m_aColors[0].a, (136.0f / 255.0f) * 0.5f);
	EXPECT_NEAR(Value.m_aColors[1].g, 1.0f, 0.02f);
	EXPECT_FLOAT_EQ(Value.m_aColors[1].a, 0.5f);
	EXPECT_NEAR(Value.m_aColors[2].b, 1.0f, 0.02f);
	EXPECT_FLOAT_EQ(Value.m_aColors[2].a, (64.0f / 255.0f) * 0.5f);
}

TEST(ExColorGradient, StopOpacityInterpolatesAndMultipliesWithOverallOpacityAndFade)
{
	const auto Value = SExColorGradient::FromConfig("FF000000,0000FFFF", ColorRGBA(1, 1, 1, 0.6f), 0, 0, 50, 50, 100, false);
	EXPECT_FLOAT_EQ(Value.Sample(vec2(0.0f, 0.5f)).a, 0.0f);
	EXPECT_FLOAT_EQ(Value.Sample(vec2(0.5f, 0.5f)).a, 0.3f);
	EXPECT_FLOAT_EQ(Value.Sample(vec2(1.0f, 0.5f)).a, 0.6f);
	const SExGradientTextPaint Paint{&Value, vec2(10, 20), vec2(100, 20), 0.5f};
	EXPECT_FLOAT_EQ(SExGradientTextPaint::Sample(vec2(60, 30), &Paint).a, 0.15f);
}

TEST(ExImeAppearance, AllFourRolesMultiplyStopsByTheirOwnOverallOpacity)
{
	CConfig Config{};
	Config.m_ExImeOpacity = 60;
	Config.m_ExImeTextColor = color_cast<ColorHSLA>(ColorRGBA(1, 1, 1, 0.5f)).Pack(true);
	Config.m_ExImeSelectedTextColor = color_cast<ColorHSLA>(ColorRGBA(1, 1, 1, 0.75f)).Pack(true);
	Config.m_ExImeSelectedColor = color_cast<ColorHSLA>(ColorRGBA(1, 1, 1, 0.25f)).Pack(true);
	for(char *pPalette : {Config.m_ExImeBgGradient, Config.m_ExImeTextGradient,
		    Config.m_ExImeSelectedTextGradient, Config.m_ExImeSelectedGradient})
		str_copy(pPalette, "FF000000,0000FF80", sizeof(Config.m_ExImeBgGradient));
	const auto Appearance = ExImeAppearance(Config);
	const std::array<const SExColorGradient *, 4> apGradients = {&Appearance.m_Background, &Appearance.m_Text,
		&Appearance.m_SelectedText, &Appearance.m_Selection};
	const std::array<float, 4> aOpacity = {0.6f, 128.0f / 255.0f, 191.0f / 255.0f, 64.0f / 255.0f};
	for(int i = 0; i < 4; ++i)
	{
		SCOPED_TRACE(i);
		EXPECT_FLOAT_EQ(apGradients[i]->m_aColors[0].a, 0.0f);
		EXPECT_FLOAT_EQ(apGradients[i]->m_aColors[1].a, aOpacity[i] * (128.0f / 255.0f));
	}
	EXPECT_FLOAT_EQ(Appearance.m_BackgroundOpacity, 0.6f);
}

TEST(ExColorGradient, TransparencyChecksAllStopsInsteadOfOnlyTheFirst)
{
	const auto Value = SExColorGradient::FromConfig("FF0000,0000FF00", ColorRGBA(1, 1, 1, 1), 0, 0, 50, 50, 100, false);
	EXPECT_FLOAT_EQ(Value.m_aColors[0].a, 1.0f);
	EXPECT_TRUE(Value.HasTransparency());
	EXPECT_FALSE(SExColorGradient::FromConfig("FF0000,0000FF", ColorRGBA(1, 1, 1, 1), 0, 0, 50, 50, 100, false).HasTransparency());
}

TEST(ExGradientPalette, AddingStopsCopiesOpacityWithoutChangingTheOverallOpacity)
{
	unsigned BaseColor = color_cast<ColorHSLA>(ColorRGBA(0, 1, 0, 0.5f)).Pack(true);
	char aPalette[128] = "00FF0040";
	const SExGradientPaletteBinding Binding{&BaseColor, aPalette, sizeof(aPalette), true};
	unsigned aColors[CMessageGradient::MAX_COLORS];
	ASSERT_EQ(Binding.Load(aColors), 1);
	for(int Count = 2; Count <= CMessageGradient::MAX_COLORS; ++Count)
	{
		SCOPED_TRACE(Count);
		aColors[Count - 1] = aColors[Count - 2];
		Binding.Store(aColors, Count);
		ASSERT_EQ(Binding.Load(aColors), Count);
		EXPECT_FLOAT_EQ(ColorHSLA(aColors[Count - 1], true).a, 64.0f / 255.0f);
		EXPECT_EQ(Binding.Opacity(), 50);
	}
}

TEST(ExGradientPalette, ResetSlotAndSwatchesStayInsideTheSingleRow)
{
	const CUIRect Row{10.0f, 20.0f, 420.0f, 28.0f};
	for(int Count = 1; Count <= CMessageGradient::MAX_COLORS; ++Count)
	{
		SCOPED_TRACE(Count);
		const auto Layout = ResolveExGradientPaletteRow(Row, 28.0f, 6.0f, Count, true);
		ASSERT_GT(Layout.m_SwatchSide, 0.0f);
		ASSERT_GT(Layout.m_Reset.w, 0.0f);
		EXPECT_GE(Layout.m_Reset.x, Layout.m_Add.x + Layout.m_Add.w);
		EXPECT_GE(Layout.m_Reset.x, Layout.m_Remove.x + Layout.m_Remove.w);
		EXPECT_LE(Layout.m_Reset.x + Layout.m_Reset.w, Row.x + Row.w + 0.001f);
		EXPECT_GE(Layout.m_Add.x, Layout.m_Remove.x + Layout.m_Remove.w);
		EXPECT_GE(Layout.m_Remove.x, Layout.m_Swatches.x + Layout.m_Swatches.w - 0.001f);
		float PreviousRight = Layout.m_Swatches.x;
		for(int Index = 0; Index < Count; ++Index)
		{
			const CUIRect Swatch = Layout.Swatch(Index);
			EXPECT_GE(Swatch.x, PreviousRight);
			EXPECT_GE(Swatch.x, Layout.m_Swatches.x);
			EXPECT_LE(Swatch.x + Swatch.w, Layout.m_Swatches.x + Layout.m_Swatches.w + 0.001f);
			PreviousRight = Swatch.x + Swatch.w;
		}
	}
}

TEST(ExColorGradient, CharacterSplitsKeepStopOpacityAndTheExistingTextOffset)
{
	CTextCursor Cursor;
	Cursor.m_CharCount = 5;
	CMessageGradient::AddTextSplits(Cursor, "a你b", "FF000000,0000FF80", ColorRGBA(1, 1, 1, 0.5f));
	ASSERT_EQ(Cursor.m_vColorSplits.size(), 3u);
	EXPECT_EQ(Cursor.m_vColorSplits[0].m_CharIndex, 5);
	EXPECT_EQ(Cursor.m_vColorSplits[1].m_CharIndex, 6);
	EXPECT_EQ(Cursor.m_vColorSplits[1].m_Length, 3);
	EXPECT_EQ(Cursor.m_vColorSplits[2].m_CharIndex, 9);
	EXPECT_FLOAT_EQ(Cursor.m_vColorSplits[0].m_Color.a, 0.0f);
	EXPECT_FLOAT_EQ(Cursor.m_vColorSplits[1].m_Color.a, (128.0f / 255.0f) * 0.25f);
	EXPECT_FLOAT_EQ(Cursor.m_vColorSplits[2].m_Color.a, (128.0f / 255.0f) * 0.5f);
	EXPECT_EQ(Cursor.m_CharCount, 5);
}
