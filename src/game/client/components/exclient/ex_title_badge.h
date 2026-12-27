#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_EX_TITLE_BADGE_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_EX_TITLE_BADGE_H

#include "ex_title_appearance.h"

#include <engine/textrender.h>

#include <game/client/ExUi/ExBadgeGeometry.h>
#include <game/client/ExUi/UiTextRenderState.h>
#include <game/client/ExUi/UiTokens.h>
#include <game/client/ui_rect.h>

#include <cstdint>
#include <string>

inline constexpr float EX_TITLE_TEXT_WAVE_AMPLITUDE = 0.08f;
inline constexpr float EX_TITLE_TEXT_WAVE_FPS = 30.0f;

// 文字、带底板头衔和 Dev 徽章共用行高。无头衔时宽度为零，只保留纵向空间。
inline vec2 ExNameplateTitleSlot(float NameFontSize, int ScalePercent, bool Wave, float Width)
{
	const float Height = ExNameplateTitleHeight(NameFontSize, ScalePercent);
	return vec2(Width, Wave ? Height * (1.0f + 2.0f * EX_TITLE_TEXT_WAVE_AMPLITUDE) : Height);
}

std::string ExTitleDisplayText(const char *pTitle, const SExTitleAppearance &Appearance);
void ExPrepareTitleTextCursor(CTextCursor &Cursor, const char *pDisplayText, const SExTitleAppearance &Appearance, bool Wave, double Time);
CUIRect ExMeasureTitleText(ITextRender &TextRender, const char *pText, float FontSize);

inline int ExTitleTextFrame(const SExTitleAppearance &Appearance, bool Wave, double Time)
{
	return Wave || Appearance.m_TextShimmer ? static_cast<int>(Time * EX_TITLE_TEXT_WAVE_FPS) : -1;
}
void ExRenderTitleText(ITextRender &TextRender, const STextContainerIndex &Index, const CUIRect &Rect,
	const CUIRect &VisualBounds, const SExTitleAppearance &Appearance, float Alpha);

// 聊天前缀作为一个整体换行。文字款使用正文字号和字宽，胶囊还要给图标和内边距留位。
inline CUIRect ExLayoutTitleBadge(CTextCursor &Cursor, float LabelWidth, const SExTitleAppearance &Appearance = {})
{
	const float LineFontSize = Cursor.m_AlignedFontSize > 0.0f ? Cursor.m_AlignedFontSize : Cursor.m_FontSize;
	vec2 Size = Appearance.m_BackdropEnabled ?
			    ExTitleBadgeSize(LabelWidth, ExTitleBadgeLabelFontSize(Cursor.m_FontSize), Appearance.m_ShowLogo) :
			    vec2(LabelWidth, Cursor.m_FontSize);
	float Advance = Size.x + Cursor.m_FontSize * 0.15f;
	if(Cursor.m_LineWidth > 0.0f && Advance > 0.0f)
	{
		if(Cursor.m_X > Cursor.m_StartX && Cursor.m_X - Cursor.m_StartX + Advance > Cursor.m_LineWidth)
		{
			Cursor.m_LongestLineWidth = std::max(Cursor.m_LongestLineWidth, Cursor.m_X - Cursor.m_StartX);
			Cursor.m_X = Cursor.m_StartX;
			Cursor.m_Y += LineFontSize + (Cursor.m_AlignedFontSize > 0.0f ? Cursor.m_AlignedLineSpacing : Cursor.m_LineSpacing);
			++Cursor.m_LineCount;
		}
		const float Scale = std::min(1.0f, Cursor.m_LineWidth / Advance);
		Size *= Scale;
		Advance *= Scale;
	}
	const CUIRect Rect{Cursor.m_X, Cursor.m_Y + (LineFontSize - Size.y) * 0.5f, Size.x, Size.y};
	Cursor.m_X += Advance;
	Cursor.m_LongestLineWidth = std::max(Cursor.m_LongestLineWidth, Cursor.m_X - Cursor.m_StartX);
	Cursor.m_MaxCharacterHeight = std::max(Cursor.m_MaxCharacterHeight, Size.y);
	return Rect;
}

inline CUIRect ExTitleBadgeVisualBounds(const CTextCursor &Cursor)
{
	if(!Cursor.m_HasVisualBoundingBox)
		return {0.0f, 0.0f, Cursor.m_LongestLineWidth, Cursor.Height()};
	return {Cursor.m_VisualLeft - Cursor.m_StartX, Cursor.m_VisualTop - Cursor.m_StartY,
		Cursor.m_VisualRight - Cursor.m_VisualLeft, Cursor.m_VisualBottom - Cursor.m_VisualTop};
}

// 用可见字形边界居中，右侧舞台和围巾兔始终有独立空间。
inline vec2 ExTitleBadgeTextPosition(const CUIRect &Rect, const CUIRect &VisualBounds, const SExTitleAppearance &Appearance = {})
{
	const float Scale = Rect.h / EX_TITLE_BADGE_HEIGHT;
	const float Left = Appearance.m_BackdropEnabled ? ExTitleBadgeLeftPad(Appearance.m_ShowLogo) * Scale : 0.0f;
	const float Right = Appearance.m_BackdropEnabled ? EX_TITLE_BADGE_STAGE_WIDTH * Scale : 0.0f;
	const float Lift = Appearance.m_BackdropEnabled && Appearance.m_BackdropShape == EExTitleBackdropShape::HORIZON ? Scale : 0.0f;
	return {Rect.x + Left + (Rect.w - Left - Right - VisualBounds.w) * 0.5f - VisualBounds.x,
		Rect.y + (Rect.h - VisualBounds.h) * 0.5f - VisualBounds.y - Lift};
}

struct SExTitleBadgePlacement
{
	CUIRect m_Rect;
	SExTitleAppearance m_Appearance;
	STextContainerIndex m_TextContainerIndex;
	CUIRect m_TextVisualBounds{};
	std::string m_DisplayText;
	uint32_t m_SweepSeed = 0;

	void UpdateText(ITextRender &TextRender, const char *pText, bool Wave, double Time);
	void DeleteText(ITextRender *pTextRender);

private:
	int m_LastFrame = -2;
	bool m_LastWave = false;
	float m_LastHeight = 0.0f;
	STextContainerLayout m_LastLayout;
	SExTitleAppearance m_LastAppearance;
};

class CExTitleBadge
{
	CExBadgeGeometry m_Logo{EExBadgeGeometry::LOGO};
	IGraphics::CTextureHandle m_LogoDistance;
	uint32_t m_LogoGraphicsVersion = 0;
	bool RenderDistanceLogo(IGraphics *pGraphics, const CUIRect &Rect, ColorRGBA Color) const;

public:
	void Init(IGraphics *pGraphics);
	void Shutdown(IGraphics *pGraphics);
	void RenderLogo(IGraphics *pGraphics, const CUIRect &Rect, ColorRGBA Color) const;
	void RenderSurface(IGraphics *pGraphics, const CUIRect &Rect, const SExTitleAppearance &Appearance, float Alpha, double TimeSec) const;
	void RenderSweepOverlay(IGraphics *pGraphics, const CUIRect &Rect, const SExTitleAppearance &Appearance, float Alpha, double TimeSec, uint32_t SweepSeed) const;
	void Render(IGraphics *pGraphics, ITextRender *pTextRender, const SExTitleBadgePlacement &Placement, float Alpha, vec2 Offset, double TimeSec, double SweepTimeSec) const;
};

#endif
