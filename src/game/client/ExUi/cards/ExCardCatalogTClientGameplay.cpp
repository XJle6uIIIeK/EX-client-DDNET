#include <game/client/components/exclient/extended_input.h>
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
#include <game/client/ExUi/UiForms.h>
#include <game/client/ExUi/UiNavigation.h>
#include <game/client/ExUi/UiSurface.h>
#include <game/client/ExUi/UiTokens.h>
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

float CMenus::LayoutTClientInputCard(const ex_card_catalog::SExCardBuildContext &Ctx, CUIRect &Content, bool Render)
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
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExFastInput, "tclient-fast-input", Localize("Fast input (reduce visual latency)"), &g_Config.m_ExFastInput, &Row, LineSize);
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
	if(const auto InputRows = SettingsDependentRows::Reveal("fast-input-settings", this, Flow, g_Config.m_ExFastInput))
	{
		const char *apModes[] = {"Fast", "Best", "Saiko", "Delta", "F", "Cloud", "Meow", "Snow", "Next", "Extended"};
		Select("input-mode", Localize("Prediction mode"), g_Config.m_ExInputs, apModes, 0);
		if(g_Config.m_ExInputs == EX_INPUTS_EXTENDED)
		{
			Number("extended-ticks", Localize("Extra prediction ticks"), ExtendedInput::Ticks, 0, 5, "");
			Number("extended-extra", Localize("Player extrapolation"), ExtendedInput::Extrapolation, 0, 120, "ms");
			Number("extended-inter", Localize("Correction interpolation"), ExtendedInput::Interpolation, 0, 200, "ms");
			Toggle("extended-adaptive", Localize("Adapt to ping, jitter and loss"), ExtendedInput::Adaptive);
		}
		else
		{
			struct SMode { int &m_Amount; int &m_Others; int m_Max; int m_PerHundredth; };
			SMode aModes[] = {
				{g_Config.m_ExFastInputAmount, g_Config.m_ExFastInputOthers, 100, 1},
				{g_Config.m_ExBestInputAmount, g_Config.m_ExBestInputOthers, 1000, 1},
				{g_Config.m_ExSaikoInputAmount, g_Config.m_ExSaikoInputOthers, 500, 1},
				{g_Config.m_ExDeltaInputAmount, g_Config.m_ExDeltaInputOthers, 500, 1},
				{g_Config.m_ExFInputAmount, g_Config.m_ExFInputOthers, 5000, 10},
				{g_Config.m_ExCloudInputAmount, g_Config.m_ExCloudInputOthers, 500, 1},
				{g_Config.m_ExMeowInputAmount, g_Config.m_ExMeowInputOthers, 5000000, 10000},
				{g_Config.m_ExSnowInputAmount, g_Config.m_ExSnowInputOthers, 500, 1},
				{g_Config.m_ExNextInputAmount, g_Config.m_ExNextInputOthers, 500, 1},
			};
			auto &Mode = aModes[std::clamp(g_Config.m_ExInputs, 1, int(std::size(aModes))) - 1];
			if(g_Config.m_ExInputs == EX_INPUTS_FAST)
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
		if(g_Config.m_ExInputs == EX_INPUTS_BEST)
		{
			Number("input-smoothing", Localize("Smoothing"), g_Config.m_ExBestInputSmoothing, 0, 100, "%");
			Number("input-comp", Localize("Latency compensation"), g_Config.m_ExBestInputLatencyComp, 0, 50, "%");
			const char *apInterpolation[] = {Localize("Linear"), Localize("Cubic"), Localize("Smooth")};
			Select("interpolation", Localize("Interpolation"), g_Config.m_ExBestInputInterpolation, apInterpolation, 1);
		}
		if(g_Config.m_ExInputs == EX_INPUTS_SNOW)
		{
			Toggle("hook-offset", Localize("Separate hook prediction"), g_Config.m_ExSnowInputHookAmountEnabled);
			if(const auto HookRows = SettingsDependentRows::Reveal("hook-offset-settings", this, Flow, g_Config.m_ExSnowInputHookAmountEnabled))
				Number("hook-amount", Localize("Hook prediction"), g_Config.m_ExSnowInputHookAmount, 1, 100, "ms");
		}
	}
	if(Flow.Control("auto-margin", LineSize, Row, RowSpacing))
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExAutoMargin, "ex-auto-margin", Localize("Auto margin"), &g_Config.m_ExAutoMargin, &Row, LineSize);
	if(g_Config.m_ExAutoMargin && Flow.Control("auto-margin-live", LineSize, Row, RowSpacing))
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

