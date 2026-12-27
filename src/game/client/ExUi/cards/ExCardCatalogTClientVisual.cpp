#include <game/client/components/tclient/draw_room.h>
#include <base/log.h>
#include <base/math.h>
#include <base/perf_timer.h>
#include <base/str.h>
#include <base/system.h>
#include <base/types.h>

#include <engine/engine.h>
#include <engine/graphics.h>
#include <engine/http.h>
#include <engine/image.h>
#include <engine/keys.h>
#include <engine/serverbrowser.h>
#include <engine/shared/config.h>
#include <engine/shared/config_tags.h>
#include <engine/shared/jobs.h>
#include <engine/shared/json.h>
#include <engine/shared/localization.h>
#include <engine/storage.h>
#include <engine/textrender.h>
#include <engine/warning.h>

#include <game/client/ExUi/ExCardOrderModel.h>
#include <game/client/ExUi/ExCardRegistry.h>
#include <game/client/ExUi/ExDropdown.h>
#include <game/client/ExUi/SecondaryPanel.h>
#include <game/client/ExUi/SettingsCard.h>
#include <game/client/ExUi/SettingsContentLayout.h>
#include <game/client/ExUi/SettingsFontSelection.h>
#include <game/client/ExUi/SettingsPageLayout.h>
#include <game/client/ExUi/SettingsPersonalization.h>
#include <game/client/ExUi/SettingsRowReveal.h>
#include <game/client/ExUi/UiForms.h>
#include <game/client/ExUi/UiNavigation.h>
#include <game/client/ExUi/UiSurface.h>
#include <game/client/ExUi/cards/ExCardCatalog.h>
#include <game/client/ExUi/cards/ExCardCatalogTClientInternal.h>
#include <game/client/animstate.h>
#include <game/client/components/binds.h>
#include <game/client/components/chat.h>
#include <game/client/components/countryflags.h>
#include <game/client/components/menu_background.h>
#include <game/client/components/menus.h>
#include <game/client/components/exclient/font_download_storage.h>
#include <game/client/components/exclient/perf_logging.h>
#include <game/client/components/section_loader.h>
#include <game/client/components/skins.h>
#include <game/client/components/tclient/bindwheel.h>
#include <game/client/components/tclient/trails.h>
#include <game/client/gameclient.h>
#include <game/client/ex_icon.h>
#include <game/client/render.h>
#include <game/client/skin.h>
#include <game/client/ui.h>
#include <game/client/ui_listbox.h>
#include <game/client/ui_scrollregion.h>
#include <game/localization.h>
#include <game/map/ex_outline_gradient_render.h>
#include <game/map/ex_outline_palette.h>

#include <SDL3/SDL_audio.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

using namespace FontIcons;
using namespace ex_tclient_cards;

float CMenus::LayoutTClientVisualEffectsCard(const ex_card_catalog::SExCardBuildContext &Ctx, CUIRect &Content, bool Render)
{
	const CTClientCardMetricsScope CardMetrics(Ctx.m_Metrics);
	const float StartY = Content.y;
	std::vector<SSettingsContentRowDeclaration> vRows;
	std::optional<CSettingsContentLayoutScope> MeasureScope;
	if(!Render && CSettingsContentLayoutScope::Current() == nullptr)
		MeasureScope.emplace(vRows);
	CSettingsContentLayoutFlow Flow(Content);
	CUIRect Row;
	const auto &ContentMetrics = Ctx.m_Metrics;
	const float RadioHeight = ResolveSettingsRadioRowLayout(Content, 3, ContentMetrics).m_Height;
	if(Flow.Control("tiny-tee-mode", RadioHeight, Row, RowSpacing))
	{
		int Value = g_Config.m_ExTinyTees ? (g_Config.m_ExTinyTeesOthers ? 2 : 1) : 0;
		if(DoSettingsLine_RadioMenu(SETTINGS_TEE, TEE_TAB_EFFECTS, TEE_TAB_EFFECTS, Row, "tclient-smaller-tees-label", Localize("Smaller tees"), s_vTinyTeeModeButtons, {"tclient-smaller-tees-none", "tclient-smaller-tees-self", "tclient-smaller-tees-all"}, {Localize("None"), Localize("Self"), Localize("All")}, {0, 1, 2}, Value, ContentMetrics, nullptr, &g_Config.m_ExTinyTees, &g_Config.m_ExTinyTeesOthers))
		{
			if(Flow.Input() && !Ui()->RenderOnly())
			{
				g_Config.m_ExTinyTees = Value > 0 ? 1 : 0;
				g_Config.m_ExTinyTeesOthers = Value > 1 ? 1 : 0;
			}
		}
	}
	// 开关驱动的参数行：高度按进度长出来、下面的行跟着让位，开/关都不再硬跳。
	if(const auto TinyTeeSizeRows = SettingsDependentRows::Reveal("tiny-tee-size", this, Flow, g_Config.m_ExTinyTees > 0))
	{
		if(Flow.Control("tiny-tee-size", LineSize, Row, RowSpacing))
		{
			DoSettingsScrollbarOption(SETTINGS_TEE, TEE_TAB_EFFECTS, TEE_TAB_EFFECTS, "tclient-tiny-tee-size", &g_Config.m_ExTinyTeeSize, &g_Config.m_ExTinyTeeSize, &Row, Localize("Tiny Tee Size"), 85, 115);
		}
	}
	if(Flow.Control("fake-ctf-flags", RadioHeight, Row, RowSpacing))
	{
		static std::vector<CButtonContainer> s_vButtonContainers = {{}, {}, {}};
		int Value = g_Config.m_ExFakeCtfFlags;
		if(DoSettingsLine_RadioMenu(SETTINGS_TEE, TEE_TAB_EFFECTS, TEE_TAB_EFFECTS, Row, "tclient-fake-ctf-flags-label", Localize("Fake CTF flags"), s_vButtonContainers, {"tclient-fake-ctf-flags-none", "tclient-fake-ctf-flags-red", "tclient-fake-ctf-flags-blue"}, {Localize("None"), Localize("Red"), Localize("Blue")}, {0, 1, 2}, Value, ContentMetrics, nullptr, &g_Config.m_ExFakeCtfFlags))
		{
			if(Flow.Input() && !Ui()->RenderOnly())
				g_Config.m_ExFakeCtfFlags = Value;
		}
	}
	// Q 弹 Tee 开关放在基础项最后一行：平时只占一个开关，打开后直接展开三项细调，不再经过“个性调整”折叠。
	if(Flow.Control("jelly-toggle", LineSize, Row, RowSpacing))
	{
		DoSettingsButton_CheckBoxAutoVMarginAndSet(SETTINGS_TEE, TEE_TAB_EFFECTS, &g_Config.m_ExJellyTee, "tclient-enable-jelly-tee", Localize("Enable Jelly Tee"), &g_Config.m_ExJellyTee, &Row, LineSize, 0.0f, CurrentSettingsContentMetrics().m_BodySize);
	}
	if(const auto JellyRows = SettingsDependentRows::Reveal("jelly-detail", this, Flow, g_Config.m_ExJellyTee != 0))
	{
		if(Flow.Control("jelly-others", LineSize, Row, ui_token::settings::row::SUB.m_Spacing))
		{
			DoSettingsButton_CheckBoxAutoVMarginAndSet(SETTINGS_TEE, TEE_TAB_EFFECTS, &g_Config.m_ExJellyTeeOthers, "tclient-jelly-others", Localize("Jelly others"), &g_Config.m_ExJellyTeeOthers, &Row, LineSize, 0.0f, CurrentSettingsContentMetrics().m_BodySize);
		}
		if(Flow.Control("jelly-strength", LineSize, Row, ui_token::settings::row::SUB.m_Spacing))
		{
			DoSettingsScrollbarOption(SETTINGS_TEE, TEE_TAB_EFFECTS, TEE_TAB_EFFECTS, "tclient-jelly-strength", &g_Config.m_ExJellyTeeStrength, &g_Config.m_ExJellyTeeStrength, &Row, Localize("Jelly strength"), 0, 1000);
		}
		if(Flow.Control("jelly-duration", LineSize, Row, ui_token::settings::row::SUB.m_Spacing))
		{
			DoSettingsScrollbarOption(SETTINGS_TEE, TEE_TAB_EFFECTS, TEE_TAB_EFFECTS, "tclient-jelly-duration", &g_Config.m_ExJellyTeeDuration, &g_Config.m_ExJellyTeeDuration, &Row, Localize("Jelly duration"), 1, 500);
		}
	}
	if(MeasureScope)
	{
		CSettingsContentLayoutCache Cache;
		return Cache.Resolve(vRows, Content.w, 0, {})->Height();
	}
	return Content.y - StartY;
}

