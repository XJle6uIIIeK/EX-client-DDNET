#include <base/str.h>

#include <game/client/ExUi/UiConfigHint.h>
#include <game/client/components/tooltips.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <new>
#include <string>

TEST(ExTooltips, OwnsCallerText)
{
	char aCallerText[] = "rabbit";
	CTooltip Tooltip{nullptr, CUIRect{}, aCallerText, -1.0f, false};
	aCallerText[0] = 'R';
	EXPECT_EQ(Tooltip.m_Text, "rabbit");
}

TEST(ExTooltips, TextProjectionScalesAroundTheSameCenterAndRestoresWithoutMotion)
{
	const CUIRect Screen{100, 50, 400, 200};
	const auto Scaled = ExTooltipTextProjection(Screen, vec2(200, 100), 2.0f);
	EXPECT_FLOAT_EQ(Scaled.x, 150);
	EXPECT_FLOAT_EQ(Scaled.y, 75);
	EXPECT_FLOAT_EQ(Scaled.w, 200);
	EXPECT_FLOAT_EQ(Scaled.h, 100);
	const auto Restored = ExTooltipTextProjection(Screen, vec2(200, 100), 1.0f);
	EXPECT_FLOAT_EQ(Restored.x, Screen.x);
	EXPECT_FLOAT_EQ(Restored.y, Screen.y);
	EXPECT_FLOAT_EQ(Restored.w, Screen.w);
	EXPECT_FLOAT_EQ(Restored.h, Screen.h);
}

TEST(ExTooltips, BubbleIsCenteredOnItsAnchorAndMovesWithTheControl)
{
	const CUIRect Screen{0, 0, 600, 400};
	const auto First = ExTooltipRect({200, 180, 100, 20}, Screen, vec2(120, 40), 5);
	EXPECT_FLOAT_EQ(First.x, 190);
	EXPECT_FLOAT_EQ(First.y, 135);
	const auto Moved = ExTooltipRect({240, 200, 100, 20}, Screen, vec2(120, 40), 5);
	EXPECT_FLOAT_EQ(Moved.x - First.x, 40);
	EXPECT_FLOAT_EQ(Moved.y - First.y, 20);
}

TEST(ExTooltips, BubbleAtTopEdgeOpensBelowAndRespectsNonzeroScreenOrigin)
{
	const CUIRect Screen{100, 50, 300, 200};
	const auto Rect = ExTooltipRect({380, 55, 20, 20}, Screen, vec2(150, 40), 5);
	EXPECT_FLOAT_EQ(Rect.x, 245);
	EXPECT_FLOAT_EQ(Rect.y, 80);
	EXPECT_LE(Rect.x + Rect.w, Screen.x + Screen.w - 5);
}

TEST(ExTooltips, LeftPlacementSitsBesideTheCardAndCentersVertically)
{
	const CUIRect Screen{0, 0, 1280, 720};
	const CUIRect Card{960, 300, 300, 44};
	const auto Rect = ExTooltipRect(Card, Screen, vec2(320, 60), 5, EExTooltipPlacement::LEFT);
	EXPECT_FLOAT_EQ(Rect.w, 320);
	EXPECT_FLOAT_EQ(Rect.x + Rect.w, Card.x - 5);
	EXPECT_FLOAT_EQ(Rect.Center().y, Card.Center().y);
	EXPECT_GE(Rect.x, Screen.x + 5);
}

TEST(ExTooltips, LeftPlacementFallsBackWhenTheCardIsNearTheLeftEdge)
{
	const CUIRect Screen{0, 0, 600, 400};
	const CUIRect Card{60, 200, 120, 20};
	const auto Rect = ExTooltipRect(Card, Screen, vec2(320, 60), 5, EExTooltipPlacement::LEFT);
	// 左侧放不下时沿用原布局（贴上方），仍完整落在屏幕内。
	EXPECT_FLOAT_EQ(Rect.y, Card.y - Rect.h - 5);
	EXPECT_GE(Rect.x, 5);
	EXPECT_LE(Rect.x + Rect.w, Screen.w - 5);
}

TEST(ExTooltips, FallbackPlacementIsNotTreatedAsASidePop)
{
	CTooltip Tooltip;
	Tooltip.m_Placement = EExTooltipPlacement::LEFT;
	Tooltip.m_Anchor = {960, 300, 300, 44};
	EXPECT_TRUE(ExTooltipSidePlaced(Tooltip, {635, 292, 320, 60}));
	const auto Fallback = ExTooltipRect({60, 200, 120, 20}, {0, 0, 600, 400}, vec2(320, 60), 5, Tooltip.m_Placement);
	Tooltip.m_Anchor = {60, 200, 120, 20};
	EXPECT_FALSE(ExTooltipSidePlaced(Tooltip, Fallback));
}

TEST(ExTooltips, SidePopScalesFromTheCardFacingEdge)
{
	const CUIRect Screen{0, 0, 1280, 720};
	const CUIRect Fixed{635, 292, 320, 60};
	const auto Entering = ExTooltipAnimatedRect(Fixed, Screen, ExTooltipScale(0.0f, true), vec2(1.0f, 0.5f));
	EXPECT_LT(Entering.w, Fixed.w);
	EXPECT_NEAR(Entering.x + Entering.w, Fixed.x + Fixed.w, 0.001f);
	EXPECT_NEAR(Entering.x, Fixed.x + Fixed.w - Entering.w, 0.001f);
	EXPECT_FLOAT_EQ(Entering.Center().y, Fixed.Center().y);
}

TEST(ExTooltips, SidePopOffsetSettlesWithTheEntranceAndHonorsDisabledMotion)
{
	EXPECT_FLOAT_EQ(ExTooltipSidePopOffset(0.0f, true), EX_TOOLTIP_SIDE_POP_DISTANCE);
	EXPECT_FLOAT_EQ(ExTooltipSidePopOffset(EX_TOOLTIP_ENTER_SECONDS, true), 0.0f);
	float Previous = EX_TOOLTIP_SIDE_POP_DISTANCE + 1.0f;
	for(float Elapsed = 0.0f; Elapsed <= EX_TOOLTIP_ENTER_SECONDS; Elapsed += 0.01f)
	{
		const float Offset = ExTooltipSidePopOffset(Elapsed, true);
		EXPECT_LE(Offset, Previous + 0.0001f) << "offset regressed at " << Elapsed;
		EXPECT_GE(Offset, 0.0f);
		Previous = Offset;
	}
	EXPECT_FLOAT_EQ(ExTooltipSidePopOffset(0.0f, false), 0.0f);
	EXPECT_FLOAT_EQ(ExTooltipEnterEase(EX_TOOLTIP_ENTER_SECONDS, true), 1.0f);
}

