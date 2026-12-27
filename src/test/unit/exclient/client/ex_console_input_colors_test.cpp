#include <game/client/components/exclient/console_syntax_ui.h>

#include <gtest/gtest.h>
#include <test/support/prediction_allocation_failure.h>

#include <string>
#include <vector>

namespace
{
	const auto Palette = ExConsoleAppearance::ResolvePalette(0, 96, {});

	ExConsoleSyntax::SSources BindSources()
	{
		using namespace ExConsoleSyntax;
		SSources Sources;
		Sources.m_FindCommand = [](EDomain, std::string_view Name) -> std::optional<SCommand> {
			if(Name == "bind")
				return SCommand{"bind", "s[key] ?r[command]", "", {}};
			if(Name == "echo")
				return SCommand{"echo", "r[text]", "", {}};
			if(Name == "+fire")
				return SCommand{"+fire", "", "", {}};
			if(Name == "+toggle")
				return SCommand{"+toggle", "s[config] s[first] s[second]", "", {}};
			return std::nullopt;
		};
		Sources.m_FindConfig = [](EDomain, std::string_view Name) {
			return Name == "cl_dummy_hammer" ? SConfig{EConfig::INT, 0, 1} : SConfig{};
		};
		Sources.m_List = [](EDomain, ESource Source, auto &vValues) {
			if(Source == ESource::SETTING)
				vValues.emplace_back("cl_dummy_hammer");
		};
		return Sources;
	}

	ColorRGBA ColorAt(const std::vector<STextColorSplit> &vSplits, size_t Offset)
	{
		const auto It = std::find_if(vSplits.begin(), vSplits.end(), [Byte = static_cast<int>(Offset)](const auto &Split) {
			return Byte >= Split.m_CharIndex && Byte < Split.m_CharIndex + Split.m_Length;
		});
		return It == vSplits.end() ? ColorRGBA() : It->m_Color;
	}
}

TEST(ExConsoleInputColors, CommandAndNumberKeepNormalByteRanges)
{
	std::vector<STextColorSplit> vColors;
	ASSERT_TRUE(ExConsoleSyntaxUi::PrepareInputColors("echo 2", {}, Palette, vColors));
	ASSERT_EQ(vColors.size(), 2u);
	EXPECT_EQ(vColors[0].m_CharIndex, 0);
	EXPECT_EQ(vColors[0].m_Length, 4);
	EXPECT_EQ(vColors[0].m_Color, Palette.m_aColors[ExConsoleAppearance::COMMAND]);
	EXPECT_EQ(vColors[1].m_CharIndex, 5);
	EXPECT_EQ(vColors[1].m_Length, 1);
	EXPECT_EQ(vColors[1].m_Color, Palette.m_aColors[ExConsoleAppearance::NUMBER]);
}

TEST(ExConsoleInputColors, CompositionInsideNumberChangesOnlyPreparedDisplayColors)
{
	std::string Text = "echo 12";
	std::string Composition = "中文";
	std::vector<STextColorSplit> vColors;
	ASSERT_TRUE(ExConsoleSyntaxUi::PrepareInputColors(Text.c_str(), {{6, 6}, Composition}, Palette, vColors));
	ASSERT_EQ(vColors.size(), 2u);
	EXPECT_EQ(vColors[1].m_CharIndex, 5);
	EXPECT_EQ(vColors[1].m_Length, 8);
	EXPECT_EQ(vColors[1].m_Color, Palette.m_aColors[ExConsoleAppearance::PARAMETER]);
	EXPECT_EQ(Text, "echo 12");
	EXPECT_EQ(Composition, "中文");
}

TEST(ExConsoleInputColors, CompositionInsideQuotesKeepsUtf8BytePositions)
{
	std::vector<STextColorSplit> vColors;
	ASSERT_TRUE(ExConsoleSyntaxUi::PrepareInputColors("echo \"\"", {{6, 6}, "中文"}, Palette, vColors));
	ASSERT_EQ(vColors.size(), 2u);
	EXPECT_EQ(vColors[1].m_CharIndex, 5);
	EXPECT_EQ(vColors[1].m_Length, 8);
	EXPECT_EQ(vColors[1].m_Color, Palette.m_aColors[ExConsoleAppearance::STRING]);
}

