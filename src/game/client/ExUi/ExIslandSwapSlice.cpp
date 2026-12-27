#include "ExIslandSwapSlice.h"

#include "ExPieMenuRender.h"
#include "UiTextRenderState.h"
#include "UiTokens.h"

#include <game/client/render.h>

namespace
{
	bool OverlapsHudSpan(float ItemX0, float ItemX1, float ClipX0, float ClipX1, float Margin)
	{
		return ItemX1 + Margin >= ClipX0 && ItemX0 - Margin <= ClipX1;
	}

	struct SScopedMainBufferSliceState
	{
		IGraphics &m_Graphics;
		CScreenRect m_SavedScreen;
		bool m_Clipped = false;

		SScopedMainBufferSliceState(IGraphics &Graphics, const CScreenRect &SavedScreen) :
			m_Graphics(Graphics), m_SavedScreen(SavedScreen)
		{
		}

		void SetClipAndOffset(int PxX, int PxY, int PxW, int PxH, float OffsetY)
		{
			m_Graphics.ClipEnable(PxX, PxY, PxW, PxH);
			m_Clipped = true;
			m_Graphics.MapScreen(
				m_SavedScreen.m_TopLeft.x,
				m_SavedScreen.m_TopLeft.y - OffsetY,
				m_SavedScreen.m_BottomRight.x,
				m_SavedScreen.m_BottomRight.y - OffsetY);
		}

		~SScopedMainBufferSliceState()
		{
			m_Graphics.MapScreen(m_SavedScreen);
			if(m_Clipped)
				m_Graphics.ClipDisable();
		}
	};

