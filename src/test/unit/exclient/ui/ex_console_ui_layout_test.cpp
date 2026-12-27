#include <game/client/ExUi/ExConsoleUi.h>

#include <gtest/gtest.h>

TEST(ExConsoleUiLayout, WideToolbarKeepsFiltersAndActionsOnOneRow)
{
	const auto Layout = ExConsoleUi::LayoutToolbar(1000.0f, 240.0f, 320.0f);
	EXPECT_FALSE(Layout.m_SplitRows);
	EXPECT_FLOAT_EQ(Layout.m_Height, 26.0f);
	EXPECT_FLOAT_EQ(Layout.m_FilterScale, 1.0f);
	EXPECT_FLOAT_EQ(Layout.m_ActionScale, 1.0f);
	EXPECT_GE(Layout.m_ActionX, 10.0f + 240.0f + 10.0f);
	EXPECT_LE(Layout.m_ActionX + 320.0f, 990.0f);
}

TEST(ExConsoleUiLayout, NarrowToolbarSeparatesActionsFromFilters)
{
	const auto Layout = ExConsoleUi::LayoutToolbar(500.0f, 240.0f, 320.0f);
	EXPECT_TRUE(Layout.m_SplitRows);
	EXPECT_FLOAT_EQ(Layout.m_Height, 52.0f);
	EXPECT_FLOAT_EQ(Layout.m_FilterScale, 1.0f);
	EXPECT_FLOAT_EQ(Layout.m_ActionScale, 1.0f);
	EXPECT_LE(Layout.m_ActionX + 320.0f, 490.0f);
}

TEST(ExConsoleUiLayout, LongTranslationsFitBothRowsWithinViewport)
{
	const auto Layout = ExConsoleUi::LayoutToolbar(300.0f, 480.0f, 640.0f);
	EXPECT_TRUE(Layout.m_SplitRows);
	EXPECT_GT(Layout.m_FilterScale, 0.0f);
	EXPECT_GT(Layout.m_ActionScale, 0.0f);
	EXPECT_LE(10.0f + 480.0f * Layout.m_FilterScale, 290.0f);
	EXPECT_LE(Layout.m_ActionX + 640.0f * Layout.m_ActionScale, 290.0f);
}

TEST(ExConsoleUiLayout, ExportActionsUseOneRowWhenFiltersAreHidden)
{
	const auto Layout = ExConsoleUi::LayoutToolbar(500.0f, 0.0f, 320.0f);
	EXPECT_FALSE(Layout.m_SplitRows);
	EXPECT_FLOAT_EQ(Layout.m_Height, 26.0f);
	EXPECT_LE(Layout.m_ActionX + 320.0f, 490.0f);
}

TEST(ExConsoleUiLayout, HiddenFiltersNeverReserveAnEmptyToolbarRow)
{
	const auto Layout = ExConsoleUi::LayoutToolbar(300.0f, 0.0f, 640.0f);
	EXPECT_FALSE(Layout.m_SplitRows);
	EXPECT_FLOAT_EQ(Layout.m_Height, 26.0f);
	EXPECT_LE(Layout.m_ActionX + 640.0f * Layout.m_ActionScale, 290.0f);
}

TEST(ExConsoleUiLayout, LargerFontsReserveTallerRowsWhenControlsWrap)
{
	const auto Layout = ExConsoleUi::LayoutToolbar(500.0f, 360.0f, 400.0f, 40.0f);
	EXPECT_TRUE(Layout.m_SplitRows);
	EXPECT_FLOAT_EQ(Layout.m_Height, 80.0f);
	EXPECT_LE(Layout.m_ActionX + 400.0f * Layout.m_ActionScale, 490.0f);
}

TEST(ExConsoleUiLayout, AnimatedToolbarKeepsTargetRowCountWhileItemsGrow)
{
	const auto Empty = ExConsoleUi::LayoutToolbarAnimated(500.0f, 240.0f, 320.0f, 0.0f, 0.0f);
	const auto Half = ExConsoleUi::LayoutToolbarAnimated(500.0f, 240.0f, 320.0f, 120.0f, 160.0f);
	const auto Full = ExConsoleUi::LayoutToolbarAnimated(500.0f, 240.0f, 320.0f, 240.0f, 320.0f);
	for(const auto *pLayout : {&Empty, &Half, &Full})
	{
		EXPECT_TRUE(pLayout->m_SplitRows);
		EXPECT_FLOAT_EQ(pLayout->m_Height, 52.0f);
	}
	EXPECT_GT(Empty.m_ActionX, Half.m_ActionX);
	EXPECT_GT(Half.m_ActionX, Full.m_ActionX);
}

