// ExAnim 行为测试：dropdown。
// 请抬头享受阳光｜日子很好 我很我---------致咩子
#include <engine/shared/config.h>

#include <game/client/ExUi/ExAnim.h>
#include <game/client/ExUi/ExAnimCurves.h>
#include <game/client/ExUi/ExAnimResolve.h>
#include <game/client/ExUi/ExDropdown.h>
#include <game/client/ExUi/ExPopupPointer.h>
#include <game/client/ExUi/ExPopupSource.h>
#include <game/client/ExUi/ExScroll.h>
#include <game/client/ExUi/ExTree.h>
#include <game/client/ExUi/SecondaryPanel.h>
#include <game/client/ExUi/SettingsCardGeometry.h>
#include <game/client/ExUi/SettingsPageLayout.h>
#include <game/client/ExUi/UiContext.h>
#include <game/client/ExUi/UiFormLogic.h>
#include <game/client/ExUi/UiForms.h>
#include <game/client/ExUi/UiMotion.h>
#include <game/client/ExUi/UiOverlays.h>
#include <game/client/ExUi/UiTheme.h>
#include <game/client/ExUi/UiTokens.h>
#include <game/client/components/exclient/translate/translate_ui_common.h>
#include <game/client/ui_listbox.h>
#include <game/client/ui_rect.h>
#include <game/client/ui_scrollregion.h>

#include <gtest/gtest.h>
#include <test/test.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace
{
	class CExDropdownVisualStyleTest : public ::testing::Test
	{
		unsigned m_TriggerColor = g_Config.m_ExUiControlColor;
		int m_TriggerOpacity = g_Config.m_ExUiControlOpacity;
		unsigned m_ListColor = g_Config.m_ExUiLayerColor;
		int m_ListOpacity = g_Config.m_ExUiLayerOpacity;
		unsigned m_BorderColor = g_Config.m_ExUiCardBorderColor;
		unsigned m_AccentColor = g_Config.m_ExUiAccentColor;
		int m_AccentOpacity = g_Config.m_ExUiAccentOpacity;

	protected:
		void SetUp() override
		{
			g_Config.m_ExUiControlColor = ColorHSLA(0.15f, 0.6f, 0.4f).Pack(false);
			g_Config.m_ExUiControlOpacity = 35;
			g_Config.m_ExUiLayerColor = ColorHSLA(0.7f, 0.4f, 0.3f).Pack(false);
			g_Config.m_ExUiLayerOpacity = 45;
			g_Config.m_ExUiCardBorderColor = ColorHSLA(0.2f, 0.3f, 0.7f, 0.8f).Pack(true);
			// 选中项已并入强调色：这里改强调色，验证下拉的激活条目跟随它。
			g_Config.m_ExUiAccentColor = ColorHSLA(0.5f, 0.7f, 0.4f).Pack(false);
			g_Config.m_ExUiAccentOpacity = 100;
		}

		void TearDown() override
		{
			g_Config.m_ExUiControlColor = m_TriggerColor;
			g_Config.m_ExUiControlOpacity = m_TriggerOpacity;
			g_Config.m_ExUiLayerColor = m_ListColor;
			g_Config.m_ExUiLayerOpacity = m_ListOpacity;
			g_Config.m_ExUiCardBorderColor = m_BorderColor;
			g_Config.m_ExUiAccentColor = m_AccentColor;
			g_Config.m_ExUiAccentOpacity = m_AccentOpacity;
		}
	};
}

