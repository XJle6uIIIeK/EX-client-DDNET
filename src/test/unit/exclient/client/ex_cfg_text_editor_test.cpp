// CFG 文本编辑器纯逻辑：分行、bind 收集、校验与键名前缀解析。
#include <engine/keys.h>

#include <game/client/components/exclient/cfg_text_editor.h>
#include <game/client/components/exclient/console_syntax_ui.h>

#include <gtest/gtest.h>

#include <string>
#include <vector>

using namespace ex_cfg_editor;

namespace
{
	// 只认 A / H / Space 三个名字，其余视为未知；前缀解析不依赖真实输入层。
	int FakeFindKey(const std::string_view Name)
	{
		if(Name == "a")
			return 1;
		if(Name == "h")
			return 2;
		if(Name == "space")
			return 3;
		return 0;
	}
} // namespace

TEST(ExCfgTextEditor, SplitsBlankCommentBindAndOtherLines)
{
	const std::vector<SLine> vLines = SplitLines(
		"\n"
		"# a comment\n"
		"bind a \"say hi\"\n"
		"unbind h\n"
		"echo not-a-bind\n");
	// 结尾换行之后还有一行空行：光标可以停在那里，行号也要显示它。
	ASSERT_EQ(vLines.size(), 6u);
	EXPECT_EQ(vLines[0].m_Kind, ELineKind::BLANK);
	EXPECT_EQ(vLines[1].m_Kind, ELineKind::COMMENT);
	EXPECT_EQ(vLines[2].m_Kind, ELineKind::BIND);
	EXPECT_EQ(vLines[2].m_KeyName, "a");
	EXPECT_EQ(vLines[2].m_Command, "say hi");
	EXPECT_EQ(vLines[3].m_Kind, ELineKind::UNBIND);
	EXPECT_EQ(vLines[3].m_KeyName, "h");
	EXPECT_EQ(vLines[4].m_Kind, ELineKind::OTHER);
	EXPECT_EQ(vLines[5].m_Kind, ELineKind::BLANK);
}

TEST(ExCfgTextEditor, KeepsSemicolonsInsideQuotesAndSplitsOutsideOnRequest)
{
	const std::vector<SLine> vLines = SplitLines("bind h \"toggle cl_dummy 0 1; echo done\"\n");
	ASSERT_EQ(vLines.size(), 2u);
	EXPECT_EQ(vLines[0].m_Command, "toggle cl_dummy 0 1; echo done");
	EXPECT_EQ(vLines[1].m_Kind, ELineKind::BLANK);
}

TEST(ExCfgTextEditor, UnterminatedQuoteIsReportedNotParsed)
{
	const std::vector<SBindRequest> vRequests = CollectBindRequests("bind a \"say hi\n");
	EXPECT_TRUE(vRequests.empty());
	std::vector<SIssueEntry> vIssues;
	CollectBindRequests("bind a \"say hi\n", &vIssues);
	ASSERT_EQ(vIssues.size(), 1u);
	EXPECT_EQ(vIssues.front().m_Issue, EIssue::UNTERMINATED_QUOTE);
	EXPECT_EQ(vIssues.front().m_Line, 1u);
}

TEST(ExCfgTextEditor, UnbindProducesAnEmptyCommandRequest)
{
	const std::vector<SBindRequest> vRequests = CollectBindRequests("unbind h\n");
	ASSERT_EQ(vRequests.size(), 1u);
	EXPECT_EQ(vRequests.front().m_KeyName, "h");
	EXPECT_TRUE(vRequests.front().m_Command.empty());
}

TEST(ExCfgTextEditor, ValidationFlagsLongLinesAndMissingKeys)
{
	std::string Text = "bind \n";
	Text += "echo " + std::string(MAX_LINE_BYTES, 'x') + "\n";
	const std::vector<SIssueEntry> vIssues = Validate(Text);
	ASSERT_GE(vIssues.size(), 2u);
	EXPECT_EQ(vIssues[0].m_Line, 1u);
	EXPECT_EQ(vIssues[0].m_Issue, EIssue::MISSING_KEY);
	EXPECT_EQ(vIssues[1].m_Line, 2u);
	EXPECT_EQ(vIssues[1].m_Issue, EIssue::LINE_TOO_LONG);
}

TEST(ExCfgTextEditor, ValidationFlagsUnknownKeysOnlyWhenLookupProvided)
{
	const std::string Text = "bind nope \"say hi\"\n";
	EXPECT_TRUE(Validate(Text).empty());
	const std::vector<SIssueEntry> vIssues = Validate(Text, [](const std::string_view Name) { return Name == "a"; });
	ASSERT_EQ(vIssues.size(), 1u);
	EXPECT_EQ(vIssues.front().m_Issue, EIssue::UNKNOWN_KEY);
}

