#include <game/client/components/bestclient/extended_input.h>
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
#include <game/client/QmUi/SettingsContentLayout.h>
#include <game/client/QmUi/SettingsFontSelection.h>
#include <game/client/QmUi/SettingsPageLayout.h>
#include <game/client/QmUi/UiForms.h>
#include <game/client/QmUi/UiNavigation.h>
#include <game/client/QmUi/UiSurface.h>
#include <game/client/QmUi/UiTokens.h>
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
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

using namespace FontIcons;
using namespace qm_tclient_cards;

namespace
{
	void DoBoundedTClientNumericField(CMenus &Menus, const IUiContext &InputCtx, int Tab, const char *pTextId, int &Value, const CUIRect &Rect, int Min, int Max, ui_widget::SNumericFieldOptions Options, int Page = CMenus::SETTINGS_TCLIENT)
	{
		Options.m_Flags = CUi::SCROLLBAR_OPTION_NOCLAMPVALUE;
		// 保留超出滑条范围的合法配置值，提交时最多放宽到配置项本身的边界。
		if(Value >= ui_widget::SliderInputStoredMinimum(Min, Options.m_ValueMultiplier))
			Options.m_InputMin = -1;
		if(Value <= ui_widget::SliderInputStoredMaximum(Max, Options.m_ValueMultiplier))
			Options.m_InputMax = -1;
		if(Menus.PrepareSettingsNumericFieldLabel(Page, Tab, Tab, pTextId, Rect, Options.m_pLabel, Options.m_Flags, Options))
			return;
		ui_widget::NumericField(InputCtx, Menus.GetSettingsNumericFieldState(&Value), &Value, &Value, Min, Max, Rect, Options);
	}
}

