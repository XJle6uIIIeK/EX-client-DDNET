#include <game/client/components/exclient/nameplate_layout.h>
#include <game/client/components/exclient/ex_title_badge.h>

#include <gtest/gtest.h>

#include <array>

namespace
{
	class CPartLayout : public CExNameplatePartLayout
	{
	public:
		CPartLayout() :
			CExNameplatePartLayout(vec2(5.0f, 5.0f))
		{
			m_Size = vec2(80.0f, 28.0f);
		}
		void SetEnabled(bool Enabled) { m_Visible = Enabled; }
		void SetPrivacyHidden(bool Hidden) { m_HiddenForPrivacy = Hidden; }
		void SetSize(vec2 Size) { m_Size = Size; }
		void SetShiftOnInvis(bool Shift) { m_ShiftOnInvis = Shift; }
		void SetReserveLineHeight(bool Reserve) { m_ReserveLineHeight = Reserve; }
		void SetReserveBubbleTop(bool Reserve) { m_ReserveBubbleTop = Reserve; }
	};
}

TEST(ExNameplatePartLayout, DirectionBubbleTopStaysStableWhenKeyIsReleased)
{
	CPartLayout Part;
	Part.SetReserveBubbleTop(true);
	Part.SetShiftOnInvis(true);
	const float PressedTop = Part.BubbleTop(100.0f, 33.0f);
	Part.SetEnabled(false);
	EXPECT_FLOAT_EQ(Part.BubbleTop(100.0f, 33.0f), PressedTop);
	Part.SetShiftOnInvis(false);
	EXPECT_EQ(Part.BubbleTop(100.0f, 33.0f), std::numeric_limits<float>::infinity());
}

TEST(ExNameplatePartLayout, PrivacyHiddenContentKeepsMeasuredSpaceWithoutDrawing)
{
	CPartLayout Part;
	ASSERT_TRUE(Part.Visible());
	const vec2 Before = Part.LayoutSize();
	Part.SetPrivacyHidden(true);
	EXPECT_FALSE(Part.Visible());
	EXPECT_TRUE(Part.HasLayout());
	EXPECT_TRUE(Part.ShiftOnInvis());
	EXPECT_EQ(Part.LayoutSize(), Before);
}

TEST(ExNameplatePartLayout, DisabledContentDoesNotLeavePrivacyPlaceholder)
{
	CPartLayout Part;
	Part.SetPrivacyHidden(true);
	Part.SetEnabled(false);
	EXPECT_FALSE(Part.Visible());
	EXPECT_FALSE(Part.HasLayout());
	EXPECT_FALSE(Part.ShiftOnInvis());
	EXPECT_EQ(Part.LayoutSize(), vec2(0.0f, 0.0f));
}

TEST(ExNameplatePartLayout, HiddenContentUsesCurrentSizeAfterFirstAppearanceOrResize)
{
	CPartLayout Part;
	Part.SetPrivacyHidden(true);
	EXPECT_EQ(Part.LayoutSize(), vec2(85.0f, 33.0f));
	Part.SetSize(vec2(120.0f, 42.0f));
	EXPECT_FALSE(Part.Visible());
	EXPECT_EQ(Part.LayoutSize(), vec2(125.0f, 47.0f));
}

TEST(ExNameplatePartLayout, RepeatedPrivacyChangesRestoreDrawingWithoutChangingSpace)
{
	CPartLayout Part;
	const vec2 Before = Part.LayoutSize();
	for(int Toggle = 0; Toggle < 4; ++Toggle)
	{
		Part.SetPrivacyHidden(true);
		EXPECT_FALSE(Part.Visible());
		EXPECT_EQ(Part.LayoutSize(), Before);
		Part.SetPrivacyHidden(false);
		EXPECT_TRUE(Part.Visible());
		EXPECT_EQ(Part.LayoutSize(), Before);
	}
}