float CMenus::LayoutTClientPlayerIndicatorCard(const ex_card_catalog::SExCardBuildContext &Ctx, CUIRect &Content, bool Render)
{
	const CTClientCardMetricsScope CardMetrics(Ctx.m_Metrics);
	const float StartY = Content.y;
	std::vector<SSettingsContentRowDeclaration> vRows;
	std::optional<CSettingsContentLayoutScope> MeasureScope;
	if(!Render && CSettingsContentLayoutScope::Current() == nullptr)
		MeasureScope.emplace(vRows);
	CSettingsContentLayoutFlow Flow(Content);
	CUIRect Row;
	if(Flow.Control("enabled", LineSize, Row, RowSpacing))
	{
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExPlayerIndicator, "tclient-player-indicator-enabled", Localize("Show any enabled Indicators"), &g_Config.m_ExPlayerIndicator, &Row, LineSize);
	}
	if(Flow.Control("hide-visible", LineSize, Row, RowSpacing))
	{
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExIndicatorHideVisible, "tclient-indicator-hide-visible", Localize("Hide indicator for tees on your screen"), &g_Config.m_ExIndicatorHideVisible, &Row, LineSize);
	}
	if(Flow.Control("freeze-only", LineSize, Row, RowSpacing))
	{
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExPlayerIndicatorFreeze, "tclient-player-indicator-freeze-only", Localize("Show only freeze Players"), &g_Config.m_ExPlayerIndicatorFreeze, &Row, LineSize);
	}
	if(Flow.Control("team-only", LineSize, Row, RowSpacing))
	{
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExIndicatorTeamOnly, "tclient-indicator-team-only", Localize("Only show after joining a team"), &g_Config.m_ExIndicatorTeamOnly, &Row, LineSize);
	}
	if(Flow.Control("tees", LineSize, Row, RowSpacing))
	{
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExIndicatorTees, "tclient-indicator-tees", Localize("Render tiny tees instead of circles"), &g_Config.m_ExIndicatorTees, &Row, LineSize);
	}
	if(Flow.Control("warlist", LineSize, Row, RowSpacing))
	{
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExWarListIndicator, "tclient-warlist-indicator", Localize("Use warlist groups for indicator"), &g_Config.m_ExWarListIndicator, &Row, LineSize);
	}
	float SectionReveal = 0.0f;
	if(ex_card_catalog::ExCardRenderHook::PersonalizationReveal(this, Content, "tclient:player-indicator", Ctx.m_Metrics, &SectionReveal, Ctx.m_ReadOnly))
	{
		const CSettingsContentRevealScope SectionRevealScope(Ui(), Flow, SectionReveal);
		if(Flow.Control("radius", LineSize, Row, RowSpacing))
		{
			DoSettingsScrollbarOption(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, "tclient-indicator-radius", &g_Config.m_ExIndicatorRadius, &g_Config.m_ExIndicatorRadius, &Row, Localize("Indicator size"), 1, 16);
		}
		if(Flow.Control("opacity", LineSize, Row, RowSpacing))
		{
			DoSettingsScrollbarOption(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, "tclient-indicator-opacity", &g_Config.m_ExIndicatorOpacity, &g_Config.m_ExIndicatorOpacity, &Row, Localize("Indicator opacity"), 0, 100);
		}
		if(Flow.Control("variable-distance", LineSize, Row, RowSpacing))
		{
			DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExIndicatorVariableDistance, "tclient-indicator-variable-distance", Localize("Change indicator offset based on distance to other tees"), &g_Config.m_ExIndicatorVariableDistance, &Row, LineSize);
		}
		// 固定偏移与跟随距离共用同一个 offset 行：行 id、控件和取值范围都不变，只有文案随模式切换。
		// 不能按 if/else 各声明一份——交叉过渡时同一个行 id 会出现两行、在同一位置叠起来；
		// 跟随距离多出来的两个参数行走条件行展开，收起时整块不声明。
		const bool IndicatorVariableDistance = g_Config.m_ExIndicatorVariableDistance != 0;
		if(Flow.Control("offset", LineSize, Row, RowSpacing))
		{
			DoSettingsScrollbarOption(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, "tclient-indicator-offset", &g_Config.m_ExIndicatorOffset, &g_Config.m_ExIndicatorOffset, &Row, IndicatorVariableDistance ? Localize("Indicator min offset") : Localize("Indicator offset"), 16, 200);
		}
		if(const auto IndicatorVariableDistanceRows = SettingsDependentRows::Reveal("indicator-variable-distance", this, Flow, IndicatorVariableDistance))
		{
			if(Flow.Control("max-offset", LineSize, Row, RowSpacing))
			{
				DoSettingsScrollbarOption(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, "tclient-indicator-offset-max", &g_Config.m_ExIndicatorOffsetMax, &g_Config.m_ExIndicatorOffsetMax, &Row, Localize("Indicator max offset"), 16, 200);
			}
			if(Flow.Control("max-distance", LineSize, Row, RowSpacing))
			{
				DoSettingsScrollbarOption(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, "tclient-indicator-max-distance", &g_Config.m_ExIndicatorMaxDistance, &g_Config.m_ExIndicatorMaxDistance, &Row, Localize("Indicator max distance"), 500, 7000);
			}
		}
		if(const auto WarListIndicatorRows = SettingsDependentRows::Reveal("warlist-indicator", this, Flow, g_Config.m_ExWarListIndicator))
		{
			if(Flow.Control("warlist-colors", LineSize, Row, RowSpacing))
			{
				DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExWarListIndicatorColors, "tclient-warlist-indicator-colors", Localize("Use warlist colors instead of regular colors"), &g_Config.m_ExWarListIndicatorColors, &Row, LineSize);
			}
			if(Flow.Control("warlist-all", LineSize, Row, RowSpacing))
			{
				DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExWarListIndicatorAll, "tclient-warlist-indicator-all", Localize("Show all warlist groups"), &g_Config.m_ExWarListIndicatorAll, &Row, LineSize);
			}
			const auto &WarList = GameClient()->m_WarList;
			if(const auto *pEnemy = PlacePlayerIndicatorWarGroupRow(Flow, Row, WarList, WARLIST_BUILTIN_GROUP_ENEMY, "warlist-enemy", LineSize, RowSpacing))
			{
				char aBuf[128];
				str_format(aBuf, sizeof(aBuf), Localize("Show %s group"), pEnemy->m_aWarName);
				DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExWarListIndicatorEnemy, "tclient-warlist-indicator-enemy", aBuf, &g_Config.m_ExWarListIndicatorEnemy, &Row, LineSize);
			}
			if(const auto *pTeam = PlacePlayerIndicatorWarGroupRow(Flow, Row, WarList, WARLIST_BUILTIN_GROUP_TEAM, "warlist-team", LineSize, RowSpacing))
			{
				char aBuf[128];
				str_format(aBuf, sizeof(aBuf), Localize("Show %s group"), pTeam->m_aWarName);
				DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExWarListIndicatorTeam, "tclient-warlist-indicator-team", aBuf, &g_Config.m_ExWarListIndicatorTeam, &Row, LineSize);
			}
		}
		if(!g_Config.m_ExWarListIndicatorColors || !g_Config.m_ExWarListIndicator)
		{
			if(Flow.Control("alive-color", LineSize, Row, RowSpacing))
			{
				static CButtonContainer s_IndicatorAliveColorId;
				DoLine_ColorPicker(&s_IndicatorAliveColorId, CurrentSettingsContentMetrics(), &Row, Localize("Indicator alive color"), &g_Config.m_ExIndicatorAlive, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ExIndicatorAlive)), false);
			}
			if(Flow.Control("freeze-color", LineSize, Row, RowSpacing))
			{
				static CButtonContainer s_IndicatorDeadColorId;
				DoLine_ColorPicker(&s_IndicatorDeadColorId, CurrentSettingsContentMetrics(), &Row, Localize("Indicator in freeze color"), &g_Config.m_ExIndicatorFreeze, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ExIndicatorFreeze)), false);
			}
			if(Flow.Control("saved-color", LineSize, Row, RowSpacing))
			{
				static CButtonContainer s_IndicatorSavedColorId;
				DoLine_ColorPicker(&s_IndicatorSavedColorId, CurrentSettingsContentMetrics(), &Row, Localize("Indicator safe color"), &g_Config.m_ExIndicatorSaved, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ExIndicatorSaved)), false);
			}
		}
	}
	if(MeasureScope)
	{
		CSettingsContentLayoutCache Cache;
		return Cache.Resolve(vRows, Content.w, 0, {})->Height();
	}
	return Content.y - StartY;
}

