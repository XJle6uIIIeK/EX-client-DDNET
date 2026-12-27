#include "ExCardCatalog.h"

#include <game/client/components/menus.h>
#include <game/client/gameclient.h>
#include <game/client/ui.h>

namespace
{
	bool ResolvePrewarmOnly(CUi *pUi, bool Requested)
	{
		// 旧内容参数同时承载只读；后台仍需绘制，真实测量由公共作用域识别。
		return pUi->MeasurementOnly() || (Requested && !pUi->BackgroundRender());
	}
}

// 卡片目录与菜单内容渲染之间的受控桥接：卡片模块是独立文件，
// 这里把"卡片可以调用哪些渲染/输入助手"显式列出来（CMenus 只对本结构开放友元）。
bool ex_card_catalog::ExCardRenderHook::RenderExFunctionCheckbox(CMenus *pMenus, const void *pId, const char *pTextId, const char *pText, int *pValue, CUIRect *pRect, bool PrewarmOnly)
{
	return pMenus->RenderExFunctionCheckbox(pId, pTextId, pText, pValue, pRect, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

bool ex_card_catalog::ExCardRenderHook::RenderExFunctionCheckboxRow(CMenus *pMenus, CUIRect &Content, const float LineHeight, const float LineSpacing, const void *pId, const char *pTextId, const char *pText, int *pValue, const bool PrewarmOnly, const char *pTooltip)
{
	return pMenus->RenderExFunctionCheckboxRow(Content, LineHeight, LineSpacing, pId, pTextId, pText, pValue, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly), pTooltip);
}

bool ex_card_catalog::ExCardRenderHook::RenderExVisualCheckbox(CMenus *pMenus, CUIRect &Content, float LineHeight, float LineSpacing, const void *pId, const char *pTextId, const char *pText, int *pValue, const char *pTooltip)
{
	return pMenus->RenderExVisualCheckbox(Content, LineHeight, LineSpacing, pId, pTextId, pText, pValue, pTooltip);
}

void ex_card_catalog::ExCardRenderHook::RenderExVisualStreamerContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float LineSpacing)
{
	pMenus->RenderExVisualStreamerContent(Content, LineHeight, LineSpacing);
}