float CMenus::LayoutTClientInputCard(const qm_card_catalog::SQmCardBuildContext &Ctx, CUIRect &Content, bool Render)
{
	const CTClientCardMetricsScope CardMetrics(Ctx.m_Metrics);
	const float StartY = Content.y;
	std::vector<SSettingsContentRowDeclaration> vRows;
	std::optional<CSettingsContentLayoutScope> MeasureScope;
	if(!Render && CSettingsContentLayoutScope::Current() == nullptr)
		MeasureScope.emplace(vRows);
	CSettingsContentLayoutFlow Flow(Content);
	CUIRect Button, Label;
	CUIRect Row;
	if(Flow.Control("fast-input", LineSize, Row, RowSpacing))
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_QmFastInput, "tclient-fast-input", Localize("Fast input (reduce visual latency)"), &g_Config.m_QmFastInput, &Row, LineSize);
	auto Toggle = [&](const char *pId, const char *pLabel, int &Value) {
		if(Flow.Control(pId, LineSize, Row, RowSpacing))
			DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&Value, pId, pLabel, &Value, &Row, LineSize);
	};
	auto Number = [&](const char *pId, const char *pLabel, int &Value, int Min, int Max, const char *pUnit) {
		if(Flow.Control(pId, LineSize, Button, RowSpacing))
		{
			const float Size = CurrentSettingsContentMetrics().m_BodySize;
			const IUiContext InputCtx = SettingsUiContext("tclient_slider_input", Size / ui_token::font::BODY);
			DoBoundedTClientNumericField(*this, InputCtx, m_TClientSettingsTab, nullptr, Value, Button, Min, Max,
				{.m_pLabel = pLabel, .m_pSuffix = pUnit, .m_FontSize = Size, .m_InputMin = Min, .m_InputMax = Max});
		}
	};
	auto Select = [&](const char *pId, const char *pLabel, int &Value, auto &Names, int Slot) {
		if(!Flow.Control(pId, LineSize, Row, RowSpacing))
			return;
		static CUi::SDropDownState s_aStates[2];
		static CScrollRegion s_aRegions[2];
		s_aStates[Slot].m_SelectionPopupContext.m_pScrollRegion = &s_aRegions[Slot];
		Row.VSplitLeft(Row.w * 0.4f, &Label, &Button);
		Ui()->DoLabel(&Label, pLabel, CurrentSettingsContentMetrics().m_BodySize, TEXTALIGN_ML);
		const int Choice = DoSettingsDropDown(&Button, Value - 1, Names, std::size(Names), s_aStates[Slot], {}, &Value);
		if(Flow.Input() && !Ui()->RenderOnly() && Choice >= 0 && Choice < (int)std::size(Names))
			Value = Choice + 1;
	};
	if(const auto InputRows = SettingsDependentRows::Reveal("fast-input-settings", this, Flow, g_Config.m_QmFastInput))
	{
		const char *apModes[] = {"Fast", "Best", "Saiko", "Delta", "F", "Cloud", "Meow", "Snow", "Next", "Extended"};
		Select("input-mode", Localize("Prediction mode"), g_Config.m_BcInputs, apModes, 0);
		if(g_Config.m_BcInputs == BC_INPUTS_EXTENDED)
		{
			Number("extended-ticks", Localize("Extra prediction ticks"), ExtendedInput::Ticks, 0, 5, "");
			Number("extended-extra", Localize("Player extrapolation"), ExtendedInput::Extrapolation, 0, 120, "ms");
			Number("extended-inter", Localize("Correction interpolation"), ExtendedInput::Interpolation, 0, 200, "ms");
			Toggle("extended-adaptive", Localize("Adapt to ping"), ExtendedInput::Adaptive);
		}
		else
		{
			struct SMode { int &m_Amount; int &m_Others; int m_Max; int m_PerHundredth; };
			SMode aModes[] = {
				{g_Config.m_QmFastInputAmount, g_Config.m_QmFastInputOthers, 100, 1},
				{g_Config.m_BcBestInputAmount, g_Config.m_BcBestInputOthers, 1000, 1},
				{g_Config.m_BcSaikoInputAmount, g_Config.m_BcSaikoInputOthers, 500, 1},
				{g_Config.m_BcDeltaInputAmount, g_Config.m_BcDeltaInputOthers, 500, 1},
				{g_Config.m_BcFInputAmount, g_Config.m_BcFInputOthers, 5000, 10},
				{g_Config.m_BcCloudInputAmount, g_Config.m_BcCloudInputOthers, 500, 1},
				{g_Config.m_BcMeowInputAmount, g_Config.m_BcMeowInputOthers, 5000000, 10000},
				{g_Config.m_BcSnowInputAmount, g_Config.m_BcSnowInputOthers, 500, 1},
				{g_Config.m_BcNextInputAmount, g_Config.m_BcNextInputOthers, 500, 1},
			};
			auto &Mode = aModes[std::clamp(g_Config.m_BcInputs, 1, int(std::size(aModes))) - 1];
			if(g_Config.m_BcInputs == BC_INPUTS_FAST)
				Number("input-amount", Localize("Amount"), Mode.m_Amount, 1, Mode.m_Max, "ms");
			else if(Flow.Control("input-amount", LineSize, Button, RowSpacing))
			{
				const float Size = CurrentSettingsContentMetrics().m_BodySize;
				const IUiContext InputCtx = SettingsUiContext("tclient_slider_input", Size / ui_token::font::BODY);
				ui_widget::SNumericFieldOptions Options{.m_pLabel = Localize("Prediction (ticks)"), .m_Flags = ui_widget::NUMERIC_FIELD_HUNDREDTHS, .m_FontSize = Size};
				if(!PrepareSettingsNumericFieldLabel(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, nullptr, Button, Options.m_pLabel, Options.m_Flags, Options))
				{
					const int Rounded = (Mode.m_Amount + Mode.m_PerHundredth / 2) / Mode.m_PerHundredth;
					int Hundredths = Rounded;
					ui_widget::NumericField(InputCtx, GetSettingsNumericFieldState(&Mode.m_Amount), &Mode.m_Amount, &Hundredths, 0, Mode.m_Max / Mode.m_PerHundredth, Button, Options);
					if(Flow.Input() && !Ui()->RenderOnly() && Hundredths != Rounded)
						Mode.m_Amount = Hundredths * Mode.m_PerHundredth;
				}
			}
			Toggle("fast-input-others", Localize("Fast input others"), Mode.m_Others);
		}
		if(g_Config.m_BcInputs == BC_INPUTS_BEST)
		{
			Number("input-smoothing", Localize("Smoothing"), g_Config.m_BcBestInputSmoothing, 0, 100, "%");
			Number("input-comp", Localize("Latency compensation"), g_Config.m_BcBestInputLatencyComp, 0, 50, "%");
			const char *apInterpolation[] = {Localize("Linear"), Localize("Cubic"), Localize("Smooth")};
			Select("interpolation", Localize("Interpolation"), g_Config.m_BcBestInputInterpolation, apInterpolation, 1);
		}
		if(g_Config.m_BcInputs == BC_INPUTS_SNOW)
		{
			Toggle("hook-offset", Localize("Separate hook prediction"), g_Config.m_BcSnowInputHookAmountEnabled);
			if(const auto HookRows = SettingsDependentRows::Reveal("hook-offset-settings", this, Flow, g_Config.m_BcSnowInputHookAmountEnabled))
				Number("hook-amount", Localize("Hook prediction"), g_Config.m_BcSnowInputHookAmount, 1, 100, "ms");
		}
	}
	if(Flow.Control("auto-margin", LineSize, Row, RowSpacing))
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_QmAutoMargin, "qm-auto-margin", Localize("Auto margin"), &g_Config.m_QmAutoMargin, &Row, LineSize);
	if(g_Config.m_QmAutoMargin && Flow.Control("auto-margin-live", LineSize, Row, RowSpacing))
	{
		char aValue[96];
		const float Margin = Client()->PredictionMarginMs();
		const float Ping = Client()->PingMs();
		if(Margin < 0)
			str_copy(aValue, Localize("Offline"));
		else if(Ping < 0)
			str_format(aValue, sizeof(aValue), "%.0f ms", Margin);
		else
			str_format(aValue, sizeof(aValue), "%s %.0f ms  ·  %.0f ms", Localize("Ping"), Ping, Margin);
		Ui()->DoLabel(&Row, Localize("Prediction margin"), CurrentSettingsContentMetrics().m_BodySize, TEXTALIGN_ML);
		Ui()->DoLabel(&Row, aValue, CurrentSettingsContentMetrics().m_BodySize, TEXTALIGN_MR);
	}
	if(MeasureScope)
	{
		CSettingsContentLayoutCache Cache;
		return Cache.Resolve(vRows, Content.w, 0, {})->Height();
	}
	return Content.y - StartY;
}

