#include <game/client/components/exclient/chat_emoji.h>

#include <gtest/gtest.h>

#include <vector>

TEST(ExChatEmoji, MatchesAllBuiltInCodes)
{
	struct STestCase
	{
		const char *m_pCode;
		EExChatEmoji m_Emoji;
		const char *m_pTexturePath;
	};
	const STestCase aCases[] = {
		{":ax", EExChatEmoji::LOVE, "exclient/chat_emojis/love.webp"},
		{":bx", EExChatEmoji::NO, "exclient/chat_emojis/no.webp"},
		{":fd", EExChatEmoji::OPPOSE, "exclient/chat_emojis/oppose.webp"},
		{":gg", EExChatEmoji::AWKWARD, "exclient/chat_emojis/awkward.webp"},
		{":gx", EExChatEmoji::KNEEL, "exclient/chat_emojis/kneel.webp"},
		{":hh", EExChatEmoji::HEHE, "exclient/chat_emojis/hehe.webp"},
		{":mr", EExChatEmoji::INSULT, "exclient/chat_emojis/insult.webp"},
		{":mm", EExChatEmoji::CUTE, "exclient/chat_emojis/cute.webp"},
		{":sq", EExChatEmoji::ANGRY, "exclient/chat_emojis/angry.webp"},
		{":sd", EExChatEmoji::DEAD, "exclient/chat_emojis/dead.webp"},
		{":ty", EExChatEmoji::AGREE, "exclient/chat_emojis/agree.webp"},
		{":tx", EExChatEmoji::SURRENDER, "exclient/chat_emojis/surrender.webp"},
		{":wd", EExChatEmoji::SMELL, "exclient/chat_emojis/smell.webp"},
		{":wh", EExChatEmoji::QUESTION, "exclient/chat_emojis/question.webp"},
		{":zj", EExChatEmoji::SHOCKED, "exclient/chat_emojis/shocked.webp"},
		{":zc", EExChatEmoji::SUPPORT, "exclient/chat_emojis/support.webp"},
	};

	for(const auto &TestCase : aCases)
	{
		EXPECT_EQ(ExChatEmojiFromText(TestCase.m_pCode), TestCase.m_Emoji) << TestCase.m_pCode;
		EXPECT_STREQ(ExChatEmojiTexturePath(TestCase.m_Emoji), TestCase.m_pTexturePath) << TestCase.m_pCode;
	}
}

TEST(ExChatEmoji, WholeMessageMatcherRequiresOneKnownCode)
{
	EXPECT_EQ(ExChatEmojiFromText(nullptr), EExChatEmoji::NONE);
	EXPECT_EQ(ExChatEmojiFromText(""), EExChatEmoji::NONE);
	EXPECT_EQ(ExChatEmojiFromText("/sq"), EExChatEmoji::NONE);
	EXPECT_EQ(ExChatEmojiFromText("hello :sq"), EExChatEmoji::NONE);
	EXPECT_EQ(ExChatEmojiFromText(":sq :mr"), EExChatEmoji::NONE);
	EXPECT_EQ(ExChatEmojiFromText(":unknown"), EExChatEmoji::NONE);
	EXPECT_EQ(ExChatEmojiTexturePath(EExChatEmoji::NONE), nullptr);
	EXPECT_EQ(ExChatEmojiTexturePath(static_cast<EExChatEmoji>(999)), nullptr);
}

TEST(ExChatEmoji, IncompleteUtf8SuffixDoesNotMatchEmojiCode)
{
	EXPECT_EQ(ExChatEmojiFromText(":sq\xE4\xB8"), EExChatEmoji::NONE);
	EXPECT_EQ(ExChatEmojiFromText("：sq\xE4\xB8"), EExChatEmoji::NONE);
}

