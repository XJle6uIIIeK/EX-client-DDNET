#include <engine/shared/ex_peers.h>
#include <game/client/components/ex_run_alerts.h>
#ifndef GAME_CLIENT_EXUI_CARDS_EXCARDMEASUREREVISION_H
#define GAME_CLIENT_EXUI_CARDS_EXCARDMEASUREREVISION_H

#include "ExCardCatalog.h"

#include <engine/shared/config.h>

#include <game/client/components/exclient/console_appearance.h>

#include <algorithm>

namespace ex_card_catalog
{
	// 分类页、搜索页和卡片定义共用一份高度依赖，避免页面缓存挡住目录中的重测版本。
	inline uint64_t MeasureModuleCardRevision(const ex_module::EExModuleId Id, const SExFunctionCardLayoutState &Layout = {})
	{
		using ex_module::EExModuleId;
		const bool DummyMiniViewExpanded = g_Config.m_ExDummyMiniView != 0;
		switch(Id)
		{
		case EExModuleId::GoresActor:
			return g_Config.m_ExFreezeChatEnabled && g_Config.m_ExFreezeChatEmoticon ? 1u : 0u;
		case EExModuleId::Gores:
			return (g_Config.m_ExGores || g_Config.m_ExGoresAutoEnable) ? 1u : 0u;
		case EExModuleId::AxiomGores:
			return g_Config.m_ExAxiomAutoLogin ? 1u : 0u;
		case EExModuleId::Emoticons:
			return (g_Config.m_ExShowOtherSuperEmotes ? 1u : 0u) |
			       (g_Config.m_ExShowOtherLaunchEmotes ? 2u : 0u);
		case EExModuleId::FriendNotify:
			return (g_Config.m_ExFriendOnlineAutoRefresh ? 1u : 0u) |
			       (g_Config.m_ExFriendEnterBroadcast ? 2u : 0u) |
			       (g_Config.m_ExFriendEnterAutoGreet ? 4u : 0u);
		case EExModuleId::BlockWords: return Layout.m_BlockWordsRevision * 2u + (g_Config.m_ExBlockWordsAction == 0 ? 0u : 1u);
		case EExModuleId::Translate:
		{
			uint64_t Revision = 0;
			if(str_comp_nocase(g_Config.m_ExTranslateBackend, "ftapi") == 0)
				Revision = 1u;
			else if(str_comp_nocase(g_Config.m_ExTranslateBackend, "tencentcloud") == 0)
				Revision = 2u;
			else if(str_comp_nocase(g_Config.m_ExTranslateBackend, "libretranslate") == 0)
				Revision = 3u;
			else if(str_comp_nocase(g_Config.m_ExTranslateBackend, "llm") == 0)
				Revision = 4u;
			// mymemory 与 deepl 各有专属说明行/密钥行，切换后端即改变内容高度；
			// 版本必须两两不同，否则 Deck 的测量缓存不失效，卡片高度不随服务切换更新。
			else if(str_comp_nocase(g_Config.m_ExTranslateBackend, "mymemory") == 0)
				Revision = 5u;
			else if(str_comp_nocase(g_Config.m_ExTranslateBackend, "deepl") == 0)
				Revision = 6u;
			else if(str_comp_nocase(g_Config.m_ExTranslateBackend, "baidu") == 0)
				Revision = 7u;
			// 高级选项会增删多行控件，provider 还会影响端点和提示文案的可见性。
			Revision |= static_cast<uint64_t>(g_Config.m_ExTranslateShowAdvanced != 0) << 8;
			Revision |= static_cast<uint64_t>(std::clamp(g_Config.m_ExTranslateLlmProvider, 0, 15)) << 9;
			Revision |= static_cast<uint64_t>(g_Config.m_ExTranslateLlmEnableThinking != 0) << 13;
			return Revision;
		}
		case EExModuleId::QiaFen:
			return (Layout.m_KeywordRulesRevision << 2) | (g_Config.m_ExAutoReplyMuted ? 1u : 0u) | (g_Config.m_ExAutoReplyMinimized ? 2u : 0u);
		case EExModuleId::PieMenu: return (g_Config.m_ExPieMenuEnabled ? 1u : 0u) | (Layout.m_CrossServerFollowActive ? 2u : 0u);
		case EExModuleId::Synchronization: return ExPeers::Enabled;
		case EExModuleId::VoiceChat: return ExPeers::VoiceEnabled | (g_Config.m_ExVoiceMic << 1) | (g_Config.m_ExVoiceNearby << 2) | (g_Config.m_ExVoiceMute << 3);
		case EExModuleId::HJAssist: return (g_Config.m_ExAutoTeamLock ? 1u : 0u) | (g_Config.m_ExPausedSpectatorFade ? 2u : 0u) | (g_Config.m_ExDummyDistanceLink ? 4u : 0u);
		case EExModuleId::ChatBubble: return (g_Config.m_ExChatBubble ? 1u : 0u) | (g_Config.m_ExChatBubbleCustomColors ? 2u : 0u);
		case EExModuleId::CameraView:
			return (g_Config.m_ExCameraDrift ? 1u : 0u) |
			       (g_Config.m_ExDynamicFov ? 2u : 0u) |
			       (g_Config.m_ExAspectPreset == 6 ? 4u : 0u);
		case EExModuleId::SpectatorMode: return g_Config.m_ExCinematicCamera ? 1u : 0u;
		case EExModuleId::WeaponAnimation:
			return (g_Config.m_ExWeaponSwitchAnim ? 1u : 0u) |
			       (g_Config.m_ExWeaponReloadAnim ? 2u : 0u);
		case EExModuleId::DummyMiniView: return DummyMiniViewExpanded ? 1u : 0u;
		case EExModuleId::Coords: return g_Config.m_ExSpeedupReverseHint ? 1u : 0u;
		case EExModuleId::Ime: return (g_Config.m_ExNewIme != 0 ? 1u : 0u) | (g_Config.m_ExImeAutoManage != 0 ? 2u : 0u);
		case EExModuleId::PlayerStats: return (g_Config.m_ExPlayerStatsMapProgress ? 1u : 0u) | (static_cast<uint64_t>(g_Config.m_ExPlayerStatsMapProgressStyle) << 1);
		case EExModuleId::InputOverlay: return g_Config.m_ExInputOverlay ? (g_Config.m_ExInputOverlayBongo ? 2u : 1u) : 0u;
		case EExModuleId::Console: return static_cast<uint64_t>(g_Config.m_ExConsoleFontSize) | (static_cast<uint64_t>(ExConsoleAppearance::IsCustomScheme(g_Config.m_ExConsoleColorScheme)) << 8);
		case EExModuleId::HudNotifications:
		{
			uint64_t Revision = g_Config.m_ExHudNotificationsShowAdvanced ? 1u : 0u;
			if(g_Config.m_ExHudNotificationsShowAdvanced && g_Config.m_ExHudNotificationsUseCategoryFilters)
				Revision |= 2u;
			return Revision;
		}
		case EExModuleId::DynamicIsland:
			return (g_Config.m_ExNotifyWhenLast ? 2u : 0u) | (g_Config.m_ExHudIslandQq ? 4u : 0u) |
			       (ExRunAlerts::SmartSave ? 8u : 0u) | (ExRunAlerts::FreezeNotify ? 16u : 0u);
		case EExModuleId::Timers: return (g_Config.m_ExHookCountdown ? 1u : 0u) | (g_Config.m_ExSwitchCountdown ? 2u : 0u);
		case EExModuleId::Lyrics:
			// 自动切换也会改变来源附加行及 LX Music 设置按钮的高度。
			return (Layout.m_LyricsSourceRevision << 2) | (g_Config.m_ExBrowserLyrics ? 2u : 0u) | (g_Config.m_ExLyricsEnable ? 1u : 0u);
		case EExModuleId::SkinAppearance:
			return (g_Config.m_ExColorFreeze ? 1u : 0u) |
			       (g_Config.m_ExWhiteFeet ? 2u : 0u) |
			       (g_Config.m_ExCycleTeeHue ? 4u : 0u) |
			       ((g_Config.m_ExSkinOutlineLocal || g_Config.m_ExSkinOutlineOthers) ? 8u : 0u) |
			       (g_Config.m_ExTinyTees ? 16u : 0u) |
			       (g_Config.m_ExJellyTee ? 32u : 0u) |
			       (g_Config.m_ClShowNinja ? 64u : 0u) |
			       (g_Config.m_ClShowFreezeBars ? 128u : 0u) |
			       (g_Config.m_ClFreezeStars ? 256u : 0u);
		case EExModuleId::SkinTransition:
			return g_Config.m_ExSkinChangeTransition ? 1u : 0u;
		default: return 0u;
		}
	}

	inline uint64_t MeasureModuleCardsRevision(const SExFunctionCardLayoutState &Layout = {})
	{
		uint64_t Revision = 0;
		for(int Index = 0; Index < static_cast<int>(ex_module::ExModuleCount); ++Index)
			Revision = Revision * 1099511628211ULL ^ MeasureModuleCardRevision(static_cast<ex_module::EExModuleId>(Index), Layout);
		return Revision;
	}
} // namespace ex_card_catalog

#endif // GAME_CLIENT_EXUI_CARDS_EXCARDMEASUREREVISION_H