TEST(ExTooltips, OversizedBubbleRemainsInsideSmallViewport)
{
	const CUIRect Screen{20, 30, 90, 60};
	const auto Rect = ExTooltipRect({100, 50, 10, 20}, Screen, vec2(400, 300), 5);
	EXPECT_FLOAT_EQ(Rect.w, 80);
	EXPECT_FLOAT_EQ(Rect.h, 50);
	EXPECT_FLOAT_EQ(Rect.x, 25);
	EXPECT_FLOAT_EQ(Rect.y, 35);
}

TEST(ExTooltips, BounceSettlesQuicklyAndDisabledMotionIsImmediate)
{
	// 入场缩放单调收口（0.88 → 1.0）：全程不得超过 1.0（无过冲回弹——
	// 气泡锚在弹层边缘，回弹会被读作弹层本身在弹）。
	EXPECT_FLOAT_EQ(ExTooltipScale(0.0f, true), 0.88f);
	float Previous = 0.0f;
	for(float Elapsed = 0.0f; Elapsed <= 0.18f; Elapsed += 0.01f)
	{
		const float Scale = ExTooltipScale(Elapsed, true);
		EXPECT_GE(Scale, Previous - 0.0001f) << "scale regressed at " << Elapsed;
		EXPECT_LE(Scale, 1.0f) << "overshoot at " << Elapsed;
		Previous = Scale;
	}
	EXPECT_FLOAT_EQ(ExTooltipScale(0.18f, true), 1.0f);
	EXPECT_FLOAT_EQ(ExTooltipScale(1.0f, true), 1.0f);
	EXPECT_FLOAT_EQ(ExTooltipScale(0.0f, false), 1.0f);
	EXPECT_FLOAT_EQ(ExTooltipScale(0.12f, false), 1.0f);
}

namespace
{
	struct STooltipPointer
	{
		vec2 m_Position{10, 10};
		bool m_InputAvailable = true;
		const void *m_pHotItem = nullptr;
		bool MouseHovered(const CUIRect *pRect) const { return m_InputAvailable && pRect->Inside(m_Position); }
		const void *HotItem() const { return m_pHotItem; }
	};
}

TEST(ExTooltips, RectangleHoverExpiresWhenInputIsBlockedAndRecoversAfterPopupCloses)
{
	CTooltip Tooltip{nullptr, CUIRect{0, 0, 20, 20}, "info", 100, true};
	Tooltip.m_HoverByRect = true;
	STooltipPointer Pointer;
	EXPECT_TRUE(ExTooltipHovered(Tooltip, Pointer));
	Pointer.m_InputAvailable = false;
	EXPECT_FALSE(ExTooltipHovered(Tooltip, Pointer));
	Pointer.m_InputAvailable = true;
	EXPECT_TRUE(ExTooltipHovered(Tooltip, Pointer));
	Pointer.m_Position = vec2(30, 10);
	EXPECT_FALSE(ExTooltipHovered(Tooltip, Pointer));
}

TEST(ExTooltips, ForcedHoverIgnoresSystemPointerForVirtualScreens)
{
	CTooltip Tooltip{nullptr, CUIRect{0, 0, 20, 20}, "info", 100, true};
	Tooltip.m_ForcedHover = true;
	STooltipPointer Pointer;
	Pointer.m_Position = vec2(200, 200);
	Pointer.m_InputAvailable = false;
	EXPECT_TRUE(ExTooltipHovered(Tooltip, Pointer));
}

TEST(ExConfigHint, ResolvesClientIntegerColorAndStringBindingsWithoutReadingValues)
{
	CConfig Config{};
	Config.m_ExScreenshotWatermark = 1;
	str_copy(Config.m_ExScreenshotWatermarkText, "private watermark text");
	EXPECT_STREQ(ExUiConfigCommand(Config, &Config.m_ExScreenshotWatermark), "ex_screenshot_watermark");
	EXPECT_STREQ(ExUiConfigCommand(Config, &Config.m_ExUiColor), "ex_ui_color");
	EXPECT_STREQ(ExUiConfigCommand(Config, Config.m_ExScreenshotWatermarkText), "ex_screenshot_watermark_text");
	EXPECT_STREQ(ExUiConfigCommand(Config, &Config.m_ClShowhud), "cl_showhud");
	EXPECT_STREQ(ExUiConfigCommand(Config, Config.m_ExCustomFont), "ex_custom_font");
	Config.m_ExScreenshotWatermark = 0;
	EXPECT_STREQ(ExUiConfigCommand(Config, &Config.m_ExScreenshotWatermark), "ex_screenshot_watermark");
}

TEST(ExConfigHint, RejectsServerVariablesInteriorPointersAndUnboundControls)
{
	CConfig Config{};
	int Unbound = 0;
	EXPECT_EQ(ExUiConfigCommand(Config, nullptr), nullptr);
	EXPECT_EQ(ExUiConfigCommand(Config, &Unbound), nullptr);
	EXPECT_EQ(ExUiConfigCommand(Config, &Config.m_SvName), nullptr);
	EXPECT_EQ(ExUiConfigCommand(Config, Config.m_ExScreenshotWatermarkText + 1), nullptr);
	EXPECT_EQ(ExUiConfigCommand(Config, reinterpret_cast<const char *>(&Config) + sizeof(Config)), nullptr);
}

TEST(ExConfigHintText, PreservesDescriptionAndAppendsOnlyCommandNames)
{
	CUiConfigHintText Hint;
	Hint.SetDescription("Automatically add a watermark");
	Hint.SetCommands("ex_screenshot_watermark");
	EXPECT_STREQ(Hint.Text(), "Automatically add a watermark\nex_screenshot_watermark");
	Hint.SetCommands("ex_screenshot_watermark");
	Hint.SetDescription(nullptr);
	EXPECT_STREQ(Hint.Text(), "Automatically add a watermark\nex_screenshot_watermark");
}

TEST(ExConfigHintText, OwnsDescriptionAndReflectsLanguageChanges)
{
	CUiConfigHintText Hint;
	Hint.SetCommands("ex_screenshot_watermark");
	char aDescription[] = "Watermark";
	Hint.SetDescription(aDescription);
	aDescription[0] = 'w';
	EXPECT_STREQ(Hint.Text(), "Watermark\nex_screenshot_watermark");
	Hint.SetDescription("截图水印");
	EXPECT_STREQ(Hint.Text(), "截图水印\nex_screenshot_watermark");
}

TEST(ExConfigHintText, GroupedSettingsShowBothCommandsAndDeduplicateIdenticalBindings)
{
	CUiConfigHintText Hint;
	Hint.SetCommands("ex_ui_color", "ex_ui_opacity");
	EXPECT_STREQ(Hint.Text(), "ex_ui_color\nex_ui_opacity");
	Hint.SetCommands("ex_ui_color", "ex_ui_color");
	EXPECT_STREQ(Hint.Text(), "ex_ui_color");
	Hint.SetCommands(nullptr, "ex_ui_opacity");
	EXPECT_STREQ(Hint.Text(), "ex_ui_opacity");
}

