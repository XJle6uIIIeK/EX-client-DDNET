#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_CHAT_GRADIENT_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_CHAT_GRADIENT_H

#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <game/client/ExUi/ExColorGradient.h>
#include <game/client/ExUi/ExGradientGeometry.h>
#include <game/client/ui_rect.h>

enum class EExChatGradientRole
{
	SYSTEM,
	CLIENT,
	HIGHLIGHT,
	TEAM,
	FRIEND,
	NORMAL,
};

inline SExGradientGeometryBinding ExChatGradientBinding(CConfig &Config, EExChatGradientRole Role)
{
	switch(Role)
	{
	case EExChatGradientRole::SYSTEM:
		return {&Config.m_ExChatSystemGradientType, &Config.m_ExChatSystemGradientAngle, &Config.m_ExChatSystemGradientCenterX, &Config.m_ExChatSystemGradientCenterY, &Config.m_ExChatSystemGradientRange, &Config.m_ExChatSystemGradientReverse};
	case EExChatGradientRole::CLIENT:
		return {&Config.m_ExChatClientGradientType, &Config.m_ExChatClientGradientAngle, &Config.m_ExChatClientGradientCenterX, &Config.m_ExChatClientGradientCenterY, &Config.m_ExChatClientGradientRange, &Config.m_ExChatClientGradientReverse};
	case EExChatGradientRole::HIGHLIGHT:
		return {&Config.m_ExChatHighlightGradientType, &Config.m_ExChatHighlightGradientAngle, &Config.m_ExChatHighlightGradientCenterX, &Config.m_ExChatHighlightGradientCenterY, &Config.m_ExChatHighlightGradientRange, &Config.m_ExChatHighlightGradientReverse};
	case EExChatGradientRole::TEAM:
		return {&Config.m_ExChatTeamGradientType, &Config.m_ExChatTeamGradientAngle, &Config.m_ExChatTeamGradientCenterX, &Config.m_ExChatTeamGradientCenterY, &Config.m_ExChatTeamGradientRange, &Config.m_ExChatTeamGradientReverse};
	case EExChatGradientRole::FRIEND:
		return {&Config.m_ExChatFriendGradientType, &Config.m_ExChatFriendGradientAngle, &Config.m_ExChatFriendGradientCenterX, &Config.m_ExChatFriendGradientCenterY, &Config.m_ExChatFriendGradientRange, &Config.m_ExChatFriendGradientReverse};
	case EExChatGradientRole::NORMAL:
		return {&Config.m_ExChatNormalGradientType, &Config.m_ExChatNormalGradientAngle, &Config.m_ExChatNormalGradientCenterX, &Config.m_ExChatNormalGradientCenterY, &Config.m_ExChatNormalGradientRange, &Config.m_ExChatNormalGradientReverse};
	}
	return ExChatGradientBinding(Config, EExChatGradientRole::NORMAL);
}

inline SExColorGradient ExChatGradientStyle(const CConfig &Config, EExChatGradientRole Role, ColorRGBA Fallback)
{
	switch(Role)
	{
	case EExChatGradientRole::SYSTEM:
		return SExColorGradient::FromConfig(Config.m_ClMessageSystemGradient, Fallback, Config.m_ExChatSystemGradientType, Config.m_ExChatSystemGradientAngle,
			Config.m_ExChatSystemGradientCenterX, Config.m_ExChatSystemGradientCenterY, Config.m_ExChatSystemGradientRange, Config.m_ExChatSystemGradientReverse != 0);
	case EExChatGradientRole::CLIENT:
		return SExColorGradient::FromConfig(Config.m_ClMessageClientGradient, Fallback, Config.m_ExChatClientGradientType, Config.m_ExChatClientGradientAngle,
			Config.m_ExChatClientGradientCenterX, Config.m_ExChatClientGradientCenterY, Config.m_ExChatClientGradientRange, Config.m_ExChatClientGradientReverse != 0);
	case EExChatGradientRole::HIGHLIGHT:
		return SExColorGradient::FromConfig(Config.m_ClMessageHighlightGradient, Fallback, Config.m_ExChatHighlightGradientType, Config.m_ExChatHighlightGradientAngle,
			Config.m_ExChatHighlightGradientCenterX, Config.m_ExChatHighlightGradientCenterY, Config.m_ExChatHighlightGradientRange, Config.m_ExChatHighlightGradientReverse != 0);
	case EExChatGradientRole::TEAM:
		return SExColorGradient::FromConfig(Config.m_ClMessageTeamGradient, Fallback, Config.m_ExChatTeamGradientType, Config.m_ExChatTeamGradientAngle,
			Config.m_ExChatTeamGradientCenterX, Config.m_ExChatTeamGradientCenterY, Config.m_ExChatTeamGradientRange, Config.m_ExChatTeamGradientReverse != 0);
	case EExChatGradientRole::FRIEND:
		return SExColorGradient::FromConfig(Config.m_ClMessageFriendGradient, Fallback, Config.m_ExChatFriendGradientType, Config.m_ExChatFriendGradientAngle,
			Config.m_ExChatFriendGradientCenterX, Config.m_ExChatFriendGradientCenterY, Config.m_ExChatFriendGradientRange, Config.m_ExChatFriendGradientReverse != 0);
	case EExChatGradientRole::NORMAL:
		return SExColorGradient::FromConfig(Config.m_ClMessageGradient, Fallback, Config.m_ExChatNormalGradientType, Config.m_ExChatNormalGradientAngle,
			Config.m_ExChatNormalGradientCenterX, Config.m_ExChatNormalGradientCenterY, Config.m_ExChatNormalGradientRange, Config.m_ExChatNormalGradientReverse != 0);
	}
	return ExChatGradientStyle(Config, EExChatGradientRole::NORMAL, Fallback);
}

