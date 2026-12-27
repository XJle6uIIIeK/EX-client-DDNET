#include <base/str.h>

#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/shared/ex_storage_layout.h>

#include <game/client/components/menus.h>
#include <game/client/components/section_loader.h>
#include <game/client/components/tclient/menus_tclient_internal.h>

#include <algorithm>

using namespace ex_tclient_cards;
using namespace ex_tclient_menu;

namespace
{
	static CSectionLoader s_VisualFontLoader;
	static CSectionLoader s_RightSectionLoader;

	uint64_t HashTClientSettingsConfig()
	{
		uint64_t Hash = 1469598103934665603ull;
#define MACRO_CONFIG_INT(Name, ScriptName, Def, Min, Max, Save, Desc) \
	if(str_startswith(#ScriptName, "ex_")) \
		Hash = HashValueFnv1a64(Hash, g_Config.m_##Name);
#define MACRO_CONFIG_COL(Name, ScriptName, Def, Save, Desc) \
	if(str_startswith(#ScriptName, "ex_")) \
		Hash = HashValueFnv1a64(Hash, g_Config.m_##Name);
#define MACRO_CONFIG_STR(Name, ScriptName, Len, Def, Save, Desc) \
	if(str_startswith(#ScriptName, "ex_")) \
		Hash = HashStringFnv1a64(Hash, g_Config.m_##Name);
#define SET_CONFIG_DOMAIN(ConfigDomain) ;
#include <engine/shared/config_includes.h>
#undef MACRO_CONFIG_INT
#undef MACRO_CONFIG_COL
#undef MACRO_CONFIG_STR
#undef SET_CONFIG_DOMAIN
		Hash = HashValueFnv1a64(Hash, g_Config.m_ExAutoMargin);
		Hash = HashValueFnv1a64(Hash, g_Config.m_ExJellyTee);
		Hash = HashValueFnv1a64(Hash, g_Config.m_ExJellyTeeDuration);
		Hash = HashValueFnv1a64(Hash, g_Config.m_ExJellyTeeOthers);
		Hash = HashValueFnv1a64(Hash, g_Config.m_ExJellyTeeStrength);
		return Hash;
	}

	SSettingsSectionCacheRuntimeKey MakeSettingsSectionRuntimeKey(CUIRect View, IGraphics *pGraphics, bool IncludeConfigHash = true)
	{
		SSettingsSectionCacheRuntimeKey RuntimeKey;
		RuntimeKey.m_ViewportWidth = SettingsRuntimeCacheDimensionKey(View.w);
		RuntimeKey.m_ViewportHeight = SettingsRuntimeCacheDimensionKey(View.h);
		RuntimeKey.m_ConfigHash = IncludeConfigHash ? HashTClientSettingsConfig() : 0;
		RuntimeKey.m_LanguageHash = str_quickhash(g_Config.m_ClLanguagefile);
		// 分类字体（中文/图标符号）与各分类可变字重改变文本外观，需一并计入字体缓存键。
		uint64_t FontHash = HashStringFnv1a64(1469598103934665603ull, g_Config.m_ExCustomFont);
		FontHash = HashStringFnv1a64(FontHash, g_Config.m_ExCustomFontCjk);
		FontHash = HashStringFnv1a64(FontHash, g_Config.m_ExCustomFontIcons);
		FontHash = HashValueFnv1a64(FontHash, (uint64_t)g_Config.m_ExCustomFontWeight);
		FontHash = HashValueFnv1a64(FontHash, (uint64_t)g_Config.m_ExCustomFontWeightCjk);
		RuntimeKey.m_FontHash = FontHash;
		RuntimeKey.m_BackendHash = str_quickhash(g_Config.m_GfxBackend);
		if(pGraphics)
		{
			RuntimeKey.m_UiScale = SettingsRuntimeCachePositiveRoundedKey(pGraphics->ScreenHiDPIScale() * std::clamp(g_Config.m_ExUiScale, 50, 200));
			RuntimeKey.m_WindowHash = HashValueFnv1a64(1469598103934665603ull, pGraphics->WindowWidth());
			RuntimeKey.m_WindowHash = HashValueFnv1a64(RuntimeKey.m_WindowHash, pGraphics->WindowHeight());
		}
		return RuntimeKey;
	}

	SSettingsRuntimeCacheKey ToSettingsRuntimeCacheKey(const SSettingsSectionCacheRuntimeKey &RuntimeKey)
	{
		SSettingsRuntimeCacheKey Key;
		Key.m_LanguageHash = RuntimeKey.m_LanguageHash;
		Key.m_FontGeneration = RuntimeKey.m_FontHash;
		Key.m_BackendGeneration = RuntimeKey.m_BackendHash;
		Key.m_WindowWidth = RuntimeKey.m_ViewportWidth;
		Key.m_WindowHeight = RuntimeKey.m_ViewportHeight;
		Key.m_UiScale = RuntimeKey.m_UiScale;
		Key.m_ConfigHash = RuntimeKey.m_ConfigHash;
		Key.m_WindowHash = RuntimeKey.m_WindowHash;
		return Key;
	}

	constexpr const char *SETTINGS_RUNTIME_CACHE_METADATA_FILE = ex_storage::SETTINGS_METADATA_FILE;
}

std::vector<SSettingsSection> CMenus::BuildTClientRightCacheSections()
{
	std::vector<SSettingsSection> vSections;
	vSections.push_back(BuildTClientHudCacheSection());
	return vSections;
}

void CMenus::InvalidateTClientSettingsRuntimeCacheSections(ESettingsCacheDirtyReason Reason)
{
	s_VisualFontLoader.InvalidateCache(Reason);
	s_RightSectionLoader.InvalidateCache(Reason);
}

void CMenus::LoadSettingsRuntimeCacheMetadata()
{
	SSessionUiCache SessionCache;
	CSectionLoader::LoadSessionCache(SessionCache, SETTINGS_RUNTIME_CACHE_METADATA_FILE, Storage());
	m_SettingsRuntimeMetadata = {};
	const CUIRect CacheView = Ui()->Screen() != nullptr ? TClientSettingsContentView(*Ui()->Screen()) : CUIRect{0.0f, 0.0f, 0.0f, 0.0f};
	const SSettingsRuntimeCacheKey CurrentRuntimeKey = ToSettingsRuntimeCacheKey(MakeSettingsSectionRuntimeKey(CacheView, Graphics()));
	const SSettingsRuntimeCacheKey PersistedRuntimeKey = ToSettingsRuntimeCacheKey(SessionCache.m_RuntimeKey);
	const bool RuntimeKeyMatches = SettingsRuntimeCacheKeyMatches(CurrentRuntimeKey, PersistedRuntimeKey);
	m_SettingsRuntimeMetadata.m_LastPage = SessionCache.m_LastSettingsPage;
	m_SettingsRuntimeMetadata.m_LastTClientTab = TClientTabFromSession(SessionCache.m_LastTClientTab);
	m_SettingsRuntimeMetadata.m_LastExTab = ExClientTabFromSession(SessionCache.m_LastExTab);
	m_SettingsRuntimeMetadata.m_LastScrollPage = SessionCache.m_Valid && RuntimeKeyMatches ? SETTINGS_TCLIENT : -1;
	m_SettingsRuntimeMetadata.m_LastScrollY = RuntimeKeyMatches ? SessionCache.m_LastScrollY : 0.0f;
	m_SettingsRuntimeMetadata.m_RuntimeKey = CurrentRuntimeKey;
	m_SettingsRuntimeMetadata.m_Valid = SessionCache.m_Valid && RuntimeKeyMatches;
	const bool LegacyExConfigs = SessionCache.m_LastSettingsPage == SETTINGS_EXCLIENT && SessionCache.m_LastExTab == LEGACY_EX_CONFIGS_TAB;
	if(LegacyExConfigs || SessionCache.m_LastSettingsPage == SETTINGS_CONFIGS)
	{
		m_SettingsRuntimeMetadata.m_LastPage = SETTINGS_CONTROLS;
		if(g_Config.m_UiSettingsPage == SETTINGS_CONTROLS || g_Config.m_UiSettingsPage == SETTINGS_CONFIGS ||
			(LegacyExConfigs && g_Config.m_UiSettingsPage == SETTINGS_EXCLIENT))
		{
			g_Config.m_UiSettingsPage = SETTINGS_CONTROLS;
			m_MenusSettingsControls.SetTab(CMenusSettingsControls::ETab::CONFIGS);
		}
	}
	if(SessionCache.m_LastTClientTab >= 0)
		m_TClientSettingsTab = m_SettingsRuntimeMetadata.m_LastTClientTab;
	if(SessionCache.m_LastExTab >= 0)
		m_ExClientSettingsTab = m_SettingsRuntimeMetadata.m_LastExTab;
}

void CMenus::SaveSettingsRuntimeCacheMetadata()
{
	if(m_SettingsRuntimeMetadata.m_LastPage < 0 && g_Config.m_UiSettingsPage >= 0)
		m_SettingsRuntimeMetadata.m_LastPage = g_Config.m_UiSettingsPage;
	if(m_SettingsRuntimeMetadata.m_LastPage >= 0)
		m_SettingsRuntimeMetadata.m_Valid = true;
	SSessionUiCache SessionCache;
	CUIRect CacheView = Ui()->Screen() != nullptr ? TClientSettingsContentView(*Ui()->Screen()) : CUIRect{0.0f, 0.0f, 0.0f, 0.0f};
	SessionCache.m_RuntimeKey = MakeSettingsSectionRuntimeKey(CacheView, Graphics());
	m_SettingsRuntimeMetadata.m_RuntimeKey = ToSettingsRuntimeCacheKey(SessionCache.m_RuntimeKey);
	SessionCache.m_LastSettingsPage = m_SettingsRuntimeMetadata.m_LastPage;
	if(SessionCache.m_LastSettingsPage == SETTINGS_CONTROLS && m_MenusSettingsControls.m_Tab == CMenusSettingsControls::ETab::CONFIGS)
		SessionCache.m_LastSettingsPage = SETTINGS_CONFIGS;
	SessionCache.m_LastTClientTab = TClientTabToSession(m_TClientSettingsTab);
	SessionCache.m_LastExTab = ExClientTabToSession(m_ExClientSettingsTab);
	SessionCache.m_LastScrollY = m_SettingsRuntimeMetadata.m_LastScrollPage == SETTINGS_TCLIENT ? m_SettingsRuntimeMetadata.m_LastScrollY : 0.0f;
	SessionCache.m_Valid = m_SettingsRuntimeMetadata.m_Valid;
	CSectionLoader::SaveSessionCache(SessionCache, SETTINGS_RUNTIME_CACHE_METADATA_FILE, Storage());
}