TEST(UiV2DropdownGeometry, PositionsPopupRelativeToScrolledAnchor)
{
	CUIRect Viewport;
	Viewport.x = 0.0f;
	Viewport.y = 0.0f;
	Viewport.w = 320.0f;
	Viewport.h = 240.0f;
	CUIRect Anchor;
	Anchor.x = 48.0f;
	Anchor.y = 18.0f;
	Anchor.w = 120.0f;
	Anchor.h = 24.0f;
	SExDropdownGeometryConfig Config;
	Config.m_Width = Anchor.w;
	Config.m_Height = 80.0f;
	Config.m_Gap = 4.0f;
	Config.m_Margin = 8.0f;

	const SExDropdownGeometryResult Result = ExComputeDropdownPopupGeometry(Anchor, Viewport, Config);

	EXPECT_TRUE(Result.m_AnchorVisible);
	EXPECT_TRUE(Result.m_PlacedBelow);
	EXPECT_NEAR(Result.m_Rect.x, Anchor.x, 0.001f);
	EXPECT_NEAR(Result.m_Rect.y, Anchor.y + Anchor.h + Config.m_Gap, 0.001f);
	EXPECT_NEAR(Result.m_Rect.w, Anchor.w, 0.001f);
	EXPECT_NEAR(Result.m_Rect.h, Config.m_Height, 0.001f);
}
TEST(UiV2DropdownGeometry, RejectsPartiallyVisibleAnchorBeforeOpening)
{
	const CUIRect Viewport{0.0f, 0.0f, 320.0f, 240.0f};
	const CUIRect Anchor{48.0f, -18.0f, 120.0f, 24.0f};
	SExDropdownGeometryConfig Config;
	Config.m_Width = Anchor.w;
	Config.m_Height = 80.0f;
	Config.m_Gap = 4.0f;
	Config.m_Margin = 8.0f;

	const SExDropdownGeometryResult Result = ExComputeDropdownPopupGeometry(Anchor, Viewport, Config);

	EXPECT_FALSE(Result.m_AnchorVisible);
}
TEST_F(CExDropdownVisualStyleTest, SettingsTriggerUsesButtonSurfaceAndKeepsIndependentPopupTheme)
{
	const SUiTheme Theme = ResolveUiTheme(ColorHSLA(0.20f, 0.50f, 0.40f, 1.0f), 0.75f);
	// 弹层边框由调用点显式传入（与设置卡片边框同源），不再取主题强调色。
	const ColorRGBA CardBorder = ColorRGBA(0.30f, 0.42f, 0.55f, 0.80f);
	const SUiTheme PopupTheme = ResolveSecondaryPanelTheme(0x97FFA6, 45, 0xFFFFFF);
	const SExDropdownVisualStyle Style = ExSettingsDropdownVisualStyle(Theme, CardBorder, PopupTheme);
	EXPECT_EQ(Style.m_TriggerColor, ResolveConfiguredControlSurface());
	// 按钮与弹层拥有独立主题；弹层透明度不能被最低不透明度覆盖。
	EXPECT_FLOAT_EQ(Style.m_PopupBackgroundColor.r, PopupTheme.m_Surface.r);
	EXPECT_FLOAT_EQ(Style.m_PopupBackgroundColor.g, PopupTheme.m_Surface.g);
	EXPECT_FLOAT_EQ(Style.m_PopupBackgroundColor.b, PopupTheme.m_Surface.b);
	EXPECT_FLOAT_EQ(Style.m_PopupBackgroundColor.a, PopupTheme.m_Surface.a);
	EXPECT_TRUE(Style.m_TransparentEntries);
	EXPECT_FLOAT_EQ(Style.m_PopupBorderColor.r, CardBorder.r);
	EXPECT_FLOAT_EQ(Style.m_PopupBorderColor.g, CardBorder.g);
	EXPECT_FLOAT_EQ(Style.m_PopupBorderColor.b, CardBorder.b);
	EXPECT_FLOAT_EQ(Style.m_PopupBorderColor.a, CardBorder.a);
	EXPECT_FLOAT_EQ(Style.m_ActiveEntryColor.r, Theme.m_Selected.r);
	EXPECT_FLOAT_EQ(Style.m_ActiveEntryColor.g, Theme.m_Selected.g);
	EXPECT_FLOAT_EQ(Style.m_ActiveEntryColor.b, Theme.m_Selected.b);
	EXPECT_FLOAT_EQ(Style.m_ActiveEntryColor.a, Theme.m_Selected.a);
}
TEST(UiV2DropdownGeometry, FlipsAboveWhenBelowWouldOverflow)
{
	CUIRect Viewport;
	Viewport.x = 0.0f;
	Viewport.y = 0.0f;
	Viewport.w = 320.0f;
	Viewport.h = 240.0f;
	CUIRect Anchor;
	Anchor.x = 48.0f;
	Anchor.y = 210.0f;
	Anchor.w = 120.0f;
	Anchor.h = 24.0f;
	SExDropdownGeometryConfig Config;
	Config.m_Width = Anchor.w;
	Config.m_Height = 96.0f;
	Config.m_Gap = 4.0f;
	Config.m_Margin = 8.0f;

	const SExDropdownGeometryResult Result = ExComputeDropdownPopupGeometry(Anchor, Viewport, Config);

	EXPECT_TRUE(Result.m_AnchorVisible);
	EXPECT_FALSE(Result.m_PlacedBelow);
	EXPECT_NEAR(Result.m_Rect.y, Anchor.y - Config.m_Gap - Config.m_Height, 0.001f);
}
TEST(UiV2DropdownGeometry, ClipsToCompleteRowsInsteadOfShowingAHalfRow)
{
	const CUIRect Viewport{0.0f, 0.0f, 320.0f, 240.0f};
	const CUIRect Anchor{48.0f, 168.0f, 120.0f, 24.0f};
	SExDropdownGeometryConfig Config;
	Config.m_Width = Anchor.w;
	Config.m_Height = 160.0f;
	Config.m_Gap = 4.0f;
	Config.m_Margin = 8.0f;
	Config.m_RowHeight = 20.0f;
	Config.m_RowSpacing = 4.0f;

	const SExDropdownGeometryResult Result = ExComputeDropdownPopupGeometry(Anchor, Viewport, Config);

	EXPECT_TRUE(Result.m_PopupVisible);
	EXPECT_FALSE(Result.m_PlacedBelow);
	EXPECT_NEAR(Result.m_Rect.h, 140.0f, 0.001f);
	EXPECT_NEAR(std::fmod(Result.m_Rect.h, Config.m_RowHeight + Config.m_RowSpacing), 20.0f, 0.001f);
}
TEST(UiV2DropdownGeometry, AlignToAnchorSkipsHorizontalClamping)
{
	const CUIRect Viewport{0.0f, 0.0f, 320.0f, 240.0f};
	// 锚点右缘贴住 viewport 右缘（水平方向超出可用区 Margin）。
	const CUIRect Anchor{200.0f, 40.0f, 120.0f, 24.0f};
	SExDropdownGeometryConfig Config;
	Config.m_Width = Anchor.w;
	Config.m_Height = 80.0f;
	Config.m_Gap = 4.0f;
	Config.m_Margin = 8.0f;
	Config.m_AlignToAnchor = true;

	// 对齐模式（外框包裹下拉）：宽度与左缘严格保持，不做水平钳制，
	// 渲染端的锚点对齐判定才能稳定成立。
	const SExDropdownGeometryResult Aligned = ExComputeDropdownPopupGeometry(Anchor, Viewport, Config);
	EXPECT_NEAR(Aligned.m_Rect.x, Anchor.x, 0.001f);
	EXPECT_NEAR(Aligned.m_Rect.w, Anchor.w, 0.001f);
	EXPECT_TRUE(Aligned.m_PopupVisible);
	EXPECT_TRUE(Aligned.m_PlacedBelow);

	// 普通模式：同样的布局会被钳进 viewport（左缘左移）。
	Config.m_AlignToAnchor = false;
	const SExDropdownGeometryResult Clamped = ExComputeDropdownPopupGeometry(Anchor, Viewport, Config);
	EXPECT_LT(Clamped.m_Rect.x, Anchor.x - 0.5f);
}
TEST(UiV2DropdownGeometry, EmptyMessageDoesNotReservePhantomTextHeight)
{
	EXPECT_FLOAT_EQ(ExDropdownFixedHeight(false, 18.0f, 16.0f), 16.0f);
	EXPECT_FLOAT_EQ(ExDropdownFixedHeight(true, 18.0f, 16.0f), 34.0f);

	const CUIRect Viewport{0.0f, 0.0f, 320.0f, 260.0f};
	const CUIRect Anchor{48.0f, 8.0f, 120.0f, 24.0f};
	SExDropdownGeometryConfig Config;
	Config.m_Width = Anchor.w;
	Config.m_RowHeight = 20.0f;
	Config.m_RowSpacing = 4.0f;
	Config.m_FixedHeight = ExDropdownFixedHeight(false, 18.0f, 16.0f);
	Config.m_Height = Config.m_FixedHeight + 8.0f * Config.m_RowHeight + 7.0f * Config.m_RowSpacing;

	const SExDropdownGeometryResult Result = ExComputeDropdownPopupGeometry(Anchor, Viewport, Config);

	EXPECT_TRUE(Result.m_PlacedBelow);
	EXPECT_NEAR(Result.m_Rect.h, Config.m_Height, 0.001f);
}
TEST(UiV2DropdownGeometry, ChoosesTheSideWithMoreCompleteRowsWhenBothSidesAreShort)
{
	const CUIRect Viewport{0.0f, 0.0f, 320.0f, 180.0f};
	const CUIRect Anchor{48.0f, 90.0f, 120.0f, 24.0f};
	SExDropdownGeometryConfig Config;
	Config.m_Width = Anchor.w;
	Config.m_Height = 160.0f;
	Config.m_Gap = 4.0f;
	Config.m_Margin = 8.0f;
	Config.m_RowHeight = 20.0f;
	Config.m_RowSpacing = 4.0f;

	const SExDropdownGeometryResult Result = ExComputeDropdownPopupGeometry(Anchor, Viewport, Config);

	EXPECT_TRUE(Result.m_PopupVisible);
	EXPECT_GT(Result.m_Rect.h, 0.0f);
	EXPECT_LE(Result.m_Rect.y + Result.m_Rect.h, Anchor.y - Config.m_Gap + 0.001f);
	EXPECT_NEAR(std::fmod(Result.m_Rect.h, Config.m_RowHeight + Config.m_RowSpacing), 20.0f, 0.001f);
}
TEST(UiV2DropdownGeometry, ClampsOversizedPopupInsideViewportMargins)
{
	CUIRect Viewport;
	Viewport.x = 10.0f;
	Viewport.y = 20.0f;
	Viewport.w = 120.0f;
	Viewport.h = 90.0f;
	CUIRect Anchor;
	Anchor.x = 100.0f;
	Anchor.y = 130.0f;
	Anchor.w = 80.0f;
	Anchor.h = 20.0f;
	SExDropdownGeometryConfig Config;
	Config.m_Width = 200.0f;
	Config.m_Height = 120.0f;
	Config.m_Gap = 4.0f;
	Config.m_Margin = 6.0f;

	const SExDropdownGeometryResult Result = ExComputeDropdownPopupGeometry(Anchor, Viewport, Config);

	EXPECT_FALSE(Result.m_AnchorVisible);
	EXPECT_TRUE(Result.m_Clamped);
	EXPECT_NEAR(Result.m_Rect.x, Viewport.x + Config.m_Margin, 0.001f);
	EXPECT_NEAR(Result.m_Rect.y, Viewport.y + Config.m_Margin, 0.001f);
	EXPECT_NEAR(Result.m_Rect.w, Viewport.w - Config.m_Margin * 2.0f, 0.001f);
	EXPECT_NEAR(Result.m_Rect.h, Viewport.h - Config.m_Margin * 2.0f, 0.001f);
}
TEST(UiV2DropdownGeometry, KeepsPopupVisibleWhenAnchorScrolledOut)
{
	CUIRect Viewport;
	Viewport.x = 0.0f;
	Viewport.y = 0.0f;
	Viewport.w = 320.0f;
	Viewport.h = 240.0f;
	CUIRect Anchor;
	Anchor.x = 48.0f;
	Anchor.y = -160.0f;
	Anchor.w = 120.0f;
	Anchor.h = 24.0f;
	SExDropdownGeometryConfig Config;
	Config.m_Width = Anchor.w;
	Config.m_Height = 80.0f;
	Config.m_Gap = 4.0f;
	Config.m_Margin = 8.0f;

	const SExDropdownGeometryResult Result = ExComputeDropdownPopupGeometry(Anchor, Viewport, Config);

	EXPECT_FALSE(Result.m_AnchorVisible);
	EXPECT_TRUE(Result.m_PopupVisible);
	EXPECT_TRUE(Result.m_Clamped);
	EXPECT_GE(Result.m_Rect.y, Viewport.y + Config.m_Margin);
	EXPECT_LE(Result.m_Rect.y + Result.m_Rect.h, Viewport.y + Viewport.h - Config.m_Margin);
}
TEST(UiV2DropdownGeometry, MarksPopupInvisibleWhenViewportHasNoUsableArea)
{
	CUIRect Viewport;
	Viewport.x = 0.0f;
	Viewport.y = 0.0f;
	Viewport.w = 12.0f;
	Viewport.h = 12.0f;
	CUIRect Anchor;
	Anchor.x = 4.0f;
	Anchor.y = 4.0f;
	Anchor.w = 16.0f;
	Anchor.h = 16.0f;
	SExDropdownGeometryConfig Config;
	Config.m_Width = 120.0f;
	Config.m_Height = 80.0f;
	Config.m_Margin = 8.0f;

	const SExDropdownGeometryResult Result = ExComputeDropdownPopupGeometry(Anchor, Viewport, Config);

	EXPECT_FALSE(Result.m_PopupVisible);
	EXPECT_NEAR(Result.m_Rect.w, 0.0f, 0.001f);
	EXPECT_NEAR(Result.m_Rect.h, 0.0f, 0.001f);
}
TEST(UiV2DropdownGeometry, AnchorMustRemainFullyInsideItsOwningContainer)
{
	const CUIRect Viewport{10.0f, 20.0f, 200.0f, 100.0f};
	EXPECT_TRUE(ExDropdownAnchorVisible({20.0f, 30.0f, 80.0f, 20.0f}, Viewport));
	EXPECT_TRUE(ExDropdownAnchorVisible(Viewport, Viewport));
	// 布局浮点误差不能让贴着卡片底边的下拉框在下一帧立即关闭。
	EXPECT_TRUE(ExDropdownAnchorVisible({20.0f, 99.999f, 80.0f, 20.01f}, Viewport));
	EXPECT_FALSE(ExDropdownAnchorVisible({9.0f, 30.0f, 80.0f, 20.0f}, Viewport));
	EXPECT_TRUE(ExDropdownAnchorVisible({20.0f, 105.0f, 80.0f, 20.0f}, Viewport));
	EXPECT_FALSE(ExDropdownAnchorVisible({20.0f, 111.0f, 80.0f, 20.0f}, Viewport));
	EXPECT_TRUE(ExDropdownAnchorVisible({20.0f, 19.0f, 80.0f, 20.0f}, Viewport));
	EXPECT_FALSE(ExDropdownAnchorVisible({20.0f, 30.0f, 0.0f, 20.0f}, Viewport));
}
TEST(UiV2DropdownScroll, ActiveItemOnlyRequestsAutoScrollOnOpenOrKeyboardNavigation)
{
	EXPECT_TRUE(ExDropdownActiveItemShouldScrollIntoView(true, true));
	EXPECT_FALSE(ExDropdownActiveItemShouldScrollIntoView(false, true));
	EXPECT_FALSE(ExDropdownActiveItemShouldScrollIntoView(true, false));
	EXPECT_FALSE(ExDropdownShouldRequestActiveScroll(true, 4, 4));
	EXPECT_FALSE(ExDropdownShouldRequestActiveScroll(false, 4, 5));
	EXPECT_TRUE(ExDropdownShouldRequestActiveScroll(true, 4, 5));
}
TEST(UiV2DropdownScroll, DraggedPopupOffsetSurvivesFollowingFrameWithoutNewTarget)
{
	const SExScrollMetrics Metrics{160.0f, 320.0f};
	SExScrollConfig Config;
	Config.m_WheelScale = 20.0f;
	Config.m_NativeWheelAnimationTime = 0.0f;
	CExScrollState State;

	// 模拟打开后滚轮向下，再模拟用户把滚动条拖到末尾。
	State.AddWheelImpulse(-120.0f, Metrics, Config);
	State.SetOffset(Metrics.MaxOffset(), Metrics, Config);
	ASSERT_FLOAT_EQ(State.Offset(), Metrics.MaxOffset());

	// 下一个绘制帧没有 active-index 变化时不应自动定位回顶部。
	State.Advance(1.0f / 60.0f, Metrics, Config);
	EXPECT_FLOAT_EQ(State.Offset(), Metrics.MaxOffset());
}
TEST(UiV2DropdownPolicy, OwnsWheelWheneverViewportClipsContent)
{
	const SExDropdownPopupPolicy ShortPolicy = ExResolveDropdownPopupPolicy(EX_POPUP_LIST_MAX_VISIBLE_ITEMS, 20.0f, 5.0f, false, 0.0f, 10.0f);
	EXPECT_EQ(ShortPolicy.m_MaxVisibleItems, EX_POPUP_LIST_MAX_VISIBLE_ITEMS);
	EXPECT_NEAR(ShortPolicy.m_ContentHeight, ShortPolicy.m_PreferredHeight, 0.001f);
	EXPECT_FALSE(ExDropdownPopupScrollable(ShortPolicy, ShortPolicy.m_PreferredHeight));

	const SExDropdownPopupPolicy LongPolicy = ExResolveDropdownPopupPolicy(EX_POPUP_LIST_MAX_VISIBLE_ITEMS + 1, 20.0f, 5.0f, false, 0.0f, 10.0f);
	EXPECT_EQ(LongPolicy.m_MaxVisibleItems, EX_POPUP_LIST_MAX_VISIBLE_ITEMS);
	EXPECT_GT(LongPolicy.m_ContentHeight, LongPolicy.m_PreferredHeight);
	EXPECT_TRUE(ExDropdownPopupScrollable(LongPolicy, LongPolicy.m_PreferredHeight));

	EXPECT_TRUE(ExDropdownPopupScrollable(ShortPolicy, ShortPolicy.m_PreferredHeight - 1.0f));
}
TEST(UiV2DropdownPolicy, PopupAlwaysBlocksUnderlyingWheelButOnlyShowsRailOnOverflow)
{
	const SExDropdownPopupPolicy EightRows = ExResolveDropdownPopupPolicy(EX_POPUP_LIST_MAX_VISIBLE_ITEMS, 20.0f, 5.0f, false, 0.0f, 10.0f);
	EXPECT_FALSE(ExDropdownPopupScrollable(EightRows, EightRows.m_PreferredHeight));
	EXPECT_TRUE(ExDropdownPopupBlocksUnderlying(true));

	const SExDropdownPopupPolicy NineRows = ExResolveDropdownPopupPolicy(EX_POPUP_LIST_MAX_VISIBLE_ITEMS + 1, 20.0f, 5.0f, false, 0.0f, 10.0f);
	EXPECT_TRUE(ExDropdownPopupScrollable(NineRows, NineRows.m_PreferredHeight));
	EXPECT_TRUE(ExDropdownPopupBlocksUnderlying(true));
	EXPECT_FALSE(ExDropdownPopupBlocksUnderlying(false));
}
TEST(UiV2DropdownLifecycle, SourceMayRefreshOneFrameLaterButExpiresAfterTwoFrames)
{
	EXPECT_TRUE(ExDropdownSourceAlive(42, 42, true));
	EXPECT_TRUE(ExDropdownSourceAlive(42, 41, true));
	EXPECT_FALSE(ExDropdownSourceAlive(42, 40, true));
	EXPECT_FALSE(ExDropdownSourceAlive(41, 42, true));
	EXPECT_FALSE(ExDropdownSourceAlive(42, 42, false));
}
TEST(UiV2DropdownLifecycle, MainLoopGapsDoNotExpireVisibleSource)
{
	CExPopupSourceClock Clock;
	Clock.Update(100);
	uint64_t SourceFrame = Clock.Frame();
	for(const uint64_t PerfFrame : {107u, 131u, 1000u})
	{
		Clock.Update(PerfFrame);
		EXPECT_TRUE(ExDropdownSourceAlive(Clock.Frame(), SourceFrame, true));
		SourceFrame = Clock.Frame();
	}
}
TEST(UiV2DropdownLifecycle, RepeatedUpdatesInSameMainLoopDoNotAgeSource)
{
	CExPopupSourceClock Clock;
	Clock.Update(100);
	const uint64_t SourceFrame = Clock.Frame();
	Clock.Update(108);
	Clock.Update(108);
	Clock.Update(108);
	EXPECT_EQ(Clock.Frame(), SourceFrame + 1);
	EXPECT_TRUE(ExDropdownSourceAlive(Clock.Frame(), SourceFrame, true));
}
TEST(UiV2DropdownLifecycle, MissingSourceExpiresAfterTwoActualUiFrames)
{
	CExPopupSourceClock Clock;
	Clock.Update(100);
	const uint64_t SourceFrame = Clock.Frame();
	Clock.Update(120);
	EXPECT_TRUE(ExDropdownSourceAlive(Clock.Frame(), SourceFrame, true));
	Clock.Update(140);
	EXPECT_FALSE(ExDropdownSourceAlive(Clock.Frame(), SourceFrame, true));
}
TEST(UiV2DropdownLifecycle, InactiveParentKeepsOpenChildSourceFresh)
{
	EXPECT_TRUE(ExDropdownShouldKeepPopupAliveWhenDisabled(true, false));
	EXPECT_FALSE(ExDropdownShouldKeepPopupAliveWhenDisabled(true, true));
	EXPECT_FALSE(ExDropdownShouldKeepPopupAliveWhenDisabled(false, false));
}
TEST(UiV2TranslateSettings, ChatAndSettingsShareCanonicalChoices)
{
	EXPECT_STREQ(NTranslateUi::LanguageCodes()[0], "zh");
	EXPECT_STREQ(NTranslateUi::LanguageCodes()[4], "zh-TW");
	EXPECT_STREQ(NTranslateUi::BackendCodes()[NTranslateUi::BACKEND_LLM], "llm");
	EXPECT_STREQ(NTranslateUi::BackendCodes()[NTranslateUi::BACKEND_TENCENT_CLOUD], "tencentcloud");
	EXPECT_EQ(NTranslateUi::FindBackendIndex("腾讯云"), NTranslateUi::BACKEND_TENCENT_CLOUD);
	EXPECT_EQ(NTranslateUi::BackendIndexForDisplay("invalid-backend"), NTranslateUi::BACKEND_AUTO);
	char Backend[32] = "腾讯云";
	EXPECT_TRUE(NTranslateUi::NormalizeBackend(Backend, sizeof(Backend)));
	EXPECT_STREQ(Backend, "tencentcloud");
}
TEST(UiV2TranslateSettings, LocalLanguageDetectionOnlyExistsForAutomaticNonTargetMode)
{
	EXPECT_TRUE(NTranslateUi::UsesLocalLanguageDetection(1, 0, 0, 0));
	EXPECT_FALSE(NTranslateUi::UsesLocalLanguageDetection(1, 1, 0, 0));
	EXPECT_TRUE(NTranslateUi::UsesLocalLanguageDetection(0, 0, 1, 0));
	EXPECT_FALSE(NTranslateUi::UsesLocalLanguageDetection(0, 0, 1, 1));
	EXPECT_FALSE(NTranslateUi::UsesLocalLanguageDetection(0, 0, 0, 0));
}
TEST(UiV2TranslateSettings, UnknownCustomCodeIsNotOverwrittenByRedraw)
{
	char aLanguage[16] = "x-custom";
	const int DisplayedIndex = NTranslateUi::LanguageIndexForDisplay(aLanguage);
	EXPECT_FALSE(NTranslateUi::CommitLanguage(aLanguage, sizeof(aLanguage), DisplayedIndex, DisplayedIndex));
	EXPECT_STREQ(aLanguage, "x-custom");
	EXPECT_TRUE(NTranslateUi::CommitLanguage(aLanguage, sizeof(aLanguage), DisplayedIndex, 1));
	EXPECT_STREQ(aLanguage, "en");
}
TEST(UiV2TranslateSettings, BackendNormalizationKeepsCanonicalValueAfterRepeatedDraws)
{
	char aBackend[32] = "TENCENTCLOUD";
	EXPECT_TRUE(NTranslateUi::NormalizeBackend(aBackend, sizeof(aBackend)));
	EXPECT_STREQ(aBackend, "tencentcloud");
	EXPECT_FALSE(NTranslateUi::NormalizeBackend(aBackend, sizeof(aBackend)));
	EXPECT_TRUE(NTranslateUi::CommitBackend(aBackend, sizeof(aBackend), NTranslateUi::BACKEND_TENCENT_CLOUD, NTranslateUi::BACKEND_LIBRETRANSLATE));
	EXPECT_STREQ(aBackend, "libretranslate");
}
TEST(UiV2DropdownPolicy, MapPickerIncludesPopupChromeBeforeTestingEightRowOverflow)
{
	const float OuterHeight = CUi::PopupMenuContentInset();
	const SExDropdownPopupPolicy NoRows = ExResolveDropdownPopupPolicy(0, 20.0f, 0.0f, false, 0.0f, OuterHeight, 1);
	EXPECT_EQ(NoRows.m_ItemCount, 0);
	EXPECT_NEAR(NoRows.m_PreferredHeight - OuterHeight, 20.0f, 0.001f);
	EXPECT_FALSE(ExDropdownPopupScrollable(NoRows, NoRows.m_PreferredHeight));

	const SExDropdownPopupPolicy OneRow = ExResolveDropdownPopupPolicy(1, 20.0f, 0.0f, false, 0.0f, OuterHeight, 1);
	EXPECT_EQ(OneRow.m_ItemCount, 1);
	EXPECT_NEAR(OneRow.m_PreferredHeight - OuterHeight, 20.0f, 0.001f);
	EXPECT_NEAR(OneRow.m_ContentHeight, OneRow.m_PreferredHeight, 0.001f);
	EXPECT_FALSE(ExDropdownPopupScrollable(OneRow, OneRow.m_PreferredHeight));

	const SExDropdownPopupPolicy EightRows = ExResolveDropdownPopupPolicy(8, 20.0f, 0.0f, false, 0.0f, OuterHeight);
	EXPECT_NEAR(EightRows.m_PreferredHeight, 8.0f * 20.0f + OuterHeight, 0.001f);
	EXPECT_NEAR(EightRows.m_ContentHeight, EightRows.m_PreferredHeight, 0.001f);
	EXPECT_FALSE(ExDropdownPopupScrollable(EightRows, EightRows.m_PreferredHeight));

	const SExDropdownPopupPolicy NineRows = ExResolveDropdownPopupPolicy(9, 20.0f, 0.0f, false, 0.0f, OuterHeight);
	EXPECT_NEAR(NineRows.m_PreferredHeight, EightRows.m_PreferredHeight, 0.001f);
	EXPECT_GT(NineRows.m_ContentHeight, NineRows.m_PreferredHeight);
	EXPECT_TRUE(ExDropdownPopupScrollable(NineRows, NineRows.m_PreferredHeight));
}
TEST(UiV2DropdownPolicy, FirstFrameContentHintMatchesScrollableInnerContent)
{
	const float OuterHeight = CUi::PopupMenuContentInset();
	const SExDropdownPopupPolicy EightRows = ExResolveDropdownPopupPolicy(8, 20.0f, 5.0f, false, 0.0f, OuterHeight);
	const SExDropdownPopupPolicy NineRows = ExResolveDropdownPopupPolicy(9, 20.0f, 5.0f, false, 0.0f, OuterHeight);
	EXPECT_FLOAT_EQ(EightRows.m_ContentHeight - OuterHeight, EightRows.m_PreferredHeight - OuterHeight);
	EXPECT_GT(NineRows.m_ContentHeight - OuterHeight, NineRows.m_PreferredHeight - OuterHeight);
}
TEST(UiV2DropdownIntegration, LongPopupConsumesWheelBeforeParent)
{
	CScrollWheelOwnership Ownership;
	int ParentRegion = 0;
	int SelectionPopupContext = 0;
	CExScrollState ParentState;
	CExScrollState PopupState;
	const SExScrollMetrics ParentMetrics{300.0f, 900.0f};
	const SExScrollMetrics PopupMetrics{160.0f, 320.0f};
	const SExScrollConfig Config = ExNativeWheelScrollConfig(1.0f, 0.0f);
	const CUIRect ParentRect{0.0f, 0.0f, 300.0f, 300.0f};
	const CUIRect PopupRect{20.0f, 40.0f, 160.0f, 160.0f};
	const vec2 Pointer{50.0f, 80.0f};
	ASSERT_TRUE(Ownership.BeginFrame(41, -120.0f, false));
	ExRegisterWheelOwnerCandidate(Ownership, {&SelectionPopupContext, EUiWheelOwnerPriority::POPUP, PopupRect, true}, Pointer, true);
	ExRegisterWheelOwnerCandidate(Ownership, {&ParentRegion, EUiWheelOwnerPriority::PAGE, ParentRect, true}, Pointer, true);
	float Delta = 0.0f;
	EXPECT_FALSE(ExTryConsumeWheel(Ownership, &ParentRegion, &Delta));
	ASSERT_TRUE(ExTryConsumeWheel(Ownership, &SelectionPopupContext, &Delta));
	PopupState.AddWheelImpulse(Delta, PopupMetrics, Config);
	ParentState.Advance(1.0f / 60.0f, ParentMetrics, Config);
	PopupState.Advance(1.0f / 60.0f, PopupMetrics, Config);
	EXPECT_FLOAT_EQ(ParentState.Offset(), 0.0f);
	EXPECT_GT(PopupState.Offset(), 0.0f);
}
TEST(UiV2DropdownIntegration, ShortPopupHidesRailAndBlocksParentWheel)
{
	const SExDropdownPopupPolicy Policy = ExResolveDropdownPopupPolicy(4, 20.0f, 5.0f, false, 0.0f, 10.0f);
	EXPECT_FALSE(ExDropdownPopupScrollable(Policy, Policy.m_PreferredHeight));
	CScrollWheelOwnership Ownership;
	int ParentRegion = 0;
	int SelectionPopupContext = 0;
	const CUIRect ParentRect{0.0f, 0.0f, 300.0f, 300.0f};
	const CUIRect PopupRect{20.0f, 40.0f, 160.0f, Policy.m_PreferredHeight};
	const vec2 Pointer{50.0f, 80.0f};
	ASSERT_TRUE(Ownership.BeginFrame(41, -120.0f, false));
	ExRegisterWheelOwnerCandidate(Ownership, {&SelectionPopupContext, EUiWheelOwnerPriority::POPUP, PopupRect, ExDropdownPopupBlocksUnderlying(true)}, Pointer, true);
	ExRegisterWheelOwnerCandidate(Ownership, {&ParentRegion, EUiWheelOwnerPriority::PAGE, ParentRect, true}, Pointer, true);
	float Delta = 0.0f;
	EXPECT_FALSE(ExTryConsumeWheel(Ownership, &ParentRegion, &Delta));
	EXPECT_TRUE(ExTryConsumeWheel(Ownership, &SelectionPopupContext, &Delta));
	EXPECT_FLOAT_EQ(Delta, -120.0f);
}
TEST(UiV2DropdownState, OpensWithCurrentItemAndClosesOnEscape)
{
	CExDropdownState State;
	SExDropdownInput Input;
	Input.m_TogglePressed = true;
	Input.m_InitialIndex = 2;

	SExDropdownUpdateResult Result = State.Update(Input, 3);
	EXPECT_TRUE(Result.m_Opened);
	EXPECT_TRUE(State.IsOpen());
	EXPECT_EQ(State.ActiveIndex(), 2);

	Input = {};
	Input.m_KeyEscape = true;
	Result = State.Update(Input, 3);
	EXPECT_TRUE(Result.m_Closed);
	EXPECT_FALSE(State.IsOpen());
	EXPECT_EQ(State.ActiveIndex(), -1);
}
TEST(UiV2DropdownSelection, UnchangedEntriesCommitAcrossDifferentStringStorage)
{
	const std::vector<std::string> vPopupEntries{"None", "7: Player A", "13: Player B"};
	const char *apEntries[] = {"None", "7: Player A", "13: Player B"};
	EXPECT_EQ(ExResolveDropdownSelection(0, 2, vPopupEntries, apEntries, 3), 2);
}
TEST(UiV2DropdownSelection, RemovedEntryCancelsPendingSelectionEvenWhenIndexStillFits)
{
	const std::vector<std::string> vPopupEntries{"None", "7: Player A", "13: Player B"};
	const char *apEntries[] = {"None", "13: Player B"};
	EXPECT_FALSE(ExDropdownEntriesMatch(vPopupEntries, apEntries, 2));
	EXPECT_EQ(ExResolveDropdownSelection(0, 1, vPopupEntries, apEntries, 2), 0);
}
TEST(UiV2DropdownSelection, ReorderedEntriesCancelPendingSelection)
{
	const std::vector<std::string> vPopupEntries{"None", "7: Player A", "13: Player B"};
	const char *apEntries[] = {"None", "13: Player B", "7: Player A"};
	EXPECT_FALSE(ExDropdownEntriesMatch(vPopupEntries, apEntries, 3));
	EXPECT_EQ(ExResolveDropdownSelection(0, 1, vPopupEntries, apEntries, 3), 0);
}
TEST(UiV2DropdownSelection, ChangedEntryCancelsPendingSelection)
{
	const std::vector<std::string> vPopupEntries{"None", "7: Player A"};
	const char *apEntries[] = {"None", "7: Player B"};
	EXPECT_FALSE(ExDropdownEntriesMatch(vPopupEntries, apEntries, 2));
	EXPECT_EQ(ExResolveDropdownSelection(0, 1, vPopupEntries, apEntries, 2), 0);
}
TEST(UiV2DropdownSelection, AddedEntryCancelsPendingSelection)
{
	const std::vector<std::string> vPopupEntries{"None", "7: Player A"};
	const char *apEntries[] = {"None", "7: Player A", "13: Player B"};
	EXPECT_EQ(ExResolveDropdownSelection(0, 1, vPopupEntries, apEntries, 3), 0);
}
TEST(UiV2DropdownSelection, EmptySourceRejectsPendingSelection)
{
	const std::vector<std::string> vPopupEntries{"7: Player A"};
	EXPECT_FALSE(ExDropdownEntriesMatch(vPopupEntries, nullptr, 0));
	EXPECT_EQ(ExResolveDropdownSelection(-1, 0, vPopupEntries, nullptr, 0), -1);
}
TEST(UiV2DropdownSelection, OutOfRangePopupSelectionKeepsCurrentSelection)
{
	const std::vector<std::string> vPopupEntries{"None", "7: Player A"};
	const char *apEntries[] = {"None", "7: Player A"};
	EXPECT_EQ(ExResolveDropdownSelection(1, 2, vPopupEntries, apEntries, 2), 1);
	EXPECT_EQ(ExResolveDropdownSelection(1, -1, vPopupEntries, apEntries, 2), 1);
}
TEST(UiV2DropdownPointer, FirstPressUsesCurrentHitWithoutPriorHover)
{
	EXPECT_EQ(ExButtonCurrentPress(ExResolvePointerButtons(0, 0, false), BUTTONFLAG_LEFT, false), -1);
	EXPECT_EQ(ExButtonCurrentPress(ExResolvePointerButtons(BUTTONFLAG_LEFT, 0, false), BUTTONFLAG_LEFT, true), 0);
}
TEST(UiV2DropdownPointer, DraggingHeldButtonIntoTriggerDoesNotStartPress)
{
	EXPECT_EQ(ExButtonCurrentPress(ExResolvePointerButtons(BUTTONFLAG_LEFT, 0, false), BUTTONFLAG_LEFT, false), -1);
	EXPECT_EQ(ExButtonCurrentPress(ExResolvePointerButtons(BUTTONFLAG_LEFT, BUTTONFLAG_LEFT, false), BUTTONFLAG_LEFT, true), -1);
	EXPECT_EQ(ExButtonCurrentPress(ExResolvePointerButtons(0, BUTTONFLAG_LEFT, false), BUTTONFLAG_LEFT, true), -1);
}
TEST(UiV2DropdownPointer, BlockingPopupPreventsUnderlyingTriggerPress)
{
	EXPECT_EQ(ExButtonCurrentPress(ExResolvePointerButtons(BUTTONFLAG_LEFT, 0, true), BUTTONFLAG_LEFT, true), -1);
}
TEST(UiV2DropdownPointer, OtherMouseButtonsDoNotStartLeftButtonTrigger)
{
	EXPECT_EQ(ExButtonCurrentPress(ExResolvePointerButtons(BUTTONFLAG_RIGHT, 0, false), BUTTONFLAG_LEFT, true), -1);
}
TEST(UiV2DropdownState, InvalidCurrentItemFallsBackToFirstItem)
{
	CExDropdownState State;
	SExDropdownInput Input;
	Input.m_TogglePressed = true;
	Input.m_InitialIndex = 9;

	const SExDropdownUpdateResult Result = State.Update(Input, 3);
	EXPECT_TRUE(Result.m_Opened);
	EXPECT_EQ(State.ActiveIndex(), 0);
}
TEST(UiV2DropdownState, KeyboardNavigationWrapsAndEnterSelects)
{
	CExDropdownState State;
	SExDropdownInput Input;
	Input.m_TogglePressed = true;
	State.Update(Input, 3);

	Input = {};
	Input.m_KeyUp = true;
	SExDropdownUpdateResult Result = State.Update(Input, 3);
	EXPECT_FALSE(Result.m_Selected);
	EXPECT_EQ(State.ActiveIndex(), 2);

	Input = {};
	Input.m_KeyDown = true;
	Result = State.Update(Input, 3);
	EXPECT_EQ(State.ActiveIndex(), 0);

	Input = {};
	Input.m_KeyEnter = true;
	Result = State.Update(Input, 3);
	EXPECT_TRUE(Result.m_Selected);
	EXPECT_EQ(Result.m_SelectedIndex, 0);
	EXPECT_TRUE(Result.m_Closed);
	EXPECT_FALSE(State.IsOpen());
}
TEST(UiV2DropdownState, MouseHoverAndClickSelectsHoveredItem)
{
	CExDropdownState State;
	SExDropdownInput Input;
	Input.m_TogglePressed = true;
	State.Update(Input, 4);

	Input = {};
	Input.m_HoveredIndex = 2;
	SExDropdownUpdateResult Result = State.Update(Input, 4);
	EXPECT_FALSE(Result.m_Selected);
	EXPECT_EQ(State.ActiveIndex(), 2);

	Input.m_MouseSelectPressed = true;
	Result = State.Update(Input, 4);
	EXPECT_TRUE(Result.m_Selected);
	EXPECT_EQ(Result.m_SelectedIndex, 2);
	EXPECT_FALSE(State.IsOpen());
}