TEST(ExNameplatePartLayout, InactiveDirectionKeepsHorizontalAndVerticalSpace)
{
	CPartLayout Part;
	Part.SetEnabled(false);
	Part.SetShiftOnInvis(true);
	EXPECT_FALSE(Part.Visible());
	EXPECT_TRUE(Part.HasLayout());
	EXPECT_TRUE(Part.ShiftOnInvis());
	EXPECT_EQ(Part.LayoutSize(), vec2(85.0f, 33.0f));
}

TEST(ExNameplatePartLayout, HookPlaceholderReservesOnlyVerticalSpace)
{
	CPartLayout Part;
	Part.SetEnabled(false);
	Part.SetReserveLineHeight(true);
	EXPECT_FALSE(Part.Visible());
	EXPECT_TRUE(Part.HasLayout());
	EXPECT_FALSE(Part.ShiftOnInvis());
	EXPECT_EQ(Part.LayoutSize(), vec2(0.0f, 33.0f));
}

TEST(ExNameplateLines, MultilineClanUsesTheWidestLineAndStacksOnlyOccupiedHeights)
{
	CExNameplateLines Layout;
	Layout.AddLine(ENameplateCoreRow::CLAN, 2);
	Layout.AddLine(ENameplateCoreRow::CLAN, 3);
	Layout.AddLine(ENameplateCoreRow::CLAN, 4);
	Layout.AddLine(ENameplateCoreRow::HOOK, 5);
	std::array<CPartLayout, 5> aParts;
	aParts[0].SetSize(vec2(14, 10));
	aParts[1].SetSize(vec2(19, 18));
	aParts[1].SetPrivacyHidden(true);
	aParts[2].SetEnabled(false);
	aParts[3].SetSize(vec2(60, 9));
	aParts[4].SetEnabled(false);
	aParts[4].SetReserveLineHeight(true);
	std::array<int, 5> aVisits{};
	Layout.Update([&](size_t Index) {
		++aVisits[Index];
		return aParts[Index].LayoutSize();
	});

	ASSERT_EQ(Layout.Lines().size(), 4u);
	EXPECT_EQ(Layout.Lines()[0].m_Size, vec2(43, 23));
	EXPECT_EQ(Layout.Lines()[1].m_Size, vec2(0, 0));
	EXPECT_FLOAT_EQ(Layout.Lines()[2].m_OffsetY, -23.0f);
	EXPECT_EQ(Layout.Sizes()[static_cast<size_t>(ENameplateCoreRow::CLAN)], vec2(65, 37));
	EXPECT_EQ(Layout.Sizes()[static_cast<size_t>(ENameplateCoreRow::HOOK)], vec2(0, 33));
	EXPECT_FLOAT_EQ(Layout.Lines()[3].m_OffsetY, 0.0f);
	for(int Count : aVisits)
		EXPECT_EQ(Count, 1);
}

TEST(ExNameplateLines, HiddenOrResizedPartsDoNotLeaveOldOffsetsOnTheNextUpdate)
{
	CExNameplateLines Layout;
	Layout.AddLine(ENameplateCoreRow::CLAN, 1);
	Layout.AddLine(ENameplateCoreRow::CLAN, 2);
	std::array<CPartLayout, 2> aParts;
	const auto Measure = [&](size_t Index) { return aParts[Index].LayoutSize(); };
	Layout.Update(Measure);
	const size_t Clan = static_cast<size_t>(ENameplateCoreRow::CLAN);
	EXPECT_EQ(Layout.Sizes()[Clan], vec2(85, 66));
	aParts[0].SetEnabled(false);
	aParts[1].SetSize(vec2(10, 15));
	Layout.Update(Measure);
	EXPECT_EQ(Layout.Sizes()[Clan], vec2(15, 20));
	EXPECT_FLOAT_EQ(Layout.Lines()[1].m_OffsetY, 0.0f);
	aParts[0].SetEnabled(true);
	Layout.Update(Measure);
	EXPECT_EQ(Layout.Sizes()[Clan], vec2(85, 53));
	EXPECT_FLOAT_EQ(Layout.Lines()[1].m_OffsetY, -33.0f);
}

