#include <game/client/components/ex_display.h>
#include <engine/shared/ex_visuals.h>
#include "QmCardCatalogInternal.h"

#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <game/client/QmUi/QmCardRegistry.h>
#include <game/client/QmUi/SettingsContentLayout.h>
#include <game/client/QmUi/SettingsPageLayout.h>
#include <game/client/QmUi/SettingsRowReveal.h>
#include <game/client/QmUi/UiForms.h>
#include <game/client/QmUi/UiTokens.h>
#include <game/client/components/menus.h>
#include <game/client/components/nameplate_text_effects.h>
#include <game/client/components/qmclient/modes.h>
#include <game/client/gameclient.h>
#include <game/client/ui_scrollregion.h>
#include <game/localization.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace qm_card_catalog
{
	bool QmCardRenderHook::BuildNameplateCard(const SQmCardBuildContext &Ctx, const char *pStableId, SSettingsCardDefinition &Out)
	{
		if(Ctx.m_pMenus == nullptr || pStableId == nullptr)
			return false;
		const qm_card_registry::SCardDefault *pDefault = qm_card_registry::FindByStableId(pStableId);
		if(pDefault == nullptr)
			return false;

		CMenus *pMenus = Ctx.m_pMenus;
		const SSettingsContentMetrics Metrics = Ctx.m_Metrics;
		const IUiContext CardCtx = Ctx.m_UiContext;
		constexpr int Page = CMenus::SETTINGS_APPEARANCE;
		constexpr int Tab = CMenus::APPEARANCE_TAB_NAME_PLATE;
		SLabelProperties SingleLineProps;
		SingleLineProps.m_DisallowNewline = true;
		SingleLineProps.m_StopAtEnd = true;
		SingleLineProps.m_MinimumFontSize = 6.0f;
		// 行距统一由行自己声明：声明阶段会把它记到上一行末尾，卡首那一行自动归零，
		// 所以这里不再在行后补 Space，卡底也不会多留一档。
		// 行声明统一走卡片自己的 Flow（helper 不再各建一份）：条件行的展开动画是按 Flow 的
		// 展开系数乘行高的，另建 Flow 的 helper 会让块内的行跳着出现、跳过应得的过渡。
		const auto NextRow = [Metrics](CSettingsContentLayoutFlow &Flow, const char *pId, CUIRect &Row) {
			return Flow.Control(pId, Metrics.m_LineHeight, Row, ui_token::settings::RowGap(Metrics.m_LineSpacing));
		};
		const auto NumericField = [pMenus, Metrics, CardCtx, NextRow](CSettingsContentLayoutFlow &Flow, const char *pTextId, const char *pLabel, int *pValue, int Min, int Max) {
			CUIRect Row;
			if(!NextRow(Flow, pTextId, Row))
				return;
			ui_widget::SNumericFieldOptions Options;
			Options.m_pLabel = pLabel;
			Options.m_FontSize = Metrics.m_BodySize;
			Options.m_LabelAlign = TEXTALIGN_ML;
			if(pMenus->PrepareSettingsNumericFieldLabel(Page, Tab, -1, pTextId, Row, pLabel, 0u, Options))
				return;
			ui_widget::NumericField(CardCtx, pMenus->GetSettingsNumericFieldState(pValue), pValue, pValue, Min, Max, Row, Options);
		};
		const auto CheckBox = [pMenus, Metrics, NextRow](CSettingsContentLayoutFlow &Flow, const char *pTextId, const char *pLabel, int *pValue) {
			CUIRect Row;
			if(NextRow(Flow, pTextId, Row) && pMenus->DoSettingsButton_CheckBox(Page, Tab, Tab, pValue, pTextId, pLabel, *pValue, &Row))
				*pValue ^= 1;
		};
		FSettingsCardRenderMeasured Render;
		if(str_comp(pStableId, "deck:appearance-name-plate-settings") == 0)
		{
			Render = [=](CUIRect &Content) {
				CSettingsContentLayoutFlow Flow(Content);
				const int *pOverrideSource = pMenus->TemporaryOverrideTooltip(&g_Config.m_QmNameplateShowScope) != nullptr ? &g_Config.m_QmNameplateShowScope : nullptr;
				int ShowScope = std::clamp(g_Config.m_QmNameplateShowScope, 0, QM_NAMEPLATE_SHOW_SCOPE_COUNT - 1);
				CUIRect RadioRow;
				if(Flow.Control("nameplate-show", Metrics.m_LineHeight, RadioRow, ui_token::settings::RowGap(Metrics.m_LineSpacing)) && pMenus->DoSettingsLine_RadioMenu(Page, Tab, Tab, RadioRow, "appearance-show-name-plates-label", Localize("Show name plates"),
																				pMenus->m_vButtonContainersNamePlateShow,
																				{"appearance-show-name-plates-none", "appearance-show-name-plates-current", "appearance-show-name-plates-local", "appearance-show-name-plates-others", "appearance-show-name-plates-others-local", "appearance-show-name-plates-all"},
																				{Localize("None", "Show name plates"), Localize("Current", "Show name plates"), Localize("Own characters", "Show name plates"), Localize("Others", "Show name plates"), Localize("Others and own", "Show name plates"), Localize("All", "Show name plates")},
																				{QM_NAMEPLATE_SHOW_SCOPE_OFF, QM_NAMEPLATE_SHOW_SCOPE_CURRENT, QM_NAMEPLATE_SHOW_SCOPE_LOCAL, QM_NAMEPLATE_SHOW_SCOPE_OTHERS, QM_NAMEPLATE_SHOW_SCOPE_OTHERS_LOCAL, QM_NAMEPLATE_SHOW_SCOPE_ALL},
																				ShowScope, Metrics, pOverrideSource, &g_Config.m_QmNameplateShowScope))
					g_Config.m_QmNameplateShowScope = ShowScope;

				CheckBox(Flow, "cl_nameplates_always", Localize("Always show nameplates regardless of distance"), &g_Config.m_ClNamePlatesAlways);
				CheckBox(Flow, "appearance-show-clan-above-name-plates", Localize("Show clan above name plates"), &g_Config.m_ClNamePlatesClan);
				pMenus->DoSettingsToggleGroup(Page, Tab, Tab, Content,
					{
						{&g_Config.m_ClNamePlatesTeamcolors, "appearance-name-plates-team-colors", Localize("Use team colors for name plates")},
						{&g_Config.m_ClNamePlatesFriendMark, "appearance-show-friend-icon-name-plates", Localize("Show friend icon in name plates")},
					},
					Metrics, Flow.Input());
				CheckBox(Flow, "appearance-show-client-ids-name-plates", Localize("Show client IDs in name plates"), &g_Config.m_ClNamePlatesIds);

				CheckBox(Flow, "tclient-nameplate-ping-circle", Localize("Show ping"), &g_Config.m_QmNameplatePingCircle);
				if(const auto PingRows = SettingsDependentRows::Reveal("ping-icon", pMenus, Flow, g_Config.m_QmNameplatePingCircle))
					CheckBox(Flow, "preview-wifi", Localize("Wi-Fi signal icon"), &ExDisplay::Wifi);
				CheckBox(Flow, "tclient-nameplate-country", Localize("Show country flags in nameplates"), &g_Config.m_QmNameplateCountry);
				CheckBox(Flow, "tclient-nameplate-skins", Localize("Show skin names in nameplate"), &g_Config.m_QmNameplateSkins);

				NumericField(Flow, "appearance-name-plates-size", Localize("Name plates size"), &g_Config.m_ClNamePlatesSize, -50, 100);
				CheckBox(Flow, "flying-nameplates", Localize("Floating nameplates"), &g_ExVisuals.m_Flying);
				if(g_ExVisuals.m_Flying)
				{
					CheckBox(Flow, "hide-nameplate-line", Localize("Hide tether"), &g_ExVisuals.m_HideLine);
					NumericField(Flow, "nameplate-lift", Localize("Lift"), &g_ExVisuals.m_Lift, 0, 120);
					NumericField(Flow, "nameplate-drag", Localize("Drag distance"), &g_ExVisuals.m_Drag, 0, 200);
					NumericField(Flow, "nameplate-follow", Localize("Follow speed"), &g_ExVisuals.m_Follow, 1, 100);
				}
				NumericField(Flow, "appearance-name-plates-offset", Localize("Name plates offset"), &g_Config.m_ClNamePlatesOffset, 10, 50);
				// 战队名尺寸只在上面的开关打开后出现：收起时整块不声明，展开按行长高。
				if(const auto ClanPlatesSizeRevealScope = SettingsDependentRows::Reveal("clan-plates-size", pMenus, Flow, g_Config.m_ClNamePlatesClan))
				{
					NumericField(Flow, "appearance-clan-plates-size", Localize("Clan plates size"), &g_Config.m_ClNamePlatesClanSize, -50, 100);
				}
				NumericField(Flow, "appearance-coords-size", Localize("Coords size"), &g_Config.m_ClNamePlatesCoordsSize, -50, 100);
				// 客户端 ID 的两行随开关展开；内层「单独一行 → 字号」再套一层，两层各自动画，互不抢系数。
				if(const auto ClientIdsRevealScope = SettingsDependentRows::Reveal("client-ids", pMenus, Flow, g_Config.m_ClNamePlatesIds))
				{
					CheckBox(Flow, "appearance-client-ids-separate-line", Localize("Show client IDs on a separate line"), &g_Config.m_ClNamePlatesIdsSeparateLine);
					if(const auto ClientIdsSizeRevealScope = SettingsDependentRows::Reveal("client-ids-size", pMenus, Flow, g_Config.m_ClNamePlatesIdsSeparateLine))
					{
						NumericField(Flow, "appearance-client-ids-size", Localize("Client IDs size"), &g_Config.m_ClNamePlatesIdsSize, ConfigLimits::ClNamePlatesIdsSize.m_Min, ConfigLimits::ClNamePlatesIdsSize.m_Max);
					}
				}
			};
		}
		else if(str_comp(pStableId, "deck:appearance-name-plate-hook-strength") == 0)
		{
			Render = [=](CUIRect &Content) {
				CSettingsContentLayoutFlow Flow(Content);
				CUIRect Row;
				const bool HasToggle = NextRow(Flow, "hook-strength-enabled", Row);
				if(HasToggle && pMenus->DoSettingsButton_CheckBox(Page, Tab, -1, &g_Config.m_ClNamePlatesStrong, "appearance-show-hook-strength-icon", Localize("Show hook strength icon indicator"), g_Config.m_ClNamePlatesStrong, &Row, SingleLineProps))
					g_Config.m_ClNamePlatesStrong = g_Config.m_ClNamePlatesStrong ? 0 : 1;
				const auto HookStrengthRows = SettingsDependentRows::Reveal("hook-strength", pMenus, Flow, g_Config.m_ClNamePlatesStrong);
				if(!HookStrengthRows)
					return;
				static int s_StrongNumberId;
				if(NextRow(Flow, "hook-strength-number", Row))
				{
					pMenus->Ui()->DoConfigTooltip(&s_StrongNumberId, &Row, &g_Config.m_ClNamePlatesStrong);
					if(pMenus->DoSettingsButton_CheckBox(Page, Tab, -1, &s_StrongNumberId, "appearance-show-hook-strength-number", Localize("Show hook strength number indicator"), g_Config.m_ClNamePlatesStrong == 2, &Row, SingleLineProps))
						g_Config.m_ClNamePlatesStrong = g_Config.m_ClNamePlatesStrong != 2 ? 2 : 1;
				}
				CUIRect RadioRow;
				if(Flow.Control("hook-strength-scope", Metrics.m_LineHeight, RadioRow, ui_token::settings::RowGap(Metrics.m_LineSpacing)))
				{
					pMenus->DoSettingsLine_RadioMenu(Page, Tab, Tab, RadioRow, "appearance-hook-strength-scope-label", Localize("Hook strength scope"),
						pMenus->m_vButtonContainersNamePlateHookStrongWeakScope,
						{"appearance-hook-strength-scope-self", "appearance-hook-strength-scope-others", "appearance-hook-strength-scope-strong", "appearance-hook-strength-scope-weak", "appearance-hook-strength-scope-all"},
						{Localize("Self"), Localize("Others"), Localize("Strong hook"), Localize("Weak hook"), Localize("All")},
						{QM_HOOK_STRONG_WEAK_SCOPE_SELF, QM_HOOK_STRONG_WEAK_SCOPE_OTHERS, QM_HOOK_STRONG_WEAK_SCOPE_STRONG, QM_HOOK_STRONG_WEAK_SCOPE_WEAK, QM_HOOK_STRONG_WEAK_SCOPE_ALL},
						g_Config.m_QmNameplateHookStrongWeakScope, Metrics);
				}
				static CButtonContainer s_StrongColor, s_WeakColor;
				CUIRect s_StrongColorRow;
				if(Flow.Control("s_StrongColor", Metrics.m_LineHeight, s_StrongColorRow, ui_token::settings::RowGap(Metrics.m_LineSpacing)))
				{
					pMenus->DoLine_ColorPicker(&s_StrongColor, Metrics, &s_StrongColorRow, Localize("Strong hook color"), &g_Config.m_QmNameplateStrongHookColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_QmNameplateStrongHookColor)), false);
				}
				CUIRect s_WeakColorRow;
				if(Flow.Control("s_WeakColor", Metrics.m_LineHeight, s_WeakColorRow, ui_token::settings::RowGap(Metrics.m_LineSpacing)))
				{
					pMenus->DoLine_ColorPicker(&s_WeakColor, Metrics, &s_WeakColorRow, Localize("Weak hook color"), &g_Config.m_QmNameplateWeakHookColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_QmNameplateWeakHookColor)), false);
				}
				NumericField(Flow, "appearance-hook-strength-size", Localize("Size of hook strength icon and number indicator"), &g_Config.m_ClNamePlatesStrongSize, -50, 100);
			};
		}
		else if(str_comp(pStableId, "deck:appearance-name-plate-key-presses") == 0)
		{
			Render = [=](CUIRect &Content) {
				CSettingsContentLayoutFlow Flow(Content);
				CUIRect RadioRow;
				if(Flow.Control("keypress-scope", Metrics.m_LineHeight, RadioRow, ui_token::settings::RowGap(Metrics.m_LineSpacing)))
				{
					pMenus->DoSettingsLine_RadioMenu(Page, Tab, Tab, RadioRow, "appearance-show-key-presses-label", Localize("Show players' key presses"),
						pMenus->m_vButtonContainersNamePlateKeyPresses,
						{"appearance-show-key-presses-none", "appearance-show-key-presses-own", "appearance-show-key-presses-others", "appearance-show-key-presses-all"},
						{Localize("None", "Show players' key presses"), Localize("Own", "Show players' key presses"), Localize("Others", "Show players' key presses"), Localize("All", "Show players' key presses")},
						{0, 3, 1, 2}, g_Config.m_ClShowDirection, Metrics, &g_Config.m_ClShowDirection);
				}
				if(const auto DirectionSizeRows = SettingsDependentRows::Reveal("direction-size", pMenus, Flow, g_Config.m_ClShowDirection > 0))
					NumericField(Flow, "appearance-key-press-icons-size", Localize("Size of key press icons"), &g_Config.m_ClDirectionSize, -50, 100);
			};
		}
		else
			return false;

		Out = {};
		Out.m_Spec = {pDefault->m_pStableId, Localize(pDefault->m_pTitle), qm_card_registry::ResolveLocalizedDescription(*pDefault)};
		Out.m_Render = [Render](CUIRect Content) { Render(Content); };
		Out.m_RenderMeasured = std::move(Render);
		UseDeclaredModuleContent(Ctx, Out);
		return true;
	}
}
