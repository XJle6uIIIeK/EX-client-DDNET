#include <game/client/components/exclient/word_filter_list.h>

#include <gtest/gtest.h>

using ExWordFilterList::EWordFilterMode;

TEST(ExWordFilterList, InlineEntriesKeepInternalWhitespaceAndRegexSyntax)
{
	std::vector<std::string> vWords{"旧内容"};
	ExWordFilterList::ParseInline(" ;  a  b，　测试词　；\r\n|^foo\\d+$ , ;   ", vWords);
	EXPECT_EQ(vWords, (std::vector<std::string>{"a  b", "测试词", "^foo\\d+$"}));
}

TEST(ExWordFilterList, ReopeningTheSameMessageDoesNotAppendItAgain)
{
	char aList[64] = "";
	const auto Additions = [&] {
		return ExWordFilterList::ChatAppendChunk(3, "你个傻逼，别再卖挂了，傻逼", aList, sizeof(aList), {}, EWordFilterMode::BOTH);
	};
	const auto Chunk = Additions();
	ASSERT_EQ(Chunk, "傻逼;卖挂");
	ASSERT_TRUE(ExWordFilterList::AppendInlineChunk(aList, sizeof(aList), Chunk.c_str()));
	EXPECT_TRUE(Additions().empty());
	EXPECT_STREQ(aList, "傻逼;卖挂");
}

TEST(ExWordFilterList, DoesNotAppendEmptyOrPartiallyFittingMessages)
{
	char aList[8] = "old";
	EXPECT_TRUE(ExWordFilterList::ChatAppendChunk(5, "", aList, sizeof(aList), {}, EWordFilterMode::BOTH).empty());
	EXPECT_TRUE(ExWordFilterList::ChatAppendChunk(5, "卖挂", aList, sizeof(aList), {}, EWordFilterMode::BOTH).empty());
	EXPECT_TRUE(ExWordFilterList::ChatAppendChunk(5, "卖挂，傻逼", "", 8, {}, EWordFilterMode::BOTH).empty());
	EXPECT_EQ(ExWordFilterList::ChatAppendChunk(5, "卖挂", "", 7, {}, EWordFilterMode::BOTH), "卖挂");
	EXPECT_STREQ(aList, "old");
}

TEST(ExWordFilterList, ChatSkipsUncertainTextAndMaskedWords)
{
	for(const char *pText : {"一起练这张图吗", "这是广告吗？加群一起玩", "https://ddnet.org/", "你好，***", "a.*b;foo|bar", "@nmsl", "nmsl123", "abc_fuck", "abc\xff卖挂"})
		EXPECT_TRUE(ExWordFilterList::ChatAppendChunk(2, pText, "原有词", 128, {}, EWordFilterMode::BOTH).empty()) << pText;
}

TEST(ExWordFilterList, ChatAddsOnlyRecognizedPhrasesInMessageOrder)
{
	const auto Chunk = ExWordFilterList::ChatAppendChunk(2, "低价代练，加我 QQ 123456，出售外挂 www.example.org", "保留", 128, {}, EWordFilterMode::BOTH);
	EXPECT_EQ(Chunk, ";低价代练;出售外挂");
}

TEST(ExWordFilterList, ChatChecksWholeTrimmedEntriesAndFileWords)
{
	const char *pList = "傻逼队友,  卖挂　；NMSL，其他|低价代练\r\n  脑残 ";
	const auto Chunk = ExWordFilterList::ChatAppendChunk(0, "卖挂 nmsl 低价代练 脑残 出售外挂 傻逼", pList, 256, {"出售外挂"}, EWordFilterMode::BOTH);
	EXPECT_EQ(Chunk, ";傻逼");
}

TEST(ExWordFilterList, ChatRespectsRegexCaseAndKeepsTheOriginalSpelling)
{
	EXPECT_EQ(ExWordFilterList::ChatAppendChunk(2, "Selling cheats, contact me", "", 64, {}, EWordFilterMode::BOTH), "Selling cheats");
	EXPECT_EQ(ExWordFilterList::ChatAppendChunk(1, "NMSL nmsl NMSL", "", 64, {}, EWordFilterMode::BOTH), "NMSL");
	EXPECT_EQ(ExWordFilterList::ChatAppendChunk(1, "NMSL nmsl NMSL", "nmsl", 64, {}, EWordFilterMode::REGEX), ";NMSL");
}