TEST(UiV2DropdownLifecycle, SourceFrameGraceDoesNotOverflowAtMaximumFrame)
{
	const uint64_t LastFrame = std::numeric_limits<uint64_t>::max();
	EXPECT_TRUE(ExDropdownSourceAlive(LastFrame, LastFrame, true));
	EXPECT_TRUE(ExDropdownSourceAlive(LastFrame, LastFrame - 1, true));
	EXPECT_FALSE(ExDropdownSourceAlive(LastFrame, LastFrame - 2, true));
	EXPECT_FALSE(ExDropdownSourceAlive(0, LastFrame, true));
}

TEST(UiV2DropdownState, OutsideClickCancelsWithoutSelectingAndAllowsReopening)
{
	CExDropdownState State;
	SExDropdownInput Input;
	Input.m_TogglePressed = true;
	Input.m_InitialIndex = 2;
	ASSERT_TRUE(State.Update(Input, 4).m_Opened);
	Input = {};
	Input.m_ClickOutside = true;
	const auto Cancel = State.Update(Input, 4);
	EXPECT_TRUE(Cancel.m_Closed);
	EXPECT_FALSE(Cancel.m_Selected);
	EXPECT_FALSE(State.IsOpen());
	EXPECT_EQ(State.ActiveIndex(), -1);
	EXPECT_FALSE(State.Update(Input, 4).m_Closed);
	Input = {};
	Input.m_TogglePressed = true;
	Input.m_InitialIndex = 1;
	EXPECT_TRUE(State.Update(Input, 4).m_Opened);
	EXPECT_EQ(State.ActiveIndex(), 1);
}