	void DrawSwap(IGraphics &Graphics, ITextRender &TextRender, CRenderTools &RenderTools, const CUIRect &Rect, float Scale, const ex_island_swap::SSwapRenderInput &Input, float Alpha, float ClipX0, float ClipX1)
	{
		const CUiScopedTextRenderState TextState(TextRender);
		const float Margin = 4.0f * Scale;
		const float Size = 14.4f * Scale;
		const float Y = Rect.y + Rect.h * 0.5f;
		const float Left = Rect.x + 6.0f * Scale + Size * 0.5f;
		const float Right = Rect.x + Rect.w - (Left - Rect.x);
		const auto DrawTee = [&](const CTeeRenderInfo *pInfo, float X, float Direction) {
			if(pInfo && OverlapsHudSpan(X - Size * 0.65f, X + Size * 0.65f, ClipX0, ClipX1, Margin))
			{
				CTeeRenderInfo Info = *pInfo;
				Info.m_Size = Size;
				RenderTools.RenderIdleTeeAtCenter(&Info, vec2(X, Y), EMOTE_NORMAL, vec2(Direction, 0.0f), Alpha);
			}
		};
		DrawTee(Input.m_pRequesterTee, Left, 1.0f);
		DrawTee(Input.m_pTargetTee, Right, -1.0f);

		const float Font = 6.1f * Scale;
		const float Gap = 1.6f * Scale;
		const float Start = Left + Size * 0.5f + Gap;
		const float End = Right - Size * 0.5f - Gap;
		const float CenterWidth = 33.0f * Scale;
		const float MaxName = std::max(0.0f, (End - Start - CenterWidth - Gap * 2.0f) * 0.5f);
		const float LeftName = std::min(MaxName, TextRender.TextWidth(Font, Input.m_pRequesterName));
		const float RightName = Rect.w >= 88.0f * Scale ? std::min(MaxName, TextRender.TextWidth(Font, Input.m_pTargetName)) : 0.0f;
		const auto DrawName = [&](const char *pName, float X, float Width, ColorRGBA Color) {
			if(Width <= 0.0f || !pName || pName[0] == '\0' || !OverlapsHudSpan(X, X + Width, ClipX0, ClipX1, Margin))
				return;
			CTextCursor Cursor;
			Cursor.SetPosition(vec2(X, Y - Font * 0.5f - 0.35f * Scale));
			Cursor.m_FontSize = Font;
			Cursor.m_LineWidth = Width + 0.5f;
			Cursor.m_Flags = TEXTFLAG_RENDER | TEXTFLAG_ELLIPSIS_AT_END;
			TextRender.TextColor(Color.WithMultipliedAlpha(Alpha));
			TextRender.TextEx(&Cursor, pName);
		};
		DrawName(Input.m_pRequesterName, Start, LeftName, ui_token::island_swap::REQUESTER_NAME);
		if(RightName > 0.0f)
			DrawName(Input.m_pTargetName, End - RightName, RightName, ui_token::island_swap::TARGET_NAME);

		const float Center = Rect.x + Rect.w * 0.5f;
		if(OverlapsHudSpan(Center - CenterWidth * 0.5f, Center + CenterWidth * 0.5f, ClipX0, ClipX1, Margin))
		{
			const ColorRGBA Accent = Input.m_SecondsLeft <= 3 ? ColorRGBA(1.0f, 0.65f, 0.42f, Alpha) : ColorRGBA(0.69f, 0.77f, 1.0f, Alpha);
			if(Input.m_ShowTime)
			{
				char aTime[24];
				str_format(aTime, sizeof(aTime), "%d:%02d", Input.m_SecondsLeft / 60, Input.m_SecondsLeft % 60);
				const float TimeWidth = TextRender.TextWidth(3.65f, aTime);
				TextRender.TextColor(Accent);
				TextRender.Text(Center + 2.4f - TimeWidth * 0.5f, Y - 1.95f, 3.65f, aTime, -1.0f);
			}
			else
			{
				const vec2 Origin(Center, Y);
				const float Fraction = std::clamp(1.0f - Input.m_ElapsedSeconds / 10.0f, 0.0f, 1.0f);
				ex_pie_menu_ui::DrawSector(&Graphics, Origin, 3.5f, 4.15f, -90.0f, 270.0f, 0.0f, Accent.WithMultipliedAlpha(0.18f));
				if(Fraction > 0.0f)
					ex_pie_menu_ui::DrawSector(&Graphics, Origin, 3.5f, 4.15f, -90.0f, -90.0f + 360.0f * Fraction, 0.0f, Accent);
			}
			const float X = Center + (Input.m_ShowTime ? -5.2f : 2.0f);
			IGraphics::CLineItem aArrow[] = {{X - 4.0f, Y, X, Y}, {X - 1.6f, Y - 1.6f, X, Y}, {X - 1.6f, Y + 1.6f, X, Y}};
			Graphics.TextureClear();
			Graphics.LinesBegin();
			Graphics.SetColor(Accent);
			Graphics.LinesDraw(aArrow, std::size(aArrow));
			Graphics.LinesEnd();
		}

		const float Pulse = ex_island_swap::ComputeDockPulse(Input.m_ElapsedSeconds, Input.m_Closing, Input.m_MotionLevel);
		if(Pulse > 0.0f && Pulse < 1.0f)
		{
			const float R = Size * (0.48f + 0.22f * Pulse);
			if(OverlapsHudSpan(Right - R, Right + R, ClipX0, ClipX1, Margin))
			{
				ex_pie_menu_ui::DrawSector(&Graphics, vec2(Right, Y), R - 0.7f * Scale, R, 0.0f, 360.0f, 360.0f,
					ui_token::island_swap::DOCK_PULSE_RING.WithMultipliedAlpha((1.0f - Pulse) * Alpha));
			}
		}
	}
}

