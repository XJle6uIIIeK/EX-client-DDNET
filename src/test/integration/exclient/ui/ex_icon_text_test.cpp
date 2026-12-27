// 真实 UI 标签与字体字面、缓存失效协作；仅隔离 GPU 设备。
#include <engine/textrender.h>

#include <game/client/ExUi/ExIconSwap.h>
#include <game/client/ExUi/UiButtons.h>
#include <game/client/ex_icon.h>

#include <test/support/ex_anim_test_helpers.h>
#include <test/support/ex_real_ui_fixture.h>

namespace
{
	class ExIconText : public ex_ui_test::CRealUiFixture
	{
	protected:
		CUIElement::SUIElementRect m_Label;
		CUIRect m_Rect{0, 0, 80, 24};

		void TearDown() override
		{
			m_Ui.TextRender()->DeleteTextContainer(m_Label.m_UITextContainer);
			CRealUiFixture::TearDown();
		}
		bool Draw(const char *pGlyph)
		{
			bool Recreated = false;
			m_Ui.DoLabelStreamed(m_Label, &m_Rect, pGlyph, 14, TEXTALIGN_MC, {}, -1, nullptr, true, &Recreated);
			return Recreated;
		}
		void PrepareCallerState()
		{
			g_Config.m_ExUiFriendIconFilled = 1;
			auto *pText = m_Ui.TextRender();
			pText->SetFontPreset(EFontPreset::DEFAULT_FONT);
			pText->SetRenderFlags(TEXT_RENDER_FLAG_NO_PIXEL_ALIGNMENT);
			pText->TextColor({0.2f, 0.3f, 0.4f, 0.5f});
			pText->TextOutlineColor({0.7f, 0.6f, 0.5f, 0.4f});
			pText->TextSelectionColor({0.8f, 0.7f, 0.6f, 0.3f});
		}
		void ExpectCallerState()
		{
			const auto *pText = m_Ui.TextRender();
			EXPECT_EQ(pText->GetFontPreset(), EFontPreset::DEFAULT_FONT);
			EXPECT_EQ(pText->GetRenderFlags(), TEXT_RENDER_FLAG_NO_PIXEL_ALIGNMENT);
			EXPECT_EQ(pText->GetTextColor(), ColorRGBA(0.2f, 0.3f, 0.4f, 0.5f));
			EXPECT_EQ(pText->GetTextOutlineColor(), ColorRGBA(0.7f, 0.6f, 0.5f, 0.4f));
			EXPECT_EQ(pText->GetTextSelectionColor(), ColorRGBA(0.8f, 0.7f, 0.6f, 0.3f));
		}
		bool DrawDirect()
		{
			return m_Ui.DrawExIcon(m_Rect, EExIcon::HEART, FontIcons::FONT_ICON_HEART, {0.9f, 0.3f, 0.1f, 0.4f});
		}
	};
}

TEST_F(ExIconText, PlayPauseReversalContinuesFromDisplayedProgress)
{
	const CScopedExFullMotion Motion;
	const IUiContext Ctx = ui_widget::ControlContext(&m_Ui);
	CButtonContainer Button;
	const auto ResolveIcon = [&](bool Playing) {
		return ui_widget::ResolvePlayPauseIconSwapBinding(Ctx, Playing, 0, &Button);
	};

	const auto Paused = ResolveIcon(false);
	EXPECT_FALSE(Paused.m_Animate);
	EXPECT_FLOAT_EQ(Paused.m_Progress, 0.0f);
	ASSERT_TRUE(ResolveIcon(true).m_Animate);
	for(int Frame = 0; Frame < 5; ++Frame)
		AdvanceAnimFrame();
	const auto Switching = ResolveIcon(true);
	ASSERT_GT(Switching.m_Progress, 0.0f);
	ASSERT_LT(Switching.m_Progress, 1.0f);

	const auto Reversed = ResolveIcon(false);
	EXPECT_TRUE(Reversed.m_Animate);
	EXPECT_FLOAT_EQ(Reversed.m_Progress, Switching.m_Progress);
	for(int Frame = 0; Frame < 60; ++Frame)
		AdvanceAnimFrame();
	const auto Settled = ResolveIcon(false);
	EXPECT_FALSE(Settled.m_Animate);
	EXPECT_FLOAT_EQ(Settled.m_Progress, 0.0f);
}

