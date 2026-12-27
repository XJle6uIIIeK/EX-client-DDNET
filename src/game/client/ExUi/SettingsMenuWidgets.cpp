#include <base/math.h>
#include <base/str.h>

#include <engine/keys.h>
#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <game/client/ExUi/ExScroll.h>
#include <game/client/ExUi/SettingsBindCache.h>
#include <game/client/ExUi/SettingsContentLayout.h>
#include <game/client/ExUi/UiButtons.h>
#include <game/client/ExUi/UiForms.h>
#include <game/client/ExUi/UiSurface.h>
#include <game/client/ExUi/UiSurfaceText.h>
#include <game/client/ExUi/UiTokens.h>
#include <game/client/ExUi/cards/ExCardCatalogInternal.h>
#include <game/client/ExUi/cards/ExCardCatalogTClientInternal.h>
#include <game/client/components/binds.h>
#include <game/client/components/menus.h>
#include <game/client/components/exclient/bind_index.h>
#include <game/client/gameclient.h>
#include <game/client/ex_icon.h>
#include <game/localization.h>

#include <algorithm>
#include <cmath>
#include <optional>

using namespace ex_tclient_cards;

// 设置页所有绑定行共用的命令索引。定义放在这里而不是头文件里，卡片只通过
// ExLookupCommandBind 访问，不各自持有副本。
CCommandBindIndex &ExCommandBindIndex()
{
	static CCommandBindIndex s_Index;
	return s_Index;
}

void ExRefreshCommandBindIndex(const CBinds &Binds)
{
	ExCommandBindIndex().EnsureFresh(Binds.Storage());
}

CBindSlot ExLookupCommandBind(const CBinds &Binds, const char *pCommand, bool *pExactMatch)
{
	ExRefreshCommandBindIndex(Binds);
	return ExCommandBindIndex().Find(pCommand, pExactMatch);
}

void CMenus::RenderExSettingsSliderWithValueInput(const void *pId, const CUIRect &ControlColumn, int *pValue, int MinValue, int MaxValue, const char *pSuffix, bool PrewarmOnly, unsigned Flags)
{
	const int OriginalValue = *pValue;
	ui_widget::SNumericFieldState *pState = GetSettingsNumericFieldState(pId);
	ui_widget::SNumericFieldOptions Options;
	Options.m_Flags = Flags;
	Options.m_pSuffix = pSuffix;
	Options.m_FontSize = CurrentSettingsContentMetrics().m_BodySize;
	Options.m_CommitPolicy = (Flags & CUi::SCROLLBAR_OPTION_DELAYUPDATE) != 0 ? ui_widget::EInputCommitPolicy::ON_RELEASE_OR_SUBMIT : ui_widget::EInputCommitPolicy::LIVE;

	const float UiScale = std::clamp(ControlColumn.h / ui_token::settings::ROW_HEIGHT, 0.78f, 1.0f);
	IUiContext InputCtx = SettingsUiContext("exclient_slider_input", UiScale);
	if(PrewarmOnly)
	{
		InputCtx.m_pAnim = nullptr;
		InputCtx.m_pTree = nullptr;
	}
	ui_widget::NumericField(InputCtx, pState, pId, pValue, MinValue, MaxValue, ControlColumn, Options);
	if(PrewarmOnly || Ui()->RenderOnly())
		*pValue = OriginalValue;
}

// 被禅模式/Gores 等临时接管的配置项：设置页灰化显示并提示接管来源；未被接管返回 nullptr。
static const char *ExTemporaryOverrideTooltip(const char *pOwnerId)
{
	if(pOwnerId == nullptr)
		return nullptr;
	if(str_comp(pOwnerId, "ex_zen_mode") == 0)
		return Localize("Controlled by Zen mode");
	if(str_comp(pOwnerId, "ex_gores_mode") == 0)
		return Localize("Controlled by Gores mode");
	return Localize("Temporarily controlled by a mode toggle");
}

const char *CMenus::TemporaryOverrideTooltip(const int *pValue) const
{
	return ExTemporaryOverrideTooltip(ConfigManager() != nullptr ? ConfigManager()->SaveValueOverrideOwner(pValue) : nullptr);
}

