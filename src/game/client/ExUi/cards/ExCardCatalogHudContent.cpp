#include <game/client/components/ex_run_alerts.h>
#include <game/client/components/exclient/bind_index.h>
#include <game/client/components/ex_display.h>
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

#include <game/client/ExUi/SettingsContentLayout.h>
#include <game/client/ExUi/SettingsPageLayout.h>
#include <game/client/ExUi/SettingsPersonalization.h>
#include <game/client/ExUi/SettingsRowReveal.h>
#include <game/client/ExUi/UiButtons.h>
#include <game/client/ExUi/UiForms.h>
#include <game/client/ExUi/UiSurface.h>
#include <game/client/ExUi/UiTokens.h>
#include <game/client/components/binds.h>
#include <game/client/components/menus.h>
#include <game/client/components/exclient/hook_countdown.h>
#include <game/client/components/exclient/perf_logging.h>
#include <game/client/components/exclient/ex_music_hook_registry.h>
#include <game/client/components/exclient/exclient_utils.h>
#include <game/client/components/exclient/translate/translate_backend.h>
#include <game/client/gameclient.h>
#include <game/client/ex_icon.h>
#include <game/client/ui_listbox.h>
#include <game/localization.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

using namespace FontIcons;

void CMenus::RenderExHudDummyMiniViewContent(CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool Expanded, bool PrewarmOnly)
{
	CSettingsContentLayoutFlow Flow(Content);
	// 行距由行自己声明（声明阶段记到上一行末尾），行后不再补 Space。
	const auto DeclaredCheckbox = [&](CUIRect &, float Height, float Spacing, const void *pId, const char *pTextId, const char *pText, int *pValue) {
		CUIRect Row;
		return Flow.Control(pTextId, Height, Row, Spacing) && RenderExHudCheckbox(Row, Height, 0.0f, pId, pTextId, pText, pValue);
	};
	DeclaredCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExDummyMiniView, "Enable dummy window", Localize("Enable dummy window"), &g_Config.m_ExDummyMiniView);
	const auto DummyViewRows = SettingsDependentRows::Reveal("dummy-view", this, Flow, g_Config.m_ExDummyMiniView);
	if(!DummyViewRows)
		return;
	// 「启用虚拟窗口」→「仅当另一个 Tee 不在屏幕时显示」是一个新分区：间距由这一行声明成分区档。
	// 旧写法先补 LineHeight*0.8 再让行补 1×，两份叠加，实际间距随行高漂移。
	DeclaredCheckbox(Content, LineHeight, ui_token::settings::SectionGap(LineSpacing), &g_Config.m_ExDummyMiniViewAuto, "Only show when the other Tee is not on screen", Localize("Only show when the other Tee is not on screen"), &g_Config.m_ExDummyMiniViewAuto);
	float SectionReveal = 0.0f;
	if(!ex_card_catalog::ExCardRenderHook::PersonalizationReveal(this, Content, "ex:dummy_miniview", CurrentSettingsContentMetrics(), &SectionReveal, PrewarmOnly || Ui()->RenderOnly()))
		return;
	const CSettingsContentRevealScope SectionRevealScope(Ui(), Flow, SectionReveal);

	CUIRect Row, LabelColumn, ControlColumn;
	auto RenderValue = [&](const char *pTextId, const char *pText, const void *pInputId, int *pValue, int MinValue, int MaxValue) {
		if(Flow.Control(pTextId, CurrentSettingsContentMetrics().m_LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		{
			SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
			RenderExHudLabel(pTextId, &LabelColumn, Localize(pText), BodySize);
			GameClient()->m_Tooltips.DoSettingsToolTipForConfig(pInputId, &Row, pValue, &LabelColumn);
			RenderExSettingsSliderWithValueInput(pInputId, ControlColumn, pValue, MinValue, MaxValue, "%", PrewarmOnly);
		}
	};
	static int s_ExDummyMiniViewSizeInputId;
	static int s_ExDummyMiniViewZoomInputId;
	RenderValue("exclient-dummy-window-size", "Dummy window size", &s_ExDummyMiniViewSizeInputId, &g_Config.m_ExDummyMiniViewSize, 50, 200);
	RenderValue("exclient-dummy-window-zoom", "Dummy window zoom", &s_ExDummyMiniViewZoomInputId, &g_Config.m_ExDummyMiniViewZoom, 10, 300);
}

void CMenus::RenderExHudDynamicIslandContent(CUIRect &Content, float LineHeight, float LineSpacing)
{
	CSettingsContentLayoutFlow Flow(Content);
	// 行距由行自己声明（声明阶段记到上一行末尾），行后不再补 Space。
	const auto DeclaredCheckbox = [&](CUIRect &, float Height, float Spacing, const void *pId, const char *pTextId, const char *pText, int *pValue) {
		CUIRect Row;
		return Flow.Control(pTextId, Height, Row, Spacing) && RenderExHudCheckbox(Row, Height, 0.0f, pId, pTextId, pText, pValue);
	};
	DeclaredCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExHudIslandShowTeam, "Show team", Localize("Show team"), &g_Config.m_ExHudIslandShowTeam);
	// 来源开关决定是否读取系统媒体会话（Windows SMTC / Linux MPRIS，含网易云、
	// Spotify、LX Music 等来源）；显示开关只控制 HUD 是否绘制歌曲信息。两者语义不同。

	DeclaredCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExFinishSummary, "Show finish summary", Localize("Show finish summary"), &g_Config.m_ExFinishSummary);
	DeclaredCheckbox(Content, LineHeight, LineSpacing, &ExDisplay::ClassicVote, "Use classic vote HUD on the left", Localize("Use classic vote HUD on the left"), &ExDisplay::ClassicVote);
	DeclaredCheckbox(Content, LineHeight, ui_token::settings::SectionGap(LineSpacing), &g_Config.m_ExHudIslandSaveMessages, "Save and restore notifications", Localize("Save and restore notifications"), &g_Config.m_ExHudIslandSaveMessages);
	DeclaredCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExHudIslandHighlights, "Highlight save notifications", Localize("Highlight save notifications"), &g_Config.m_ExHudIslandHighlights);
	DeclaredCheckbox(Content, LineHeight, LineSpacing, &ExRunAlerts::FreezeNotify, "Freeze Notify", Localize("Freeze Notify"), &ExRunAlerts::FreezeNotify);
	if(const auto Scope = SettingsDependentRows::Reveal("freeze-notify", this, Flow, ExRunAlerts::FreezeNotify))
	{
		CUIRect Row, Label, Slider;
		if(Flow.Control("freeze-minimum", LineHeight, Row, ui_token::settings::SubRowGap(LineSpacing)))
		{
			SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &Label, &Slider);
			RenderExHudLabel("freeze-minimum", &Label, Localize("Minimum freeze time"), CurrentSettingsContentMetrics().m_BodySize);
			RenderExSettingsSliderWithValueInput(&ExRunAlerts::FreezeSeconds, Slider, &ExRunAlerts::FreezeSeconds, 0, 120, "s", Ui()->RenderOnly());
		}
	}
	DeclaredCheckbox(Content, LineHeight, LineSpacing, &ExRunAlerts::SmartSave, "Smart Save", Localize("Smart Save"), &ExRunAlerts::SmartSave);
	if(const auto Scope = SettingsDependentRows::Reveal("smart-save", this, Flow, ExRunAlerts::SmartSave))
	{
		CUIRect Row, Label, Key;
		if(Flow.Control("Quick save key", LineHeight, Row, ui_token::settings::SubRowGap(LineSpacing)))
		{
			SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &Label, &Key);
			RenderExHudLabel("Quick save key", &Label, Localize("Quick save key"), CurrentSettingsContentMetrics().m_BodySize);
			static CButtonContainer s_Record, s_Clear;
			auto &Binds = GameClient()->m_Binds;
			bool Exact = false;
			const CBindSlot Bound = ExLookupCommandBind(Binds, "ex_save_team", &Exact);
			const bool Default = !Bound.m_Key && ExRunAlerts::UseDefaultKey && !Binds.Get(KEY_F6, KeyModifier::NONE)[0];
			const CBindSlot Shown = Default ? CBindSlot(KEY_F6, KeyModifier::NONE) : Bound;
			const auto Result = GameClient()->m_KeyBinder.DoKeyReader(&s_Record, &s_Clear, &Key, Shown, false);
			if(Flow.Input() && !Ui()->RenderOnly() && Result.m_Bind != Shown)
			{
				ExRunAlerts::UseDefaultKey = false;
				Binds.Rebind(Exact ? Bound : EMPTY_BIND_SLOT, Result.m_Bind, "ex_save_team");
			}
		}
		DeclaredCheckbox(Content, LineHeight, LineSpacing, &ExRunAlerts::AutoSave, "Save automatically on map vote majority", Localize("Save automatically on map vote majority"), &ExRunAlerts::AutoSave);
	}
	char aLastLabel[256];
	str_format(aLastLabel, sizeof(aLastLabel), "%s · %s", Localize("Gores"), Localize("Notify me when I'm the last unfrozen player"));
	DeclaredCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExNotifyWhenLast, "Notify me when I'm the last unfrozen player", aLastLabel, &g_Config.m_ExNotifyWhenLast);
	if(const auto LastRows = SettingsDependentRows::Reveal("island-last", this, Flow, g_Config.m_ExNotifyWhenLast))
	{
		CUIRect Row;
		if(Flow.Control("island-last-text", LineHeight, Row, ui_token::settings::SubRowGap(LineSpacing)))
		{
			CUIRect Color;
			Row.VSplitRight(LineHeight, &Row, &Color);
			Row.VSplitRight(ui_token::settings::SubRowGap(LineSpacing), &Row, nullptr);
			DoButton_ColorPicker(&Color, &g_Config.m_ExNotifyWhenLastColor, false);
			static CLineInput s_LastInput(g_Config.m_ExNotifyWhenLastText, sizeof(g_Config.m_ExNotifyWhenLastText));
			s_LastInput.SetEmptyText(Localize("You're the last unfrozen player!"));
			IUiContext Context = SettingsUiContext("island_last_text");
			ui_widget::InputField(Context, &s_LastInput, Row, nullptr, CurrentSettingsContentMetrics().m_BodySize, nullptr, true);
		}
	}