TEST(ExConsoleUiLayout, AnimatedToolbarDoesNotReserveAHiddenFilterRow)
{
	const auto Layout = ExConsoleUi::LayoutToolbarAnimated(500.0f, 0.0f, 320.0f, 0.0f, 160.0f);
	EXPECT_FALSE(Layout.m_SplitRows);
	EXPECT_FLOAT_EQ(Layout.m_Height, 26.0f);
}

TEST(ExConsoleUiLayout, AnimatedCrossfadeKeepsFadingGroupsFromOverlapping)
{
	// 筛选已退出目标集合但仍在淡出，导出动作同时进场：两组都单独放得下，
	// 但按旧逻辑会叠在同一段横向空间里。
	const auto Layout = ExConsoleUi::LayoutToolbarAnimated(500.0f, 0.0f, 320.0f, 220.0f, 300.0f);
	EXPECT_FALSE(Layout.m_SplitRows);
	const float FilterRight = 10.0f + 220.0f * Layout.m_FilterScale;
	const float ActionRight = Layout.m_ActionX + 300.0f * Layout.m_ActionScale;
	EXPECT_GE(Layout.m_ActionX, FilterRight + 10.0f - 0.001f);
	EXPECT_LE(FilterRight, 490.0f);
	EXPECT_LE(ActionRight, 490.0f);
}

TEST(ExConsoleUiLayout, AnimatedCrossfadeReservesGapWhenOnlyButtonWidthsFit)
{
	const auto Layout = ExConsoleUi::LayoutToolbarAnimated(500.0f, 0.0f, 320.0f, 175.0f, 300.0f);
	EXPECT_FALSE(Layout.m_SplitRows);
	const float FilterRight = 10.0f + 175.0f * Layout.m_FilterScale;
	EXPECT_NEAR(Layout.m_ActionX - FilterRight, 10.0f, 0.001f);
}

TEST(ExConsoleUiLayout, ToolbarFlowKeepsOneFixedGapAcrossHiddenSlots)
{
	const std::array<float, 3> aWidths = {40.0f, 55.0f, 70.0f};
	const std::array<float, 3> aVisibleEdges = {1.0f, 0.0f, 1.0f};
	EXPECT_FLOAT_EQ(ExConsoleUi::ToolbarFlowWidth(aWidths, aVisibleEdges, 4.0f), 114.0f);

	const std::array<float, 3> aVisible = {1.0f, 1.0f, 1.0f};
	EXPECT_FLOAT_EQ(ExConsoleUi::ToolbarFlowWidth(aWidths, aVisible, 4.0f), 173.0f);

	const std::array<float, 3> aPartial = {1.0f, 0.5f, 1.0f};
	EXPECT_FLOAT_EQ(ExConsoleUi::ToolbarFlowWidth(aWidths, aPartial, 4.0f), 145.5f);

	const std::array<float, 3> aHidden = {};
	EXPECT_FLOAT_EQ(ExConsoleUi::ToolbarFlowWidth(aWidths, aHidden, 4.0f), 0.0f);
}

