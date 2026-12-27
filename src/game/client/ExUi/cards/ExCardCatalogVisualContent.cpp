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

#include <game/client/ExUi/ExChatBubble.h>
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

void CMenus::RenderExVisualStreamerContent(CUIRect &Content, float LineHeight, float LineSpacing)
{
	SSettingsContentMetrics Metrics = CurrentSettingsContentMetrics();
	Metrics.m_LineHeight = LineHeight;
	Metrics.m_LineSpacing = LineSpacing;
	CSettingsContentLayoutFlow Flow(Content);
	DoSettingsToggleGroup(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_VISUAL, EXCLIENT_SETTINGS_TAB_VISUAL, Content,
		{
			{&g_Config.m_ClStreamerMode, "Hide save codes and QQ message previews", Localize("Hide save codes and QQ message previews")},
			{&g_Config.m_ExStreamerFilterWords, "Filter sensitive words", Localize("Filter sensitive words")},
			{&g_Config.m_ExStreamerHideNames, "Replace non-friend names with ID", Localize("Replace non-friend names with ID")},
			{&g_Config.m_ExStreamerHideSkins, "Replace non-friend skins with default", Localize("Replace non-friend skins with default")},
			{&g_Config.m_ExStreamerScoreboardDefaultFlags, "Use default flags on scoreboard", Localize("Use default flags on scoreboard")},
		},
		Metrics);
	// 组和下面的单词表文件行都改成「行自己声明行距」了：组尾不再补 Space，
	// 单词表首行自己带行前距，这里不需要边界行距。
	RenderExWordFilterFileContent(Content, true, LineHeight, LineSpacing, Metrics.m_BodySize);
}

