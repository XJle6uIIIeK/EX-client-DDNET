#include "ExCardCatalog.h"
#include "ExColorGradientEditor.h"

#include <engine/shared/config.h>

#include <game/client/ExUi/ExImeAppearance.h>
#include <game/client/ExUi/SettingsContentLayout.h>
#include <game/client/ExUi/SettingsPageLayout.h>
#include <game/client/ExUi/UiSurface.h>
#include <game/client/components/menus.h>
#include <game/client/gameclient.h>
#include <game/client/ex_icon.h>
#include <game/client/ex_ime_candidate_popup.h>
#include <game/client/ui.h>
#include <game/client/ui_scrollregion.h>
#include <game/localization.h>

#include <array>
#include <new>

namespace
{
	struct SImeColorControls
	{
		unsigned *m_pColor;
		unsigned m_DefaultColor;
		char *m_pGradient;
		int m_GradientSize;
		int *m_pType;
		int *m_pAngle;
		int *m_pCenterX;
		int *m_pCenterY;
		int *m_pRange;
		int *m_pReverse;
	};

	struct SImePreviewClipScope
	{
		CUi &m_Ui;
		~SImePreviewClipScope() { m_Ui.ClipDisable(); }
	};

	class CImePrewarmScope
	{
		CUi *m_pUi;

	public:
		CImePrewarmScope(CUi *pUi, bool Prewarm) : m_pUi(Prewarm && pUi != nullptr && !pUi->RenderOnly() ? pUi : nullptr)
		{
			if(m_pUi != nullptr)
				m_pUi->BeginRenderOnly();
		}
		~CImePrewarmScope()
		{
			if(m_pUi != nullptr)
				m_pUi->EndRenderOnly();
		}
	};
}