TEST(ExConsoleUiLayout, SearchLabelWidthReversesWithoutRestartingItsSlot)
{
	const int PreviousMotion = g_Config.m_ExUiMotionLevel;
	g_Config.m_ExUiMotionLevel = 2;
	CExAnimationBackend Runtime;
	constexpr uint64_t Key = 0x5EA2;

	EXPECT_FLOAT_EQ(ExConsoleUi::ResolveToolbarWidth(&Runtime, Key, 80.0f, true, ui_token::motion::TAB_SWITCH), 80.0f);
	EXPECT_FLOAT_EQ(ExConsoleUi::ResolveToolbarWidth(&Runtime, Key, 56.0f, true, ui_token::motion::TAB_SWITCH), 80.0f);
	Runtime.Advance(0.05f);
	const float Shrinking = ExConsoleUi::ResolveToolbarWidth(&Runtime, Key, 56.0f, true, ui_token::motion::TAB_SWITCH);
	EXPECT_GT(Shrinking, 56.0f);
	EXPECT_LT(Shrinking, 80.0f);

	const float Reversed = ExConsoleUi::ResolveToolbarWidth(&Runtime, Key, 80.0f, true, ui_token::motion::TAB_SWITCH);
	EXPECT_NEAR(Reversed, Shrinking, 0.001f);
	Runtime.Advance(0.05f);
	EXPECT_GT(ExConsoleUi::ResolveToolbarWidth(&Runtime, Key, 80.0f, true, ui_token::motion::TAB_SWITCH), Shrinking);

	EXPECT_FLOAT_EQ(ExConsoleUi::ResolveToolbarWidth(nullptr, Key, 64.0f, true, ui_token::motion::TAB_SWITCH), 64.0f);
	g_Config.m_ExUiMotionLevel = PreviousMotion;
}

TEST(ExConsoleUiLayout, OutsideClickCloseDoesNotRestoreStaleDisabledUi)
{
	// 控制台打开时 UI 只在自己的渲染期间临时启用，帧末要恢复禁用。
	EXPECT_FALSE(ExConsoleUi::RestoreUiEnabledAtFrameEnd(false, true, false));
	// 点击面板外的同一帧从 OPEN 切到 CLOSING，Toggle 已写入启用态，不得被旧值覆盖。
	EXPECT_TRUE(ExConsoleUi::RestoreUiEnabledAtFrameEnd(false, true, true));
	// 关闭动画期间状态不再变化，继续按进入本帧的值恢复。
	EXPECT_TRUE(ExConsoleUi::RestoreUiEnabledAtFrameEnd(true, true, false));
}

TEST(ExConsoleUiLayout, ConsoleTypeBlendReversesFromCurrentProgress)
{
	const int PreviousMotion = g_Config.m_ExUiMotionLevel;
	g_Config.m_ExUiMotionLevel = 2;
	CExAnimationBackend Runtime;
	constexpr uint64_t Key = 0x7EA1;

	EXPECT_FLOAT_EQ(ExConsoleUi::ResolveConsoleTypeBlend(&Runtime, Key, false, true, ui_token::motion::TAB_SWITCH), 0.0f);
	EXPECT_FLOAT_EQ(ExConsoleUi::ResolveConsoleTypeBlend(&Runtime, Key, true, true, ui_token::motion::TAB_SWITCH), 0.0f);
	Runtime.Advance(0.05f);
	const float Switching = ExConsoleUi::ResolveConsoleTypeBlend(&Runtime, Key, true, true, ui_token::motion::TAB_SWITCH);
	EXPECT_GT(Switching, 0.0f);
	EXPECT_LT(Switching, 1.0f);

	const float Reversed = ExConsoleUi::ResolveConsoleTypeBlend(&Runtime, Key, false, true, ui_token::motion::TAB_SWITCH);
	EXPECT_NEAR(Reversed, Switching, 0.001f);
	Runtime.Advance(0.05f);
	EXPECT_LT(ExConsoleUi::ResolveConsoleTypeBlend(&Runtime, Key, false, true, ui_token::motion::TAB_SWITCH), Reversed);

	EXPECT_FLOAT_EQ(ExConsoleUi::ResolveConsoleTypeBlend(nullptr, Key, true, true, ui_token::motion::TAB_SWITCH), 1.0f);
	g_Config.m_ExUiMotionLevel = PreviousMotion;
}

TEST(ExConsoleUiLayout, HeaderAndFooterPanelsShrinkWithConsoleHeight)
{
	EXPECT_FLOAT_EQ(ExConsoleUi::ClampPanelHeight(28.0f, 100.0f), 28.0f);
	EXPECT_FLOAT_EQ(ExConsoleUi::ClampPanelHeight(28.0f, 10.0f), 10.0f);
	EXPECT_FLOAT_EQ(ExConsoleUi::ClampPanelHeight(28.0f, -5.0f), 0.0f);
	EXPECT_FLOAT_EQ(ExConsoleUi::PanelTopForBottomAligned(100.0f, 18.0f), 82.0f);
	EXPECT_FLOAT_EQ(ExConsoleUi::PanelTopForBottomAligned(10.0f, 18.0f), 0.0f);
}

