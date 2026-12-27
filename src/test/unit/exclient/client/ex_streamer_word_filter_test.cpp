#include <game/client/components/exclient/streamer_word_filter.h>

#include <gtest/gtest.h>

#include <string>

TEST(ExStreamerWordFilter, ReplacesOnlyMatchedChineseNames)
{
	std::string Text = "玩家习近平进入了服务器";
	EXPECT_TRUE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, "玩家***进入了服务器");
}

TEST(ExStreamerWordFilter, FiltersImportedBuiltInWords)
{
	const char *apWords[] = {"福音会", "电话窃听", "西布曲明", "形式主义", "集合", "咖啡因", "boycott", "198964", "姬胜德", "屄"};
	for(const char *pWord : apWords)
	{
		SCOPED_TRACE(pWord);
		std::string Text = std::string("前缀") + pWord + "后缀";
		EXPECT_TRUE(ExStreamerWordFilter::Filter(Text, true));
		EXPECT_EQ(Text, "前缀***后缀");
	}
}

TEST(ExStreamerWordFilter, NormalizesDisguisedImportedWords)
{
	std::string Text = "电 . 话_窃\u200b听 / ＢＯＹＣＯＴＴ / 轮😀子功";
	EXPECT_TRUE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, "*** / *** / ***");
}

TEST(ExStreamerWordFilter, RequiresWholeTokensForImportedLatinAndNumericWords)
{
	std::string Text = "boycotting xboycott boycott 11989640 198964";
	EXPECT_TRUE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, "boycotting xboycott *** 11989640 ***");
}

TEST(ExStreamerWordFilter, PrefersExistingLongerWordsOverImportedPrefixes)
{
	std::string Text = "法轮、法轮功、法轮大法";
	EXPECT_TRUE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, "***、***、***");
}

TEST(ExStreamerWordFilter, DisablingPreservesImportedWords)
{
	std::string Text = "电话窃听 / boycott / 集合";
	EXPECT_FALSE(ExStreamerWordFilter::Filter(Text, false));
	EXPECT_EQ(Text, "电话窃听 / boycott / 集合");
}

TEST(ExStreamerWordFilter, NormalizesTraditionalChinese)
{
	std::string Text = "習近平、劉曉波、法輪功";
	EXPECT_TRUE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, "***、***、***");
}

TEST(ExStreamerWordFilter, MatchesInsertedPunctuationAndSpaces)
{
	std::string Text = "习 . 近_平 / 六，四事件";
	EXPECT_TRUE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, "*** / ***");
}

TEST(ExStreamerWordFilter, MatchesInvisibleCharactersAndEmoji)
{
	std::string Text = "习\u200b近\u2060平 习😀近🌸平";
	EXPECT_TRUE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, "*** ***");
}

TEST(ExStreamerWordFilter, MatchesCombiningMarksAndVariationSelectors)
{
	std::string Text = "习\u0301近\ufe0f平";
	EXPECT_TRUE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, "***");
}

TEST(ExStreamerWordFilter, MatchesInsertedChatColorMarkers)
{
	std::string Text = "习[[red]]近[[blue]]平";
	EXPECT_TRUE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, "***");
}

TEST(ExStreamerWordFilter, MatchesPinyinWithCaseWidthAndToneVariants)
{
	std::string Text = "Xi Jinping / ＸＪＰ / Xí Jìn Píng";
	EXPECT_TRUE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, "*** / *** / ***");
}

TEST(ExStreamerWordFilter, MatchesExplicitHomophonesAndSplitCharacterAliases)
{
	std::string Text = "习禁评、刁近平、习辶斤平、小熊维尼";
	EXPECT_TRUE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, "***、***、***、***");
}

TEST(ExStreamerWordFilter, MatchesCommonLatinLookalikes)
{
	std::string Text = "хјр";
	EXPECT_TRUE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, "***");
}

TEST(ExStreamerWordFilter, RequiresWholeTokensForLatinAliases)
{
	std::string Text = "xjplayer falungongtest axjp xjp";
	EXPECT_TRUE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, "xjplayer falungongtest axjp ***");
}

TEST(ExStreamerWordFilter, MatchesLineBreaksWithinOneMessage)
{
	std::string Text = "习\n近平\r\nXi\nJinping";
	EXPECT_TRUE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, "***\r\n***");
}

TEST(ExStreamerWordFilter, DoesNotJoinSeparateMessages)
{
	std::string First = "习";
	std::string Second = "近平";
	EXPECT_FALSE(ExStreamerWordFilter::Filter(First, true));
	EXPECT_FALSE(ExStreamerWordFilter::Filter(Second, true));
	EXPECT_EQ(First, "习");
	EXPECT_EQ(Second, "近平");
}

TEST(ExStreamerWordFilter, PreservesOrdinaryGameTextAndNumbers)
{
	std::string Text = "学习进步，近平原地图，64 tick，8964 分，1989 年，台湾玩家，包子好吃";
	EXPECT_FALSE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, "学习进步，近平原地图，64 tick，8964 分，1989 年，台湾玩家，包子好吃");
}

TEST(ExStreamerWordFilter, PrefersLongestMatchingPhrase)
{
	std::string Text = "六四事件";
	EXPECT_TRUE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, "***");
}

TEST(ExStreamerWordFilter, HandlesRepeatedAndAdjacentMatches)
{
	std::string Text = "习近平习近平 六四 六四";
	EXPECT_TRUE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, "****** *** ***");
}

TEST(ExStreamerWordFilter, DoesNotChangeAlreadyFilteredText)
{
	std::string Text = "习近平";
	ASSERT_TRUE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_FALSE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, "***");
}

