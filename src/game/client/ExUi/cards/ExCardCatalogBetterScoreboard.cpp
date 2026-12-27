#include <engine/shared/config.h>

#include <game/client/ExUi/SettingsContentLayout.h>
#include <game/client/ExUi/SettingsPageLayout.h>
#include <game/client/components/menus.h>
#include <game/localization.h>

// 更好的计分板卡片内容。计分板相关配置集中在独立卡片中，避免与梦的小功能卡片耦合。
// 行距只由逐行 toggle 组按卡片 metrics 统一给出：组内每一行自己声明行距，
// 卡片和组都不再补行后 Space，所以卡底不会多出一档空白。
void CMenus::RenderExFunctionBetterScoreboardContent(CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float, bool PrewarmOnly)
{
	CSettingsContentLayoutFlow Flow(Content);
	CUIRect Row;
	if(Flow.Control("better-scoreboard", LineHeight, Row))
		RenderExFunctionCheckbox(&g_Config.m_ExBetterScoreboard, "Better scoreboard", Localize("Better scoreboard"), &g_Config.m_ExBetterScoreboard, &Row, PrewarmOnly);
	if(Flow.Control("scoreboard-cursor-key", CurrentSettingsContentMetrics().m_ButtonHeight, Row, ui_token::settings::RowGap(LineSpacing)) && !PrewarmOnly)
	{
		static CButtonContainer s_Reader, s_Clear;
		DoLine_KeyReader(Row, s_Reader, s_Clear, Localize("Toggle scoreboard cursor"), "toggle_scoreboard_cursor", BodySize);
	}
	DoSettingsToggleGroup(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_HUD, EXCLIENT_SETTINGS_TAB_HUD, Content,
		{
			{&g_Config.m_ExScoreboardPoints, "Scoreboard point check", Localize("Scoreboard point check")},
			{&g_Config.m_ExScoreboardPlaytime, "Scoreboard playtime", Localize("Scoreboard playtime"), nullptr, 0, Localize("Show total playtime from DDStats instead of points in scoreboard")},
			{&g_Config.m_ExScoreboardOnDeath, "Show scoreboard after death", Localize("Show scoreboard after death")},
			{&g_Config.m_ExScoreboardScroll, "Scroll mode", Localize("Scroll mode"), nullptr, 0, Localize("Use the scoreboard cursor mode to scroll the list")},
		},
		CurrentSettingsContentMetrics(), !PrewarmOnly);
}