inline CUIRect ExChatGradientBounds(const CTextCursor &Start, const CTextCursor &Measured)
{
	const bool Wrapped = Measured.m_LineCount > Start.m_LineCount;
	const float X = Wrapped ? Start.m_StartX : Start.m_X;
	const float Width = Wrapped ? Measured.m_LongestLineWidth : Measured.m_X - Start.m_X;
	const float Y = Measured.m_HasVisualBoundingBox ? Measured.m_VisualTop : Start.m_Y;
	const float Height = Measured.m_HasVisualBoundingBox ? Measured.m_VisualBottom - Measured.m_VisualTop :
							       Start.m_FontSize * (Measured.m_LineCount - Start.m_LineCount + 1);
	return {X, Y, std::max(0.0001f, Width), std::max(0.0001f, Height)};
}

// 上下文只借用到同步生成顶点结束；退出后恢复游标，译文标记和后续片段不会继承正文渐变。
class CExChatGradientPaint
{
	CTextCursor &m_Cursor;
	CTextCursor::FColorSampler m_pfnPreviousSampler;
	const void *m_pPreviousContext;
	int m_PreviousColumns;
	int m_PreviousRows;
	SExColorGradient m_Gradient;
	SExGradientTextPaint m_Paint{};

public:
	CExChatGradientPaint(ITextRender *pTextRender, CTextCursor &Cursor, const char *pText, const SExColorGradient *pGradient) :
		m_Cursor(Cursor),
		m_pfnPreviousSampler(Cursor.m_pfnColorSampler),
		m_pPreviousContext(Cursor.m_pColorSamplerContext),
		m_PreviousColumns(Cursor.m_ColorSamplerColumns),
		m_PreviousRows(Cursor.m_ColorSamplerRows)
	{
		if(pGradient == nullptr || !pGradient->m_HasPalette || (pGradient->m_NumColors > 1 && pTextRender == nullptr) ||
			pText == nullptr || pText[0] == '\0' || (Cursor.m_Flags & TEXTFLAG_RENDER) == 0)
			return;
		m_Gradient = *pGradient;
		// 单色标也可保存透明度；均匀取色不需要重新测量整段文字。
		CUIRect Bounds = {0, 0, 1, 1};
		if(m_Gradient.m_NumColors > 1)
		{
			CTextCursor Measure = Cursor;
			Measure.m_Flags &= ~TEXTFLAG_RENDER;
			Measure.m_pfnColorSampler = nullptr;
			Measure.m_pColorSamplerContext = nullptr;
			Measure.m_CalculateVisualBoundingBox = true;
			Measure.m_HasVisualBoundingBox = false;
			Measure.m_LongestLineWidth = 0.0f;
			pTextRender->TextEx(&Measure, pText);
			Bounds = ExChatGradientBounds(Cursor, Measure);
		}
		m_Paint = {&m_Gradient, Bounds.TopLeft(), Bounds.Size(), 1.0f};
		const auto Grid = m_Gradient.m_NumColors == 1 ? std::array<int, 2>{1, 1} : ExGradientTextGrid(m_Gradient, Bounds.Size(), Cursor.m_FontSize);
		Cursor.m_pfnColorSampler = SExGradientTextPaint::Sample;
		Cursor.m_pColorSamplerContext = &m_Paint;
		Cursor.m_ColorSamplerColumns = Grid[0];
		Cursor.m_ColorSamplerRows = Grid[1];
	}

	~CExChatGradientPaint()
	{
		m_Cursor.m_pfnColorSampler = m_pfnPreviousSampler;
		m_Cursor.m_pColorSamplerContext = m_pPreviousContext;
		m_Cursor.m_ColorSamplerColumns = m_PreviousColumns;
		m_Cursor.m_ColorSamplerRows = m_PreviousRows;
	}

	CExChatGradientPaint(const CExChatGradientPaint &) = delete;
	CExChatGradientPaint &operator=(const CExChatGradientPaint &) = delete;
};

#endif