TEST(ExConfigHintText, RebindingAndClearingDoNotKeepPreviousOptionHelp)
{
	CUiConfigHintText Hint;
	Hint.SetCommands("ex_ui_color");
	Hint.SetDescription("Button color");
	Hint.SetCommands("ex_ui_opacity");
	EXPECT_STREQ(Hint.Text(), "ex_ui_opacity");
	Hint.SetDescription("Button opacity");
	Hint.SetCommands(nullptr);
	EXPECT_STREQ(Hint.Text(), "");
}

TEST(ExConfigHintText, UsesCurrentCardOverviewUntilOptionDescriptionIsAvailable)
{
	CUiConfigHintText Hint;
	Hint.SetCommands("ex_screenshot_watermark");
	Hint.SetFallbackDescription("Screenshot settings");
	EXPECT_STREQ(Hint.Text(), "Screenshot settings\nex_screenshot_watermark");
	Hint.SetFallbackDescription("截图设置");
	EXPECT_STREQ(Hint.Text(), "截图设置\nex_screenshot_watermark");
	Hint.SetDescription("Automatically add a watermark");
	Hint.SetFallbackDescription("Other card overview");
	EXPECT_STREQ(Hint.Text(), "Automatically add a watermark\nex_screenshot_watermark");
	Hint.SetFallbackDescription(nullptr);
	EXPECT_STREQ(Hint.Text(), "Automatically add a watermark\nex_screenshot_watermark");
}

TEST(ExConfigHintText, HidingCommandsPreservesSpecificHelp)
{
	CUiConfigHintText Hint;
	Hint.SetCommands("ex_show_tune_zone_colors");
	Hint.SetFallbackDescription("Toolbox");
	Hint.SetDescription("Color map tune zones by their tune zone number");
	EXPECT_STREQ(Hint.Text(false), "Color map tune zones by their tune zone number");
}

TEST(ExConfigHintText, HidingCommandsPreservesCurrentFallbackHelp)
{
	CUiConfigHintText Hint;
	Hint.SetCommands("ex_show_tune_zone_colors");
	Hint.SetFallbackDescription("Toolbox");
	EXPECT_STREQ(Hint.Text(false), "Toolbox");
	Hint.SetFallbackDescription("百宝箱");
	EXPECT_STREQ(Hint.Text(false), "百宝箱");
}

TEST(ExConfigHintText, CommandOnlyHintsAreEmptyWhenCommandsAreHidden)
{
	CUiConfigHintText Hint;
	Hint.SetCommands("ex_show_tune_zone_colors");
	EXPECT_STREQ(Hint.Text(false), "");
	EXPECT_STREQ(Hint.Text(true), "ex_show_tune_zone_colors");
	EXPECT_STREQ(Hint.Text(false), "");
}

TEST(ExConfigHintText, SwitchingCommandVisibilityKeepsBothBindingsAndCurrentHelp)
{
	CUiConfigHintText Hint;
	Hint.SetCommands("ex_ui_color", "ex_ui_opacity");
	Hint.SetDescription("Button background");
	EXPECT_STREQ(Hint.Text(false), "Button background");
	EXPECT_STREQ(Hint.Text(true), "Button background\nex_ui_color\nex_ui_opacity");
	EXPECT_STREQ(Hint.Text(false), "Button background");
	Hint.SetDescription("按钮背景");
	EXPECT_STREQ(Hint.Text(true), "按钮背景\nex_ui_color\nex_ui_opacity");
	EXPECT_STREQ(Hint.Text(false), "按钮背景");
}

TEST(ExTooltips, SettingsHintsHaveNoHoverDelayOrBounce)
{
	CTooltip Tooltip;
	Tooltip.m_SmallInstant = true;
	EXPECT_FLOAT_EQ(ExTooltipDelay(Tooltip), 0.0f);
	EXPECT_FALSE(ExTooltipAnimate(Tooltip, true));
	EXPECT_FLOAT_EQ(ExTooltipScale(0.0f, ExTooltipAnimate(Tooltip, true)), 1.0f);
}

TEST(ExTooltips, OrdinaryBubblesKeepDelayAndRespectDisabledMotion)
{
	CTooltip Tooltip;
	EXPECT_FLOAT_EQ(ExTooltipDelay(Tooltip), 0.75f);
	EXPECT_TRUE(ExTooltipAnimate(Tooltip, true));
	EXPECT_FALSE(ExTooltipAnimate(Tooltip, false));
	Tooltip.m_Immediate = true;
	EXPECT_FLOAT_EQ(ExTooltipDelay(Tooltip), 0.0f);
}

TEST(ExTooltips, VisibleBubbleSwitchesTargetWithoutWaitingOrReplayingItsEntrance)
{
	CTooltip First, Next;
	Next.m_FadeTime = 2.0f;
	CExTooltipHoverState Hover;
	EXPECT_LT(Hover.Update(First, 10.0), 0.0f);
	EXPECT_GT(Hover.Update(First, 11.0), 0.0f);
	EXPECT_GE(Hover.Update(Next, 11.1), CExTooltipHoverState::FADE_IN_SECONDS);
}

TEST(ExTooltips, SwitchingBeforeFirstBubbleAppearsRestartsTheHoverDelay)
{
	CTooltip First, Next;
	CExTooltipHoverState Hover;
	Hover.Update(First, 10.0);
	EXPECT_LT(Hover.Update(First, 10.5), 0.0f);
	EXPECT_LT(Hover.Update(Next, 10.5), 0.0f);
	EXPECT_LT(Hover.Update(Next, 11.0), 0.0f);
	EXPECT_GE(Hover.Update(Next, 11.3), 0.0f);
}

TEST(ExTooltips, LeavingTargetsOrClosingPageRestoresDelayOnNextHover)
{
	CTooltip Tooltip;
	CExTooltipHoverState Hover;
	Hover.Update(Tooltip, 10.0);
	EXPECT_GE(Hover.Update(Tooltip, 11.0), 0.0f);
	Hover.Clear();
	EXPECT_LT(Hover.Update(Tooltip, 11.1), 0.0f);
	EXPECT_GE(Hover.Update(Tooltip, 12.0), 0.0f);
}

TEST(ExTooltips, SwitchingFromInstantSettingsHintKeepsOrdinaryBubbleVisible)
{
	CTooltip Settings, Ordinary;
	Settings.m_SmallInstant = true;
	CExTooltipHoverState Hover;
	EXPECT_FLOAT_EQ(Hover.Update(Settings, 10.0), 0.0f);
	EXPECT_GE(Hover.Update(Ordinary, 10.1), CExTooltipHoverState::FADE_IN_SECONDS);
}