TEST(ExChatEmoji, MatchesFullWidthColonCodes)
{
	EXPECT_EQ(ExChatEmojiFromText("：ax"), EExChatEmoji::LOVE);
	EXPECT_EQ(ExChatEmojiFromText("：sq"), EExChatEmoji::ANGRY);
	EXPECT_EQ(ExChatEmojiFromText("：zc"), EExChatEmoji::SUPPORT);
	EXPECT_EQ(ExChatEmojiFromText("：SQ"), EExChatEmoji::ANGRY);
	EXPECT_EQ(ExChatEmojiFromText("：unknown"), EExChatEmoji::NONE);
	EXPECT_EQ(ExChatEmojiFromText("：sq "), EExChatEmoji::ANGRY);
}

TEST(ExChatEmoji, AcceptsWhitespaceAndOptionalClosingColon)
{
	for(const char *pText : {" :MR\t\n", ":mr ", "\xC2\xA0：mR：　", "﹕MR﹕", ":mr:"})
	{
		SCOPED_TRACE(pText);
		EXPECT_EQ(ExChatEmojiFromText(pText), EExChatEmoji::INSULT);
	}
}

TEST(ExChatEmoji, SegmentsMixedTextWithoutLosingOriginalSpelling)
{
	std::vector<SExChatEmojiSegment> vSegments;
	ExVisitChatEmojiSegments("hello :MR:　：sq！", [&](const SExChatEmojiSegment &Segment) {
		vSegments.push_back(Segment);
	});
	ASSERT_EQ(vSegments.size(), 5u);
	EXPECT_EQ(vSegments[0].m_Text, "hello ");
	EXPECT_EQ(vSegments[1].m_Text, ":MR:");
	EXPECT_EQ(vSegments[1].m_Emoji, EExChatEmoji::INSULT);
	EXPECT_EQ(vSegments[2].m_Text, "　");
	EXPECT_EQ(vSegments[3].m_Emoji, EExChatEmoji::ANGRY);
	EXPECT_EQ(vSegments[4].m_Text, "！");
}

TEST(ExChatEmoji, IgnoresEmbeddedColonsAndMalformedUtf8)
{
	for(const char *pText : {"http://example.org/:mr", "12:30", "a:mr", "abc :mrSuffix", "abc :mr:\xE4\xB8"})
	{
		SCOPED_TRACE(pText);
		const auto Result = ExDescribeChatEmojis(pText);
		EXPECT_EQ(Result.m_Mask, 0u);
		EXPECT_FALSE(Result.m_OnlyEmoji);
	}
}

TEST(ExChatEmoji, OnlyPureEmojiMessagesSkipTranslation)
{
	EXPECT_FALSE(ExChatEmojiShouldTranslate("　:MR:　﹕sq "));
	EXPECT_TRUE(ExChatEmojiShouldTranslate("Good game :mr"));
	EXPECT_TRUE(ExChatEmojiShouldTranslate(":mr, nice run"));
	EXPECT_TRUE(ExChatEmojiShouldTranslate(":unknown"));
}

TEST(ExChatEmoji, InlineImageFitsTheGlyphHeightAndWrapsAsAUnit)
{
	CTextCursor Cursor;
	Cursor.SetPosition({10.0f, 12.0f});
	Cursor.m_FontSize = 8.0f;
	Cursor.m_LineSpacing = 2.0f;
	Cursor.m_LineWidth = 30.0f;
	Cursor.m_X = 36.0f;
	const CUIRect Rect = ExLayoutInlineChatEmoji(Cursor);
	EXPECT_EQ(Cursor.m_LineCount, 2);
	EXPECT_FLOAT_EQ(Rect.x, 10.0f);
	EXPECT_FLOAT_EQ(Rect.y, 22.0f);
	EXPECT_FLOAT_EQ(Rect.w, 8.0f);
	EXPECT_FLOAT_EQ(Rect.h, 8.0f);
	EXPECT_FLOAT_EQ(Cursor.m_X, 18.0f);
}

