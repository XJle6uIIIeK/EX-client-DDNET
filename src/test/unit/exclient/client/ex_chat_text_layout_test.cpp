#include <game/client/components/exclient/ex_chat_text_layout.h>

#include <gtest/gtest.h>

TEST(ExChatTextLayout, OpeningInputRemeasuresCompactHistoryOnce)
{
	SExChatLineLayout Line;
	Line.SelectView(false);
	Line.m_Height = 12.0f;
	Line.m_MergedMessageInline = true;

	Line.SelectView(true);
	EXPECT_LT(Line.m_Height, 0.0f);
	EXPECT_FALSE(Line.m_MergedMessageInline);
	Line.m_Height = 18.0f;
	Line.SelectView(true);
	EXPECT_FLOAT_EQ(Line.HeightFor(true), 18.0f);
	EXPECT_LT(Line.HeightFor(false), 0.0f);
}

TEST(ExChatTextLayout, OriginalAndTranslationKeepTheirOwnWrappedFontHeights)
{
	CTextCursor Original;
	Original.m_FontSize = 10.0f;
	Original.m_LineWidth = 120.0f;
	Original.m_LineSpacing = 2.0f;
	bool OriginalMeasured = false;
	const auto Layout = ExChatMeasureTextBlocks(Original, 8.0f, [&](CTextCursor &Cursor) {
			EXPECT_FLOAT_EQ(Cursor.m_FontSize, 10.0f);
			Cursor.m_AlignedFontSize = 10.0f;
			Cursor.m_AlignedLineSpacing = 2.0f;
			Cursor.m_LineCount = 3;
			Cursor.m_LongestLineWidth = 100.0f;
			OriginalMeasured = true; }, [&](CTextCursor &Cursor) {
			EXPECT_TRUE(OriginalMeasured);
			EXPECT_FLOAT_EQ(Cursor.m_FontSize, 8.0f);
			EXPECT_EQ(Cursor.m_LineCount, 1);
			EXPECT_FLOAT_EQ(Cursor.m_LineWidth, 120.0f);
			Cursor.m_AlignedFontSize = 8.0f;
			Cursor.m_AlignedLineSpacing = 2.0f;
			Cursor.m_LineCount = 4;
			Cursor.m_LongestLineWidth = 115.0f; });
	EXPECT_FLOAT_EQ(Layout.m_SecondaryOffset, 36.0f);
	EXPECT_FLOAT_EQ(Layout.m_Height, 76.0f);
	EXPECT_FLOAT_EQ(Layout.m_Width, 115.0f);
	EXPECT_FLOAT_EQ(Original.m_FontSize, 10.0f);
}

TEST(ExChatTextLayout, VisualBearingsSeparateBlocksAndReserveDescenders)
{
	CTextCursor Original;
	const auto Layout = ExChatMeasureTextBlocks(Original, 8.0f, [](CTextCursor &Cursor) {
			Cursor.m_AlignedFontSize = 10.0f;
			Cursor.m_LineCount = 2;
			Cursor.m_HasVisualBoundingBox = true;
			Cursor.m_VisualTop = -3.0f;
			Cursor.m_VisualBottom = 25.0f; }, [](CTextCursor &Cursor) {
			Cursor.m_AlignedFontSize = 8.0f;
			Cursor.m_HasVisualBoundingBox = true;
			Cursor.m_VisualTop = -2.0f;
			Cursor.m_VisualBottom = 10.0f; });
	EXPECT_FLOAT_EQ(Layout.m_SecondaryOffset, 27.0f);
	EXPECT_FLOAT_EQ(Layout.m_PrimaryOffset, 3.0f);
	EXPECT_FLOAT_EQ(Layout.m_Height, 40.0f);
	CTextCursor RenderedOriginal;
	RenderedOriginal.SetPosition(vec2(20.0f, 100.0f + Layout.m_PrimaryOffset));
	const auto RenderedSecondary = ExChatSecondaryCursor(RenderedOriginal, 8.0f, Layout.m_SecondaryOffset);
	EXPECT_FLOAT_EQ(RenderedSecondary.m_StartY, 130.0f);
	EXPECT_FLOAT_EQ(RenderedSecondary.m_StartY - 2.0f, 128.0f);
	EXPECT_FLOAT_EQ(100.0f + Layout.m_Height, 140.0f);
}