TEST(UiV2DropdownState, DisablingClosesAndReopeningUsesTheCurrentSelection)
{
	CExDropdownState State;
	SExDropdownInput Input;
	Input.m_TogglePressed = true;
	Input.m_InitialIndex = 2;
	ASSERT_TRUE(State.Update(Input, 3).m_Opened);
	EXPECT_TRUE(State.Disable(true));
	EXPECT_FALSE(State.IsOpen());
	EXPECT_EQ(State.ActiveIndex(), -1);
	EXPECT_FALSE(State.Disable(false));
	Input.m_InitialIndex = 0;
	EXPECT_TRUE(State.Update(Input, 3).m_Opened);
	EXPECT_EQ(State.ActiveIndex(), 0);
}

TEST(UiV2DropdownState, ShrinkingEntriesClampsSelectionAndEmptyEntriesCancel)
{
	CExDropdownState State;
	SExDropdownInput Input;
	Input.m_TogglePressed = true;
	Input.m_InitialIndex = 3;
	ASSERT_TRUE(State.Update(Input, 4).m_Opened);
	Input = {};
	EXPECT_FALSE(State.Update(Input, 2).m_Closed);
	EXPECT_EQ(State.ActiveIndex(), 1);
	const auto Result = State.Update(Input, 0);
	EXPECT_TRUE(Result.m_Closed);
	EXPECT_FALSE(Result.m_Selected);
	EXPECT_FALSE(State.IsOpen());
}