TEST(ExNameplateCoreLayout, DirectionBaselineDoesNotFollowHookHeightChanges)
{
	std::array<float, kNameplateCoreRowCount> Heights{24, 16, 43, 12, 57, 57, 57};
	const size_t Hook = static_cast<size_t>(ENameplateCoreRow::HOOK);
	const auto aOriginalBaselines = ExNameplateCoreRowBaselines(Heights);
	for(float HookHeight : {0.0f, 24.0f, 43.0f, 100.0f})
	{
		SCOPED_TRACE(HookHeight);
		Heights[Hook] = HookHeight;
		const auto aBaselines = ExNameplateCoreRowBaselines(Heights);
		for(const auto Row : {ENameplateCoreRow::KEYS_LEFT, ENameplateCoreRow::KEYS_UP, ENameplateCoreRow::KEYS_RIGHT})
		{
			const size_t Index = static_cast<size_t>(Row);
			SCOPED_TRACE(Index);
			EXPECT_FLOAT_EQ(aBaselines[Index], aOriginalBaselines[Index]);
		}
	}
}

TEST(ExNameplateCoreLayout, PreviewReservationIsStableAcrossHookAndDirectionSizeChanges)
{
	std::array<float, kNameplateCoreRowCount> Heights{24, 16, 43, 12, 57, 57, 57};
	const float Reserved = ExNameplatePreviewContentSpan(Heights);
	for(float HookHeight : {0.0f, 24.0f, 43.0f, 100.0f})
		for(float DirectionHeight : {0.0f, 38.0f, 57.0f, 150.0f})
		{
			SCOPED_TRACE(HookHeight);
			SCOPED_TRACE(DirectionHeight);
			Heights[static_cast<size_t>(ENameplateCoreRow::HOOK)] = HookHeight;
			for(const auto Row : {ENameplateCoreRow::KEYS_LEFT, ENameplateCoreRow::KEYS_UP, ENameplateCoreRow::KEYS_RIGHT})
				Heights[static_cast<size_t>(Row)] = DirectionHeight;
			EXPECT_FLOAT_EQ(ExNameplatePreviewContentSpan(Heights), Reserved);
		}
	Heights[static_cast<size_t>(ENameplateCoreRow::NAME)] += 20.0f;
	EXPECT_GT(ExNameplatePreviewContentSpan(Heights), Reserved);
}

TEST(ExNameplatePartLayout, VisibleTopFollowsTheRenderedLineCenter)
{
	CPartLayout Part;
	EXPECT_FLOAT_EQ(Part.VisibleTop(100.0f, 33.0f), 69.5f);
	// 同行有更高的部件时，文字依旧按整行高度居中。
	EXPECT_FLOAT_EQ(Part.VisibleTop(100.0f, 60.0f), 56.0f);
}

TEST(ExNameplatePartLayout, MovingTheRowMovesItsVisibleTopByTheSameDistance)
{
	CPartLayout Part;
	const float OriginalTop = Part.VisibleTop(100.0f, 33.0f);
	EXPECT_FLOAT_EQ(Part.VisibleTop(140.0f, 33.0f), OriginalTop + 40.0f);
	EXPECT_FLOAT_EQ(Part.VisibleTop(80.0f, 33.0f), OriginalTop - 20.0f);
}

TEST(ExNameplatePartLayout, HiddenPlaceholdersDoNotRaiseTheVisibleTop)
{
	CPartLayout Part;
	Part.SetPrivacyHidden(true);
	EXPECT_EQ(Part.VisibleTop(100.0f, 33.0f), std::numeric_limits<float>::infinity());
	Part.SetPrivacyHidden(false);
	Part.SetEnabled(false);
	Part.SetReserveLineHeight(true);
	EXPECT_TRUE(Part.HasLayout());
	EXPECT_EQ(Part.VisibleTop(100.0f, 33.0f), std::numeric_limits<float>::infinity());
	Part.SetEnabled(true);
	EXPECT_FLOAT_EQ(Part.VisibleTop(100.0f, 33.0f), 69.5f);
}