bool CMenus::RenderExFunctionCheckbox(const void *pId, const char *pTextId, const char *pText, int *pValue, CUIRect *pRect, bool PrewarmOnly, const char *pTooltip)
{
	const int OriginalValue = *pValue;
	const char *pOverrideTooltip = TemporaryOverrideTooltip(pValue);
	SLabelProperties LabelProps;
	if(pOverrideTooltip != nullptr)
	{
		LabelProps.SetColor(ui_token::color::TEXT_DISABLED);
		// 灰化行用 ProcessInput=false 绘制，不会自己占 hover；补一次只读的按钮逻辑
		// 让 HotItem 指向本行，CTooltips 才会激活提示（返回值丢弃，不写值）。
		if(!PrewarmOnly && !Ui()->RenderOnly())
		{
			Ui()->DoButtonLogic(pId, 0, pRect, BUTTONFLAG_NONE);
			GameClient()->m_Tooltips.DoToolTip(pId, pRect, pOverrideTooltip);
		}
	}
	// 被临时接管的项灰化并停止响应点击：接管期间用户改它会被接管逻辑覆盖。
	const bool Changed = DoSettingsButton_CheckBox(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_GAMEPLAY, EXCLIENT_SETTINGS_TAB_GAMEPLAY, pId, pTextId, pText, *pValue, pRect, LabelProps, pOverrideTooltip == nullptr, -1.0f, true, pValue) != 0;
	if(Changed)
		*pValue ^= 1;
	if(pTooltip != nullptr && pOverrideTooltip == nullptr)
		GameClient()->m_Tooltips.DoToolTip(pId, pRect, pTooltip);
	if(PrewarmOnly || Ui()->RenderOnly())
		*pValue = OriginalValue;
	return Changed;
}

bool CMenus::RenderExVisualCheckbox(CUIRect &Content, float LineHeight, float LineSpacing, const void *pId, const char *pTextId, const char *pText, int *pValue, const char *pTooltip)
{
	CSettingsContentLayoutFlow Flow(Content);
	CUIRect Row;
	// 行距由本行自己声明：声明阶段记到上一行末尾，行后不再补 Space，
	// 卡底和下一行都不会再凭空多留一档，调用方也不用为此补边界间距。
	const bool HasRow = Flow.Control(pTextId, LineHeight, Row, ui_token::settings::RowGap(LineSpacing));
	if(!HasRow)
		return false;
	const char *pOverrideTooltip = TemporaryOverrideTooltip(pValue);
	SLabelProperties LabelProps;
	if(pOverrideTooltip != nullptr)
	{
		LabelProps.SetColor(ui_token::color::TEXT_DISABLED);
		// 灰化行不占 hover，补一次只读的按钮逻辑让提示能激活（返回值丢弃，不写值）。
		if(!Ui()->RenderOnly())
		{
			Ui()->DoButtonLogic(pId, 0, &Row, BUTTONFLAG_NONE);
			GameClient()->m_Tooltips.DoToolTip(pId, &Row, pOverrideTooltip);
		}
	}
	const bool Changed = DoSettingsButton_CheckBox(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_VISUAL, EXCLIENT_SETTINGS_TAB_VISUAL, pId, pTextId, pText, *pValue, &Row, LabelProps, pOverrideTooltip == nullptr, -1.0f, true, pValue) != 0;
	if(Changed)
		*pValue ^= 1;
	if(pOverrideTooltip == nullptr)
	{
		if(pTooltip != nullptr)
			GameClient()->m_Tooltips.DoToolTip(pId, &Row, pTooltip);
		else
			GameClient()->m_Tooltips.DoSettingsToolTipForConfig(pId, &Row, pValue, &Row);
	}
	return Changed;
}

void CMenus::RenderExVisualLabel(const char *pTextId, CUIRect *pRect, const char *pText, float FontSize, int TextAlign, const SLabelProperties &LabelProps)
{
	DoSettingsMenuLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_VISUAL, EXCLIENT_SETTINGS_TAB_VISUAL, pTextId, pRect, pText, FontSize, TextAlign, LabelProps, (int)pRect->w);
}

