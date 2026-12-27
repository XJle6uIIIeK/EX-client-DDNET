#include "ExCardCatalogInternal.h"

#include <base/lock.h>
#include <base/log.h>
#include <base/math.h>
#include <base/perf_timer.h>
#include <base/str.h>
#include <base/system.h>

#include <engine/client.h>
#include <engine/engine.h>
#include <engine/graphics.h>
#include <engine/keys.h>
#include <engine/serverbrowser.h>
#include <engine/shared/config.h>
#include <engine/shared/jobs.h>
#include <engine/shared/localization.h>
#include <engine/storage.h>
#include <engine/textrender.h>

#include <game/client/ExUi/SettingsBindCache.h>
#include <game/client/ExUi/SettingsContentLayout.h>
#include <game/client/ExUi/SettingsPageLayout.h>
#include <game/client/ExUi/SettingsRowReveal.h>
#include <game/client/ExUi/UiButtons.h>
#include <game/client/ExUi/UiForms.h>
#include <game/client/ExUi/UiSurface.h>
#include <game/client/ExUi/UiTokens.h>
#include <game/client/components/binds.h>
#include <game/client/components/menus.h>
#include <game/client/components/exclient/bind_index.h>
#include <game/client/components/exclient/perf_logging.h>
#include <game/client/components/exclient/ex_music_hook_registry.h>
#include <game/client/components/exclient/exclient_utils.h>
#include <game/client/components/exclient/translate/translate_backend.h>
#include <game/client/components/exclient/translate/translate_ui_common.h>
#include <game/client/gameclient.h>
#include <game/client/ex_icon.h>
#include <game/client/ui_listbox.h>
#include <game/localization.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <vector>

using namespace FontIcons;

void CMenus::RenderExFunctionGoresActorContent(CUIRect &Content, float LineHeight, float LineSpacing, bool PrewarmOnly)
{
	CSettingsContentLayoutFlow Flow(Content);
	CUIRect Row;
	// 旧配置中总开关和表情开关可能只有一个开启，不能替只发文字的玩家打开表情。
	const bool Enabled = g_Config.m_ExFreezeChatEnabled && g_Config.m_ExFreezeChatEmoticon;
	if(Flow.Control("gores-actor-emoticon", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)) &&
		DoSettingsButton_CheckBox(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_GAMEPLAY, EXCLIENT_SETTINGS_TAB_GAMEPLAY,
			&g_Config.m_ExFreezeChatEnabled, "exclient-gores-actor-emoticon", Localize("Send emoticon in water"),
			Enabled, &Row, {}, !PrewarmOnly && !Ui()->RenderOnly()))
	{
		g_Config.m_ExFreezeChatEnabled = !Enabled;
		g_Config.m_ExFreezeChatEmoticon = 1;
	}
	if(const auto EmoticonRows = SettingsDependentRows::Reveal("gores-actor-emoticon", this, Flow, g_Config.m_ExFreezeChatEnabled && g_Config.m_ExFreezeChatEmoticon))
	{
		if(Flow.Control("gores-actor-emoticon-id", LineHeight, Row, ui_token::settings::SubRowGap(LineSpacing)))
			DoSettingsScrollbarOption(SETTINGS_EXCLIENT, m_ExClientSettingsTab, m_ExClientSettingsTab, "exclient-gores-actor-emoticon-id", &g_Config.m_ExFreezeChatEmoticonId, &g_Config.m_ExFreezeChatEmoticonId, &Row, Localize("Emoticon ID"), 0, 15);
	}
}