namespace
{
	std::array<vec2, kNameplateCoreRowCount> NameplateKeyLayoutSizes(float IconSize = 18.0f)
	{
		std::array<vec2, kNameplateCoreRowCount> aSizes{};
		aSizes[static_cast<size_t>(ENameplateCoreRow::NAME)] = vec2(100.0f, 20.0f);
		aSizes[static_cast<size_t>(ENameplateCoreRow::HOOK)] = vec2(0.0f, 29.0f);
		// 方向键与卡键的高亮块与强弱钩同尺寸：图标 + 5px 留白。
		for(const auto Row : {ENameplateCoreRow::KEYS_LEFT, ENameplateCoreRow::KEYS_UP, ENameplateCoreRow::KEYS_RIGHT})
			aSizes[static_cast<size_t>(Row)] = vec2(IconSize + 5.0f, IconSize + 5.0f);
		aSizes[static_cast<size_t>(ENameplateCoreRow::WATER_HAMMER)] = vec2(IconSize + 5.0f, IconSize + 5.0f);
		aSizes[static_cast<size_t>(ENameplateCoreRow::WATER_HOOK)] = vec2(IconSize + 5.0f, IconSize + 5.0f);
		return aSizes;
	}
}

TEST(ExNameplateKeyLayout, DefaultsKeepDirectionKeysSideBySideOnOneBaseline)
{
	const auto aPositions = ExNameplateCoreRowPositions(NameplateKeyLayoutSizes());
	EXPECT_EQ(aPositions[static_cast<size_t>(ENameplateCoreRow::KEYS_LEFT)], vec2(-23.0f, -49.0f));
	EXPECT_EQ(aPositions[static_cast<size_t>(ENameplateCoreRow::KEYS_UP)], vec2(0.0f, -49.0f));
	EXPECT_EQ(aPositions[static_cast<size_t>(ENameplateCoreRow::KEYS_RIGHT)], vec2(23.0f, -49.0f));
	EXPECT_EQ(aPositions[static_cast<size_t>(ENameplateCoreRow::WATER_HAMMER)], vec2(-46.0f, -49.0f));
	EXPECT_EQ(aPositions[static_cast<size_t>(ENameplateCoreRow::WATER_HOOK)], vec2(46.0f, -49.0f));
}

TEST(ExNameplateIdentityLayout, TitleDefaultsAboveNameAndBothOffsetsAreIndependent)
{
	constexpr size_t Name = static_cast<size_t>(ENameplateCoreRow::NAME);
	constexpr size_t Title = static_cast<size_t>(ENameplateCoreRow::TITLE);
	constexpr size_t Clan = static_cast<size_t>(ENameplateCoreRow::CLAN);
	auto aSizes = NameplateKeyLayoutSizes();
	aSizes[Title] = vec2(72.0f, 16.0f);
	aSizes[Clan] = vec2(80.0f, 18.0f);
	const auto aDefaults = ExNameplateCoreRowPositions(aSizes);
	EXPECT_EQ(aDefaults[Name], vec2(0.0f, 0.0f));
	EXPECT_EQ(aDefaults[Title], vec2(0.0f, -20.0f));
	EXPECT_EQ(aDefaults[Clan], vec2(0.0f, -36.0f));

	std::array<vec2, kNameplateCoreRowCount> aOffsets{};
	aOffsets[Title] = vec2(24.0f, -8.0f);
	const auto aTitleMoved = ExNameplateCoreRowPositions(aSizes, aOffsets);
	EXPECT_EQ(aTitleMoved[Title], vec2(24.0f, -28.0f));
	EXPECT_EQ(aTitleMoved[Name], aDefaults[Name]);
	EXPECT_EQ(aTitleMoved[Clan], aDefaults[Clan]);

	aOffsets[Name] = vec2(-16.0f, 12.0f);
	const auto aBothMoved = ExNameplateCoreRowPositions(aSizes, aOffsets);
	EXPECT_EQ(aBothMoved[Name], vec2(-16.0f, 12.0f));
	EXPECT_EQ(aBothMoved[Title], aTitleMoved[Title]);
	EXPECT_EQ(aBothMoved[Clan], aDefaults[Clan]);
}