bool CMenus::RenderExHudCheckbox(CUIRect &Content, float LineHeight, float LineSpacing, const void *pId, const char *pTextId, const char *pText, int *pValue)
{
	CUIRect Row;
	Content.HSplitTop(LineHeight, &Row, &Content);
	const bool Changed = DoSettingsButton_CheckBox(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_HUD, EXCLIENT_SETTINGS_TAB_HUD, pId, pTextId, pText, *pValue, &Row) != 0;
	if(Changed)
		*pValue ^= 1;
	Content.HSplitTop(LineSpacing, nullptr, &Content);
	return Changed;
}

bool CMenus::HandleExHudCheckboxInput(CUIRect &Content, float LineHeight, float LineSpacing, const void *pId, int *pValue) const
{
	const CUIRect VisibleContent = Content;
	CUIRect Row;
	Content.HSplitTop(LineHeight, &Row, &Content);
	const CUIRect HitRect = Row.Intersection(VisibleContent);
	const bool Changed = HitRect.w > 0.0f && HitRect.h > 0.0f && Ui()->DoButtonLogic(pId, *pValue, &HitRect, BUTTONFLAG_LEFT) != 0;
	if(Changed)
		*pValue ^= 1;
	Content.HSplitTop(LineSpacing, nullptr, &Content);
	return Changed;
}

void CMenus::RenderExHudLabel(const char *pTextId, CUIRect *pRect, const char *pText, float FontSize, int TextAlign, const SLabelProperties &LabelProps)
{
	DoSettingsMenuLabel(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_HUD, EXCLIENT_SETTINGS_TAB_HUD, pTextId, pRect, pText, FontSize, TextAlign, LabelProps, (int)pRect->w);
}

void CMenus::RenderExHudKeyBindRow(CUIRect &Content, CButtonContainer &ReaderButton, CButtonContainer &ClearButton, const char *pLabel, const char *pCommand, float LineHeight, float BodySize, float LineSpacing, float LabelWidth) const
{
	// 直接查绑定表：cfg 载入、控制台 bind、控制页改键都会在下一帧反映到这里，
	// 不再依赖设置页首次打开时扫出的一份快照。
	const CBindSlot Bind = ExLookupCommandBind(GameClient()->m_Binds, pCommand);

	CUIRect BindRow, BindLabel, BindKey;
	Content.HSplitTop(LineHeight, &BindRow, &Content);
	BindRow.VSplitLeft(LabelWidth, &BindLabel, &BindKey);
	SLabelProperties Props;
	Props.m_DisallowNewline = true;
	Props.m_MaxWidth = std::max(1.0f, BindLabel.w - 4.0f);
	Props.m_MinimumFontSize = BodySize * 0.8f;
	Props.m_EllipsisAtEnd = true;
	Ui()->DoLabel(&BindLabel, pLabel, BodySize, TEXTALIGN_ML, Props);

	const auto Result = GameClient()->m_KeyBinder.DoKeyReader(&ReaderButton, &ClearButton, &BindKey, Bind, false);
	if(Result.m_Bind != Bind)
		GameClient()->m_Binds.Rebind(Bind, Result.m_Bind, pCommand);
	Content.HSplitTop(LineSpacing, nullptr, &Content);
}

bool CMenus::ToggleExHudCountdownLocation(CUIRect &Content, float LineHeight, float LineSpacing, const void *pId, int *pValue)
{
	// 本地差异：远程此入口只做按钮逻辑、不绘制标签（其卡片模块也未另画标签），
	// 而本地既有实现带可见文案（"Follow Tee" / "Show in Dynamic Island"）。
	// 按控件 id 选择对应标签，保留本地界面文案，避免迁出后标签消失。
	if(pId == ex_card_catalog::SwitchCountdownFollowTeeId())
		return RenderExHudCheckbox(Content, LineHeight, LineSpacing, pId, "exclient-switch-countdown-follow-tee", Localize("Follow Tee"), pValue);
	return RenderExHudCheckbox(Content, LineHeight, LineSpacing, pId, "exclient-switch-countdown-media-island", Localize("Show in Dynamic Island"), pValue);
}