TEST(ExConsoleUiLayout, TextOnlyButtonCentersLabelWithoutReservingIconSlot)
{
	const CUIRect Button = {20.0f, 3.0f, 120.0f, 24.0f};
	const auto Content = ExConsoleUi::LayoutButtonContent(Button, 40.0f, 12.0f, 0.0f);
	EXPECT_FLOAT_EQ(Content.m_Icon.w, 0.0f);
	EXPECT_FLOAT_EQ(Content.m_Label.x + Content.m_Label.w * 0.5f, Button.x + Button.w * 0.5f);
	EXPECT_FLOAT_EQ(Content.m_Label.w, 40.0f);
}

TEST(ExConsoleUiLayout, IconAndLabelCenterTogetherWithVisibleGap)
{
	const CUIRect Button = {20.0f, 3.0f, 120.0f, 24.0f};
	const auto Content = ExConsoleUi::LayoutButtonContent(Button, 40.0f, 12.0f, 16.0f);
	EXPECT_GT(Content.m_Icon.w, 0.0f);
	EXPECT_GT(Content.m_Label.x, Content.m_Icon.x + Content.m_Icon.w);
	EXPECT_NEAR((Content.m_Icon.x + Content.m_Label.x + Content.m_Label.w) * 0.5f, Button.x + Button.w * 0.5f, 0.001f);
	EXPECT_FLOAT_EQ(Content.m_Icon.y + Content.m_Icon.h * 0.5f, Button.y + Button.h * 0.5f);
}

TEST(ExConsoleUiLayout, LongLabelAndIconFitNarrowButtons)
{
	for(const float Width : {0.0f, 1.0f, 12.0f, 40.0f, 80.0f})
	{
		SCOPED_TRACE(Width);
		const CUIRect Button = {10.0f, 3.0f, Width, 20.0f};
		const auto Content = ExConsoleUi::LayoutButtonContent(Button, 500.0f, 14.0f, 18.0f);
		EXPECT_GE(Content.m_Icon.x, Button.x);
		EXPECT_GE(Content.m_Label.w, 0.0f);
		EXPECT_LE(Content.m_Label.x + Content.m_Label.w, Button.x + Button.w);
		EXPECT_LE(Content.m_Icon.h, Button.h);
		EXPECT_NEAR((Content.m_Icon.x + Content.m_Label.x + Content.m_Label.w) * 0.5f, Button.x + Button.w * 0.5f, 0.001f);
	}
}

TEST(ExConsoleUiLayout, SelectionBackgroundPadsGlyphsAndJoinsAdjacentRows)
{
	const auto First = ExConsoleUi::LayoutSelectionBackground({10.0f, 20.0f, 40.0f, 12.0f}, 12.0f);
	const auto Next = ExConsoleUi::LayoutSelectionBackground({10.0f, 32.0f, 40.0f, 12.0f}, 12.0f);
	EXPECT_LT(First.x, 10.0f);
	EXPECT_GT(First.x + First.w, 50.0f);
	EXPECT_FLOAT_EQ(First.y, 20.0f);
	EXPECT_FLOAT_EQ(First.y + First.h, Next.y);
	EXPECT_GT(First.h, 0.0f);
}

TEST(ExConsoleUiLayout, EmptySelectionDoesNotBecomeVisiblePadding)
{
	for(const IGraphics::CQuadItem Quad : {IGraphics::CQuadItem(0.0f, 0.0f, 0.0f, 12.0f), IGraphics::CQuadItem(0.0f, 0.0f, 5.0f, 0.0f)})
	{
		const auto Background = ExConsoleUi::LayoutSelectionBackground(Quad, 12.0f);
		EXPECT_FLOAT_EQ(Background.w, 0.0f);
		EXPECT_FLOAT_EQ(Background.h, 0.0f);
	}
}