float CMenus::LayoutTClientTeeStatusBarCard(const ex_card_catalog::SExCardBuildContext &Ctx, CUIRect &Content, bool Render)
{
	const CTClientCardMetricsScope CardMetrics(Ctx.m_Metrics);
	const float StartY = Content.y;
	std::vector<SSettingsContentRowDeclaration> vRows;
	std::optional<CSettingsContentLayoutScope> MeasureScope;
	if(!Render && CSettingsContentLayoutScope::Current() == nullptr)
		MeasureScope.emplace(vRows);
	CSettingsContentLayoutFlow Flow(Content);
	CUIRect Row;
	if(Flow.Control("show-frozen-hud", LineSize, Row, RowSpacing))
	{
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExShowFrozenHud, "tclient-show-frozen-hud", Localize("Show tee status bar"), &g_Config.m_ExShowFrozenHud, &Row, LineSize);
	}
	if(Flow.Control("frozen-hud-skins", LineSize, Row, RowSpacing))
	{
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExShowFrozenHudSkins, "tclient-frozen-hud-skins", Localize("Use custom skins instead of the ninja tee"), &g_Config.m_ExShowFrozenHudSkins, &Row, LineSize);
	}
	if(Flow.Control("frozen-hud-team-only", LineSize, Row, RowSpacing))
	{
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExFrozenHudTeamOnly, "tclient-frozen-hud-team-only", Localize("Only show after joining a team"), &g_Config.m_ExFrozenHudTeamOnly, &Row, LineSize);
	}
	if(Flow.Control("show-frozen-text", LineSize, Row, RowSpacing))
	{
		if(DoTClientSettingsButton_CheckBox(&g_Config.m_ExShowFrozenText, "tclient-show-frozen-text", Localize("Show the number of tees still alive"), g_Config.m_ExShowFrozenText >= 1, &Row))
		{
			if(Flow.Input() && !Ui()->RenderOnly())
				g_Config.m_ExShowFrozenText = g_Config.m_ExShowFrozenText >= 1 ? 0 : 1;
		}
	}
	if(const auto ShowFrozenCountRows = SettingsDependentRows::Reveal("show-frozen-count", this, Flow, g_Config.m_ExShowFrozenText))
	{
		if(Flow.Control("show-frozen-count", LineSize, Row, RowSpacing))
		{
			GameClient()->m_Tooltips.DoSettingsToolTipForConfig(&s_CountFrozenText, &Row, &g_Config.m_ExShowFrozenText);
			if(DoTClientSettingsButton_CheckBox(&s_CountFrozenText, "tclient-show-frozen-count-text", Localize("Show the number of frozen tees"), g_Config.m_ExShowFrozenText == 2, &Row))
			{
				if(Flow.Input() && !Ui()->RenderOnly())
					g_Config.m_ExShowFrozenText = g_Config.m_ExShowFrozenText != 2 ? 2 : 1;
			}
		}
	}
	if(Flow.Control("frozen-max-rows", LineSize, Row, RowSpacing))
	{
		DoSettingsScrollbarOption(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, "tclient-frozen-max-rows", &g_Config.m_ExFrozenMaxRows, &g_Config.m_ExFrozenMaxRows, &Row, Localize("Maximum rows"), 1, 6);
	}
	if(Flow.Control("frozen-hud-tee-size", LineSize, Row, RowSpacing))
	{
		DoSettingsScrollbarOption(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, "tclient-frozen-hud-tee-size", &g_Config.m_ExFrozenHudTeeSize, &g_Config.m_ExFrozenHudTeeSize, &Row, Localize("Tee size"), 8, 27);
	}
	if(MeasureScope)
	{
		CSettingsContentLayoutCache Cache;
		return Cache.Resolve(vRows, Content.w, 0, {})->Height();
	}
	return Content.y - StartY;
}