bool CMenus::RenderExFunctionCheckboxRow(CUIRect &Content, const float LineHeight, const float LineSpacing, const void *pId, const char *pTextId, const char *pText, int *pValue, const bool PrewarmOnly, const char *pTooltip)
{
	CUIRect Row;
	Content.HSplitTop(LineHeight, &Row, &Content);
	const bool Changed = RenderExFunctionCheckbox(pId, pTextId, pText, pValue, &Row, PrewarmOnly, pTooltip);
	Content.HSplitTop(LineSpacing, nullptr, &Content);
	return Changed;
}

int CMenus::DoTClientSettingsButton_CheckBox(const void *pId, const char *pTextId, const char *pText, int Checked, const CUIRect *pRect, float BodySize)
{
	// TClient 页控件与设置页其它控件同字号：省参数时取当前设置页正文，不再自带 11.2。
	const float ResolvedBodySize = BodySize > 0.0f ? BodySize : CurrentSettingsContentMetrics().m_BodySize;
	return DoSettingsButton_CheckBox(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, pId, pTextId, pText, Checked, pRect, TClientFixedLabelProperties(ResolvedBodySize, pRect->w), true, ResolvedBodySize);
}

int CMenus::DoTClientSettingsButton_Menu(CButtonContainer *pButtonContainer, const char *pTextId, const char *pText, int Checked, const CUIRect *pRect, float BodySize, int Flags, int Corners, float Rounding)
{
	// 同上：按钮文字与同页标签、输入框、下拉共用设置页正文字号。
	const float ResolvedBodySize = BodySize > 0.0f ? BodySize : CurrentSettingsContentMetrics().m_BodySize;
	return DoSettingsButton_Menu(SETTINGS_TCLIENT, m_TClientSettingsTab, m_TClientSettingsTab, pButtonContainer, pTextId, pText, Checked, pRect, Flags, Corners, Rounding, ui_token::color::NEUTRAL_WHITE.WithAlpha(0.5f), 0.0f, ResolvedBodySize);
}

int CMenus::DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(const void *pId, const char *pTextId, const char *pText, int *pValue, CUIRect *pRect, float VMargin, float BodySize)
{
	// 行高由调用方给，字号统一从这里取，避免“宽度用卡片度量、字号用卡片外变量”。
	const float ResolvedBodySize = BodySize > 0.0f ? BodySize : CurrentSettingsContentMetrics().m_BodySize;
	return DoSettingsButton_CheckBoxAutoVMarginAndSet(SETTINGS_TCLIENT, m_TClientSettingsTab, pId, pTextId, pText, pValue, pRect, VMargin, 0.0f, ResolvedBodySize);
}

bool CMenus::DoLine_KeyReader(CUIRect &View, CButtonContainer &ReaderButton, CButtonContainer &ClearButton, const char *pName, const char *pCommand, float BodySize)
{
	const float ResolvedBodySize = BodySize > 0.0f ? BodySize : CurrentSettingsContentMetrics().m_BodySize;
	const CBindSlot Bind = ExLookupCommandBind(GameClient()->m_Binds, pCommand);

	CUIRect KeyButton, KeyLabel;
	View.HSplitTop(LineSize, &KeyButton, &View);
	KeyButton.VSplitMid(&KeyLabel, &KeyButton);

	char aBuf[128];
	str_format(aBuf, sizeof(aBuf), "%s:", pName);
	DoTClientLabel(Ui(), &KeyLabel, aBuf, ResolvedBodySize, TEXTALIGN_ML);

	View.HSplitTop(MarginExtraSmall, nullptr, &View);

	const auto Result = GameClient()->m_KeyBinder.DoKeyReader(&ReaderButton, &ClearButton, &KeyButton, Bind, false, ResolvedBodySize);
	return Result.m_Bind != Bind && GameClient()->m_Binds.Rebind(Bind, Result.m_Bind, pCommand);
}

