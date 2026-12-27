#include "ExSearchHeader.h"

#include "UiSurface.h"
#include "UiTokens.h"

#include <engine/graphics.h>
#include <engine/textrender.h>

#include <generated/client_data.h>

#include <game/client/ui.h>

void ex_search_header::Render(CUi *pUi, IGraphics *pGraphics, ITextRender *pTextRender, const SLayout &Layout, const char *pText, float UiScale, float OffsetY)
{
	if(Layout.m_Logo.h <= 0.0f)
		return;
	CUIRect Logo = Layout.m_Logo;
	CUIRect Subtitle = Layout.m_Subtitle;
	Logo.y += OffsetY;
	Subtitle.y += OffsetY;
	if(!pUi->DrawingSuppressed())
		pUi->DoLabel(&Logo, "EXclient", 32.0f * UiScale, TEXTALIGN_MC);
	SLabelProperties Props;
	Props.m_MaxWidth = Subtitle.w;
	Props.m_EnableWidthCheck = false;
	const ColorRGBA PreviousColor = pTextRender->GetTextColor();
	pTextRender->TextColor(ui_token::color::TEXT_SECONDARY);
	pUi->DoLabel(&Subtitle, pText, 14.0f * UiScale, TEXTALIGN_MC, Props);
	pTextRender->TextColor(PreviousColor);
}

void ex_search_header::RenderBarShadow(const IUiContext &Ctx, const CUIRect &BarRect, float Radius, float UiScale)
{
	if(Ctx.m_pUi == nullptr || Ctx.m_pUi->MeasurementOnly() || Ctx.m_pUi->DrawingSuppressed() || BarRect.w <= 0.0f || BarRect.h <= 0.0f)
		return;
	const float Scale = std::max(UiScale, 0.1f);
	SRoundedGlowParams ShadowParams;
	ShadowParams.m_Radius = Radius;
	ShadowParams.m_Spread = ui_token::search_bar::SHADOW_SPREAD * Scale;
	ShadowParams.m_Falloff = ui_token::search_bar::SHADOW_FALLOFF;
	ShadowParams.m_Corners = IGraphics::CORNER_ALL;
	DrawRoundedSurfaceGlow(Ctx, BarRect, Ctx.m_pUi->ScaleControlAlpha(ui_token::color::SURFACE_SHADOW.WithAlpha(ui_token::search_bar::SHADOW_ALPHA)), ShadowParams);
}