TEST(UiV2DropdownPopupSelection, InactiveParentDoesNotNavigateOrSubmitButActiveChildDoes)
{
	int ActiveIndex = 1;
	SExDropdownInput Input;
	Input.m_KeyDown = true;
	Input.m_KeyEnter = true;
	const auto Parent = ExUpdateDropdownPopupSelection(Input, 3, false, ActiveIndex);
	EXPECT_EQ(ActiveIndex, 1);
	EXPECT_FALSE(Parent.m_Selected);
	EXPECT_FALSE(Parent.m_Closed);
	const auto Child = ExUpdateDropdownPopupSelection(Input, 3, true, ActiveIndex);
	EXPECT_EQ(ActiveIndex, 2);
	EXPECT_TRUE(Child.m_Selected);
	EXPECT_EQ(Child.m_SelectedIndex, 2);
	EXPECT_TRUE(Child.m_Closed);
}

TEST(UiV2DropdownPopupSelection, EscapeCancelsEvenWhenEnterIsPressed)
{
	int ActiveIndex = 1;
	SExDropdownInput Input;
	Input.m_KeyEscape = true;
	Input.m_KeyEnter = true;
	const auto Result = ExUpdateDropdownPopupSelection(Input, 3, true, ActiveIndex);
	EXPECT_TRUE(Result.m_Closed);
	EXPECT_FALSE(Result.m_Selected);
}