TEST(ExConsoleInputColors, InvalidCompositionRangeDiscardsOldDecoration)
{
	for(const auto &Range : {ExConsoleSyntax::SRange{std::string::npos, std::string::npos}, ExConsoleSyntax::SRange{6, 8}, ExConsoleSyntax::SRange{6, 5}})
	{
		SCOPED_TRACE(testing::Message() << Range.m_RawStart << ", " << Range.m_RawEnd);
		std::vector<STextColorSplit> vColors{{0, 4, Palette.m_MutedText}};
		EXPECT_FALSE(ExConsoleSyntaxUi::PrepareInputColors("echo 12", {Range, "中文"}, Palette, vColors));
		EXPECT_TRUE(vColors.empty());
	}
}

TEST(ExConsoleInputColors, EmptyInputClearsPreviouslyPreparedColors)
{
	std::vector<STextColorSplit> vColors{{0, 4, Palette.m_MutedText}};
	EXPECT_TRUE(ExConsoleSyntaxUi::PrepareInputColors("", {}, Palette, vColors));
	EXPECT_TRUE(vColors.empty());
}

TEST(ExConsoleInputColors, NestedErrorOverridesStringColorAtUtf8ByteRange)
{
	using namespace ExConsoleSyntax;
	SSources Sources;
	Sources.m_FindCommand = [](EDomain, std::string_view Name) -> std::optional<SCommand> {
		if(Name == "bind")
			return SCommand{"bind", "s[key] ?r[command]", "", {}};
		if(Name == "echo")
			return SCommand{"echo", "r[text]", "", {}};
		return std::nullopt;
	};
	const std::string Text = "echo 中文; bind k \"bind j \\\"badcmd\\\"\"";
	const auto Analysis = Analyze(Text, {}, Sources);
	std::vector<STextColorSplit> vColors;
	ASSERT_TRUE(ExConsoleSyntaxUi::PrepareInputColors(Text.c_str(), {}, Palette, vColors, &Analysis));
	const auto Red = std::find_if(vColors.begin(), vColors.end(), [](const auto &Color) { return Color.m_Color == Palette.m_Error; });
	ASSERT_NE(Red, vColors.end());
	EXPECT_EQ(Red->m_CharIndex, static_cast<int>(Text.find("badcmd")));
	EXPECT_EQ(Red->m_Length, 6);
	ExConsoleText::CRangeCursor Glyphs(Text.c_str());
	const auto Range = Glyphs.Next(Text.c_str() + Red->m_CharIndex, Text.c_str() + Red->m_CharIndex + Red->m_Length);
	EXPECT_EQ(Range.m_StartChar, Red->m_CharIndex - 4);
	EXPECT_EQ(Range.m_EndChar - Range.m_StartChar, 6);
}

TEST(ExConsoleInputColors, CompositionNeverInheritsRedFromTheCommittedError)
{
	using namespace ExConsoleSyntax;
	const std::string Text = "badcmd";
	SAnalysis Analysis;
	Analysis.m_vDiagnostics.push_back({{0, Text.size()}, EIssue::UNKNOWN_COMMAND, Text, {}});
	std::vector<STextColorSplit> vColors;
	ASSERT_TRUE(ExConsoleSyntaxUi::PrepareInputColors(Text.c_str(), {{3, 3}, "中文"}, Palette, vColors, &Analysis));
	ASSERT_EQ(vColors.size(), 3u);
	EXPECT_EQ(vColors[0].m_Color, Palette.m_Error);
	EXPECT_EQ(vColors[0].m_Length, 3);
	EXPECT_NE(vColors[1].m_Color, Palette.m_Error);
	EXPECT_EQ(vColors[1].m_CharIndex, 3);
	EXPECT_EQ(vColors[1].m_Length, 6);
	EXPECT_EQ(vColors[2].m_Color, Palette.m_Error);
	EXPECT_EQ(vColors[2].m_CharIndex, 9);
}