float CMenus::LayoutTClientTileOutlinesCard(const ex_card_catalog::SExCardBuildContext &Ctx, CUIRect &Content, bool Render)
{
	const CTClientCardMetricsScope CardMetrics(Ctx.m_Metrics);
	const float StartY = Content.y;
	std::vector<SSettingsContentRowDeclaration> vRows;
	std::optional<CSettingsContentLayoutScope> MeasureScope;
	if(!Render && CSettingsContentLayoutScope::Current() == nullptr)
		MeasureScope.emplace(vRows);
	CSettingsContentLayoutFlow Flow(Content);
	const SSettingsContentMetrics Metrics = Ctx.m_Metrics;
	const float RowHeight = Metrics.m_LineHeight;
	const float RowGapPx = Metrics.m_LineSpacing;
	const float BodySize = Metrics.m_BodySize;
	CUIRect Row;
	if(Flow.Control("overlay-entities", RowHeight, Row, ui_token::settings::RowGap(RowGapPx)))
		DoSettingsScrollbarOption(SETTINGS_APPEARANCE, APPEARANCE_TAB_ENTITY, "overlay-entities", &g_Config.m_ClOverlayEntities, &g_Config.m_ClOverlayEntities, &Row, Localize("Overlay entities"), 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
	if(Flow.Control("entity-rounding", RowHeight, Row, ui_token::settings::RowGap(RowGapPx)))
		DoSettingsScrollbarOption(SETTINGS_APPEARANCE, APPEARANCE_TAB_ENTITY, "entity-rounding", &g_Config.m_ExEntitiesRounding, &g_Config.m_ExEntitiesRounding, &Row, Localize("Tile rounding"), 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
	if(Flow.Control("entity-rounding-mode", Metrics.m_ButtonHeight, Row, ui_token::settings::RowGap(RowGapPx)))
	{
		static CButtonContainer s_aModes[3];
		const char *apModes[] = {Localize("Outer corners"), Localize("Inner corners"), Localize("All corners")};
		const int Mode = DoSegmentedChoice(s_aModes, apModes, 3, g_Config.m_ExEntitiesRoundingMode, Row, ui_token::radius::BASE, nullptr, BodySize);
		if(Flow.Input() && !Ctx.m_ReadOnly && Mode >= 0 && Mode < 3)
			g_Config.m_ExEntitiesRoundingMode = Mode;
	}
	if(Flow.Control("outline-enabled", RowHeight, Row, ui_token::settings::RowGap(RowGapPx)))
	{
		DoSettingsButton_CheckBoxAutoVMarginAndSet(SETTINGS_APPEARANCE, APPEARANCE_TAB_ENTITY, &g_Config.m_ExOutline, "tclient-outline-enabled", Localize("Show all enabled outlines"), &g_Config.m_ExOutline, &Row, RowHeight, 0.0f, BodySize);
	}
	if(Flow.Control("outline-entities", RowHeight, Row, ui_token::settings::RowGap(RowGapPx)))
	{
		DoSettingsButton_CheckBoxAutoVMarginAndSet(SETTINGS_APPEARANCE, APPEARANCE_TAB_ENTITY, &g_Config.m_ExOutlineEntities, "tclient-outline-entities", Localize("Only show outlines in the entities layer"), &g_Config.m_ExOutlineEntities, &Row, RowHeight, 0.0f, BodySize);
	}
	// 开启类型后用整行调色板。关闭时仍可从主行查看和修改首色。
	static CButtonContainer s_aOutlineResetButtons[(int)ex_outline::EType::COUNT];
	const auto OutlineType = [&](ex_outline::EType Type, const char *pId, const char *pName, int &Enabled, int &Width, unsigned ColorDefault) {
		const auto Palette = ex_outline::PaletteConfig(Type);
		const int Index = (int)Type;
		const bool CanEdit = Flow.Input() && !Ctx.m_ReadOnly;
		CUiScopedPointerInputSuppression SuppressPointer(Ui(), !CanEdit);
		CUIRect TypeRow;
		if(Flow.Control(pId, Metrics.m_ButtonHeight, TypeRow, ui_token::settings::row::PRIMARY.m_Spacing))
		{
			// 色块与重置按钮复用颜色行组件几何：两者都是行高正方形，和其他颜色行同一套 Token。
			const SSettingsColorRowLayout TypeLayout = ResolveSettingsColorRowLayout(TypeRow, Metrics, false, false);
			const int Checked = Enabled != 0;
			CUIRect Label = TypeLayout.m_LabelRect;
			if(DoSettingsButton_CheckBox(SETTINGS_APPEARANCE, APPEARANCE_TAB_ENTITY, &Enabled, pId, pName, Checked, &Label) && CanEdit)
				Enabled ^= 1;
			DoButton_ColorPicker(&TypeLayout.m_ColorButtonRect, Palette.m_apColors[0], true, true);
			if(Ui()->DoButton_ExIcon(&s_aOutlineResetButtons[Index], EExIcon::ARROW_ROTATE_RIGHT, FONT_ICON_ARROW_ROTATE_RIGHT, 0, &TypeLayout.m_ResetButtonRect, IGraphics::CORNER_ALL) && CanEdit)
			{
				for(auto *pColor : Palette.m_apColors)
				{
					if(m_ColorPickerPopupContext.m_pHslaColor == pColor)
						Ui()->ClosePopupMenu(&m_ColorPickerPopupContext);
					*pColor = ColorDefault;
				}
				Palette.m_Count = 1;
			}
			GameClient()->m_Tooltips.DoToolTip(&s_aOutlineResetButtons[Index], &TypeLayout.m_ResetButtonRect, Localize("Reset"));
		}
		const auto RevealRows = SettingsDependentRows::Reveal(pId, this, Flow, Enabled != 0);
		if(!RevealRows)
			return;
		// 参数行缩进一级，标签带类型前缀：一屏里出现多组「宽度」时仍能对上号。
		const std::string WidthId = std::string(pId) + "-width";
		char aWidthLabel[128];
		str_format(aWidthLabel, sizeof(aWidthLabel), "%s · %s", pName, Localize("Width", "Outlines"));
		if(Flow.Control(WidthId.c_str(), RowHeight, TypeRow, ui_token::settings::row::SUB.m_Spacing))
		{
			TypeRow.h = RowHeight;
			DoSettingsScrollbarOption(SETTINGS_APPEARANCE, APPEARANCE_TAB_ENTITY, WidthId.c_str(), &Width, &Width, &TypeRow, aWidthLabel, 1, 16);
		}
	};
	// 每个图块种类一行、各自开关/宽度/颜色：可钩与不可钩墙体分开，冻结与深度冻结、
	// 解冻与深度解冻也分开，不用再靠“某类型 · 深度颜色”这种隐藏子项。
	// 类型开关是这张卡的主功能，必须直接可见，不能再收进“个性调整”折叠行。
	OutlineType(ex_outline::EType::SOLID, "solid", Localize("Hookable tiles"), g_Config.m_ExOutlineSolid, g_Config.m_ExOutlineWidthSolid, DefaultConfig::ExOutlineColorSolid);
	OutlineType(ex_outline::EType::NOHOOK, "nohook", Localize("Unhookable tiles"), g_Config.m_ExOutlineNoHook, g_Config.m_ExOutlineWidthNoHook, DefaultConfig::ExOutlineColorNoHook);
	OutlineType(ex_outline::EType::FREEZE, "freeze", Localize("Freeze"), g_Config.m_ExOutlineFreeze, g_Config.m_ExOutlineWidthFreeze, DefaultConfig::ExOutlineColorFreeze);
	OutlineType(ex_outline::EType::DEEP_FREEZE, "deep-freeze", Localize("Deep freeze"), g_Config.m_ExOutlineDeepFreeze, g_Config.m_ExOutlineWidthDeepFreeze, DefaultConfig::ExOutlineColorDeepFreeze);
	OutlineType(ex_outline::EType::UNFREEZE, "unfreeze", Localize("Unfreeze"), g_Config.m_ExOutlineUnfreeze, g_Config.m_ExOutlineWidthUnfreeze, DefaultConfig::ExOutlineColorUnfreeze);
	OutlineType(ex_outline::EType::DEEP_UNFREEZE, "deep-unfreeze", Localize("Deep unfreeze"), g_Config.m_ExOutlineDeepUnfreeze, g_Config.m_ExOutlineWidthDeepUnfreeze, DefaultConfig::ExOutlineColorDeepUnfreeze);
	OutlineType(ex_outline::EType::KILL, "kill", Localize("Kill"), g_Config.m_ExOutlineKill, g_Config.m_ExOutlineWidthKill, DefaultConfig::ExOutlineColorKill);
	OutlineType(ex_outline::EType::TELE, "tele", Localize("Tele"), g_Config.m_ExOutlineTele, g_Config.m_ExOutlineWidthTele, DefaultConfig::ExOutlineColorTele);
	if(MeasureScope)
	{
		CSettingsContentLayoutCache Cache;
		return Cache.Resolve(vRows, Content.w, 0, {})->Height();
	}
	return Content.y - StartY;
}

float CMenus::LayoutTClientGhostToolsCard(const ex_card_catalog::SExCardBuildContext &Ctx, CUIRect &Content, bool Render)
{
	const CTClientCardMetricsScope CardMetrics(Ctx.m_Metrics);
	const float StartY = Content.y;
	std::vector<SSettingsContentRowDeclaration> vRows;
	std::optional<CSettingsContentLayoutScope> MeasureScope;
	if(!Render && CSettingsContentLayoutScope::Current() == nullptr)
		MeasureScope.emplace(vRows);
	CSettingsContentLayoutFlow Flow(Content);
	CUIRect Row;
	if(Flow.Control("show-others-ghosts", LineSize, Row, RowSpacing))
	{
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExShowOthersGhosts, "tclient-show-others-ghosts", Localize("Show unpredicted ghosts for other players"), &g_Config.m_ExShowOthersGhosts, &Row, LineSize);
	}
	if(Flow.Control("swap-ghosts", LineSize, Row, RowSpacing))
	{
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExSwapGhosts, "tclient-swap-ghosts", Localize("Swap ghosts with regular players"), &g_Config.m_ExSwapGhosts, &Row, LineSize);
	}
	if(Flow.Control("hide-frozen-ghosts", LineSize, Row, RowSpacing))
	{
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExHideFrozenGhosts, "tclient-hide-frozen-ghosts", Localize("Hide ghosts of frozen players"), &g_Config.m_ExHideFrozenGhosts, &Row, LineSize);
	}
	if(Flow.Control("ghost-replay-feedback", LineSize, Row, RowSpacing))
	{
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExGhostViewFeedback, "tclient-ghost-replay-feedback", Localize("Replay ghost sounds and effects"), &g_Config.m_ExGhostViewFeedback, &Row, LineSize);
	}
	if(Flow.Control("render-ghost-as-circle", LineSize, Row, RowSpacing))
	{
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExRenderGhostAsCircle, "tclient-render-ghost-as-circle", Localize("Render ghosts as circles"), &g_Config.m_ExRenderGhostAsCircle, &Row, LineSize);
	}
	if(Flow.Control("toggle-ghost-key", LineSize, Row, RowSpacing))
	{
		static CButtonContainer s_ReaderButtonGhost, s_ClearButtonGhost;
		DoLine_KeyReader(Row, s_ReaderButtonGhost, s_ClearButtonGhost, Localize("Toggle ghost key"), "toggle ex_show_others_ghosts 0 1");
	}
	if(Flow.Control("predicted-ghost-opacity", LineSize, Row, RowSpacing))
	{
		DoSettingsScrollbarOption(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, "tclient-predicted-ghost-opacity", &g_Config.m_ExPredGhostsAlpha, &g_Config.m_ExPredGhostsAlpha, &Row, Localize("Predicted ghost opacity"), 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
	}
	if(Flow.Control("unpredicted-ghost-opacity", LineSize, Row, RowSpacing))
	{
		DoSettingsScrollbarOption(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, "tclient-unpredicted-ghost-opacity", &g_Config.m_ExUnpredGhostsAlpha, &g_Config.m_ExUnpredGhostsAlpha, &Row, Localize("Unpredicted ghost opacity"), 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
	}
	if(MeasureScope)
	{
		CSettingsContentLayoutCache Cache;
		return Cache.Resolve(vRows, Content.w, 0, {})->Height();
	}
	return Content.y - StartY;
}

float CMenus::LayoutTClientRainbowCard(const ex_card_catalog::SExCardBuildContext &Ctx, CUIRect &Content, bool Render)
{
	const CTClientCardMetricsScope CardMetrics(Ctx.m_Metrics);
	const float StartY = Content.y;
	std::vector<SSettingsContentRowDeclaration> vRows;
	std::optional<CSettingsContentLayoutScope> MeasureScope;
	if(!Render && CSettingsContentLayoutScope::Current() == nullptr)
		MeasureScope.emplace(vRows);
	CSettingsContentLayoutFlow Flow(Content);
	CUIRect Row;
	if(Flow.Control("old-team-colors", LineSize, Row, RowSpacing))
	{
		DoSettingsButton_CheckBoxAutoVMarginAndSet(SETTINGS_TEE, -1, &g_Config.m_ExOldTeamColors, "tclient-old-team-colors", Localize("Legacy team colors"), &g_Config.m_ExOldTeamColors, &Row, LineSize, 0.0f, CurrentSettingsContentMetrics().m_BodySize);
	}
	if(Flow.Control("rainbow-tees", LineSize, Row, RowSpacing))
	{
		DoSettingsButton_CheckBoxAutoVMarginAndSet(SETTINGS_TEE, -1, &g_Config.m_ExRainbowTees, "tclient-rainbow-tees", Localize("Rainbow Tees"), &g_Config.m_ExRainbowTees, &Row, LineSize, 0.0f, CurrentSettingsContentMetrics().m_BodySize);
	}
	if(Flow.Control("rainbow-weapons", LineSize, Row, RowSpacing))
	{
		DoSettingsButton_CheckBoxAutoVMarginAndSet(SETTINGS_TEE, -1, &g_Config.m_ExRainbowWeapon, "tclient-rainbow-weapons", Localize("Rainbow weapons"), &g_Config.m_ExRainbowWeapon, &Row, LineSize, 0.0f, CurrentSettingsContentMetrics().m_BodySize);
	}
	if(Flow.Control("rainbow-hook", LineSize, Row, RowSpacing))
	{
		DoSettingsButton_CheckBoxAutoVMarginAndSet(SETTINGS_TEE, -1, &g_Config.m_ExRainbowHook, "tclient-rainbow-hook", Localize("Rainbow hook"), &g_Config.m_ExRainbowHook, &Row, LineSize, 0.0f, CurrentSettingsContentMetrics().m_BodySize);
	}
	if(Flow.Control("rainbow-others", LineSize, Row, RowSpacing))
	{
		DoSettingsButton_CheckBoxAutoVMarginAndSet(SETTINGS_TEE, -1, &g_Config.m_ExRainbowOthers, "tclient-rainbow-others", Localize("Rainbow others"), &g_Config.m_ExRainbowOthers, &Row, LineSize, 0.0f, CurrentSettingsContentMetrics().m_BodySize);
	}
	if(Flow.Control("rainbow-mode", LineSize, Row, RowSpacing))
	{
		const char *apNames[] = {Localize("Rainbow"), Localize("Pulse"), Localize("Black"), Localize("Random")};
		static CUi::SDropDownState s_RainbowDropDownState;
		static CScrollRegion s_RainbowDropDownScrollRegion;
		s_RainbowDropDownState.m_SelectionPopupContext.m_pScrollRegion = &s_RainbowDropDownScrollRegion;
		const int Old = g_Config.m_ExRainbowMode - 1;
		const int New = DoSettingsDropDown(&Row, Old, apNames, std::size(apNames), s_RainbowDropDownState, {}, &g_Config.m_ExRainbowMode);
		if(Flow.Input() && !Ui()->RenderOnly() && Old != New)
			g_Config.m_ExRainbowMode = New + 1;
	}
	if(Flow.Control("rainbow-speed", LineSize, Row, RowSpacing))
	{
		DoSettingsScrollbarOption(SETTINGS_TEE, -1, -1, "tclient-rainbow-speed", &g_Config.m_ExRainbowSpeed, &g_Config.m_ExRainbowSpeed, &Row, Localize("Rainbow speed"), 0, 5000, &CUi::ms_LogarithmicScrollbarScale, 0, "%");
	}
	if(Flow.Control("Cycle custom Tee hue", LineSize, Row, ui_token::settings::SectionGap(RowSpacing)))
	{
		if(DoSettingsButton_CheckBoxAutoVMarginAndSet(SETTINGS_TEE, TEE_TAB_EFFECTS, &g_Config.m_ExCycleTeeHue, "Cycle custom Tee hue", Localize("Cycle custom Tee hue"), &g_Config.m_ExCycleTeeHue, &Row, LineSize, 0.0f, Ctx.m_Metrics.m_BodySize) && g_Config.m_ExCycleTeeHue != 0)
			SetSettingsTeeDrownPreviewFrozen(false);
		char aHueTooltip[512];
		str_format(aHueTooltip, sizeof(aHueTooltip), "%s\n%s", Localize("Only affects custom Tee colors."), Localize("When TClient rainbow Tee is enabled, this feature has no effect."));
		GameClient()->m_Tooltips.DoToolTip(&g_Config.m_ExCycleTeeHue, &Row, aHueTooltip);
	}
	if(const auto HueRows = SettingsDependentRows::Reveal("custom-tee-hue", this, Flow, g_Config.m_ExCycleTeeHue))
	{
		if(Flow.Control("Also apply to dummy", LineSize, Row, ui_token::settings::SubRowGap(RowSpacing)))
			DoSettingsButton_CheckBoxAutoVMarginAndSet(SETTINGS_TEE, TEE_TAB_EFFECTS, &g_Config.m_ExCycleTeeHueDummy, "Also apply to dummy", Localize("Also apply to dummy"), &g_Config.m_ExCycleTeeHueDummy, &Row, LineSize, 0.0f, Ctx.m_Metrics.m_BodySize);
		if(Flow.Control("exclient-cycle-tee-hue-speed", LineSize, Row, ui_token::settings::SubRowGap(RowSpacing)))
		{
			CUIRect Label, Control;
			SplitSettingsControlRow(Row, Ctx.m_Metrics, &Label, &Control);
			DoSettingsLabel(SETTINGS_TEE, TEE_TAB_EFFECTS, "exclient-cycle-tee-hue-speed", &Label, Localize("Hue speed"), Ctx.m_Metrics.m_BodySize, TEXTALIGN_ML);
			static int s_HueSpeedId;
			GameClient()->m_Tooltips.DoSettingsToolTipForConfig(&s_HueSpeedId, &Row, &g_Config.m_ExCycleTeeHueSpeed, &Label);
			RenderExSettingsSliderWithValueInput(&s_HueSpeedId, Control, &g_Config.m_ExCycleTeeHueSpeed, 0, 360, "°/s", Ui()->RenderOnly());
		}
	}
	if(MeasureScope)
	{
		CSettingsContentLayoutCache Cache;
		return Cache.Resolve(vRows, Content.w, 0, {})->Height();
	}
	return Content.y - StartY;
}

float CMenus::LayoutTClientTeeTrailsCard(const ex_card_catalog::SExCardBuildContext &Ctx, CUIRect &Content, bool Render)
{
	const CTClientCardMetricsScope CardMetrics(Ctx.m_Metrics);
	const float StartY = Content.y;
	std::vector<SSettingsContentRowDeclaration> vRows;
	std::optional<CSettingsContentLayoutScope> MeasureScope;
	if(!Render && CSettingsContentLayoutScope::Current() == nullptr)
		MeasureScope.emplace(vRows);
	CSettingsContentLayoutFlow Flow(Content);
	CUIRect Row;
	if(Flow.Control("tee-trail-enabled", LineSize, Row, RowSpacing))
	{
		DoSettingsButton_CheckBoxAutoVMarginAndSet(SETTINGS_TEE, -1, &g_Config.m_ExTeeTrail, "tclient-tee-trail-enabled", Localize("Enable tee trails"), &g_Config.m_ExTeeTrail, &Row, LineSize, 0.0f, CurrentSettingsContentMetrics().m_BodySize);
	}
	if(Flow.Control("tee-trail-others", LineSize, Row, RowSpacing))
	{
		DoSettingsButton_CheckBoxAutoVMarginAndSet(SETTINGS_TEE, -1, &g_Config.m_ExTeeTrailOthers, "tclient-tee-trail-others", Localize("Show other tees' trails"), &g_Config.m_ExTeeTrailOthers, &Row, LineSize, 0.0f, CurrentSettingsContentMetrics().m_BodySize);
	}
	float SectionReveal = 0.0f;
	if(ex_card_catalog::ExCardRenderHook::PersonalizationReveal(this, Content, "tclient:tee-trails", Ctx.m_Metrics, &SectionReveal, Ctx.m_ReadOnly))
	{
		const CSettingsContentRevealScope SectionRevealScope(Ui(), Flow, SectionReveal);
		if(Flow.Control("tee-trail-fade", LineSize, Row, RowSpacing))
		{
			DoSettingsButton_CheckBoxAutoVMarginAndSet(SETTINGS_TEE, -1, &g_Config.m_ExTeeTrailFade, "tclient-tee-trail-fade", Localize("Fade trail alpha"), &g_Config.m_ExTeeTrailFade, &Row, LineSize, 0.0f, CurrentSettingsContentMetrics().m_BodySize);
		}
		if(Flow.Control("tee-trail-taper", LineSize, Row, RowSpacing))
		{
			DoSettingsButton_CheckBoxAutoVMarginAndSet(SETTINGS_TEE, -1, &g_Config.m_ExTeeTrailTaper, "tclient-tee-trail-taper", Localize("Taper trail width"), &g_Config.m_ExTeeTrailTaper, &Row, LineSize, 0.0f, CurrentSettingsContentMetrics().m_BodySize);
		}
		if(Flow.Control("tee-trail-style-colors", LineSize, Row, RowSpacing))
		{
			DoSettingsButton_CheckBoxAutoVMarginAndSet(SETTINGS_TEE, -1, &g_Config.m_ExTeeTrailStyleColors, "tclient-tee-trail-style-colors", Localize("Use style colors"), &g_Config.m_ExTeeTrailStyleColors, &Row, LineSize, 0.0f, CurrentSettingsContentMetrics().m_BodySize);
		}
		if(Flow.Control("color-mode", LineSize, Row, RowSpacing))
		{
			const char *apNames[] = {Localize("Solid"), Localize("Tee"), Localize("Rainbow"), Localize("Speed"), Localize("Random")};
			s_TrailDropDownState.m_SelectionPopupContext.m_pScrollRegion = &s_TrailDropDownScrollRegion;
			const int Old = g_Config.m_ExTeeTrailColorMode - 1;
			const int New = DoSettingsDropDown(&Row, Old, apNames, std::size(apNames), s_TrailDropDownState, {}, &g_Config.m_ExTeeTrailColorMode);
			if(Flow.Input() && !Ui()->RenderOnly() && New != Old)
				g_Config.m_ExTeeTrailColorMode = New + 1;
		}
		if(Flow.Control("trail-style", LineSize, Row, RowSpacing))
		{
			const char *apNames[] = {
			Localize("Original"),
				Localize("Manga: Ink Slash"),
				Localize("Magic: Spirit Script"),
				Localize("Pixel: Layer Shift"),
				Localize("Aurora: Polar Veil"),
				Localize("Ink: Paper Bloom"),
				Localize("Ignis: Ember Spirit"),
				Localize("Stardust: Constellation"),
				Localize("Black Flash: Void Rift"),
			};
			// 下拉框按艺术样式顺序显示；4、5 是旧配置编号，不进入列表，保存值仍写样式编号。
			const int aStyleIds[] = {
				ex_tee_trail::STYLE_ORIGINAL,
				ex_tee_trail::STYLE_MANGA,
				ex_tee_trail::STYLE_MAGIC,
				ex_tee_trail::STYLE_PIXEL,
				ex_tee_trail::STYLE_AURORA,
				ex_tee_trail::STYLE_INK,
				ex_tee_trail::STYLE_IGNIS,
				ex_tee_trail::STYLE_STARDUST,
				ex_tee_trail::STYLE_BLACKFLASH,
			};
			static_assert(std::size(apNames) == std::size(aStyleIds), "trail style names must match ids");
			s_TrailStyleDropDownState.m_SelectionPopupContext.m_pScrollRegion = &s_TrailStyleDropDownScrollRegion;
			const int Current = ex_tee_trail::ResolveStyle(g_Config.m_ExTeeTrailStyle);
			int Old = 0;
			for(size_t i = 0; i < std::size(aStyleIds); ++i)
				if(aStyleIds[i] == Current)
					Old = int(i);
			const int New = DoSettingsDropDown(&Row, Old, apNames, std::size(apNames), s_TrailStyleDropDownState, {}, &g_Config.m_ExTeeTrailStyle);
			if(Flow.Input() && !Ui()->RenderOnly() && New != Old && New >= 0 && New < int(std::size(aStyleIds)))
				g_Config.m_ExTeeTrailStyle = aStyleIds[New];
		}
		if(const auto TeeTrailSolidColorRows = SettingsDependentRows::Reveal("tee-trail-solid-color", this, Flow, g_Config.m_ExTeeTrailColorMode == CTrails::COLORMODE_SOLID))
		{
			if(Flow.Control("solid-color", LineSize, Row, RowSpacing))
			{
				static CButtonContainer s_TeeTrailColor;
				DoLine_ColorPicker(&s_TeeTrailColor, CurrentSettingsContentMetrics(), &Row, Localize("Tee trail color"), &g_Config.m_ExTeeTrailColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ExTeeTrailColor)), false);
			}
		}
		if(Flow.Control("tee-trail-width", LineSize, Row, RowSpacing))
		{
			DoSettingsScrollbarOption(SETTINGS_TEE, -1, -1, "tclient-tee-trail-width", &g_Config.m_ExTeeTrailWidth, &g_Config.m_ExTeeTrailWidth, &Row, Localize("Trail width"), 0, 20);
		}
		if(Flow.Control("tee-trail-length", LineSize, Row, RowSpacing))
		{
			DoSettingsScrollbarOption(SETTINGS_TEE, -1, -1, "tclient-tee-trail-length", &g_Config.m_ExTeeTrailLength, &g_Config.m_ExTeeTrailLength, &Row, Localize("Trail length"), 0, 200);
		}
		if(Flow.Control("tee-trail-alpha", LineSize, Row, RowSpacing))
		{
			DoSettingsScrollbarOption(SETTINGS_TEE, -1, -1, "tclient-tee-trail-alpha", &g_Config.m_ExTeeTrailAlpha, &g_Config.m_ExTeeTrailAlpha, &Row, Localize("Trail alpha"), 0, 100);
		}
	}
	if(MeasureScope)
	{
		CSettingsContentLayoutCache Cache;
		return Cache.Resolve(vRows, Content.w, 0, {})->Height();
	}
	return Content.y - StartY;
}