float CMenus::LayoutTClientAntiLatencyToolsCard(const qm_card_catalog::SQmCardBuildContext &Ctx, CUIRect &Content, bool Render)
{
	const CTClientCardMetricsScope CardMetrics(Ctx.m_Metrics);
	const float StartY = Content.y;
	std::vector<SSettingsContentRowDeclaration> vRows;
	std::optional<CSettingsContentLayoutScope> MeasureScope;
	if(!Render && CSettingsContentLayoutScope::Current() == nullptr)
		MeasureScope.emplace(vRows);
	CSettingsContentLayoutFlow Flow(Content);
	CUIRect Button, Label, Row;
	if(Flow.Control("remove-anti", LineSize, Row, RowSpacing))
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_QmRemoveAnti, "tclient-remove-anti-freeze", Localize("Reduce prediction while frozen"), &g_Config.m_QmRemoveAnti, &Row, LineSize);
	if(const auto RemoveAntiRevealScope = SettingsDependentRows::Reveal("remove-anti", this, Flow, g_Config.m_QmRemoveAnti))
	{
		CUIRect AmountButton, DelayButton;
		if(Flow.Input() && !Ui()->RenderOnly() && g_Config.m_QmUnfreezeLagDelayTicks < g_Config.m_QmUnfreezeLagTicks)
			g_Config.m_QmUnfreezeLagDelayTicks = g_Config.m_QmUnfreezeLagTicks;
		if(Flow.Control("maximum-reduction", LineSize, AmountButton, RowSpacing))
		{
			const float BodySize = CurrentSettingsContentMetrics().m_BodySize;
			const IUiContext InputCtx = SettingsUiContext("tclient_slider_input", BodySize / ui_token::font::BODY);
			DoBoundedTClientNumericField(*this, InputCtx, m_TClientSettingsTab, nullptr, g_Config.m_QmUnfreezeLagTicks, AmountButton, 100, 300,
				{.m_pLabel = Localize("Maximum reduction"), .m_pSuffix = "ms", .m_FontSize = BodySize, .m_ValueMultiplier = 20, .m_InputMin = 0, .m_InputMax = 20});
		}
		if(Flow.Control("reduction-delay", LineSize, DelayButton, RowSpacing))
			DoSliderWithScaledValue(&g_Config.m_QmUnfreezeLagDelayTicks, &g_Config.m_QmUnfreezeLagDelayTicks, &DelayButton, Localize("Delay before reduction"), 100, 3000, 20, &CUi::ms_LinearScrollbarScale, 0, "ms");
	}
	if(Flow.Control("unpred-others", LineSize, Row, RowSpacing))
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_QmUnpredOthersInFreeze, "tclient-unpred-others-in-freeze", Localize("Dont predict other players if you are frozen"), &g_Config.m_QmUnpredOthersInFreeze, &Row, LineSize);
	if(Flow.Control("frozen-margin-toggle", LineSize, Row, RowSpacing))
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_QmPredMarginInFreeze, "tclient-pred-margin-in-freeze", Localize("Use a fixed prediction margin while frozen"), &g_Config.m_QmPredMarginInFreeze, &Row, LineSize);
	if(const auto PredMarginInFreezeRevealScope = SettingsDependentRows::Reveal("pred-margin-in-freeze", this, Flow, g_Config.m_QmPredMarginInFreeze))
	{
		if(Flow.Control("frozen-margin", LineSize, Button, RowSpacing))
			DoSettingsScrollbarOption(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, "tclient-frozen-margin", &g_Config.m_QmPredMarginInFreezeAmount, &g_Config.m_QmPredMarginInFreezeAmount, &Button, Localize("Frozen prediction margin"), 0, 100, &CUi::ms_LinearScrollbarScale, 0, "ms");
	}
	if(MeasureScope)
	{
		CSettingsContentLayoutCache Cache;
		return Cache.Resolve(vRows, Content.w, 0, {})->Height();
	}
	return Content.y - StartY;
}