void ex_card_catalog::ExCardRenderHook::RenderExVisualWeaponAnimationContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, float ContentGap, bool PrewarmOnly)
{
	pMenus->RenderExVisualWeaponAnimationContent(Content, LineHeight, BodySize, LineSpacing, LabelWidth, ContentGap, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExVisualChatBubbleContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	pMenus->RenderExVisualChatBubbleContent(Content, LineHeight, BodySize, LineSpacing, LabelWidth, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExVisualSpectatorModeContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	pMenus->RenderExVisualSpectatorModeContent(Content, LineHeight, BodySize, LineSpacing, LabelWidth, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExVisualCameraViewContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	pMenus->RenderExVisualCameraViewContent(Content, LineHeight, BodySize, LineSpacing, LabelWidth, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExVisualSkinAppearanceContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	pMenus->RenderExVisualSkinAppearanceContent(Content, LineHeight, BodySize, LineSpacing, LabelWidth, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExVisualSkinTransitionContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	pMenus->RenderExVisualSkinTransitionContent(Content, LineHeight, BodySize, LineSpacing, LabelWidth, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExFunctionGoresActorContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float LineSpacing, bool PrewarmOnly)
{
	pMenus->RenderExFunctionGoresActorContent(Content, LineHeight, LineSpacing, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExFunctionGoresContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	pMenus->RenderExFunctionGoresContent(Content, LineHeight, BodySize, LineSpacing, LabelWidth, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExFunctionAxiomGoresContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	pMenus->RenderExFunctionAxiomGoresContent(Content, LineHeight, BodySize, LineSpacing, LabelWidth, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExVisualFocusModeContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float ColumnGap, float LabelWidth)
{
	pMenus->RenderExVisualFocusModeContent(Content, LineHeight, BodySize, LineSpacing, ColumnGap, LabelWidth);
}

void ex_card_catalog::ExCardRenderHook::RenderExFunctionSoloSplitContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	pMenus->RenderExFunctionSoloSplitContent(Content, LineHeight, BodySize, LineSpacing, LabelWidth, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExFunctionEmoticonsContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth)
{
	pMenus->RenderExFunctionEmoticonsContent(Content, LineHeight, BodySize, LineSpacing, LabelWidth);
}

void ex_card_catalog::ExCardRenderHook::RenderExFunctionMiniFeaturesContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	pMenus->RenderExFunctionMiniFeaturesContent(Content, LineHeight, BodySize, LineSpacing, LabelWidth, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExFunctionImeContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	pMenus->RenderExFunctionImeContent(Content, LineHeight, BodySize, LineSpacing, LabelWidth, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExFunctionBetterScoreboardContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	pMenus->RenderExFunctionBetterScoreboardContent(Content, LineHeight, BodySize, LineSpacing, LabelWidth, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExFunctionFriendNotifyContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	pMenus->RenderExFunctionFriendNotifyContent(Content, LineHeight, BodySize, LineSpacing, LabelWidth, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExFunctionBlockWordsContent(CMenus *pMenus, CUIRect &Content, float UiScale, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	pMenus->RenderExFunctionBlockWordsContent(Content, UiScale, LineHeight, BodySize, LineSpacing, LabelWidth, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExFunctionTranslateContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	pMenus->RenderExFunctionTranslateContent(Content, LineHeight, BodySize, LineSpacing, LabelWidth, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExFunctionKeywordReplyContent(CMenus *pMenus, CUIRect &Content, float UiScale, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	pMenus->RenderExFunctionKeywordReplyContent(Content, UiScale, LineHeight, BodySize, LineSpacing, LabelWidth, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExFunctionPieMenuContent(CMenus *pMenus, CUIRect &Content, float UiScale, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, float ButtonHeight, float CardPadding, float CardCornerRadius, bool PrewarmOnly)
{
	pMenus->RenderExFunctionPieMenuContent(Content, UiScale, LineHeight, BodySize, LineSpacing, LabelWidth, ButtonHeight, CardPadding, CardCornerRadius, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExFunctionHJAssistContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	pMenus->RenderExFunctionHJAssistContent(Content, LineHeight, BodySize, LineSpacing, LabelWidth, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExHudDummyMiniViewContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool Expanded, bool PrewarmOnly)
{
	pMenus->RenderExHudDummyMiniViewContent(Content, LineHeight, BodySize, LineSpacing, LabelWidth, Expanded, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExHudCoordsContent(CMenus *pMenus, CUIRect &Content, const SSettingsContentMetrics &Metrics, float LabelWidth, bool PrewarmOnly)
{
	pMenus->RenderExHudCoordsContent(Content, Metrics, LabelWidth, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExHudPlayerStatsContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	pMenus->RenderExHudPlayerStatsContent(Content, LineHeight, BodySize, LineSpacing, LabelWidth, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExHudInputOverlayContent(CMenus *pMenus, CUIRect &Content, const SSettingsContentMetrics &Metrics, float LabelWidth, bool PrewarmOnly)
{
	pMenus->RenderExHudInputOverlayContent(Content, Metrics, LabelWidth, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExHudNotificationsBasicContent(CMenus *pMenus, CUIRect &Content, const SSettingsContentMetrics &Metrics, float LabelWidth, bool PrewarmOnly)
{
	pMenus->RenderExHudNotificationsBasicContent(Content, Metrics, LabelWidth, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExHudNotificationsAdvancedContent(CMenus *pMenus, CUIRect &Content, const SSettingsContentMetrics &Metrics, float LabelWidth, bool PrewarmOnly)
{
	pMenus->RenderExHudNotificationsAdvancedContent(Content, Metrics, LabelWidth, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExHudLyricsContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float LineSpacing, bool PrewarmOnly)
{
	pMenus->RenderExHudLyricsContent(Content, LineHeight, LineSpacing, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

bool ex_card_catalog::ExCardRenderHook::HandleExHudCheckboxInput(CMenus *pMenus, CUIRect &Content, float LineHeight, float LineSpacing, const void *pId, int *pValue)
{
	return pMenus->HandleExHudCheckboxInput(Content, LineHeight, LineSpacing, pId, pValue);
}

bool ex_card_catalog::ExCardRenderHook::ToggleExHudCountdownLocation(CMenus *pMenus, CUIRect &Content, float LineHeight, float LineSpacing, const void *pId, int *pValue)
{
	return pMenus->ToggleExHudCountdownLocation(Content, LineHeight, LineSpacing, pId, pValue);
}

bool ex_card_catalog::ExCardRenderHook::DoButtonLogic(CMenus *pMenus, const void *pId, int Checked, const CUIRect *pRect, int Flags)
{
	return pMenus->Ui()->DoButtonLogic(pId, Checked, pRect, Flags);
}

void ex_card_catalog::ExCardRenderHook::DoSettingsLabel(CMenus *pMenus, const char *pTextId, const char *pText, const CUIRect *pRect, float Size, int Align)
{
	pMenus->DoSettingsLabelStreamed(pMenus->SettingsTextElement(CMenus::SETTINGS_SEARCH, -1, pTextId), pRect, pText, Size, Align);
}

ITextRender *ex_card_catalog::ExCardRenderHook::TextRenderer(CMenus *pMenus)
{
	return pMenus->TextRender();
}

bool ex_card_catalog::ExCardRenderHook::GameConsoleActive(CMenus *pMenus)
{
	return pMenus != nullptr && pMenus->GameClient()->m_GameConsole.IsActive();
}

void ex_card_catalog::ExCardRenderHook::RenderExBindEditorContent(CMenus *pMenus, CUIRect &Content, const bool ReadOnly)
{
	if(pMenus != nullptr)
		pMenus->RenderSettingsExClientBindCard(Content, ReadOnly);
}

void ex_card_catalog::ExCardRenderHook::RenderExBindOverviewContent(CMenus *pMenus, CUIRect &Content, const bool ReadOnly)
{
	if(pMenus != nullptr)
		pMenus->RenderExBindOverviewContent(Content, ReadOnly);
}

void ex_card_catalog::ExCardRenderHook::RenderExAppearancePresetContent(CMenus *pMenus, CUIRect &Content, const SSettingsContentMetrics &Metrics, bool PrewarmOnly)
{
	pMenus->RenderExAppearancePresetContent(Content, Metrics, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExConsoleContent(CMenus *pMenus, CUIRect &Content, const SSettingsContentMetrics &Metrics, bool PrewarmOnly)
{
	pMenus->RenderExConsoleContent(Content, Metrics, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}

void ex_card_catalog::ExCardRenderHook::RenderExSelfKillProtectionContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	pMenus->RenderExSelfKillProtectionContent(Content, LineHeight, BodySize, LineSpacing, LabelWidth, ResolvePrewarmOnly(pMenus->Ui(), PrewarmOnly));
}