namespace
{
	struct STooltipTextObserver
	{
		ColorRGBA m_Color{0, 0, 0, 0};
		EFontPreset m_Preset = EFontPreset::ICON_FONT;
		unsigned m_Flags = TEXT_RENDER_FLAG_ONLY_ADVANCE_WIDTH;
		ColorRGBA GetTextColor() const { return m_Color; }
		EFontPreset GetFontPreset() const { return m_Preset; }
		unsigned GetRenderFlags() const { return m_Flags; }
		void TextColor(ColorRGBA Color) { m_Color = Color; }
		void SetFontPreset(EFontPreset Preset) { m_Preset = Preset; }
		void SetRenderFlags(unsigned Flags) { m_Flags = Flags; }
	};
}

TEST(ExTooltips, TextPreparationIgnoresTransparentCallerColorAndIconFontThenRestoresThem)
{
	STooltipTextObserver Render;
	const STooltipTextObserver Before = Render;
	{
		CExTooltipTextScope Scope(Render, true);
		EXPECT_EQ(Render.GetTextColor(), ColorRGBA(1, 1, 1, 1));
		EXPECT_EQ(Render.GetFontPreset(), EFontPreset::DEFAULT_FONT);
		EXPECT_EQ(Render.GetRenderFlags(), unsigned(TEXT_RENDER_FLAG_NO_PIXEL_ALIGNMENT));
	}
	EXPECT_EQ(Render.GetTextColor(), Before.GetTextColor());
	EXPECT_EQ(Render.GetFontPreset(), Before.GetFontPreset());
	EXPECT_EQ(Render.GetRenderFlags(), Before.GetRenderFlags());
}

TEST(ExTooltips, PopupMotionKeepsTheSameCenterThroughScaleIn)
{
	const CUIRect Screen{0, 0, 600, 400};
	const CUIRect Fixed = ExTooltipRect({200, 180, 100, 20}, Screen, vec2(120, 40), 5);
	const auto Entering = ExTooltipAnimatedRect(Fixed, Screen, ExTooltipScale(0.0f, true));
	const auto MidScale = ExTooltipAnimatedRect(Fixed, Screen, ExTooltipScale(0.12f, true));
	EXPECT_FLOAT_EQ(Entering.Center().x, Fixed.Center().x);
	EXPECT_FLOAT_EQ(Entering.Center().y, Fixed.Center().y);
	EXPECT_FLOAT_EQ(MidScale.Center().x, Fixed.Center().x);
	EXPECT_FLOAT_EQ(MidScale.Center().y, Fixed.Center().y);
	// 单调缩放入场：气泡全程不超过终态尺寸（无过冲回弹）。
	EXPECT_LT(MidScale.w, Fixed.w);
	EXPECT_LT(Entering.w, MidScale.w);
}

TEST(ExTooltips, OvershootAtViewportEdgeKeepsCenterAndFitsScreen)
{
	const CUIRect Screen{100, 50, 300, 200};
	const CUIRect Fixed{100, 50, 150, 40};
	const auto Rect = ExTooltipAnimatedRect(Fixed, Screen, ExTooltipScale(0.12f, true));
	EXPECT_FLOAT_EQ(Rect.Center().x, Fixed.Center().x);
	EXPECT_FLOAT_EQ(Rect.Center().y, Fixed.Center().y);
	EXPECT_GE(Rect.x, Screen.x);
	EXPECT_GE(Rect.y, Screen.y);
	EXPECT_LE(Rect.x + Rect.w, Screen.x + Screen.w);
	EXPECT_LE(Rect.y + Rect.h, Screen.y + Screen.h);
}

TEST(ExTooltips, DisappearingTargetExpiresAndCanRegisterAgain)
{
	CTooltip Tooltip;
	Tooltip.m_RegisteredFrame = 42;
	EXPECT_TRUE(ExTooltipRegistered(Tooltip, 42));
	EXPECT_FALSE(ExTooltipRegistered(Tooltip, 43));
	Tooltip.m_RegisteredFrame = 44;
	EXPECT_TRUE(ExTooltipRegistered(Tooltip, 44));
}

TEST(ExTooltips, SpecificHelpWinsOverAutomaticDescriptionInEitherRegistrationOrder)
{
	CTooltip Specific, Fallback;
	Specific.m_RegisteredFrame = Fallback.m_RegisteredFrame = 1;
	Fallback.m_Fallback = true;
	EXPECT_FALSE(ExTooltipMayReplace(Fallback, Specific, 1, true));
	EXPECT_TRUE(ExTooltipMayReplace(Specific, Fallback, 1, true));
}

TEST(ExTooltips, MovingFromSpecificHelpToAnotherOptionActivatesItsFallbackImmediately)
{
	CTooltip Previous, Next;
	Previous.m_RegisteredFrame = Next.m_RegisteredFrame = 1;
	Next.m_Fallback = true;
	EXPECT_TRUE(ExTooltipMayReplace(Next, Previous, 1, false));
	EXPECT_TRUE(ExTooltipMayReplace(Next, Previous, 2, true));
}

TEST(ExTooltips, RectangleHintDoesNotWaitForHotItemOrMoveItsAnchorWithThePointer)
{
	CTooltip Tooltip;
	Tooltip.m_Rect = {0, 0, 100, 20};
	Tooltip.m_Anchor = {0, 0, 40, 20};
	Tooltip.m_HoverByRect = true;
	STooltipPointer Pointer;
	Pointer.m_pHotItem = nullptr;
	const CUIRect Screen{0, 0, 600, 400};
	const auto Before = ExTooltipRect(Tooltip.m_Anchor, Screen, vec2(120, 40), 5);
	EXPECT_TRUE(ExTooltipHovered(Tooltip, Pointer));
	Pointer.m_Position = vec2(90, 10);
	EXPECT_TRUE(ExTooltipHovered(Tooltip, Pointer));
	const auto After = ExTooltipRect(Tooltip.m_Anchor, Screen, vec2(120, 40), 5);
	EXPECT_FLOAT_EQ(Before.x, After.x);
	EXPECT_FLOAT_EQ(Before.y, After.y);
}

TEST(ExTooltips, InnerControlFallbackKeepsTheRowsRegisteredAnchorAndHitArea)
{
	CTooltip Row;
	Row.m_RegisteredFrame = 1;
	Row.m_Fallback = true;
	EXPECT_FALSE(ExTooltipMayUpdate(Row, 1, true, true));
	EXPECT_TRUE(ExTooltipMayUpdate(Row, 1, false, true));
	EXPECT_TRUE(ExTooltipMayUpdate(Row, 1, true, false));
	EXPECT_TRUE(ExTooltipMayUpdate(Row, 2, true, true));
}

TEST(ExTooltips, TitleAnchorRefinesAutomaticHintAndSurvivesLaterInnerRegistration)
{
	CTooltip Automatic;
	Automatic.m_RegisteredFrame = 1;
	Automatic.m_Fallback = true;
	EXPECT_TRUE(ExTooltipMayUpdate(Automatic, 1, true, true, true));
	Automatic.m_HasTextAnchor = true;
	EXPECT_FALSE(ExTooltipMayUpdate(Automatic, 1, true, true));
	EXPECT_FALSE(ExTooltipMayUpdate(Automatic, 1, true, true, true));
}