void CMenus::RenderExFunctionImeContent(CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly)
{
	CSettingsContentLayoutFlow Flow(Content);
	const CImePrewarmScope Prewarm(Ui(), PrewarmOnly);
	const bool ReadOnly = Ui()->RenderOnly();
	const auto &Metrics = CurrentSettingsContentMetrics();
	const float RowHeight = std::max(LineHeight, Metrics.m_ButtonHeight);
	// 行距由行自己声明（声明阶段记到上一行末尾），行后不再补 Space：
	// 本卡与渐变色/调色板 helper 共用同一条规则，块与块之间只有一档行距。
	{
		CUIRect ToggleRow;
		if(Flow.Control("Auto manage IME while typing", RowHeight, ToggleRow, ui_token::settings::RowGap(LineSpacing)))
			RenderExFunctionCheckbox(&g_Config.m_ExImeAutoManage, "Auto manage IME while typing", Localize("Auto manage IME while typing"), &g_Config.m_ExImeAutoManage, &ToggleRow, ReadOnly);
	}
	{
		CUIRect ToggleRow;
		if(Flow.Control("New IME", RowHeight, ToggleRow, ui_token::settings::RowGap(LineSpacing)))
			RenderExFunctionCheckbox(&g_Config.m_ExNewIme, "New IME", Localize("New IME"), &g_Config.m_ExNewIme, &ToggleRow, ReadOnly);
	}
	float SectionReveal = 0.0f;
	if(!ex_card_catalog::ExCardRenderHook::PersonalizationReveal(this, Content, "ex:ime", CurrentSettingsContentMetrics(), &SectionReveal, ReadOnly))
		return;
	const CSettingsContentRevealScope SectionRevealScope(Ui(), Flow, SectionReveal);

	CUIRect Row, Label, Control;
	const auto NextRow = [&](const char *pId) {
		const bool HasRow = Flow.Control(pId, RowHeight, Row, ui_token::settings::RowGap(LineSpacing));
		if(HasRow)
			SplitSettingsControlRow(Row, Metrics, &Label, &Control);
		return HasRow;
	};
	const auto DrawLabel = [&](const char *pText) {
		SLabelProperties Props;
		Props.m_MaxWidth = Label.w;
		Props.m_EllipsisAtEnd = true;
		Ui()->DoLabel(&Label, pText, BodySize, TEXTALIGN_ML, Props);
	};
	if(NextRow("ime-appearance-title"))
	{
		Ui()->DoLabel(&Row, Localize("IME appearance"), BodySize, TEXTALIGN_ML);
	}
	CUIRect Preview;
	const bool HasPreview = Flow.Control("ime-preview", RowHeight * 4.0f, Preview, ui_token::settings::RowGap(LineSpacing));
	if(HasPreview && !PrewarmOnly && Flow.Drawing())
	{
		DrawRoundedSurface(Ui(), Preview, ColorRGBA(0.5f, 0.5f, 0.5f, 0.12f), ColorRGBA(), 4.0f);
		try
		{
			// 折叠时预览行会变矮，候选栏仍按当前字号绘制。
			Ui()->ClipEnable(&Preview);
			const SImePreviewClipScope ClipScope{*Ui()};
			ExImeRenderStylePreview(GameClient(), Preview);
		}
		catch(const std::bad_alloc &)
		{
			// 保留预览底板，下一帧再尝试绘制候选栏。
		}
	}

	// 目录拥有控件状态，分类页与搜索页打开的是同一组编辑器。
	static int s_Role = 0;
	static CUi::SDropDownState s_RoleDropdown;
	static CScrollRegion s_RoleScroll;
	s_RoleDropdown.m_SelectionPopupContext.m_pScrollRegion = &s_RoleScroll;
	const char *apRoles[] = {Localize("IME background color"), Localize("IME text color"), Localize("IME selected text color"), Localize("IME selection background color")};
	if(NextRow("ime-color-role"))
	{
		DrawLabel(Localize("Edit color"));
		const int NewRole = DoSettingsDropDown(&Control, s_Role, apRoles, std::size(apRoles), s_RoleDropdown);
		if(!ReadOnly)
			s_Role = std::clamp(NewRole, 0, 3);
	}
	const std::array<SImeColorControls, 4> aControls = {{
		{&g_Config.m_ExImeBgColor, DefaultConfig::ExImeBgColor, g_Config.m_ExImeBgGradient, sizeof(g_Config.m_ExImeBgGradient),
			&g_Config.m_ExImeBgGradientType, &g_Config.m_ExImeBgGradientAngle, &g_Config.m_ExImeBgGradientCenterX, &g_Config.m_ExImeBgGradientCenterY, &g_Config.m_ExImeBgGradientRange, &g_Config.m_ExImeBgGradientReverse},
		{&g_Config.m_ExImeTextColor, DefaultConfig::ExImeTextColor, g_Config.m_ExImeTextGradient, sizeof(g_Config.m_ExImeTextGradient),
			&g_Config.m_ExImeTextGradientType, &g_Config.m_ExImeTextGradientAngle, &g_Config.m_ExImeTextGradientCenterX, &g_Config.m_ExImeTextGradientCenterY, &g_Config.m_ExImeTextGradientRange, &g_Config.m_ExImeTextGradientReverse},
		{&g_Config.m_ExImeSelectedTextColor, DefaultConfig::ExImeSelectedTextColor, g_Config.m_ExImeSelectedTextGradient, sizeof(g_Config.m_ExImeSelectedTextGradient),
			&g_Config.m_ExImeSelectedTextGradientType, &g_Config.m_ExImeSelectedTextGradientAngle, &g_Config.m_ExImeSelectedTextGradientCenterX, &g_Config.m_ExImeSelectedTextGradientCenterY, &g_Config.m_ExImeSelectedTextGradientRange, &g_Config.m_ExImeSelectedTextGradientReverse},
		{&g_Config.m_ExImeSelectedColor, DefaultConfig::ExImeSelectedColor, g_Config.m_ExImeSelectedGradient, sizeof(g_Config.m_ExImeSelectedGradient),
			&g_Config.m_ExImeSelectedGradientType, &g_Config.m_ExImeSelectedGradientAngle, &g_Config.m_ExImeSelectedGradientCenterX, &g_Config.m_ExImeSelectedGradientCenterY, &g_Config.m_ExImeSelectedGradientRange, &g_Config.m_ExImeSelectedGradientReverse},
	}};
	const auto &Settings = aControls[s_Role];
	static std::array<CButtonContainer, 4> s_aReset, s_aAdd, s_aRemove;
	static std::array<std::array<unsigned, CMessageGradient::MAX_COLORS>, 4> s_aColors;
	static std::array<int, 4> s_aOpacityIds;
	const bool HasAlpha = s_Role != 0;
	const SExGradientPaletteBinding Palette{Settings.m_pColor, Settings.m_pGradient, Settings.m_GradientSize, HasAlpha};
	if(Flow.Control("ime-color-reset", Metrics.m_ButtonHeight, Row, ui_token::settings::RowGap(LineSpacing)))
	{
		const auto ColorRow = ResolveSettingsColorRowLayout(Row, Metrics, false, false);
		CUIRect ColorLabel = ColorRow.m_LabelRect;
		ColorLabel.w = ColorRow.m_ColorButtonRect.x + ColorRow.m_ColorButtonRect.w - ColorLabel.x;
		SLabelProperties ColorLabelProps;
		ColorLabelProps.m_MaxWidth = ColorLabel.w;
		ColorLabelProps.m_EllipsisAtEnd = true;
		Ui()->DoLabel(&ColorLabel, apRoles[s_Role], BodySize, TEXTALIGN_ML, ColorLabelProps);
		if(Ui()->DoButton_ExIcon(&s_aReset[s_Role], EExIcon::ARROW_ROTATE_RIGHT, FontIcons::FONT_ICON_ARROW_ROTATE_RIGHT, 0, &ColorRow.m_ResetButtonRect, BUTTONFLAG_LEFT) && !ReadOnly)
		{
			*Settings.m_pColor = Settings.m_DefaultColor;
			CMessageGradient::Reset(Settings.m_pGradient, Settings.m_GradientSize);
			*Settings.m_pType = 0;
			*Settings.m_pAngle = 0;
			*Settings.m_pCenterX = *Settings.m_pCenterY = 50;
			*Settings.m_pRange = 100;
			*Settings.m_pReverse = 0;
			if(s_Role == 0)
				g_Config.m_ExImeOpacity = DefaultConfig::ExImeOpacity;
		}
		if(!PrewarmOnly)
			GameClient()->m_Tooltips.DoToolTip(&s_aReset[s_Role], &ColorRow.m_ResetButtonRect, Localize("Reset"));
	}
	DoColorGradientPalette(&Content, Settings.m_pColor, Settings.m_pGradient, Settings.m_GradientSize,
		&s_aAdd[s_Role], &s_aRemove[s_Role], s_aColors[s_Role].data(), Metrics, false, HasAlpha);

	if(NextRow("ime-opacity"))
	{
		DrawLabel(Localize("Opacity"));
		int Opacity = HasAlpha ? Palette.Opacity() : g_Config.m_ExImeOpacity;
		const int OldOpacity = Opacity;
		RenderExSettingsSliderWithValueInput(&s_aOpacityIds[s_Role], Control, &Opacity, 0, 100, "%", ReadOnly);
		if(Opacity != OldOpacity && !ReadOnly)
		{
			if(HasAlpha)
				Palette.SetOpacity(Opacity);
			else
				g_Config.m_ExImeOpacity = Opacity;
		}
	}
	static std::array<SExGradientGeometryState, 4> s_aGeometryStates;
	const SExGradientGeometryBinding Geometry = {Settings.m_pType, Settings.m_pAngle, Settings.m_pCenterX, Settings.m_pCenterY, Settings.m_pRange, Settings.m_pReverse};
	DoColorGradientGeometry(Content, Geometry, s_aGeometryStates[s_Role], Metrics, LabelWidth);
	if(NextRow("ime-font-size"))
	{
		DrawLabel(Localize("IME font size"));
		RenderExSettingsSliderWithValueInput(&g_Config.m_ExImeFontSize, Control, &g_Config.m_ExImeFontSize, 75, 200, "%", ReadOnly);
	}
	if(Flow.Control("ime-reset-all", RowHeight, Row, ui_token::settings::ActionGap(LineSpacing)))
	{
		static CButtonContainer s_ResetAll;
		if(DoSettingsButton_Menu(SETTINGS_EXCLIENT, EXCLIENT_SETTINGS_TAB_GAMEPLAY, EXCLIENT_SETTINGS_TAB_GAMEPLAY, &s_ResetAll, "ime-reset-all", Localize("Reset IME appearance"), 0, &Row, Metrics) && !ReadOnly)
		{
			for(const auto &Entry : aControls)
			{
				*Entry.m_pColor = Entry.m_DefaultColor;
				CMessageGradient::Reset(Entry.m_pGradient, Entry.m_GradientSize);
				*Entry.m_pType = 0;
				*Entry.m_pAngle = 0;
				*Entry.m_pCenterX = *Entry.m_pCenterY = 50;
				*Entry.m_pRange = 100;
				*Entry.m_pReverse = 0;
			}
			g_Config.m_ExImeOpacity = DefaultConfig::ExImeOpacity;
			g_Config.m_ExImeFontSize = DefaultConfig::ExImeFontSize;
		}
	}
}