float CMenus::LayoutTClientBackgroundDrawCard(const ex_card_catalog::SExCardBuildContext &Ctx, CUIRect &Content, bool Render)
{
	const CTClientCardMetricsScope CardMetrics(Ctx.m_Metrics);
	const float StartY = Content.y;
	std::vector<SSettingsContentRowDeclaration> vRows;
	std::optional<CSettingsContentLayoutScope> MeasureScope;
	if(!Render && CSettingsContentLayoutScope::Current() == nullptr)
		MeasureScope.emplace(vRows);
	CSettingsContentLayoutFlow Flow(Content);
	CUIRect Row;
	if(Flow.Control("tool-key", LineSize, Row, RowSpacing))
	{
		static CButtonContainer s_Key, s_ClearKey;
		DoLine_KeyReader(Row, s_Key, s_ClearKey, Localize("Drawing wheel"), "+bg_draw_wheel");
	}
	const auto Button = [&](CButtonContainer &Id, const char *pText, CUIRect Rect, bool Selected = false) {
		Rect.VMargin(1, &Rect);
		return DoButton_Menu(&Id, pText, Selected, &Rect) && Flow.Input() && !Ui()->RenderOnly();
	};
	static CButtonContainer s_aTools[6];
	for(int Line = 0; Line < 2; ++Line)
		if(Flow.Control(Line ? "shape-tools" : "pen-tools", LineSize, Row, RowSpacing))
			for(int Col = 0; Col < 3; ++Col)
			{
				const int Index = 3 * Line + Col;
				const float W = Row.w / 3;
				if(Button(s_aTools[Index], Localize(DrawRoom::Tools[Index]), {Row.x + Col * W, Row.y, W, Row.h}, Index == DrawRoom::Tool))
					DrawRoom::Tool = Index;
			}
	if(Flow.Control("drawing-shift", LineSize, Row, RowSpacing))
		Ui()->DoLabel(&Row, Localize("Hold Shift for a circle or square"), Ctx.m_Metrics.m_BodySize, TEXTALIGN_ML);
	if(Flow.Control("draw-key", LineSize, Row, RowSpacing))
	{
		static CButtonContainer s_ReaderButtonDraw, s_ClearButtonDraw;
		DoLine_KeyReader(Row, s_ReaderButtonDraw, s_ClearButtonDraw, Localize("Draw where mouse is"), "+bg_draw");
	}
	if(Flow.Control("color", LineSize, Row, RowSpacing))
	{
		static CButtonContainer s_BgDrawColor;
		DoLine_ColorPicker(&s_BgDrawColor, CurrentSettingsContentMetrics(), &Row, Localize("Color"), &g_Config.m_ExBgDrawColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ExBgDrawColor)), false);
	}
	if(Flow.Control("fade-time", LineSize, Row, RowSpacing))
	{
		if(g_Config.m_ExBgDrawFadeTime == 0)
			DoSettingsScrollbarOption(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, "tclient-bg-draw-fade-time", &g_Config.m_ExBgDrawFadeTime, &g_Config.m_ExBgDrawFadeTime, &Row, Localize("Stroke fade time"), 0, 600, &CUi::ms_LinearScrollbarScale, 0, Localize(" seconds (never)"));
		else
			DoSettingsScrollbarOption(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, "tclient-bg-draw-fade-time", &g_Config.m_ExBgDrawFadeTime, &g_Config.m_ExBgDrawFadeTime, &Row, Localize("Stroke fade time"), 0, 600, &CUi::ms_LinearScrollbarScale, 0, Localize(" seconds"));
	}
	if(Flow.Control("width", LineSize, Row, RowSpacing))
	{
		DoSettingsScrollbarOption(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, "tclient-bg-draw-width", &g_Config.m_ExBgDrawWidth, &g_Config.m_ExBgDrawWidth, &Row, Localize("Width"), 1, 50);
	}
	auto &Panel = DrawRoom::Panel;
	using Action = DrawRoom::Action;
	static CButtonContainer s_Main, s_Lock, s_Clear, s_Prev, s_Next, s_aUsers[3];
	if(Flow.Control("drawing-room", LineSize, Row, RowSpacing))
	{
		const char *pTitle = !Panel.m_Ready ? Localize("Connect with Steam sync to draw together") :
			Panel.m_Host ? Localize("Close drawing lobby") : !Panel.m_Owner ? Localize("Create drawing lobby") :
			Panel.m_Draw ? Localize("Leave lobby (artist)") : Localize("Leave lobby (viewer)");
		if(Button(s_Main, pTitle, Row) && Panel.m_Ready)
			Panel.m_Action = Panel.m_Owner ? Action::LEAVE : Action::CREATE;
	}
	if(Panel.m_Host && Flow.Control("drawing-access", LineSize, Row, RowSpacing))
	{
		CUIRect Lock, Clear;
		Row.VSplitMid(&Lock, &Clear);
		if(Button(s_Lock, Panel.m_Locked ? Localize("Unlock lobby") : Localize("Lock lobby"), Lock))
			Panel.m_Action = Action::LOCK;
		if(Button(s_Clear, Localize("Clear canvas"), Clear))
			Panel.m_Action = Action::CLEAR;
	}
	const int Count = int(Panel.m_vEntries.size());
	Panel.m_Page = std::clamp(Panel.m_Page, 0, std::max(0, (Count - 1) / 3));
	if(Count > 3 && Flow.Control("drawing-pages", LineSize, Row, RowSpacing))
	{
		CUIRect Prev, Next;
		Row.VSplitMid(&Prev, &Next);
		if(Button(s_Prev, Localize("Previous"), Prev) && Panel.m_Page > 0)
			--Panel.m_Page;
		if(Button(s_Next, Localize("Next"), Next) && (Panel.m_Page + 1) * 3 < Count)
			++Panel.m_Page;
	}
	if(Panel.m_Ready && !Panel.m_Owner && Flow.Control("drawing-directory", LineSize, Row, RowSpacing))
		Ui()->DoLabel(&Row, Count ? Localize("Drawing lobbies on this server") : Localize("No open drawing lobbies on this server"), Ctx.m_Metrics.m_BodySize, TEXTALIGN_ML);
	const char *apRows[] = {"drawing-first", "drawing-second", "drawing-third"};
	for(int i = 0; i < 3 && Panel.m_Page * 3 + i < Count; ++i)
	{
		const auto &Entry = Panel.m_vEntries[Panel.m_Page * 3 + i];
		const int Rows = int(Entry.m_vPlayers.size() + 7) / 8;
		if(!Flow.Control(apRows[i], (Rows + 1.5f) * LineSize, Row, RowSpacing))
			continue;
		Row.Draw(ColorRGBA(0.05f, 0.05f, 0.09f, 0.38f), IGraphics::CORNER_ALL, LineSize * 0.45f);
		Row.Margin(LineSize * 0.22f, &Row);
		CUIRect Title, Name, Control;
		Row.HSplitTop(LineSize, &Title, &Row);
		Title.VSplitRight(Title.w * 0.46f, &Name, &Control);
		char aTitle[128];
		str_format(aTitle, sizeof(aTitle), "%s  ·  %d", Entry.m_Name.c_str(), int(Entry.m_vPlayers.size()));
		Ui()->DoLabel(&Name, Panel.m_Host ? Entry.m_Name.c_str() : aTitle, Ctx.m_Metrics.m_BodySize, TEXTALIGN_ML);
		const char *pAction = Panel.m_Host ? (Entry.m_Approved ? Localize("Revoke") : Localize("Approve")) : Localize("Join as viewer");
		if(Panel.m_Owner && !Panel.m_Host)
			Ui()->DoLabel(&Control, Localize("Current lobby"), Ctx.m_Metrics.m_BodySize, TEXTALIGN_MR);
		else if(Button(s_aUsers[i], pAction, Control))
		{
			Panel.m_Target = Entry.m_User;
			Panel.m_Action = Panel.m_Host ? Action::ACCESS : Action::JOIN;
		}
		if(Flow.Drawing())
		{
			const float Step = std::min(Row.w / 8.0f, LineSize * 1.45f);
			int Index = 0;
			for(int Slot : Entry.m_vPlayers)
			{
				if(Slot < 0 || Slot >= MAX_CLIENTS || !GameClient()->m_aClients[Slot].m_Active)
					continue;
				auto Tee = GameClient()->m_aClients[Slot].m_RenderInfo;
				Tee.m_Size = std::min(LineSize, Step) * 0.96f;
				RenderTools()->RenderIdleTeeAtCenter(&Tee, vec2(Row.x + Step * (0.5f + Index % 8), Row.y + LineSize * (0.55f + Index / 8)));
				++Index;
			}
		}
	}
	if(MeasureScope)
	{
		CSettingsContentLayoutCache Cache;
		return Cache.Resolve(vRows, Content.w, 0, {})->Height();
	}
	return Content.y - StartY;
}

namespace ex_tclient_cards
{
	CUi::SDropDownState s_TrailDropDownState;
	CScrollRegion s_TrailDropDownScrollRegion;
	CUi::SDropDownState s_TrailStyleDropDownState;
	CScrollRegion s_TrailStyleDropDownScrollRegion;
} // namespace ex_tclient_cards