TEST(ExTooltips, AutomaticTitleAnchorDoesNotReplaceSpecificHelpOnTheSameControl)
{
	CTooltip Specific;
	Specific.m_RegisteredFrame = 1;
	EXPECT_FALSE(ExTooltipMayUpdate(Specific, 1, true, true, true));
	EXPECT_TRUE(ExTooltipMayUpdate(Specific, 1, false, true, true));
}

TEST(ExTooltips, ClearingContentClipDoesNotReactivateAHiddenTarget)
{
	CTooltip Tooltip;
	Tooltip.m_Rect = {0, 0, 20, 20};
	Tooltip.m_HoverByRect = true;
	Tooltip.m_RegisteredFrame = 1;
	STooltipPointer Pointer;
	Pointer.m_InputAvailable = false;
	Tooltip.m_OnScreen = ExTooltipHovered(Tooltip, Pointer);
	Pointer.m_InputAvailable = true;
	EXPECT_FALSE(ExTooltipActive(Tooltip, 1, {}, Pointer));

	Tooltip.m_RegisteredFrame = 2;
	Tooltip.m_OnScreen = ExTooltipHovered(Tooltip, Pointer);
	EXPECT_TRUE(ExTooltipActive(Tooltip, 2, {}, Pointer));
	Pointer.m_InputAvailable = false;
	EXPECT_FALSE(ExTooltipActive(Tooltip, 2, {}, Pointer));
	Pointer.m_InputAvailable = true;
	EXPECT_FALSE(ExTooltipActive(Tooltip, 3, {}, Pointer));
}

TEST(ExTooltips, ClosingMenuRejectsSettingsHintRegisteredEarlierInTheSameFrame)
{
	std::array<int, 9> Context{1};
	CTooltip Tooltip{nullptr, CUIRect{0, 0, 20, 20}, "ex_example", 100, true};
	Tooltip.m_SmallInstant = true;
	Tooltip.m_HoverByRect = true;
	Tooltip.m_RegisteredFrame = 42;
	Tooltip.m_RegisteredContext = Context;
	STooltipPointer Pointer;
	ASSERT_TRUE(ExTooltipActive(Tooltip, 42, Context, Pointer));

	Context[0] = 0;
	EXPECT_FALSE(ExTooltipActive(Tooltip, 42, Context, Pointer));
}

TEST(ExTooltips, ReopeningMenuRequiresFreshTooltipRegistration)
{
	std::array<int, 9> Context{1};
	CTooltip Tooltip{nullptr, CUIRect{0, 0, 20, 20}, "ex_example", 100, true};
	Tooltip.m_HoverByRect = true;
	Tooltip.m_RegisteredFrame = 42;
	Tooltip.m_RegisteredContext = Context;
	STooltipPointer Pointer;
	Context[0] = 0;
	EXPECT_FALSE(ExTooltipActive(Tooltip, 42, Context, Pointer));

	Context[0] = 1;
	EXPECT_FALSE(ExTooltipActive(Tooltip, 43, Context, Pointer));
	Tooltip.m_RegisteredFrame = 43;
	Tooltip.m_RegisteredContext = Context;
	EXPECT_TRUE(ExTooltipActive(Tooltip, 43, Context, Pointer));
}

TEST(ExTooltips, NewPageHintCanActivateInTheTransitionFrame)
{
	std::array<int, 9> Context{1};
	CTooltip Tooltip{nullptr, CUIRect{0, 0, 20, 20}, "info", 100, true};
	Tooltip.m_HoverByRect = true;
	Tooltip.m_RegisteredFrame = 42;
	Tooltip.m_RegisteredContext = Context;
	STooltipPointer Pointer;
	ASSERT_TRUE(ExTooltipActive(Tooltip, 42, Context, Pointer));

	Context[4] = 1;
	EXPECT_FALSE(ExTooltipActive(Tooltip, 42, Context, Pointer));
	Tooltip.m_RegisteredContext = Context;
	EXPECT_TRUE(ExTooltipActive(Tooltip, 42, Context, Pointer));
}

TEST(ExCardLabelHints, MovesAllGroupsIncludingAcronymsAndWarningsIntoHint)
{
	const auto Text = ExSplitCardLabel("全屏抗锯齿（FSAA）采样倍数 (可能会产生延迟)");
	EXPECT_EQ(Text.m_Label, "全屏抗锯齿采样倍数");
	EXPECT_EQ(Text.m_Hint, "FSAA\n可能会产生延迟");
}

TEST(ExCardLabelHints, UnitsAndOptionDistinctionsMoveWithoutFiltering)
{
	const auto Units = ExSplitCardLabel("Threshold (ms)");
	EXPECT_EQ(Units.m_Label, "Threshold");
	EXPECT_EQ(Units.m_Hint, "ms");
	const auto Option = ExSplitCardLabel("Show others (own team only)");
	EXPECT_EQ(Option.m_Label, "Show others");
	EXPECT_EQ(Option.m_Hint, "own team only");
}

TEST(ExCardLabelHints, NestedParenthesesStayTogetherInTheHint)
{
	const auto Text = ExSplitCardLabel("Mode （details (experimental) here） enabled");
	EXPECT_EQ(Text.m_Label, "Mode enabled");
	EXPECT_EQ(Text.m_Hint, "details (experimental) here");
}

TEST(ExCardLabelHints, IncompleteGroupsStayVisibleAndPlainWhitespaceIsUnchanged)
{
	const auto Broken = ExSplitCardLabel("Mode (unfinished");
	EXPECT_EQ(Broken.m_Label, "Mode (unfinished");
	EXPECT_TRUE(Broken.m_Hint.empty());
	const auto Plain = ExSplitCardLabel("  Plain  label  ");
	EXPECT_EQ(Plain.m_Label, "  Plain  label  ");
	EXPECT_TRUE(Plain.m_Hint.empty());
}

TEST(ExCardLabelHints, ParentheticalOnlyChoiceKeepsItsVisibleLabel)
{
	const auto Text = ExSplitCardLabel("(Follow English font)");
	EXPECT_EQ(Text.m_Label, "(Follow English font)");
	EXPECT_TRUE(Text.m_Hint.empty());
	const auto Chinese = ExSplitCardLabel("（跟随中文字体）");
	EXPECT_EQ(Chinese.m_Label, "（跟随中文字体）");
	EXPECT_TRUE(Chinese.m_Hint.empty());
}