TEST(UiV2DropdownPopupSelection, MouseAndEnterCommitOnlyOneHoveredSelection)
{
	int ActiveIndex = 0;
	SExDropdownInput Input;
	Input.m_MouseSelectPressed = true;
	Input.m_HoveredIndex = 2;
	Input.m_KeyEnter = true;
	const auto Result = ExUpdateDropdownPopupSelection(Input, 3, true, ActiveIndex);
	EXPECT_TRUE(Result.m_Selected);
	EXPECT_EQ(Result.m_SelectedIndex, 2);
	EXPECT_TRUE(Result.m_Closed);
}

TEST(UiV2PopupPointer, BlockingPopupClosesOnOutsidePressWithoutCapture)
{
	SExPopupPointerInput Input;
	Input.m_Active = true;
	// 单元层验证指针状态机的阻断输入；公共面板属性与关闭行为由真实 UI 集成测试验证。
	Input.m_BlockUnderlying = true;
	Input.m_Pressed = true;
	Input.m_Held = true;
	EXPECT_EQ(ExResolvePopupPointerAction(Input), EExPopupPointerAction::CLOSE);
	Input.m_Inside = true;
	EXPECT_EQ(ExResolvePopupPointerAction(Input), EExPopupPointerAction::NONE);
}

TEST(UiV2PopupPointer, PressOutsideChildKeepsParentButOutsideGroupClosesBoth)
{
	SExPopupPointerInput Input;
	Input.m_Active = true;
	Input.m_BlockUnderlying = true;
	Input.m_Pressed = true;
	Input.m_Held = true;
	Input.m_InsideGroup = true;
	EXPECT_EQ(ExResolvePopupPointerAction(Input), EExPopupPointerAction::CLOSE);
	Input.m_InsideGroup = false;
	EXPECT_EQ(ExResolvePopupPointerAction(Input), EExPopupPointerAction::CLOSE_GROUP);
	Input.m_Active = false;
	EXPECT_EQ(ExResolvePopupPointerAction(Input), EExPopupPointerAction::NONE);
}

TEST(UiV2PopupPointer, CapturedReleaseOutsideGroupClosesAllWithoutASecondPress)
{
	SExPopupPointerInput Input;
	Input.m_Active = true;
	Input.m_Captured = true;
	Input.m_InsideGroup = false;
	EXPECT_EQ(ExResolvePopupPointerAction(Input), EExPopupPointerAction::CLOSE_GROUP);
	Input.m_Inside = true;
	Input.m_InsideGroup = true;
	EXPECT_EQ(ExResolvePopupPointerAction(Input), EExPopupPointerAction::RELEASE);
}

TEST(UiV2PopupPointer, NonBlockingPopupCapturesPressThenClosesOnOutsideRelease)
{
	SExPopupPointerInput Input;
	Input.m_Active = true;
	Input.m_Pressed = true;
	Input.m_Held = true;
	Input.m_Hot = true;
	EXPECT_EQ(ExResolvePopupPointerAction(Input), EExPopupPointerAction::CAPTURE);
	Input.m_Pressed = false;
	Input.m_Captured = true;
	EXPECT_EQ(ExResolvePopupPointerAction(Input), EExPopupPointerAction::NONE);
	Input.m_Held = false;
	EXPECT_EQ(ExResolvePopupPointerAction(Input), EExPopupPointerAction::CLOSE);
	Input.m_Inside = true;
	EXPECT_EQ(ExResolvePopupPointerAction(Input), EExPopupPointerAction::RELEASE);
}

