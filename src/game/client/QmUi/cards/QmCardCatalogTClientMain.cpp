#include <game/client/components/tclient/draw_room.h>
#include <game/client/components/ex_display.h>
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

#include <game/client/QmUi/QmCardOrderModel.h>
#include <game/client/QmUi/QmCardRegistry.h>
#include <game/client/QmUi/QmDropdown.h>
#include <game/client/QmUi/SecondaryPanel.h>
#include <game/client/QmUi/SettingsCard.h>
#include <game/client/QmUi/SettingsFontSelection.h>
#include <game/client/QmUi/SettingsPageLayout.h>
#include <game/client/QmUi/UiForms.h>
#include <game/client/QmUi/UiNavigation.h>
#include <game/client/QmUi/UiSurface.h>
#include <game/client/QmUi/cards/QmCardCatalog.h>
#include <game/client/QmUi/cards/QmCardCatalogTClientInternal.h>
#include <game/client/animstate.h>
#include <game/client/components/binds.h>
#include <game/client/components/chat.h>
#include <game/client/components/countryflags.h>
#include <game/client/components/menu_background.h>
#include <game/client/components/menus.h>
#include <game/client/components/qmclient/font_download_storage.h>
#include <game/client/components/qmclient/perf_logging.h>
#include <game/client/components/section_loader.h>
#include <game/client/components/skins.h>
#include <game/client/components/tclient/bindwheel.h>
#include <game/client/components/tclient/trails.h>
#include <game/client/gameclient.h>
#include <game/client/qm_icon.h>
#include <game/client/render.h>
#include <game/client/skin.h>
#include <game/client/ui.h>
#include <game/client/ui_listbox.h>
#include <game/client/ui_scrollregion.h>
#include <game/localization.h>

#include <SDL3/SDL_audio.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <new>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

using namespace FontIcons;
using namespace qm_tclient_cards;

FSettingsCardPreLayoutInput CMenus::BuildTClientCardPreLayoutInput(const char *pStableId)
{
	return {};
}

