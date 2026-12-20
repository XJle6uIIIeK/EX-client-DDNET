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
	const float ExpandedAlpha = Alpha * (1.0f - QmHudMediaIslandLiquidSmoothStep(Input.m_CompactProgress * 1.4f));
	const float CompactAlpha = Alpha * QmHudMediaIslandLiquidSmoothStep((Input.m_CompactProgress - 0.35f) / 0.65f);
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
	const float Compact = std::clamp(Input.m_CompactProgress, 0.0f, 1.0f);
	const float TitleY = SectionRect.y + mix(5.3f, 5.6f, Compact);
	const float Font = mix(4.7f, 4.1f, Compact);
	const float Sub = 3.65f;
	const ColorRGBA Accent(0.69f, 0.77f, 1.0f, 1.0f);
	const bool Urgent = Input.m_SecondsLeft <= 5;
	char aSeconds[24];
	str_format(aSeconds, sizeof(aSeconds), "%d:%02d", Input.m_SecondsLeft / 60, Input.m_SecondsLeft % 60);
	const float TimerW = TextRender.TextWidth(Sub, aSeconds) + 4.0f;
	Pill(Right - TimerW, TitleY, TimerW, 6.4f, Urgent ? TIMER_PILL_URGENT_BG : TIMER_PILL_BG, Alpha);
	Label(Right - TimerW + 2.0f, TitleY, Sub, TimerW - 3.8f, aSeconds, Urgent ? Coral : Accent, Alpha);

	const bool Yes = Input.m_TakenChoice > 0;
	char aTally[48];
	str_format(aTally, sizeof(aTally), "%d / %d", Input.m_Yes, Input.m_No);
	const float TallyW = TextRender.TextWidth(Sub, aTally) + 0.3f;
	const float TitleW = W - TimerW - 2.0f - (TallyW + 3.0f) * Compact;
	Label(Left, TitleY, Font, TitleW, Input.m_pDescription, ui_token::color::NEUTRAL_WHITE, Alpha);
	if(CompactAlpha > 0.001f)
		Label(Right - TimerW - TallyW - 2.0f, TitleY, Sub, TallyW, aTally, Yes ? Mint : Coral, CompactAlpha);

	if(ExpandedAlpha > 0.001f)
	{
		const float Y = SectionRect.y + H * 0.61f;
		const auto Choice = [&](bool Positive) {
			const char *pKey = Positive ? Input.m_pYesKey : Input.m_pNoKey;
			const ColorRGBA Color = Positive ? Mint : Coral;
			char aLabel[128];
			str_format(aLabel, sizeof(aLabel), "%s%s%s  %d", pKey, *pKey ? "  " : "", Positive ? Localize("Yes") : Localize("No"), Positive ? Input.m_Yes : Input.m_No);
			const float Size = std::min(W * 0.33f, TextRender.TextWidth(Sub, aLabel) + 5.0f);
			const float X = Positive ? Left : Right - Size;
			Pill(X, Y, Size, 6.6f, Color.WithAlpha(0.15f), ExpandedAlpha);
			Label(X + 2.4f, Y, Sub, Size - 4.6f, aLabel, Color, ExpandedAlpha);
			return Size;
		};
		const float YesW = Choice(true);
		const float NoW = Choice(false);
		if(QmHudIslandVoteHasReason(Input.m_pReason, Localize("No reason given")))
		{
			const float Available = W - YesW - NoW - 4.0f;
			const float ReasonW = std::min(Available, TextRender.TextWidth(Sub, Input.m_pReason) + 0.3f);
			Label(Left + YesW + 2.0f + (Available - ReasonW) * 0.5f, Y, Sub, ReasonW, Input.m_pReason, REASON_TEXT, ExpandedAlpha);
		}
	}
	Bar(Left, SectionRect.y + H - 2.6f, W, 1.15f, Alpha, true);
}