float CMenus::LayoutTClientAntiPingSmoothingCard(const qm_card_catalog::SQmCardBuildContext &Ctx, CUIRect &Content, bool Render)
{
	const CTClientCardMetricsScope CardMetrics(Ctx.m_Metrics);
	const float StartY = Content.y;
	std::vector<SSettingsContentRowDeclaration> vRows;
	std::optional<CSettingsContentLayoutScope> MeasureScope;
	if(!Render && CSettingsContentLayoutScope::Current() == nullptr)
		MeasureScope.emplace(vRows);
	CSettingsContentLayoutFlow Flow(Content);
	CUIRect Button, Label;
	CUIRect Row;
	if(Flow.Control("new-smoothing", LineSize, Row, RowSpacing))
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_QmAntiPingImproved, "tclient-antiping-improved", Localize("Use new smoothing algorithm"), &g_Config.m_QmAntiPingImproved, &Row, LineSize);
	if(Flow.Control("stable-direction", LineSize, Row, RowSpacing))
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_QmAntiPingStableDirection, "tclient-antiping-stable-direction", Localize("Optimistic prediction along stable direction"), &g_Config.m_QmAntiPingStableDirection, &Row, LineSize);
	if(Flow.Control("negative-buffer", LineSize, Row, RowSpacing))
	{
		// 行尾说明挂在开关左侧的标签列右端：整行右缘就是开关本身，贴过去会互相压住。
		// 开关只画本行顶部 LineSize 那一档，且下面的按钮调用会消耗 Row，所以先量出这一列。
		const CUIRect HintColumn = ui_widget::ResolveSwitchRowLabelColumn(CUIRect{Row.x, Row.y, Row.w, LineSize}, Ctx.m_Metrics.m_BodySize);
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_QmAntiPingNegativeBuffer, "tclient-antiping-negative-buffer", Localize("Negative stability buffer"), &g_Config.m_QmAntiPingNegativeBuffer, &Row, LineSize);
		// 约定 B：原来的括号注解塞在标签里，改成同一行的行尾说明——标签只留正题，
		// 注解常显、小一档字号、次要色，且不占独立行高。
		if(Flow.Drawing())
			DoSettingsInlineHint(Ui(), "negative-buffer", HintColumn, 0.0f, Localize("for Gores"), Ctx.m_Metrics.m_SmallSize);
	}
	if(Flow.Control("uncertainty", LineSize, Button, RowSpacing))
	{
		const float BodySize = CurrentSettingsContentMetrics().m_BodySize;
		const IUiContext InputCtx = SettingsUiContext("settings_slider_input", BodySize / ui_token::font::BODY);
		DoBoundedTClientNumericField(*this, InputCtx, m_TClientSettingsTab, "tclient-antiping-uncertainty-scale", g_Config.m_QmAntiPingUncertaintyScale, Button, 50, 400,
			{.m_pLabel = Localize("Uncertainty duration"), .m_pSuffix = "%", .m_FontSize = BodySize, .m_InputMin = 25, .m_InputMax = 400});
	}
	if(MeasureScope)
	{
		CSettingsContentLayoutCache Cache;
		return Cache.Resolve(vRows, Content.w, 0, {})->Height();
	}
	return Content.y - StartY;
}