void ex_island_swap::RenderSliceRoll(IGraphics &Graphics, ITextRender &TextRender, CRenderTools &RenderTools, const CUIRect &HeaderRect, float Scale, const SSwapRenderInput &Input, FDrawHeaderCallback pfnDrawHeader, const void *pHeaderUser)
{
	const float Alpha = std::clamp(Input.m_Alpha, 0.0f, 1.0f);
	if(Alpha <= 0.001f || HeaderRect.w <= 0.0f || HeaderRect.h <= 0.0f)
		return;

	// 开启本帧文本容器绘制缓存：合并静止区与 1~2 条活动切片共享完全相同的字形像素缩放与顶点缓冲，
	// 帧间与切片间 100% 命中 GPU 容器，零容器重建、零离屏 FBO、零二次线性重采样模糊。
	const ITextRender::CScopedDrawCache ScopedTextCache(TextRender);

	const CScreenRect SavedScreen = Graphics.GetScreen();
	const SMergedSliceSpans Merged = BuildMergedSliceSpans(
		HeaderRect, SavedScreen, Graphics.ScreenWidth(), Graphics.ScreenHeight(),
		Scale, Input.m_ElapsedSeconds, Input.m_Closing, Input.m_CloseProgress, Input.m_MotionLevel);

	if(Merged.m_Count <= 0)
	{
		DrawSwap(Graphics, TextRender, RenderTools, HeaderRect, Scale, Input, Alpha, HeaderRect.x, HeaderRect.x + HeaderRect.w);
		return;
	}

	const float ScreenH = SavedScreen.m_BottomRight.y - SavedScreen.m_TopLeft.y;
	const float PixelToHudY = Graphics.ScreenHeight() > 0 ? ScreenH / static_cast<float>(Graphics.ScreenHeight()) : 0.0f;
	SScopedMainBufferSliceState SliceScope(Graphics, SavedScreen);

	for(int i = 0; i < Merged.m_Count; ++i)
	{
		const SSlicePixelSpan &Span = Merged.m_aSpans[i];
		if(Span.WidthPx() <= 0 || Span.HeightPx() <= 0)
			continue;

		if(Span.m_DyPx <= 0)
		{
			if(pfnDrawHeader)
			{
				SliceScope.SetClipAndOffset(Span.m_PxX0, Span.m_PxY0, Span.WidthPx(), Span.HeightPx(), 0.0f);
				pfnDrawHeader(pHeaderUser, Alpha, Span.m_HudX0, Span.m_HudX1);
			}
		}
		else if(Span.m_DyPx >= Span.m_FullHeightPx)
		{
			SliceScope.SetClipAndOffset(Span.m_PxX0, Span.m_PxY0, Span.WidthPx(), Span.HeightPx(), 0.0f);
			DrawSwap(Graphics, TextRender, RenderTools, HeaderRect, Scale, Input, Alpha, Span.m_HudX0, Span.m_HudX1);
		}
		else
		{
			const float P = Span.RollProgress();
			if(pfnDrawHeader)
			{
				const float HeaderOffsetY = static_cast<float>(Span.m_DyPx) * PixelToHudY;
				SliceScope.SetClipAndOffset(Span.m_PxX0, Span.m_PxY0, Span.WidthPx(), Span.HeightPx(), HeaderOffsetY);
				pfnDrawHeader(pHeaderUser, Alpha, Span.m_HudX0, Span.m_HudX1);
				// 滚筒下翻背光暗影：只叠一层极轻半透明遮罩，不改文字自身颜色以保持文本 GPU 容器 100% 缓存命中。
				Graphics.DrawRect(Span.m_HudX0, HeaderRect.y, Span.m_HudX1 - Span.m_HudX0, HeaderRect.h,
					ui_token::island_swap::FALLBACK_HOLE_BG.WithAlpha(0.32f * P * Alpha), 0, 0.0f);
			}
			const float SwapOffsetY = static_cast<float>(Span.m_DyPx - Span.m_FullHeightPx) * PixelToHudY;
			SliceScope.SetClipAndOffset(Span.m_PxX0, Span.m_PxY0, Span.WidthPx(), Span.HeightPx(), SwapOffsetY);
			DrawSwap(Graphics, TextRender, RenderTools, HeaderRect, Scale, Input, Alpha, Span.m_HudX0, Span.m_HudX1);
		}
	}
}
