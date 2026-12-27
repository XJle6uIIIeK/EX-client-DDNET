#include <game/client/components/qmclient/bind_index.h>
#include <game/client/QmUi/SettingsBindCache.h>
#include <game/client/QmUi/UiTokens.h>
#include "QmCardCatalogInternal.h"
#include "QmSteamProbeState.h"
#include <engine/shared/ex_peers.h>

#include <engine/engine.h>
#include <engine/shared/config.h>
#include <engine/steam.h>
#include <engine/textrender.h>

#include <game/client/QmUi/SettingsContentLayout.h>
#include <game/client/QmUi/SettingsLabelMetadata.h>
#include <game/client/QmUi/SettingsPageLayout.h>
#include <game/client/QmUi/SettingsRowReveal.h>
#include <game/client/QmUi/UiButtons.h>
#include <game/client/QmUi/UiForms.h>
#include <game/client/components/menus.h>
#include <game/client/components/tooltips.h>
#include <game/client/gameclient.h>
#include <game/localization.h>

#include <SDL3/SDL.h>
#include <algorithm>
#include <string>
#include <vector>
#include <memory>

// Windows 探测结果经常是 d:\... 这种小写盘符，直接回填会和用户手写的 D:\ 看起来像两条路径。
void NormalizeSteamDriveLetter(char *pPath) noexcept
{
	if(pPath == nullptr || pPath[0] == '\0' || pPath[1] != ':')
		return;
	if(pPath[0] >= 'a' && pPath[0] <= 'z')
		pPath[0] = (char)(pPath[0] - 'a' + 'A');
}
void CMenus::RenderQmSteamSettings(CSettingsContentLayoutFlow &Flow, const SSettingsContentMetrics &Metrics)
{
	const bool ReadOnly = !Flow.Input() || Ui()->RenderOnly();
	DoSettingsSectionHeading(Ui(), Flow, "qm-steam-heading", "Steam", Metrics);
	CUIRect Row;
	if(Flow.Control("qm-steam-auto-launch", Metrics.m_LineHeight, Row, ui_token::settings::RowGap(Metrics.m_LineSpacing)))
		RenderQmFunctionCheckbox(&g_Config.m_QmSteamAutoLaunch, "qm-steam-auto-launch", Localize("Launch Steam automatically when starting externally"), &g_Config.m_QmSteamAutoLaunch, &Row, ReadOnly);
}

void qm_card_catalog::QmCardRenderHook::RenderExPeerSettings(CMenus *pMenus, CUIRect &Content, bool Voice, bool ReadOnly)
{
	pMenus->RenderExPeerSettings(Content, Voice, ReadOnly);
}

