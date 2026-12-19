#include "menus_tclient_internal.h"

#include <base/perf_timer.h>
#include <base/str.h>
#include <base/system.h>

#include <engine/graphics.h>
#include <engine/shared/config.h>

#include <game/client/QmUi/QmLocalizedLabels.h>
#include <game/client/QmUi/UiNavigation.h>
#include <game/client/components/menus.h>
#include <game/client/gameclient.h>
#include <game/localization.h>

using namespace qm_tclient_cards;
using namespace qm_tclient_menu;

void CMenus::RenderSettingsTClient(CUIRect MainView, bool PrewarmOnly)
{
	const bool ReadOnly = PrewarmOnly || Ui()->RenderOnly();
	if(!ReadOnly)
		EnsureSettingsBindCache();

	const SSettingsContentMetrics Metrics = ResolveSettingsContentMetrics(MainView.w);
	const CTClientCardMetricsScope PageMetrics(Metrics);
	CPerfTimer RenderTimer;
	if(!ReadOnly)
		AdvancePreviewTime(Client()->RenderFrameTime());

	CUIRect TabBar;
	const int ActiveTab = ResolveTClientSettingsTab(m_TClientSettingsTab);

	MainView = TClientSettingsContentView(MainView, &TabBar);
	const int Tab = ActiveTab;
	CUIRect ContentView = MainView;
	// 子 Tab 的入场由设置 Card Deck 统一处理，避免和页面级位移动效叠加。
	const bool TransitionActive = false;

	{
		CPerfTimer StageTimer;
		switch(Tab)
		{
		case TCLIENT_TAB_BINDWHEEL: RenderSettingsTClientBindWheel(ContentView, ReadOnly); break;
		case TCLIENT_TAB_WARLIST: RenderSettingsTClientWarList(ContentView, ReadOnly); break;
		}
		char aExtra[96];
		str_format(aExtra, sizeof(aExtra), "tab=%d transition=%d", Tab, TransitionActive ? 1 : 0);
		LogTClientPerfStageEx("tclient_tab", nullptr, ETClientSettingsPerfStage::TAB_SHELL, StageTimer.ElapsedMs(), TransitionActive, aExtra);
		LogTClientPerfStage("tclient_tab_content", StageTimer.ElapsedMs(), TransitionActive, aExtra);
	}

	char aExtra[96];
	str_format(aExtra, sizeof(aExtra), "tab=%d transition=%d", Tab, TransitionActive ? 1 : 0);
	LogTClientPerfStage("tclient_page_total", RenderTimer.ElapsedMs(), false, aExtra);
	if(!ReadOnly)
	{
		m_SettingsRuntimeMetadata.m_LastTClientTab = Tab;
		m_SettingsRuntimeMetadata.m_Valid = true;
	}
}

void CMenus::RenderSettingsTClientBindWheel(CUIRect MainView, bool PrewarmOnly)
{
	RenderSettingsCatalogPage(MainView, "tclient-bind-wheel", PrewarmOnly);
}

void CMenus::RenderSettingsTClientWarList(CUIRect MainView, bool PrewarmOnly)
{
	RenderSettingsCatalogPage(MainView, "tclient-warlist", PrewarmOnly);
}

void CMenus::RenderSettingsTClientProfiles(CUIRect MainView, bool PrewarmOnly)
{
	RenderSettingsCatalogPage(MainView, "tclient-profiles", PrewarmOnly);
}