TEST(ExNameplateIdentityLayout, HiddenNamesDoNotGainAnEmptyTitleRow)
{
	EXPECT_FALSE(ExReserveNameplateTitleRow(false, true, true));
	EXPECT_FALSE(ExReserveNameplateTitleRow(true, false, false));
	EXPECT_TRUE(ExReserveNameplateTitleRow(true, false, true));
	EXPECT_TRUE(ExReserveNameplateTitleRow(true, true, false));
}

TEST(ExNameplateIdentityLayout, RemovingTitleLeavesOtherDraggedRowsAndPreviewHeightInPlace)
{
	constexpr size_t Title = static_cast<size_t>(ENameplateCoreRow::TITLE);
	std::array<vec2, kNameplateCoreRowCount> aOffsets{};
	aOffsets[static_cast<size_t>(ENameplateCoreRow::CLAN)] = vec2(-6.0f, 55.0f);
	aOffsets[static_cast<size_t>(ENameplateCoreRow::KEYS_UP)] = vec2(4.0f, 40.0f);
	for(const int Scale : {50, 100, 200})
	{
		for(const bool Wave : {false, true})
		{
			CPartLayout Part;
			Part.SetReserveLineHeight(ExReserveNameplateTitleRow(true, true, true));
			auto aSizes = NameplateKeyLayoutSizes();
			std::array<float, kNameplateCoreRowCount> aHeights{};
			for(size_t i = 0; i < aHeights.size(); ++i)
				aHeights[i] = aSizes[i].y;
			Part.SetSize(ExNameplateTitleSlot(30.0f, Scale, Wave, 90.0f));
			aSizes[Title] = Part.LayoutSize();
			aHeights[Title] = aSizes[Title].y;
			const auto WithTitle = ExNameplateCoreRowPositions(aSizes, aOffsets);
			const float Span = ExNameplatePreviewContentSpan(aHeights);
			Part.SetEnabled(false);
			Part.SetSize(ExNameplateTitleSlot(30.0f, Scale, Wave, 0.0f));
			aSizes[Title] = Part.LayoutSize();
			aHeights[Title] = aSizes[Title].y;
			EXPECT_FALSE(Part.Visible());
			EXPECT_FLOAT_EQ(aSizes[Title].x, 0.0f);
			EXPECT_GE(aSizes[Title].y, ExNameplateTitleHeight(30.0f, Scale));
			EXPECT_EQ(ExNameplateCoreRowPositions(aSizes, aOffsets), WithTitle);
			EXPECT_FLOAT_EQ(ExNameplatePreviewContentSpan(aHeights), Span);
		}
	}
}

TEST(ExNameplateKeyLayout, MovingEachInputOnlyChangesItsOwnPosition)
{
	const auto aSizes = NameplateKeyLayoutSizes();
	const auto aOriginal = ExNameplateCoreRowPositions(aSizes);
	for(const auto Target : {ENameplateCoreRow::KEYS_LEFT, ENameplateCoreRow::KEYS_UP, ENameplateCoreRow::KEYS_RIGHT, ENameplateCoreRow::WATER_HAMMER, ENameplateCoreRow::WATER_HOOK})
	{
		SCOPED_TRACE(static_cast<size_t>(Target));
		std::array<vec2, kNameplateCoreRowCount> aOffsets{};
		aOffsets[static_cast<size_t>(Target)] = vec2(30.0f, -15.0f);
		const auto aMoved = ExNameplateCoreRowPositions(aSizes, aOffsets);
		for(size_t Row = 0; Row < aMoved.size(); ++Row)
		{
			if(Row == static_cast<size_t>(Target))
				EXPECT_EQ(aMoved[Row], aOriginal[Row] + vec2(30.0f, -15.0f));
			else
				EXPECT_EQ(aMoved[Row], aOriginal[Row]);
		}
	}
}