bool CMenus::DoSliderWithScaledValue(const void *pId, int *pOption, const CUIRect *pRect, const char *pStr, int Min, int Max, int Scale, const IScrollbarScale *pScale, unsigned Flags, const char *pSuffix)
{
	ui_widget::SNumericFieldState *pState = GetSettingsNumericFieldState(pId);

	ui_widget::SNumericFieldOptions Options;
	Options.m_pLabel = pStr;
	Options.m_pSuffix = pSuffix;
	Options.m_pScale = pScale;
	Options.m_Flags = Flags;
	Options.m_FontSize = CurrentSettingsContentMetrics().m_BodySize;
	Options.m_LabelAlign = TEXTALIGN_ML;
	Options.m_ValueMultiplier = Scale;

	IUiContext InputCtx = SettingsUiContext("tclient_slider_input", Options.m_FontSize / ui_token::font::BODY);

	return ui_widget::NumericField(InputCtx, pState, pId, pOption, Min, Max, *pRect, Options);
}

int CMenus::DoButtonLineSize_Menu(CButtonContainer *pButtonContainer, const char *pText, int Checked, const CUIRect *pRect, float ButtonLineSize, bool Fake, const char *pImageName, int Corners, float Rounding, float FontFactor, ColorRGBA Color, float FontSize)
{
	CUiScopedGaussianBlurSuppression GaussianBlurSuppression(Ui());
	CUIRect Text = *pRect;

	ui_widget::SButtonSurfaceOptions Options;
	Options.m_Enabled = !Fake && Checked >= 0;
	Options.m_Selected = Checked > 0;
	Options.m_Corners = Corners;
	Options.m_Radius = Rounding;
	Color = ui_widget::DrawButtonSurface(ui_widget::ControlContext(Ui()), pButtonContainer, *pRect, Options);
	CUiScopedSurfaceText SurfaceText(TextRender(), Color);

	Text.HMargin((Text.h - ButtonLineSize) / 2.0f, &Text);
	Text.HMargin(pRect->h >= 20.0f ? 2.0f : 1.0f, &Text);
	Text.HMargin((Text.h * FontFactor) / 2.0f, &Text);
	const float EffectiveFontSize = FontSize > 0.0f ? FontSize : CurrentSettingsContentMetrics().m_BodySize;
	if(FontSize > 0.0f)
		DoTClientLabel(Ui(), &Text, pText, EffectiveFontSize, TEXTALIGN_MC);
	else
		Ui()->DoLabel(&Text, pText, EffectiveFontSize, TEXTALIGN_MC);

	if(Fake)
		return 0;

	return Ui()->DoButtonLogic(pButtonContainer, Checked, pRect, BUTTONFLAG_LEFT);
}

void CMenus::RenderFontIcon(const CUIRect Rect, const char *pText, float Size, int Align) const
{
	TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
	TextRender()->SetRenderFlags(ETextRenderFlags::TEXT_RENDER_FLAG_ONLY_ADVANCE_WIDTH | ETextRenderFlags::TEXT_RENDER_FLAG_NO_X_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_Y_BEARING);
	Ui()->DoLabel(&Rect, pText, Size, Align);
	TextRender()->SetRenderFlags(0);
	TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
}

void CMenus::RenderFontIcon_ExIcon(const CUIRect Rect, EExIcon Icon, const char *pFallbackIcon, float Size, int Align) const
{
	// 图集优先；图集未就绪时 DoLabel_ExIcon 内部回退到 pFallbackIcon 字形。
	Ui()->DoLabel_ExIcon(&Rect, Icon, pFallbackIcon, Size, Align);
}

int CMenus::DoButtonNoRect_FontIcon(CButtonContainer *pButtonContainer, const char *pText, int Checked, const CUIRect *pRect, int Corners) const
{
	return ui_widget::DoIconButton(ui_widget::ControlContext(Ui()), pButtonContainer, EExIcon::COUNT, pText, Checked, *pRect, BUTTONFLAG_LEFT, Corners, true, std::nullopt, true);
}

int CMenus::DoButtonNoRect_ExIcon(CButtonContainer *pButtonContainer, EExIcon Icon, const char *pFallbackIcon, int Checked, const CUIRect *pRect, int Corners) const
{
	return ui_widget::DoIconButton(ui_widget::ControlContext(Ui()), pButtonContainer, Icon, pFallbackIcon, Checked, *pRect, BUTTONFLAG_LEFT, Corners, true, std::nullopt, true);
}