void CMenus::RenderDDNetJoinCommands(CSettingsContentLayoutFlow &Flow, const SSettingsContentMetrics &Metrics)
{
	DoSettingsSectionHeading(Ui(), Flow, "ddnet-join-commands", Localize("Execute on join"), Metrics);
	const IUiContext InputCtx = SettingsUiContext("settings_ddnet_join_commands", Metrics.m_UiScale);
	const float Gap = ui_token::settings::RowGap(Metrics.m_LineSpacing);
	const auto CommandRow = [&](const char *pId, const char *pLabel, CLineInput &Input, const char *pConfig, const char *pPlaceholder) {
		CUIRect Row, Label, Control;
		if(!Flow.Control(pId, Metrics.m_LineHeight, Row, Gap))
			return;
		SplitSettingsControlRow(Row, Metrics, &Label, &Control);
		DoSettingsLabel(SETTINGS_DDNET, DDNET_TAB_GENERAL, pId, &Label, pLabel, Metrics.m_BodySize, TEXTALIGN_ML);
		GameClient()->m_Tooltips.DoSettingsToolTipForConfig(&Input, &Row, pConfig, &Label);
		ui_widget::InputField(InputCtx, &Input, Control, pPlaceholder, Metrics.m_BodySize, nullptr, true);
	};
	static CLineInput s_BeforeConnect(g_Config.m_QmExecuteOnConnect, sizeof(g_Config.m_QmExecuteOnConnect));
	static CLineInput s_OnConnect(g_Config.m_QmExecuteOnJoin, sizeof(g_Config.m_QmExecuteOnJoin));
	static CLineInput s_RunOnJoinInput(g_Config.m_ClRunOnJoin, sizeof(g_Config.m_ClRunOnJoin));
	CommandRow("before-connect", Localize("Execute before connecting"), s_BeforeConnect, g_Config.m_QmExecuteOnConnect, Localize("Console command"));
	CommandRow("on-connect", Localize("Execute on connect"), s_OnConnect, g_Config.m_QmExecuteOnJoin, Localize("Console command"));
	CUIRect Row;
	if(Flow.Control("join-delay", Metrics.m_LineHeight, Row, Gap))
		DoBoundedTClientNumericField(*this, InputCtx, DDNET_TAB_GENERAL, "join-delay", g_Config.m_QmExecuteOnJoinDelay, Row, 140, 2000,
			{.m_pLabel = Localize("Delay"), .m_pSuffix = "ms", .m_FontSize = Metrics.m_BodySize, .m_ValueMultiplier = 20, .m_InputMin = 7, .m_InputMax = 50000}, SETTINGS_DDNET);
	CommandRow("run-on-join-input", Localize("Run on join"), s_RunOnJoinInput, g_Config.m_ClRunOnJoin, Localize("Chat command (e.g. showall 1)"));
}

