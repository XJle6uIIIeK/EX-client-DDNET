#include "ExCardCatalogInternal.h"

#include <engine/shared/config.h>
#include <engine/shared/localization.h>

#include <game/client/ExUi/SettingsContentLayout.h>
#include <game/client/ExUi/SettingsPageLayout.h>
#include <game/client/ExUi/SettingsRowReveal.h>
#include <game/client/ExUi/UiForms.h>
#include <game/client/components/hud_media_island_logic.h>
#include <game/client/components/menus.h>
#include <game/client/components/exclient/ex_music_hook_registry.h>
#include <game/client/gameclient.h>
#include <game/client/ui_scrollregion.h>
#include <game/localization.h>

#include <algorithm>
#include <iterator>

// HUD 分类卡片模块（14 张）：卡片的高度测量、重测版本、预布局输入与内容渲染都在这里，
// 页面（栖梦「HUD」页、搜索页）只声明"这一页有这些卡"。
namespace ex_card_catalog
{
	namespace
	{
		using ex_module::EExModuleId;

		// 开关倒计时显示位置的两个复选框：渲染与卡片预布局必须共用同一组 id，否则同一次点击会被处理两次。
		int s_SwitchCountdownFollowTeeId;
		int s_SwitchCountdownMediaIslandId;

	} // namespace

	void FillLyricsLayoutState(SExFunctionCardLayoutState &State, const CGameClient &GameClient)
	{
		const auto Source = GameClient.m_MusicAppWatcher.ActiveSource();
		const bool ShowSetup = Source == EExMusicSource::LX_MUSIC && GameClient.m_LxMusicIntegration.NeedsOpenApiSetup();
		State.m_LyricsSourceRevision = (static_cast<uint64_t>(Source) << 1) | (ShowSetup ? 1u : 0u);
	}

	const void *SwitchCountdownFollowTeeId()
	{
		return &s_SwitchCountdownFollowTeeId;
	}

	const void *SwitchCountdownMediaIslandId()
	{
		return &s_SwitchCountdownMediaIslandId;
	}

