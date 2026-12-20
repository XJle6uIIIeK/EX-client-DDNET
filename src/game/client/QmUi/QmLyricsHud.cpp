#include "QmLyricsHud.h"

#include "UiTokens.h"

#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <game/client/components/hud_editor.h>
#include <game/client/components/hud_media_island_logic.h>

#include <cmath>

namespace
{
	bool EnableMappedClip(IGraphics &Graphics, const CUIRect &Rect)
	{
		float X0, Y0, X1, Y1;
		Graphics.GetScreen(&X0, &Y0, &X1, &Y1);
		const float ScaleX = Graphics.ScreenWidth() / std::max(0.001f, X1 - X0);
		const float ScaleY = Graphics.ScreenHeight() / std::max(0.001f, Y1 - Y0);
		const int Left = std::clamp(static_cast<int>(std::floor((Rect.x - X0) * ScaleX)), 0, Graphics.ScreenWidth());
		const int Top = std::clamp(static_cast<int>(std::floor((Rect.y - Y0) * ScaleY)), 0, Graphics.ScreenHeight());
		const int Right = std::clamp(static_cast<int>(std::ceil((Rect.x + Rect.w - X0) * ScaleX)), 0, Graphics.ScreenWidth());
		const int Bottom = std::clamp(static_cast<int>(std::ceil((Rect.y + Rect.h - Y0) * ScaleY)), 0, Graphics.ScreenHeight());
		if(Right <= Left || Bottom <= Top)
			return false;
		Graphics.ClipEnable(Left, Top, Right - Left, Bottom - Top);
		return true;
	}
}

void QmRenderLyricsRows(IGraphics &Graphics, ITextRender &TextRender, const CUIRect &Rect,
	const char *const *ppRows, int RowCount, float FontSize, ColorRGBA Color, float Progress)
{
	RowCount = std::clamp(RowCount, 0, 2);
	if(RowCount == 0 || Rect.w <= 0.0f || Rect.h <= 0.0f)
		return;
	const ColorRGBA PreviousColor = TextRender.GetTextColor();
	const float LineHeight = Rect.h / RowCount;
	for(int Index = 0; Index < RowCount; ++Index)
	{
		const char *pText = ppRows[Index];
		if(pText == nullptr || pText[0] == '\0')
			continue;
		const CUIRect Row{Rect.x, Rect.y + Index * LineHeight, Rect.w, LineHeight};
		const float Size = std::min(LineHeight, FontSize * (Index == 0 ? 1.0f : 0.9f));
		float Top = 0.0f;
		float Bottom = 0.0f;
		STextSizeProperties Props{};
		Props.m_pVisualTop = &Top;
		Props.m_pVisualBottom = &Bottom;
		const float Width = TextRender.TextWidth(Size, pText, -1, -1.0f, TEXTFLAG_DISALLOW_NEWLINE, Props);
		const float Offset = QmLyricsScrollOffset(Width, Row.w, Progress);
		const float X = Width <= Row.w ? Row.x + (Row.w - Width) * 0.5f : Row.x - Offset;
		const float Y = Row.y + Row.h * 0.5f - (Top + Bottom) * 0.5f;
		TextRender.TextColor(Color.WithMultipliedAlpha(Index == 0 ? 1.0f : 0.8f));
		if(EnableMappedClip(Graphics, Row))
		{
			CTextCursor Cursor;
			Cursor.m_FontSize = Size;
			Cursor.m_Flags = TEXTFLAG_RENDER | TEXTFLAG_DISALLOW_NEWLINE;
			Cursor.SetPosition(vec2(X, Y));
			TextRender.TextEx(&Cursor, pText);
			Graphics.ClipDisable();
		}
	}
	TextRender.TextColor(PreviousColor);
}