TEST(ExChatTextLayout, PrefixWrappingRemainsInOriginalBlock)
{
	CTextCursor Original;
	Original.m_LineCount = 3;
	Original.m_FontSize = 12.0f;
	Original.m_AlignedFontSize = 12.0f;
	Original.m_X = 45.0f;
	Original.m_StartX = 30.0f;
	Original.m_LineWidth = 80.0f;
	const auto Layout = ExChatMeasureTextBlocks(Original, 6.0f, [](CTextCursor &Cursor) { ++Cursor.m_LineCount; }, [](CTextCursor &Cursor) {
			EXPECT_EQ(Cursor.m_LineCount, 1);
			EXPECT_FLOAT_EQ(Cursor.m_X, 30.0f);
			Cursor.m_AlignedFontSize = 6.0f; });
	EXPECT_FLOAT_EQ(Layout.m_SecondaryOffset, 48.0f);
	EXPECT_FLOAT_EQ(Layout.m_Height, 54.0f);
}

TEST(ExChatTextLayout, SecondaryKeepsContainerCharacterOffsetsAndSweepTracking)
{
	CTextCursor Original;
	Original.m_CharCount = 31;
	Original.m_GlyphCount = 17;
	Original.m_TrackLineRanges = true;
	Original.m_Flags = 0;
	Original.m_vColorSplits.emplace_back(0, 1, ColorRGBA(1, 0, 0, 1));
	const auto Secondary = ExChatSecondaryCursor(Original, 8.0f, 20.0f);
	EXPECT_EQ(Secondary.m_CharCount, 31);
	EXPECT_EQ(Secondary.m_GlyphCount, 17);
	EXPECT_TRUE(Secondary.m_TrackLineRanges);
	EXPECT_TRUE(Secondary.m_CalculateVisualBoundingBox);
	EXPECT_EQ(Secondary.m_Flags, 0);
	EXPECT_TRUE(Secondary.m_vColorSplits.empty());
}

TEST(ExChatTextLayout, TranslationSizeDefaultsAndConfigurationLimits)
{
	EXPECT_FLOAT_EQ(ExChatTranslationFontSize(10.0f, 80), 8.0f);
	EXPECT_FLOAT_EQ(ExChatTranslationFontSize(10.0f, 50), 5.0f);
	EXPECT_FLOAT_EQ(ExChatTranslationFontSize(10.0f, 100), 10.0f);
	EXPECT_FLOAT_EQ(ExChatTranslationFontSize(10.0f, -10), 5.0f);
	EXPECT_FLOAT_EQ(ExChatTranslationFontSize(10.0f, 300), 10.0f);
}

TEST(ExChatTextLayout, UntranslatedHeightUsesOnlyItsOwnLineMetrics)
{
	CTextCursor Cursor;
	Cursor.SetPosition(vec2(5.0f, 100.0f));
	Cursor.m_LineCount = 2;
	Cursor.m_AlignedFontSize = 10.0f;
	Cursor.m_AlignedLineSpacing = 1.0f;
	EXPECT_FLOAT_EQ(ExChatTextBlockBottom(Cursor), 22.0f);
	Cursor.m_HasVisualBoundingBox = true;
	Cursor.m_VisualBottom = 126.0f;
	EXPECT_FLOAT_EQ(ExChatTextBlockBottom(Cursor), 26.0f);
}

TEST(ExChatTextLayout, LongPrefixRetainsHalfWidthForWrappedBody)
{
	CTextCursor Cursor;
	Cursor.SetPosition(vec2(20.0f, 50.0f));
	Cursor.m_X = 219.0f;
	Cursor.m_LineWidth = 200.0f;
	Cursor.m_LongestLineWidth = 199.0f;
	ExChatApplyMessageIndent(Cursor);
	EXPECT_FLOAT_EQ(Cursor.m_StartX, 120.0f);
	EXPECT_FLOAT_EQ(Cursor.m_LineWidth, 100.0f);
	EXPECT_FLOAT_EQ(Cursor.m_StartX + Cursor.m_LineWidth, 220.0f);
	EXPECT_FLOAT_EQ(Cursor.m_X, 219.0f);
}

TEST(ExChatTextLayout, WrappedPrefixUsesCurrentLineRatherThanLongestLine)
{
	CTextCursor Cursor;
	Cursor.SetPosition(vec2(20.0f, 50.0f));
	Cursor.m_X = 50.0f;
	Cursor.m_Y = 62.0f;
	Cursor.m_LineWidth = 200.0f;
	Cursor.m_LongestLineWidth = 198.0f;
	Cursor.m_LineCount = 2;
	Cursor.m_CharCount = 33;
	ExChatApplyMessageIndent(Cursor);
	EXPECT_FLOAT_EQ(Cursor.m_StartX, 50.0f);
	EXPECT_FLOAT_EQ(Cursor.m_LineWidth, 170.0f);
	EXPECT_FLOAT_EQ(Cursor.m_Y, 62.0f);
	EXPECT_EQ(Cursor.m_LineCount, 2);
	EXPECT_EQ(Cursor.m_CharCount, 33);
}