TEST(ExStreamerWordFilter, DisablingPreservesTheOriginalInput)
{
	std::string Text = "习近平 / xjp";
	EXPECT_FALSE(ExStreamerWordFilter::Filter(Text, false));
	EXPECT_EQ(Text, "习近平 / xjp");
	EXPECT_TRUE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, "*** / ***");
}

TEST(ExStreamerWordFilter, FiltersNameBuffersInPlaceWithoutGrowingThem)
{
	char aName[] = "玩家习.近平😀";
	EXPECT_TRUE(ExStreamerWordFilter::Filter(aName, true));
	EXPECT_STREQ(aName, "玩家***😀");
}

TEST(ExStreamerWordFilter, HandlesEmptyAndInvalidUtf8WithoutJoiningAcrossIt)
{
	EXPECT_FALSE(ExStreamerWordFilter::Filter(nullptr, true));
	std::string Empty;
	EXPECT_FALSE(ExStreamerWordFilter::Filter(Empty, true));
	std::string Text = "习";
	Text.push_back('\xff');
	Text += "近平";
	const std::string Original = Text;
	EXPECT_FALSE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, Original);
}

TEST(ExStreamerWordFilter, InPlaceReplacementPreservesTheOriginalLatinWordBoundary)
{
	ExStreamerWordFilter::CFilter Filter;
	ASSERT_TRUE(Filter.SetAdditionalWords({"øa", "qzhealthtoken"}));
	char aText[] = "øaqzhealthtoken qzhealthtoken";
	EXPECT_TRUE(Filter.Filter(aText, true));
	EXPECT_STREQ(aText, "***qzhealthtoken ***");
}

TEST(ExStreamerWordFilter, InvalidUtf8SeparatesAnAdjacentLatinWord)
{
	ExStreamerWordFilter::CFilter Filter;
	ASSERT_TRUE(Filter.SetAdditionalWords({"qzhealthtoken"}));
	std::string Text = "a\x80"
			   "qzhealthtoken";
	EXPECT_TRUE(Filter.Filter(Text, true));
	EXPECT_EQ(Text, "a\x80***");
}

TEST(ExStreamerWordFilter, UnclosedColorMarkerDoesNotConsumeTheNextLineMarker)
{
	ExStreamerWordFilter::CFilter Filter;
	ASSERT_TRUE(Filter.SetAdditionalWords({"蓝莓"}));
	std::string Text = "蓝[[[\n[[00ff00]]莓";
	EXPECT_TRUE(Filter.Filter(Text, true));
	EXPECT_EQ(Text, "***");
}

namespace
{

	class ExStreamerExternalWords : public testing::Test
	{
		void SetUp() override { ASSERT_TRUE(ExStreamerWordFilter::SetAdditionalWords({})); }
		void TearDown() override { ASSERT_TRUE(ExStreamerWordFilter::SetAdditionalWords({})); }
	};

}

TEST_F(ExStreamerExternalWords, AddsWordsWithoutRemovingBuiltInRules)
{
	ASSERT_TRUE(ExStreamerWordFilter::SetAdditionalWords({"测试词"}));
	std::string Text = "测试词、习近平、电话窃听";
	EXPECT_TRUE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, "***、***、***");
}

TEST_F(ExStreamerExternalWords, NormalizesDisguisedExternalWords)
{
	ASSERT_TRUE(ExStreamerWordFilter::SetAdditionalWords({"測試詞"}));
	std::string Text = "測.試\u200b詞";
	EXPECT_TRUE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, "***");
}

TEST_F(ExStreamerExternalWords, ShortAsciiWordsDoNotGrowNameBuffers)
{
	ASSERT_TRUE(ExStreamerWordFilter::SetAdditionalWords({"q", "xy"}));
	char aText[] = "q xy";
	EXPECT_TRUE(ExStreamerWordFilter::Filter(aText, true));
	EXPECT_STREQ(aText, "* **");
}

TEST_F(ExStreamerExternalWords, ReplacingAndClearingTheFileRulesAdvancesRevision)
{
	ASSERT_TRUE(ExStreamerWordFilter::SetAdditionalWords({"测试词"}));
	const uint64_t FirstRevision = ExStreamerWordFilter::Revision();
	ASSERT_TRUE(ExStreamerWordFilter::SetAdditionalWords({"测试词"}));
	EXPECT_EQ(ExStreamerWordFilter::Revision(), FirstRevision);
	ASSERT_TRUE(ExStreamerWordFilter::SetAdditionalWords({"其他词"}));
	EXPECT_GT(ExStreamerWordFilter::Revision(), FirstRevision);
	std::string Text = "测试词、其他词";
	EXPECT_TRUE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, "测试词、***");
	ASSERT_TRUE(ExStreamerWordFilter::SetAdditionalWords({}));
	Text = "其他词";
	EXPECT_FALSE(ExStreamerWordFilter::Filter(Text, true));
}

TEST_F(ExStreamerExternalWords, ClearingExternalWordsKeepsImportedBuiltInWords)
{
	ASSERT_TRUE(ExStreamerWordFilter::SetAdditionalWords({"测试词"}));
	ASSERT_TRUE(ExStreamerWordFilter::SetAdditionalWords({}));
	std::string Text = "测试词、电话窃听、习近平";
	EXPECT_TRUE(ExStreamerWordFilter::Filter(Text, true));
	EXPECT_EQ(Text, "测试词、***、***");
}

TEST_F(ExStreamerExternalWords, DisablingAlsoPreservesExternalWords)
{
	ASSERT_TRUE(ExStreamerWordFilter::SetAdditionalWords({"测试词"}));
	std::string Text = "测试词";
	EXPECT_FALSE(ExStreamerWordFilter::Filter(Text, false));
	EXPECT_EQ(Text, "测试词");
}