void CMenus::RenderExFunctionGoresContent(CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	CSettingsContentLayoutFlow Flow(Content);
	static CButtonContainer s_ReaderButtonGoresToggle, s_ClearButtonGoresToggle;
	CUIRect Row, BindLabel, BindKey;
	// 行距由每行自己声明（声明阶段记到上一行末尾），行后不再补 Space，卡底不会多留一档。
	auto RenderCheckbox = [this, &Flow, &Row, LineHeight, LineSpacing, PrewarmOnly](const void *pId, const char *pTextId, const char *pText, int *pValue) {
		if(Flow.Control(pTextId, LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
			RenderExFunctionCheckbox(pId, pTextId, Localize(pText), pValue, &Row, PrewarmOnly);
	};
	RenderCheckbox(&g_Config.m_ExGores, "exclient-gores-enable", "Enable Gores mode", &g_Config.m_ExGores);
	RenderCheckbox(&g_Config.m_ExGoresAutoEnable, "exclient-gores-auto-enable", "Auto enable in Gores mode", &g_Config.m_ExGoresAutoEnable);
	if(const auto GoresOptionsRows = SettingsDependentRows::Reveal("gores-options", this, Flow, g_Config.m_ExGores || g_Config.m_ExGoresAutoEnable))
	{
		DoSettingsToggleGroup(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_GAMEPLAY, EXCLIENT_SETTINGS_TAB_GAMEPLAY, Content,
			{
				{&g_Config.m_ExGoresAutoWeaponSwitch, "exclient-gores-auto-weapon-switch", Localize("Auto weapon switch")},
				{&g_Config.m_ExGoresFastInput, "exclient-gores-fast-input", Localize("Auto-toggle fast input")},
				{&g_Config.m_ExGoresFastInputOthers, "exclient-gores-fast-input-others", Localize("Auto-toggle fast input others")},
				{&g_Config.m_ExGoresDisableIfWeapons, "exclient-gores-disable-if-weapons", Localize("Disable after picking up other weapons")},
				{&g_Config.m_ExGoresDisableDummyHammer, "exclient-gores-disable-dummy-hammer", Localize("Temporarily disable dummy hammering")},
				{&g_Config.m_ExGoresHideGuides, "exclient-gores-hide-guides", Localize("Hide guide lines")},
				{&g_Config.m_ExGoresSuppressSwitchAnim, "exclient-gores-suppress-switch-anim", Localize("Skip switch animation when hammering")},
			},
			CurrentSettingsContentMetrics(), !PrewarmOnly);
	}

	if(!Flow.Control("exclient-gores-mode-key", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		return;
	SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &BindLabel, &BindKey);
	DoSettingsMenuLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_GAMEPLAY, EXCLIENT_SETTINGS_TAB_GAMEPLAY, "exclient-gores-mode-key", &BindLabel, Localize("Gores mode key"), BodySize, TEXTALIGN_ML, {}, (int)BindLabel.w);
	// 直接读绑定表，键位行与主世界控制页看到的是同一份数据。
	const CBindSlot GoresBind = ExLookupCommandBind(GameClient()->m_Binds, "toggle ex_gores 0 1");
	const auto Result = GameClient()->m_KeyBinder.DoKeyReader(&s_ReaderButtonGoresToggle, &s_ClearButtonGoresToggle, &BindKey, GoresBind, false);
	if(!Flow.Input() || PrewarmOnly || Ui()->RenderOnly() || Result.m_Bind == GoresBind)
		return;
	GameClient()->m_Binds.Rebind(GoresBind, Result.m_Bind, "toggle ex_gores 0 1");
	(void)PrewarmOnly;
}

void CMenus::RenderExFunctionAxiomGoresContent(CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	CSettingsContentLayoutFlow Flow(Content);
	CUIRect Row;
	auto RenderCheckbox = [this, &Flow, &Row, LineHeight, LineSpacing, PrewarmOnly](const void *pId, const char *pTextId, const char *pText, int *pValue) {
		if(Flow.Control(pTextId, LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
			RenderExFunctionCheckbox(pId, pTextId, Localize(pText), pValue, &Row, PrewarmOnly);
	};
	RenderCheckbox(&g_Config.m_ExAxiomQuadPrediction, "exclient-axiom-gores-quad-prediction", "Moving block and freeze prediction (experimental)", &g_Config.m_ExAxiomQuadPrediction);
	RenderCheckbox(&g_Config.m_ExPredictMovingTiles, "ex-foxnet-moving-prediction", "Predict moving tiles", &g_Config.m_ExPredictMovingTiles);
	if(Flow.Control("exclient-axiom-gores-moving-tiles-entities", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
	{
		CUIRect Label, Choice;
		SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &Label, &Choice, ESettingsControlWidth::LONG_CHOICE);
		DoSettingsMenuLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_GAMEPLAY, EXCLIENT_SETTINGS_TAB_GAMEPLAY, "exclient-axiom-gores-moving-tiles-entities", &Label, Localize("Entity overlay"), BodySize, TEXTALIGN_ML, {}, (int)Label.w);
		static CButtonContainer s_aModes[4];
		const char *apModes[] = {Localize("Off"), Localize("Map"), Localize("Assets"), Localize("Combined")};
		const int Selected = DoSegmentedChoice(s_aModes, apModes, 4, g_Config.m_ExMovingTilesEntities, Choice, ui_token::radius::BASE, nullptr, BodySize, &g_Config.m_ExMovingTilesEntities);
		if(Selected >= 0 && Flow.Input() && !PrewarmOnly && !Ui()->RenderOnly())
			g_Config.m_ExMovingTilesEntities = Selected;
	}
}

void CMenus::RenderExFunctionSoloSplitContent(CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	CSettingsContentLayoutFlow Flow(Content);
	static CButtonContainer s_ReaderButtonSoloSplit, s_ClearButtonSoloSplit;
	static CButtonContainer s_ReaderButtonSoloSplitEnter, s_ClearButtonSoloSplitEnter;
	static CButtonContainer s_ReaderButtonSoloSplitLeave, s_ClearButtonSoloSplitLeave;
	static const void *s_RestoreTeamInputId = &s_RestoreTeamInputId;
	CUIRect Row, BindLabel, BindKey, LabelColumn, ControlColumn;
	auto RenderCheckbox = [&](const void *pId, const char *pTextId, const char *pText, int *pValue) {
		if(Flow.Control(pTextId, LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
			RenderExFunctionCheckbox(pId, pTextId, Localize(pText), pValue, &Row, PrewarmOnly);
	};
	RenderCheckbox(&g_Config.m_ExSoloSplitLinkDummy, "exclient-solo-split-link-dummy", "Auto-connect dummy", &g_Config.m_ExSoloSplitLinkDummy);
	RenderCheckbox(&g_Config.m_ExSoloSplitAutoTeamLock, "exclient-solo-split-auto-team-lock", "Lock team", &g_Config.m_ExSoloSplitAutoTeamLock);
	if(Flow.Control("exclient-solo-split-restore-team", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
	{
		SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
		DoSettingsMenuLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_GAMEPLAY, EXCLIENT_SETTINGS_TAB_GAMEPLAY, "exclient-solo-split-restore-team", &LabelColumn, Localize("Team when leaving solo split"), BodySize, TEXTALIGN_ML, {}, (int)LabelColumn.w);
		GameClient()->m_Tooltips.DoSettingsToolTipForConfig(s_RestoreTeamInputId, &Row, &g_Config.m_ExSoloSplitRestoreTeam, &LabelColumn);
		RenderExSettingsSliderWithValueInput(s_RestoreTeamInputId, ControlColumn, &g_Config.m_ExSoloSplitRestoreTeam, 0, 63, "", PrewarmOnly);
	}

	if(Flow.Control("exclient-solo-split-key-mode", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
	{
		SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn, ESettingsControlWidth::LONG_CHOICE);
		DoSettingsMenuLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_GAMEPLAY, EXCLIENT_SETTINGS_TAB_GAMEPLAY, "exclient-solo-split-key-mode", &LabelColumn, Localize("Solo split key"), BodySize, TEXTALIGN_ML, {}, (int)LabelColumn.w);
		static CButtonContainer s_aKeyModeButtons[2];
		const char *apModes[] = {Localize("One-key toggle"), Localize("Separate enter and leave keys")};
		const int Selected = DoSegmentedChoice(s_aKeyModeButtons, apModes, 2, g_Config.m_ExSoloSplitKeyMode, ControlColumn, ui_token::radius::BASE, nullptr, BodySize, &g_Config.m_ExSoloSplitKeyMode);
		if(Selected >= 0 && Flow.Input() && !PrewarmOnly && !Ui()->RenderOnly())
			g_Config.m_ExSoloSplitKeyMode = Selected;
	}
	auto RenderBind = [&](const char *pCommand, const char *pTextId, const char *pText, CButtonContainer &Reader, CButtonContainer &Clear) {
		if(!Flow.Control(pTextId, LineHeight, Row, ui_token::settings::SubRowGap(LineSpacing)))
			return;
		SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &BindLabel, &BindKey);
		DoSettingsMenuLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_GAMEPLAY, EXCLIENT_SETTINGS_TAB_GAMEPLAY, pTextId, &BindLabel, pText, BodySize, TEXTALIGN_ML, {}, (int)BindLabel.w);
		const CBindSlot Bind = ExLookupCommandBind(GameClient()->m_Binds, pCommand);
		const auto Result = GameClient()->m_KeyBinder.DoKeyReader(&Reader, &Clear, &BindKey, Bind, false);
		if(Flow.Input() && !PrewarmOnly && !Ui()->RenderOnly() && Result.m_Bind != Bind)
			GameClient()->m_Binds.Rebind(Bind, Result.m_Bind, pCommand);
	};
	const bool SeparateKeys = g_Config.m_ExSoloSplitKeyMode != 0;
	if(const auto ToggleRows = SettingsDependentRows::Reveal("solo-split-toggle-key", this, Flow, !SeparateKeys))
		RenderBind("ex_solo_split", "exclient-solo-split-key", Localize("Solo split toggle key"), s_ReaderButtonSoloSplit, s_ClearButtonSoloSplit);
	if(const auto SeparateRows = SettingsDependentRows::Reveal("solo-split-separate-keys", this, Flow, SeparateKeys))
	{
		RenderBind("ex_solo_split_enter", "exclient-solo-split-enter-key", Localize("Solo split enter key"), s_ReaderButtonSoloSplitEnter, s_ClearButtonSoloSplitEnter);
		RenderBind("ex_solo_split_leave", "exclient-solo-split-leave-key", Localize("Solo split leave key"), s_ReaderButtonSoloSplitLeave, s_ClearButtonSoloSplitLeave);
	}
}

void CMenus::RenderExFunctionFriendNotifyContent(CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	CSettingsContentLayoutFlow Flow(Content);
	IUiContext TextInputCtx = SettingsUiContext("settings_exclient_friend_enter_text_inputs", BodySize / ui_token::font::BODY);
	CUIRect Row, LabelColumn, ControlColumn;
	// 行距由行自己声明，行后不再补 Space：组和普通行共用同一条规则。
	auto RenderCheckbox = [&](const void *pId, const char *pTextId, const char *pText, int *pValue) {
		if(Flow.Control(pTextId, LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		{
			RenderExFunctionCheckbox(pId, pTextId, Localize(pText), pValue, &Row, PrewarmOnly);
		}
	};
	auto RenderValue = [&](const char *pTextId, const char *pText, const void *pInputId, int *pValue, int MinValue, int MaxValue, const char *pSuffix = "") {
		if(Flow.Control(pTextId, LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		{
			SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
			DoSettingsMenuLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_GAMEPLAY, EXCLIENT_SETTINGS_TAB_GAMEPLAY, pTextId, &LabelColumn, Localize(pText), BodySize, TEXTALIGN_ML, {}, (int)LabelColumn.w);
			GameClient()->m_Tooltips.DoSettingsToolTipForConfig(pInputId, &Row, pValue, &LabelColumn);
			RenderExSettingsSliderWithValueInput(pInputId, ControlColumn, pValue, MinValue, MaxValue, pSuffix, PrewarmOnly);
		}
	};
	auto RenderText = [&](const char *pTextId, const char *pText, CLineInput *pInput, const char *pPlaceholder) {
		if(Flow.Control(pTextId, LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		{
			SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
			DoSettingsMenuLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_GAMEPLAY, EXCLIENT_SETTINGS_TAB_GAMEPLAY, pTextId, &LabelColumn, Localize(pText), BodySize, TEXTALIGN_ML, {}, (int)LabelColumn.w);
			pInput->SetEmptyText(Localize(pPlaceholder));
			ui_widget::InputField(TextInputCtx, pInput, ControlColumn, Localize(pPlaceholder), BodySize, nullptr, true);
		}
	};

	static int s_ExFriendAutoFollowDelayInputId;
	static int s_ExFriendOnlineRefreshSecondsInputId;
	RenderCheckbox(&g_Config.m_ExFriendLastSeen, "Show friends' last seen dates (DDStats)", Localizable("Show friends' last seen dates (DDStats)"), &g_Config.m_ExFriendLastSeen);
	RenderCheckbox(&g_Config.m_ExFriendOnlineNotify, "Notify when friends come online", Localizable("Notify when friends come online"), &g_Config.m_ExFriendOnlineNotify);
	RenderCheckbox(&g_Config.m_ExFriendOnlineAutoRefresh, "Auto refresh server list", Localizable("Auto refresh server list"), &g_Config.m_ExFriendOnlineAutoRefresh);
	if(const auto RefreshIntervalRows = SettingsDependentRows::Reveal("refresh-interval", this, Flow, g_Config.m_ExFriendOnlineAutoRefresh))
		RenderValue("exclient-friend-notifications-refresh-interval", "Refresh interval", &s_ExFriendOnlineRefreshSecondsInputId, &g_Config.m_ExFriendOnlineRefreshSeconds, 5, 300, "s");
	RenderCheckbox(&g_Config.m_ExFriendEnterAutoGreet, "Auto greet friends entering map", Localizable("Auto greet friends entering map"), &g_Config.m_ExFriendEnterAutoGreet);
	if(const auto FriendGreetingRows = SettingsDependentRows::Reveal("friend-greeting", this, Flow, g_Config.m_ExFriendEnterAutoGreet))
	{
		static CLineInput s_FriendEnterGreetText(g_Config.m_ExFriendEnterGreetText, sizeof(g_Config.m_ExFriendEnterGreetText));
		RenderText("exclient-friend-notifications-greeting-text", "Greeting text", &s_FriendEnterGreetText, "Leave empty to disable");
	}
	RenderCheckbox(&g_Config.m_ExFriendEnterBroadcast, "Friend join notifications", Localizable("Friend join notifications"), &g_Config.m_ExFriendEnterBroadcast);
	if(const auto FriendAnnouncementRows = SettingsDependentRows::Reveal("friend-announcement", this, Flow, g_Config.m_ExFriendEnterBroadcast))
	{
		static CLineInput s_FriendEnterBroadcastText(g_Config.m_ExFriendEnterBroadcastText, sizeof(g_Config.m_ExFriendEnterBroadcastText));
		RenderText("exclient-friend-notifications-large-text-content", "Join notification text", &s_FriendEnterBroadcastText, "Please use %s as friend name");
	}
	float SectionReveal = 0.0f;
	if(ex_card_catalog::ExCardRenderHook::PersonalizationReveal(this, Content, "ex:friend_notify", CurrentSettingsContentMetrics(), &SectionReveal, PrewarmOnly))
	{
		const CSettingsContentRevealScope SectionRevealScope(Ui(), Flow, SectionReveal);
		RenderValue("exclient-friend-auto-follow-delay", "Auto-follow delay", &s_ExFriendAutoFollowDelayInputId, &g_Config.m_ExFriendAutoFollowDelay, 0, 30, "s");
	}
}

void CMenus::RenderExFunctionEmoticonsContent(CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth)
{
	CSettingsContentLayoutFlow Flow(Content);
	// 自 MiniFeatures 列表迁出（R3）：表情相关开关独立成 ex:emoticons 卡，
	// 避免同一个开关在两张卡里各出现一次。文案 id 沿用本地约定（英文源串作为 textId），
	// 不使用远程的 "ex-emoticons-*" 键，避免 12 语文案整体退回英文。
	static CButtonContainer s_ReaderButtonLaunchEmote;
	static CButtonContainer s_ClearButtonLaunchEmote;
	CUIRect Row;
	if(Flow.Control("emoticon-1", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		RenderExFunctionCheckbox(&g_Config.m_ExShowOtherSuperEmotes, "Show other players' large emoticons", Localize("Show other players' large emoticons"), &g_Config.m_ExShowOtherSuperEmotes, &Row, false);
	if(Flow.Control("emoticon-2", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		RenderExFunctionCheckbox(&g_Config.m_ExShowOtherLaunchEmotes, "Show other players' launched emoticons", Localize("Show other players' launched emoticons"), &g_Config.m_ExShowOtherLaunchEmotes, &Row, false);
	if(Flow.Control("ExRandomEmoteOnHit", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		RenderExFunctionCheckbox(&g_Config.m_ExRandomEmoteOnHit, "Random emoticon", Localize("Random emoticon"), &g_Config.m_ExRandomEmoteOnHit, &Row, false);
	if(Flow.Control("ExSayNoPop", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		RenderExFunctionCheckbox(&g_Config.m_ExSayNoPop, "Hide input emoticon", Localize("Hide input emoticon"), &g_Config.m_ExSayNoPop, &Row, false);
	if(Flow.Control("emoticon-shadow", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		RenderExFunctionCheckbox(&g_Config.m_ExEmoticonShadow, "Emoticon shadow", Localize("Emoticon shadow"), &g_Config.m_ExEmoticonShadow, &Row, false, Localize("Draw shadow behind emote"));
	if(Flow.Control("exclient-emoticon-projectile-duration", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
	{
		CUIRect Label, Control;
		SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &Label, &Control);
		DoSettingsLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_VISUAL, "exclient-emoticon-projectile-duration", &Label, Localize("Emoticon projectile duration"), BodySize, TEXTALIGN_ML);
		static int s_ProjectileDurationId;
		GameClient()->m_Tooltips.DoSettingsToolTipForConfig(&s_ProjectileDurationId, &Row, &g_Config.m_ExEmoticonProjectileDuration, &Label);
		RenderExSettingsSliderWithValueInput(&s_ProjectileDurationId, Control, &g_Config.m_ExEmoticonProjectileDuration, 1, 10, " s", Ui()->RenderOnly());
	}
	if(Flow.Control("emoticon-launch-key", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		RenderExHudKeyBindRow(Row, s_ReaderButtonLaunchEmote, s_ClearButtonLaunchEmote,
			Localize("Launch emote key"), "toggle_emote_launcher", LineHeight, BodySize, 0, ResolveSettingsControlRowLayout(Row, CurrentSettingsContentMetrics()).m_ControlRect.x - Row.x);
}

void CMenus::RenderExFunctionMiniFeaturesContent(CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	DoSettingsToggleGroup(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_GAMEPLAY, EXCLIENT_SETTINGS_TAB_GAMEPLAY, Content,
		{
			{&g_Config.m_ExAutoAcceptTeamInvite, "Auto-accept team invites", Localize("Auto-accept team invites")},
			{&g_Config.m_ExHideJoinServerInfo, "Hide server information on join", Localize("Hide server information on join")},
			{&g_Config.m_ExShortServerNames, "Short server names", Localize("Short server names")},
		},
		CurrentSettingsContentMetrics(), !PrewarmOnly);
}