#if defined(CONF_FAMILY_WINDOWS) && defined(_MSC_VER)
	auto &Qq = GameClient()->m_IslandMessages.Qq();
	if(DeclaredCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExHudIslandQq, "Read QQ messages from Windows notifications", Localize("Read QQ messages from Windows notifications"), &g_Config.m_ExHudIslandQq) &&
		Flow.Input() && !Ui()->RenderOnly())
	{
		if(g_Config.m_ExHudIslandQq)
			Qq.RequestAccess();
		else
			Qq.Stop();
	}
	if(const auto QqRows = SettingsDependentRows::Reveal("island-qq", this, Flow, g_Config.m_ExHudIslandQq))
	{
		CUIRect Row;
		if(Flow.Control("island-qq-access", LineHeight, Row, ui_token::settings::SubRowGap(LineSpacing)))
		{
			using EAccess = ExIslandMessages::CQqNotifications::EAccess;
			const char *pStatus;
			switch(Qq.Access())
			{
			case EAccess::ALLOWED: pStatus = Localize("Only new QQ notifications appear in game"); break;
			case EAccess::DENIED: pStatus = Localize("Allow notification access in Windows settings"); break;
			case EAccess::UNAVAILABLE: pStatus = Localize("Windows notification access is unavailable"); break;
			default: pStatus = Localize("Waiting for notification access…"); break;
			}
			RenderExHudLabel("island-qq-access", &Row, pStatus, CurrentSettingsContentMetrics().m_BodySize);
		}
	}
#endif
	float SectionReveal = 0.0f;
	if(!ex_card_catalog::ExCardRenderHook::PersonalizationReveal(this, Content, "ex:dynamic_island", CurrentSettingsContentMetrics(), &SectionReveal, Ui()->RenderOnly()))
		return;
	const CSettingsContentRevealScope SectionRevealScope(Ui(), Flow, SectionReveal);

	static CButtonContainer s_DynamicIslandBgColorId;
	// 颜色弹窗里的 A(透明度) 是整块板的通透度（亚克力）：开高斯模糊时模糊照旧，
	// 板越透越看得见后面的画面；A=0 时整块板连外圈阴影一起消失。
	{
		CUIRect ColorRow;
		if(Flow.Control("hud-ExHudIslandBgColor", CurrentSettingsContentMetrics().m_ButtonHeight, ColorRow, ui_token::settings::RowGap(LineSpacing)))
		{
			DoLine_AlphaColorPicker(&s_DynamicIslandBgColorId, CurrentSettingsContentMetrics(), &ColorRow, Localize("Background color"), &g_Config.m_ExHudIslandBgColor, &g_Config.m_ExHudIslandBgOpacity, CConfig::ms_ExHudIslandBgColor, CConfig::ms_ExHudIslandBgOpacity);
		}
	}
}