TEST(ExChatTextLayout, ShortPrefixPreservesExistingIndent)
{
	CTextCursor Cursor;
	Cursor.SetPosition(vec2(5.0f, 50.0f));
	Cursor.m_X = 35.0f;
	Cursor.m_LineWidth = 200.0f;
	ExChatApplyMessageIndent(Cursor);
	EXPECT_FLOAT_EQ(Cursor.m_StartX, 35.0f);
	EXPECT_FLOAT_EQ(Cursor.m_LineWidth, 170.0f);
}

TEST(ExChatTextLayout, PrefixEndingWithNewlineLeavesFullBodyWidth)
{
	CTextCursor Cursor;
	Cursor.SetPosition(vec2(5.0f, 50.0f));
	Cursor.m_LineWidth = 200.0f;
	Cursor.m_LongestLineWidth = 195.0f;
	ExChatApplyMessageIndent(Cursor);
	EXPECT_FLOAT_EQ(Cursor.m_StartX, 5.0f);
	EXPECT_FLOAT_EQ(Cursor.m_LineWidth, 200.0f);
}

TEST(ExChatTextLayout, UnboundedLineRemainsUnbounded)
{
	CTextCursor Cursor;
	Cursor.SetPosition(vec2(5.0f, 50.0f));
	Cursor.m_X = 35.0f;
	ExChatApplyMessageIndent(Cursor);
	EXPECT_FLOAT_EQ(Cursor.m_StartX, 5.0f);
	EXPECT_FLOAT_EQ(Cursor.m_LineWidth, -1.0f);
}

TEST(ExChatTextLayout, LongPrefixBackgroundFitsActualTextEdges)
{
	CTextCursor Prefix;
	Prefix.SetPosition(vec2(20.0f, 50.0f));
	Prefix.m_X = 219.0f;
	Prefix.m_LineWidth = 200.0f;
	Prefix.m_LongestLineWidth = 199.0f;
	CTextCursor Body = Prefix;
	ExChatApplyMessageIndent(Body);
	Body.m_LongestLineWidth = 100.0f;
	EXPECT_FLOAT_EQ(ExChatIndentedContentWidth(Prefix, Body), 200.0f);
}

TEST(ExChatTextLayout, ShortPrefixBackgroundIncludesIndentedBody)
{
	CTextCursor Prefix;
	Prefix.SetPosition(vec2(20.0f, 50.0f));
	Prefix.m_X = 50.0f;
	Prefix.m_LineWidth = 200.0f;
	Prefix.m_LongestLineWidth = 30.0f;
	CTextCursor Body = Prefix;
	ExChatApplyMessageIndent(Body);
	Body.m_LongestLineWidth = 90.0f;
	EXPECT_FLOAT_EQ(ExChatIndentedContentWidth(Prefix, Body), 120.0f);
}

TEST(ExChatTextLayout, MergedShortMessageFitsAfterNamesWithoutChangingPrefix)
{
	CTextCursor Prefix;
	Prefix.SetPosition(vec2(20.0f, 50.0f));
	Prefix.m_X = 150.0f;
	Prefix.m_LineWidth = 200.0f;
	Prefix.m_CharCount = 24;
	EXPECT_TRUE(ExChatMergedMessageFitsInline(Prefix, [](CTextCursor &Cursor) {
		EXPECT_FLOAT_EQ(Cursor.m_X, 150.0f);
		EXPECT_EQ(Cursor.m_Flags & TEXTFLAG_RENDER, 0);
		Cursor.m_X += 55.0f;
		Cursor.m_CharCount += 8;
	}));
	EXPECT_FLOAT_EQ(Prefix.m_X, 150.0f);
	EXPECT_EQ(Prefix.m_CharCount, 24);
	EXPECT_EQ(Prefix.m_LineCount, 1);
}

TEST(ExChatTextLayout, MergedMessageAcceptsExactRightEdgeAndRejectsOverflow)
{
	CTextCursor Prefix;
	Prefix.SetPosition(vec2(20.0f, 50.0f));
	Prefix.m_X = 180.0f;
	Prefix.m_LineWidth = 200.0f;
	EXPECT_TRUE(ExChatMergedMessageFitsInline(Prefix, [](CTextCursor &Cursor) { Cursor.m_X += 40.0f; }));
	EXPECT_FALSE(ExChatMergedMessageFitsInline(Prefix, [](CTextCursor &Cursor) { Cursor.m_X += 40.25f; }));
}

