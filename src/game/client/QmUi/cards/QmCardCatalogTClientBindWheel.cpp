#include <base/math.h>
#include <base/str.h>
#include <base/system.h>

#include <engine/graphics.h>
#include <engine/keys.h>
#include <engine/shared/config.h>
#include <engine/storage.h>
#include <engine/textrender.h>

#include <game/client/QmUi/QmAnimResolve.h>
#include <game/client/QmUi/QmEntryListEditor.h>
#include <game/client/QmUi/QmTextSwap.h>
#include <game/client/QmUi/SecondaryPanel.h>
#include <game/client/QmUi/SettingsCard.h>
#include <game/client/QmUi/SettingsContentLayout.h>
#include <game/client/QmUi/SettingsPageLayout.h>
#include <game/client/QmUi/UiButtons.h>
#include <game/client/QmUi/UiForms.h>
#include <game/client/QmUi/UiSurfaceText.h>
#include <game/client/QmUi/UiTokens.h>
#include <game/client/QmUi/cards/QmCardCatalog.h>
#include <game/client/QmUi/cards/QmCardCatalogTClientInternal.h>
#include <game/client/QmUi/cards/QmProfilesLayout.h>
#include <game/client/animstate.h>
#include <game/client/components/assets_resource_registry.h>
#include <game/client/components/binds.h>
#include <game/client/components/menus.h>
#include <game/client/components/qmclient/bind_menu.h>
#include <game/client/components/qmclient/bind_menu_preview.h>
#include <game/client/components/qmclient/settings_asset_image_job.h>
#include <game/client/components/qmclient/wheel_presets.h>
#include <game/client/components/skins.h>
#include <game/client/components/tclient/bindwheel.h>
#include <game/client/components/tclient/skinprofiles.h>
#include <game/client/components/tooltips.h>
#include <game/client/gameclient.h>
#include <game/client/qm_icon.h>
#include <game/client/render.h>
#include <game/localization.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace qm_tclient_cards;