TEST(ExConsoleUiLayout, OnePointTwoHighExportCheckboxStaysInsideItsEntry)
{
	const CUIRect Entry = {10.0f, 20.0f, 200.0f, 2.0f};
	const auto Checkbox = ExConsoleUi::LayoutExportCheckbox(Entry);
	EXPECT_GT(Checkbox.w, 0.0f);
	EXPECT_FLOAT_EQ(Checkbox.w, Checkbox.h);
	EXPECT_LT(Checkbox.h, Entry.h);
	EXPECT_GT(Checkbox.y, Entry.y);
	EXPECT_LT(Checkbox.y + Checkbox.h, Entry.y + Entry.h);
	EXPECT_FLOAT_EQ(Checkbox.x, Entry.x + 5.0f);
	EXPECT_FLOAT_EQ(Checkbox.y + Checkbox.h * 0.5f, Entry.y + Entry.h * 0.5f);
	EXPECT_TRUE(Entry.Inside(Checkbox.TopLeft()));
	EXPECT_TRUE(Entry.Inside(vec2(Checkbox.x + Checkbox.w, Checkbox.y + Checkbox.h)));
}

TEST(ExConsoleUiLayout, NormalTenPointExportCheckboxKeepsItsPreferredSize)
{
	for(const float Height : {11.0f, 12.0f})
	{
		SCOPED_TRACE(Height);
		const CUIRect Entry = {0.0f, 20.0f, 200.0f, Height};
		const auto Checkbox = ExConsoleUi::LayoutExportCheckbox(Entry);
		EXPECT_NEAR(Checkbox.h, 11.0f, 0.5f);
		EXPECT_FLOAT_EQ(Checkbox.w, Checkbox.h);
		EXPECT_FLOAT_EQ(Checkbox.x, 5.0f);
		EXPECT_FLOAT_EQ(Checkbox.y + Checkbox.h * 0.5f, Entry.y + Entry.h * 0.5f);
		EXPECT_GT(Checkbox.y, Entry.y);
		EXPECT_LT(Checkbox.y + Checkbox.h, Entry.y + Entry.h);
	}
}

TEST(ExConsoleUiLayout, MultilineExportCheckboxCentersWithoutGrowingPastEleven)
{
	for(const float Height : {4.0f, 8.0f, 33.0f})
	{
		SCOPED_TRACE(Height);
		const CUIRect Entry = {10.0f, 20.0f, 200.0f, Height};
		const auto Checkbox = ExConsoleUi::LayoutExportCheckbox(Entry);
		EXPECT_GT(Checkbox.h, 0.0f);
		EXPECT_LE(Checkbox.h, 11.0f);
		EXPECT_FLOAT_EQ(Checkbox.w, Checkbox.h);
		EXPECT_FLOAT_EQ(Checkbox.y + Checkbox.h * 0.5f, Entry.y + Entry.h * 0.5f);
		EXPECT_GT(Checkbox.y, Entry.y);
		EXPECT_LT(Checkbox.y + Checkbox.h, Entry.y + Entry.h);
	}
}

TEST(ExConsoleUiLayout, ConsecutiveExportCheckboxClicksBelongOnlyToTheirOwnEntries)
{
	const CUIRect aEntries[] = {
		{0.0f, 20.0f, 200.0f, 2.0f},
		{0.0f, 22.0f, 200.0f, 2.0f},
		{0.0f, 24.0f, 200.0f, 6.0f},
		{0.0f, 30.0f, 200.0f, 11.0f},
		{0.0f, 41.0f, 200.0f, 33.0f},
	};
	for(const auto &Entry : aEntries)
	{
		SCOPED_TRACE(Entry.y);
		const auto Checkbox = ExConsoleUi::LayoutExportCheckbox(Entry);
		for(const float Fraction : {0.0f, 0.5f, 1.0f})
		{
			SCOPED_TRACE(Fraction);
			const vec2 Click(Checkbox.x + Checkbox.w * 0.5f, Checkbox.y + Checkbox.h * Fraction);
			EXPECT_TRUE(Entry.Inside(Click));
			for(const auto &OtherEntry : aEntries)
			{
				if(&OtherEntry != &Entry)
					EXPECT_FALSE(OtherEntry.Inside(Click));
			}
		}
	}
}