	void ExCardRenderHook::RenderExHudDynamicIslandContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float LineSpacing)
	{
		pMenus->RenderExHudDynamicIslandContent(Content, LineHeight, LineSpacing);
	}

	void ExCardRenderHook::RenderExHudTimersContent(CMenus *pMenus, CUIRect &Content)
	{
		pMenus->RenderExHudTimersContent(Content);
	}

	bool BuildHudCard(const SExCardBuildContext &Ctx, const EExModuleId Id, SSettingsCardDefinition &Out)
	{
		CMenus *pMenus = Ctx.m_pMenus;
		const SSettingsContentMetrics Metrics = Ctx.m_Metrics;
		const float LineHeight = Metrics.m_LineHeight;
		const float BodySize = Metrics.m_BodySize;
		const float LineSpacing = Metrics.m_LineSpacing;
		const float LabelWidth = Ctx.m_LabelWidth;
		const bool ReadOnly = Ctx.m_ReadOnly;

		const auto Add = [&](const EExModuleId ModuleId, const char *pStableId, const char *pTitle, const char *pSubtitle, const FSettingsCardRenderMeasured &Render) {
			MakeModuleCard(
				Ctx,
				ModuleId,
				pStableId,
				pTitle,
				pSubtitle,
				Render,
				Out);
			UseDeclaredModuleContent(Ctx, Out);
		};

		switch(Id)
		{
		case EExModuleId::DummyMiniView:
			Add(Id, "ex:dummy_miniview", "Dummy Window", "Show a small view of the dummy", [pMenus, LineHeight, BodySize, LineSpacing, LabelWidth, ReadOnly](CUIRect &Content) { ex_card_catalog::ExCardRenderHook::RenderExHudDummyMiniViewContent(pMenus, Content, LineHeight, BodySize, LineSpacing, LabelWidth, g_Config.m_ExDummyMiniView != 0, ReadOnly); });
			return true;
		case EExModuleId::Coords:
			Add(Id, "ex:coords", "Show Coordinates", "Show coordinates above players", [pMenus, Metrics, LabelWidth, ReadOnly](CUIRect &Content) { ex_card_catalog::ExCardRenderHook::RenderExHudCoordsContent(pMenus, Content, Metrics, LabelWidth, ReadOnly); });
			return true;
		case EExModuleId::PlayerStats:
			Add(Id, "ex:map_progress", "Map progress", "Show map progress on the HUD", [pMenus, LineHeight, BodySize, LineSpacing, LabelWidth, ReadOnly](CUIRect &Content) { ex_card_catalog::ExCardRenderHook::RenderExHudPlayerStatsContent(pMenus, Content, LineHeight, BodySize, LineSpacing, LabelWidth, ReadOnly); });
			return true;
		case EExModuleId::InputOverlay:
			Add(Id, "ex:input_overlay", "Input overlay", "Input overlay display", [pMenus, Metrics, LabelWidth, ReadOnly](CUIRect &Content) { ex_card_catalog::ExCardRenderHook::RenderExHudInputOverlayContent(pMenus, Content, Metrics, LabelWidth, ReadOnly); });
			return true;
		case EExModuleId::HudNotifications:
			Add(Id, "ex:hud_notifications", "Notifications", "Show important server prompts and Echo messages as popups", [pMenus, Metrics, LabelWidth, ReadOnly](CUIRect &Content) {
				ex_card_catalog::ExCardRenderHook::RenderExHudNotificationsBasicContent(pMenus, Content, Metrics, LabelWidth, ReadOnly);
				// 高级内容自己按 m_ExHudNotificationsShowAdvanced 做显隐与过渡：这里无条件调用，
				// 收起动画才能播完，否则配置一变内容就凭空消失、高度直接塌掉。
				ex_card_catalog::ExCardRenderHook::RenderExHudNotificationsAdvancedContent(pMenus, Content, Metrics, LabelWidth, ReadOnly);
			});
			return true;
		case EExModuleId::DynamicIsland:
			Add(Id, "ex:dynamic_island", "Dynamic Island", "HUD island appearance settings", [pMenus, LineHeight, LineSpacing](CUIRect &Content) { ex_card_catalog::ExCardRenderHook::RenderExHudDynamicIslandContent(pMenus, Content, LineHeight, LineSpacing); });
			return true;
		case EExModuleId::Timers:
			Add(Id, "ex:timers", "Timers", "Configure hook and switch countdowns", [pMenus](CUIRect &Content) { ExCardRenderHook::RenderExHudTimersContent(pMenus, Content); });
			return true;
		case EExModuleId::Lyrics:
			Add(Id, "ex:lyrics", "Lyrics", "Configure the lyrics display", [pMenus, LineHeight, LineSpacing, ReadOnly](CUIRect &Content) { ex_card_catalog::ExCardRenderHook::RenderExHudLyricsContent(pMenus, Content, LineHeight, LineSpacing, ReadOnly); });
			return true;
		default:
			return false;
		}
	}
} // namespace ex_card_catalog

