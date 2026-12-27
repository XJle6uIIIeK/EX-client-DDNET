#ifndef GAME_CLIENT_COMPONENTS_TCLIENT_MENUS_TCLIENT_INTERNAL_H
#define GAME_CLIENT_COMPONENTS_TCLIENT_MENUS_TCLIENT_INTERNAL_H

#include <game/client/ExUi/SettingsPageLayout.h>
#include <game/client/ExUi/cards/ExCardCatalogTClientInternal.h>

namespace ex_tclient_menu
{
	constexpr int ResolveTClientSettingsTab(int Tab)
	{
		return Tab >= 0 && Tab < ex_tclient_cards::NUMBER_OF_TCLIENT_TABS ? Tab : ex_tclient_cards::TCLIENT_TAB_BINDWHEEL;
	}

	// 会话缓存继续使用原编号；旧聊天绑定页 (3) 与旧设置页 (0) 都回到绑定菜单。
	constexpr int TClientTabFromSession(int Tab)
	{
		switch(Tab)
		{
		case 4: return ex_tclient_cards::TCLIENT_TAB_STATUSBAR;
		case 2: return ex_tclient_cards::TCLIENT_TAB_WARLIST;
		default: return ex_tclient_cards::TCLIENT_TAB_BINDWHEEL;
		}
	}

	constexpr int TClientTabToSession(int Tab)
	{
		switch(Tab)
		{
		case ex_tclient_cards::TCLIENT_TAB_STATUSBAR: return 4;
		case ex_tclient_cards::TCLIENT_TAB_WARLIST: return 2;
		default: return 1;
		}
	}

	// 保留旧视觉、HUD 和功能页的会话编号，3、4 留给旧贡献者页和配置页。
	inline constexpr int LEGACY_EX_CONFIGS_TAB = 4;
	constexpr int ExClientTabToSession(int Tab)
	{
		constexpr int aSessionTabs[] = {0, 1, 2};
		static_assert(std::size(aSessionTabs) == CMenus::NUMBER_OF_EXCLIENT_SETTINGS_TABS);
		return Tab >= 0 && Tab < CMenus::NUMBER_OF_EXCLIENT_SETTINGS_TABS ? aSessionTabs[Tab] : aSessionTabs[CMenus::EXCLIENT_SETTINGS_TAB_VISUAL];
	}

	constexpr int ExClientTabFromSession(int Tab)
	{
		for(int Index = 0; Index < CMenus::NUMBER_OF_EXCLIENT_SETTINGS_TABS; ++Index)
			if(ExClientTabToSession(Index) == Tab)
				return Index;
		return CMenus::EXCLIENT_SETTINGS_TAB_VISUAL;
	}

	inline CUIRect TClientSettingsContentView(CUIRect MainView, CUIRect *pTabBar = nullptr)
	{
		const SSettingsContentMetrics Metrics = ResolveSettingsContentMetrics(MainView.w);
		const SSettingsSubTabLayoutFrame SubTabs = ResolveSettingsSubTabLayout(MainView, Metrics.m_UiScale);
		if(pTabBar != nullptr)
			*pTabBar = SubTabs.m_TabBarRect;
		return SubTabs.m_ContentRect;
	}

	// 设置页推进开发者 Tee 预览时间；绘制和预热沿用同一份进程内状态。
	void AdvancePreviewTime(float FrameTime);
}

#endif