void CMenus::RenderExPeerSettings(CUIRect &Content, bool Voice, bool ReadOnly)
{
	CSettingsContentLayoutFlow Flow(Content);
	const auto Metrics = CurrentSettingsContentMetrics();
	CUIRect Row, Label, Control;
	const auto Next = [&](const char *pText) {
		return Flow.Control(pText, Metrics.m_LineHeight, Row, ui_token::settings::RowGap(Metrics.m_LineSpacing));
	};
	const auto Check = [&](const char *pText, int &Value) {
		if(Next(pText))
			RenderQmFunctionCheckbox(&Value, pText, Localize(pText), &Value, &Row, ReadOnly);
	};
	const auto Field = [&](const char *pText) {
		if(!Next(pText))
			return false;
		SplitSettingsControlRow(Row, Metrics, &Label, &Control);
		DoSettingsMenuLabel(SETTINGS_QMCLIENT, QMCLIENT_SETTINGS_TAB_GAMEPLAY, QMCLIENT_SETTINGS_TAB_GAMEPLAY, pText, &Label, Localize(pText), Metrics.m_BodySize, TEXTALIGN_ML, {}, (int)Label.w);
		return true;
	};
	const auto Slider = [&](const char *pText, int &Value, int Min, int Max, const char *pUnit) {
		if(Field(pText))
			RenderQmSettingsSliderWithValueInput(&Value, Control, &Value, Min, Max, pUnit, ReadOnly);
	};
	if(!Voice)
	{
		Check(Localizable("Enable synchronization"), ExPeers::Enabled);
		if(const auto Scope = SettingsDependentRows::Reveal("ex-sync-options", this, Flow, ExPeers::Enabled))
		{
			Check(Localizable("Gun packs"), g_Config.m_ExSyncGuns);
			Check(Localizable("Emoticons"), g_Config.m_ExSyncEmotes);
		}
		return;
	}

	Check(Localizable("Enable voice chat"), ExPeers::VoiceEnabled);
	if(const auto Scope = SettingsDependentRows::Reveal("ex-voice-options", this, Flow, ExPeers::VoiceEnabled))
	{
		if(Next("voice-status"))
		{
			const char *pStatus = !g_Config.m_SndEnable ? Localize("Enable game sound") :
				!ExPeers::Transport.m_pNetwork ? Localize("Steam unavailable") :
				!ExPeers::Transport.m_Lobby ? Localize("Voice room disconnected") :
				ExPeers::VoiceOutputError ? Localize("Voice playback unavailable") :
				ExPeers::MicRetry ? Localize("Microphone unavailable, retrying") :
				g_Config.m_ExVoiceMic && !QmLookupCommandBind(GameClient()->m_Binds, "+ex_talk").m_Key ? Localize("Bind a push-to-talk key") :
				!ExPeers::VoiceReady ? Localize("No voice peers in range") :
				ExPeers::LastVoiceReceived && time_get() - ExPeers::LastVoiceReceived < 3 * time_freq() ? Localize("Voice received") :
				ExPeers::LastVoiceSent && time_get() - ExPeers::LastVoiceSent < 3 * time_freq() ? Localize("Voice sent") : Localize("Voice connected");
			Ui()->DoLabel(&Row, pStatus, Metrics.m_BodySize, TEXTALIGN_ML);
		}
		Check(Localizable("Enable microphone"), g_Config.m_ExVoiceMic);
		if(const auto Mic = SettingsDependentRows::Reveal("ex-mic-options", this, Flow, g_Config.m_ExVoiceMic))
		{
			if(Field(Localizable("Microphone")))
			{
				static CUi::SDropDownState s_DeviceDropdown;
				static CScrollRegion s_DeviceScroll;
				s_DeviceDropdown.m_SelectionPopupContext.m_pScrollRegion = &s_DeviceScroll;
				static std::vector<std::string> s_vNames;
				static int64_t s_NextRefresh = 0;
				if(time_get() >= s_NextRefresh && !Ui()->IsPopupOpen())
				{
					s_NextRefresh = time_get() + time_freq() * 2;
					s_vNames.clear();
					int Count = 0;
					auto *pDevices = SDL_GetAudioRecordingDevices(&Count);
					for(int i = 0; pDevices && i < Count; ++i)
						if(const char *pName = SDL_GetAudioDeviceName(pDevices[i]))
							s_vNames.emplace_back(pName);
					SDL_free(pDevices);
				}
				std::vector<const char *> vpChoices{Localize("System default")};
				int Current = 0;
				for(const auto &Name : s_vNames)
				{
					if(Name == ExPeers::aVoiceDevice)
						Current = static_cast<int>(vpChoices.size());
					vpChoices.push_back(Name.c_str());
				}
				if(!Current && ExPeers::aVoiceDevice[0])
				{
					Current = static_cast<int>(vpChoices.size());
					vpChoices.push_back(Localize("Device unavailable"));
				}
				const int Selected = DoSettingsDropDown(&Control, Current, vpChoices.data(), static_cast<int>(vpChoices.size()), s_DeviceDropdown, {}, ExPeers::aVoiceDevice, nullptr, &Row);
				if(Flow.Input() && !ReadOnly && !Ui()->RenderOnly() && Selected != Current && Selected >= 0 && Selected <= static_cast<int>(s_vNames.size()))
					str_copy(ExPeers::aVoiceDevice, Selected ? vpChoices[Selected] : "");
			}
			if(Field(Localizable("Push to talk")))
			{
				static CButtonContainer s_Record, s_Clear;
				const CBindSlot Bind = QmLookupCommandBind(GameClient()->m_Binds, "+ex_talk");
				const auto Result = GameClient()->m_KeyBinder.DoKeyReader(&s_Record, &s_Clear, &Control, Bind, false);
				if(Flow.Input() && !ReadOnly && !Ui()->RenderOnly() && !(Result.m_Bind == Bind))
					GameClient()->m_Binds.Rebind(Bind, Result.m_Bind, "+ex_talk");
			}
			Slider(Localizable("Microphone gain"), g_Config.m_ExVoiceGain, 0, 200, "%");
			Slider(Localizable("Noise gate"), g_Config.m_ExVoiceGate, 0, 100, "%");
			Slider(Localizable("Voice bitrate"), g_Config.m_ExVoiceBitrate, 8, 96, "kbps");
		}
		Check(Localizable("Mute incoming voice"), g_Config.m_ExVoiceMute);
		if(!g_Config.m_ExVoiceMute)
			Slider(Localizable("Voice volume"), g_Config.m_ExVoiceVolume, 0, 200, "%");
		Check(Localizable("Friends only"), g_Config.m_ExVoiceFriends);
		Check(Localizable("Proximity voice"), g_Config.m_ExVoiceNearby);
		if(const auto Nearby = SettingsDependentRows::Reveal("ex-voice-range", this, Flow, g_Config.m_ExVoiceNearby))
			Slider(Localizable("Voice range"), g_Config.m_ExVoiceRange, 1, 200, Localize("tiles"));
	}
}
