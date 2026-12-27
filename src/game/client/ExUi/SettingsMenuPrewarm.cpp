#include <engine/shared/config.h>

#include <game/client/ExUi/SettingsMenuPrewarmScope.h>
#include <game/client/components/menus.h>
#include <game/client/components/tclient/menus_tclient_internal.h>

#include <algorithm>

using namespace ex_tclient_menu;

void CMenus::BuildExClientSettingsMenuTextPlan(std::vector<SMenuTextPlanItem> &vItems, CUIRect MainView, int Tab)
{
	Tab = std::clamp(Tab, 0, NUMBER_OF_EXCLIENT_SETTINGS_TABS - 1);

	const CSettingsTextPlanValueRestore SettingsPageRestore(g_Config.m_UiSettingsPage);
	const CSettingsTextPlanValueRestore TabRestore(m_ExClientSettingsTab);
	const CSettingsTextPlanCollectionScope CollectionScope(m_MenuTextPlanCollecting, m_pMenuTextPlanCollection, m_MenuTextPlanPendingActive, m_MenuTextPlanPendingItem, vItems);

	g_Config.m_UiSettingsPage = SETTINGS_EXCLIENT;
	m_ExClientSettingsTab = Tab;
	RunSettingsTextPlanMeasurement(Ui(), [&] { RenderSettings(MainView); });
}

void CMenus::BuildContributorsSettingsMenuTextPlan(std::vector<SMenuTextPlanItem> &vItems, CUIRect MainView, int Tab)
{
	Tab = std::clamp(Tab, 0, CREDITS_SETTINGS_TAB_NUM - 1);

	const CSettingsTextPlanValueRestore SettingsPageRestore(g_Config.m_UiSettingsPage);
	const CSettingsTextPlanValueRestore TabRestore(m_CreditsSettingsTab);
	const CSettingsTextPlanCollectionScope CollectionScope(m_MenuTextPlanCollecting, m_pMenuTextPlanCollection, m_MenuTextPlanPendingActive, m_MenuTextPlanPendingItem, vItems);

	g_Config.m_UiSettingsPage = SETTINGS_CONTRIBUTORS;
	m_CreditsSettingsTab = Tab;
	RunSettingsTextPlanMeasurement(Ui(), [&] { RenderSettings(MainView); });
}

void CMenus::BuildTClientSettingsMenuTextPlan(std::vector<SMenuTextPlanItem> &vItems, CUIRect MainView, int Tab)
{
	Tab = ResolveTClientSettingsTab(Tab);
	const CSettingsTextPlanValueRestore SettingsPageRestore(g_Config.m_UiSettingsPage);
	const CSettingsTextPlanValueRestore TabRestore(m_TClientSettingsTab);
	const CSettingsTextPlanCollectionScope CollectionScope(m_MenuTextPlanCollecting, m_pMenuTextPlanCollection, m_MenuTextPlanPendingActive, m_MenuTextPlanPendingItem, vItems);

	g_Config.m_UiSettingsPage = SETTINGS_TCLIENT;
	m_TClientSettingsTab = Tab;
	RunSettingsTextPlanMeasurement(Ui(), [&] { RenderSettings(MainView); });
}
