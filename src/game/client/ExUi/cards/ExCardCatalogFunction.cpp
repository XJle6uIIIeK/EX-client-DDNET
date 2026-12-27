#include <game/client/components/exclient/unspec_command.h>
#include "ExCardCatalogFunctionMetrics.h"
#include "ExCardCatalogInternal.h"

#include <engine/shared/config.h>

#include <game/client/ExUi/SettingsPageLayout.h>
#include <game/client/ExUi/UiForms.h>
#include <game/client/ExUi/UiTokens.h>
#include <game/client/components/menus.h>
#include <game/client/components/exclient/word_filter_list.h>
#include <game/client/gameclient.h>
#include <game/localization.h>

#include <algorithm>
#include <cmath>

void CMenus::RenderExFunctionBlockWordsContent(CUIRect &Content, float UiScale, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	CSettingsContentLayoutFlow Flow(Content);
	CUIRect Row, LabelColumn, ControlColumn;
	// 行距由每行自己声明（声明阶段记到上一行末尾），行后不再补 Space。
	// 条件块是否声明由展开状态决定，所以块前那一档也由块内第一行自己带；
	// 块收起时这一档改由块后面的行声明，两条路径都只有一档。
	auto RenderCheckbox = [this, &Flow, &Row, LineHeight, LineSpacing, PrewarmOnly](const void *pId, const char *pText, int *pValue) {
		if(Flow.Control(pText, LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
			RenderExFunctionCheckbox(pId, pText, Localize(pText), pValue, &Row, PrewarmOnly);
	};
	RenderCheckbox(&g_Config.m_ExBlockWordsShowConsole, Localizable("Show blocked words in console"), &g_Config.m_ExBlockWordsShowConsole);
	static CButtonContainer s_BlockWordsConsoleColorId;
	// 色块行只按按钮高度占位、行距自己声明：ConsumedHeight 自带的那档行尾间距会和下一行叠成双倍。
	if(Flow.Control("console-color", CurrentSettingsContentMetrics().m_ButtonHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		DoLine_ColorPicker(&s_BlockWordsConsoleColorId, CurrentSettingsContentMetrics(), &Row, Localize("Console color"), &g_Config.m_ExBlockWordsConsoleColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ExBlockWordsConsoleColor)), false);
	RenderCheckbox(&g_Config.m_ExPublicBlockWords, Localizable("Use public word filter"), &g_Config.m_ExPublicBlockWords);
	// 公共词表的计数与状态说明：开关关掉就整块不声明，打开时按展开进度长高、下面的行让位。
	if(const auto PublicWordFilterRevealScope = SettingsDependentRows::Reveal("public-word-filter", this, Flow, g_Config.m_ExPublicBlockWords))
	{
		const auto &PublicWords = GameClient()->m_Chat.PublicWordFilter();
		char aCount[128];
		str_format(aCount, sizeof(aCount), Localize("Public words: %d"), static_cast<int>(PublicWords.Words().size()));
		const char *pStatus = PublicWords.Refreshing()     ? Localize("Updating public word list...") :
				      !PublicWords.Error().empty() ? Localize(PublicWords.Error().c_str()) :
								     Localize("Public words match literal text in incoming player chat.");

		// 说明行统一取小字档；测量与绘制共用同一个字号变量，不再借正文字号。
		const float HintSize = CurrentSettingsContentMetrics().m_SmallSize;
		auto Measure = [this](const char *pText, float Width, float Size) { return TextRender()->TextBoundingBox(Size, pText, -1, Width).m_H; };
		auto Render = [this, HintSize](const CUIRect &Rect, const char *pText) { Ui()->DoLabel(&Rect, pText, HintSize, TEXTALIGN_ML, {.m_MaxWidth = Rect.w}); };
		// 块内第一行是 Flow.Text（没有行前间距参数），进块这一档只能由块内 Space 声明：
		// 它跟着展开系数一起缩放，块收起时归零，空出来的位置由下一行自己的行前间距顶上。
		Flow.Space(ui_token::settings::RowGap(LineSpacing));
		Flow.Text("public-word-filter-count", aCount, 0.0f, HintSize, ui_token::settings::RowGap(LineSpacing), Measure, Render, LineHeight);
		// 末行的行尾间距由下一行自己声明，这里置 0，避免同一处叠成双倍。
		Flow.Text("public-word-filter-status", pStatus, 0.0f, HintSize, 0.0f, Measure, Render, LineHeight);
	}
	RenderCheckbox(&g_Config.m_ExBlockWordsEnabled, Localizable("Enable word filter list"), &g_Config.m_ExBlockWordsEnabled);

	const int BlockWordsAction = g_Config.m_ExBlockWordsAction;
	if(Flow.Control("exclient-word-filter-action", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
	{
		SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
		DoSettingsMenuLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_GAMEPLAY, EXCLIENT_SETTINGS_TAB_GAMEPLAY, "exclient-word-filter-action", &LabelColumn, Localize("Behavior"), BodySize, TEXTALIGN_ML, {}, (int)LabelColumn.w);
		static CButtonContainer s_aBlockWordsActionButtons[2];
		const char *apActionLabels[] = {Localize("Replace mode"), Localize("Hide player messages")};
		const int NewAction = DoSegmentedChoice(s_aBlockWordsActionButtons, apActionLabels, std::size(apActionLabels), BlockWordsAction, ControlColumn, ui_token::radius::BASE, nullptr, BodySize, &g_Config.m_ExBlockWordsAction);
		if(Flow.Input() && !PrewarmOnly && !Ui()->RenderOnly() && NewAction >= 0 && NewAction != BlockWordsAction)
			g_Config.m_ExBlockWordsAction = NewAction;
	}
	// 块前这一档改由块内第一行自己声明：文件行 helper 也自带行距了，
	// 块外再留一档会在块收起时叠成双倍。
	if(const auto BlockWordsReplaceRevealScope = SettingsDependentRows::Reveal("block-words-replace", this, Flow, g_Config.m_ExBlockWordsAction == 0))
	{
		RenderCheckbox(&g_Config.m_ExBlockWordsMultiReplace, Localizable("Use multi-char replacement based on word length"), &g_Config.m_ExBlockWordsMultiReplace);

		if(Flow.Control("exclient-word-filter-replacement-chars", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		{
			static CLineInputBuffered<8> s_BlockWordsReplaceInput;
			static bool s_BlockWordsReplaceInited = false;
			if(!s_BlockWordsReplaceInited)
			{
				s_BlockWordsReplaceInput.Set(g_Config.m_ExBlockWordsReplacementChar);
				s_BlockWordsReplaceInited = true;
			}
			else if(!s_BlockWordsReplaceInput.IsActive() && str_comp(s_BlockWordsReplaceInput.GetString(), g_Config.m_ExBlockWordsReplacementChar) != 0)
			{
				s_BlockWordsReplaceInput.Set(g_Config.m_ExBlockWordsReplacementChar);
			}
			s_BlockWordsReplaceInput.SetEmptyText("*");
			IUiContext ReplacementInputCtx = SettingsUiContext("settings_exclient_block_words_text_inputs", UiScale);
			SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
			DoSettingsMenuLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_GAMEPLAY, EXCLIENT_SETTINGS_TAB_GAMEPLAY, "exclient-word-filter-replacement-chars", &LabelColumn, Localize("Replacement chars"), BodySize, TEXTALIGN_ML, {}, (int)LabelColumn.w);
			if(ui_widget::InputField(ReplacementInputCtx, &s_BlockWordsReplaceInput, ControlColumn, "*", BodySize))
			{
				char aReplacement[8];
				str_utf8_truncate(aReplacement, sizeof(aReplacement), s_BlockWordsReplaceInput.GetString(), 1);
				if(aReplacement[0] == '\0')
					str_copy(aReplacement, "*", sizeof(aReplacement));
				str_copy(g_Config.m_ExBlockWordsReplacementChar, aReplacement, sizeof(g_Config.m_ExBlockWordsReplacementChar));
			}
		}

		if(Flow.Control("exclient-word-filter-match-mode", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		{
			SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
			DoSettingsMenuLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_GAMEPLAY, EXCLIENT_SETTINGS_TAB_GAMEPLAY, "exclient-word-filter-match-mode", &LabelColumn, Localize("Mode"), BodySize, TEXTALIGN_ML, {}, (int)LabelColumn.w);
			static CButtonContainer s_aBlockWordsModeButtons[3];
			const char *apModeLabels[] = {Localize("Regular expression"), Localize("Literal"), Localize("Both")};
			const int NewMode = DoSegmentedChoice(s_aBlockWordsModeButtons, apModeLabels, std::size(apModeLabels), g_Config.m_ExBlockWordsMode, ControlColumn, ui_token::radius::BASE, nullptr, BodySize, &g_Config.m_ExBlockWordsMode);
			if(Flow.Input() && !PrewarmOnly && !Ui()->RenderOnly() && NewMode >= 0 && NewMode != g_Config.m_ExBlockWordsMode)
				g_Config.m_ExBlockWordsMode = NewMode;
		}
	}

	// 单词表文件 helper 的每一行自己声明行距（已改成 A 型），块后不再补边界行距。
	RenderExWordFilterFileContent(Content, false, LineHeight, LineSpacing, BodySize);
	static CLineInputBuffered<ExWordFilterList::INLINE_CAPACITY> s_BlockWordsInput;
	static bool s_BlockWordsInited = false;
	if(Flow.Input() && !PrewarmOnly && !Ui()->RenderOnly() && !s_BlockWordsInited)
	{
		s_BlockWordsInput.Set(g_Config.m_ExBlockWordsList);
		s_BlockWordsInited = true;
	}
	else if(Flow.Input() && !PrewarmOnly && !Ui()->RenderOnly() && !s_BlockWordsInput.IsActive() && str_comp(s_BlockWordsInput.GetString(), g_Config.m_ExBlockWordsList) != 0)
	{
		s_BlockWordsInput.Set(g_Config.m_ExBlockWordsList);
	}
	s_BlockWordsInput.SetEmptyText(Localize("Separate with commas"));
	const float InputLineSpacing = std::clamp(2.0f * UiScale, 1.0f, 2.0f);
	const auto InputLayout = ResolveSettingsControlRowLayout(Content, CurrentSettingsContentMetrics());
	const char *pWords = s_BlockWordsInited ? s_BlockWordsInput.GetString() : g_Config.m_ExBlockWordsList;
	if(Flow.MeasuredControl("exclient-word-filter-label", pWords, LineHeight, BodySize, InputLayout.m_ControlRect.x - Content.x, InputLineSpacing, 2.0f, Row,
		   [this](const SSettingsContentRowDeclaration &Declaration, float Width) {
			   return ex_card_catalog::CalcQiaFenInputHeight(TextRender(), Declaration.m_Text.c_str(), Width, Declaration.m_FontSize, Declaration.m_TextLineSpacing, Declaration.m_MinimumHeight);
		   }))
	{
		SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
		DoSettingsMenuLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_GAMEPLAY, EXCLIENT_SETTINGS_TAB_GAMEPLAY, "exclient-word-filter-label", &LabelColumn, Localize("Word Filter"), BodySize, TEXTALIGN_ML, {}, (int)LabelColumn.w);
		IUiContext ListInputCtx = SettingsUiContext("exclient_block_words_input", UiScale);
		ui_widget::SInputFieldOptions InputOptions;
		InputOptions.m_Mode = ui_widget::EInputFieldMode::MULTILINE;
		// 多行词表是整块可替换内容：宽输入框保留清除叉，走「再点确认」链路。
		InputOptions.m_Clearable = true;
		InputOptions.m_pPlaceholder = Localize("Separate with commas");
		InputOptions.m_FontSize = BodySize;
		InputOptions.m_LineSpacing = InputLineSpacing;
		InputOptions.m_TextAlign = TEXTALIGN_ML;
		if(ui_widget::InputField(ListInputCtx, &s_BlockWordsInput, ControlColumn, InputOptions).m_Changed)
		{
			str_copy(g_Config.m_ExBlockWordsList, s_BlockWordsInput.GetString(), sizeof(g_Config.m_ExBlockWordsList));
		}
	}
}

void CMenus::RenderExFunctionHJAssistContent(CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	CSettingsContentLayoutFlow Flow(Content);
	CUIRect Row, LabelColumn, ControlColumn;
	// 行距由行自己声明，行后不再补 Space：卡底和下一行的间距都由下一行自己给出。
	const auto RenderCheckbox = [this, &Flow, &Row, LineHeight, LineSpacing, PrewarmOnly](const char *pText, int *pValue) {
		if(Flow.Control(pText, LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
			RenderExFunctionCheckbox(pValue, pText, Localize(pText), pValue, &Row, PrewarmOnly);
	};
	RenderCheckbox(Localizable("Auto unspec on unfreeze"), &g_Config.m_ExAutoUnspecOnUnfreeze);
	RenderCheckbox(Localizable("Auto unspec both tees when either is hammered awake"), &g_Config.m_ExAutoUnspecBothOnUnfreeze);
	if(const auto UnspecRows = SettingsDependentRows::Reveal("unspec-command", this, Flow, g_Config.m_ExAutoUnspecOnUnfreeze || g_Config.m_ExAutoUnspecBothOnUnfreeze))
	{
		if(Flow.Control("unspec-command-input", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		{
			SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
			DoSettingsMenuLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_GAMEPLAY, EXCLIENT_SETTINGS_TAB_GAMEPLAY, "unspec-command-label", &LabelColumn, Localize("Unspec command"), BodySize, TEXTALIGN_ML);
			static CLineInput s_UnspecCommand(ExUnspec::g_aCommand, sizeof(ExUnspec::g_aCommand));
			auto InputCtx = SettingsUiContext("hj_unspec_command", BodySize / ui_token::font::BODY);
			ui_widget::InputField(InputCtx, &s_UnspecCommand, ControlColumn, "zoom", BodySize, nullptr, true);
		}
	}
	RenderCheckbox(Localizable("Auto switch to the tee that got unfrozen"), &g_Config.m_ExAutoSwitchOnUnfreeze);
	RenderCheckbox(Localizable("Automatically close the current chat after waking from freeze"), &g_Config.m_ExAutoCloseChatOnUnfreeze);
	RenderCheckbox(Localizable("Show wake-up popup on the other tee"), &g_Config.m_ExFreezeWakeupPopup);
	RenderCheckbox(Localizable("Auto-lock after joining lockable team"), &g_Config.m_ExAutoTeamLock);
	if(const auto AutoTeamLockRevealScope = SettingsDependentRows::Reveal("auto-team-lock", this, Flow, g_Config.m_ExAutoTeamLock))
	{
		if(Flow.Control("hj-assist-1", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		{
			SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
			DoSettingsMenuLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_GAMEPLAY, EXCLIENT_SETTINGS_TAB_GAMEPLAY, "exclient-hj-assist-lock-delay", &LabelColumn, Localize("Auto-lock delay (seconds)"), BodySize, TEXTALIGN_ML, {}, (int)LabelColumn.w);
			static int s_ExAutoTeamLockDelayInputId;
			RenderExSettingsSliderWithValueInput(&s_ExAutoTeamLockDelayInputId, ControlColumn, &g_Config.m_ExAutoTeamLockDelay, 0, 30, "s", PrewarmOnly);
		}
	}
	RenderCheckbox(Localizable("Fade spectators in water"), &g_Config.m_ExPausedSpectatorFade);
	if(const auto PausedSpectatorFadeRevealScope = SettingsDependentRows::Reveal("paused-spectator-fade", this, Flow, g_Config.m_ExPausedSpectatorFade))
	{
		if(Flow.Control("hj-assist-2", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		{
			SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
			DoSettingsMenuLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_GAMEPLAY, EXCLIENT_SETTINGS_TAB_GAMEPLAY, "exclient-hj-assist-spectator-alpha", &LabelColumn, Localize("Spectator opacity"), BodySize, TEXTALIGN_ML, {}, (int)LabelColumn.w);
			static int s_ExPausedSpectatorAlphaInputId;
			RenderExSettingsSliderWithValueInput(&s_ExPausedSpectatorAlphaInputId, ControlColumn, &g_Config.m_ExPausedSpectatorAlpha, 0, 100, "%", PrewarmOnly);
		}
	}
	RenderCheckbox(Localizable("Show dummy distance link"), &g_Config.m_ExDummyDistanceLink);
	if(const auto RevealScope = SettingsDependentRows::Reveal("distance-link", this, Flow, g_Config.m_ExDummyDistanceLink))
	{
		if(Flow.Control("hj-assist-link-style", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		{
			SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
			DoSettingsMenuLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_GAMEPLAY, EXCLIENT_SETTINGS_TAB_GAMEPLAY, "hj-assist-link-style", &LabelColumn, Localize("Link style"), BodySize, TEXTALIGN_ML, {}, (int)LabelColumn.w);
			static CButtonContainer s_aStyleButtons[2];
			const char *apLabels[] = {Localize("Line"), Localize("Droplet")};
			const int Style = DoSegmentedChoice(s_aStyleButtons, apLabels, std::size(apLabels), g_Config.m_ExDummyDistanceLinkStyle, ControlColumn, ui_token::radius::BASE, nullptr, BodySize, &g_Config.m_ExDummyDistanceLinkStyle);
			if(Flow.Input() && !PrewarmOnly && !Ui()->RenderOnly() && Style >= 0)
				g_Config.m_ExDummyDistanceLinkStyle = Style;
		}
	}
}

// 功能分类卡片统一声明内容行；原页面与搜索页共享同帧输入、最终布局和绘制。
namespace ex_card_catalog
{
	uint64_t BlockWordsLayoutRevision()
	{
		// 原页面和搜索页都从配置同步，不依赖先打开功能页来刷新高度。
		static std::string s_PreviousWords;
		static uint64_t s_Revision = 1;
		if(s_PreviousWords != g_Config.m_ExBlockWordsList)
		{
			s_PreviousWords = g_Config.m_ExBlockWordsList;
			++s_Revision;
		}
		return s_Revision;
	}

	bool BuildFunctionCard(const SExCardBuildContext &Ctx, const ex_module::EExModuleId Id, SSettingsCardDefinition &Out)
	{
		using ex_module::EExModuleId;
		CMenus *pMenus = Ctx.m_pMenus;
		const SSettingsContentMetrics Metrics = Ctx.m_Metrics;
		const float LineHeight = Metrics.m_LineHeight;
		const float BodySize = Metrics.m_BodySize;
		const float LineSpacing = Metrics.m_LineSpacing;
		const float LabelWidth = Ctx.m_LabelWidth;
		const float UiScale = Metrics.m_UiScale;
		const float ButtonHeight = Metrics.m_ButtonHeight;
		const float CardPadding = Ctx.m_Padding;
		const float CardCornerRadius = Ctx.m_CornerRadius;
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
		case EExModuleId::GoresActor:
			Add(Id, "ex:gores_actor", "Gores Actor", "Send emoticon in water", [pMenus, LineHeight, LineSpacing, ReadOnly](CUIRect &Content) { ex_card_catalog::ExCardRenderHook::RenderExFunctionGoresActorContent(pMenus, Content, LineHeight, LineSpacing, ReadOnly); });
			return true;
		case EExModuleId::Gores:
			Add(Id, "ex:gores", "Gores Mode", "Gores auto weapon switch", [pMenus, LineHeight, BodySize, LineSpacing, LabelWidth, ReadOnly](CUIRect &Content) { ex_card_catalog::ExCardRenderHook::RenderExFunctionGoresContent(pMenus, Content, LineHeight, BodySize, LineSpacing, LabelWidth, ReadOnly); });
			return true;
		case EExModuleId::AxiomGores:
			Add(Id, "ex:axiom_gores", "Moving tiles", "Moving tiles and prediction", [pMenus, LineHeight, BodySize, LineSpacing, LabelWidth, ReadOnly](CUIRect &Content) { ex_card_catalog::ExCardRenderHook::RenderExFunctionAxiomGoresContent(pMenus, Content, LineHeight, BodySize, LineSpacing, LabelWidth, ReadOnly); });
			return true;
		case EExModuleId::Emoticons:
			Add(Id, "ex:emoticons", "Emoticons", "Large emoticons and launch mode", [pMenus, LineHeight, BodySize, LineSpacing, LabelWidth](CUIRect &Content) { ex_card_catalog::ExCardRenderHook::RenderExFunctionEmoticonsContent(pMenus, Content, LineHeight, BodySize, LineSpacing, LabelWidth); });
			return true;
		case EExModuleId::MiniFeatures:
		{
			const auto RenderMiniFeatures = [pMenus, LineHeight, BodySize, LineSpacing, LabelWidth](CUIRect &Content, const bool PrewarmOnly) {
				ExCardRenderHook::RenderExFunctionMiniFeaturesContent(pMenus, Content, LineHeight, BodySize, LineSpacing, LabelWidth, PrewarmOnly);
			};
			Add(Id, "ex:mini_features", "Teams and servers", "Manage invitations and server messages",
				[RenderMiniFeatures, ReadOnly](CUIRect &Content) { RenderMiniFeatures(Content, ReadOnly); });
			return true;
		}
		case EExModuleId::BetterScoreboard:
			Add(Id, "ex:better_scoreboard", "Better scoreboard", "Scoreboard", [pMenus, LineHeight, BodySize, LineSpacing, LabelWidth, ReadOnly](CUIRect &Content) { ex_card_catalog::ExCardRenderHook::RenderExFunctionBetterScoreboardContent(pMenus, Content, LineHeight, BodySize, LineSpacing, LabelWidth, ReadOnly); });
			return true;
		case EExModuleId::FriendNotify:
		{
			const auto RenderFriendNotify = [pMenus, LineHeight, BodySize, LineSpacing, LabelWidth](CUIRect &Content, const bool PrewarmOnly) {
				CSettingsContentLayoutFlow Flow(Content);
				CUIRect Row;
				// 行距由行自己声明；这是本卡第一行，声明阶段会自动归零。
				if(Flow.Control("spectator-friends-first", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
					ExCardRenderHook::RenderExFunctionCheckboxRow(pMenus, Row, LineHeight, 0, &g_Config.m_ExSpectatorFriendsFirst, "List friends first in the spectator menu", Localize("List friends first in the spectator menu"), &g_Config.m_ExSpectatorFriendsFirst, PrewarmOnly);
				ExCardRenderHook::RenderExFunctionFriendNotifyContent(pMenus, Content, LineHeight, BodySize, LineSpacing, LabelWidth, PrewarmOnly);
			};
			Add(Id, "ex:friend_notify", "Friend Notifications", "Friend online and join notifications",
				[RenderFriendNotify, ReadOnly](CUIRect &Content) { RenderFriendNotify(Content, ReadOnly); });
			return true;
		}
		case EExModuleId::BlockWords:
			Add(Id, "ex:block_words", "Word Filter", "Chat word filtering", [pMenus, UiScale, LineHeight, BodySize, LineSpacing, LabelWidth, ReadOnly](CUIRect &Content) { ex_card_catalog::ExCardRenderHook::RenderExFunctionBlockWordsContent(pMenus, Content, UiScale, LineHeight, BodySize, LineSpacing, LabelWidth, ReadOnly); });
			return true;
		case EExModuleId::QiaFen:
			Add(Id, "ex:qiafen", "Keyword Reply", "I am a robot", [pMenus, UiScale, LineHeight, BodySize, LineSpacing, LabelWidth, ReadOnly](CUIRect &Content) { ex_card_catalog::ExCardRenderHook::RenderExFunctionKeywordReplyContent(pMenus, Content, UiScale, LineHeight, BodySize, LineSpacing, LabelWidth, ReadOnly); });
			return true;
		case EExModuleId::PieMenu:
			Add(Id, "ex:pie_menu", "Pie Menu", "Quick action menu for players", [pMenus, UiScale, LineHeight, BodySize, LineSpacing, LabelWidth, ButtonHeight, CardPadding, CardCornerRadius, ReadOnly](CUIRect &Content) {
				ex_card_catalog::ExCardRenderHook::RenderExFunctionPieMenuContent(pMenus, Content, UiScale, LineHeight, BodySize, LineSpacing, LabelWidth, ButtonHeight, CardPadding, CardCornerRadius, ReadOnly);
			});
			return true;
		case EExModuleId::Synchronization:
		case EExModuleId::VoiceChat:
		{
			const bool Voice = Id == EExModuleId::VoiceChat;
			Add(Id, Voice ? "ex:voice_chat" : "ex:sync", Voice ? "Voice chat" : "Synchronization", Voice ? "Steam voice chat" : "Share packs with EX players",
				[pMenus, Voice, ReadOnly](CUIRect &Content) { ex_card_catalog::ExCardRenderHook::RenderExPeerSettings(pMenus, Content, Voice, ReadOnly); });
			return true;
		}
		case EExModuleId::HJAssist:
		{
			const auto RenderHJAssist = [pMenus, LineHeight, BodySize, LineSpacing, LabelWidth](CUIRect &Content, const bool PrewarmOnly) { ex_card_catalog::ExCardRenderHook::RenderExFunctionHJAssistContent(pMenus, Content, LineHeight, BodySize, LineSpacing, LabelWidth, PrewarmOnly); };
			Add(Id, "ex:hj_assist", "HJ Assist", "What's done is done, no use saying more",
				[RenderHJAssist, ReadOnly](CUIRect &Content) { RenderHJAssist(Content, ReadOnly); });
			return true;
		}
		case EExModuleId::SoloSplit:
		{
			const auto RenderSoloSplit = [pMenus, LineHeight, BodySize, LineSpacing, LabelWidth](CUIRect &Content, const bool PrewarmOnly) { ex_card_catalog::ExCardRenderHook::RenderExFunctionSoloSplitContent(pMenus, Content, LineHeight, BodySize, LineSpacing, LabelWidth, PrewarmOnly); };
			Add(Id, "ex:solo_split", "Solo Split", "Split main and dummy into different teams for solo-play",
				[RenderSoloSplit, ReadOnly](CUIRect &Content) { RenderSoloSplit(Content, ReadOnly); });
			return true;
		}
		default:
			return false;
		}
	}
} // namespace ex_card_catalog