TEST(ExNameplateKeyLayout, ClearingIndependentOffsetsRestoresDefaultPositions)
{
	const auto aSizes = NameplateKeyLayoutSizes();
	std::array<vec2, kNameplateCoreRowCount> aOffsets{};
	aOffsets[static_cast<size_t>(ENameplateCoreRow::WATER_HAMMER)] = vec2(100.0f, -30.0f);
	aOffsets[static_cast<size_t>(ENameplateCoreRow::WATER_HOOK)] = vec2(-75.0f, 40.0f);
	const auto aMoved = ExNameplateCoreRowPositions(aSizes, aOffsets);
	EXPECT_EQ(aMoved[static_cast<size_t>(ENameplateCoreRow::WATER_HAMMER)], vec2(54.0f, -79.0f));
	EXPECT_EQ(aMoved[static_cast<size_t>(ENameplateCoreRow::WATER_HOOK)], vec2(-29.0f, -9.0f));
	aOffsets = {};
	EXPECT_EQ(ExNameplateCoreRowPositions(aSizes, aOffsets), ExNameplateCoreRowPositions(aSizes));
}

TEST(ExNameplateKeyLayout, LargerKeyIconsKeepTheSameVerticalBaseline)
{
	const auto aSmall = ExNameplateCoreRowPositions(NameplateKeyLayoutSizes(10.0f));
	const auto aLarge = ExNameplateCoreRowPositions(NameplateKeyLayoutSizes(38.0f));
	EXPECT_EQ(aSmall[static_cast<size_t>(ENameplateCoreRow::WATER_HAMMER)], vec2(-30.0f, -49.0f));
	EXPECT_EQ(aLarge[static_cast<size_t>(ENameplateCoreRow::WATER_HAMMER)], vec2(-86.0f, -49.0f));
	EXPECT_EQ(aSmall[static_cast<size_t>(ENameplateCoreRow::WATER_HOOK)], vec2(30.0f, -49.0f));
	EXPECT_EQ(aLarge[static_cast<size_t>(ENameplateCoreRow::WATER_HOOK)], vec2(86.0f, -49.0f));
}

TEST(ExNameplateKeyLayout, DisabledWaterIconsDoNotMoveOtherRowsOrGrowPreview)
{
	auto aSizes = NameplateKeyLayoutSizes();
	const auto aWithIcons = ExNameplateCoreRowPositions(aSizes);
	std::array<float, kNameplateCoreRowCount> aHeights{};
	for(size_t Row = 0; Row < aSizes.size(); ++Row)
		aHeights[Row] = aSizes[Row].y;
	const float WithIconsSpan = ExNameplatePreviewContentSpan(aHeights);
	for(const auto Row : {ENameplateCoreRow::WATER_HAMMER, ENameplateCoreRow::WATER_HOOK})
	{
		aSizes[static_cast<size_t>(Row)] = vec2(0.0f, 0.0f);
		aHeights[static_cast<size_t>(Row)] = 0.0f;
	}
	const auto aWithoutIcons = ExNameplateCoreRowPositions(aSizes);
	for(size_t Row = 0; Row < kNameplateStackedRowCount; ++Row)
		EXPECT_EQ(aWithoutIcons[Row], aWithIcons[Row]);
	EXPECT_FLOAT_EQ(ExNameplatePreviewContentSpan(aHeights), WithIconsSpan);
}

TEST(ExNameplateKeyLayout, CompactHookSharesKeyCenterWithoutOverlap)
{
	auto Sizes = NameplateKeyLayoutSizes();
	const size_t Hook = static_cast<size_t>(ENameplateCoreRow::HOOK);
	const size_t Up = static_cast<size_t>(ENameplateCoreRow::KEYS_UP);
	const size_t Hammer = static_cast<size_t>(ENameplateCoreRow::WATER_HAMMER);
	EXPECT_FLOAT_EQ(ExCompactNameplatePositions(Sizes)[Up].y, -20.0f);
	Sizes[Hook].x = 26;
	const auto Positions = ExCompactNameplatePositions(Sizes);
	EXPECT_FLOAT_EQ(Positions[Hook].y - Sizes[Hook].y / 2, Positions[Up].y - Sizes[Up].y / 2);
	EXPECT_LT(Positions[Hook].x + Sizes[Hook].x / 2, Positions[Hammer].x - Sizes[Hammer].x / 2);
}
