#include "translate_ui_popup.h"

#include "translate_backend.h"
#include "translate_ui_common.h"

#include <engine/shared/config.h>

#include <game/client/ExUi/UiTokens.h>
#include <game/client/gameclient.h>
#include <game/localization.h>

#include <game/client/ExUi/cards/ExCardCatalog.h>
#include <game/client/ExUi/SettingsPageLayout.h>
#include <game/client/ui_scrollregion.h>

void CTranslateSettingsPopup::Open(CUi *pUi, vec2 BottomRight, CGameClient *pGameClient)
{
	m_pUi = pUi;
	m_pGameClient = pGameClient;
	if(!pGameClient)
		return;
	const auto Layout = pGameClient->m_Menus.ExCurrentSettingsContentMetrics();
	const float Width = std::min(std::max(350.0f, Layout.m_BodySize * 40.0f), pUi->Screen()->w);
	const float Height = std::min(16.0f * (Layout.m_LineHeight + Layout.m_LineSpacing) + 52.0f, pUi->Screen()->h * 0.88f);
	const SPopupMenuProperties Props = ui_widget::SecondaryPanelProperties();
	const float X = std::clamp(BottomRight.x - Width, 0.0f, std::max(0.0f, pUi->Screen()->w - Width));
	const float Y = std::clamp(BottomRight.y - Height, 0.0f, std::max(0.0f, pUi->Screen()->h - Height));
	pUi->DoPopupMenu(this, X, Y, Width, Height, this, Render, Props);
}

CUi::EPopupMenuFunctionResult CTranslateSettingsPopup::Render(void *pContext, CUIRect View, bool Active)
{
	auto &State = *static_cast<CTranslateSettingsPopup *>(pContext);
	IUiContext Ctx;
	Ctx.m_pUi = State.m_pUi;
	if(State.m_pGameClient != nullptr && State.m_pGameClient->UiRuntimeV2() != nullptr)
	{
		Ctx.m_pAnim = &State.m_pGameClient->UiRuntimeV2()->AnimRuntime();
		Ctx.m_pTree = &State.m_pGameClient->UiRuntimeV2()->Tree();
		Ctx.m_ScopeHash = MakeUiScopeHash("translate_settings_popup");
		Ctx.m_FrameDt = State.m_pGameClient->UiRuntimeV2()->FrameDt();
	}
	const SUiTheme SharedTheme = ResolveInputFallbackTheme();
	const SExDropdownVisualStyle Style = ExSettingsDropdownVisualStyle(SharedTheme, ResolveConfiguredSecondaryPanelTheme().m_Border);
	ui_widget::CSecondaryPanel Panel(Ctx, View, Active, ui_widget::ResolveSecondaryPanelMetrics(State.m_pUi->Screen()->w), Style);
	if(Panel.Header(State.m_Title, State.m_CloseButton, Localize("Translation Settings")))
		return CUi::POPUP_CLOSE_CURRENT_AND_DESCENDANTS;

	const auto Header = ui_widget::ResolveSecondaryPanelMetrics(State.m_pUi->Screen()->w);
	View.Margin(Header.m_Margin, &View);
	View.HSplitTop(Header.m_TitleHeight + Header.m_DividerHeight + Header.m_Spacing * 2.0f, nullptr, &View);
	auto &Menus = State.m_pGameClient->m_Menus;
	const auto Layout = Menus.ExCurrentSettingsContentMetrics();
	static CScrollRegion s_Scroll;
	s_Scroll.Begin(&View);
	const float Top = View.y;
	CUIRect Content = View;
	Content.h = 10000.0f;
	NTranslateUi::NormalizeBackend(g_Config.m_ExTranslateBackend, sizeof(g_Config.m_ExTranslateBackend));
	ex_card_catalog::ExCardRenderHook::RenderExFunctionTranslateContent(&Menus, Content,
		Layout.m_LineHeight, Layout.m_BodySize, Layout.m_LineSpacing, Content.w / 3.0f, false);
	if(TranslateBackendNeedsConfiguration())
	{
		CUIRect Warning;
		Content.HSplitTop(Layout.m_LineHeight, &Warning, &Content);
		State.m_pUi->DoLabel(&Warning, Localize("Translation service is not configured correctly."), Layout.m_SmallSize, TEXTALIGN_MC);
	}
	s_Scroll.AddRect({View.x, Top, View.w, Content.y - Top});
	s_Scroll.End();
	return CUi::POPUP_KEEP_OPEN;
}