void CMenus::RenderExVisualWeaponAnimationContent(CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, float ContentGap, bool PrewarmOnly)
{
	CSettingsContentLayoutFlow Flow(Content);
	RenderExVisualCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExWeaponSwitchAnim, "Weapon switch animation", Localize("Weapon switch animation"), &g_Config.m_ExWeaponSwitchAnim);
	RenderExVisualCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExWeaponReloadAnim, "Play a flip animation while reloading weapons", Localize("Play a flip animation while reloading weapons"), &g_Config.m_ExWeaponReloadAnim);
	Flow.Space(ContentGap);

	// 锤子旋转模式：锤子像其他武器一样跟随准星旋转。独立于开关动画选项，
	// 不受上方动画开关 early-return 影响（自视觉页字体区迁移至此武器动画卡片）。
	{
		CUIRect HammerRow, HammerLabel, HammerControl;
		const bool HasHammerRow = Flow.Control("ex-weapon-hammer-mode", LineHeight, HammerRow, ui_token::settings::RowGap(LineSpacing));
		if(HasHammerRow)
		{
			SplitSettingsControlRow(HammerRow, CurrentSettingsContentMetrics(), &HammerLabel, &HammerControl);
			RenderExVisualLabel("exclient-hammer-mode", &HammerLabel, Localize("Hammer Mode"), BodySize);
			static std::vector<const char *> s_HammerModeDropDownNames;
			s_HammerModeDropDownNames = {Localize("Normal", "Hammer Mode"), Localize("Rotate with cursor", "Hammer Mode"), Localize("Rotate with cursor like gun", "Hammer Mode")};
			static CUi::SDropDownState s_HammerModeDropDownState;
			static CScrollRegion s_HammerModeDropDownScrollRegion;
			s_HammerModeDropDownState.m_SelectionPopupContext.m_pScrollRegion = &s_HammerModeDropDownScrollRegion;
			const int HammerMode = std::clamp(g_Config.m_ExHammerRotatesWithCursor, 0, 2);
			const int NewHammerMode = DoSettingsDropDown(&HammerControl, HammerMode, s_HammerModeDropDownNames.data(), s_HammerModeDropDownNames.size(), s_HammerModeDropDownState, {}, &g_Config.m_ExHammerRotatesWithCursor, nullptr, &HammerRow);
			if(g_Config.m_ExHammerRotatesWithCursor != NewHammerMode)
				g_Config.m_ExHammerRotatesWithCursor = NewHammerMode;
		}
	}

	const auto WeaponAnimationRows = SettingsDependentRows::Reveal("weapon-animation", this, Flow, g_Config.m_ExWeaponSwitchAnim || g_Config.m_ExWeaponReloadAnim);
	if(!WeaponAnimationRows)
		return;
	float SectionReveal = 0.0f;
	if(!ex_card_catalog::ExCardRenderHook::PersonalizationReveal(this, Content, "ex:weapon_animation", CurrentSettingsContentMetrics(), &SectionReveal, PrewarmOnly || Ui()->RenderOnly()))
		return;
	const CSettingsContentRevealScope SectionRevealScope(Ui(), Flow, SectionReveal);

	CUIRect Row, LabelColumn, ControlColumn;
	auto RenderValue = [&](const char *pTextId, const char *pText, const void *pInputId, int *pValue, int Min, int Max, const char *pSuffix = "") {
		const bool HasRow = Flow.Control(pTextId, LineHeight, Row, ui_token::settings::RowGap(LineSpacing));
		if(!HasRow)
			return;
		SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
		RenderExVisualLabel(pTextId, &LabelColumn, Localize(pText), BodySize);
		GameClient()->m_Tooltips.DoSettingsToolTipForConfig(pInputId, &Row, pValue, &LabelColumn);
		RenderExSettingsSliderWithValueInput(pInputId, ControlColumn, pValue, Min, Max, pSuffix, PrewarmOnly);
	};

	if(const auto WeaponReloadRows = SettingsDependentRows::Reveal("weapon-reload", this, Flow, g_Config.m_ExWeaponReloadAnim))
	{
		static int s_ExWeaponReloadAnimProbabilityInputId;
		RenderValue("exclient-weapon-reload-animation-probability", "Weapon reload animation probability", &s_ExWeaponReloadAnimProbabilityInputId, &g_Config.m_ExWeaponReloadAnimProbability, 0, 100, "%");
	}

	if(Flow.Control("ex-weapon-scope", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
	{
		static std::vector<const char *> s_WeaponSwitchAnimScopeDropDownNames;
		s_WeaponSwitchAnimScopeDropDownNames = {Localize("Self only"), Localize("Local"), Localize("All players")};
		static CUi::SDropDownState s_WeaponSwitchAnimScopeDropDownState;
		static CScrollRegion s_WeaponSwitchAnimScopeDropDownScrollRegion;
		s_WeaponSwitchAnimScopeDropDownState.m_SelectionPopupContext.m_pScrollRegion = &s_WeaponSwitchAnimScopeDropDownScrollRegion;
		SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
		RenderExVisualLabel("exclient-weapon-switch-animation-range", &LabelColumn, Localize("Animation range"), BodySize);
		const int Scope = std::clamp(g_Config.m_ExWeaponSwitchAnimScope, 0, 2);
		const int NewScope = DoSettingsDropDown(&ControlColumn, Scope, s_WeaponSwitchAnimScopeDropDownNames.data(), s_WeaponSwitchAnimScopeDropDownNames.size(), s_WeaponSwitchAnimScopeDropDownState, {}, &g_Config.m_ExWeaponSwitchAnimScope, nullptr, &Row);
		if(g_Config.m_ExWeaponSwitchAnimScope != NewScope)
			g_Config.m_ExWeaponSwitchAnimScope = NewScope;
	}

	const auto WeaponSwitchRows = SettingsDependentRows::Reveal("weapon-switch", this, Flow, g_Config.m_ExWeaponSwitchAnim);
	if(!WeaponSwitchRows)
		return;

	static int s_ExWeaponSwitchAnimDurationInputId;
	static int s_ExWeaponSwitchAnimDistanceInputId;
	static int s_ExWeaponSwitchAnimRotationInputId;
	RenderValue("exclient-weapon-switch-duration", "Weapon switch duration", &s_ExWeaponSwitchAnimDurationInputId, &g_Config.m_ExWeaponSwitchAnimDurationMs, 50, 2000, "ms");
	RenderValue("exclient-weapon-switch-distance", "Weapon switch distance", &s_ExWeaponSwitchAnimDistanceInputId, &g_Config.m_ExWeaponSwitchAnimDistance, 0, 100);
	RenderValue("exclient-weapon-switch-rotation", "Weapon switch rotation", &s_ExWeaponSwitchAnimRotationInputId, &g_Config.m_ExWeaponSwitchAnimRotation, 0, 1440, "deg");

	if(Flow.Control("ex-weapon-easing", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
	{
		SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
		RenderExVisualLabel("exclient-weapon-switch-easing", &LabelColumn, Localize("Weapon switch easing"), BodySize);
		static std::vector<const char *> s_WeaponSwitchAnimEasingDropDownNames;
		s_WeaponSwitchAnimEasingDropDownNames = {Localize("Ease out cubic"), Localize("Elastic back"), Localize("Linear"), Localize("Ease in out quad")};
		static CUi::SDropDownState s_WeaponSwitchAnimEasingDropDownState;
		static CScrollRegion s_WeaponSwitchAnimEasingDropDownScrollRegion;
		s_WeaponSwitchAnimEasingDropDownState.m_SelectionPopupContext.m_pScrollRegion = &s_WeaponSwitchAnimEasingDropDownScrollRegion;
		const int Easing = std::clamp(g_Config.m_ExWeaponSwitchAnimEasing, 0, 3);
		const int NewEasing = DoSettingsDropDown(&ControlColumn, Easing, s_WeaponSwitchAnimEasingDropDownNames.data(), s_WeaponSwitchAnimEasingDropDownNames.size(), s_WeaponSwitchAnimEasingDropDownState, {}, &g_Config.m_ExWeaponSwitchAnimEasing, nullptr, &Row);
		if(g_Config.m_ExWeaponSwitchAnimEasing != NewEasing)
			g_Config.m_ExWeaponSwitchAnimEasing = NewEasing;
	}
}

void CMenus::RenderExVisualChatBubbleContent(CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	CSettingsContentLayoutFlow Flow(Content);
	RenderExVisualCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExChatBubble, "exclient-chat-bubble-enable", Localize("Show chat bubbles above players"), &g_Config.m_ExChatBubble);
	const auto ChatBubbleRows = SettingsDependentRows::Reveal("chat-bubble", this, Flow, g_Config.m_ExChatBubble);
	if(!ChatBubbleRows)
		return;

	CUIRect StyleRow, StyleLabel, StyleControl;
	// 行距由行自己声明（声明阶段记到上一行末尾），行后不再补 Space。
	if(Flow.Control("ex-chat-bubble-style", LineHeight, StyleRow, ui_token::settings::RowGap(LineSpacing)))
	{
		SplitSettingsControlRow(StyleRow, CurrentSettingsContentMetrics(), &StyleLabel, &StyleControl);
		RenderExVisualLabel("ex-chat-bubble-style-label", &StyleLabel, Localize("Style"), BodySize);
		const char *apStyles[] = {Localize("Comic dialogue"), Localize("Candy gradient"), Localize("Cloud bubble"), Localize("Default")};
		static CUi::SDropDownState s_StyleState;
		static CScrollRegion s_StyleScroll;
		s_StyleState.m_SelectionPopupContext.m_pScrollRegion = &s_StyleScroll;
		const int Selected = DoSettingsDropDown(&StyleControl, std::clamp(g_Config.m_ExChatBubbleStyle, 0, ex_chat_bubble::STYLE_COUNT - 1), apStyles, std::size(apStyles), s_StyleState, {}, &g_Config.m_ExChatBubbleStyle, nullptr, &StyleRow);
		if(Flow.Input() && !PrewarmOnly && !Ui()->RenderOnly())
			g_Config.m_ExChatBubbleStyle = Selected;
	}

	CUIRect PreviewRow;
	if(Flow.Control("ex-chat-bubble-preview", LineHeight * 5.0f, PreviewRow, ui_token::settings::RowGap(LineSpacing)) && Flow.Drawing() && !Ui()->DrawingSuppressed())
	{
		CUIRect PreviewLabel, Preview;
		PreviewRow.HSplitTop(LineHeight, &PreviewLabel, &Preview);
		Ui()->DoLabel(&PreviewLabel, Localize("Preview"), BodySize, TEXTALIGN_ML);
		const auto Style = ex_chat_bubble::StyleFromConfig(g_Config.m_ExChatBubbleStyle);
		const float FontSize = static_cast<float>(g_Config.m_ExChatBubbleFontSize);
		const char *pText = Localize("Let's play together!");
		const unsigned int PreviousFlags = TextRender()->GetRenderFlags();
		const ColorRGBA PreviousColor = TextRender()->GetTextColor();
		const ColorRGBA PreviousOutline = TextRender()->GetTextOutlineColor();
		TextRender()->SetRenderFlags(ETextRenderFlags::TEXT_RENDER_FLAG_NO_PIXEL_ALIGNMENT);
		CTextCursor Measure;
		Measure.m_FontSize = FontSize;
		Measure.m_LineWidth = std::max(40.0f, std::min(ex_chat_bubble::MAX_TEXT_WIDTH, Preview.w - 40.0f));
		Measure.m_Flags = 0;
		TextRender()->TextEx(&Measure, pText);
		const vec2 TextSize(Measure.m_LongestLineWidth, Measure.Height());
		const auto Natural = ex_chat_bubble::Layout(vec2(0, 0), TextSize, FontSize, 1.0f, Style);
		const float FullHeight = Natural.m_Size.y * (Style == ex_chat_bubble::EStyle::CLOUD ? 1.25f : 1.0f) + Natural.m_TailHeight + 5.0f;
		const float Scale = std::max(0.0f, std::min({1.0f, (Preview.w - 12.0f) / (Natural.m_Size.x + 8.0f), (Preview.h - 8.0f) / FullHeight}));
		const vec2 Anchor(Preview.x + Preview.w * 0.5f, Preview.y + (Preview.h - FullHeight * Scale) * 0.5f + (FullHeight - 4.0f) * Scale);
		const auto Bubble = ex_chat_bubble::Layout(Anchor, TextSize, FontSize, Scale, Style);
		const auto Colors = ex_chat_bubble::Palette(Style, g_Config.m_ExChatBubbleCustomColors != 0,
			color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ExChatBubbleBgColor, true)), color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ExChatBubbleTextColor, false)), g_Config.m_ExChatBubbleAlpha / 100.0f);
		if(Scale > 0.0f)
		{
			if(Style == ex_chat_bubble::EStyle::CLOUD)
				GameClient()->m_NamePlates.RenderCloudBubble(Bubble, Colors);
			else
				ex_chat_bubble::Render(Graphics(), Bubble, Colors);
			TextRender()->TextColor(Colors.m_Text);
			TextRender()->TextOutlineColor(TextRender()->DefaultTextOutlineColor().WithMultipliedAlpha((g_Config.m_ExChatBubbleCustomColors || Style == ex_chat_bubble::EStyle::DEFAULT) ? Colors.m_Text.a : 0.0f));
			CTextCursor Cursor;
			Cursor.m_FontSize = FontSize * Scale;
			Cursor.m_LineWidth = Measure.m_LineWidth * Scale;
			Cursor.m_Flags = TEXTFLAG_RENDER;
			Cursor.SetPosition(Bubble.m_TextPosition);
			ex_chat_bubble::RenderText(TextRender(), Cursor, pText, Colors.m_Text,
				TextRender()->DefaultTextOutlineColor().WithMultipliedAlpha((g_Config.m_ExChatBubbleCustomColors || Style == ex_chat_bubble::EStyle::DEFAULT) ? Colors.m_Text.a : 0.0f));
		}
		TextRender()->SetRenderFlags(PreviousFlags);
		TextRender()->TextColor(PreviousColor);
		TextRender()->TextOutlineColor(PreviousOutline);
	}

	float SectionReveal = 0.0f;
	if(!ex_card_catalog::ExCardRenderHook::PersonalizationReveal(this, Content, "ex:chat_bubble", CurrentSettingsContentMetrics(), &SectionReveal, PrewarmOnly || Ui()->RenderOnly()))
		return;
	const CSettingsContentRevealScope SectionRevealScope(Ui(), Flow, SectionReveal);

	auto RenderValue = [&](const char *pTextId, const char *pText, const void *pInputId, int *pValue, int Min, int Max, const char *pSuffix = "") {
		CUIRect Row, LabelColumn, ControlColumn;
		const bool HasRow = Flow.Control(pTextId, LineHeight, Row, ui_token::settings::RowGap(LineSpacing));
		if(!HasRow)
			return;
		SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
		RenderExVisualLabel(pTextId, &LabelColumn, Localize(pText), BodySize);
		GameClient()->m_Tooltips.DoSettingsToolTipForConfig(pInputId, &Row, pValue, &LabelColumn);
		RenderExSettingsSliderWithValueInput(pInputId, ControlColumn, pValue, Min, Max, pSuffix, PrewarmOnly);
	};
	static int s_ExChatBubbleDurationInputId;
	static int s_ExChatBubbleAlphaInputId;
	static int s_ExChatBubbleFontSizeInputId;
	RenderValue("exclient-chat-bubble-duration", "Duration", &s_ExChatBubbleDurationInputId, &g_Config.m_ExChatBubbleDuration, 1, 30, "s");
	RenderValue("exclient-chat-bubble-opacity", "Bubble opacity", &s_ExChatBubbleAlphaInputId, &g_Config.m_ExChatBubbleAlpha, 0, 100, "%");
	RenderValue("exclient-chat-bubble-font-size", "Font size", &s_ExChatBubbleFontSizeInputId, &g_Config.m_ExChatBubbleFontSize, 8, 32);

	CUIRect Row, LabelColumn, ControlColumn;
	if(Flow.Control("ex-bubble-animation", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
	{
		SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
		RenderExVisualLabel("exclient-chat-bubble-animation", &LabelColumn, Localize("Animation"), BodySize);
		if(ex_chat_bubble::StyleFromConfig(g_Config.m_ExChatBubbleStyle) == ex_chat_bubble::EStyle::CLOUD)
			RenderExVisualLabel("ex-chat-bubble-cloud-motion", &ControlColumn, Localize("Gather and disperse"), BodySize);
		else
		{
			static std::vector<const char *> s_ChatBubbleAnimDropDownNames;
			s_ChatBubbleAnimDropDownNames = {Localize("Dissolve"), Localize("Shrink"), Localize("Bounce")};
			static CUi::SDropDownState s_ChatBubbleAnimDropDownState;
			static CScrollRegion s_ChatBubbleAnimDropDownScrollRegion;
			s_ChatBubbleAnimDropDownState.m_SelectionPopupContext.m_pScrollRegion = &s_ChatBubbleAnimDropDownScrollRegion;
			const int Animation = DoSettingsDropDown(&ControlColumn, g_Config.m_ExChatBubbleAnimation, s_ChatBubbleAnimDropDownNames.data(), s_ChatBubbleAnimDropDownNames.size(), s_ChatBubbleAnimDropDownState, {}, &g_Config.m_ExChatBubbleAnimation, nullptr, &Row);
			if(g_Config.m_ExChatBubbleAnimation != Animation)
				g_Config.m_ExChatBubbleAnimation = Animation;
		}
	}

	// 下面这一行自己声明行距，这里不再补边界行距。
	RenderExVisualCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExChatBubbleCustomColors, "ex-chat-bubble-custom-colors", Localize("Use custom colors"), &g_Config.m_ExChatBubbleCustomColors);
	const auto BubbleColorsRows = SettingsDependentRows::Reveal("bubble-colors", this, Flow, g_Config.m_ExChatBubbleCustomColors);
	if(!BubbleColorsRows)
		return;

	static CButtonContainer s_ChatBubbleBgColorId;
	static CButtonContainer s_ChatBubbleTextColorId;
	CUIRect s_ChatBubbleBgColorIdRow;
	if(Flow.Control("s_ChatBubbleBgColorId", LineHeight, s_ChatBubbleBgColorIdRow, ui_token::settings::RowGap(LineSpacing)))
	{
		CUIRect ColorRow = s_ChatBubbleBgColorIdRow;
		// 重置默认值直接取配置项自己的出厂值（CConfig::ms_*），不再手抄一份颜色字面量。
		DoLine_ColorPicker(&s_ChatBubbleBgColorId, CurrentSettingsContentMetrics(), &ColorRow, Localize("Background color"), &g_Config.m_ExChatBubbleBgColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ExChatBubbleBgColor, true)), false, nullptr, true);
	}
	CUIRect s_ChatBubbleTextColorIdRow;
	if(Flow.Control("s_ChatBubbleTextColorId", LineHeight, s_ChatBubbleTextColorIdRow, ui_token::settings::RowGap(LineSpacing)))
	{
		CUIRect ColorRow = s_ChatBubbleTextColorIdRow;
		DoLine_ColorPicker(&s_ChatBubbleTextColorId, CurrentSettingsContentMetrics(), &ColorRow, Localize("Text color"), &g_Config.m_ExChatBubbleTextColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ExChatBubbleTextColor)), false);
	}
}