TEST(ExCardLabelHints, CacheOwnsCallerTextAndKeepsTranslatedEntriesStable)
{
	CExCardLabelHintCache Cache;
	std::string Caller = "V-Sync (may cause delay)";
	const auto &English = Cache.Get(Caller);
	Caller = "changed";
	const auto &Chinese = Cache.Get("垂直同步（可能会产生延迟）");
	EXPECT_EQ(English.m_Label, "V-Sync");
	EXPECT_EQ(Chinese.m_Label, "垂直同步");
	EXPECT_EQ(&English, &Cache.Get("V-Sync (may cause delay)"));
	Cache.Clear();
	EXPECT_EQ(Cache.Get("Mode (new)").m_Hint, "new");
}

namespace
{
	struct SCardLabelUi
	{
		bool m_Enabled = false;
		bool CardLabelHintsEnabled() const { return m_Enabled; }
		void SetCardLabelHintsEnabled(bool Enabled) { m_Enabled = Enabled; }
	};
}

TEST(ExCardLabelHints, NestedCardAndInputScopesRestoreTheCallersState)
{
	SCardLabelUi Ui;
	{
		CExCardLabelHintScope Card(&Ui);
		EXPECT_TRUE(Ui.m_Enabled);
		{
			CExCardLabelHintScope Input(&Ui, false);
			EXPECT_FALSE(Ui.m_Enabled);
		}
		EXPECT_TRUE(Ui.m_Enabled);
	}
	EXPECT_FALSE(Ui.m_Enabled);
}

TEST(ExTooltips, ShortGapKeepsVisibleBubbleAndNextTargetSkipsEntrance)
{
	CTooltip First, Next;
	CExTooltipHoverState Hover;
	Hover.Update(First, 10.0);
	Hover.Update(First, 11.0);
	EXPECT_TRUE(Hover.Retain(11.1));
	EXPECT_TRUE(Hover.Retain(11.2));
	EXPECT_GE(Hover.Update(Next, 11.2), CExTooltipHoverState::FADE_IN_SECONDS);
}

TEST(ExTooltips, GapTimeoutRestoresTheNextTargetsDelay)
{
	CTooltip First, Next;
	CExTooltipHoverState Hover;
	Hover.Update(First, 10.0);
	Hover.Update(First, 11.0);
	EXPECT_FALSE(Hover.Retain(11.3));
	EXPECT_LT(Hover.Update(Next, 11.31), 0.0f);
}

TEST(ExTooltips, GapBeforeAnyVisibleBubbleDoesNotRetainAContainer)
{
	CTooltip Tooltip;
	CExTooltipHoverState Hover;
	Hover.Update(Tooltip, 10.0);
	EXPECT_FALSE(Hover.Retain(10.1));
	EXPECT_LT(Hover.Update(Tooltip, 10.5), 0.0f);
}

TEST(ExTooltips, TargetChangeAfterLongFrameDoesNotReuseExpiredVisibility)
{
	CTooltip First, Next;
	CExTooltipHoverState Hover;
	Hover.Update(First, 10.0);
	Hover.Update(First, 11.0);
	EXPECT_LT(Hover.Update(Next, 11.5), 0.0f);
}

TEST(ExTooltips, MotionStartsAtCurrentPositionAndSettlesOnTheNextTarget)
{
	g_Config.m_ExUiMotionLevel = 2;
	CExTooltipMotionState Motion;
	const CUIRect First{10, 20, 100, 30}, Next{110, 120, 200, 50};
	EXPECT_FLOAT_EQ(Motion.Update(First, 0, true).x, First.x);
	EXPECT_FLOAT_EQ(Motion.Update(Next, 1, true).x, First.x);
	const auto Middle = Motion.Update(Next, 1.08, true);
	EXPECT_GT(Middle.x, First.x);
	EXPECT_LT(Middle.x, Next.x);
	EXPECT_GT(Middle.w, First.w);
	EXPECT_LT(Middle.w, Next.w);
	const auto NearTarget = Motion.Update(Next, 1.2, true);
	EXPECT_NEAR(NearTarget.x, Next.x, 1.5f);
	EXPECT_NEAR(NearTarget.y, Next.y, 1.5f);
	EXPECT_NEAR(NearTarget.w, Next.w, 1.5f);
	EXPECT_NEAR(NearTarget.h, Next.h, 1.5f);

	const auto Settled = Motion.Update(Next, 1.45, true);
	EXPECT_FLOAT_EQ(Settled.x, Next.x);
	EXPECT_FLOAT_EQ(Settled.y, Next.y);
	EXPECT_FLOAT_EQ(Settled.w, Next.w);
	EXPECT_FLOAT_EQ(Settled.h, Next.h);
}

TEST(ExTooltips, RapidRetargetingContinuesFromTheVisibleRectangle)
{
	g_Config.m_ExUiMotionLevel = 2;
	CExTooltipMotionState Motion;
	const CUIRect First{0, 0, 100, 30}, Second{100, 50, 100, 30}, Third{200, 150, 100, 30};
	Motion.Update(First, 0, true);
	Motion.Update(Second, 1, true);
	const auto Before = Motion.Update(Second, 1.08, true);
	const auto After = Motion.Update(Third, 1.08, true);
	EXPECT_FLOAT_EQ(After.x, Before.x);
	EXPECT_FLOAT_EQ(After.y, Before.y);
	EXPECT_NEAR(Motion.Update(Third, 1.3, true).x, Third.x, 0.5f);
}

TEST(ExTooltips, DisabledMotionAndPageResetPlaceTheBubbleImmediately)
{
	// 禁用/重置的即时落点不依赖动效等级，等级归零保持断言语义不变。
	g_Config.m_ExUiMotionLevel = 0;
	CExTooltipMotionState Motion;
	Motion.Update({0, 0, 100, 30}, 0, true);
	EXPECT_FLOAT_EQ(Motion.Update({100, 100, 100, 30}, 1, false).x, 100);
	Motion.Clear();
	EXPECT_FLOAT_EQ(Motion.Update({200, 100, 100, 30}, 1.1, true).x, 200);
}

TEST(ExTooltips, FullWidthBubbleKeepsTheLeftMarginAtFractionalScale)
{
	// 600×900 窗口在 125% 界面缩放下的逻辑尺寸，使用 11 号提示字。
	const CUIRect Screen{0.0f, 0.0f, 320.0f, 480.0f};
	constexpr float Margin = 4.4f;
	const CUIRect Rect = ExTooltipRect({250, 100, 20, 20}, Screen, vec2(320, 36), Margin);
	EXPECT_GE(Rect.x, Margin);
	EXPECT_FLOAT_EQ(Rect.w, 311.2f);
}