TEST(ExConsoleInputColors, ReplacingSelectedUtf8BytesRetainsOnlyDiagnosticFragmentsOutsideTheComposition)
{
	using namespace ExConsoleSyntax;
	const std::string Text = "bad甲cmd; echo 2";
	const auto Analysis = Analyze(Text, std::nullopt, BindSources());
	ASSERT_EQ(Analysis.m_vDiagnostics.size(), 1u);
	const ExConsoleSyntaxUi::SCompositionEdit Composition{{3, 6}, "中文"};
	std::vector<STextColorSplit> vColors;
	std::string Display;
	ASSERT_TRUE(ExConsoleSyntaxUi::PrepareInputColors(Text.c_str(), Composition, Palette, vColors, &Analysis, &Display));
	EXPECT_EQ(Display, "bad中文cmd; echo 2");
	EXPECT_EQ(ColorAt(vColors, 2), Palette.m_Error);
	EXPECT_NE(ColorAt(vColors, 3), Palette.m_Error);
	EXPECT_NE(ColorAt(vColors, 8), Palette.m_Error);
	EXPECT_EQ(ColorAt(vColors, 9), Palette.m_Error);
	EXPECT_EQ(ColorAt(vColors, Display.find("echo")), Palette.m_aColors[ExConsoleAppearance::COMMAND]);

	const auto vRanges = ExConsoleSyntaxUi::ErrorRanges(Analysis, Composition);
	ASSERT_EQ(vRanges.size(), 2u);
	ExConsoleText::CRangeCursor Glyphs(Display.c_str());
	const auto Prefix = Glyphs.Next(Display.c_str() + vRanges[0].m_RawStart, Display.c_str() + vRanges[0].m_RawEnd);
	const auto Suffix = Glyphs.Next(Display.c_str() + vRanges[1].m_RawStart, Display.c_str() + vRanges[1].m_RawEnd);
	EXPECT_EQ(Prefix.m_StartChar, 0);
	EXPECT_EQ(Prefix.m_EndChar, 3);
	EXPECT_EQ(Suffix.m_StartChar, 5);
	EXPECT_EQ(Suffix.m_EndChar, 8);
}

TEST(ExConsoleInputColors, CandidateOnlyCompositionRemovesSelectedErrorAndRelocatesFollowingColors)
{
	using namespace ExConsoleSyntax;
	const auto Analysis = Analyze("bad; echo 2", std::nullopt, BindSources());
	ASSERT_EQ(Analysis.m_vDiagnostics.size(), 1u);
	const ExConsoleSyntaxUi::SCompositionEdit Composition{{0, 5}, ""};
	std::vector<STextColorSplit> vColors;
	std::string Display;
	ASSERT_TRUE(ExConsoleSyntaxUi::PrepareInputColors("bad; echo 2", Composition, Palette, vColors, &Analysis, &Display));
	EXPECT_EQ(Display, "echo 2");
	EXPECT_TRUE(ExConsoleSyntaxUi::ErrorRanges(Analysis, Composition).empty());
	EXPECT_EQ(ColorAt(vColors, 0), Palette.m_aColors[ExConsoleAppearance::COMMAND]);
	EXPECT_EQ(ColorAt(vColors, 5), Palette.m_aColors[ExConsoleAppearance::NUMBER]);
}

TEST(ExConsoleInputColors, CachedDocumentColorsSkipSelectedBytesAndLeaveTheCompositionUncolored)
{
	const ColorRGBA Command = Palette.m_aColors[ExConsoleAppearance::COMMAND];
	const ColorRGBA Parameter = Palette.m_aColors[ExConsoleAppearance::PARAMETER];
	const std::vector<STextColorSplit> vDocument{{0, 8, Command}, {8, 3, Palette.m_Error}, {11, 3, Parameter}};
	const auto vDisplay = ExConsoleSyntaxUi::RemapColorSplits(vDocument, {{2, 11}, "新"});
	const std::vector<STextColorSplit> vExpected{{0, 2, Command}, {5, 3, Parameter}};
	EXPECT_EQ(vDisplay, vExpected);
}