void CMenus::RenderExVisualFocusModeContent(CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float ColumnGap, float LabelWidth)
{
	CSettingsContentLayoutFlow Flow(Content);
	SSettingsContentMetrics Metrics = CurrentSettingsContentMetrics();
	Metrics.m_LineHeight = LineHeight;
	Metrics.m_LineSpacing = LineSpacing;
	const float SmallSize = Metrics.m_SmallSize;
	static CButtonContainer s_ReaderButtonFocusToggle, s_ClearButtonFocusToggle;
	RenderExVisualCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExFocusMode, "exclient-focus-mode-enable", Localize("Enable Zen mode"), &g_Config.m_ExFocusMode);
	CUIRect Row;
	// 细调项直接作为「启用禅模式」的从属行：总开关关闭时整组收起，不再经过「个性调整」折叠。
	if(const auto FocusModeRows = SettingsDependentRows::Reveal("focus-mode", this, Flow, g_Config.m_ExFocusMode != 0))
	{
		// 分区标题也是普通行：行距由它自己声明，行后不再补 Space。
		const auto RenderSection = [&](const char *pTextId, const char *pLabel, float SpacingBefore) {
			if(Flow.Control(pTextId, SmallSize, Row, SpacingBefore))
			{
				TextRender()->TextColor(ColorRGBA(0.72f, 0.72f, 0.78f, 0.86f));
				RenderExVisualLabel(pTextId, &Row, Localize(pLabel), SmallSize);
				TextRender()->TextColor(TextRender()->DefaultTextColor());
			}
		};
		// 首行紧接总开关行：行距仍由这一行自己声明，helper 不再补行尾 Space。
		RenderSection("exclient-focus-section-interface", "Interface", LineSpacing);
		DoSettingsToggleGroup(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_VISUAL, EXCLIENT_SETTINGS_TAB_VISUAL, Content,
			{
				{&g_Config.m_ExFocusModeHideHud, "exclient-focus-hide-hud", Localize("Hide HUD")},
				{&g_Config.m_ExFocusModeHideMapProgress, "exclient-focus-hide-map-progress", Localize("Hide map progress")},
				{&g_Config.m_ExFocusModeHideInfoMessages, "exclient-focus-hide-info-messages", Localize("Hide kill/finish messages")},
				{&g_Config.m_ExFocusModeHideScoreboard, "exclient-focus-hide-scoreboard", Localize("Hide scoreboard")},
			},
			Metrics);
		RenderSection("exclient-focus-section-players", "Players", LineSpacing);
		DoSettingsToggleGroup(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_VISUAL, EXCLIENT_SETTINGS_TAB_VISUAL, Content,
			{
				{&g_Config.m_ExFocusModeHideNames, "exclient-focus-hide-names", Localize("Hide names")},
				{&g_Config.m_ExFocusModeHideNameplates, "exclient-focus-hide-nameplates", Localize("Hide nameplates")},
				{&g_Config.m_ExFocusModeHideDirectionIndicators, "exclient-focus-hide-direction-indicators", Localize("Hide direction indicators")},
				{&g_Config.m_ExFocusModeHideGuideLines, "exclient-focus-hide-guide-lines", Localize("Hide guide lines")},
			},
			Metrics);
		RenderSection("exclient-focus-section-visuals", "Visuals", LineSpacing);
		DoSettingsToggleGroup(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_VISUAL, EXCLIENT_SETTINGS_TAB_VISUAL, Content,
			{
				{&g_Config.m_ExFocusModeHideJumpEffects, "exclient-focus-hide-jump-effects", Localize("Hide jump effects")},
				{&g_Config.m_ExFocusModeHideKillEffects, "exclient-focus-hide-kill-effects", Localize("Hide death/respawn effects")},
				{&g_Config.m_ExFocusModeHideExplosionEffects, "exclient-focus-hide-explosion-effects", Localize("Hide explosion effects")},
				{&g_Config.m_ExFocusModeHideFreezeEffects, "exclient-focus-hide-freeze-effects", Localize("Hide freeze effects")},
				{&g_Config.m_ExFocusModeHideHammerEffects, "exclient-focus-hide-hammer-effects", Localize("Hide hammer effects")},
				{&g_Config.m_ExFocusModeHideMuzzleEffects, "exclient-focus-hide-muzzle-effects", Localize("Hide weapon muzzle flashes")},
			},
			Metrics);
		RenderSection("exclient-focus-section-audio", "Audio", LineSpacing);
		DoSettingsToggleGroup(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_VISUAL, EXCLIENT_SETTINGS_TAB_VISUAL, Content,
			{
				{&g_Config.m_ExFocusModeMuteJumpSounds, "exclient-focus-mute-jump-sounds", Localize("Mute jump sounds")},
				{&g_Config.m_ExFocusModeMuteDeathSounds, "exclient-focus-mute-death-sounds", Localize("Mute death/respawn sounds")},
				{&g_Config.m_ExFocusModeMuteHammerSounds, "exclient-focus-mute-hammer-sounds", Localize("Mute hammer sounds")},
			},
			Metrics);
		RenderSection("exclient-focus-section-chat", "Chat", LineSpacing);
		DoSettingsToggleGroup(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_VISUAL, EXCLIENT_SETTINGS_TAB_VISUAL, Content,
			{
				{&g_Config.m_ExFocusModeHideChat, "exclient-focus-hide-chat", Localize("Hide player messages")},
				{&g_Config.m_ExFocusModeHideSystemInfoMessages, "exclient-focus-hide-system-info-messages", Localize("Hide join/version prompts")},
				{&g_Config.m_ExFocusModeHideSystemMessages, "exclient-focus-hide-system-messages", Localize("Hide server prompt notifications")},
				{&g_Config.m_ExFocusModeHideEcho, "exclient-focus-hide-echo", Localize("Hide Echo messages")},
			},
			Metrics);
	}
	// 按键行始终可见，方便先绑定再开启禅模式；行距由它自己声明，开启/收起两种状态都和上方保持同一档间隔。
	if(!Flow.Control("exclient-focus-mode-key", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
		return;
	CUIRect BindLabel, BindKey;
	SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &BindLabel, &BindKey);
	RenderExVisualLabel("exclient-focus-mode-key", &BindLabel, Localize("Zen mode key"), BodySize);
	const CBindSlot FocusBind = ExLookupCommandBind(GameClient()->m_Binds, "toggle ex_focus_mode 0 1");
	const auto Result = GameClient()->m_KeyBinder.DoKeyReader(&s_ReaderButtonFocusToggle, &s_ClearButtonFocusToggle, &BindKey, FocusBind, false);
	if(Flow.Input() && !Ui()->RenderOnly() && Result.m_Bind != FocusBind)
		GameClient()->m_Binds.Rebind(FocusBind, Result.m_Bind, "toggle ex_focus_mode 0 1");
}

