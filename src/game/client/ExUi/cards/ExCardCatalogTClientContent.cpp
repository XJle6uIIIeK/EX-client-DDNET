#include <base/log.h>
#include <base/math.h>
#include <base/perf_timer.h>
#include <base/str.h>
#include <base/system.h>
#include <base/types.h>

#include <engine/engine.h>
#include <engine/graphics.h>
#include <engine/http.h>
#include <engine/image.h>
#include <engine/keys.h>
#include <engine/serverbrowser.h>
#include <engine/shared/config.h>
#include <engine/shared/config_tags.h>
#include <engine/shared/jobs.h>
#include <engine/shared/json.h>
#include <engine/shared/localization.h>
#include <engine/storage.h>
#include <engine/textrender.h>
#include <engine/warning.h>

#include <game/client/ExUi/ExCardOrderModel.h>
#include <game/client/ExUi/ExCardRegistry.h>
#include <game/client/ExUi/ExDropdown.h>
#include <game/client/ExUi/SecondaryPanel.h>
#include <game/client/ExUi/SettingsCard.h>
#include <game/client/ExUi/SettingsContentLayout.h>
#include <game/client/ExUi/SettingsFontSelection.h>
#include <game/client/ExUi/SettingsPageLayout.h>
#include <game/client/ExUi/UiForms.h>
#include <game/client/ExUi/UiNavigation.h>
#include <game/client/ExUi/UiSurface.h>
#include <game/client/ExUi/cards/ExCardCatalog.h>
#include <game/client/ExUi/cards/ExCardCatalogTClientInternal.h>
#include <game/client/animstate.h>
#include <game/client/components/binds.h>
#include <game/client/components/chat.h>
#include <game/client/components/countryflags.h>
#include <game/client/components/menu_background.h>
#include <game/client/components/menus.h>
#include <game/client/components/exclient/font_download_storage.h>
#include <game/client/components/exclient/perf_logging.h>
#include <game/client/components/section_loader.h>
#include <game/client/components/skins.h>
#include <game/client/components/tclient/bindwheel.h>
#include <game/client/components/tclient/trails.h>
#include <game/client/gameclient.h>
#include <game/client/ex_icon.h>
#include <game/client/render.h>
#include <game/client/skin.h>
#include <game/client/ui.h>
#include <game/client/ui_listbox.h>
#include <game/client/ui_scrollregion.h>
#include <game/localization.h>

#include <SDL3/SDL_audio.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

using namespace FontIcons;
using namespace ex_tclient_cards;