TEST(ExWordFilterList, ChatKeepsOnlyKnownAdvertisingHandlesAndKeywords)
{
	const auto Chunk = ExWordFilterList::ChatAppendChunk(2,
		"@bratvachiti Neverdox caxardx / deanon，деанон caxaphaя сахарная @ddnetforyou @teammate 傻逼",
		"", 256, {}, EWordFilterMode::BOTH);
	EXPECT_EQ(Chunk, "@bratvachiti;Neverdox;caxardx;deanon;деанон;caxaphaя;сахарная;@ddnetforyou;傻逼");
}

TEST(ExWordFilterList, ChatRecognizesMixedAlphabetsAndDeduplicatesAgainstBothLists)
{
	const auto Chunk = ExWordFilterList::ChatAppendChunk(2,
		"@BRATVACHITI @Neverdox ДЕАНОН деанон CAXAPHAЯ САХАРНАЯ @ddnetforyou", "Деанон;@bratvachiti", 256,
		{"сахарная", "NEVERDOX"}, EWordFilterMode::BOTH);
	EXPECT_EQ(Chunk, ";CAXAPHAЯ;@ddnetforyou");
}

TEST(ExWordFilterList, ChatSkipsLookalikeNamesAndUnrelatedDomains)
{
	for(const char *pText : {"@ddnetforyou_2", "@bratvachiti123", "bratvachiti", "xNeverdox", "деаноним", "сахарнаяя", "predeanon", "not.me/a", "tXme/a", "t.meet/a", "t.me"})
		EXPECT_TRUE(ExWordFilterList::ChatAppendChunk(2, pText, "", 128, {}, EWordFilterMode::BOTH).empty()) << pText;
}

TEST(ExWordFilterList, ChatAddsOneTelegramPatternForSpacedAndMixedCaseLinks)
{
	constexpr const char *pPattern = R"([Tt]\.\s*[Mm][Ee]/)";
	for(const auto Mode : {EWordFilterMode::REGEX, EWordFilterMode::BOTH})
	{
		const auto Chunk = ExWordFilterList::ChatAppendChunk(2, "https://T.  Me/chat t.me/foo T.\tmE/bar", "", 128, {}, Mode);
		EXPECT_EQ(Chunk, pPattern);
		EXPECT_TRUE(ExWordFilterList::ChatAppendChunk(2, "t. me/foo", pPattern, 128, {}, Mode).empty());
		EXPECT_TRUE(ExWordFilterList::ChatAppendChunk(2, "t.me/bar", "", 128, {pPattern}, Mode).empty());
	}
}

TEST(ExWordFilterList, ChatLiteralModeKeepsOnlyTheVisibleTelegramPrefix)
{
	const auto Chunk = ExWordFilterList::ChatAppendChunk(2, "T. Me/chat t. me/foo t.me/bar", "", 128, {}, EWordFilterMode::LITERAL);
	EXPECT_EQ(Chunk, "T. Me/;t.me/");
	EXPECT_TRUE(ExWordFilterList::ChatAppendChunk(2, "t.\nme/foo", "", 128, {}, EWordFilterMode::LITERAL).empty());
}

TEST(ExWordFilterList, ReadsPlainAndQuotedWordsWithBomAndCrLf)
{
	std::vector<std::string> vWords;
	std::string Error;
	ASSERT_TRUE(ExWordFilterList::ParseFile("\xef\xbb\xbf# comment\r\n 测试词 \r\n\"其他词\",\r\n\"测试词\"\r\n", vWords, Error));
	EXPECT_EQ(vWords, (std::vector<std::string>{"测试词", "其他词"}));
	EXPECT_TRUE(Error.empty());
}