TEST(ExCfgTextEditor, ValidationFlagsNestedBindsBeyondTheLimit)
{
	std::string Command = "echo leaf";
	for(int Depth = 0; Depth < 8; ++Depth)
	{
		Command = BuildDocument("h", Command);
		Command.pop_back();
	}
	const std::vector<SIssueEntry> vIssues = Validate(Command);
	ASSERT_FALSE(vIssues.empty());
	EXPECT_EQ(vIssues.front().m_Issue, EIssue::TOO_MANY_NESTING);
}

TEST(ExCfgTextEditor, CountLinesMatchesTheGutterRowCount)
{
	// 与 SplitLines 同口径：行号槽画几行，状态栏就报几行。
	EXPECT_EQ(CountLines(""), 1u);
	EXPECT_EQ(CountLines("echo a"), 1u);
	EXPECT_EQ(CountLines("echo a\n"), 2u);
	EXPECT_EQ(CountLines("echo a\necho b"), 2u);
	EXPECT_EQ(CountLines("\n\n"), 3u);
	EXPECT_EQ(CountLines("a\nb\n"), 3u);
}

TEST(ExCfgTextEditor, CaretLineColumnTracksNewlines)
{
	size_t Line = 0;
	size_t Column = 0;
	CaretLineColumn("bind a\nbind h", 11, Line, Column);
	EXPECT_EQ(Line, 2u);
	EXPECT_EQ(Column, 5u);
	CaretLineColumn("bind a\nbind h", 0, Line, Column);
	EXPECT_EQ(Line, 1u);
	EXPECT_EQ(Column, 1u);
}

TEST(ExCfgTextEditor, BuildDocumentRoundTripsThroughCollectBindRequests)
{
	const std::string Document = BuildDocument("h", "say \"hi\"");
	EXPECT_EQ(Document, "bind h \"say \\\"hi\\\"\"\n");
	const std::vector<SBindRequest> vRequests = CollectBindRequests(Document);
	ASSERT_EQ(vRequests.size(), 1u);
	EXPECT_EQ(vRequests.front().m_KeyName, "h");
	EXPECT_EQ(vRequests.front().m_Command, "say \"hi\"");
}

TEST(ExCfgTextEditor, BuildDocumentWritesUnbindForAnEmptyCommand)
{
	EXPECT_EQ(BuildDocument("h", ""), "unbind h\n");
}

TEST(ExCfgTextEditor, QuotePairInsertsClosingQuoteAndSkipsOverExistingOne)
{
	auto Edit = ApplyQuotePair("say ", 4, 4, 4, 64);
	ASSERT_TRUE(Edit);
	EXPECT_EQ(Edit->m_Text, "say \"\"");
	EXPECT_EQ(Edit->m_Cursor, 5u);

	Edit = ApplyQuotePair("say \"\"", 5, 5, 5, 64);
	ASSERT_TRUE(Edit);
	EXPECT_EQ(Edit->m_Text, "say \"\"");
	EXPECT_EQ(Edit->m_Cursor, 6u);
}

TEST(ExCfgTextEditor, QuotePairRespectsEscapesSelectionAndCapacity)
{
	auto Edit = ApplyQuotePair("say \\", 5, 5, 5, 64);
	ASSERT_TRUE(Edit);
	EXPECT_EQ(Edit->m_Text, "say \\\"");
	EXPECT_EQ(Edit->m_Cursor, 6u);

	EXPECT_FALSE(ApplyQuotePair("say ", 4, 1, 3, 64));
	EXPECT_FALSE(ApplyQuotePair("12345", 5, 5, 5, 6));
}

TEST(ExCfgTextEditor, ParsesModifierPrefixesInDeclarationOrder)
{
	const SKeySlot Plain = ParseKeySlot("h", FakeFindKey);
	EXPECT_TRUE(Plain.Valid());
	EXPECT_EQ(Plain.m_Key, 2);
	EXPECT_EQ(Plain.m_ModifierMask, 0);

	const SKeySlot CtrlAlt = ParseKeySlot("Ctrl+Alt+h", FakeFindKey);
	EXPECT_TRUE(CtrlAlt.Valid());
	EXPECT_EQ(CtrlAlt.m_Key, 2);
	EXPECT_EQ(CtrlAlt.m_ModifierMask, (1 << 1) | (1 << 2));

	// Escape 不可绑定，与 CBinds::GetBindSlot 的收敛一致。
	EXPECT_FALSE(ParseKeySlot("Escape", FakeFindKey).Valid());
	EXPECT_FALSE(ParseKeySlot("ctrl+escape", [](std::string_view) { return KEY_ESCAPE; }).Valid());
	EXPECT_FALSE(ParseKeySlot("unknown", FakeFindKey).Valid());
}