TEST(ExChatEmoji, DetectsHalfAndFullWidthColonPrefix)
{
	EXPECT_EQ(ExChatEmojiColonUtf8Length(":ax"), 1);
	EXPECT_EQ(ExChatEmojiColonUtf8Length(":"), 1);
	EXPECT_EQ(ExChatEmojiColonUtf8Length("：ax"), 3);
	EXPECT_EQ(ExChatEmojiColonUtf8Length("："), 3);
	EXPECT_EQ(ExChatEmojiColonUtf8Length("ax"), 0);
	EXPECT_EQ(ExChatEmojiColonUtf8Length(""), 0);
	EXPECT_EQ(ExChatEmojiColonUtf8Length(nullptr), 0);
	EXPECT_TRUE(ExChatEmojiIsColonPrefixed(":"));
	EXPECT_TRUE(ExChatEmojiIsColonPrefixed("：z"));
	EXPECT_FALSE(ExChatEmojiIsColonPrefixed("hello"));
	EXPECT_FALSE(ExChatEmojiIsColonPrefixed(nullptr));
}

TEST(ExChatEmoji, CollectsPrefixMatchesInDefinitionOrder)
{
	const SExChatEmojiDefinition *apMatches[EX_CHAT_EMOJI_COUNT];

	EXPECT_EQ(ExChatEmojiCollectByPrefix("", apMatches, (int)EX_CHAT_EMOJI_COUNT), (int)EX_CHAT_EMOJI_COUNT);
	EXPECT_STREQ(apMatches[0]->m_pText, ":ax");
	EXPECT_STREQ(apMatches[1]->m_pText, ":bx");

	EXPECT_EQ(ExChatEmojiCollectByPrefix("z", apMatches, (int)EX_CHAT_EMOJI_COUNT), 2);
	EXPECT_STREQ(apMatches[0]->m_pText, ":zj");
	EXPECT_STREQ(apMatches[1]->m_pText, ":zc");

	EXPECT_EQ(ExChatEmojiCollectByPrefix("ax", apMatches, (int)EX_CHAT_EMOJI_COUNT), 1);
	EXPECT_STREQ(apMatches[0]->m_pText, ":ax");

	EXPECT_EQ(ExChatEmojiCollectByPrefix("AX", apMatches, (int)EX_CHAT_EMOJI_COUNT), 1);
	EXPECT_STREQ(apMatches[0]->m_pText, ":ax");

	EXPECT_EQ(ExChatEmojiCollectByPrefix("unknown", apMatches, (int)EX_CHAT_EMOJI_COUNT), 0);
}

TEST(ExChatEmoji, FormatsCandidatesWithCommas)
{
	const SExChatEmojiDefinition *apMatches[EX_CHAT_EMOJI_COUNT];
	char aBuf[128];

	const int NumZ = ExChatEmojiCollectByPrefix("z", apMatches, (int)EX_CHAT_EMOJI_COUNT);
	ASSERT_EQ(NumZ, 2);
	EXPECT_TRUE(ExChatEmojiFormatCandidates(apMatches, NumZ, aBuf, sizeof(aBuf)));
	EXPECT_STREQ(aBuf, "zj,zc");

	const int NumA = ExChatEmojiCollectByPrefix("a", apMatches, (int)EX_CHAT_EMOJI_COUNT);
	ASSERT_EQ(NumA, 1);
	EXPECT_TRUE(ExChatEmojiFormatCandidates(apMatches, NumA, aBuf, sizeof(aBuf)));
	EXPECT_STREQ(aBuf, "ax");

	EXPECT_FALSE(ExChatEmojiFormatCandidates(apMatches, 0, aBuf, sizeof(aBuf)));
	EXPECT_STREQ(aBuf, "");
}

TEST(ExChatEmoji, RequiresKnownEmojiAndAvailableTexture)
{
	const auto InvalidEmoji = static_cast<EExChatEmoji>(999);
	EXPECT_TRUE(ExChatEmojiShouldRenderImage(EExChatEmoji::ANGRY, true));
	EXPECT_TRUE(ExChatEmojiShouldRenderImage(EExChatEmoji::LOVE, true));
	EXPECT_FALSE(ExChatEmojiShouldRenderImage(EExChatEmoji::ANGRY, false));
	EXPECT_FALSE(ExChatEmojiShouldRenderImage(EExChatEmoji::NONE, true));
	EXPECT_FALSE(ExChatEmojiShouldRenderImage(InvalidEmoji, true));
}