TEST(ExWordFilterList, PreservesRegexBackslashesAndQuotedCommas)
{
	std::vector<std::string> vWords;
	std::string Error;
	ASSERT_TRUE(ExWordFilterList::ParseFile("\"spam\\d+\",\n\"a,b\",\n\"a\\\"b\"\n", vWords, Error));
	EXPECT_EQ(vWords, (std::vector<std::string>{"spam\\d+", "a,b", "a\"b"}));
}

TEST(ExWordFilterList, LoadsAListLargerThanTheOldInlineLimit)
{
	std::string Content;
	for(int Index = 0; Index < 2009; ++Index)
		Content += "\"测试词" + std::to_string(Index) + "\",\n";
	std::vector<std::string> vWords;
	std::string Error;
	ASSERT_TRUE(ExWordFilterList::ParseFile(Content, vWords, Error));
	ASSERT_EQ(vWords.size(), 2009u);
	EXPECT_EQ(vWords.back(), "测试词2008");
}

TEST(ExWordFilterList, MalformedFileDoesNotPublishPartialWords)
{
	ExWordFilterList::CFileList File;
	ASSERT_TRUE(File.UpdateFromText("原有词"));
	const uint64_t Revision = File.Revision();
	EXPECT_FALSE(File.UpdateFromText("新增词\n\"未闭合"));
	EXPECT_EQ(File.Words(), (std::vector<std::string>{"原有词"}));
	EXPECT_EQ(File.Revision(), Revision);
	EXPECT_FALSE(File.Error().empty());
	ASSERT_TRUE(File.UpdateFromText("原有词"));
	EXPECT_TRUE(File.Error().empty());
	EXPECT_EQ(File.Revision(), Revision);
}

TEST(ExWordFilterList, RejectsInvalidUtf8NulAndControlCharacters)
{
	std::vector<std::string> vWords{"保留词"};
	std::string Error;
	for(const std::string &Content : {std::string("\xff"), std::string("a\0b", 3), std::string("a\tb")})
	{
		SCOPED_TRACE(Content);
		EXPECT_FALSE(ExWordFilterList::ParseFile(Content, vWords, Error));
		EXPECT_EQ(vWords, (std::vector<std::string>{"保留词"}));
	}
}

TEST(ExWordFilterList, RejectsOversizedFilesWithoutReplacingPreviousWords)
{
	ExWordFilterList::CFileList File;
	ASSERT_TRUE(File.UpdateFromText("保留词"));
	EXPECT_FALSE(File.UpdateFromText(std::string(ExWordFilterList::MAX_FILE_BYTES + 1, 'a')));
	EXPECT_EQ(File.Words(), (std::vector<std::string>{"保留词"}));
}

TEST(ExWordFilterList, ClearingContentRemovesExternalRulesAndAdvancesRevision)
{
	ExWordFilterList::CFileList File;
	ASSERT_TRUE(File.UpdateFromText("测试词"));
	const uint64_t Revision = File.Revision();
	ASSERT_TRUE(File.UpdateFromText(""));
	EXPECT_TRUE(File.Words().empty());
	EXPECT_GT(File.Revision(), Revision);
}

TEST(ExWordFilterList, AppendRejectsOverflowAndInvalidChunksAtomically)
{
	char aList[10] = "abc";
	EXPECT_FALSE(ExWordFilterList::AppendInlineChunk(aList, sizeof(aList), "1234567"));
	EXPECT_STREQ(aList, "abc");
	EXPECT_FALSE(ExWordFilterList::AppendInlineHexChunk(aList, sizeof(aList), "00"));
	EXPECT_FALSE(ExWordFilterList::AppendInlineHexChunk(aList, sizeof(aList), "ff"));
	EXPECT_FALSE(ExWordFilterList::AppendInlineHexChunk(aList, sizeof(aList), "xyz"));
	EXPECT_STREQ(aList, "abc");
	ASSERT_TRUE(ExWordFilterList::AppendInlineHexChunk(aList, sizeof(aList), "2c646566"));
	EXPECT_STREQ(aList, "abc,def");
}
