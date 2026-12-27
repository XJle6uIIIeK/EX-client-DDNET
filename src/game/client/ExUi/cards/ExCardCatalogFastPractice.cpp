#include "ExCardCatalogInternal.h"

#include <engine/shared/config.h>
#include <engine/shared/localization.h>
#include <engine/textrender.h>

#include <game/client/ExUi/SettingsContentLayout.h>
#include <game/client/ExUi/SettingsPageLayout.h>
#include <game/client/ExUi/UiTokens.h>
#include <game/client/components/menus.h>
#include <game/client/components/menus_settings_controls.h>
#include <game/client/gameclient.h>
#include <game/localization.h>

void CMenusSettingsControls::RenderFastPracticeSettings(CSettingsContentLayoutFlow &Flow, bool ReadOnly)
{
	CUIRect Row;

	// 主控行：主世界影子是分支世界之外的另一条时间线，服务器眼中的自己停在
	// 开练习那一刻。关掉它可以从画面里彻底去掉这个“另一个我”。
	if(Flow.Control("fast-practice-show-main-world", m_CardMetrics.m_LineHeight, Row))
	{
		if(DoSettingsControlsCheckBox(&g_Config.m_ExFastPracticeShowMainWorld, "fast-practice-show-main-world", Localize("Show main-world ghost"), g_Config.m_ExFastPracticeShowMainWorld, &Row, !ReadOnly))
			g_Config.m_ExFastPracticeShowMainWorld ^= 1;
	}

	// 约定 A：不透明度只在影子可见时存在，隐藏时不占高、不可交互。
	// 它必须紧跟影子开关：中间插一行别的配置会让"这个滑杆调的是谁"变得费解。
	if(const auto MainWorldAlphaRows = SettingsDependentRows::Reveal("main-world-alpha", &GameClient()->m_Menus, Flow, g_Config.m_ExFastPracticeShowMainWorld != 0))
	{
		static int s_MainWorldAlphaInputId;
		CUIRect LabelColumn, ControlColumn;
		if(Flow.Control("fast-practice-main-world-alpha", m_CardMetrics.m_LineHeight, Row, ui_token::settings::RowGap(m_CardMetrics.m_LineSpacing)))
		{
			SplitSettingsControlRow(Row, m_CardMetrics, &LabelColumn, &ControlColumn);
			DoSettingsControlsMenuLabel("fast-practice-main-world-alpha", &LabelColumn, Localize("Main-world ghost opacity"), m_CardMetrics.m_BodySize, TEXTALIGN_ML, {}, (int)LabelColumn.w);
			GameClient()->m_Tooltips.DoSettingsToolTipForConfig(&s_MainWorldAlphaInputId, &Row, &g_Config.m_ExFastPracticeMainWorldAlpha, &LabelColumn);
			GameClient()->m_Menus.RenderExSettingsSliderWithValueInput(&s_MainWorldAlphaInputId, ControlColumn, &g_Config.m_ExFastPracticeMainWorldAlpha, 0, 100, "%", ReadOnly);
		}
	}

	// 计时与 HUD 上那一行共用 ex_fast_practice_timer：卡片只管开关，时间本身由
	// 分支世界推进的 tick 累计。
	if(Flow.Control("fast-practice-timer", m_CardMetrics.m_LineHeight, Row, ui_token::settings::RowGap(m_CardMetrics.m_LineSpacing)))
	{
		if(DoSettingsControlsCheckBox(&g_Config.m_ExFastPracticeTimer, "fast-practice-timer", Localize("Show practice timer"), g_Config.m_ExFastPracticeTimer, &Row, !ReadOnly))
			g_Config.m_ExFastPracticeTimer ^= 1;
	}

	if(Flow.Control("duo-practice-auto-rescue", m_CardMetrics.m_LineHeight, Row, ui_token::settings::RowGap(m_CardMetrics.m_LineSpacing)))
	{
		if(DoSettingsControlsCheckBox(&g_Config.m_ExDuoPracticeAutoRescue, "duo-practice-auto-rescue", Localize("Auto /r when both tees are frozen for over 100 ticks"), g_Config.m_ExDuoPracticeAutoRescue, &Row, !ReadOnly))
			g_Config.m_ExDuoPracticeAutoRescue ^= 1;
	}
}