// 调用点一律传临时 lambda，按值接收就只是一次移动；测量和紧凑渲染各要一份自有副本。
// 改签名要连 menus.h 里的声明一起动，省下的只有那次移动。
void CMenus::ConfigureSettingsCardSection(SSettingsSection &Section, const char *pTitle, const char *pStableCardId, std::function<float(CUIRect &, bool)> LayoutSection, float TopMargin) // NOLINT(performance-unnecessary-value-param)
{
	Section.m_pStableCardId = pStableCardId;
	// 已声明的内容不再绘制旧节标题，卡片头由公共 Deck 管理。
	Section.m_MeasureFn = [LayoutSection](CUIRect &Col) {
		std::vector<SSettingsContentRowDeclaration> vRows;
		{
			CSettingsContentLayoutScope Scope(vRows);
			LayoutSection(Col, false);
		}
		CSettingsContentLayoutCache Cache;
		const float Height = Cache.Resolve(vRows, Col.w, 0, {})->Height();
		Col.y += Height;
		Col.h = std::max(0.0f, Col.h - Height);
		return Height;
	};
	Section.m_RenderCompactFn = [LayoutSection](CUIRect &Col) { return LayoutSection(Col, true); };
	Section.m_RenderFullFn = Section.m_RenderCompactFn;
}
float CMenus::LayoutTClientPetCacheSection(CUIRect &CurrentColumn, bool)
{
	CUIRect Label, Button, PetSkinBox;
	IUiContext TClientPetTextInputCtx;
	TClientPetTextInputCtx.m_pUi = Ui();
	TClientPetTextInputCtx.m_pTooltips = &GameClient()->m_Tooltips;
	TClientPetTextInputCtx.m_pAnim = &GameClient()->UiRuntimeV2()->AnimRuntime();
	TClientPetTextInputCtx.m_pTree = &GameClient()->UiRuntimeV2()->Tree();
	TClientPetTextInputCtx.m_ScopeHash = MakeUiScopeHash("settings_tclient_pet_text_inputs");
	TClientPetTextInputCtx.m_FrameDt = GameClient()->UiRuntimeV2()->FrameDt();
	const float SavedY = CurrentColumn.y;
	CSettingsContentLayoutFlow Flow(CurrentColumn);
	CUIRect ShowPetRow;
	if(Flow.Control("tclient-show-pet", LineSize, ShowPetRow, RowSpacing))
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExPetShow, "tclient-show-pet", Localize("Show the pet"), &g_Config.m_ExPetShow, &ShowPetRow, LineSize);
	if(Flow.Control("tclient-pet-size", LineSize, Button, RowSpacing))
		DoSettingsScrollbarOption(SETTINGS_TCLIENT, m_TClientSettingsTab, "tclient-pet-size", &g_Config.m_ExPetSize, &g_Config.m_ExPetSize, &Button, Localize("Pet size"), 10, 500, &CUi::ms_LinearScrollbarScale, 0, "%");
	if(Flow.Control("tclient-pet-alpha", LineSize, Button, RowSpacing))
		DoSettingsScrollbarOption(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, "tclient-pet-alpha", &g_Config.m_ExPetAlpha, &g_Config.m_ExPetAlpha, &Button, Localize("Pet alpha"), 10, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
	if(Flow.Control("tclient-pet-skin", LineSize, PetSkinBox, RowSpacing))
	{
		SplitSettingsControlRow(PetSkinBox, CurrentSettingsContentMetrics(), &Label, &Button);
		DoSettingsMenuLabel(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, nullptr, &Label, Localize("Pet Skin:"), FontSize, TEXTALIGN_ML);
		static CLineInput s_PetSkin(g_Config.m_ExPetSkin, sizeof(g_Config.m_ExPetSkin));
		GameClient()->m_Tooltips.DoSettingsToolTipForConfig(&s_PetSkin, &PetSkinBox, g_Config.m_ExPetSkin, &Label);
		ui_widget::InputField(TClientPetTextInputCtx, &s_PetSkin, Button, nullptr, EditBoxFontSize, nullptr, true);
	}
	return CurrentColumn.y - SavedY;
}
float CMenus::LayoutTClientHudCacheSection(CUIRect &CurrentColumn, bool)
{
	CUIRect Button;
	const float SavedY = CurrentColumn.y;
	CSettingsContentLayoutFlow Flow(CurrentColumn);
	CUIRect Row;
	if(Flow.Control("tclient-mini-debug", LineSize, Row, ui_token::settings::RowGap(RowSpacing)))
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExMiniDebug, "tclient-mini-debug", Localize("Show position and angle (mini debug)"), &g_Config.m_ExMiniDebug, &Row, LineSize);
	if(Flow.Control("tclient-show-center-line", LineSize, Row, ui_token::settings::RowGap(RowSpacing)))
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExShowCenter, "tclient-show-center-line", Localize("Show the screen center line"), &g_Config.m_ExShowCenter, &Row, LineSize);
	if(const auto ShowCenterLineRevealScope = SettingsDependentRows::Reveal("show-center-line", this, Flow, g_Config.m_ExShowCenter))
	{
		CUIRect CenterColor;
		if(Flow.Control("tclient-center-line-color", CurrentSettingsContentMetrics().m_ButtonHeight, CenterColor, ui_token::settings::SubRowGap(RowSpacing)))
		{
			static CButtonContainer s_ShowCenterLineColor;
			// 默认色必须按 HSL 打包解回色块：配置项存的是 HSLA 位模式，直接当 RGBA 用会得到另一种颜色。
			DoLine_ColorPicker(&s_ShowCenterLineColor, CurrentSettingsContentMetrics(), &CenterColor, Localize("Screen center line color"), &g_Config.m_ExShowCenterColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ExShowCenterColor, true)), false, nullptr, true);
		}
		if(Flow.Control("tclient-center-line-width", LineSize, Button, ui_token::settings::SubRowGap(RowSpacing)))
			DoSettingsScrollbarOption(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, "tclient-center-line-width", &g_Config.m_ExShowCenterWidth, &g_Config.m_ExShowCenterWidth, &Button, Localize("Screen center line width"), 0, 20);
	}
	return CurrentColumn.y - SavedY;
}
SSettingsSection CMenus::BuildTClientPetCacheSection()
{
	SSettingsSection S;
	S.m_pName = "Pet";
	ConfigureSettingsCardSection(S, "Pet", "tclient:pet", [this](CUIRect &Col, bool Render) -> float { return LayoutTClientPetCacheSection(Col, Render); }, MarginBetweenSections);
	S.m_DependencyConfigInts = {&g_Config.m_ExPetShow, &g_Config.m_ExPetSize, &g_Config.m_ExPetAlpha};
	return S;
}
SSettingsSection CMenus::BuildTClientHudCacheSection()
{
	SSettingsSection S;
	S.m_pName = "TClient HUD";
	ConfigureSettingsCardSection(S, "TClient HUD", "tclient:hud", [this](CUIRect &Col, bool Render) -> float { return LayoutTClientHudCacheSection(Col, Render); }, Margin);
	S.m_DependencyConfigInts = {
		&g_Config.m_ExMiniDebug,
		&g_Config.m_ExShowCenter,
		&g_Config.m_ExShowCenterWidth,
	};
	S.m_DependencyConfigCols = {&g_Config.m_ExShowCenterColor};
	return S;
}