TEST(ExChatEmoji, SkipsTranslationForEmojiMessages)
{
	const auto InvalidEmoji = static_cast<EExChatEmoji>(999);
	EXPECT_FALSE(ExChatEmojiShouldTranslate(EExChatEmoji::ANGRY));
	EXPECT_FALSE(ExChatEmojiShouldTranslate(EExChatEmoji::SUPPORT));
	EXPECT_TRUE(ExChatEmojiShouldTranslate(EExChatEmoji::NONE));
	EXPECT_TRUE(ExChatEmojiShouldTranslate(InvalidEmoji));
}

TEST(ExChatEmoji, LoadsKnownTexturesOnlyOnce)
{
	const auto InvalidEmoji = static_cast<EExChatEmoji>(999);
	EXPECT_TRUE(ExChatEmojiShouldLoadTexture(EExChatEmoji::LOVE, false));
	EXPECT_FALSE(ExChatEmojiShouldLoadTexture(EExChatEmoji::LOVE, true));
	EXPECT_FALSE(ExChatEmojiShouldLoadTexture(EExChatEmoji::NONE, false));
	EXPECT_FALSE(ExChatEmojiShouldLoadTexture(InvalidEmoji, false));
}

TEST(ExChatEmoji, ChatDisplaySizeIsBounded)
{
	EXPECT_FLOAT_EQ(ExChatEmojiChatDisplaySize(1.0f), 18.0f);
	EXPECT_FLOAT_EQ(ExChatEmojiChatDisplaySize(6.0f), 18.0f);
	EXPECT_FLOAT_EQ(ExChatEmojiChatDisplaySize(10.0f), 30.0f);
	EXPECT_FLOAT_EQ(ExChatEmojiChatDisplaySize(20.0f), 30.0f);
}

TEST(ExChatEmoji, BubbleDisplaySizeIsBounded)
{
	EXPECT_FLOAT_EQ(ExChatEmojiBubbleDisplaySize(1.0f), 48.0f);
	EXPECT_FLOAT_EQ(ExChatEmojiBubbleDisplaySize(20.0f), 60.0f);
	EXPECT_FLOAT_EQ(ExChatEmojiBubbleDisplaySize(32.0f), 96.0f);
	EXPECT_FLOAT_EQ(ExChatEmojiBubbleDisplaySize(64.0f), 96.0f);
}

// 表情框底边必须落在文字基线上：默认字体下行框下沉多，挂在基线下会压住下一行文字。
TEST(ExChatEmoji, ChatBaselineOffsetKeepsEmojiOnTheTextBaseline)
{
	for(const float FontSize : {1.0f, 3.0f, 6.0f, 10.0f, 20.0f})
	{
		const float EmojiSize = ExChatEmojiChatDisplaySize(FontSize);
		const float Offset = ExChatEmojiBaselineOffset(FontSize, EmojiSize);
		// 基线位于光标顶部下方 FontSize 处，偏移后底边正好落在基线上。
		EXPECT_FLOAT_EQ(Offset + EmojiSize, FontSize) << FontSize;
		// 表情只向上收，不会掉到基线之下。
		EXPECT_LE(Offset, 0.0f) << FontSize;
	}

	// 正常字号区间（cl_chat_size <= 100）里表情恒大于 em 框，字号越大需要上移越多。
	EXPECT_LT(ExChatEmojiBaselineOffset(10.0f, ExChatEmojiChatDisplaySize(10.0f)), ExChatEmojiBaselineOffset(6.0f, ExChatEmojiChatDisplaySize(6.0f)));

	// 无有效表情尺寸时不产生偏移。
	EXPECT_FLOAT_EQ(ExChatEmojiBaselineOffset(6.0f, 0.0f), 0.0f);
	EXPECT_FLOAT_EQ(ExChatEmojiBaselineOffset(6.0f, -1.0f), 0.0f);
}