TEST(ExChatTextLayout, WrappedMergedNamesKeepMessageOnSeparateLine)
{
	CTextCursor Prefix;
	Prefix.m_LineCount = 2;
	bool Measured = false;
	EXPECT_FALSE(ExChatMergedMessageFitsInline(Prefix, [&](CTextCursor &) { Measured = true; }));
	EXPECT_FALSE(Measured);
}

TEST(ExChatTextLayout, MergedMessageThatWrapsKeepsSeparateLine)
{
	CTextCursor Prefix;
	Prefix.SetPosition(vec2(20.0f, 50.0f));
	Prefix.m_X = 180.0f;
	Prefix.m_LineWidth = 200.0f;
	EXPECT_FALSE(ExChatMergedMessageFitsInline(Prefix, [](CTextCursor &Cursor) {
		Cursor.m_LineCount = 2;
		Cursor.m_X = 65.0f;
	}));
}

TEST(ExChatTextLayout, UnboundedMergedMessageCanStayInline)
{
	CTextCursor Prefix;
	Prefix.m_X = 180.0f;
	EXPECT_TRUE(ExChatMergedMessageFitsInline(Prefix, [](CTextCursor &Cursor) { Cursor.m_X += 400.0f; }));
}

TEST(ExChatTextLayout, MergedInlineBodyKeepsPositionAndFirstAuthorIndent)
{
	CTextCursor Cursor;
	Cursor.SetPosition(vec2(20.0f, 50.0f));
	Cursor.m_X = 150.0f;
	Cursor.m_LineWidth = 200.0f;
	Cursor.m_CharCount = 24;
	ExChatApplyMergedMessageIndent(Cursor, 45.0f);
	EXPECT_FLOAT_EQ(Cursor.m_X, 150.0f);
	EXPECT_FLOAT_EQ(Cursor.m_Y, 50.0f);
	EXPECT_FLOAT_EQ(Cursor.m_StartX, 65.0f);
	EXPECT_FLOAT_EQ(Cursor.m_LineWidth, 155.0f);
	EXPECT_EQ(Cursor.m_LineCount, 1);
	EXPECT_EQ(Cursor.m_CharCount, 24);
}

TEST(ExChatTextLayout, MergedBodyStartsAndWrapsAfterFirstAuthorPrefix)
{
	CTextCursor Cursor;
	Cursor.SetPosition(vec2(20.0f, 50.0f));
	Cursor.m_Y = 74.0f;
	Cursor.m_LineWidth = 200.0f;
	Cursor.m_LongestLineWidth = 190.0f;
	Cursor.m_LineCount = 3;
	Cursor.m_CharCount = 43;
	Cursor.m_GlyphCount = 38;
	ExChatApplyMergedMessageIndent(Cursor, 45.0f);
	EXPECT_FLOAT_EQ(Cursor.m_X, 65.0f);
	EXPECT_FLOAT_EQ(Cursor.m_StartX, 65.0f);
	EXPECT_FLOAT_EQ(Cursor.m_LineWidth, 155.0f);
	EXPECT_FLOAT_EQ(Cursor.m_StartX + Cursor.m_LineWidth, 220.0f);
	EXPECT_FLOAT_EQ(Cursor.m_Y, 74.0f);
	EXPECT_EQ(Cursor.m_LineCount, 3);
	EXPECT_EQ(Cursor.m_CharCount, 43);
	EXPECT_EQ(Cursor.m_GlyphCount, 38);
}

TEST(ExChatTextLayout, MergedLongFirstAuthorRetainsHalfWidthForBody)
{
	CTextCursor Cursor;
	Cursor.SetPosition(vec2(20.0f, 50.0f));
	Cursor.m_LineWidth = 200.0f;
	ExChatApplyMergedMessageIndent(Cursor, 250.0f);
	EXPECT_FLOAT_EQ(Cursor.m_X, 120.0f);
	EXPECT_FLOAT_EQ(Cursor.m_StartX, 120.0f);
	EXPECT_FLOAT_EQ(Cursor.m_LineWidth, 100.0f);
}

