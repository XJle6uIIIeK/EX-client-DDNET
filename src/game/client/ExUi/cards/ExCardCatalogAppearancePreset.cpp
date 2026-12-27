#include "ExAppearancePreset.h"
#include "ExCardCatalogInternal.h"

#include <engine/textrender.h>

#include <game/client/ExUi/SettingsContentLayout.h>
#include <game/client/ExUi/SettingsPageLayout.h>
#include <game/client/ExUi/UiButtons.h>
#include <game/client/components/menus.h>
#include <game/localization.h>

#include <algorithm>
#include <string>

void CMenus::RenderExAppearancePresetContent(CUIRect &Content, const SSettingsContentMetrics &Metrics, bool PrewarmOnly)
{
	CSettingsContentLayoutFlow Flow(Content);
	const bool ReadOnly = PrewarmOnly || Ui()->RenderOnly();
	IUiContext Ctx = SettingsUiContext("settings_appearance_preset", Metrics.m_UiScale);
	const auto Measure = [this](const char *pValue, float Width, float Size) { return TextRender()->TextBoundingBox(Size, pValue, -1, Width).m_H + Size * 0.25f; };
	const auto DrawText = [this](const CUIRect &Row, const char *pText, float Size) {
		SLabelProperties Props;
		Props.m_MaxWidth = Row.w;
		Ui()->DoLabel(&Row, pText, Size, TEXTALIGN_ML, Props);
	};
	const auto RenderNote = [&](const char *pId, const char *pText) {
		Flow.Text(pId, pText, 0.0f, Metrics.m_SmallSize, ui_token::settings::RowGap(Metrics.m_LineSpacing), Measure, [&](const CUIRect &Row, const char *pValue) { DrawText(Row, pValue, Metrics.m_SmallSize); }, Metrics.m_LineHeight);
	};
	RenderNote("preset-summary", Localize("Applying this preset changes the appearance settings listed below."));
	const auto RenderChange = [&](const char *pId, const char *pLabel, const char *pValue) {
		Flow.TextColumns(pId, pLabel, pValue, Metrics.m_BodySize, Metrics.m_LineHeight, 0.62f, Metrics.m_LineSpacing, ui_token::settings::RowGap(Metrics.m_LineSpacing), Measure,
			[&](const CUIRect &Row, const char *pText) { DrawText(Row, pText, Metrics.m_BodySize); });
	};
	RenderChange("preset-latin-font", Localize("Latin font"), "LXGW WenKai");
	RenderChange("preset-cjk-font", Localize("CJK font"), "LXGW WenKai");
	for(const auto &Setting : ExAppearancePreset::IntSettings())
		RenderChange(Setting.m_pLabel, Localize(Setting.m_pLabel), Localize(Setting.m_pValueText));
	for(const auto &Setting : ExAppearancePreset::ColorSettings())
		RenderChange(Setting.m_pLabel, Localize(Setting.m_pLabel), Localize(Setting.m_pValueText));

	std::string FontConfig;
	const bool FontAvailable = TextRender()->ExFontFamilyDefaultConfig("LXGW WenKai", FontConfig) &&
				   FontConfig.size() < sizeof(g_Config.m_ExCustomFont) && FontConfig.size() < sizeof(g_Config.m_ExCustomFontCjk);
	const char *pAvailable = Localize("LXGW WenKai is available.");
	const char *pUnavailable = Localize("LXGW WenKai is unavailable. Current fonts and weights will be kept.");
	RenderNote("preset-font-status", FontAvailable ? pAvailable : pUnavailable);
	CUIRect Row;
	static CButtonContainer s_ApplyButton;
	if(Flow.Control("preset-apply", Metrics.m_LineHeight, Row) && ui_widget::SecondaryButton(Ctx, &s_ApplyButton, Localize("Apply EX recommended appearance"), Row, PrewarmOnly) && Flow.Input() && !ReadOnly)
	{
		if(ExAppearancePreset::Apply(g_Config, FontAvailable ? FontConfig.c_str() : nullptr))
		{
			TextRender()->SetCustomFace(g_Config.m_ExCustomFont);
			TextRender()->SetCustomFaceCjk(g_Config.m_ExCustomFontCjk);
			TextRender()->SetCustomFontWeight(g_Config.m_ExCustomFontWeight);
			TextRender()->SetCustomFontWeightCjk(g_Config.m_ExCustomFontWeightCjk);
		}
	}
	Flow.Space(ui_token::settings::RowGap(Metrics.m_LineSpacing));
}

namespace ex_card_catalog
{
	bool BuildAppearancePresetCard(const SExCardBuildContext &Ctx, SSettingsCardDefinition &Out)
	{
		MakeModuleCard(
			Ctx,
			ex_module::EExModuleId::AppearancePreset,
			"ex:appearance_preset",
			"EX recommended appearance",
			"Preview and apply a fixed appearance preset",
			[Ctx](CUIRect &Content) { ExCardRenderHook::RenderExAppearancePresetContent(Ctx.m_pMenus, Content, Ctx.m_Metrics, Ctx.m_ReadOnly); },
			Out);
		UseDeclaredModuleContent(Ctx, Out);
		return true;
	}
}
