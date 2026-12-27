#include "ExCardCatalogInternal.h"

#include <base/system.h>

#include <engine/shared/config.h>
#include <engine/shared/localization.h>
#include <engine/textrender.h>

#include <game/client/ExUi/ExCardRegistry.h>
#include <game/client/ExUi/SettingsContentLayout.h>
#include <game/client/ExUi/SettingsPageLayout.h>
#include <game/client/ExUi/SettingsRowReveal.h>
#include <game/client/ExUi/UiTextRenderState.h>
#include <game/client/ExUi/UiTokens.h>
#include <game/client/ExUi/UiForms.h>
#include <game/client/components/menus.h>
#include <game/client/gameclient.h>
#include <game/localization.h>

// 自动开启只改运行态；卡片显示当前开关状态，并保留玩家保存的默认值。
void CMenus::RenderExSelfKillProtectionContent(CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	CSettingsContentLayoutFlow Flow(Content);
	CUIRect Row, LabelColumn, ControlColumn;
	const float HintSize = CurrentSettingsContentMetrics().m_SmallSize;
	const auto MeasureHint = [this](const char *pText, float Width, float FontSize) {
		return TextRender()->TextBoundingBox(FontSize, pText, -1, Width).m_H + FontSize * 0.25f;
	};
	const auto DrawHint = [this, HintSize](const CUIRect &Hint, const char *pText) {
		SLabelProperties Props;
		Props.m_MaxWidth = Hint.w;
		Props.m_EnableWidthCheck = false;
		ITextRender &Text = *TextRender();
		const CUiScopedTextRenderState TextState(Text);
		Text.TextColor(ui_token::color::TEXT_TIP);
		Ui()->DoLabel(&Hint, pText, HintSize, TEXTALIGN_ML, Props);
	};

	// 卡内直接提供开关与两行绑定控件，交互与绑定卡/功能卡键位行一致（点击改键、Esc 取消、垃圾桶清除）。
	// 自动开启后显示为勾选。过起点之前，开启的保护暂不拦截。
	static const void *s_EnabledCheckboxId = &s_EnabledCheckboxId;
	if(Flow.Control("self-kill-protection-enabled", LineHeight, Row))
	{
		bool Changed;
		bool Enabled;
		{
			// 控件用配置地址解析提示。即使渲染提前退出，也要恢复玩家保存的默认值。
			struct SRestoreDefault
			{
				int m_Value = g_Config.m_ExSelfKillEnabled;
				~SRestoreDefault() { g_Config.m_ExSelfKillEnabled = m_Value; }
			} RestoreDefault;
			g_Config.m_ExSelfKillEnabled = GameClient()->m_ExSelfKillProtection.Enabled() ? 1 : 0;
			Changed = RenderExFunctionCheckbox(s_EnabledCheckboxId, "self-kill-protection-enabled", Localize("Enable self-kill protection"), &g_Config.m_ExSelfKillEnabled, &Row, PrewarmOnly);
			Enabled = g_Config.m_ExSelfKillEnabled != 0;
		}
		if(Changed)
			GameClient()->SetExSelfKillProtection(Enabled, false);
	}

	if(const auto ModeRows = SettingsDependentRows::Reveal("self-kill-protection-mode-rows", this, Flow, GameClient()->m_ExSelfKillProtection.Enabled()))
	{
		if(Flow.Control("self-kill-protection-mode", LineHeight, Row, ui_token::settings::SubRowGap(LineSpacing)))
		{
			SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn, ESettingsControlWidth::LONG_CHOICE);
			DoSettingsMenuLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_GAMEPLAY, EXCLIENT_SETTINGS_TAB_GAMEPLAY, "self-kill-protection-mode", &LabelColumn, Localize("Protection mode"), BodySize, TEXTALIGN_ML, {}, (int)LabelColumn.w);
			static CButtonContainer s_aModeButtons[2];
			const char *apModes[] = {Localize("Block", "Self-kill protection"), Localize("Confirm with repeated presses")};
			const int CurrentMode = g_Config.m_ExSelfKillMode != 0;
			const int Selected = DoSegmentedChoice(s_aModeButtons, apModes, 2, CurrentMode, ControlColumn, ui_token::radius::BASE, nullptr, BodySize, &g_Config.m_ExSelfKillMode);
			if(Selected >= 0 && Selected != CurrentMode && Flow.Input() && !PrewarmOnly && !Ui()->RenderOnly())
				g_Config.m_ExSelfKillMode = Selected;
		}

		const bool BlockMode = g_Config.m_ExSelfKillMode == 0;
		if(const auto BlockRows = SettingsDependentRows::Reveal("self-kill-protection-block-rows", this, Flow, BlockMode))
		{
			static CButtonContainer s_ReaderButtonSelfKillOff, s_ClearButtonSelfKillOff;
			static CButtonContainer s_ReaderButtonSelfKillOn, s_ClearButtonSelfKillOn;
			if(Flow.Control("self-kill-protection-bind-on", LineHeight, Row, ui_token::settings::SubRowGap(LineSpacing)))
				RenderExHudKeyBindRow(Row, s_ReaderButtonSelfKillOn, s_ClearButtonSelfKillOn, Localize("Protection on key"), "ex_self_kill_on", LineHeight, BodySize, 0.0f, LabelWidth);
			if(Flow.Control("self-kill-protection-bind-off", LineHeight, Row, ui_token::settings::SubRowGap(LineSpacing)))
				RenderExHudKeyBindRow(Row, s_ReaderButtonSelfKillOff, s_ClearButtonSelfKillOff, Localize("Protection off key"), "ex_self_kill_off", LineHeight, BodySize, 0.0f, LabelWidth);
		}
		if(const auto CountRows = SettingsDependentRows::Reveal("self-kill-confirmation", this, Flow, !BlockMode))
		{
			if(Flow.Control("self-kill-press-count", LineHeight, Row, ui_token::settings::SubRowGap(LineSpacing)))
			{
				SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
				DoSettingsMenuLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_GAMEPLAY, EXCLIENT_SETTINGS_TAB_GAMEPLAY, "self-kill-press-count", &LabelColumn, Localize("Presses to confirm"), BodySize, TEXTALIGN_ML, {}, (int)LabelColumn.w);
				GameClient()->m_Tooltips.DoSettingsToolTipForConfig(&g_Config.m_ExSelfKillPressCount, &Row, &g_Config.m_ExSelfKillPressCount, &LabelColumn);
				RenderExSettingsSliderWithValueInput(&g_Config.m_ExSelfKillPressCount, ControlColumn, &g_Config.m_ExSelfKillPressCount, 2, 10, "", PrewarmOnly);
			}
		}
	}

	static CButtonContainer s_ReaderButtonToggle, s_ClearButtonToggle;
	if(Flow.Control("self-kill-protection-toggle-key", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		RenderExHudKeyBindRow(Row, s_ReaderButtonToggle, s_ClearButtonToggle, Localize("Toggle: Self-kill protection", "Self-kill protection"), "ex_self_kill_toggle", LineHeight, BodySize, 0.0f, LabelWidth);

	// 自动开启：0 = 永不自动开启（默认），大于 0 表示进图后第几分钟自动拦下 K 键。
	// 与其它卡的数值行同一套标签 + 滑杆 + 数值输入布局。
	static int s_AutoDelayInputId;
	if(Flow.Control("self-kill-protection-auto-delay", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
	{
		SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
		DoSettingsMenuLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_GAMEPLAY, EXCLIENT_SETTINGS_TAB_GAMEPLAY, "self-kill-protection-auto-delay", &LabelColumn, Localize("Auto-enable after joining"), BodySize, TEXTALIGN_ML, {}, (int)LabelColumn.w);
		GameClient()->m_Tooltips.DoSettingsToolTipForConfig(&s_AutoDelayInputId, &Row, &g_Config.m_ExSelfKillAutoDelay, &LabelColumn);
		RenderExSettingsSliderWithValueInput(&s_AutoDelayInputId, ControlColumn, &g_Config.m_ExSelfKillAutoDelay, 0, 60, Localize("min", "minutes"), PrewarmOnly, ui_widget::NUMERIC_FIELD_ZERO_NEVER);
	}
	Flow.Space(ui_token::settings::RowGap(LineSpacing));

	Flow.Text("self-kill-protection-hint", Localize("Protection only applies after crossing the start line. Fast practice still resets normally."), 0.0f, HintSize, 0.0f, MeasureHint, DrawHint);
}

namespace ex_card_catalog
{
	bool BuildSelfKillProtectionCard(const SExCardBuildContext &Ctx, SSettingsCardDefinition &Out)
	{
		if(Ctx.m_pMenus == nullptr)
			return false;

		CMenus *pMenus = Ctx.m_pMenus;
		const float LineHeight = Ctx.m_Metrics.m_LineHeight;
		const float BodySize = Ctx.m_Metrics.m_BodySize;
		const float LineSpacing = Ctx.m_Metrics.m_LineSpacing;
		const float LabelWidth = Ctx.m_LabelWidth;
		const bool ReadOnly = Ctx.m_ReadOnly;
		const auto Render = [pMenus, LineHeight, BodySize, LineSpacing, LabelWidth](CUIRect &Content, const bool PrewarmOnly) {
			ExCardRenderHook::RenderExSelfKillProtectionContent(pMenus, Content, LineHeight, BodySize, LineSpacing, LabelWidth, PrewarmOnly);
		};

		Out = {};
		Out.m_Spec = {"ex:self_kill_protection", Localize("Client-side self-kill protection"), ex_card_registry::ResolveLocalizedDescription("ex:self_kill_protection")};
		Out.m_Render = [Render, ReadOnly](CUIRect Content) { Render(Content, ReadOnly); };
		Out.m_RenderMeasured = [Render, ReadOnly](CUIRect &Content) { Render(Content, ReadOnly); };
		UseDeclaredModuleContent(Ctx, Out);
		return true;
	}
} // namespace ex_card_catalog