float CMenus::LayoutTClientVotingCard(const qm_card_catalog::SQmCardBuildContext &Ctx, CUIRect &Content, bool Render)
{
	const CTClientCardMetricsScope CardMetrics(Ctx.m_Metrics);
	const float StartY = Content.y;
	std::vector<SSettingsContentRowDeclaration> vRows;
	std::optional<CSettingsContentLayoutScope> MeasureScope;
	if(!Render && CSettingsContentLayoutScope::Current() == nullptr)
		MeasureScope.emplace(vRows);
	CSettingsContentLayoutFlow Flow(Content);
	CUIRect Button, Label;
	CUIRect VoteMessage;
	IUiContext TClientVotingTextInputCtx;
	TClientVotingTextInputCtx.m_pUi = Ui();
	TClientVotingTextInputCtx.m_pAnim = &GameClient()->UiRuntimeV2()->AnimRuntime();
	TClientVotingTextInputCtx.m_pTree = &GameClient()->UiRuntimeV2()->Tree();
	TClientVotingTextInputCtx.m_ScopeHash = MakeUiScopeHash("settings_tclient_voting_text_inputs");
	TClientVotingTextInputCtx.m_FrameDt = GameClient()->UiRuntimeV2()->FrameDt();
	const SSettingsContentMetrics ContentMetrics = Ctx.m_Metrics;
	const float AutoVoteHeight = ResolveSettingsRadioRowLayout(Content, 3, ContentMetrics).m_Height;
	CUIRect Row;
	if(Flow.Control("map-vote", AutoVoteHeight, Row, RowSpacing))
	{
		static std::vector<CButtonContainer> s_vAutoMapVoteButtons = {{}, {}, {}};
		int AutoMapVote = std::clamp(g_Config.m_QmAutoVoteWhenFar, 0, 2);
		if(DoSettingsLine_RadioMenu(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, Row, "tclient-auto-map-vote-label", Localize("Auto map vote"), s_vAutoMapVoteButtons, {"tclient-auto-map-vote-off", "tclient-auto-map-vote-agree", "tclient-auto-map-vote-reject"}, {Localize("Off"), Localize("Auto agree vote"), Localize("Auto reject vote")}, {0, 2, 1}, AutoMapVote, ContentMetrics, nullptr, &g_Config.m_QmAutoVoteWhenFar))
			g_Config.m_QmAutoVoteWhenFar = AutoMapVote;
	}
	if(Flow.Control("min-time", LineSize, Button, RowSpacing))
	{
		const float BodySize = CurrentSettingsContentMetrics().m_BodySize;
		const IUiContext InputCtx = SettingsUiContext("settings_slider_input", BodySize / ui_token::font::BODY);
		DoBoundedTClientNumericField(*this, InputCtx, m_TClientSettingsTab, "tclient-auto-vote-minimum-time", g_Config.m_QmAutoVoteWhenFarTime, Button, 1, 20,
			{.m_pLabel = Localize("Minimum time"), .m_pSuffix = Localize(" min"), .m_FontSize = BodySize, .m_InputMin = 0, .m_InputMax = 20});
	}

	if(Flow.Control("vote-message", LineSize, VoteMessage, RowSpacing))
	{
		VoteMessage.VSplitMid(&Label, &VoteMessage);
		DoSettingsMenuLabel(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, nullptr, &Label, Localize("Message to send in chat:"), FontSize, TEXTALIGN_ML);
		static CLineInput s_VoteMessage(g_Config.m_QmAutoVoteWhenFarMessage, sizeof(g_Config.m_QmAutoVoteWhenFarMessage));
		ui_widget::InputField(TClientVotingTextInputCtx, &s_VoteMessage, VoteMessage, Localize("Leave empty to disable"), EditBoxFontSize, nullptr, true);
	}
	if(MeasureScope)
	{
		CSettingsContentLayoutCache Cache;
		return Cache.Resolve(vRows, Content.w, 0, {})->Height();
	}
	return Content.y - StartY;
}