float CMenus::LayoutTClientAntiLatencyToolsCard(const ex_card_catalog::SExCardBuildContext &Ctx, CUIRect &Content, bool Render)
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
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExRemoveAnti, "tclient-remove-anti-freeze", Localize("Reduce prediction while frozen"), &g_Config.m_ExRemoveAnti, &Row, LineSize);
	if(const auto RemoveAntiRevealScope = SettingsDependentRows::Reveal("remove-anti", this, Flow, g_Config.m_ExRemoveAnti))
	{
		CUIRect AmountButton, DelayButton;
		if(Flow.Input() && !Ui()->RenderOnly() && g_Config.m_ExUnfreezeLagDelayTicks < g_Config.m_ExUnfreezeLagTicks)
			g_Config.m_ExUnfreezeLagDelayTicks = g_Config.m_ExUnfreezeLagTicks;
		if(Flow.Control("maximum-reduction", LineSize, AmountButton, RowSpacing))
		{
			const float BodySize = CurrentSettingsContentMetrics().m_BodySize;
			const IUiContext InputCtx = SettingsUiContext("tclient_slider_input", BodySize / ui_token::font::BODY);
			DoBoundedTClientNumericField(*this, InputCtx, m_TClientSettingsTab, nullptr, g_Config.m_ExUnfreezeLagTicks, AmountButton, 100, 300,
				{.m_pLabel = Localize("Maximum reduction"), .m_pSuffix = "ms", .m_FontSize = BodySize, .m_ValueMultiplier = 20, .m_InputMin = 0, .m_InputMax = 20});
		}
		if(Flow.Control("reduction-delay", LineSize, DelayButton, RowSpacing))
			DoSliderWithScaledValue(&g_Config.m_ExUnfreezeLagDelayTicks, &g_Config.m_ExUnfreezeLagDelayTicks, &DelayButton, Localize("Delay before reduction"), 100, 3000, 20, &CUi::ms_LinearScrollbarScale, 0, "ms");
	}
	if(Flow.Control("unpred-others", LineSize, Row, RowSpacing))
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExUnpredOthersInFreeze, "tclient-unpred-others-in-freeze", Localize("Dont predict other players if you are frozen"), &g_Config.m_ExUnpredOthersInFreeze, &Row, LineSize);
	if(Flow.Control("frozen-margin-toggle", LineSize, Row, RowSpacing))
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExPredMarginInFreeze, "tclient-pred-margin-in-freeze", Localize("Use a fixed prediction margin while frozen"), &g_Config.m_ExPredMarginInFreeze, &Row, LineSize);
	if(const auto PredMarginInFreezeRevealScope = SettingsDependentRows::Reveal("pred-margin-in-freeze", this, Flow, g_Config.m_ExPredMarginInFreeze))
	{
		if(Flow.Control("frozen-margin", LineSize, Button, RowSpacing))
			DoSettingsScrollbarOption(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, "tclient-frozen-margin", &g_Config.m_ExPredMarginInFreezeAmount, &g_Config.m_ExPredMarginInFreezeAmount, &Button, Localize("Frozen prediction margin"), 0, 100, &CUi::ms_LinearScrollbarScale, 0, "ms");
	}
	if(MeasureScope)
	{
		CSettingsContentLayoutCache Cache;
		return Cache.Resolve(vRows, Content.w, 0, {})->Height();
	}
	return Content.y - StartY;
}