TEST(ExConsoleUiLayout, NarrowExportCheckboxRemainsSquareAndInsideEntryWidth)
{
	for(const float Width : {1.0f, 8.0f, 16.0f})
	{
		SCOPED_TRACE(Width);
		const CUIRect Entry = {10.0f, 20.0f, Width, 33.0f};
		const auto Checkbox = ExConsoleUi::LayoutExportCheckbox(Entry);
		EXPECT_GT(Checkbox.w, 0.0f);
		EXPECT_FLOAT_EQ(Checkbox.w, Checkbox.h);
		EXPECT_GE(Checkbox.x, Entry.x);
		EXPECT_LE(Checkbox.x + Checkbox.w, Entry.x + Entry.w);
		EXPECT_LE(Checkbox.w, 11.0f);
	}
}

TEST(ExConsoleUiLayout, EmptyExportEntryProducesNoVisibleCheckbox)
{
	for(const CUIRect Entry : {CUIRect{10.0f, 20.0f, 200.0f, 0.0f}, CUIRect{10.0f, 20.0f, 200.0f, -2.0f}, CUIRect{10.0f, 20.0f, 0.0f, 11.0f}, CUIRect{10.0f, 20.0f, -2.0f, 11.0f}})
	{
		SCOPED_TRACE(Entry.w);
		SCOPED_TRACE(Entry.h);
		const auto Checkbox = ExConsoleUi::LayoutExportCheckbox(Entry);
		EXPECT_FLOAT_EQ(Checkbox.w, 0.0f);
		EXPECT_FLOAT_EQ(Checkbox.h, 0.0f);
	}
}

TEST(ExConsoleUiLayout, LogBottomLeavesReadableSeparatorGapAtEveryFontSize)
{
	for(float FontSize : {1.0f, 8.0f, 10.0f, 24.0f})
	{
		SCOPED_TRACE(FontSize);
		EXPECT_LE(ExConsoleUi::LogBottomBeforeSeparator(100.0f, FontSize), 97.0f);
	}
}

TEST(ExConsoleUiLayout, EmptyInputReservesNoHintRow)
{
	EXPECT_FLOAT_EQ(ExConsoleUi::ResolveConsoleHintReserve(10.0f, 0), 0.0f);
	EXPECT_FLOAT_EQ(ExConsoleUi::ResolveConsoleHintReserve(10.0f, -2), 0.0f);
	EXPECT_FLOAT_EQ(ExConsoleUi::ResolveConsoleHintReserve(0.0f, 2), 0.0f);
	EXPECT_FLOAT_EQ(ExConsoleUi::ResolveConsoleHintReserve(10.0f, 1), 14.0f);
	EXPECT_FLOAT_EQ(ExConsoleUi::ResolveConsoleHintReserve(10.0f, 2), 28.0f);
}

TEST(ExConsoleUiLayout, HintReserveStopsAtThreeRows)
{
	// 帮助最多两行 + 用法一行；再长的内容也不会继续吞掉日志区。
	EXPECT_FLOAT_EQ(ExConsoleUi::ResolveConsoleHintReserve(8.0f, 3), 36.0f);
	EXPECT_FLOAT_EQ(ExConsoleUi::ResolveConsoleHintReserve(8.0f, 99), 36.0f);
}

TEST(ExConsoleUiLayout, StartMenuToggleOnlyCommitsOnInsideRelease)
{
	ExConsoleUi::CStartMenuTogglePress Press;
	EXPECT_FALSE(Press.Update(true, true, true));
	EXPECT_TRUE(Press.Pressed());
	EXPECT_FALSE(Press.Update(true, true, false));
	EXPECT_TRUE(Press.Update(true, false, false));
	EXPECT_FALSE(Press.Pressed());

	// 按钮内按下后拖出再松开：取消，不切换。
	EXPECT_FALSE(Press.Update(true, true, true));
	EXPECT_FALSE(Press.Update(false, true, false));
	EXPECT_FALSE(Press.Update(false, false, false));

	// 按钮外按下后拖入：不接管这次手势。
	EXPECT_FALSE(Press.Update(false, true, true));
	EXPECT_FALSE(Press.Update(true, true, false));
	EXPECT_FALSE(Press.Update(true, false, false));
}

TEST(ExConsoleUiLayout, StartMenuToggleCanReverseEveryAnimationPress)
{
	ExConsoleUi::CStartMenuTogglePress Press;
	for(int PressIndex = 0; PressIndex < 3; ++PressIndex)
	{
		SCOPED_TRACE(PressIndex);
		EXPECT_FALSE(Press.Update(true, true, true));
		EXPECT_TRUE(Press.Update(true, false, false));
		EXPECT_FALSE(Press.Pressed());
	}
}