void CMenus::RenderExHudTimersContent(CUIRect &Content)
{
	CSettingsContentLayoutFlow Flow(Content);
	const auto &Metrics = CurrentSettingsContentMetrics();
	const float LineHeight = Metrics.m_LineHeight;
	const float LineSpacing = Metrics.m_LineSpacing;
	const auto DeclaredCheckbox = [&](float Gap, const void *pId, const char *pTextId, const char *pText, int *pValue) {
		CUIRect Row;
		return Flow.Control(pTextId, LineHeight, Row, Gap) && RenderExHudCheckbox(Row, LineHeight, 0.0f, pId, pTextId, pText, pValue);
	};

	// 钩子倒计时是独立开关：钩住玩家时在钩链中点显示倒计时环。
	DeclaredCheckbox(ui_token::settings::RowGap(LineSpacing), &g_Config.m_ExHookCountdown, "Enable hook countdown", Localize("Enable hook countdown"), &g_Config.m_ExHookCountdown);
	if(const auto HookCountdownRows = SettingsDependentRows::Reveal("hook-countdown", this, Flow, g_Config.m_ExHookCountdown))
	{
		// 尺寸：50%–200%，与 HUD 其它百分比配置同一口径。
		CUIRect SizeRow;
		if(Flow.Control("exclient-hook-countdown-size", Metrics.m_LineHeight, SizeRow, ui_token::settings::SubRowGap(LineSpacing)))
		{
			CUIRect SizeLabel, SizeControl;
			SplitSettingsControlRow(SizeRow, Metrics, &SizeLabel, &SizeControl);
			DoSettingsMenuLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_HUD, EXCLIENT_SETTINGS_TAB_HUD, "exclient-hook-countdown-size-label", &SizeLabel, Localize("Hook countdown size"), Metrics.m_BodySize, TEXTALIGN_ML, {}, (int)SizeLabel.w);
			static int s_HookCountdownSizeId;
			RenderExSettingsSliderWithValueInput(&s_HookCountdownSizeId, SizeControl, &g_Config.m_ExHookCountdownSize, 50, 200, "%", Ui()->RenderOnly());
		}

		// 环色是三段色阶（普通 / 警告 / 紧急），三段并排占一行：同一组颜色横向排开，
		// 既省掉两行高度，也能一眼看出它们是同一条时间轴上的颜色。
		// 无限钩是另一套彩虹色，这里只管普通钩的进度环。
		{
			CUIRect ColorRow;
			if(Flow.Control("exclient-hook-countdown-colors", Metrics.m_ButtonHeight, ColorRow, ui_token::settings::SubRowGap(LineSpacing)))
			{
				CUIRect ColorLabel, ColorControls;
				SplitSettingsControlRow(ColorRow, Metrics, &ColorLabel, &ColorControls);
				DoSettingsMenuLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_HUD, EXCLIENT_SETTINGS_TAB_HUD, "exclient-hook-countdown-colors-label", &ColorLabel, Localize("Hook countdown colors"), Metrics.m_BodySize, TEXTALIGN_ML, {}, (int)ColorLabel.w);
				const float SwatchGap = std::min(ui_token::spacing::XS * Metrics.m_UiScale, ColorControls.w / 3.0f);
				const float SwatchWidth = std::max(0.0f, ColorControls.w - SwatchGap * 2.0f) / 3.0f;
				unsigned int *apStageColors[] = {&g_Config.m_ExHookCountdownColor, &g_Config.m_ExHookCountdownWarningColor, &g_Config.m_ExHookCountdownUrgentColor};
				for(int Stage = 0; Stage < 3; ++Stage)
				{
					CUIRect Swatch = ColorControls;
					Swatch.x += (SwatchWidth + SwatchGap) * Stage;
					Swatch.w = SwatchWidth;
					DoButton_ColorPicker(&Swatch, apStageColors[Stage], false);
				}
			}
		}

		// 无限钩的指示样式：∞ 符号或圆环，两者都用同一套彩虹流动色。
		CUIRect StyleRow;
		if(Flow.Control("exclient-hook-countdown-endless-style", Metrics.m_LineHeight, StyleRow, ui_token::settings::SubRowGap(LineSpacing)))
		{
			CUIRect StyleLabel, StyleControl;
			SplitSettingsControlRow(StyleRow, Metrics, &StyleLabel, &StyleControl);
			DoSettingsMenuLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_HUD, EXCLIENT_SETTINGS_TAB_HUD, "exclient-hook-countdown-endless-style-label", &StyleLabel, Localize("Endless hook indicator"), Metrics.m_BodySize, TEXTALIGN_ML, {}, (int)StyleLabel.w);
			// 两个选项互斥：点哪个就把配置设成对应档位。
			int InfinityStyle = g_Config.m_ExHookCountdownEndlessStyle == 0 ? 1 : 0;
			int RingStyle = g_Config.m_ExHookCountdownEndlessStyle == 1 ? 1 : 0;
			static CButtonContainer s_InfinityStyleId;
			static CButtonContainer s_RingStyleId;
			CUIRect InfinityButton, RingButton;
			StyleControl.VSplitMid(&InfinityButton, &RingButton, ui_token::spacing::XS * Metrics.m_UiScale);
			const bool RenderOnly = Ui()->RenderOnly();
			if(DoSettingsButton_Menu(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_HUD, EXCLIENT_SETTINGS_TAB_HUD, &s_InfinityStyleId, "exclient-hook-countdown-style-infinity", Localize("Infinity symbol"), InfinityStyle, &InfinityButton, BUTTONFLAG_LEFT, IGraphics::CORNER_ALL, ui_token::radius::BASE) && !RenderOnly)
				g_Config.m_ExHookCountdownEndlessStyle = 0;
			if(DoSettingsButton_Menu(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_HUD, EXCLIENT_SETTINGS_TAB_HUD, &s_RingStyleId, "exclient-hook-countdown-style-ring", Localize("Rainbow ring"), RingStyle, &RingButton, BUTTONFLAG_LEFT, IGraphics::CORNER_ALL, ui_token::radius::BASE) && !RenderOnly)
				g_Config.m_ExHookCountdownEndlessStyle = 1;
		}
	}

	// 开关倒计时：总开关决定是否显示，两个位置开关决定显示在跟随 Tee 的圆环上还是灵动岛里，可同时勾选。
	const bool CountdownChanged = DeclaredCheckbox(ui_token::settings::SectionGap(LineSpacing), &g_Config.m_ExSwitchCountdown, "Enable switch countdown", Localize("Enable switch countdown"), &g_Config.m_ExSwitchCountdown);
	if(const auto SwitchCountdownRows = SettingsDependentRows::Reveal("switch-countdown", this, Flow, g_Config.m_ExSwitchCountdown))
	{
		int FollowTee = ExHudSwitchCountdownShowsFollowTee(g_Config.m_ExSwitchCountdownMode) ? 1 : 0;
		int MediaIsland = ExHudSwitchCountdownShowsMediaIsland(g_Config.m_ExSwitchCountdownMode) ? 1 : 0;
		const int CurrentMode = std::clamp(g_Config.m_ExSwitchCountdownMode, static_cast<int>(EExSwitchCountdownMode::FOLLOW_TEE), static_cast<int>(EExSwitchCountdownMode::BOTH));
		bool LocationChanged = false;

		// 位置开关不绑定配置项，用固定地址当按钮 ID，避免取栈变量地址导致 ID 漂移。
		// 控件 id 的权威定义已随卡片目录迁至 ExUi/cards/ExCardCatalogHud.cpp（内部头提供取用入口），
		// 渲染路径与卡片路径必须共用同一组 id，否则同一次点击会被两条路径各处理一次。
		LocationChanged |= DeclaredCheckbox(ui_token::settings::SubRowGap(LineSpacing), ex_card_catalog::SwitchCountdownFollowTeeId(), "exclient-switch-countdown-follow-tee", Localize("Follow Tee"), &FollowTee);
		LocationChanged |= DeclaredCheckbox(ui_token::settings::SubRowGap(LineSpacing), ex_card_catalog::SwitchCountdownMediaIslandId(), "exclient-switch-countdown-media-island", Localize("Show in Dynamic Island"), &MediaIsland);

		if(CountdownChanged || LocationChanged)
		{
			// 两个位置都不勾时倒计时无处可显示，直接关掉总开关，避免界面与渲染结果互相打架。
			if(FollowTee == 0 && MediaIsland == 0)
			{
				g_Config.m_ExSwitchCountdown = 0;
				FollowTee = 0;
				MediaIsland = 1;
			}
			g_Config.m_ExSwitchCountdownMode = ExHudSwitchCountdownModeFromLocations(FollowTee != 0, MediaIsland != 0, CurrentMode);
		}
	}
}