TEST(ExCfgTextEditor, RejectsUnknownModifierPrefixes)
{
	EXPECT_FALSE(ParseKeySlot("foo+h", [](std::string_view) { return KEY_H; }).Valid());
	// 「space」里没有 '+'，仍按裸键名解析。
	EXPECT_EQ(ParseKeySlot("space", FakeFindKey).m_Key, 3);
}

TEST(ExCfgTextEditor, SanitizesFileNamesIntoTheOwnedFolder)
{
	EXPECT_EQ(SanitizeCfgFileName("Keys"), "keys.cfg");
	EXPECT_EQ(SanitizeCfgFileName("my keys.cfg"), "my-keys.cfg");
	EXPECT_EQ(SanitizeCfgFileName("  spaced  out  "), "spaced-out.cfg");
	EXPECT_EQ(SanitizeCfgFileName(""), "");
	EXPECT_EQ(SanitizeCfgFileName("///"), "");
	// 目录前缀只取文件名部分，目录一律由本层给。
	EXPECT_EQ(BuildCfgPath("ex_bind/keys.cfg"), "ex_bind/keys.cfg");
	EXPECT_EQ(BuildCfgPath("../../etc/passwd"), "ex_bind/passwd.cfg");
}

TEST(ExCfgTextEditor, RenameKeepsTheFileInItsNestedFolder)
{
	EXPECT_EQ(BuildCfgPath("My Keys", "ex_bind/Team A/rounds"), "ex_bind/Team A/rounds/my-keys.cfg");
	EXPECT_TRUE(BuildCfgPath("keys", "ex_bind/../other").empty());
}

TEST(ExCfgTextEditor, OnlyOwnedCfgPathsAreAccepted)
{
	EXPECT_TRUE(IsOwnedCfgPath("ex_bind/keys.cfg"));
	EXPECT_TRUE(IsOwnedCfgPath("ex_bind/a/b/keys.cfg"));
	EXPECT_FALSE(IsOwnedCfgPath("ex_bind/"));
	EXPECT_FALSE(IsOwnedCfgPath("ex_bind/a/../keys.cfg"));
	EXPECT_FALSE(IsOwnedCfgPath("ex_bind/a/./keys.cfg"));
	EXPECT_FALSE(IsOwnedCfgPath("ex_bind/a//keys.cfg"));
	EXPECT_FALSE(IsOwnedCfgPath("ex_bind/a/C:keys.cfg"));
	EXPECT_FALSE(IsOwnedCfgPath("ex_bind/keys.txt"));
	EXPECT_FALSE(IsOwnedCfgPath("../ex_bind/keys.cfg"));
	EXPECT_FALSE(IsOwnedCfgPath("C:/ex_bind/keys.cfg"));
	EXPECT_FALSE(IsOwnedCfgPath("/ex_bind/keys.cfg"));
	EXPECT_FALSE(IsOwnedCfgPath("ex_bind\\keys.cfg"));
	EXPECT_EQ(ExecCommandForPath("ex_bind/keys.cfg"), "exec ex_bind/keys.cfg");
	EXPECT_TRUE(ExecCommandForPath("elsewhere.cfg").empty());
}

TEST(ExCfgTextEditor, ExecReferencesUseTheFullNestedPath)
{
	EXPECT_EQ(ExecRefCfgPath("ex_bind/a/b/Keys.cfg"), "ex_bind/a/b/Keys.cfg");
	EXPECT_EQ(ExecRefCfgPath("keys.cfg"), "ex_bind/keys.cfg");
	EXPECT_TRUE(ExecRefCfgPath("cfg/keys.cfg").empty());
	EXPECT_TRUE(ExecRefCfgPath("ex_bind/a/../keys.cfg").empty());

	const std::string Path = "ex_bind/Team A/rounds/Keys.cfg";
	EXPECT_EQ(ExecCommandForPath(Path), "exec \"ex_bind/Team A/rounds/Keys.cfg\"");
	EXPECT_TRUE(ExecsItself(ExecCommandForPath(Path), Path));
	EXPECT_FALSE(ExecsItself("bind h \"exec \\\"ex_bind/Team A/rounds/Keys.cfg\\\"\"\n", Path));
	EXPECT_TRUE(ReferencesCfgPath("bind h \"exec \\\"ex_bind/Team A/rounds/Keys.cfg\\\"\"\n", Path));
	EXPECT_TRUE(ExecRefPointsToPath("keys.cfg", "ex_bind/keys.cfg"));
	EXPECT_FALSE(ExecRefPointsToPath("other/keys.cfg", "ex_bind/keys.cfg"));
	EXPECT_FALSE(ExecsItself("exec ex_bind/other/Keys.cfg", Path));
	EXPECT_FALSE(ExecsItself("exec Keys.cfg", Path));
}