TEST(ExConsoleInputColors, LayerColorsCoverWhitespaceSeparatorsAndUtf8InsideNestedBinds)
{
	const std::string Text = R"(bind mouse5 "echo 鼠标前侧键开启df;bind mouse1 \"+fire; +toggle cl_dummy_hammer 1 0\"")";
	const auto Analysis = ExConsoleSyntax::Analyze(Text, {}, BindSources());
	ASSERT_TRUE(Analysis.m_vDiagnostics.empty());
	std::vector<STextColorSplit> vColors;
	ASSERT_TRUE(ExConsoleSyntaxUi::PrepareInputColors(Text.c_str(), {}, Palette, vColors, &Analysis));
	EXPECT_EQ(ColorAt(vColors, 0), Palette.m_aColors[ExConsoleAppearance::COMMAND]);
	EXPECT_EQ(ColorAt(vColors, Text.find("mouse5")), Palette.m_aColors[ExConsoleAppearance::PARAMETER]);
	EXPECT_NE(Palette.NestingColor(1), Palette.NestingColor(2));
	const auto Outer = Text.find('"');
	const auto Inner = Text.find("\\\"");
	for(size_t Byte = Outer; Byte < Text.size(); ++Byte)
	{
		SCOPED_TRACE(Byte);
		EXPECT_EQ(ColorAt(vColors, Byte), Palette.NestingColor(Byte < Inner || Byte == Text.size() - 1 ? 1 : 2));
	}
}

TEST(ExConsoleInputColors, ThirdLayerColorsTheEscapedQuotesAndItsPayload)
{
	const std::string Text = R"(bind k "bind j \"bind k \\\"+fire\\\"\"")";
	const auto Analysis = ExConsoleSyntax::Analyze(Text, {}, BindSources());
	ASSERT_TRUE(Analysis.m_vDiagnostics.empty());
	std::vector<STextColorSplit> vColors;
	ASSERT_TRUE(ExConsoleSyntaxUi::PrepareInputColors(Text.c_str(), {}, Palette, vColors, &Analysis));
	const size_t Fire = Text.find("+fire");
	EXPECT_NE(Palette.NestingColor(2), Palette.NestingColor(3));
	for(size_t Byte = Fire - 4; Byte < Fire + 9; ++Byte)
		EXPECT_EQ(ColorAt(vColors, Byte), Palette.NestingColor(3));
	EXPECT_EQ(ColorAt(vColors, Fire + 9), Palette.NestingColor(2));
}

TEST(ExConsoleInputColors, NestedErrorsOverrideOnlyTheirTokensAndProduceSeparateUnderlines)
{
	const std::string Text = R"(bind mouse5 "echo 鼠标前侧键开启df;bind mouse1 \"+fir; +toggle cl_dummy_hamer 1 0\"")";
	const auto Analysis = ExConsoleSyntax::Analyze(Text, {}, BindSources());
	ASSERT_EQ(Analysis.m_vDiagnostics.size(), 2u);
	const auto vRanges = ExConsoleSyntaxUi::ErrorRanges(Analysis);
	ASSERT_EQ(vRanges.size(), 2u);
	const size_t Fire = Text.find("+fir");
	const size_t Config = Text.find("cl_dummy_hamer");
	EXPECT_EQ(vRanges[0].m_RawStart, Fire);
	EXPECT_EQ(vRanges[0].m_RawEnd, Fire + 4);
	EXPECT_EQ(vRanges[1].m_RawStart, Config);
	EXPECT_EQ(vRanges[1].m_RawEnd, Config + 14);
	std::vector<STextColorSplit> vColors;
	ASSERT_TRUE(ExConsoleSyntaxUi::PrepareInputColors(Text.c_str(), {}, Palette, vColors, &Analysis));
	EXPECT_EQ(ColorAt(vColors, Fire), Palette.m_Error);
	EXPECT_EQ(ColorAt(vColors, Config), Palette.m_Error);
	EXPECT_EQ(ColorAt(vColors, Fire + 4), Palette.NestingColor(2));
	EXPECT_EQ(ColorAt(vColors, Config + 14), Palette.NestingColor(2));
	EXPECT_EQ(ColorAt(vColors, Text.find("鼠标")), Palette.NestingColor(1));
	ExConsoleText::CRangeCursor Glyphs(Text.c_str());
	const auto Range = Glyphs.Next(Text.c_str() + Fire, Text.c_str() + Fire + 4);
	EXPECT_EQ(Range.m_StartChar, static_cast<int>(Fire) - 14);
	EXPECT_EQ(Range.m_EndChar - Range.m_StartChar, 4);
}