TEST(UiV2PopupPointer, InactiveParentCannotCloseOrCaptureItsActiveChildInput)
{
	SExPopupPointerInput Input;
	Input.m_BlockUnderlying = true;
	Input.m_Pressed = true;
	Input.m_Held = true;
	Input.m_Hot = true;
	EXPECT_EQ(ExResolvePopupPointerAction(Input), EExPopupPointerAction::NONE);
	Input.m_Captured = true;
	Input.m_Held = false;
	EXPECT_EQ(ExResolvePopupPointerAction(Input), EExPopupPointerAction::NONE);
}

TEST(UiV2PopupInputScope, NestedActiveScopesRestoreDepthAfterLeavingEachLayer)
{
	int Depth = 0;
	{
		CExPopupInputScope Parent(Depth, true);
		EXPECT_EQ(Depth, 1);
		{
			CExPopupInputScope Inactive(Depth, false);
			EXPECT_EQ(Depth, 1);
			CExPopupInputScope Child(Depth, true);
			EXPECT_EQ(Depth, 2);
		}
		EXPECT_EQ(Depth, 1);
	}
	EXPECT_EQ(Depth, 0);
}

TEST(UiV2PopupInputScope, ExplicitReleaseAndDestructorReleaseDepthOnlyOnce)
{
	int Depth = 0;
	{
		CExPopupInputScope Scope(Depth, true);
		EXPECT_EQ(Depth, 1);
		Scope.Release();
		EXPECT_EQ(Depth, 0);
		Scope.Release();
		EXPECT_EQ(Depth, 0);
	}
	EXPECT_EQ(Depth, 0);
}

TEST(UiV2TranslateSettings, GoogleCanBeSelectedAndSurvivesRedraw)
{
	char aBackend[32] = "auto";
	ASSERT_TRUE(NTranslateUi::CommitBackend(aBackend, sizeof(aBackend), NTranslateUi::BACKEND_AUTO, NTranslateUi::BACKEND_GOOGLE));
	EXPECT_STREQ(aBackend, "google");
	EXPECT_FALSE(NTranslateUi::NormalizeBackend(aBackend, sizeof(aBackend)));
	EXPECT_EQ(NTranslateUi::BackendIndexForDisplay(aBackend), NTranslateUi::BACKEND_GOOGLE);
}

TEST(UiV2TranslateSettings, MymemorySurvivesSharedUiNormalizationAndCanBeSelected)
{
	char aBackend[32] = "MYMEMORY";
	EXPECT_TRUE(NTranslateUi::NormalizeBackend(aBackend, sizeof(aBackend)));
	EXPECT_STREQ(aBackend, "mymemory");
	EXPECT_EQ(NTranslateUi::BackendIndexForDisplay(aBackend), NTranslateUi::BACKEND_MYMEMORY);
	EXPECT_FALSE(NTranslateUi::NormalizeBackend(aBackend, sizeof(aBackend)));
	EXPECT_TRUE(NTranslateUi::CommitBackend(aBackend, sizeof(aBackend), NTranslateUi::BACKEND_MYMEMORY, NTranslateUi::BACKEND_LLM));
	EXPECT_STREQ(aBackend, "llm");
	EXPECT_TRUE(NTranslateUi::CommitBackend(aBackend, sizeof(aBackend), NTranslateUi::BACKEND_LLM, NTranslateUi::BACKEND_MYMEMORY));
	EXPECT_STREQ(aBackend, "mymemory");
}

TEST(UiV2TranslateSettings, CustomLanguageCanSelectFirstPresetWithoutLosingItOnRedraw)
{
	char aLanguage[16] = "uk";
	const int Custom = NTranslateUi::LanguageIndexForDisplay(aLanguage);
	EXPECT_EQ(Custom, NTranslateUi::LANGUAGE_COUNT);
	EXPECT_FALSE(NTranslateUi::CommitLanguage(aLanguage, sizeof(aLanguage), Custom, Custom));
	EXPECT_FALSE(NTranslateUi::CommitLanguage(aLanguage, sizeof(aLanguage), Custom, -1));
	EXPECT_STREQ(aLanguage, "uk");
	EXPECT_TRUE(NTranslateUi::CommitLanguage(aLanguage, sizeof(aLanguage), Custom, 0));
	EXPECT_STREQ(aLanguage, "zh");
	EXPECT_EQ(NTranslateUi::LanguageIndexForDisplay(aLanguage), 0);
	EXPECT_FALSE(NTranslateUi::CommitLanguage(aLanguage, sizeof(aLanguage), 0, NTranslateUi::LANGUAGE_COUNT));
	EXPECT_STREQ(aLanguage, "zh");
}

TEST(UiV2TranslateSettings, UnknownBackendFallsBackToAutomaticOnRedraw)
{
	char aBackend[32] = "future-service";
	EXPECT_EQ(NTranslateUi::BackendIndexForDisplay(aBackend), NTranslateUi::BACKEND_AUTO);
	EXPECT_TRUE(NTranslateUi::NormalizeBackend(aBackend, sizeof(aBackend)));
	EXPECT_STREQ(aBackend, "auto");
	EXPECT_EQ(NTranslateUi::BackendIndexForDisplay(aBackend), NTranslateUi::BACKEND_AUTO);
}

TEST(UiV2TranslateSettings, CustomSourceCanReturnToAutoAndKeepsStandardChoices)
{
	char aSource[16] = "uk";
	const int Custom = NTranslateUi::SourceLanguageIndexForDisplay(aSource);
	EXPECT_EQ(Custom, NTranslateUi::SOURCE_LANGUAGE_COUNT);
	EXPECT_FALSE(NTranslateUi::CommitSourceLanguage(aSource, sizeof(aSource), Custom, Custom));
	EXPECT_TRUE(NTranslateUi::CommitSourceLanguage(aSource, sizeof(aSource), Custom, 0));
	EXPECT_STREQ(aSource, "auto");
	const auto Names = NTranslateUi::NamesWithCustom(NTranslateUi::LanguageNames());
	ASSERT_EQ(Names.size(), NTranslateUi::LANGUAGE_COUNT + 1);
	for(int i = 0; i < NTranslateUi::LANGUAGE_COUNT; ++i)
		EXPECT_STREQ(Names[i], NTranslateUi::LanguageNames()[i]);
	EXPECT_STREQ(Names.back(), Localize("Custom…"));
}

TEST(UiV2DropdownLifecycle, InactiveParentRefreshesLiveRegistryAcrossMultipleFrames)
{
	struct SEntry
	{
		const SPopupMenuId *m_pId;
		bool m_Closing;
		SPopupMenuProperties m_Props;
		int m_Selection;
	};
	SPopupMenuId Parent, Child;
	CExPopupSourceClock Clock;
	Clock.Update(400);
	SPopupMenuProperties SourceProps;
	SourceProps.m_RequireSourceRefresh = true;
	SourceProps.m_SourceFrame = Clock.Frame();
	std::vector<SEntry> Popups{{&Parent, false, {}, -1}, {&Child, false, SourceProps, 3}};
	for(uint64_t PerfFrame = 410; PerfFrame < 480; PerfFrame += 10)
	{
		SCOPED_TRACE(PerfFrame);
		Clock.Update(PerfFrame);
		const uint64_t Frame = Clock.Frame();
		EXPECT_TRUE(ExDropdownSourceAlive(Frame, Popups[1].m_Props.m_SourceFrame, true));
		SourceProps.m_SourceFrame = Frame;
		ASSERT_TRUE(ExRefreshPopupSource(Popups, &Child, SourceProps.m_RequireSourceRefresh, Frame));
		EXPECT_TRUE(ExDropdownSourceAlive(Frame, Popups[1].m_Props.m_SourceFrame, true));
		EXPECT_TRUE(ExDropdownSourceAlive(Frame + 1, Popups[1].m_Props.m_SourceFrame, true));
		EXPECT_EQ(Popups[1].m_Selection, 3);
		EXPECT_EQ(Popups[0].m_Props.m_SourceFrame, 0u);
	}
	Clock.Update(480);
	Clock.Update(490);
	EXPECT_FALSE(ExDropdownSourceAlive(Clock.Frame(), Popups[1].m_Props.m_SourceFrame, true));
}