TEST(ExChatTextLayout, MergedTranslationKeepsFirstAuthorIndent)
{
	CTextCursor Original;
	Original.SetPosition(vec2(20.0f, 50.0f));
	Original.m_LineWidth = 200.0f;
	ExChatApplyMergedMessageIndent(Original, 45.0f);
	const CTextCursor Translation = ExChatSecondaryCursor(Original, 8.0f, 36.0f);
	EXPECT_FLOAT_EQ(Translation.m_X, 65.0f);
	EXPECT_FLOAT_EQ(Translation.m_StartX, 65.0f);
	EXPECT_FLOAT_EQ(Translation.m_LineWidth, 155.0f);
	EXPECT_FLOAT_EQ(Translation.m_StartY, 86.0f);
}

TEST(ExChatTextLayout, InlineMergedTranslationKeepsFirstAuthorIndent)
{
	CTextCursor Original;
	Original.SetPosition(vec2(20.0f, 50.0f));
	Original.m_X = 150.0f;
	Original.m_LineWidth = 200.0f;
	ExChatApplyMergedMessageIndent(Original, 45.0f);
	const CTextCursor Translation = ExChatSecondaryCursor(Original, 8.0f, 12.0f);
	EXPECT_FLOAT_EQ(Original.m_X, 150.0f);
	EXPECT_FLOAT_EQ(Translation.m_X, 65.0f);
	EXPECT_FLOAT_EQ(Translation.m_LineWidth, 155.0f);
	EXPECT_FLOAT_EQ(Translation.m_StartY, 62.0f);
}

TEST(ExChatTextLayout, MergedBackgroundIncludesFirstAuthorIndentAndBodyWidth)
{
	CTextCursor Prefix;
	Prefix.SetPosition(vec2(20.0f, 50.0f));
	Prefix.m_LineWidth = 200.0f;
	Prefix.m_LongestLineWidth = 130.0f;
	CTextCursor Body = Prefix;
	ExChatApplyMergedMessageIndent(Body, 45.0f);
	Body.m_LongestLineWidth = 155.0f;
	EXPECT_FLOAT_EQ(ExChatIndentedContentWidth(Prefix, Body), 200.0f);
}

TEST(ExChatTextLayout, IncomingTranslationIsPrimaryAndNetworkOriginalIsSecondary)
{
	const auto Blocks = ExChatTranslationTextBlocks("network original", "translation", false);
	EXPECT_STREQ(Blocks.m_pPrimary, "translation");
	EXPECT_STREQ(Blocks.m_pSecondary, "network original");
	EXPECT_FALSE(Blocks.m_PrimaryIsNetworkText);
}

TEST(ExChatTextLayout, OutgoingEchoKeepsTranslationPrimaryAndLocalOriginalSecondary)
{
	const auto Blocks = ExChatTranslationTextBlocks("network translation", "local original", true);
	EXPECT_STREQ(Blocks.m_pPrimary, "network translation");
	EXPECT_STREQ(Blocks.m_pSecondary, "local original");
	EXPECT_TRUE(Blocks.m_PrimaryIsNetworkText);
}

TEST(ExChatTextLayout, HiddenOriginalKeepsTranslationAsPrimaryForBothDirections)
{
	const auto Incoming = ExChatTranslationTextBlocks("network original", "translation", false, false);
	EXPECT_STREQ(Incoming.m_pPrimary, "translation");
	EXPECT_EQ(Incoming.m_pSecondary, nullptr);
	EXPECT_FALSE(Incoming.m_PrimaryIsNetworkText);

	const auto Outgoing = ExChatTranslationTextBlocks("network translation", "local original", true, false);
	EXPECT_STREQ(Outgoing.m_pPrimary, "network translation");
	EXPECT_EQ(Outgoing.m_pSecondary, nullptr);
	EXPECT_TRUE(Outgoing.m_PrimaryIsNetworkText);
}

TEST(ExChatTextLayout, WordFilterKeepsUnmatchedLocalOriginalVisible)
{
	EXPECT_EQ(ExChatTranslationDisplayText("hello world", false, true), "hello world");
}

TEST(ExChatTextLayout, HiddenMessageSuppressesLocalOriginal)
{
	EXPECT_TRUE(ExChatTranslationDisplayText("hello world", true, false).empty());
	EXPECT_TRUE(ExChatTranslationDisplayText("hello world", true, true).empty());
}

TEST(ExChatTextLayout, WordFilterMasksLocalOriginalWithoutChangingStoredText)
{
	ExStreamerWordFilter::SetAdditionalWords({"exprivateword"});
	const std::string Original = "hello exprivateword world";
	EXPECT_EQ(ExChatTranslationDisplayText(Original, false, true), "hello *** world");
	EXPECT_EQ(ExChatTranslationDisplayText(Original, false, false), Original);
	EXPECT_EQ(Original, "hello exprivateword world");
	ExStreamerWordFilter::SetAdditionalWords({});
}