namespace
{
	struct STooltipContainerRenderer
	{
		int m_Created = 0;
		int m_Updated = 0;
		int m_Deleted = 0;
		int m_Deferred = 0;
		bool m_FailRecreate = false;
		std::string m_Text;
		STextContainerLayout GetTextContainerLayout() const { return {}; }
		void RecreateTextContainer(STextContainerIndex &Index, CTextCursor *pCursor, const char *pText)
		{
			DeleteTextContainer(Index);
			RecreateTextContainerSoft(Index, pCursor, pText);
		}
		void RecreateTextContainerSoft(STextContainerIndex &Index, CTextCursor *pCursor, const char *pText)
		{
			if(!Index.Valid())
				Index.m_Index = ++m_Created;
			++m_Updated;
			m_Text = pText;
			if(m_FailRecreate)
				throw std::bad_alloc();
			EXPECT_FLOAT_EQ(pCursor->m_StartX, 0);
			EXPECT_FLOAT_EQ(pCursor->m_StartY, 0);
		}
		void ReleaseTemporaryTextContainer(STextContainerIndex &Index) noexcept
		{
			if(Index.m_Index >= 0)
				++m_Deferred;
			Index.Reset();
		}
		void DeleteTextContainer(STextContainerIndex &Index)
		{
			if(Index.m_Index >= 0)
				++m_Deleted;
			Index.Reset();
		}
	};
}

TEST(ExTooltipTextCache, MovingAndChangingContentKeepTheSameContainer)
{
	CExTooltipTextCache Cache;
	STooltipContainerRenderer Render;
	Cache.Update(Render, ExTooltipTextCursor({10, 20, 100, 40}, 10, 100, 0), "first");
	const int Index = Cache.Index().m_Index;
	Cache.Update(Render, ExTooltipTextCursor({200, 300, 100, 40}, 10, 100, 0), "first");
	EXPECT_EQ(Render.m_Updated, 1);
	Cache.Update(Render, ExTooltipTextCursor({200, 300, 100, 40}, 10, 100, 0), "next");
	EXPECT_EQ(Cache.Index().m_Index, Index);
	EXPECT_EQ(Render.m_Text, "next");
	EXPECT_EQ(Render.m_Created, 1);
	EXPECT_EQ(Render.m_Updated, 2);
	EXPECT_EQ(Render.m_Deleted, 0);
	Cache.Clear(Render);
	EXPECT_EQ(Render.m_Deleted, 1);
	EXPECT_FALSE(Cache.Index().Valid());
}

TEST(ExTooltipTextCache, ScaleWrapAndLineLimitChangesUpdateLayoutWithoutReleasingTheContainer)
{
	CExTooltipTextCache Cache;
	STooltipContainerRenderer Render;
	Cache.Update(Render, ExTooltipTextCursor({}, 10, 100, 0), "text");
	Cache.Update(Render, ExTooltipTextCursor({}, 12, 100, 0), "text");
	Cache.Update(Render, ExTooltipTextCursor({}, 12, 80, 0), "text");
	Cache.Update(Render, ExTooltipTextCursor({}, 12, 80, 1), "text");
	EXPECT_EQ(Render.m_Created, 1);
	EXPECT_EQ(Render.m_Updated, 4);
	EXPECT_EQ(Render.m_Deleted, 0);
}

TEST(ExTooltipTextCache, ClosingAndReopeningCreatesAFreshContainer)
{
	CExTooltipTextCache Cache;
	STooltipContainerRenderer Render;
	Cache.Update(Render, ExTooltipTextCursor({}, 10, 100, 0), "text");
	Cache.Clear(Render);
	Cache.Update(Render, ExTooltipTextCursor({}, 10, 100, 0), "text");
	EXPECT_TRUE(Cache.Index().Valid());
	EXPECT_EQ(Render.m_Created, 2);
	EXPECT_EQ(Render.m_Deleted, 1);
}

TEST(ExTooltipTextCache, FailedFirstCreateReleasesTheSlotAndRetries)
{
	CExTooltipTextCache Cache;
	STooltipContainerRenderer Render;
	const CTextCursor Cursor = ExTooltipTextCursor({}, 10, 100, 0);

	Render.m_FailRecreate = true;
	Cache.Update(Render, Cursor, "first");
	EXPECT_FALSE(Cache.Index().Valid());
	EXPECT_EQ(Render.m_Deferred, 1);

	Render.m_FailRecreate = false;
	Cache.Update(Render, Cursor, "first");
	EXPECT_TRUE(Cache.Index().Valid());
	EXPECT_EQ(Render.m_Text, "first");
	EXPECT_EQ(Render.m_Created, 2);
}

TEST(ExTooltipTextCache, FailedReflowDoesNotLeaveAPartialContainerForThePreviousText)
{
	CExTooltipTextCache Cache;
	STooltipContainerRenderer Render;
	const CTextCursor Cursor = ExTooltipTextCursor({}, 10, 100, 0);
	Cache.Update(Render, Cursor, "first");

	Render.m_FailRecreate = true;
	Cache.Update(Render, Cursor, "next");
	EXPECT_FALSE(Cache.Index().Valid());
	EXPECT_EQ(Render.m_Deferred, 1);

	Render.m_FailRecreate = false;
	Cache.Update(Render, Cursor, "first");
	EXPECT_TRUE(Cache.Index().Valid());
	EXPECT_EQ(Render.m_Text, "first");
	EXPECT_EQ(Render.m_Created, 2);
}

TEST(ExTooltips, UniformTextScaleFitsBothDimensionsAndCentersTheTargetLayout)
{
	const CUIRect Screen{100, 50, 400, 200};
	const CUIRect Layout{200, 100, 100, 80};
	for(const CUIRect Bubble : std::array<CUIRect, 2>{{{120, 60, 200, 20}, {200, 70, 20, 120}}})
	{
		SCOPED_TRACE(Bubble.w);
		const auto Projection = ExTooltipTextProjection(Screen, Layout, Bubble);
		const auto Project = [&](vec2 Point) {
			return vec2(Screen.x + (Point.x - Projection.x) * Screen.w / Projection.w,
				Screen.y + (Point.y - Projection.y) * Screen.h / Projection.h);
		};
		const vec2 Center = Project(Layout.Center());
		EXPECT_NEAR(Center.x, Bubble.Center().x, 0.001f);
		EXPECT_NEAR(Center.y, Bubble.Center().y, 0.001f);
		const vec2 TopLeft = Project(Layout.TopLeft());
		const vec2 BottomRight = Project(Layout.TopLeft() + vec2(Layout.w, Layout.h));
		EXPECT_GE(TopLeft.x, Bubble.x - 0.001f);
		EXPECT_GE(TopLeft.y, Bubble.y - 0.001f);
		EXPECT_LE(BottomRight.x, Bubble.x + Bubble.w + 0.001f);
		EXPECT_LE(BottomRight.y, Bubble.y + Bubble.h + 0.001f);
		EXPECT_NEAR((BottomRight.x - TopLeft.x) / Layout.w, (BottomRight.y - TopLeft.y) / Layout.h, 0.001f);
	}
}

