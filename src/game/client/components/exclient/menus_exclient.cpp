#include "menus_exclient_internal.h"

#include <base/perf_timer.h>
#include <base/str.h>

#include <engine/graphics.h>
#include <engine/shared/config.h>

#include <game/client/ExUi/ExScroll.h>
#include <game/client/ExUi/SecondaryPanel.h>
#include <game/client/ExUi/SettingsCardCollapseState.h>
#include <game/client/ExUi/UiDogfood.h>
#include <game/client/ExUi/UiNavigation.h>
#include <game/client/ExUi/cards/ExCardMeasureRevision.h>
#include <game/client/components/menus.h>
#include <game/client/components/exclient/perf_logging.h>
#include <game/client/gameclient.h>
#include <game/client/ui_scrollregion.h>
#include <game/localization.h>

#include <algorithm>
#include <array>
#include <iterator>
#include <vector>

using namespace ex_settings_menu;

namespace
{
	bool PerfDebugEnabled()
	{
		return g_Config.m_ExPerfEnabled;
	}

	void LogExPerfStage(IClient *pClient, const char *pStage, double DurationMs, bool Force = false, const char *pExtra = nullptr)
	{
		if(!PerfDebugEnabled())
			return;
		ExPerfLogStage("perf/exclient", pStage, DurationMs, Force, pClient, nullptr, nullptr, pExtra);
	}

}

void CMenus::RenderSettingsExClient(CUIRect MainView, bool PrewarmOnly)
{
	// 文本计划收集等 RenderOnly 场景也要保证绑定缓存可用（幂等）。
	EnsureSettingsBindCache();

	RenderSettingsExClientContent(MainView, PrewarmOnly);
}

void CMenus::RenderSettingsExClientContent(CUIRect MainView, bool PrewarmOnly)
{
	const bool ReadOnly = PrewarmOnly || Ui()->RenderOnly();
	const float UiScale = ResolveSettingsContentMetrics(MainView.w).m_UiScale;
	const SSettingsSubTabLayoutFrame SubTabs = ResolveSettingsSubTabLayout(MainView, UiScale);
	constexpr int NumTabs = NUMBER_OF_EXCLIENT_SETTINGS_TABS;
	CPerfTimer StageTimer;
	const int Tab = m_ExClientSettingsTab >= 0 && m_ExClientSettingsTab < NumTabs ? m_ExClientSettingsTab : EXCLIENT_SETTINGS_TAB_VISUAL;
	char aExtra[96];
	str_format(aExtra, sizeof(aExtra), "tab=%s", ms_apExClientSettingsTabKeys[Tab]);
	LogExPerfStage(Client(), "tabbar", StageTimer.ElapsedMs(), false, aExtra);

	static int s_PrevExTab = -1;
	if(!ReadOnly && Tab != s_PrevExTab)
	{
		if(s_PrevExTab >= 0 && PerfDebugEnabled())
		{
			char aPayload[128];
			str_format(aPayload, sizeof(aPayload), "event=tab_switch from=%s to=%s", ms_apExClientSettingsTabKeys[s_PrevExTab], ms_apExClientSettingsTabKeys[Tab]);
			ExPerfLogPayload("perf/exclient", aPayload, Client(), CurrentExUiPerfPage());
		}
		s_PrevExTab = Tab;
	}
	CUIRect Page = SubTabs.m_ContentRect;
	if(Tab == EXCLIENT_SETTINGS_TAB_HUD)
	{
		const auto Metrics = ResolveSettingsContentMetrics(MainView.w);
		const bool CanOpen = Client()->State() == IClient::STATE_ONLINE || Client()->State() == IClient::STATE_DEMOPLAYBACK;
		CUIRect Button;
		Page.HSplitTop(Metrics.m_ButtonHeight, &Button, &Page);
		Page.HSplitTop(Metrics.m_LineSpacing, nullptr, &Page);
		static CButtonContainer s_Editor;
		if(DoSettingsButton_Menu(SETTINGS_EXCLIENT, Tab, Tab, &s_Editor, "ex-hud-editor", Localize("HUD editor"), CanOpen ? 0 : -1, &Button, Metrics) && CanOpen && !ReadOnly)
		{
			GameClient()->m_HudEditor.SetActive(true);
			SetActive(false);
			return;
		}
	}
	RenderSettingsCatalogPage(Page, ms_apExClientSettingsTabKeys[Tab], ReadOnly);
}