TEST(ExConsoleUiLayout, StartMenuToggleIsNotClickableUnderFullscreenPanel)
{
	// 常规 60% 高度下，右下角按钮在面板下方，可以透传点击。
	EXPECT_TRUE(ExConsoleUi::StartMenuToggleVisibleBelowPanel(1000.0f, 1080.0f, false));
	// 全屏本地控制台盖住按钮，同一坐标属于面板，不能再触发开关。
	EXPECT_FALSE(ExConsoleUi::StartMenuToggleVisibleBelowPanel(1000.0f, 1080.0f, true));
	// 按钮几何一旦落进常规面板区域，同样不接管。
	EXPECT_FALSE(ExConsoleUi::StartMenuToggleVisibleBelowPanel(600.0f, 1080.0f, false));
}

TEST(ExConsoleUiLayout, FilterDisableMovesGraduallyAndRedirectsWithoutJump)
{
	const int PreviousMotion = g_Config.m_ExUiMotionLevel;
	g_Config.m_ExUiMotionLevel = 2;
	CExAnimationBackend Runtime;
	EXPECT_FLOAT_EQ(ExConsoleUi::ResolveFilterDisabled(&Runtime, 17, true), 0.0f);
	EXPECT_FLOAT_EQ(ExConsoleUi::ResolveFilterDisabled(&Runtime, 17, false), 0.0f);
	Runtime.Advance(0.06f);
	const float Middle = ExConsoleUi::ResolveFilterDisabled(&Runtime, 17, false);
	EXPECT_GT(Middle, 0.0f);
	EXPECT_LT(Middle, 1.0f);
	EXPECT_FLOAT_EQ(ExConsoleUi::ResolveFilterDisabled(&Runtime, 17, true), Middle);
	Runtime.Advance(0.2f);
	EXPECT_NEAR(ExConsoleUi::ResolveFilterDisabled(&Runtime, 17, true), 0.0f, 0.001f);
	g_Config.m_ExUiMotionLevel = PreviousMotion;
}

TEST(ExConsoleUiLayout, FilterWithoutMotionOrRuntimeUsesFinalState)
{
	EXPECT_FLOAT_EQ(ExConsoleUi::ResolveFilterDisabled(nullptr, 17, false), 1.0f);
	const int PreviousMotion = g_Config.m_ExUiMotionLevel;
	g_Config.m_ExUiMotionLevel = 0;
	CExAnimationBackend Runtime;
	ExConsoleUi::ResolveFilterDisabled(&Runtime, 19, true);
	EXPECT_FLOAT_EQ(ExConsoleUi::ResolveFilterDisabled(&Runtime, 19, false), 1.0f);
	g_Config.m_ExUiMotionLevel = PreviousMotion;
}

TEST(ExConsoleUiLayout, ToolbarPresenceEntersExitsAndResumesFromTheCurrentWidth)
{
	const int PreviousMotion = g_Config.m_ExUiMotionLevel;
	g_Config.m_ExUiMotionLevel = 2;
	CExAnimationBackend Runtime;
	ExConsoleUi::CToolbarPresenceMotion<1> Motion;
	constexpr uint64_t Key = 0xC0DE;

	EXPECT_FLOAT_EQ(Motion.Resolve(&Runtime, Key, 0, true, true, ui_token::motion::NAVIGATION_APPEAR), 0.0f);
	Runtime.Advance(0.10f);
	const float Entering = Motion.Resolve(&Runtime, Key, 0, true, true, ui_token::motion::NAVIGATION_APPEAR);
	EXPECT_GT(Entering, 0.0f);
	EXPECT_LT(Entering, 1.0f);
	Runtime.Advance(0.5f);
	EXPECT_NEAR(Motion.Resolve(&Runtime, Key, 0, true, true, ui_token::motion::NAVIGATION_APPEAR), 1.0f, 0.001f);

	EXPECT_FLOAT_EQ(Motion.Resolve(&Runtime, Key, 0, false, true, ui_token::motion::NAVIGATION_APPEAR), 1.0f);
	Runtime.Advance(0.08f);
	const float Exiting = Motion.Resolve(&Runtime, Key, 0, false, true, ui_token::motion::NAVIGATION_APPEAR);
	EXPECT_GT(Exiting, 0.0f);
	EXPECT_LT(Exiting, 1.0f);

	const float Resumed = Motion.Resolve(&Runtime, Key, 0, true, true, ui_token::motion::NAVIGATION_APPEAR);
	EXPECT_NEAR(Resumed, Exiting, 0.001f);
	Runtime.Advance(0.5f);
	EXPECT_NEAR(Motion.Resolve(&Runtime, Key, 0, true, true, ui_token::motion::NAVIGATION_APPEAR), 1.0f, 0.001f);
	g_Config.m_ExUiMotionLevel = PreviousMotion;
}