void CMenus::RenderExHudInputOverlayContent(CUIRect &Content, const SSettingsContentMetrics &Metrics, float LabelWidth, bool PrewarmOnly)
{
	CSettingsContentLayoutFlow Flow(Content);
	const auto DeclaredCheckbox = [&](CUIRect &, float Height, float Spacing, const void *pId, const char *pTextId, const char *pText, int *pValue) {
		CUIRect Row;
		// 行距由这一行自己声明（A 型），不再行后补 Space：与 HudContent 里的同名 helper 同一套写法。
		const bool Changed = Flow.Control(pTextId, Height, Row, Spacing) && RenderExHudCheckbox(Row, Height, 0.0f, pId, pTextId, pText, pValue);
		return Changed;
	};
	const float LineHeight = Metrics.m_LineHeight;
	const float BodySize = Metrics.m_BodySize;
	const float LineSpacing = Metrics.m_LineSpacing;
	DeclaredCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExInputOverlay, "Show inputs", Localize("Show inputs"), &g_Config.m_ExInputOverlay);
	const auto InputOverlayRows = SettingsDependentRows::Reveal("input-overlay", this, Flow, g_Config.m_ExInputOverlay);
	if(!InputOverlayRows)
		return;

	DeclaredCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExInputOverlayBongo, "Bongo Tee", Localize("Bongo Tee"), &g_Config.m_ExInputOverlayBongo);
	if(const auto SkinRows = SettingsDependentRows::Reveal("input-overlay-bongo-skin", this, Flow, g_Config.m_ExInputOverlayBongo))
	{
		CUIRect SkinRow, Label, Field;
		if(Flow.Control("exclient-input-overlay-bongo-skin", LineHeight, SkinRow, ui_token::settings::SubRowGap(LineSpacing)))
		{
			SplitSettingsControlRow(SkinRow, Metrics, &Label, &Field);
			RenderExHudLabel("exclient-input-overlay-bongo-skin", &Label, Localize("Skin"), BodySize);
			static CLineInput s_BongoSkin(g_Config.m_ExInputOverlayBongoSkin, sizeof(g_Config.m_ExInputOverlayBongoSkin));
			GameClient()->m_Tooltips.DoSettingsToolTipForConfig(&s_BongoSkin, &SkinRow, g_Config.m_ExInputOverlayBongoSkin, &Label);
			ui_widget::InputField(SettingsUiContext("settings_input_overlay_bongo_skin", Metrics.m_UiScale), &s_BongoSkin, Field, Localize("Follow Tee"), BodySize, nullptr, true);
		}
	}
	DeclaredCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExInputOverlayKeyCounts, "Show key press counts", Localize("Show key press counts"), &g_Config.m_ExInputOverlayKeyCounts);
	CUIRect ResetRow;
	if(Flow.Control("hud-input-overlay-reset-counts", LineHeight, ResetRow, ui_token::settings::RowGap(LineSpacing)))
	{
		static CButtonContainer s_ResetKeyCounts;
		if(DoSettingsButton_Menu(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_HUD, EXCLIENT_SETTINGS_TAB_HUD, &s_ResetKeyCounts, "hud-input-overlay-reset-counts", Localize("Reset key press counts"), 0, &ResetRow, Metrics) && !PrewarmOnly)
			GameClient()->m_InputOverlay.ResetKeyCounts();
	}

	float SectionReveal = 0.0f;
	if(!ex_card_catalog::ExCardRenderHook::PersonalizationReveal(this, Content, "ex:input_overlay", Metrics, &SectionReveal, PrewarmOnly || Ui()->RenderOnly()))
		return;
	const CSettingsContentRevealScope SectionRevealScope(Ui(), Flow, SectionReveal);

	CUIRect Row, LabelColumn, ControlColumn;
	auto RenderValue = [&](const char *pTextId, const char *pText, const void *pInputId, int *pValue, int MinValue, int MaxValue) {
		if(Flow.Control(pTextId, Metrics.m_LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		{
			SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
			RenderExHudLabel(pTextId, &LabelColumn, Localize(pText), BodySize);
			RenderExSettingsSliderWithValueInput(pInputId, ControlColumn, pValue, MinValue, MaxValue, "%", PrewarmOnly);
		}
	};
	static int s_ExInputOverlayScaleInputId;
	static int s_ExInputOverlayMouseScaleInputId;
	static int s_ExInputOverlayOpacityInputId;
	static int s_ExInputOverlayPosXInputId;
	static int s_ExInputOverlayPosYInputId;
	if(const auto BongoRows = SettingsDependentRows::Reveal("input-overlay-bongo", this, Flow, g_Config.m_ExInputOverlayBongo))
	{
		static int s_BongoScaleInputId;
		RenderValue("exclient-input-overlay-bongo-size", Localizable("Size"), &s_BongoScaleInputId, &g_Config.m_ExInputOverlayBongoScale, 1, 200);
	}
	if(const auto LayoutRows = SettingsDependentRows::Reveal("input-overlay-layout", this, Flow, !g_Config.m_ExInputOverlayBongo))
	{
		RenderValue("exclient-input-overlay-keyboard-size", Localizable("Keyboard size"), &s_ExInputOverlayScaleInputId, &g_Config.m_ExInputOverlayScale, 1, 200);
		RenderValue("exclient-input-overlay-mouse-size", Localizable("Mouse size"), &s_ExInputOverlayMouseScaleInputId, &g_Config.m_ExInputOverlayMouseScale, 1, 200);
	}
	RenderValue("exclient-input-overlay-opacity", Localizable("Opacity"), &s_ExInputOverlayOpacityInputId, &g_Config.m_ExInputOverlayOpacity, 0, 100);
	RenderValue("exclient-input-overlay-horizontal-position", Localizable("Horizontal position"), &s_ExInputOverlayPosXInputId, &g_Config.m_ExInputOverlayPosX, 0, 100);
	RenderValue("exclient-input-overlay-vertical-position", Localizable("Vertical position"), &s_ExInputOverlayPosYInputId, &g_Config.m_ExInputOverlayPosY, 0, 100);
	static int s_CountSize;
	RenderValue("exclient-input-overlay-count-size", Localizable("Key press count font size"), &s_CountSize, &g_Config.m_ExInputOverlayCountSize, 50, 200);
	static CButtonContainer s_CountColor;
	{
		CUIRect ColorRow;
		if(Flow.Control("hud-ExInputOverlayCountColor", Metrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(LineSpacing)))
		{
			DoLine_ColorPicker(&s_CountColor, Metrics, &ColorRow, Localize("Key press count color"), &g_Config.m_ExInputOverlayCountColor,
				color_cast<ColorRGBA>(ColorHSLA(DefaultConfig::ExInputOverlayCountColor, true)), false, nullptr, true, false);
		}
	}
	if(Flow.Control("exclient-input-overlay-count-label", CurrentSettingsContentMetrics().m_LineHeight, Row, ui_token::settings::RowGap(CurrentSettingsContentMetrics().m_LineSpacing)))
	{
		SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
		RenderExHudLabel("exclient-input-overlay-count-label", &LabelColumn, Localize("Key press count label"), BodySize);
		static CLineInput s_CountLabel(g_Config.m_ExInputOverlayCountLabel, sizeof(g_Config.m_ExInputOverlayCountLabel));
		ui_widget::InputField(SettingsUiContext("settings_input_overlay_count_label", Metrics.m_UiScale), &s_CountLabel, ControlColumn, "", BodySize, nullptr, true);
	}
	if(Flow.Control("hud-input-overlay-reset-appearance", Metrics.m_LineHeight, Row, ui_token::settings::ActionGap(LineSpacing)))
	{
		static CButtonContainer s_CountAppearanceReset;
		if(DoSettingsButton_Menu(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_HUD, EXCLIENT_SETTINGS_TAB_HUD, &s_CountAppearanceReset, "hud-input-overlay-reset-appearance", Localize("Reset count appearance"), 0, &Row, Metrics) && !PrewarmOnly && !Ui()->RenderOnly())
		{
			g_Config.m_ExInputOverlayCountColor = DefaultConfig::ExInputOverlayCountColor;
			g_Config.m_ExInputOverlayCountSize = DefaultConfig::ExInputOverlayCountSize;
			str_copy(g_Config.m_ExInputOverlayCountLabel, DefaultConfig::ExInputOverlayCountLabel);
		}
	}
}

void CMenus::RenderExHudPlayerStatsContent(CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	CSettingsContentLayoutFlow Flow(Content);
	const auto DeclaredCheckbox = [&](CUIRect &, float Height, float Spacing, const void *pId, const char *pTextId, const char *pText, int *pValue) {
		CUIRect Row;
		// 行距由这一行自己声明（A 型），不再行后补 Space：与 HudContent 里的同名 helper 同一套写法。
		const bool Changed = Flow.Control(pTextId, Height, Row, Spacing) && RenderExHudCheckbox(Row, Height, 0.0f, pId, pTextId, pText, pValue);
		return Changed;
	};
	DeclaredCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExPlayerStatsMapProgress, "Map progress bar", Localize("Map progress bar"), &g_Config.m_ExPlayerStatsMapProgress);
	if(const auto PlayerStatsMapProgressRevealScope = SettingsDependentRows::Reveal("player-stats-map-progress", this, Flow, g_Config.m_ExPlayerStatsMapProgress))
	{
		CUIRect LocationRow, LocationLabel, LocationControl;
		if(Flow.Control("exclient-map-progress-location", LineHeight, LocationRow))
		{
			SplitSettingsControlRow(LocationRow, CurrentSettingsContentMetrics(), &LocationLabel, &LocationControl);
			RenderExHudLabel("exclient-map-progress-location", &LocationLabel, Localize("Progress bar location"), BodySize);
			static CUi::SDropDownState s_MapProgressLocation;
			static CScrollRegion s_MapProgressLocationScroll;
			const char *apLocations[] = {Localize("Standalone"), Localize("Dynamic Island")};
			s_MapProgressLocation.m_SelectionPopupContext.m_pScrollRegion = &s_MapProgressLocationScroll;
			const int Selection = DoSettingsDropDown(&LocationControl, g_Config.m_ExPlayerStatsMapProgressStyle == 2 ? 1 : 0,
				apLocations, std::size(apLocations), s_MapProgressLocation, {}, &g_Config.m_ExPlayerStatsMapProgressStyle, nullptr, &LocationRow);
			if(!PrewarmOnly && !Ui()->RenderOnly())
				g_Config.m_ExPlayerStatsMapProgressStyle = Selection == 1 ? 2 : 0;
		}
		Flow.Space(ui_token::settings::RowGap(LineSpacing));

		{
			static CButtonContainer s_MapProgressColorId;
			{
				CUIRect ColorRow;
				if(Flow.Control("hud-ExPlayerStatsMapProgressColor", CurrentSettingsContentMetrics().m_ButtonHeight, ColorRow))
				{
					DoLine_ColorPicker(&s_MapProgressColorId, CurrentSettingsContentMetrics(), &ColorRow, Localize("Progress bar color"), &g_Config.m_ExPlayerStatsMapProgressColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ExPlayerStatsMapProgressColor, true)), false, nullptr, true);
				}
				Flow.Space(ui_token::settings::RowGap(CurrentSettingsContentMetrics().m_LineSpacing));
			}
		}
		if(const auto StandaloneProgressRows = SettingsDependentRows::Reveal("standalone-progress", this, Flow, g_Config.m_ExPlayerStatsMapProgressStyle == 0))
		{
			CUIRect Row, LabelColumn, ControlColumn;
			auto RenderValue = [&](const char *pTextId, const char *pText, const void *pInputId, int *pValue, int MinValue, int MaxValue, const char *pSuffix = "") {
				if(Flow.Control(pTextId, CurrentSettingsContentMetrics().m_LineHeight, Row))
				{
					SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
					RenderExHudLabel(pTextId, &LabelColumn, Localize(pText), BodySize);
					RenderExSettingsSliderWithValueInput(pInputId, ControlColumn, pValue, MinValue, MaxValue, pSuffix, PrewarmOnly);
				}
				Flow.Space(ui_token::settings::RowGap(LineSpacing));
			};
			static int s_ExPlayerStatsMapProgressWidthInputId;
			static int s_ExPlayerStatsMapProgressHeightInputId;
			static int s_ExPlayerStatsMapProgressPosXInputId;
			static int s_ExPlayerStatsMapProgressPosYInputId;
			RenderValue("exclient-player-data-progress-bar-width", Localizable("Progress bar width"), &s_ExPlayerStatsMapProgressWidthInputId, &g_Config.m_ExPlayerStatsMapProgressWidth, 10, 80);
			RenderValue("exclient-player-data-progress-bar-height", Localizable("Progress bar height"), &s_ExPlayerStatsMapProgressHeightInputId, &g_Config.m_ExPlayerStatsMapProgressHeight, 6, 30);
			RenderValue("exclient-player-data-horizontal-position", Localizable("Horizontal position"), &s_ExPlayerStatsMapProgressPosXInputId, &g_Config.m_ExPlayerStatsMapProgressPosX, 0, 100, "%");
			RenderValue("exclient-player-data-vertical-position", Localizable("Vertical position"), &s_ExPlayerStatsMapProgressPosYInputId, &g_Config.m_ExPlayerStatsMapProgressPosY, 0, 100, "%");
		}
		DeclaredCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExPlayerStatsMapProgressDbgRoute, "Show dotted map route debug", Localize("Show dotted map route debug"), &g_Config.m_ExPlayerStatsMapProgressDbgRoute);
	}
}