TEST_F(ExIconText, FilledHeartRebuildsStreamedContainerAndRestoresCallerPreset)
{
	m_Ui.TextRender()->SetFontPreset(EFontPreset::ICON_FONT_BOLD);
	g_Config.m_ExUiFriendIconFilled = 0;
	ASSERT_TRUE(Draw(FontIcons::FONT_ICON_HEART));
	EXPECT_EQ(m_Label.m_TextLayout.m_FontPreset, EFontPreset::ICON_FONT_BOLD);
	EXPECT_FALSE(Draw(FontIcons::FONT_ICON_HEART));
	g_Config.m_ExUiFriendIconFilled = 1;
	EXPECT_TRUE(Draw(FontIcons::FONT_ICON_HEART));
	EXPECT_EQ(m_Label.m_TextLayout.m_FontPreset, EFontPreset::ICON_FONT_FILL);
	EXPECT_EQ(m_Ui.TextRender()->GetFontPreset(), EFontPreset::ICON_FONT_BOLD);
	EXPECT_FALSE(Draw(FontIcons::FONT_ICON_HEART));
	g_Config.m_ExUiFriendIconFilled = 0;
	EXPECT_TRUE(Draw(FontIcons::FONT_ICON_HEART));
	EXPECT_EQ(m_Label.m_TextLayout.m_FontPreset, EFontPreset::ICON_FONT_BOLD);
}

TEST_F(ExIconText, FavoriteFillDoesNotChangeFriendOrOrdinaryText)
{
	m_Ui.TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
	g_Config.m_ExUiFavoriteIconFilled = 1;
	g_Config.m_ExUiFriendIconFilled = 0;
	ASSERT_TRUE(Draw(FontIcons::FONT_ICON_STAR));
	EXPECT_EQ(m_Label.m_TextLayout.m_FontPreset, EFontPreset::ICON_FONT_FILL);
	ASSERT_TRUE(Draw(FontIcons::FONT_ICON_HEART));
	EXPECT_EQ(m_Label.m_TextLayout.m_FontPreset, EFontPreset::ICON_FONT);
	m_Ui.TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
	g_Config.m_ExUiFriendIconFilled = 1;
	ASSERT_TRUE(Draw("Body text"));
	EXPECT_EQ(m_Label.m_NumExIcons, 0);
	EXPECT_EQ(m_Label.m_TextLayout.m_FontPreset, EFontPreset::DEFAULT_FONT);
}

TEST_F(ExIconText, DirectContainerUsesFillAndImmediateDrawingRestoresTextState)
{
	m_Ui.TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
	g_Config.m_ExUiFriendIconFilled = 1;
	m_Ui.DoLabel(m_Label, &m_Rect, FontIcons::FONT_ICON_HEART, 14, TEXTALIGN_MC);
	EXPECT_TRUE(m_Label.m_UITextContainer.Valid());
	EXPECT_EQ(m_Label.m_TextLayout.m_FontPreset, EFontPreset::ICON_FONT_FILL);
	const auto Color = m_Ui.TextRender()->GetTextColor();
	const unsigned Flags = m_Ui.TextRender()->GetRenderFlags();
	m_Ui.DoLabel(&m_Rect, FontIcons::FONT_ICON_HEART, 14, TEXTALIGN_MC);
	EXPECT_EQ(m_Ui.TextRender()->GetFontPreset(), EFontPreset::ICON_FONT);
	EXPECT_EQ(m_Ui.TextRender()->GetTextColor(), Color);
	EXPECT_EQ(m_Ui.TextRender()->GetRenderFlags(), Flags);
}