void CMenus::RenderExVisualSpectatorModeContent(CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	CSettingsContentLayoutFlow Flow(Content);
	RenderExVisualCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExCinematicCamera, "exclient-spectator-smoothing", Localize("Smooth free spectator camera"), &g_Config.m_ExCinematicCamera);
	if(const auto CinematicCameraRevealScope = SettingsDependentRows::Reveal("cinematic-camera", this, Flow, g_Config.m_ExCinematicCamera))
	{
		static int s_SmoothnessInputId;
		CUIRect Row, LabelColumn, ControlColumn;
		const bool HasRow = Flow.Control("ex-spectator-smoothness", LineHeight, Row, ui_token::settings::RowGap(LineSpacing));
		if(!HasRow)
			return;
		SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
		RenderExVisualLabel("exclient-cinematic-camera-smoothness", &LabelColumn, Localize("Cinematic smoothness"), BodySize);
		GameClient()->m_Tooltips.DoSettingsToolTipForConfig(&s_SmoothnessInputId, &Row, &g_Config.m_ExCinematicCameraSmoothness, &LabelColumn);
		RenderExSettingsSliderWithValueInput(&s_SmoothnessInputId, ControlColumn, &g_Config.m_ExCinematicCameraSmoothness, 0, 100, "%", PrewarmOnly);
	}
}