TEST(ExCfgTextEditor, CollectsExecTargetsAndDetectsSelfExec)
{
	// exec 就是嵌套：一个文件可以把别的 cfg 拉进来，注释里的不算。
	const std::vector<SExecRef> vRefs = CollectExecRefs(
		"# exec ex_bind/commented.cfg\n"
		"bind h \"exec ex_bind/hammer.cfg\"\n"
		"exec ex_bind/extra.cfg  # trailing comment\n"
		"echo done\n");
	ASSERT_EQ(vRefs.size(), 2u);
	EXPECT_EQ(vRefs[0].m_Line, 2u);
	EXPECT_EQ(vRefs[0].m_Path, "ex_bind/hammer.cfg");
	EXPECT_TRUE(vRefs[0].m_Deferred);
	EXPECT_EQ(vRefs[1].m_Line, 3u);
	EXPECT_EQ(vRefs[1].m_Path, "ex_bind/extra.cfg");
	EXPECT_FALSE(vRefs[1].m_Deferred);

	// 引号没闭合的行控制台不执行，也就算不上一条嵌套。
	EXPECT_TRUE(CollectExecRefs("exec \"ex_bind/broken.cfg\n").empty());

	// 自引用一定是死循环：目录前缀与裸文件名指同一个文件。
	EXPECT_TRUE(ExecsItself("exec ex_bind/keys.cfg\n", "ex_bind/keys.cfg"));
	EXPECT_TRUE(ExecsItself("exec keys.cfg\n", "ex_bind/keys.cfg"));
	EXPECT_FALSE(ExecsItself("exec ex_bind/other.cfg\n", "ex_bind/keys.cfg"));
	EXPECT_FALSE(ExecsItself("echo \"exec ex_bind/keys.cfg\"\n", "ex_bind/keys.cfg"));
	EXPECT_FALSE(ExecsItself("exec keys.cfg\n", ""));
}

TEST(ExCfgTextEditor, SharedAnalysisReportsUnknownCommandsInsideBindings)
{
	ExConsoleSyntax::SSources Sources;
	Sources.m_FindCommand = [](ExConsoleSyntax::EDomain, std::string_view Name) -> std::optional<ExConsoleSyntax::SCommand> {
		if(Name == "bind")
			return ExConsoleSyntax::SCommand{"bind", "s[key] ?r[command]", "", {}};
		return std::nullopt;
	};
	const auto Result = AnalyzeLine("bind ctrl+a \"badcmd\"", 3, Sources);
	ASSERT_EQ(Result.m_vIssues.size(), 1u);
	EXPECT_EQ(Result.m_vIssues[0].m_Line, 3u);
	ASSERT_TRUE(Result.m_vIssues[0].m_Diagnostic);
	EXPECT_EQ(Result.m_vIssues[0].m_Diagnostic->m_Issue, ExConsoleSyntax::EIssue::UNKNOWN_COMMAND);
	EXPECT_EQ(Result.m_vIssues[0].m_Diagnostic->m_Range.m_RawStart, 13u);
}

TEST(ExCfgTextEditor, ModifierKeyIsValidatedByItsMainKey)
{
	ExConsoleSyntax::SSources Sources;
	Sources.m_IsValidKey = [](std::string_view Name) {
		return ParseKeySlot(Name, [](std::string_view Key) { return Key == "a" ? KEY_A : KEY_UNKNOWN; }).Valid();
	};
	EXPECT_TRUE(AnalyzeLine("bind ctrl+a +jump", 1, Sources).m_vIssues.empty());
	const auto Invalid = AnalyzeLine("bind typo+a +jump", 1, Sources);
	ASSERT_EQ(Invalid.m_vIssues.size(), 1u);
	EXPECT_EQ(Invalid.m_vIssues[0].m_Issue, EIssue::UNKNOWN_KEY);
}