TEST_F(ExIconText, FavoriteToggleFillScopeDrivesStarFaceAndRestoresPreference)
{
	m_Ui.TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
	g_Config.m_ExUiFavoriteIconFilled = 0;
	g_Config.m_ExUiFriendIconFilled = 0;
	{
		// 已收藏：开关强制实心星标，即使全局偏好是空心。
		const CExFavoriteStarFillScope FilledStar(true);
		EXPECT_TRUE(Draw(FontIcons::FONT_ICON_STAR));
		EXPECT_EQ(m_Label.m_TextLayout.m_FontPreset, EFontPreset::ICON_FONT_FILL);
	}
	// 作用域只改收藏星标字面：好友心形仍按自己的配置画空心。
	{
		const CExFavoriteStarFillScope FilledStar(true);
		EXPECT_TRUE(Draw(FontIcons::FONT_ICON_HEART));
		EXPECT_EQ(m_Label.m_TextLayout.m_FontPreset, EFontPreset::ICON_FONT);
	}
	EXPECT_EQ(m_Ui.TextRender()->GetFontPreset(), EFontPreset::ICON_FONT);
	g_Config.m_ExUiFavoriteIconFilled = 1;
	{
		// 未收藏：即使全局偏好实心，开关也画空心星标。
		const CExFavoriteStarFillScope HollowStar(false);
		EXPECT_TRUE(Draw(FontIcons::FONT_ICON_STAR));
		EXPECT_EQ(m_Label.m_TextLayout.m_FontPreset, EFontPreset::ICON_FONT);
	}
	EXPECT_EQ(m_Ui.TextRender()->GetFontPreset(), EFontPreset::ICON_FONT);
	// 作用域外仍按全局偏好绘制，覆盖不会污染徽标或后续标签。
	EXPECT_TRUE(Draw(FontIcons::FONT_ICON_STAR));
	EXPECT_EQ(m_Label.m_TextLayout.m_FontPreset, EFontPreset::ICON_FONT_FILL);
	g_Config.m_ExUiFavoriteIconFilled = 0;
}

// 灵动岛连接质量图标（用户三次反馈「图标没有」）：cell-signal 四档必须能在
// 真实嵌入字体下绘制。与 hud.cpp 渲染块同参数（~13px 小矩形、ICON_FONT 预设）。
TEST_F(ExIconText, CellSignalGlyphsDrawThroughExIconApi)
{
	const CUIRect IconRect{10.0f, 10.0f, 13.0f, 13.0f};
	const float FontSize = ExIconFontSize(IconRect);
	const struct
	{
		EExIcon m_Icon;
		const char *m_pGlyph;
	} aCases[] = {
		{EExIcon::CELL_SIGNAL_HIGH, FontIcons::FONT_ICON_CELL_SIGNAL_HIGH},
		{EExIcon::CELL_SIGNAL_MEDIUM, FontIcons::FONT_ICON_CELL_SIGNAL_MEDIUM},
		{EExIcon::CELL_SIGNAL_LOW, FontIcons::FONT_ICON_CELL_SIGNAL_LOW},
		{EExIcon::CELL_SIGNAL_NONE, FontIcons::FONT_ICON_CELL_SIGNAL_NONE},
	};
	for(const auto &Case : aCases)
	{
		// 码位必须在 ICON_FONT（Regular）字面中有真实字形：宽度>0 且非回退方框宽度。
		m_Ui.TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
		const float GlyphWidth = m_Ui.TextRender()->TextWidth(FontSize, Case.m_pGlyph);
		EXPECT_GT(GlyphWidth, 0.5f) << "cell-signal 字形缺失或零宽（码位未覆盖）";
		// DrawExIcon 必须返回 true（非空字面量）且恢复调用方 preset/颜色/标志。
		const auto PrevColor = m_Ui.TextRender()->GetTextColor();
		const unsigned PrevFlags = m_Ui.TextRender()->GetRenderFlags();
		const EFontPreset PrevPreset = m_Ui.TextRender()->GetFontPreset();
		EXPECT_TRUE(m_Ui.DrawExIcon(IconRect, Case.m_Icon, Case.m_pGlyph, ColorRGBA(0.6f, 0.64f, 0.7f, 1.0f)));
		EXPECT_EQ(m_Ui.TextRender()->GetFontPreset(), PrevPreset);
		EXPECT_EQ(m_Ui.TextRender()->GetTextColor(), PrevColor);
		EXPECT_EQ(m_Ui.TextRender()->GetRenderFlags(), PrevFlags);
	}
}