TEST(ExConsoleUiLayout, ToolbarPresenceJumpsToTargetWhenMotionIsDisabled)
{
	CExAnimationBackend Runtime;
	ExConsoleUi::CToolbarPresenceMotion<1> Motion;
	constexpr uint64_t Key = 0xBEEF;
	EXPECT_FLOAT_EQ(Motion.Resolve(&Runtime, Key, 0, true, false, ui_token::motion::NAVIGATION_APPEAR), 1.0f);
	EXPECT_FLOAT_EQ(Motion.Resolve(&Runtime, Key, 0, false, false, ui_token::motion::NAVIGATION_APPEAR), 0.0f);
}

TEST(ExConsoleUiLayout, SelectedToolbarButtonUsesControlThemeAccentDerivative)
{
	SUiTheme Theme{};
	Theme.m_Selected = ColorRGBA(0.25f, 0.75f, 0.50f, 0.22f);
	ExConsoleAppearance::SPalette Palette{};
	Palette.m_Panel = ColorRGBA(0.10f, 0.12f, 0.14f, 0.90f);
	EXPECT_EQ(ExConsoleUi::ResolveConsoleButtonFill(Theme, Palette, 0.0f, true), Theme.m_Selected);
	EXPECT_EQ(ExConsoleUi::ResolveConsoleButtonFill(Theme, Palette, 1.0f, true), Palette.m_Panel);
	const ColorRGBA Disabled = ExConsoleUi::ResolveConsoleButtonFill(Theme, Palette, 0.0f, false);
	EXPECT_FLOAT_EQ(Disabled.a, Theme.m_Selected.a * 0.65f);
}

TEST(ExConsoleUiLayout, FilterContentFadesInAfterMaskChangeAndCompletes)
{
	ExConsoleUi::CFilterContentMotion Motion;
	EXPECT_FLOAT_EQ(Motion.Resolve(15, 0.0, true), 1.0f);
	EXPECT_LT(Motion.Resolve(3, 1.0, true), 0.2f);
	const float Mid = Motion.Resolve(3, 1.09, true);
	EXPECT_GT(Mid, 0.2f);
	EXPECT_LT(Mid, 1.0f);
	EXPECT_FLOAT_EQ(Motion.Resolve(3, 1.3, true), 1.0f);
	EXPECT_FLOAT_EQ(Motion.Resolve(7, 2.0, false), 1.0f);
}

TEST(ExConsoleUiLayout, FilterContentRepeatedFramesDoNotRestartTransition)
{
	ExConsoleUi::CFilterContentMotion Motion;
	Motion.Resolve(15, 0.0, true);
	Motion.Resolve(1, 1.0, true);
	const float Before = Motion.Resolve(1, 1.05, true);
	EXPECT_GT(Motion.Resolve(1, 1.1, true), Before);
	EXPECT_FLOAT_EQ(Motion.Resolve(1, 1.5, true), 1.0f);
}

TEST(ExConsoleUiLayout, FilterContentMovementSettlesAndDisabledMotionHasNoOffset)
{
	ExConsoleUi::CFilterContentMotion Motion;
	Motion.Resolve(15, 0.0, true);
	EXPECT_FLOAT_EQ(Motion.Offset(), 0.0f);
	Motion.Resolve(1, 1.0, true);
	EXPECT_GT(Motion.Offset(), 5.0f);
	Motion.Resolve(1, 1.4, true);
	EXPECT_FLOAT_EQ(Motion.Offset(), 0.0f);
	Motion.Resolve(3, 2.0, false);
	EXPECT_FLOAT_EQ(Motion.Offset(), 0.0f);
}
