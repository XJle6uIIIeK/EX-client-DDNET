#include "menus_qmclient_internal.h"

#include <base/perf_timer.h>
#include <base/str.h>

#include <engine/graphics.h>
#include <engine/shared/config.h>

#include <game/client/QmUi/QmScroll.h>
#include <game/client/QmUi/SecondaryPanel.h>
#include <game/client/QmUi/SettingsCardCollapseState.h>
#include <game/client/QmUi/UiDogfood.h>
#include <game/client/QmUi/UiNavigation.h>
#include <game/client/QmUi/cards/QmCardMeasureRevision.h>
#include <game/client/components/menus.h>
#include <game/client/components/qmclient/perf_logging.h>
#include <game/client/gameclient.h>
#include <game/client/ui_scrollregion.h>
#include <game/localization.h>

#include <algorithm>
#include <array>
#include <iterator>
#include <vector>

using namespace qm_settings_menu;

namespace
{
	bool PerfDebugEnabled()
	{
		return g_Config.m_QmPerfEnabled;
	}

	void LogQmPerfStage(IClient *pClient, const char *pStage, double DurationMs, bool Force = false, const char *pExtra = nullptr)
	{
		if(!PerfDebugEnabled())
			return;
		QmPerfLogStage("perf/qmclient", pStage, DurationMs, Force, pClient, nullptr, nullptr, pExtra);
	}

}

void CMenus::RenderSettingsQmClient(CUIRect MainView, bool PrewarmOnly)
{
	// 文本计划收集等 RenderOnly 场景也要保证绑定缓存可用（幂等）。
	EnsureSettingsBindCache();

	RenderSettingsQmClientContent(MainView, PrewarmOnly);
}

void CMenus::RenderSettingsQmClientContent(CUIRect MainView, bool PrewarmOnly)
{
	const bool ReadOnly = PrewarmOnly || Ui()->RenderOnly();
	const float UiScale = ResolveSettingsContentMetrics(MainView.w).m_UiScale;
	const SSettingsSubTabLayoutFrame SubTabs = ResolveSettingsSubTabLayout(MainView, UiScale);
	constexpr int NumTabs = NUMBER_OF_QMCLIENT_SETTINGS_TABS;
	CPerfTimer StageTimer;
	const int Tab = m_QmClientSettingsTab >= 0 && m_QmClientSettingsTab < NumTabs ? m_QmClientSettingsTab : QMCLIENT_SETTINGS_TAB_VISUAL;
	char aExtra[96];
	str_format(aExtra, sizeof(aExtra), "tab=%s", ms_apQmClientSettingsTabKeys[Tab]);
	LogQmPerfStage(Client(), "tabbar", StageTimer.ElapsedMs(), false, aExtra);

	static int s_PrevQmTab = -1;
	if(!ReadOnly && Tab != s_PrevQmTab)
	{
		if(s_PrevQmTab >= 0 && PerfDebugEnabled())
		{
			char aPayload[128];
			str_format(aPayload, sizeof(aPayload), "event=tab_switch from=%s to=%s", ms_apQmClientSettingsTabKeys[s_PrevQmTab], ms_apQmClientSettingsTabKeys[Tab]);
			QmPerfLogPayload("perf/qmclient", aPayload, Client(), CurrentQmUiPerfPage());
		}
		s_PrevQmTab = Tab;
	}
	CUIRect Page = SubTabs.m_ContentRect;
	if(Tab == QMCLIENT_SETTINGS_TAB_HUD)
	{
		const auto Metrics = ResolveSettingsContentMetrics(MainView.w);
		const bool CanOpen = Client()->State() == IClient::STATE_ONLINE || Client()->State() == IClient::STATE_DEMOPLAYBACK;
		CUIRect Button;
		Page.HSplitTop(Metrics.m_ButtonHeight, &Button, &Page);
		Page.HSplitTop(Metrics.m_LineSpacing, nullptr, &Page);
		static CButtonContainer s_Editor;
		if(DoSettingsButton_Menu(SETTINGS_QMCLIENT, Tab, Tab, &s_Editor, "ex-hud-editor", Localize("HUD editor"), CanOpen ? 0 : -1, &Button, Metrics) && CanOpen && !ReadOnly)
		{
			GameClient()->m_HudEditor.SetActive(true);
			SetActive(false);
			return;
		}
	}
	RenderSettingsCatalogPage(Page, ms_apQmClientSettingsTabKeys[Tab], ReadOnly);
}