TEST_F(ExIconText, FilledIconDrawRestoresCallerFontFlagsAndAllColors)
{
	PrepareCallerState();
	const auto Draws = Graphics().m_Draws;
	const auto Buffers = Graphics().m_Buffers.size(), Containers = Graphics().m_Containers.size();
	EXPECT_TRUE(DrawDirect());
	EXPECT_GT(Graphics().m_Draws, Draws);
	ExpectCallerState();
	// 图标标签走持久缓存：第一次绘制保留一份容器，后续绘制复用。
	EXPECT_EQ(Graphics().m_Buffers.size(), Buffers + 1);
	EXPECT_EQ(Graphics().m_Containers.size(), Containers + 1);
	const auto CachedBuffers = Graphics().m_Buffers.size();
	const auto CachedContainers = Graphics().m_Containers.size();
	EXPECT_TRUE(DrawDirect());
	EXPECT_EQ(Graphics().m_Buffers.size(), CachedBuffers);
	EXPECT_EQ(Graphics().m_Containers.size(), CachedContainers);
	m_Ui.OnElementsReset();
	EXPECT_EQ(Graphics().m_Buffers.size(), Buffers);
	EXPECT_EQ(Graphics().m_Containers.size(), Containers);
}

TEST_F(ExIconText, PartialIconUploadRestoresOuterStateBeforeDeferredCleanupAndRetry)
{
	PrepareCallerState();
	const auto Buffers = Graphics().m_Buffers.size(), Containers = Graphics().m_Containers.size();
	Graphics().m_FailBufferContainerCreate = true;
	EXPECT_THROW(DrawDirect(), std::bad_alloc);
	EXPECT_FALSE(Graphics().m_FailBufferContainerCreate);
	ExpectCallerState();
	EXPECT_EQ(Graphics().m_Buffers.size(), Buffers);
	EXPECT_EQ(Graphics().m_Containers.size(), Containers);
	EXPECT_NO_THROW(m_Ui.TextRender()->ExTextFrameEnd());
	EXPECT_EQ(Graphics().m_Buffers.size(), Buffers);
	EXPECT_EQ(Graphics().m_Containers.size(), Containers);
	EXPECT_TRUE(DrawDirect());
	ExpectCallerState();
	EXPECT_EQ(Graphics().m_Buffers.size(), Buffers + 1);
	EXPECT_EQ(Graphics().m_Containers.size(), Containers + 1);
	m_Ui.OnElementsReset();
	EXPECT_EQ(Graphics().m_Buffers.size(), Buffers);
	EXPECT_EQ(Graphics().m_Containers.size(), Containers);
}

TEST_F(ExIconText, IconDrawFailureRestoresOuterStateAndAllowsFollowingFrameToDraw)
{
	PrepareCallerState();
	const auto Buffers = Graphics().m_Buffers.size(), Containers = Graphics().m_Containers.size();
	Graphics().m_FailTextDraw = true;
	EXPECT_THROW(DrawDirect(), std::bad_alloc);
	EXPECT_FALSE(Graphics().m_FailTextDraw);
	ExpectCallerState();
	EXPECT_EQ(Graphics().m_Buffers.size(), Buffers);
	EXPECT_EQ(Graphics().m_Containers.size(), Containers);
	EXPECT_NO_THROW(m_Ui.TextRender()->ExTextFrameEnd());
	EXPECT_EQ(Graphics().m_Buffers.size(), Buffers);
	EXPECT_EQ(Graphics().m_Containers.size(), Containers);
	EXPECT_TRUE(DrawDirect());
	ExpectCallerState();
	EXPECT_EQ(Graphics().m_Buffers.size(), Buffers + 1);
	EXPECT_EQ(Graphics().m_Containers.size(), Containers + 1);
	m_Ui.OnElementsReset();
	EXPECT_EQ(Graphics().m_Buffers.size(), Buffers);
	EXPECT_EQ(Graphics().m_Containers.size(), Containers);
}