qm_card_catalog::STClientCardResult CMenus::RunTClientMainCard(const qm_card_catalog::SQmCardBuildContext &Ctx, const char *pStableId, CUIRect &Content, qm_card_catalog::ETClientCardPass Pass)
{
	uint64_t Revision = HashTClientSettingsCardLayout(pStableId);
	if(str_comp(pStableId, "tclient:font") == 0)
		Revision = HashValueFnv1a64(Revision, TextRender()->GetCustomFaces()->size());
	const bool Assets = str_comp(pStableId, "tclient:asset-visibility") == 0;
	const bool Particles = str_comp(pStableId, "tclient:particles") == 0;
	const bool Codes = str_comp(pStableId, "tclient:status-codes") == 0;
	const bool Status = str_comp(pStableId, "tclient:statusbar") == 0;
	const bool Motion = str_comp(pStableId, "tclient:motion-blur") == 0;
	const bool ChatInput = str_comp(pStableId, "tclient:chat-input") == 0;
	const bool Guides = str_comp(pStableId, "tclient:map-guides") == 0;
	const bool Media = str_comp(pStableId, "tclient:media") == 0;
	const bool Keys = str_comp(pStableId, "tclient:key-input") == 0;
	if(Keys)
		Revision = HashValueFnv1a64(Revision, g_Config.m_BcSnapTap);
	if(str_comp(pStableId, "tclient:background-draw") == 0)
	{
		const auto &Panel = DrawRoom::Panel;
		Revision = HashValueFnv1a64(Revision, Panel.m_vEntries.size() * 8 + Panel.m_Ready * 4 + Panel.m_Host * 2 + (Panel.m_Owner != 0));
		Revision = HashValueFnv1a64(Revision, Panel.m_Page);
		for(const auto &Entry : Panel.m_vEntries)
			Revision = HashValueFnv1a64(Revision, Entry.m_vPlayers.size());
	}
	if(Particles)
		Revision = HashValueFnv1a64(Revision, ExDisplay::Effect);
	if(Motion)
		Revision = HashValueFnv1a64(Revision, g_Config.m_BcMotionBlur);
	if(Pass == qm_card_catalog::ETClientCardPass::REVISION)
		return {0.0f, Revision};
	const CTClientCardMetricsScope CardMetrics(Ctx.m_Metrics);
	const bool Render = Pass == qm_card_catalog::ETClientCardPass::RENDER;
	if(Particles || Codes || Status || Assets || ChatInput || Guides || Media || Keys || Motion || str_comp(pStableId, "tclient:client-visuals") == 0)
	{
		const float StartY = Content.y;
		std::vector<SSettingsContentRowDeclaration> vRows;
		std::optional<CSettingsContentLayoutScope> MeasureScope;
		if(!Render && CSettingsContentLayoutScope::Current() == nullptr)
			MeasureScope.emplace(vRows);
		CSettingsContentLayoutFlow Flow(Content);
		CUIRect Row;
		const auto &ContentMetrics = Ctx.m_Metrics;
		auto Toggle = [&](const char *pId, const char *pLabel, int &Value) {
			if(Flow.Control(pId, LineSize, Row, RowSpacing))
				DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&Value, pId, pLabel, &Value, &Row, LineSize);
		};
		if(Particles)
		{
			static std::vector<CButtonContainer> s_vModes(4);
			int Mode = ExDisplay::Effect;
			if(Flow.Control("particles-mode", ResolveSettingsRadioRowLayout(Content, 4, ContentMetrics).m_Height, Row, RowSpacing) &&
				DoSettingsLine_RadioMenu(SETTINGS_TEE, TEE_TAB_EFFECTS, TEE_TAB_EFFECTS, Row, "particles-label", Localize("Effect"), s_vModes,
					{"particles-off", "particles-stars", "particles-fire", "particles-switch"},
					{Localize("None"), Localize("Sparkles"), Localize("Fire trail"), Localize("Orbit")}, {0, 1, 2, 3}, Mode, ContentMetrics, nullptr, &ExDisplay::Effect) &&
				Flow.Input() && !Ui()->RenderOnly())
				ExDisplay::Effect = Mode;
			if(ExDisplay::Effect)
			{
				Toggle("particles-others", Localize("Apply to other players"), ExDisplay::EffectOthers);
				if(Flow.Control("particles-rate", LineSize, Row, RowSpacing))
					DoSettingsScrollbarOption(SETTINGS_TEE, -1, -1, "particles-rate", &ExDisplay::EffectRate, &ExDisplay::EffectRate, &Row, Localize("Particles per second"), 1, 150);
				if(Flow.Control("particles-tint", LineSize, Row, RowSpacing))
				{
					CUIRect Label, Colors;
					Row.VSplitLeft(Row.w * 0.47f, &Label, &Colors);
					Ui()->DoLabel(&Label, Localize("Particle color"), ContentMetrics.m_BodySize, TEXTALIGN_ML);
					for(int i = 0; i < 3; ++i)
					{
						CUIRect Picker;
						Colors.VSplitLeft(Colors.w / (3 - i), &Picker, &Colors);
						Picker.VMargin(2.0f, &Picker);
						DoButton_ColorPicker(&Picker, &ExDisplay::aEffectColors[i], false);
					}
				}
			}
		}
		else if(Codes)
		{
			static CButtonContainer s_aCodeButtons[std::size(ExDisplay::Names)];
			for(size_t i = 0; i < std::size(ExDisplay::Names); ++i)
			{
				const char Code = ExDisplay::Fields[i] ? ExDisplay::Fields[i] : '_';
				char aId[32];
				str_format(aId, sizeof(aId), "status-code-%c", Code);
				if(!Flow.Control(aId, LineSize, Row, RowSpacing))
					continue;
				CUIRect Key, Label;
				Row.VSplitLeft(LineSize * 2, &Key, &Label);
				Label.VSplitLeft(6, nullptr, &Label);
				char aCode[] = {Code, 0};
				if(DoButton_Menu(&s_aCodeButtons[i], aCode, 0, &Key) && Flow.Input() && !Ui()->RenderOnly() && ExDisplay::Scheme.size() < ExDisplay::MaxItems)
					ExDisplay::Scheme += Code;
				Ui()->DoLabel(&Label, Localize(ExDisplay::Names[i]), ContentMetrics.m_BodySize, TEXTALIGN_ML);
			}
		}
		else if(Status)
		{
			Toggle("status-enabled", Localize("Show status bar"), ExDisplay::StatusBar);
			Toggle("status-labels", Localize("Show labels on status bar items"), ExDisplay::Labels);
			if(Flow.Control("status-height", LineSize, Row, RowSpacing))
				DoSettingsScrollbarOption(SETTINGS_TCLIENT, TCLIENT_TAB_STATUSBAR, "status-height", &ExDisplay::Height, &ExDisplay::Height, &Row, Localize("Status bar height"), 1, 16);
			Toggle("status-clock12", Localize("Use 12 hour clock"), ExDisplay::Clock12);
			Toggle("status-seconds", Localize("Show seconds on clock"), ExDisplay::Seconds);
			static CButtonContainer s_Background, s_Text;
			if(Flow.Control("status-bg", LineSize, Row, RowSpacing))
				DoLine_ColorPicker(&s_Background, ContentMetrics, &Row, Localize("Status bar color"), &ExDisplay::Background, ColorRGBA(0, 0, 0, 0.75f), false, nullptr, true);
			if(Flow.Control("status-fg", LineSize, Row, RowSpacing))
				DoLine_ColorPicker(&s_Text, ContentMetrics, &Row, Localize("Text color"), &ExDisplay::Foreground, ColorRGBA(1, 1, 1, 1), false, nullptr, true);
			auto Alpha = [&](const char *pId, const char *pLabel, unsigned &Color) {
				if(!Flow.Control(pId, LineSize, Row, RowSpacing))
					return;
				int Value = round_to_int((Color >> 24) * 100.0f / 255);
				if(DoSettingsScrollbarOption(SETTINGS_TCLIENT, TCLIENT_TAB_STATUSBAR, pId, &Color, &Value, &Row, pLabel, 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%") && Flow.Input() && !Ui()->RenderOnly())
					Color = (Color & 0xffffffu) | (unsigned(round_to_int(Value * 2.55f)) << 24);
			};
			Alpha("status-bg-alpha", Localize("Status bar alpha"), ExDisplay::Background);
			Alpha("status-text-alpha", Localize("Text alpha"), ExDisplay::Foreground);
		}
		else if(Motion)
		{
			if(Flow.Control("motion-blur", LineSize, Row, RowSpacing))
				DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_BcMotionBlur, "motion-blur", Localize("Motion blur"), &g_Config.m_BcMotionBlur, &Row, LineSize);
			if(g_Config.m_BcMotionBlur && !Graphics()->IsBackbufferCaptureSupported() && Flow.Control("blur-support", LineSize, Row, RowSpacing))
				Ui()->DoLabel(&Row, Localize("Frame capture unavailable. Check MSAA and renderer."), ContentMetrics.m_BodySize, TEXTALIGN_ML);
			if(g_Config.m_BcMotionBlur && Flow.Control("blur-strength", LineSize, Row, RowSpacing))
				DoSettingsScrollbarOption(SETTINGS_TEE, -1, -1, "blur-strength", &g_Config.m_BcMotionBlurStrength, &g_Config.m_BcMotionBlurStrength, &Row, Localize("Motion blur strength"), 0, 95, &CUi::ms_LinearScrollbarScale, 0, "%");
		}
		else if(Assets)
		{
			if(Flow.Control("blank-assets", LineSize, Row, RowSpacing))
				RenderQmFunctionCheckbox(&g_Config.m_QmBlankAssetFallback, "Blank asset auto fallback", Localize("Blank asset auto fallback"), &g_Config.m_QmBlankAssetFallback, &Row, !Render, Localize("Automatically fall back to the default asset when a custom asset sprite is fully transparent; turn off to keep blank sprites invisible (e.g. to hide effects)"));
		}
		else if(ChatInput)
		{
			Toggle("QmChatCommandCompletion", Localize("Show command completion in chat"), g_Config.m_QmChatCommandCompletion);
			Toggle("QmChatEmojiCompletion", Localize("Chat emoji completion"), g_Config.m_QmChatEmojiCompletion);
			Toggle("QmChatInlineEmoji", Localize("Inline emoji suggestions"), g_Config.m_QmChatInlineEmoji);
			Toggle("QmMessageMerge", Localize("Message merging"), g_Config.m_QmMessageMerge);
			Toggle("QmRepeatEnabled", Localize("Enable repeat"), g_Config.m_QmRepeatEnabled);
		}
		else if(Guides)
		{
			if(Flow.Control("QmShowTuneZoneColors", LineSize, Row, RowSpacing))
				RenderQmFunctionCheckbox(&g_Config.m_QmShowTuneZoneColors, "Show tune zone colors", Localize("Show tune zone colors"), &g_Config.m_QmShowTuneZoneColors, &Row, !Render, Localize("Color map tune zones by their tune zone number"));
			if(Flow.Control("QmCheckpointGuide", LineSize, Row, RowSpacing))
				RenderQmFunctionCheckbox(&g_Config.m_QmCheckpointGuide, "CP guide", Localize("CP guide"), &g_Config.m_QmCheckpointGuide, &Row, !Render, Localize("Guide to nearby uncollected teleport checkpoints and warn near checkpoint teleporters"));
		}
		else if(Media)
		{
			Toggle("QmSmtcEnable", Localize("Enable system media control"), g_Config.m_QmSmtcEnable);
			Toggle("QmSmtcShowHud", Localize("Show system media info on HUD"), g_Config.m_QmSmtcShowHud);
			Toggle("QmHudIslandAlwaysShowTrackDetails", Localize("Always show song title and artist"), g_Config.m_QmHudIslandAlwaysShowTrackDetails);
		}
		else if(Keys)
		{
			Toggle("debounce", Localize("Preserve short presses (Eternal Gores)"), g_Config.m_BcInputDebounce);
			if(Flow.Control("sub-tick", LineSize, Row, RowSpacing))
				DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ClSubTickAiming, "tclient-sub-tick-aiming", Localize("Sub-Tick aiming"), &g_Config.m_ClSubTickAiming, &Row, LineSize);
			Toggle("snap-tap", Localize("Snap Tap"), g_Config.m_BcSnapTap);
			if(const auto SnapRows = SettingsDependentRows::Reveal("snap-tap-settings", this, Flow, g_Config.m_BcSnapTap))
			{
				if(Flow.Control("snap-delay", LineSize, Row, RowSpacing))
					DoSettingsScrollbarOption(SETTINGS_CONTROLS, -1, -1, "snap-delay", &g_Config.m_BcSnapTapDelay, &g_Config.m_BcSnapTapDelay, &Row, Localize("Direction switch delay"), 0, 200, &CUi::ms_LinearScrollbarScale, 0, "ms");
				if(Client()->State() == IClient::STATE_ONLINE && GameClient()->m_SnapTap.IsBlockedByCommunity() && Flow.Control("snap-blocked", LineSize, Row, RowSpacing))
					Ui()->DoLabel(&Row, Localize("Snap Tap is disabled on this server"), CurrentSettingsContentMetrics().m_BodySize, TEXTALIGN_ML);
			}
		}
		else
		{
			if(Flow.Control("DetectEx", LineSize, Row, RowSpacing))
				DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_QmClientShowBadge, "DetectEx", Localize("Show EX badge"), &g_Config.m_QmClientShowBadge, &Row, LineSize);
			if(Flow.Control("DetectBest", LineSize, Row, RowSpacing))
				DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExDetectBest, "DetectBest", Localize("BestClient (online player list)"), &g_Config.m_ExDetectBest, &Row, LineSize);
			if(Flow.Control("DetectRush", LineSize, Row, RowSpacing))
				DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExDetectRush, "DetectRush", Localize("Detect RushieClient"), &g_Config.m_ExDetectRush, &Row, LineSize);
			if(Flow.Control("ClientBadges", LineSize, Row, RowSpacing))
				DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExClientBadges, "ClientBadges", Localize("Client icons in nameplates"), &g_Config.m_ExClientBadges, &Row, LineSize);
			if(Flow.Control("ScoreBadges", LineSize, Row, RowSpacing))
				DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExScoreBadges, "ScoreBadges", Localize("Client icons in scoreboard"), &g_Config.m_ExScoreBadges, &Row, LineSize);
		}
		if(MeasureScope)
		{
			CSettingsContentLayoutCache Cache;
			return {Cache.Resolve(vRows, Content.w, 0, {})->Height(), Revision};
		}
		return {Content.y - StartY, Revision};
	}
	if(str_comp(pStableId, "tclient:visual-effects") == 0)
		return {LayoutTClientVisualEffectsCard(Ctx, Content, Render), Revision};
	if(str_comp(pStableId, "tclient:input") == 0)
		return {LayoutTClientInputCard(Ctx, Content, Render), Revision};
	if(str_comp(pStableId, "tclient:anti-latency-tools") == 0)
		return {LayoutTClientAntiLatencyToolsCard(Ctx, Content, Render), Revision};
	if(str_comp(pStableId, "tclient:improved-anti-ping") == 0)
		return {LayoutTClientAntiPingSmoothingCard(Ctx, Content, Render), Revision};
	if(str_comp(pStableId, "tclient:voting") == 0)
		return {LayoutTClientVotingCard(Ctx, Content, Render), Revision};
	if(str_comp(pStableId, "tclient:player-indicator") == 0)
		return {LayoutTClientPlayerIndicatorCard(Ctx, Content, Render), Revision};
	if(str_comp(pStableId, "tclient:tee-status-bar") == 0)
		return {LayoutTClientTeeStatusBarCard(Ctx, Content, Render), Revision};
	if(str_comp(pStableId, "tclient:tile-outlines") == 0)
		return {LayoutTClientTileOutlinesCard(Ctx, Content, Render), Revision};
	if(str_comp(pStableId, "tclient:ghost-tools") == 0)
		return {LayoutTClientGhostToolsCard(Ctx, Content, Render), Revision};
	if(str_comp(pStableId, "tclient:rainbow") == 0)
		return {LayoutTClientRainbowCard(Ctx, Content, Render), Revision};
	if(str_comp(pStableId, "tclient:tee-trails") == 0)
		return {LayoutTClientTeeTrailsCard(Ctx, Content, Render), Revision};
	if(str_comp(pStableId, "tclient:background-draw") == 0)
		return {LayoutTClientBackgroundDrawCard(Ctx, Content, Render), Revision};
	if(str_comp(pStableId, "tclient:finish-name") == 0)
		return {LayoutTClientFinishNameCard(Ctx, Content, Render), Revision};
	SSettingsSection Section;
	try
	{
		if(str_comp(pStableId, "tclient:font") == 0)
			Section = BuildTClientThemeCacheSection();
		else if(str_comp(pStableId, "tclient:pet") == 0)
			Section = BuildTClientPetCacheSection();
		else if(str_comp(pStableId, "tclient:hud") == 0)
			Section = BuildTClientHudCacheSection();
		else
			return {0.0f, Revision};
	}
	catch(const std::bad_alloc &)
	{
		// 节构造失败时跳过当前趟，下一帧会重新构造。
		return {0.0f, Revision};
	}

	const float Height = Render ? (Section.m_RenderFullFn ? Section.m_RenderFullFn(Content) : 0.0f) : (Section.m_MeasureFn ? Section.m_MeasureFn(Content) : 0.0f);
	return {Height, Revision};
}