// 表情不能越过行尾被聊天区右边缘裁掉：放不下时先缩小，缩到最小可读尺寸仍放不下才换行。
TEST(ExChatEmoji, FitSizeShrinksInsteadOfOverflowingTheLine)
{
	const float EmojiSize = ExChatEmojiChatDisplaySize(10.0f);
	ASSERT_FLOAT_EQ(EmojiSize, 30.0f);

	// 放得下时保持原尺寸。
	EXPECT_FLOAT_EQ(ExChatEmojiFitSize(EmojiSize, 40.0f), EmojiSize);
	EXPECT_FLOAT_EQ(ExChatEmojiFitSize(EmojiSize, EmojiSize), EmojiSize);
	EXPECT_FLOAT_EQ(ExChatEmojiFitSize(18.0f, 100.0f), 18.0f);

	// 放不下时按剩余宽度缩小，宽度下限取「绝对最小尺寸」与「原尺寸一半」的较大者。
	EXPECT_FLOAT_EQ(ExChatEmojiFitSize(EmojiSize, 20.0f), 20.0f);
	EXPECT_FLOAT_EQ(ExChatEmojiFitSize(EmojiSize, 15.0f), 15.0f);
	EXPECT_FLOAT_EQ(ExChatEmojiFitSize(18.0f, 12.0f), 12.0f);

	// 低于最小可读尺寸时返回 0，交由调用方换行。
	EXPECT_FLOAT_EQ(ExChatEmojiFitSize(EmojiSize, 14.0f), 0.0f);
	EXPECT_FLOAT_EQ(ExChatEmojiFitSize(EmojiSize, 0.0f), 0.0f);
	EXPECT_FLOAT_EQ(ExChatEmojiFitSize(EmojiSize, -5.0f), 0.0f);

	// 无有效表情尺寸时不做任何事。
	EXPECT_FLOAT_EQ(ExChatEmojiFitSize(0.0f, 40.0f), 0.0f);
	EXPECT_FLOAT_EQ(ExChatEmojiFitSize(-1.0f, 40.0f), 0.0f);
}

TEST(ExChatEmoji, LoadedImageInvalidatesCachedTextHeight)
{
	bool ImageLayout = false;
	float CachedHeight = 8.0f;

	const bool WaitingForImage = ExChatEmojiShouldRenderImage(EExChatEmoji::DEAD, false);
	EXPECT_FALSE(ExChatEmojiInvalidateChangedLayout(WaitingForImage, ImageLayout, CachedHeight));
	EXPECT_FLOAT_EQ(CachedHeight, 8.0f);

	const bool ImageReady = ExChatEmojiShouldRenderImage(EExChatEmoji::DEAD, true);
	EXPECT_TRUE(ExChatEmojiInvalidateChangedLayout(ImageReady, ImageLayout, CachedHeight));
	EXPECT_TRUE(ImageLayout);
	EXPECT_LT(CachedHeight, 0.0f);
}

TEST(ExChatEmoji, RepeatedImageFramesKeepMeasuredLayout)
{
	bool ImageLayout = false;
	float CachedHeight = 20.0f;

	ASSERT_TRUE(ExChatEmojiInvalidateChangedLayout(true, ImageLayout, CachedHeight));
	CachedHeight = 20.0f;
	EXPECT_FALSE(ExChatEmojiInvalidateChangedLayout(true, ImageLayout, CachedHeight));
	EXPECT_TRUE(ImageLayout);
	EXPECT_FLOAT_EQ(CachedHeight, 20.0f);
}

TEST(ExChatEmoji, UnavailableImageInvalidatesCachedImageLayout)
{
	bool ImageLayout = true;
	float CachedHeight = 20.0f;

	const bool ImageAvailable = ExChatEmojiShouldRenderImage(EExChatEmoji::DEAD, false);
	EXPECT_TRUE(ExChatEmojiInvalidateChangedLayout(ImageAvailable, ImageLayout, CachedHeight));
	EXPECT_FALSE(ImageLayout);
	EXPECT_LT(CachedHeight, 0.0f);

	CachedHeight = 8.0f;
	EXPECT_FALSE(ExChatEmojiInvalidateChangedLayout(ImageAvailable, ImageLayout, CachedHeight));
	EXPECT_FLOAT_EQ(CachedHeight, 8.0f);
}