TEST(ExConsoleInputColors, UnclosedQuotesKeepTheirNestedPayloadColors)
{
	const std::string Text = R"(bind mouse5 "echo 鼠标前侧键开启df;bind mouse1 \"+fire; +toggle cl_du)";
	const auto Analysis = ExConsoleSyntax::Analyze(Text, Text.size(), BindSources());
	ASSERT_EQ(Analysis.m_vDiagnostics.size(), 2u);
	std::vector<STextColorSplit> vColors;
	ASSERT_TRUE(ExConsoleSyntaxUi::PrepareInputColors(Text.c_str(), {}, Palette, vColors, &Analysis));
	const size_t Outer = Text.find('"');
	const size_t Inner = Text.find("\\\"");
	for(size_t Byte = Outer; Byte < Text.size(); ++Byte)
	{
		SCOPED_TRACE(Byte);
		const bool Quote = Byte == Outer || Byte == Inner || Byte == Inner + 1;
		EXPECT_EQ(ColorAt(vColors, Byte), Quote ? Palette.m_Error : Palette.NestingColor(Byte < Inner ? 1 : 2));
	}
}

TEST(ExConsoleInputColors, NestingPaletteSeparatesConflictingCustomColorsAndWraps)
{
	std::array<unsigned, ExConsoleAppearance::COLOR_COUNT> aCustom{};
	aCustom.fill(color_cast<ColorHSLA>(Palette.m_Error).Pack(false));
	const auto Custom = ExConsoleAppearance::ResolvePalette(2, 96, aCustom);
	for(int Depth = 1; Depth <= 5; ++Depth)
	{
		EXPECT_NE(Custom.NestingColor(Depth), Custom.m_Error);
		for(int Earlier = 1; Earlier < Depth; ++Earlier)
			EXPECT_NE(Custom.NestingColor(Depth), Custom.NestingColor(Earlier));
	}
	EXPECT_EQ(Custom.NestingColor(1), Custom.NestingColor(6));
}

TEST(ExConsoleInputColors, PreparationAllocationFailuresDiscardPartialColorsAndAllowRetry)
{
	const std::string Text = "echo " + std::string(100, 'x') + " 3 \"quoted\"; quit 4";
	const std::string Composition(64, 'c');
	bool Completed = false;
	size_t Failures = 0;
	for(size_t BeforeFailure = 0; BeforeFailure < 128; ++BeforeFailure)
	{
		SCOPED_TRACE(BeforeFailure);
		std::vector<STextColorSplit> vColors{{0, 4, Palette.m_MutedText}};
		bool Ready, Triggered;
		{
			CPredictionAllocationFailure Fault(BeforeFailure);
			Ready = ExConsoleSyntaxUi::PrepareInputColors(Text.c_str(), {{5, 5}, Composition}, Palette, vColors);
			Triggered = Fault.Triggered();
		}
		if(!Triggered)
		{
			EXPECT_TRUE(Ready);
			EXPECT_FALSE(vColors.empty());
			Completed = true;
			break;
		}
		++Failures;
		EXPECT_FALSE(Ready);
		EXPECT_TRUE(vColors.empty());
		ASSERT_TRUE(ExConsoleSyntaxUi::PrepareInputColors(Text.c_str(), {{5, 5}, Composition}, Palette, vColors));
		EXPECT_FALSE(vColors.empty());
	}
	EXPECT_TRUE(Completed);
	EXPECT_GT(Failures, 2u);
}