qm_card_catalog::STClientCardResult CMenus::RunTClientBindWheelCard(const qm_card_catalog::SQmCardBuildContext &Ctx, const char *pStableId, CUIRect &Content, qm_card_catalog::ETClientCardPass Pass)
{
	CUIRect MainView = Ctx.m_Page.m_ContentViewport;
	const CTClientCardMetricsScope CardMetrics(Ctx.m_Metrics);
	const bool ReadOnly = Ctx.m_ReadOnly || Pass != qm_card_catalog::ETClientCardPass::RENDER;
	std::unique_ptr<CUiRenderOnlyGuard> pRenderOnlyGuard;
	if(ReadOnly && !Ui()->RenderOnly())
		pRenderOnlyGuard = std::make_unique<CUiRenderOnlyGuard>(Ui());

	const auto &Metrics = Ctx.m_Metrics;
	const float UiScale = SettingsPageUiScale(MainView.w);
	IUiContext InputCtx = SettingsUiContext("settings_tclient_bind_menu_inputs", UiScale);
	if(ReadOnly)
	{
		InputCtx.m_pAnim = nullptr;
		InputCtx.m_pTree = nullptr;
	}

	auto &Wheel = GameClient()->m_BindWheel;
	const auto &vBinds = Wheel.m_vBinds;
	const auto vVisible = Wheel.VisibleBindIndices(-1);
	const uint64_t CardRevision = vVisible.size();
	if(Pass == qm_card_catalog::ETClientCardPass::REVISION)
		return {0.0f, CardRevision};

	static CLineInputBuffered<BINDWHEEL_MAX_NAME> s_Name;
	static CLineInputBuffered<BINDWHEEL_MAX_CMD> s_Command;
	static CButtonContainer s_ReaderButton, s_ClearButton, s_Save, s_New;
	static qm_entry_list_editor::SState s_List;
	static int s_Selected = -1;
	static bool s_Error = false;
	const auto Clear = [&]() {
		s_Selected = -1;
		s_Name.Clear();
		s_Command.Clear();
		s_Error = false;
	};
	const auto SelectEntry = [&](int Index) {
		s_Selected = Index;
		const auto &Bind = vBinds[vVisible[Index]];
		s_Name.Set(Bind.m_aName);
		s_Command.Set(Bind.m_aCommand);
		s_Error = false;
	};
	if(str_comp(pStableId, "deck:tclient-bind-wheel-editor") == 0)
	{
		const float SavedY = Content.y;
		CSettingsContentLayoutFlow Flow(Content);
		const bool CanInput = Flow.Input() && !ReadOnly;
		if(CanInput && s_Selected >= (int)vVisible.size())
			Clear();
		const float Gap = ui_token::settings::RowGap(Metrics.m_LineSpacing);
		CUIRect Row;
		if(Flow.Control("bind-wheel-key", Metrics.m_ButtonHeight, Row, Gap))
			DoLine_KeyReader(Row, s_ReaderButton, s_ClearButton, Localize("Trigger key"), "+bindwheel", Metrics.m_BodySize);
		if(Flow.Control("bind-wheel-center", Metrics.m_ButtonHeight, Row, Gap))
			DoSettingsButton_CheckBoxAutoVMarginAndSet(SETTINGS_TCLIENT, TCLIENT_TAB_BINDWHEEL, &g_Config.m_QmResetBindWheelMouse, "bind-wheel-center", Localize("Center the cursor when opening the wheel"), &g_Config.m_QmResetBindWheelMouse, &Row, Metrics.m_ButtonHeight, 0.0f, Metrics.m_BodySize);
		qm_entry_list_editor::SMetrics ListMetrics{
			.m_UiScale = UiScale,
			.m_RowHeight = Metrics.m_ListRowHeight,
			.m_BodySize = Metrics.m_BodySize,
			.m_SmallSize = Metrics.m_SmallSize,
		};
		qm_entry_list_editor::SOptions Options;
		Options.m_ShowHeader = false;
		Options.m_AllowAdd = false;
		Options.m_AllowDelete = true;
		Options.m_MaxVisibleRows = ui_token::list::MAX_VISIBLE_ROWS;
		Options.m_pEmptyText = Localize("No entries yet");
		Options.m_pDeleteTooltip = Localize("Delete entry");
		const float Height = qm_entry_list_editor::ResolveHeight(ListMetrics, (int)vVisible.size(), Options);
		if(Flow.Control("bind-wheel-list", Height, Row, Gap))
		{
			std::vector<qm_entry_list_editor::SItem> vItems;
			for(int Source : vVisible)
				vItems.push_back({vBinds[Source].m_aName, vBinds[Source].m_aCommand, true});
			const auto Result = qm_entry_list_editor::Do(InputCtx, s_List, Row, ListMetrics, "", vItems, s_Selected, CanInput, Options);
			if(CanInput && Result.m_Delete >= 0 && Result.m_Delete < (int)vVisible.size())
			{
				Wheel.RemoveBind(vVisible[Result.m_Delete]);
				Clear();
			}
			else if(CanInput && Result.m_ItemClicked && Result.m_Selected >= 0 && Result.m_Selected < (int)vVisible.size())
			{
				SelectEntry(Result.m_Selected);
			}
		}
		const auto Field = [&](const char *pId, const char *pLabel, CLineInput *pInput) {
			if(!Flow.Control(pId, Metrics.m_ButtonHeight, Row, Gap))
				return;
			CUIRect Label, Control;
			SplitSettingsControlRow(Row, Metrics, &Label, &Control);
			DoSettingsLabel(SETTINGS_TCLIENT, TCLIENT_TAB_BINDWHEEL, pId, &Label, pLabel, Metrics.m_BodySize, TEXTALIGN_ML);
			ui_widget::SInputFieldOptions FieldOptions;
			FieldOptions.m_pPlaceholder = pLabel;
			FieldOptions.m_FontSize = Metrics.m_BodySize;
			FieldOptions.m_Clearable = true;
			ui_widget::InputField(InputCtx, pInput, Control, FieldOptions, nullptr);
		};
		Field("bind-wheel-name", Localize("Name"), &s_Name);
		Field("bind-wheel-command", Localize("Command"), &s_Command);
		if(Flow.Control("bind-wheel-actions", Metrics.m_ButtonHeight, Row, Gap))
		{
			CUIRect New, Save;
			Row.VSplitMid(&New, &Save, Gap);
			if(DoSettingsButton_Menu(SETTINGS_TCLIENT, TCLIENT_TAB_BINDWHEEL, TCLIENT_TAB_BINDWHEEL, &s_New, "bind-wheel-new", Localize("New entry"), 0, &New, Metrics) && CanInput)
				Clear();
			if(DoSettingsButton_Menu(SETTINGS_TCLIENT, TCLIENT_TAB_BINDWHEEL, TCLIENT_TAB_BINDWHEEL, &s_Save, "bind-wheel-save", s_Selected < 0 ? Localize("Add") : Localize("Save"), 0, &Save, Metrics) && CanInput)
			{
				if(Wheel.SetBind(s_Selected < 0 ? -1 : vVisible[s_Selected], s_Name.GetString(), s_Command.GetString()))
					Clear();
				else
					s_Error = true;
			}
		}
		if(Flow.Control("bind-wheel-hint", Metrics.m_LineHeight, Row, Gap))
			Ui()->DoLabel(&Row, s_Error ? Localize("Check the name, command and wheel capacity") : Localize("Hold the key, point at a command and release"), Metrics.m_SmallSize, TEXTALIGN_ML);
		return {Content.y - SavedY, CardRevision};
	}
	const auto Menu = qm_bind_menu::EMenu::CUSTOM;
	const char *pWheelNameDisplay = Localize("Bind wheel");
	if(str_comp(pStableId, "deck:tclient-bind-wheel-preview") == 0)
	{
		CSettingsContentLayoutFlow Flow(Content);
		CUIRect Preview;
		const float Height = std::clamp(Content.w * ui_token::bind_menu::PREVIEW_HEIGHT_RATIO,
			ui_token::bind_menu::PREVIEW_MIN_HEIGHT * UiScale, ui_token::bind_menu::PREVIEW_MAX_HEIGHT * UiScale);
		if(!Flow.Control("bind-menu-preview", Height, Preview))
			return {0.0f, CardRevision};
		if(ReadOnly)
			return {Height, CardRevision};
		const auto LayoutKind = qm_bind_menu::ELayout::WHEEL;
		std::vector<qm_bind_menu_preview::SOption> vOptions;
		vOptions.reserve(vVisible.size());
		for(const int SourceIndex : vVisible)
		{
			const auto &Bind = vBinds[SourceIndex];
			const auto *pPreset = Wheel.PresetForBind(SourceIndex);
			vOptions.push_back({Bind.m_aName, Bind.m_aCommand, pPreset, pPreset == nullptr});
		}
		const auto Layout = qm_bind_menu_preview::BuildLayout(Preview, LayoutKind, (int)vOptions.size(), 0, UiScale, false, Menu);
		const vec2 PreviewMouse = Ui()->MousePos();
		const int PreviewHovered = Ui()->VisualMouseHovered(&Preview) ?
						   qm_bind_menu_preview::HitTest(Layout, PreviewMouse, (int)vOptions.size(), 0) :
						   -1;
		static CButtonContainer s_Preview;
		if(Flow.Input() && Ui()->DoButtonLogic(&s_Preview, 0, &Preview, BUTTONFLAG_LEFT) && PreviewHovered >= 0 && PreviewHovered < (int)vVisible.size())
			SelectEntry(PreviewHovered);
		const int Highlight = PreviewHovered >= 0 ? PreviewHovered : s_Selected < (int)vVisible.size() ? s_Selected :
														 -1;
		qm_bind_menu_preview::Render(Ui(), GameClient(), Layout, Menu, vOptions.data(), (int)vOptions.size(), Highlight, 0,
			UiScale, 1.0f, pWheelNameDisplay);
		return {Height, CardRevision};
	}
	return {0.0f, CardRevision};
}