TEST(ExTooltips, DisabledMotionRestoresTargetSizeAndUnmodifiedTextProjection)
{
	const CUIRect Screen{100, 50, 400, 200};
	const CUIRect Target{200, 100, 120, 60};
	CExTooltipMotionState Motion;
	Motion.Update({120, 70, 200, 20}, 0, true);
	const auto Bubble = ExTooltipAnimatedRect(Motion.Update(Target, 1, false), Screen, ExTooltipScale(0, false));
	EXPECT_FLOAT_EQ(Bubble.x, Target.x);
	EXPECT_FLOAT_EQ(Bubble.y, Target.y);
	EXPECT_FLOAT_EQ(Bubble.w, Target.w);
	EXPECT_FLOAT_EQ(Bubble.h, Target.h);
	EXPECT_FLOAT_EQ(ExTooltipTextScale(Target, Bubble), 1);
	const auto Projection = ExTooltipTextProjection(Screen, Target, Bubble);
	EXPECT_FLOAT_EQ(Projection.x, Screen.x);
	EXPECT_FLOAT_EQ(Projection.y, Screen.y);
	EXPECT_FLOAT_EQ(Projection.w, Screen.w);
	EXPECT_FLOAT_EQ(Projection.h, Screen.h);
}

TEST(ExTooltips, EmptyLayoutOrBubbleDoesNotCreateAnInvalidProjection)
{
	const CUIRect Screen{100, 50, 400, 200};
	for(const CUIRect Empty : std::array<CUIRect, 2>{{{0, 0, 0, 30}, {0, 0, 100, 0}}})
	{
		EXPECT_FLOAT_EQ(ExTooltipTextScale(Empty, Screen), 0);
		EXPECT_FLOAT_EQ(ExTooltipTextScale(Screen, Empty), 0);
		const auto Projection = ExTooltipTextProjection(Screen, Empty, Screen);
		EXPECT_FLOAT_EQ(Projection.x, Screen.x);
		EXPECT_FLOAT_EQ(Projection.y, Screen.y);
		EXPECT_FLOAT_EQ(Projection.w, Screen.w);
		EXPECT_FLOAT_EQ(Projection.h, Screen.h);
	}
}

TEST(ExTooltips, RegisteredClippedSourceClearsGraceAndRestoresDelayAfterRecovery)
{
	CTooltip Tooltip;
	CExTooltipHoverState Hover;
	Hover.Update(Tooltip, 10.0);
	ASSERT_GE(Hover.Update(Tooltip, 11.0), 0);
	const CUIRect Clip{0, 0, 100, 100};
	ExTooltipRecordSource(Tooltip, 42, {0, 110, 80, 20}, &Clip, vec2(20, 120));
	EXPECT_FALSE(Hover.Retain(11.05, &Tooltip, 42));
	ExTooltipRecordSource(Tooltip, 43, {0, 0, 80, 20}, &Clip, vec2(20, 10));
	EXPECT_TRUE(Tooltip.m_SourceAvailable);
	EXPECT_LT(Hover.Update(Tooltip, 11.1), 0);
	EXPECT_GE(Hover.Update(Tooltip, 12.0), 0);
}

TEST(ExTooltips, PointerOverClippedPartDoesNotRetainAPartiallyVisibleSource)
{
	CTooltip Tooltip;
	Tooltip.m_Rect = {0, 0, 80, 40};
	Tooltip.m_HoverByRect = true;
	Tooltip.m_OnScreen = true;
	Tooltip.m_RegisteredFrame = 42;
	const CUIRect Clip{0, 0, 100, 20};
	ExTooltipRecordSource(Tooltip, 42, Tooltip.m_Rect, &Clip, vec2(10, 30));
	STooltipPointer Pointer;
	Pointer.m_Position = vec2(10, 30);
	EXPECT_FALSE(ExTooltipActive(Tooltip, 42, {}, Pointer));
	CExTooltipHoverState Hover;
	Hover.Update(Tooltip, 10.0);
	Hover.Update(Tooltip, 11.0);
	EXPECT_FALSE(Hover.Retain(11.05, &Tooltip, 42));
}

TEST(ExTooltips, ExplicitEmptyTextClearsVisibleGrace)
{
	CTooltip Tooltip;
	CExTooltipHoverState Hover;
	Hover.Update(Tooltip, 10.0);
	Hover.Update(Tooltip, 11.0);
	ExTooltipRecordSource(Tooltip, 42, {0, 0, 80, 20}, nullptr, vec2(10, 10), false);
	EXPECT_FALSE(Hover.Retain(11.05, &Tooltip, 42));
}

TEST(ExTooltips, CollapsedSourceRectClearsVisibleGrace)
{
	CTooltip Tooltip;
	CExTooltipHoverState Hover;
	Hover.Update(Tooltip, 10.0);
	Hover.Update(Tooltip, 11.0);
	ExTooltipRecordSource(Tooltip, 42, {0, 0, 80, 0}, nullptr, vec2(10, 10));
	EXPECT_FALSE(Hover.Retain(11.05, &Tooltip, 42));
}

TEST(ExTooltips, VisibleRegisteredSourceAllowsPointerGapAndImmediateSwitch)
{
	CTooltip First, Next;
	CExTooltipHoverState Hover;
	Hover.Update(First, 10.0);
	Hover.Update(First, 11.0);
	const CUIRect Clip{0, 0, 100, 100};
	ExTooltipRecordSource(First, 42, {0, 0, 80, 20}, &Clip, vec2(90, 30));
	EXPECT_TRUE(Hover.Retain(11.05, &First, 42));
	EXPECT_GE(Hover.Update(Next, 11.1), CExTooltipHoverState::FADE_IN_SECONDS);
}

TEST(ExTooltips, MissingRegistrationKeepsOnlyBoundedGraceWithoutGuessingSourceLifetime)
{
	CTooltip Tooltip;
	CExTooltipHoverState Hover;
	Hover.Update(Tooltip, 10.0);
	Hover.Update(Tooltip, 11.0);
	ExTooltipRecordSource(Tooltip, 41, {0, 0, 80, 0}, nullptr, vec2(10, 10));
	// 旧帧无效证据不能推断本帧来源已卸载；仍保留远程跨间隙用途。
	EXPECT_TRUE(Hover.Retain(11.05, &Tooltip, 42));
	EXPECT_FLOAT_EQ(Hover.RetainAlpha(11.05, true), 1.0f);
	EXPECT_TRUE(Hover.Retain(11.2, nullptr, 42));
	EXPECT_LT(Hover.RetainAlpha(11.2, true), 1.0f);
	EXPECT_GT(Hover.RetainAlpha(11.2, true), 0.0f);
	EXPECT_FLOAT_EQ(Hover.RetainAlpha(11.2, false), 1.0f);
	EXPECT_FALSE(Hover.Retain(11.3, &Tooltip, 42));
	EXPECT_FLOAT_EQ(Hover.RetainAlpha(11.3, true), 0.0f);
	EXPECT_LT(Hover.Update(Tooltip, 11.31), 0);
}