TEST(ExCfgTextEditor, CompletionRangesKeepUtf8BytesAfterCommentAndNewline)
{
	ExConsoleSyntax::SSources Sources;
	Sources.m_List = [](ExConsoleSyntax::EDomain, ExConsoleSyntax::ESource, auto &vCandidates) {
		vCandidates.emplace_back("+jump");
	};
	const std::string Text = "# 中文\nbind x \"+ju\"";
	const size_t Cursor = Text.find("+ju") + 3;
	const auto Result = CompletionAt(Text, Cursor, Sources);
	ASSERT_EQ(Result.m_vCandidates.size(), 1u);
	EXPECT_EQ(Result.m_Replace.m_RawStart, Text.find("+ju"));
	EXPECT_EQ(Result.m_Replace.m_RawEnd, Cursor);
}

TEST(ExCfgTextEditor, DocumentErrorColorsCountAllBytesOfThePreviousComment)
{
	ExConsoleSyntax::SSources Sources;
	Sources.m_FindCommand = [](ExConsoleSyntax::EDomain, std::string_view) -> std::optional<ExConsoleSyntax::SCommand> { return std::nullopt; };
	const std::string Text = "# 中文\nbadcmd";
	const size_t LineStart = Text.find('\n') + 1;
	const auto Analysis = AnalyzeLine(std::string_view(Text).substr(LineStart), 2, Sources);
	const auto Palette = ExConsoleAppearance::ResolvePalette(0, 96, {});
	std::vector<STextColorSplit> vLineSplits, vDocumentSplits;
	ASSERT_TRUE(ExConsoleSyntaxUi::PrepareInputColors(Text.c_str() + LineStart, {}, Palette, vLineSplits, &Analysis.m_Syntax));
	ExConsoleSyntaxUi::AppendLineSplits(vLineSplits, LineStart, vDocumentSplits);
	ASSERT_EQ(vDocumentSplits.size(), 1u);
	EXPECT_EQ(vDocumentSplits[0].m_CharIndex, 9);
	EXPECT_EQ(vDocumentSplits[0].m_Length, 6);
	EXPECT_EQ(vDocumentSplits[0].m_Color, Palette.m_Error);
	ExConsoleText::CRangeCursor Glyphs(Text.c_str());
	EXPECT_EQ(Glyphs.Next(Text.c_str() + 9, Text.c_str() + Text.size()).m_StartChar, 4);
}

TEST(ExCfgTextEditor, UnclosedNestedQuotesAfterUtf8CommentPreserveBothPayloadLayers)
{
	using namespace ExConsoleSyntax;
	const std::string Text = "# 中文\n"
				 R"(bind mouse5 "echo 鼠标前侧键开启df;bind mouse1 \"+fire; +toggle cl_du)";
	const size_t LineStart = Text.find('\n') + 1;
	const auto Line = std::string_view(Text).substr(LineStart);
	const auto Analysis = AnalyzeLine(Line, 2, {}, Line.size());
	ASSERT_EQ(Analysis.m_vIssues.size(), 2u);
	const auto Palette = ExConsoleAppearance::ResolvePalette(0, 96, {});
	std::vector<STextColorSplit> vLineSplits, vDocumentSplits;
	ASSERT_TRUE(ExConsoleSyntaxUi::PrepareInputColors(Text.c_str() + LineStart, {}, Palette, vLineSplits, &Analysis.m_Syntax));
	ExConsoleSyntaxUi::AppendLineSplits(vLineSplits, LineStart, vDocumentSplits);
	const int Outer = static_cast<int>(Text.find('"'));
	const int Inner = static_cast<int>(Text.find("\\\""));
	std::vector<STextColorSplit> vRed;
	for(const auto &Split : vDocumentSplits)
	{
		if(Split.m_Color == Palette.m_Error)
			vRed.push_back(Split);
	}
	ASSERT_EQ(vRed.size(), 2u);
	EXPECT_EQ(vRed[0].m_CharIndex, Outer);
	EXPECT_EQ(vRed[0].m_Length, 1);
	EXPECT_EQ(vRed[1].m_CharIndex, Inner);
	EXPECT_EQ(vRed[1].m_Length, 2);
	const auto FindColor = [&](size_t Offset) {
		const auto Byte = static_cast<int>(Offset);
		const auto It = std::find_if(vDocumentSplits.begin(), vDocumentSplits.end(), [&](const auto &Split) {
			return Byte >= Split.m_CharIndex && Byte < Split.m_CharIndex + Split.m_Length;
		});
		return It != vDocumentSplits.end() ? It->m_Color : ColorRGBA();
	};
	EXPECT_EQ(FindColor(Text.find("鼠标")), Palette.NestingColor(1));
	EXPECT_EQ(FindColor(Text.find("+fire")), Palette.NestingColor(2));
	EXPECT_EQ(FindColor(Text.find("cl_du")), Palette.NestingColor(2));
}