float CMenus::LayoutTClientFinishNameCard(const qm_card_catalog::SQmCardBuildContext &Ctx, CUIRect &Content, bool Render)
{
	const CTClientCardMetricsScope CardMetrics(Ctx.m_Metrics);
	const float StartY = Content.y;
	std::vector<SSettingsContentRowDeclaration> vRows;
	std::optional<CSettingsContentLayoutScope> MeasureScope;
	if(!Render && CSettingsContentLayoutScope::Current() == nullptr)
		MeasureScope.emplace(vRows);
	CSettingsContentLayoutFlow Flow(Content);
	CUIRect Button, Label;
	CUIRect FinishNameBox;
	IUiContext TClientFinishNameTextInputCtx;
	TClientFinishNameTextInputCtx.m_pUi = Ui();
	TClientFinishNameTextInputCtx.m_pAnim = &GameClient()->UiRuntimeV2()->AnimRuntime();
	TClientFinishNameTextInputCtx.m_pTree = &GameClient()->UiRuntimeV2()->Tree();
	TClientFinishNameTextInputCtx.m_ScopeHash = MakeUiScopeHash("settings_tclient_finish_name_text_inputs");
	TClientFinishNameTextInputCtx.m_FrameDt = GameClient()->UiRuntimeV2()->FrameDt();
	CUIRect ToggleRow;
	if(Flow.Control("finish-name-toggle", LineSize, ToggleRow, RowSpacing))
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_QmChangeNameNearFinish, "tclient-change-name-near-finish", Localize("Attempt to change your name when near finish"), &g_Config.m_QmChangeNameNearFinish, &ToggleRow, LineSize);
	if(const auto FinishNameRevealScope = SettingsDependentRows::Reveal("finish-name", this, Flow, g_Config.m_QmChangeNameNearFinish))
	{
		if(Flow.Control("finish-name", LineSize, FinishNameBox, RowSpacing))
		{
			FinishNameBox.VSplitMid(&Label, &Button);
			DoSettingsMenuLabel(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, nullptr, &Label, Localize("Finish Name:"), FontSize, TEXTALIGN_ML);
			static CLineInput s_FinishName(g_Config.m_QmFinishName, sizeof(g_Config.m_QmFinishName));
			ui_widget::InputField(TClientFinishNameTextInputCtx, &s_FinishName, Button, nullptr, EditBoxFontSize, nullptr, true);
		}
	}
	if(MeasureScope)
	{
		CSettingsContentLayoutCache Cache;
		return Cache.Resolve(vRows, Content.w, 0, {})->Height();
	}
	return Content.y - StartY;
}