TEST(UiV2DropdownLifecycle, SourceRefreshDoesNotReopenClosingOrMissingPopup)
{
	struct SEntry
	{
		const SPopupMenuId *m_pId;
		bool m_Closing;
		SPopupMenuProperties m_Props;
	};
	SPopupMenuId Closing, Missing;
	std::vector<SEntry> Popups{{&Closing, true, {}}};
	EXPECT_FALSE(ExRefreshPopupSource(Popups, &Closing, true, 60));
	EXPECT_FALSE(ExRefreshPopupSource(Popups, &Missing, true, 60));
	EXPECT_EQ(Popups[0].m_Props.m_SourceFrame, 0u);
	EXPECT_TRUE(Popups[0].m_Closing);
}

TEST(UiV2PopupPointer, BlockingLayerHidesPressHoldAndPreviousReleaseFromUnderlyingPage)
{
	for(unsigned Current : {0u, 1u, 3u, 7u})
	{
		const auto Blocked = ExResolvePointerButtons(Current, 7, true);
		for(int Button = 0; Button < 3; ++Button)
		{
			EXPECT_EQ(Blocked.Held(Button), 0);
			EXPECT_EQ(Blocked.Previous(Button), 0);
			EXPECT_EQ(Blocked.Pressed(Button), 0);
		}
	}
}

TEST(UiV2PopupPointer, ActivePopupScopeReadsRealInputAndOutsidePageRemainsBlocked)
{
	int Depth = 0;
	{
		CExPopupInputScope Popup(Depth, true);
		const auto Buttons = ExResolvePointerButtons(1, 0, Depth == 0);
		EXPECT_EQ(Buttons.Pressed(0), 1);
		EXPECT_EQ(Buttons.Held(0), 1);
	}
	EXPECT_EQ(ExResolvePointerButtons(1, 0, Depth == 0).Pressed(0), 0);
	// 关闭时仍按住，不产生新的按下沿；释放后下一次点击正常恢复。
	EXPECT_EQ(ExResolvePointerButtons(1, 1, false).Pressed(0), 0);
	EXPECT_EQ(ExResolvePointerButtons(0, 1, false).Previous(0), 1);
	EXPECT_EQ(ExResolvePointerButtons(1, 0, false).Pressed(0), 1);
}

TEST(UiV2TranslateSettings, BaiduCanBeSelectedAndRestoredAcrossSharedMenus)
{
	char aBackend[32] = "mymemory";
	const int Previous = NTranslateUi::BackendIndexForDisplay(aBackend);
	EXPECT_TRUE(NTranslateUi::CommitBackend(aBackend, sizeof(aBackend), Previous, NTranslateUi::BACKEND_BAIDU));
	EXPECT_STREQ(aBackend, "baidu");
	EXPECT_EQ(NTranslateUi::BackendIndexForDisplay(aBackend), NTranslateUi::BACKEND_BAIDU);
	EXPECT_FALSE(NTranslateUi::NormalizeBackend(aBackend, sizeof(aBackend)));
	EXPECT_TRUE(NTranslateUi::CommitBackend(aBackend, sizeof(aBackend), NTranslateUi::BACKEND_BAIDU, Previous));
	EXPECT_STREQ(aBackend, "mymemory");
}

TEST_F(CExDropdownVisualStyleTest, DefaultAndSettingsDropdownsUseTheSameConfiguredRoles)
{
	// 选中项已并入强调色：默认样式取配置里的强调色，这里必须用同一个来源，
	// 否则「默认 vs 设置页」比较的是两个不同的强调色。
	const SUiTheme Theme = ResolveUiTheme(ColorHSLA(0.2f, 0.5f, 0.4f), 0.75f, ColorHSLA(g_Config.m_ExUiAccentColor));
	const SExDropdownVisualStyle Default;
	const SExDropdownVisualStyle Settings = ExSettingsDropdownVisualStyle(Theme, color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ExUiCardBorderColor, true)));
	EXPECT_EQ(Default.m_TriggerColor, Settings.m_TriggerColor);
	EXPECT_EQ(Default.m_PopupBackgroundColor, Settings.m_PopupBackgroundColor);
	EXPECT_EQ(Default.m_PopupBorderColor, Settings.m_PopupBorderColor);
	EXPECT_EQ(Default.m_ActiveEntryColor, Settings.m_ActiveEntryColor);
}

TEST_F(CExDropdownVisualStyleTest, ReconstructedDefaultStyleReflectsChangedOpacity)
{
	const SExDropdownVisualStyle Before;
	g_Config.m_ExUiControlOpacity = 0;
	g_Config.m_ExUiLayerOpacity = 80;
	const SExDropdownVisualStyle After;
	EXPECT_FLOAT_EQ(After.m_TriggerColor.a, 0.0f);
	EXPECT_FLOAT_EQ(After.m_PopupBackgroundColor.a, 0.8f);
	EXPECT_GT(Before.m_TriggerColor.a, After.m_TriggerColor.a);
	EXPECT_LT(Before.m_PopupBackgroundColor.a, After.m_PopupBackgroundColor.a);
}

TEST(ExDropdownSearch, FiltersUnicodeNamesAndReturnsOriginalIndex)
{
	CExDropdownSearch Search;
	const std::vector<std::string> Names{"Default", "Arial", "思源黑体", "Source Han Sans", "Arial Narrow"};
	ASSERT_TRUE(Search.Update(Names, "aRiAl"));
	EXPECT_EQ(Search.Indices(), (std::vector<int>{1, 4}));
	EXPECT_EQ(Search.SourceIndex(1), 4);
	EXPECT_EQ(Search.SourceIndex(-1), -1);
	EXPECT_EQ(Search.SourceIndex(2), -1);
	ASSERT_TRUE(Search.Update(Names, "黑体"));
	EXPECT_EQ(Search.Indices(), (std::vector<int>{2}));
}

TEST(ExDropdownSearch, EmptyAndMissingQueryNeverSelectAnUnrelatedEntry)
{
	CExDropdownSearch Search;
	const std::vector<std::string> Names{"Arial", "Verdana"};
	ASSERT_TRUE(Search.Update(Names, "unknown"));
	EXPECT_TRUE(Search.Indices().empty());
	EXPECT_EQ(Search.SourceIndex(0), -1);
	ASSERT_TRUE(Search.Update(Names, ""));
	EXPECT_EQ(Search.Indices(), (std::vector<int>{0, 1}));
	EXPECT_FALSE(Search.Update(Names, ""));
	ASSERT_TRUE(Search.Update({}, ""));
	EXPECT_EQ(Search.SourceIndex(0), -1);
}

TEST(ExDropdownSearch, SourceChangeAndReopeningDiscardStaleMatches)
{
	CExDropdownSearch Search;
	ASSERT_TRUE(Search.Update({"Default", "Arial", "Verdana"}, "Arial"));
	EXPECT_EQ(Search.SourceIndex(0), 1);
	ASSERT_TRUE(Search.Update({"Arial", "Verdana"}, "Arial"));
	EXPECT_EQ(Search.SourceIndex(0), 0);
	Search.Reset();
	ASSERT_TRUE(Search.Update({"Arial", "Verdana"}, ""));
	EXPECT_EQ(Search.Indices().size(), 2u);
}

TEST(ExDropdownRadius, TriggerAndEntryShareTheCapsuleDerivation)
{
	// 常见行高：20 高的触发按钮得到 10、24 高的得到 12——完整胶囊端头，
	// 不再是固定 radius::BASE(8) 的圆角矩形；弹层条目取同一档，展开前后不跳形。
	EXPECT_FLOAT_EQ(ExDropdownEntryRadius(20.0f), 10.0f);
	EXPECT_FLOAT_EQ(ExDropdownEntryRadius(24.0f), 12.0f);
	for(const float RowHeight : {12.0f, 16.0f, 20.0f, 24.0f, 28.0f})
		EXPECT_FLOAT_EQ(ExDropdownEntryRadius(RowHeight), ui_token::list::RowRadius(RowHeight));
	// 高行停在上限档，不再继续长大；非正行高不产生负半径。
	EXPECT_FLOAT_EQ(ExDropdownEntryRadius(40.0f), ui_token::radius::CARD);
	EXPECT_FLOAT_EQ(ExDropdownEntryRadius(0.0f), 0.0f);
	EXPECT_FLOAT_EQ(ExDropdownEntryRadius(-8.0f), 0.0f);
}
