#include "QmIslandVotePanel.h"

#include "UiTextRenderState.h"
#include "UiTokens.h"

#include <game/client/components/hud_media_island_logic.h>
#include <game/localization.h>

void qm_island_vote::Render(IGraphics &Graphics, ITextRender &TextRender, const CUIRect &SectionRect, const SVoteRenderInput &Input)
{
	using namespace ui_token::island_vote;
	const float S = Input.m_Scale;
	const float Left = SectionRect.x + PAD_X * S;
	const float Right = SectionRect.x + SectionRect.w - PAD_X * S;
	const float W = Right - Left;
	const float H = SectionRect.h;
	if(W <= 0 || H < COMPACT_FONT * S || S <= 0 || Input.m_Alpha <= 0)
		return;
	const CUiScopedTextRenderState TextState(TextRender);
	const float Alpha = std::clamp(Input.m_Alpha, 0.0f, 1.0f);
	const auto Pill = [&](float X, float Y, float Width, float Height, ColorRGBA Color, float A) {
		if(Width > 0 && Height > 0)
			Graphics.DrawRect(X, Y - Height * 0.5f, Width, Height, Color.WithMultipliedAlpha(A), IGraphics::CORNER_ALL, std::min(Width, Height) * 0.5f);
	};
	const auto Label = [&](float X, float Y, float Font, float Width, const char *pText, ColorRGBA Color, float A) {
		if(Width <= 0 || !pText || !*pText)
			return;
		CTextCursor Cursor;
		Cursor.SetPosition(vec2(X, Y - Font * 0.5f));
		Cursor.m_FontSize = Font;
		Cursor.m_LineWidth = Width + 0.01f;
		Cursor.m_Flags = TEXTFLAG_RENDER | TEXTFLAG_ELLIPSIS_AT_END;
		TextRender.TextColor(Color.WithMultipliedAlpha(A));
		TextRender.TextOutlineColor(TEXT_OUTLINE.WithMultipliedAlpha(A));
		TextRender.TextEx(&Cursor, pText);
	};
	const ColorRGBA Mint(0.39f, 0.94f, 0.76f, 1.0f);
	const ColorRGBA Coral(1.0f, 0.48f, 0.53f, 1.0f);
	const auto Bar = [&](float X, float Y, float Width, float Height, float A, bool Tick) {
		const float YesFrac = std::clamp(Input.m_AnimatedYes, 0.0f, 1.0f);
		const float NoFrac = std::clamp(Input.m_AnimatedNo, 0.0f, 1.0f - YesFrac);
		Pill(X, Y, Width, Height, TRACK_BG, A);
		Pill(X, Y, Width * YesFrac, Height, Mint, A);
		Pill(X + Width * (1.0f - NoFrac), Y, Width * NoFrac, Height, Coral, A);
		if(Tick)
			Pill(X + Width * 0.5f - S * 0.3f, Y, S * 0.6f, Height + S, THRESHOLD_TICK, A);
	};
	if(Input.m_ShowTopDivider)
		Pill(Left, SectionRect.y, W, 0.6f * S, DIVIDER, Alpha);
	constexpr float Font = 4.25f;
	const float Sub = 3.8f;
	const float TitleY = SectionRect.y + (Input.m_Expanded ? 5.7f : H * 0.5f);
	const auto Choice = [&](bool Positive, float Edge, float Y) {
		const char *pKey = Positive ? Input.m_pYesKey : Input.m_pNoKey;
		const ColorRGBA Color = Positive ? Mint : Coral;
		const bool Chosen = Input.m_TakenChoice == (Positive ? 1 : -1);
		char aLabel[128];
		str_format(aLabel, sizeof(aLabel), "%s%s%s  %d", pKey, *pKey ? "  " : "", Positive ? Localize("Yes") : Localize("No"), Positive ? Input.m_Yes : Input.m_No);
		const float Size = std::min(W * 0.22f, TextRender.TextWidth(Sub, aLabel) + 0.35f);
		const float X = Edge - Size;
		Label(X, Y, Sub, Size, aLabel, Color, Alpha);
		if(Chosen)
			Pill(X, Y + 3.2f, Size, 0.45f, Color, Alpha);
		return Size;
	};
	float Edge = Right - 1.0f;
	if(Input.m_Expanded)
	{
		char aSeconds[24];
		str_format(aSeconds, sizeof(aSeconds), "%d:%02d", Input.m_SecondsLeft / 60, Input.m_SecondsLeft % 60);
		const float TimerW = TextRender.TextWidth(Sub, aSeconds) + 0.4f;
		Label(Edge - TimerW, TitleY, Sub, TimerW, aSeconds, Input.m_SecondsLeft <= 5 ? Coral : TIMER_TEXT, Alpha);
		Edge -= TimerW + 4.0f;
	}
	if(Input.m_Expanded)
	{
		Edge -= Choice(false, Edge, TitleY) + 4.0f;
		Edge -= Choice(true, Edge, TitleY) + 4.0f;
	}
	else
	{
		const float Center = SectionRect.x + SectionRect.w * 0.5f;
		const float Y = SectionRect.y + H + 7.0f - 5.0f * (1.0f - Alpha);
		for(bool Positive : {true, false})
		{
			const float X = Center + (Positive ? -19.0f : 19.0f);
			const char *pKey = Positive ? Input.m_pYesKey : Input.m_pNoKey;
			char aText[128];
			str_format(aText, sizeof(aText), "%s %s  %d", pKey, Positive ? Localize("Yes") : Localize("No"), Positive ? Input.m_Yes : Input.m_No);
			Pill(X - 18.0f, Y, 36.0f, 10.0f, ColorRGBA(0.035f, 0.044f, 0.067f, 0.96f), Alpha);
			const float Size = std::min(31.0f, TextRender.TextWidth(Sub, aText) + 0.5f);
			Label(X - Size * 0.5f, Y, Sub, Size, aText, Positive ? Mint : Coral, Alpha);
		}
	}
	const float TitleX = Input.m_Expanded ? Left : SectionRect.x + 14.0f;
	if(Input.m_Expanded && QmHudIslandVoteHasReason(Input.m_pReason, Localize("No reason given")))
	{
		const float ReasonW = std::min((Edge - TitleX) * 0.38f, TextRender.TextWidth(Sub, Input.m_pReason) + 0.3f);
		Label(Edge - ReasonW, TitleY, Sub, ReasonW, Input.m_pReason, REASON_TEXT, Alpha);
		Edge -= ReasonW + 3.0f;
	}
	Label(TitleX, TitleY, Font, Edge - TitleX, Input.m_pDescription, ui_token::color::NEUTRAL_WHITE, Alpha);
	if(Input.m_Expanded)
		Bar(Left, SectionRect.y + H - 2.6f, W, 1.15f, Alpha, true);
}