void CMenus::RenderExVisualCameraViewContent(CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	CSettingsContentLayoutFlow Flow(Content);
	auto RenderValue = [&](const char *pTextId, const char *pText, const void *pId, int *pValue, int MinValue, int MaxValue, const char *pSuffix = "", unsigned Flags = 0u) {
		CUIRect Row, LabelColumn, ControlColumn;
		// 行距由行自己声明，行后不再补 Space。
		const bool HasRow = Flow.Control(pTextId, LineHeight, Row, ui_token::settings::RowGap(LineSpacing));
		if(!HasRow)
			return;
		SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
		RenderExVisualLabel(pTextId, &LabelColumn, Localize(pText), BodySize);
		GameClient()->m_Tooltips.DoSettingsToolTipForConfig(pId, &Row, pValue, &LabelColumn);
		RenderExSettingsSliderWithValueInput(pId, ControlColumn, pValue, MinValue, MaxValue, pSuffix, PrewarmOnly, Flags);
	};
	RenderExVisualCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExCameraDrift, "Enable camera drift", Localize("Enable camera drift"), &g_Config.m_ExCameraDrift);
	RenderExVisualCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExDynamicFov, "Enable dynamic FOV", Localize("Enable dynamic FOV"), &g_Config.m_ExDynamicFov);
	RenderExVisualCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExZoomInstantReverse, "Instant zoom reverse", Localize("Instant zoom reverse"), &g_Config.m_ExZoomInstantReverse);

	if(const auto DriftRows = SettingsDependentRows::Reveal("drift", this, Flow, g_Config.m_ExCameraDrift))
	{
		static int s_ExCameraDriftAmountInputId;
		static int s_ExCameraDriftSmoothnessInputId;
		RenderValue("exclient-camera-drift-intensity", "Drift intensity", &s_ExCameraDriftAmountInputId, &g_Config.m_ExCameraDriftAmount, 0, 200);
		RenderValue("exclient-camera-drift-smoothness", "Drift smoothness", &s_ExCameraDriftSmoothnessInputId, &g_Config.m_ExCameraDriftSmoothness, 0, 100, "%");
		RenderExVisualCheckbox(Content, LineHeight, LineSpacing, &g_Config.m_ExCameraDriftReverse, "Drift direction", Localize("Drift direction"), &g_Config.m_ExCameraDriftReverse);
	}
	if(const auto DynamicFovRows = SettingsDependentRows::Reveal("dynamic-fov", this, Flow, g_Config.m_ExDynamicFov))
	{
		static int s_ExDynamicFovAmountInputId;
		static int s_ExDynamicFovSmoothnessInputId;
		RenderValue("exclient-camera-dynamic-fov-intensity", "Dynamic FOV intensity", &s_ExDynamicFovAmountInputId, &g_Config.m_ExDynamicFovAmount, 0, 200);
		RenderValue("exclient-camera-dynamic-fov-smoothness", "Dynamic FOV smoothness", &s_ExDynamicFovSmoothnessInputId, &g_Config.m_ExDynamicFovSmoothness, 0, 100, "%");
	}
	const char *apAspectPresetNames[] = {Localize("Off"), "5:4", "4:3", "3:2", "16:9", "21:9", Localize("Custom")};
	static CUi::SDropDownState s_AspectPresetDropDownState;
	static CScrollRegion s_AspectPresetDropDownScrollRegion;
	s_AspectPresetDropDownState.m_SelectionPopupContext.m_pScrollRegion = &s_AspectPresetDropDownScrollRegion;
	CUIRect Row, LabelColumn, ControlColumn;
	const bool HasPresetRow = Flow.Control("ex-camera-aspect-preset", LineHeight, Row, ui_token::settings::RowGap(LineSpacing));
	bool AspectChanged = false;
	if(HasPresetRow)
	{
		SplitSettingsControlRow(Row, CurrentSettingsContentMetrics(), &LabelColumn, &ControlColumn);
		RenderExVisualLabel("exclient-camera-aspect-ratio-preset", &LabelColumn, Localize("Aspect ratio preset"), BodySize);
		const int CurrentPreset = std::clamp(g_Config.m_ExAspectPreset, 0, 6);
		const int NewPreset = DoSettingsDropDown(&ControlColumn, CurrentPreset, apAspectPresetNames, (int)std::size(apAspectPresetNames), s_AspectPresetDropDownState, {}, &g_Config.m_ExAspectPreset, &g_Config.m_ExAspectRatio, &Row);
		AspectChanged = NewPreset != CurrentPreset;
		if(AspectChanged)
		{
			g_Config.m_ExAspectPreset = NewPreset;
			switch(NewPreset)
			{
			case 1: g_Config.m_ExAspectRatio = 125; break;
			case 2: g_Config.m_ExAspectRatio = 133; break;
			case 3: g_Config.m_ExAspectRatio = 150; break;
			case 4: g_Config.m_ExAspectRatio = 178; break;
			case 5: g_Config.m_ExAspectRatio = 233; break;
			case 6:
				if(g_Config.m_ExAspectRatio < 100)
					g_Config.m_ExAspectRatio = 178;
				break;
			default: break;
			}
		}
	}
	static std::vector<CButtonContainer> s_vAspectScopeButtons(3);
	if(Flow.Control("ex-camera-aspect-scope", LineHeight, Row, ui_token::settings::RowGap(LineSpacing)))
	{
		int Scope = g_Config.m_ExAspectScope;
		if(DoSettingsLine_RadioMenu(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_VISUAL, EXCLIENT_SETTINGS_TAB_VISUAL, Row,
			   "ex-camera-aspect-scope", Localize("Aspect ratio"), s_vAspectScopeButtons,
			   {"ex-aspect-game", "ex-aspect-world", "ex-aspect-full"},
			   {Localize("In game"), Localize("Game no HUD"), Localize("Full", "Aspect scope")}, {0, 1, 2}, Scope, CurrentSettingsContentMetrics(), nullptr, &g_Config.m_ExAspectScope) &&
			!PrewarmOnly && Flow.Input() && !Ui()->RenderOnly())
		{
			g_Config.m_ExAspectScope = Scope;
			AspectChanged = true;
		}
	}
	if(const auto CustomAspectRows = SettingsDependentRows::Reveal("custom-aspect", this, Flow, g_Config.m_ExAspectPreset == 6))
	{
		static int s_ExAspectRatioInputId;
		const int OldAspectRatio = g_Config.m_ExAspectRatio;
		RenderValue("exclient-camera-custom-aspect-ratio", "Custom aspect ratio", &s_ExAspectRatioInputId, &g_Config.m_ExAspectRatio, 100, 300);
		AspectChanged |= OldAspectRatio != g_Config.m_ExAspectRatio;
	}
	int EffectiveAspectValue = 0;
	switch(g_Config.m_ExAspectPreset)
	{
	case 1: EffectiveAspectValue = 125; break;
	case 2: EffectiveAspectValue = 133; break;
	case 3: EffectiveAspectValue = 150; break;
	case 4: EffectiveAspectValue = 178; break;
	case 5: EffectiveAspectValue = 233; break;
	case 6: EffectiveAspectValue = std::clamp(g_Config.m_ExAspectRatio, 100, 300); break;
	default: break;
	}
	char aAspectInfo[128];
	if(EffectiveAspectValue > 0)
		str_format(aAspectInfo, sizeof(aAspectInfo), "%s %.2f:1", Localize("Current aspect ratio:"), EffectiveAspectValue / 100.0f);
	else
		str_copy(aAspectInfo, Localize("Current aspect ratio: Show default"), sizeof(aAspectInfo));
	// Flow.Text 只有行后间距、没有「行前间距」参数：这一行之上的一档仍由上一行补。
	Flow.Space(ui_token::settings::RowGap(LineSpacing));
	Flow.Text("ex-camera-effective-aspect", aAspectInfo, 0.0f, BodySize, ui_token::settings::RowGap(LineSpacing), [this](const char *pValue, float Width, float FontSize) { return TextRender()->TextBoundingBox(FontSize, pValue, -1, Width).m_H + FontSize * 0.25f; }, [this, BodySize](const CUIRect &TextRow, const char *pValue) { SLabelProperties Props; Props.m_MaxWidth = TextRow.w; Ui()->DoLabel(&TextRow, pValue, BodySize, TEXTALIGN_ML, Props); });
	if(AspectChanged && !PrewarmOnly && Flow.Input() && !Ui()->RenderOnly())
		GameClient()->TClientComponent().QueueAspectApply();
}