float CMenus::LayoutTClientAntiPingSmoothingCard(const ex_card_catalog::SExCardBuildContext &Ctx, CUIRect &Content, bool Render)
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
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExAntiPingImproved, "tclient-antiping-improved", Localize("Use new smoothing algorithm"), &g_Config.m_ExAntiPingImproved, &Row, LineSize);
	if(Flow.Control("stable-direction", LineSize, Row, RowSpacing))
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExAntiPingStableDirection, "tclient-antiping-stable-direction", Localize("Optimistic prediction along stable direction"), &g_Config.m_ExAntiPingStableDirection, &Row, LineSize);
	if(Flow.Control("negative-buffer", LineSize, Row, RowSpacing))
	{
		// 行尾说明挂在开关左侧的标签列右端：整行右缘就是开关本身，贴过去会互相压住。
		// 开关只画本行顶部 LineSize 那一档，且下面的按钮调用会消耗 Row，所以先量出这一列。
		const CUIRect HintColumn = ui_widget::ResolveSwitchRowLabelColumn(CUIRect{Row.x, Row.y, Row.w, LineSize}, Ctx.m_Metrics.m_BodySize);
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExAntiPingNegativeBuffer, "tclient-antiping-negative-buffer", Localize("Negative stability buffer"), &g_Config.m_ExAntiPingNegativeBuffer, &Row, LineSize);
		// 约定 B：原来的括号注解塞在标签里，改成同一行的行尾说明——标签只留正题，
		// 注解常显、小一档字号、次要色，且不占独立行高。
		if(Flow.Drawing())
			DoSettingsInlineHint(Ui(), "negative-buffer", HintColumn, 0.0f, Localize("for Gores"), Ctx.m_Metrics.m_SmallSize);
	}
	if(Flow.Control("uncertainty", LineSize, Button, RowSpacing))
	{
		const float BodySize = CurrentSettingsContentMetrics().m_BodySize;
		const IUiContext InputCtx = SettingsUiContext("settings_slider_input", BodySize / ui_token::font::BODY);
		DoBoundedTClientNumericField(*this, InputCtx, m_TClientSettingsTab, "tclient-antiping-uncertainty-scale", g_Config.m_ExAntiPingUncertaintyScale, Button, 50, 400,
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
	static CLineInput s_BeforeConnect(g_Config.m_ExExecuteOnConnect, sizeof(g_Config.m_ExExecuteOnConnect));
	static CLineInput s_OnConnect(g_Config.m_ExExecuteOnJoin, sizeof(g_Config.m_ExExecuteOnJoin));
	static CLineInput s_RunOnJoinInput(g_Config.m_ClRunOnJoin, sizeof(g_Config.m_ClRunOnJoin));
	CommandRow("before-connect", Localize("Execute before connecting"), s_BeforeConnect, g_Config.m_ExExecuteOnConnect, Localize("Console command"));
	CommandRow("on-connect", Localize("Execute on connect"), s_OnConnect, g_Config.m_ExExecuteOnJoin, Localize("Console command"));
	CUIRect Row;
	if(Flow.Control("join-delay", Metrics.m_LineHeight, Row, Gap))
		DoBoundedTClientNumericField(*this, InputCtx, DDNET_TAB_GENERAL, "join-delay", g_Config.m_ExExecuteOnJoinDelay, Row, 140, 2000,
			{.m_pLabel = Localize("Delay"), .m_pSuffix = "ms", .m_FontSize = Metrics.m_BodySize, .m_ValueMultiplier = 20, .m_InputMin = 7, .m_InputMax = 50000}, SETTINGS_DDNET);
	CommandRow("run-on-join-input", Localize("Run on join"), s_RunOnJoinInput, g_Config.m_ClRunOnJoin, Localize("Chat command (e.g. showall 1)"));
}

float CMenus::LayoutTClientVotingCard(const ex_card_catalog::SExCardBuildContext &Ctx, CUIRect &Content, bool Render)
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
		int AutoMapVote = std::clamp(g_Config.m_ExAutoVoteWhenFar, 0, 2);
		if(DoSettingsLine_RadioMenu(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, Row, "tclient-auto-map-vote-label", Localize("Auto map vote"), s_vAutoMapVoteButtons, {"tclient-auto-map-vote-off", "tclient-auto-map-vote-agree", "tclient-auto-map-vote-reject"}, {Localize("Off"), Localize("Auto agree vote"), Localize("Auto reject vote")}, {0, 2, 1}, AutoMapVote, ContentMetrics, nullptr, &g_Config.m_ExAutoVoteWhenFar))
			g_Config.m_ExAutoVoteWhenFar = AutoMapVote;
	}
	if(Flow.Control("min-time", LineSize, Button, RowSpacing))
	{
		const float BodySize = CurrentSettingsContentMetrics().m_BodySize;
		const IUiContext InputCtx = SettingsUiContext("settings_slider_input", BodySize / ui_token::font::BODY);
		DoBoundedTClientNumericField(*this, InputCtx, m_TClientSettingsTab, "tclient-auto-vote-minimum-time", g_Config.m_ExAutoVoteWhenFarTime, Button, 1, 20,
			{.m_pLabel = Localize("Minimum time"), .m_pSuffix = Localize(" min"), .m_FontSize = BodySize, .m_InputMin = 0, .m_InputMax = 20});
	}

	if(Flow.Control("vote-message", LineSize, VoteMessage, RowSpacing))
	{
		VoteMessage.VSplitMid(&Label, &VoteMessage);
		DoSettingsMenuLabel(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, nullptr, &Label, Localize("Message to send in chat:"), FontSize, TEXTALIGN_ML);
		static CLineInput s_VoteMessage(g_Config.m_ExAutoVoteWhenFarMessage, sizeof(g_Config.m_ExAutoVoteWhenFarMessage));
		ui_widget::InputField(TClientVotingTextInputCtx, &s_VoteMessage, VoteMessage, Localize("Leave empty to disable"), EditBoxFontSize, nullptr, true);
	}
	if(MeasureScope)
	{
		CSettingsContentLayoutCache Cache;
		return Cache.Resolve(vRows, Content.w, 0, {})->Height();
	}
	return Content.y - StartY;
}

float CMenus::LayoutTClientFinishNameCard(const ex_card_catalog::SExCardBuildContext &Ctx, CUIRect &Content, bool Render)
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
		DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&g_Config.m_ExChangeNameNearFinish, "tclient-change-name-near-finish", Localize("Attempt to change your name when near finish"), &g_Config.m_ExChangeNameNearFinish, &ToggleRow, LineSize);
	if(const auto FinishNameRevealScope = SettingsDependentRows::Reveal("finish-name", this, Flow, g_Config.m_ExChangeNameNearFinish))
	{
		if(Flow.Control("finish-name", LineSize, FinishNameBox, RowSpacing))
		{
			FinishNameBox.VSplitMid(&Label, &Button);
			DoSettingsMenuLabel(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, nullptr, &Label, Localize("Finish Name:"), FontSize, TEXTALIGN_ML);
			static CLineInput s_FinishName(g_Config.m_ExFinishName, sizeof(g_Config.m_ExFinishName));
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