void CMenus::RenderExHudLyricsContent(CUIRect &Content, float LineHeight, float LineSpacing, bool PrewarmOnly)
{
	CSettingsContentLayoutFlow Flow(Content);
	// 行距由行自己声明（声明阶段记到上一行末尾），行后不再补 Space。
	const auto DeclaredCheckbox = [&](CUIRect &, float Height, float Spacing, const void *pId, const char *pTextId, const char *pText, int *pValue) {
		CUIRect Row;
		return Flow.Control(pTextId, Height, Row, Spacing) && RenderExHudCheckbox(Row, Height, 0.0f, pId, pTextId, pText, pValue);
	};
	DeclaredCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExLyricsEnable, "Enable lyrics", Localize("Enable lyrics"), &g_Config.m_ExLyricsEnable);
	const auto LyricsRows = SettingsDependentRows::Reveal("lyrics-enabled", this, Flow, g_Config.m_ExLyricsEnable != 0);
	if(!LyricsRows)
		return;

	const auto Active = GameClient()->m_MusicAppWatcher.ActiveSource();
	DeclaredCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExBrowserLyrics, "Online lyrics for browser and music apps", Localize("Online lyrics for browser and music apps"), &g_Config.m_ExBrowserLyrics);
	CUIRect Info;
	if(Flow.Control("lyrics-privacy", LineHeight, Info, LineSpacing))
		Ui()->DoLabel(&Info, Localize("Sends title and artist to LRCLIB and NetEase"), CurrentSettingsContentMetrics().m_SmallSize, TEXTALIGN_ML);
	if(g_Config.m_ExBrowserLyrics && Flow.Control("lyrics-status", LineHeight, Info, LineSpacing))
		Ui()->DoLabel(&Info, Localize(GameClient()->m_SpotifyIntegration.Status()), CurrentSettingsContentMetrics().m_SmallSize, TEXTALIGN_ML);
	CUIRect Preview;
	if(Flow.Control("ex-world-lyrics-preview", LineHeight * 4.0f, Preview, ui_token::settings::RowGap(LineSpacing)) &&
		Flow.Drawing() && !PrewarmOnly && !Ui()->DrawingSuppressed() && g_Config.m_ExLyricsEnable)
	{
		Preview.Draw(ui_token::color::PREVIEW_BACKDROP, IGraphics::CORNER_ALL, ui_token::radius::BASE);
		Ui()->ClipEnable(&Preview);
		GameClient()->m_LyricsPresentation.RenderWorldLyricsPreview(Preview);
		Ui()->ClipDisable();
	}
	DoSettingsToggleGroup(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_HUD, EXCLIENT_SETTINGS_TAB_HUD, Content,
		{
			{&g_Config.m_ExWorldLyrics, "World lyrics", Localize("World lyrics"), nullptr, 0, Localize("Show floating lyrics in the map")},
			{&g_Config.m_ExSinging, "Singing", Localize("Singing"), nullptr, 0, Localize("Double-tap the bound key within 400 ms to send the current lyric to public chat")},
			{&g_Config.m_ExHumming, "Humming", Localize("Humming"), nullptr, 0, Localize("Send three consecutive lyrics to public chat at random intervals of 360 to 1200 seconds, with 3 seconds between lines. Successfully sending a lyric with Singing cancels pending humming lines and restarts the random wait")},
		},
		CurrentSettingsContentMetrics(), !PrewarmOnly);
	float SectionReveal = 0.0f;
	if(ex_card_catalog::ExCardRenderHook::PersonalizationReveal(this, Content, "ex:lyrics", CurrentSettingsContentMetrics(), &SectionReveal, PrewarmOnly || Ui()->RenderOnly()))
	{
		const CSettingsContentRevealScope SectionRevealScope(Ui(), Flow, SectionReveal);
		DeclaredCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExLyricsInMediaIsland, "Show lyrics in Dynamic Island", Localize("Show lyrics in Dynamic Island"), &g_Config.m_ExLyricsInMediaIsland);
		const auto Choice = [&](const char *pId, const char *pLabel, int &Value, CUi::SDropDownState &State, CScrollRegion &Scroll, const auto &aNames) {
			CUIRect Row;
			if(!Flow.Control(pId, CurrentSettingsContentMetrics().m_LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
				return;
			CUIRect Label, Control;
			SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &Label, &Control);
			RenderExHudLabel(pId, &Label, pLabel, CurrentSettingsContentMetrics().m_BodySize);
			State.m_SelectionPopupContext.m_pScrollRegion = &Scroll;
			const int Selected = DoSettingsDropDown(&Control, Value, aNames, std::size(aNames), State, {}, &Value, nullptr, &Row);
			if(Flow.Input() && !PrewarmOnly && !Ui()->RenderOnly() && Selected >= 0)
				Value = Selected;
		};
		const char *apLanguages[] = {Localize("Original only"), Localize("Translation only"), Localize("Original and translation")};
		const char *apStyles[] = {Localize("Karaoke shimmer"), Localize("Soft reveal"), Localize("Classic float")};
		const char *apColors[] = {Localize("Classic ice blue"), Localize("Bright orange gradient"), Localize("Cherry pink gradient"),
			Localize("Mint green gradient"), Localize("Violet gradient")};
		static_assert(std::size(apColors) == std::size(ui_token::world_lyrics::PALETTES));
		const char *apAnchors[] = {Localize("Stay in the map"), Localize("Gently follow the camera")};
		const char *apLayers[] = {Localize("Above foreground"), Localize("Depth background")};
		static CUi::SDropDownState s_Language, s_Style, s_Color, s_Anchor, s_Layer;
		static CScrollRegion s_LanguageScroll, s_StyleScroll, s_ColorScroll, s_AnchorScroll, s_LayerScroll;
		Choice("exclient-lyrics-language", Localize("Lyrics language"), g_Config.m_ExLyricsLanguage, s_Language, s_LanguageScroll, apLanguages);
		static CUi::SDropDownState s_Target;
		static CScrollRegion s_TargetScroll;
		const char *apTargets[] = {"Русский", "English", "Deutsch", "Français", "Español", "Українська", "Polski", "日本語", "한국어", "Português"};
		Choice("ex-lyrics-target", Localize("Lyrics translation language"), g_Config.m_ExLyricsTarget, s_Target, s_TargetScroll, apTargets);
		Choice("ex-world-lyrics-style", Localize("World lyrics style"), g_Config.m_ExWorldLyricsStyle, s_Style, s_StyleScroll, apStyles);
		Choice("ex-world-lyrics-color", Localize("World lyrics color"), g_Config.m_ExWorldLyricsColor, s_Color, s_ColorScroll, apColors);
		Choice("ex-world-lyrics-anchor", Localize("World lyrics anchor"), g_Config.m_ExWorldLyricsAnchor, s_Anchor, s_AnchorScroll, apAnchors);
		Choice("ex-world-lyrics-layer", Localize("World lyrics layer"), g_Config.m_ExWorldLyricsLayer, s_Layer, s_LayerScroll, apLayers);
		DeclaredCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExWorldLyricsEffects, "World lyrics atmosphere", Localize("World lyrics atmosphere"), &g_Config.m_ExWorldLyricsEffects);
	}
	if(const auto KugouActionsRows = SettingsDependentRows::Reveal("kugou-actions", this, Flow, Active == EExMusicSource::KUGOU))
	{
		CUIRect Row, SetupButton, RestoreButton;
		if(Flow.Control("hud-lyrics-kugou-actions", CurrentSettingsContentMetrics().m_LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		{
			static ui_widget::SSettingsActionGroupState s_KugouActionWidths;
			const char *apActionLabels[] = {Localize("Set up Kugou lyrics"), Localize("Restore Kugou files")};
			const auto Actions = ui_widget::PrepareSettingsActionGroup(*Ui(), s_KugouActionWidths, Row, apActionLabels, 2, CurrentSettingsContentMetrics());
			SetupButton = Actions.m_aButtons[0];
			RestoreButton = Actions.m_aButtons[1];
			static CButtonContainer s_KugouSetup, s_KugouRestore;
			const bool Setup = DoSettingsButton_Menu(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_HUD, EXCLIENT_SETTINGS_TAB_HUD, &s_KugouSetup, "exclient-kugou-setup", Localize("Set up Kugou lyrics"), 0, &SetupButton, BUTTONFLAG_LEFT, IGraphics::CORNER_ALL, ui_token::radius::BASE);
			const bool Restore = DoSettingsButton_Menu(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_HUD, EXCLIENT_SETTINGS_TAB_HUD, &s_KugouRestore, "exclient-kugou-restore", Localize("Restore Kugou files"), 0, &RestoreButton, BUTTONFLAG_LEFT, IGraphics::CORNER_ALL, ui_token::radius::BASE);
			// 预热和只读布局阶段只绘制按钮，安装文件操作由 helper 再次明确确认。
			if(!PrewarmOnly && !Ui()->RenderOnly() && (Setup || Restore))
				GameClient()->m_MusicLyricsIntegration.RunKugouSetup(Restore);
		}
	}
	if(const auto HookStatusRows = SettingsDependentRows::Reveal("hook-status", this, Flow, Active == EExMusicSource::KUGOU || Active == EExMusicSource::QQMUSIC))
	{
		CUIRect Row;
		if(Flow.Control("exclient-music-hook-status", CurrentSettingsContentMetrics().m_LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		{
			char aStatus[512] = {};
			GameClient()->m_MusicLyricsIntegration.GetStatus(aStatus, sizeof(aStatus));
			RenderExHudLabel("exclient-music-hook-status", &Row, aStatus, CurrentSettingsContentMetrics().m_BodySize);
		}
	}
	// LX Music 由本机 HTTP 轮询,连接状态只能靠一行文本反馈:
	// 端口冲突(常见于 LX 数据同步服务)与开放 API 未开启都在这里说明。
	if(const auto LxOptionsRows = SettingsDependentRows::Reveal("lx-options", this, Flow, Active == EExMusicSource::LX_MUSIC))
	{
		CUIRect Row;
		// 开放 API 已开启时不再显示按钮:点它只会得到「已经是开启状态」。
		// 写入动作必须由用户触发,因为 LX 退出时会覆盖配置文件。
		if(const auto SetupRows = SettingsDependentRows::Reveal("lx-api-setup", this, Flow, GameClient()->m_LxMusicIntegration.NeedsOpenApiSetup()))
		{
			if(Flow.Control("exclient-lyrics-lxmusic-enable-api", CurrentSettingsContentMetrics().m_LineHeight, Row))
			{
				static CButtonContainer s_LxEnableApi;
				if(DoSettingsButton_Menu(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_HUD, EXCLIENT_SETTINGS_TAB_HUD,
					   &s_LxEnableApi, "exclient-lyrics-lxmusic-enable-api", Localize("Turn on LX Music open API"), 0, &Row,
					   BUTTONFLAG_LEFT, IGraphics::CORNER_ALL, ui_token::radius::BASE) &&
					!PrewarmOnly && !Ui()->RenderOnly())
					GameClient()->m_LxMusicIntegration.EnableOpenApi();
			}
			Flow.Space(LineSpacing);
		}
		if(Flow.Control("exclient-lyrics-lxmusic-status", CurrentSettingsContentMetrics().m_LineHeight, Row))
		{
			char aStatus[512] = {};
			GameClient()->m_LxMusicIntegration.GetStatus(aStatus, sizeof(aStatus));
			RenderExHudLabel("exclient-lyrics-lxmusic-status", &Row, aStatus, ui_token::font::BODY);
		}
		Flow.Space(LineSpacing);
	}
}

void CMenus::RenderExHudNotificationsBasicContent(CUIRect &Content, const SSettingsContentMetrics &Metrics, float LabelWidth, bool PrewarmOnly)
{
	CSettingsContentLayoutFlow Flow(Content);
	// 行距由行自己声明（声明阶段记到上一行末尾），行后不再补 Space。
	// 同一个卡片下面还会接「高级选项」的内容，所以这里不能留尾距，否则接缝处会叠成双倍。
	const auto DeclaredCheckbox = [&](CUIRect &, float Height, float Spacing, const void *pId, const char *pTextId, const char *pText, int *pValue) {
		CUIRect Row;
		return Flow.Control(pTextId, Height, Row, Spacing) && RenderExHudCheckbox(Row, Height, 0.0f, pId, pTextId, pText, pValue);
	};
	const float LineHeight = Metrics.m_LineHeight;
	const float BodySize = Metrics.m_BodySize;
	const float LineSpacing = Metrics.m_LineSpacing;
	DeclaredCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExHudNotificationsSystem, "Show important server prompts as notifications", Localize("Show important server prompts as notifications"), &g_Config.m_ExHudNotificationsSystem);
	DeclaredCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExHudNotificationsEcho, "Route Echo messages to notifications", Localize("Route Echo messages to notifications"), &g_Config.m_ExHudNotificationsEcho);
	CUIRect Row, LabelColumn, ControlColumn;
	auto RenderValue = [&](const char *pTextId, const char *pText, const void *pInputId, int *pValue, int MinValue, int MaxValue, const char *pSuffix = "") {
		if(Flow.Control(pTextId, CurrentSettingsContentMetrics().m_LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		{
			SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
			RenderExHudLabel(pTextId, &LabelColumn, Localize(pText), BodySize);
			GameClient()->m_Tooltips.DoSettingsToolTipForConfig(pInputId, &Row, pValue, &LabelColumn);
			RenderExSettingsSliderWithValueInput(pInputId, ControlColumn, pValue, MinValue, MaxValue, pSuffix, PrewarmOnly);
		}
	};
	static int s_ExHudNotificationHoldInputId;
	static int s_ExHudNotificationTextSizeInputId;
	RenderValue("exclient-notifications-hold-time", "Notification hold time", &s_ExHudNotificationHoldInputId, &g_Config.m_ExHudNotificationsHoldMs, 500, 10000, "ms");
	RenderValue("exclient-notifications-text-size", "Notification text size", &s_ExHudNotificationTextSizeInputId, &g_Config.m_ExHudNotificationsTextSize, 1, 24);
	// 「个性调整」折叠行：高级内容在 AdvancedContent 里按同一配置位做显隐，
	// 这里只负责入口本身；行 id（"Advanced options"）与文案保持不变，搜索与持久化不破。
	static CButtonContainer s_NotificationsAdvancedFoldRowButton;
	CUIRect NotificationsAdvancedFoldRow;
	// 折叠行就是普通一行，行前只留一档行距（不再画分割线）。
	if(Flow.Control("Advanced options", LineHeight, NotificationsAdvancedFoldRow, ui_token::settings::RowGap(LineSpacing)))
	{
		const SSettingsFoldRowStyle NotificationsAdvancedFoldStyle = ResolveSettingsFoldRowStyle(
			SettingsCardDeckVisualOptions().m_BorderColor,
			ResolveConfiguredAccentColor().WithAlpha(1.0f));
		const bool NotificationsAdvancedClicked = SettingsFoldRow(Ui(), &s_NotificationsAdvancedFoldRowButton, NotificationsAdvancedFoldRow, Localize("Personal adjustments"), Metrics.m_SmallSize, g_Config.m_ExHudNotificationsShowAdvanced != 0, NotificationsAdvancedFoldStyle);
		if(NotificationsAdvancedClicked && Flow.Input() && !PrewarmOnly && !Ui()->RenderOnly())
			g_Config.m_ExHudNotificationsShowAdvanced = g_Config.m_ExHudNotificationsShowAdvanced ? 0 : 1;
	}
}

void CMenus::RenderExHudNotificationsAdvancedContent(CUIRect &Content, const SSettingsContentMetrics &Metrics, float LabelWidth, bool PrewarmOnly)
{
	CSettingsContentLayoutFlow Flow(Content);
	// 这一块由 Basic 内容里的「个性调整」折叠行驱动：显隐走与其它条件行同一条曲线，
	// 收起动画播完之前继续占位，避免高度先塌、内容再凭空消失。收缩到 0 就不再声明。
	const float AdvancedProgress = ExSettingsRowProgress("notification-advanced-section", g_Config.m_ExHudNotificationsShowAdvanced != 0, GameClient()->UiRuntimeV2()->FrameDt(), g_Config.m_ExUiMotionLevel);
	if(AdvancedProgress <= 0.0f)
		return;
	const CSettingsContentRevealScope NotificationsAdvancedRevealScope(Ui(), Flow, AdvancedProgress, "notification-advanced-section", 0.0f, !g_Config.m_ExHudNotificationsShowAdvanced);
	// 行距由行自己声明（声明阶段记到上一行末尾），行后不再补 Space，卡底不会多留一档。
	const auto DeclaredCheckbox = [&](CUIRect &, float Height, float Spacing, const void *pId, const char *pTextId, const char *pText, int *pValue) {
		CUIRect Row;
		return Flow.Control(pTextId, Height, Row, Spacing) && RenderExHudCheckbox(Row, Height, 0.0f, pId, pTextId, pText, pValue);
	};
	const float LineHeight = Metrics.m_LineHeight;
	const float BodySize = Metrics.m_BodySize;
	const float LineSpacing = Metrics.m_LineSpacing;
	DeclaredCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExHudNotificationsUseCategoryFilters, "Use notification category filters", Localize("Use notification category filters"), &g_Config.m_ExHudNotificationsUseCategoryFilters);
	if(const auto NotificationFiltersRows = SettingsDependentRows::Reveal("notification-filters", this, Flow, g_Config.m_ExHudNotificationsUseCategoryFilters))
	{
		DoSettingsToggleGroup(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_HUD, EXCLIENT_SETTINGS_TAB_HUD, Content,
			{
				{&g_Config.m_ExHudNotificationsShowPrompts, "Show important server prompts", Localize("Show important server prompts")},
				{&g_Config.m_ExHudNotificationsShowUnknown, "Show unknown server messages", Localize("Show unknown server messages")},
				{&g_Config.m_ExHudNotificationsShowBasicInfo, "Show basic server information", Localize("Show basic server information")},
				{&g_Config.m_ExHudNotificationsShowHelpInfo, "Show server help and usage messages", Localize("Show server help and usage messages")},
			},
			Metrics, !PrewarmOnly);
	}
	DeclaredCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExHudNotificationsCompatSolo, "Detect compatible solo prompts from custom servers", Localize("Detect compatible solo prompts from custom servers"), &g_Config.m_ExHudNotificationsCompatSolo);
	// Flow.Text 行只带行后间距，没有「行前间距」参数：它上面的间距仍由上一行补一档。
	Flow.Space(ui_token::settings::RowGap(LineSpacing));

	CUIRect Row, LabelColumn, ControlColumn;
	Flow.Text("exclient-notifications-basic-info-note", Localize("Join, version, rules, and help messages stay in chat instead of popups"), 0.0f, Metrics.m_SmallSize, 0.0f, [this](const char *pText, float Width, float Size) { return TextRender()->TextBoundingBox(Size, pText, -1, Width).m_H; }, [this, &Metrics](const CUIRect &Rect, const char *pText) {
			CUIRect Row = Rect;
			TextRender()->TextColor(ColorRGBA(0.9f, 0.9f, 0.9f, 0.8f));
			RenderExHudLabel("exclient-notifications-basic-info-note", &Row, pText, Metrics.m_SmallSize);
			TextRender()->TextColor(TextRender()->DefaultTextColor()); });
	static CButtonContainer s_ExHudNotificationBgColorId;
	{
		CUIRect ColorRow;
		if(Flow.Control("hud-ExHudNotificationsBgColor", CurrentSettingsContentMetrics().m_ButtonHeight, ColorRow, ui_token::settings::RowGap(CurrentSettingsContentMetrics().m_LineSpacing)))
		{
			DoLine_ColorPicker(&s_ExHudNotificationBgColorId, Metrics, &ColorRow, Localize("Notification background"), &g_Config.m_ExHudNotificationsBgColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ExHudNotificationsBgColor, true)), false, nullptr, true);
		}
	}
	static CButtonContainer s_ExHudNotificationTextColorId;
	{
		CUIRect ColorRow;
		if(Flow.Control("hud-ExHudNotificationsTextColor", CurrentSettingsContentMetrics().m_ButtonHeight, ColorRow, ui_token::settings::RowGap(CurrentSettingsContentMetrics().m_LineSpacing)))
		{
			DoLine_ColorPicker(&s_ExHudNotificationTextColorId, Metrics, &ColorRow, Localize("System prompt text color"), &g_Config.m_ExHudNotificationsTextColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ExHudNotificationsTextColor, true)), false, nullptr, true);
		}
	}
	DeclaredCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExHudNotificationsEchoInheritColor, "Echo follows the original chat color", Localize("Echo follows the original chat color"), &g_Config.m_ExHudNotificationsEchoInheritColor);
	static CButtonContainer s_ExHudNotificationEchoTextColorId;
	{
		CUIRect ColorRow;
		if(Flow.Control("hud-ExHudNotificationsEchoTextColor", CurrentSettingsContentMetrics().m_ButtonHeight, ColorRow, ui_token::settings::RowGap(CurrentSettingsContentMetrics().m_LineSpacing)))
		{
			DoLine_ColorPicker(&s_ExHudNotificationEchoTextColorId, Metrics, &ColorRow, Localize("Echo text color when not inheriting chat color"), &g_Config.m_ExHudNotificationsEchoTextColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ExHudNotificationsEchoTextColor, true)), false, nullptr, true);
		}
	}

	if(Flow.Control("exclient-notifications-popup-animation", CurrentSettingsContentMetrics().m_LineHeight, Row, ui_token::settings::RowGap(CurrentSettingsContentMetrics().m_LineSpacing)))
	{
		SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
		RenderExHudLabel("exclient-notifications-popup-animation", &LabelColumn, Localize("Popup animation"), BodySize);
		const char *apHudNotificationAnimDropDownNames[] = {Localize("Fade and slide"), Localize("Fade only"), Localize("No animation")};
		static CUi::SDropDownState s_HudNotificationAnimDropDownState;
		static CScrollRegion s_HudNotificationAnimDropDownScrollRegion;
		s_HudNotificationAnimDropDownState.m_SelectionPopupContext.m_pScrollRegion = &s_HudNotificationAnimDropDownScrollRegion;
		const int AnimSelectedNew = DoSettingsDropDown(&ControlColumn, g_Config.m_ExHudNotificationsAnimType, apHudNotificationAnimDropDownNames, std::size(apHudNotificationAnimDropDownNames), s_HudNotificationAnimDropDownState, {}, &g_Config.m_ExHudNotificationsAnimType, nullptr, &Row);
		if(g_Config.m_ExHudNotificationsAnimType != AnimSelectedNew)
			g_Config.m_ExHudNotificationsAnimType = AnimSelectedNew;
	}

	auto RenderValue = [&](const char *pTextId, const char *pText, const void *pInputId, int *pValue, int MinValue, int MaxValue, const char *pSuffix = "") {
		if(Flow.Control(pTextId, CurrentSettingsContentMetrics().m_LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		{
			SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
			RenderExHudLabel(pTextId, &LabelColumn, Localize(pText), BodySize);
			GameClient()->m_Tooltips.DoSettingsToolTipForConfig(pInputId, &Row, pValue, &LabelColumn);
			RenderExSettingsSliderWithValueInput(pInputId, ControlColumn, pValue, MinValue, MaxValue, pSuffix, PrewarmOnly);
		}
	};
	static int s_ExHudNotificationAnimInputId;
	static int s_ExHudNotificationMaxVisibleInputId;
	static int s_ExHudNotificationEdgeMarginInputId;
	RenderValue("exclient-notifications-animation-duration", "Animation duration", &s_ExHudNotificationAnimInputId, &g_Config.m_ExHudNotificationsAnimMs, 0, 2000, "ms");
	RenderValue("exclient-notifications-max-visible", "Max visible notifications", &s_ExHudNotificationMaxVisibleInputId, &g_Config.m_ExHudNotificationsMaxVisible, 1, 8);
	RenderValue("exclient-notifications-edge-margin", "Edge margin", &s_ExHudNotificationEdgeMarginInputId, &g_Config.m_ExHudNotificationsEdgeMargin, 0, 32);
}

void CMenus::RenderExHudCoordsContent(CUIRect &Content, const SSettingsContentMetrics &Metrics, float LabelWidth, bool PrewarmOnly)
{
	CSettingsContentLayoutFlow Flow(Content);
	const float LineHeight = Metrics.m_LineHeight;
	const float BodySize = Metrics.m_BodySize;
	const float LineSpacing = Metrics.m_LineSpacing;
	CUIRect Row, LabelCol, ControlCol;
	auto DoExSettingsCheckboxAuto = [this](const void *pId, const char *pTextId, const char *pText, int *pValue, CUIRect *pRect, float) {
		Ui()->DoConfigTooltip(pId, pRect, pValue);
		const char *pOverrideTooltip = TemporaryOverrideTooltip(pValue);
		SLabelProperties LabelProps;
		if(pOverrideTooltip != nullptr)
		{
			LabelProps.SetColor(ui_token::color::TEXT_DISABLED);
			// 灰化行不占 hover，补一次只读的按钮逻辑让提示能激活（返回值丢弃，不写值）。
			if(!Ui()->RenderOnly())
			{
				Ui()->DoButtonLogic(pId, 0, pRect, BUTTONFLAG_NONE);
				GameClient()->m_Tooltips.DoToolTip(pId, pRect, pOverrideTooltip);
			}
		}
		const bool Changed = DoSettingsButton_CheckBox(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_HUD, EXCLIENT_SETTINGS_TAB_HUD, pId, pTextId, pText, *pValue, pRect, LabelProps, pOverrideTooltip == nullptr) != 0;
		if(Changed)
			*pValue ^= 1;
		return Changed;
	};
	auto DoExSettingsLabel = [this](const char *pTextId, CUIRect *pRect, const char *pText, float FontSize) {
		RenderExHudLabel(pTextId, pRect, pText, FontSize);
	};

	if(Flow.Control("Show own coordinates", CurrentSettingsContentMetrics().m_LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
	{
		DoExSettingsCheckboxAuto(&g_Config.m_ExNameplateCoordsOwn, "Show own coordinates", Localize("Show own coordinates"), &g_Config.m_ExNameplateCoordsOwn, &Row, LineHeight);
	}

	if(Flow.Control("Show other players' coordinates", CurrentSettingsContentMetrics().m_LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
	{
		DoExSettingsCheckboxAuto(&g_Config.m_ExNameplateCoords, "Show other players' coordinates", Localize("Show other players' coordinates"), &g_Config.m_ExNameplateCoords, &Row, LineHeight);
	}

	if(Flow.Control("Show X", CurrentSettingsContentMetrics().m_LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
	{
		DoExSettingsCheckboxAuto(&g_Config.m_ExNameplateCoordX, "Show X", Localize("Show X"), &g_Config.m_ExNameplateCoordX, &Row, LineHeight);
	}

	if(Flow.Control("Show Y", CurrentSettingsContentMetrics().m_LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
	{
		DoExSettingsCheckboxAuto(&g_Config.m_ExNameplateCoordY, "Show Y", Localize("Show Y"), &g_Config.m_ExNameplateCoordY, &Row, LineHeight);
	}

	if(Flow.Control("X alignment hint with me", CurrentSettingsContentMetrics().m_LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
	{
		DoExSettingsCheckboxAuto(&g_Config.m_ExNameplateCoordXAlignHint, "X alignment hint with me", Localize("X alignment hint with me"), &g_Config.m_ExNameplateCoordXAlignHint, &Row, LineHeight);
	}

	if(Flow.Control("ex-speedup-reverse-hint", LineHeight, Row, ui_token::settings::SectionGap(LineSpacing)))
	{
		DoExSettingsCheckboxAuto(&g_Config.m_ExSpeedupReverseHint, "ex-speedup-reverse-hint", Localize("Speedup reverse hint"), &g_Config.m_ExSpeedupReverseHint, &Row, LineHeight);
	}

	if(const auto SpeedupReverseRows = SettingsDependentRows::Reveal("speedup-reverse", this, Flow, g_Config.m_ExSpeedupReverseHint != 0))
	{
		if(Flow.Control("ex-speedup-reverse-mode", LineHeight, Row, ui_token::settings::SubRowGap(LineSpacing)))
		{
			SplitSettingsControlRow(Row, Metrics, &LabelCol, &ControlCol);
			DoExSettingsLabel("ex-speedup-reverse-mode", &LabelCol, Localize("Pass threshold"), BodySize);
			const char *apChoices[] = {Localize("Stable", "Speedup reverse hint"), Localize("Minimum", "Speedup reverse hint"), Localize("Range", "Speedup reverse hint")};
			static CButtonContainer s_aChoices[std::size(apChoices)];
			const int Current = g_Config.m_ExSpeedupReverseMode;
			const int Selected = DoSegmentedChoice(s_aChoices, apChoices, std::size(apChoices), Current, ControlCol, ui_token::radius::BASE, nullptr, BodySize, &g_Config.m_ExSpeedupReverseMode);
			if(Flow.Input() && !PrewarmOnly && !Ui()->RenderOnly() && Selected >= 0 && Selected != Current)
				g_Config.m_ExSpeedupReverseMode = Selected;
		}

		if(Flow.Control("ex-speedup-reverse-live-color", LineHeight, Row, ui_token::settings::SubRowGap(LineSpacing)))
		{
			DoExSettingsCheckboxAuto(&g_Config.m_ExSpeedupReverseLiveColor, "ex-speedup-reverse-live-color", Localize("Live speedup label colors"), &g_Config.m_ExSpeedupReverseLiveColor, &Row, LineHeight);
		}

		if(Flow.Control("ex-speedup-reverse-alpha", LineHeight, Row, ui_token::settings::SubRowGap(LineSpacing)))
		{
			SplitSettingsControlRow(Row, Metrics, &LabelCol, &ControlCol);
			DoExSettingsLabel("ex-speedup-reverse-alpha", &LabelCol, Localize("Speedup label opacity"), BodySize);
			static int s_SpeedupReverseAlphaId;
			GameClient()->m_Tooltips.DoSettingsToolTipForConfig(&s_SpeedupReverseAlphaId, &Row, &g_Config.m_ExSpeedupReverseAlpha, &LabelCol);
			RenderExSettingsSliderWithValueInput(&s_SpeedupReverseAlphaId, ControlCol, &g_Config.m_ExSpeedupReverseAlpha, 0, 100, "%", PrewarmOnly);
		}
	}

	float SectionReveal = 0.0f;
	if(!ex_card_catalog::ExCardRenderHook::PersonalizationReveal(this, Content, "ex:coords", Metrics, &SectionReveal, PrewarmOnly || Ui()->RenderOnly()))
		return;
	const CSettingsContentRevealScope SectionRevealScope(Ui(), Flow, SectionReveal);

	if(Flow.Control("Strict mode", CurrentSettingsContentMetrics().m_LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
	{
		DoExSettingsCheckboxAuto(&g_Config.m_ExNameplateCoordXAlignHintStrict, "Strict mode", Localize("Strict mode"), &g_Config.m_ExNameplateCoordXAlignHintStrict, &Row, LineHeight);
	}

	if(Flow.Control("exclient-show-coordinates-detection-time", CurrentSettingsContentMetrics().m_LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
	{
		SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelCol, &ControlCol);
		DoExSettingsLabel("exclient-show-coordinates-detection-time", &LabelCol, Localize("Detection time"), BodySize);
		static int s_CoordXAlignHintWindowSliderId;
		ui_widget::SNumericFieldState *pState = GetSettingsNumericFieldState(&s_CoordXAlignHintWindowSliderId);
		ui_widget::SNumericFieldOptions Options;
		Options.m_pSuffix = "ms";
		Options.m_FontSize = BodySize;
		Options.m_ValueStep = 100;
		IUiContext InputCtx;
		InputCtx.m_pUi = Ui();
		InputCtx.m_pAnim = PrewarmOnly ? nullptr : &GameClient()->UiRuntimeV2()->AnimRuntime();
		InputCtx.m_pTree = PrewarmOnly ? nullptr : &GameClient()->UiRuntimeV2()->Tree();
		InputCtx.m_ScopeHash = MakeUiScopeHash("exclient_coord_x_align_hint_window");
		InputCtx.m_FrameDt = GameClient()->UiRuntimeV2()->FrameDt();
		const int OriginalValue = g_Config.m_ExNameplateCoordXAlignHintWindowMs;
		ui_widget::NumericField(InputCtx, pState, &s_CoordXAlignHintWindowSliderId, &g_Config.m_ExNameplateCoordXAlignHintWindowMs, 100, 3000, ControlCol, Options);
		if(PrewarmOnly || Ui()->RenderOnly())
			g_Config.m_ExNameplateCoordXAlignHintWindowMs = OriginalValue;
	}

	static CButtonContainer s_CoordXAlignHintColorId;
	{
		CUIRect ColorRow;
		if(Flow.Control("hud-ExNameplateCoordXAlignHintColor", CurrentSettingsContentMetrics().m_ButtonHeight, ColorRow, ui_token::settings::RowGap(LineSpacing)))
		{
			DoLine_ColorPicker(&s_CoordXAlignHintColorId, Metrics, &ColorRow, Localize("X alignment color"), &g_Config.m_ExNameplateCoordXAlignHintColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ExNameplateCoordXAlignHintColor)), false, nullptr, false, false);
		}
	}
}
