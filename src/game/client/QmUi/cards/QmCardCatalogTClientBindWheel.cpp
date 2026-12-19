#include <base/math.h>
#include <base/str.h>
#include <base/system.h>

#include <engine/graphics.h>
#include <engine/keys.h>
#include <engine/shared/config.h>
#include <engine/storage.h>
#include <engine/textrender.h>

#include <game/client/QmUi/QmAnimResolve.h>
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
#include <game/client/components/qmclient/settings_asset_image_job.h>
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
	static CButtonContainer s_ReaderButton, s_ClearButton, s_Save, s_Add, s_Remove;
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
		const bool Selected = s_Selected >= 0 && s_Selected < (int)vVisible.size();
		const auto Save = [&](int Index) {
			s_Error = !Wheel.SetBind(Index, s_Name.IsEmpty() ? "*" : s_Name.GetString(), s_Command.GetString());
			if(!s_Error && Index < 0)
				Clear();
		};
		const auto Button = [&](CButtonContainer &Id, const char *pId, const char *pText, CUIRect Rect, bool Enabled) {
			return DoSettingsButton_Menu(SETTINGS_TCLIENT, TCLIENT_TAB_BINDWHEEL, TCLIENT_TAB_BINDWHEEL, &Id, pId, pText, Enabled ? 0 : -1, &Rect, Metrics) && CanInput && Enabled;
		};
		if(Flow.Control("bind-wheel-override", Metrics.m_ButtonHeight, Row, Gap) &&
			Button(s_Save, "bind-wheel-save", Localize("Override selected"), Row, Selected))
			Save(vVisible[s_Selected]);
		if(Flow.Control("bind-wheel-actions", Metrics.m_ButtonHeight, Row, Gap))
		{
			CUIRect Remove, Add;
			Row.VSplitMid(&Remove, &Add, Gap);
			if(Button(s_Remove, "bind-wheel-remove", Localize("Remove bind"), Remove, Selected))
			{
				Wheel.RemoveBind(vVisible[s_Selected]);
				Clear();
			}
			else if(Button(s_Add, "bind-wheel-add", Localize("Add bind"), Add, true))
				Save(-1);
		}
		const auto Hint = [&](const char *pId, const char *pText) {
			if(Flow.Control(pId, Metrics.m_LineHeight, Row, Gap))
				Ui()->DoLabel(&Row, pText, Metrics.m_SmallSize, TEXTALIGN_ML);
		};
		Hint("bind-wheel-hint", s_Error ? Localize("Check the name, command and wheel capacity") : Localize("Commands run in the console, not in chat"));
		Hint("bind-wheel-left", Localize("Left click to select and copy"));
		Hint("bind-wheel-right", Localize("Right click to swap with the selected bind"));
		Hint("bind-wheel-middle", Localize("Middle click to select without copying"));
		if(Flow.Control("bind-wheel-key", Metrics.m_ButtonHeight, Row, Gap))
			DoLine_KeyReader(Row, s_ReaderButton, s_ClearButton, Localize("Trigger key"), "+bindwheel", Metrics.m_BodySize);
		if(Flow.Control("bind-wheel-center", Metrics.m_ButtonHeight, Row, Gap))
			DoSettingsButton_CheckBoxAutoVMarginAndSet(SETTINGS_TCLIENT, TCLIENT_TAB_BINDWHEEL, &g_Config.m_QmResetBindWheelMouse, "bind-wheel-center", Localize("Center the cursor when opening the wheel"), &g_Config.m_QmResetBindWheelMouse, &Row, Metrics.m_ButtonHeight, 0.0f, Metrics.m_BodySize);
		return {Content.y - SavedY, CardRevision};
	}
	if(str_comp(pStableId, "deck:tclient-bind-wheel-preview") != 0)
		return {};

	CSettingsContentLayoutFlow Flow(Content);
	CUIRect Preview;
	const float Height = std::min(Content.w, MainView.h * 0.78f);
	if(!Flow.Control("bind-menu-preview", Height, Preview))
		return {0.0f, CardRevision};
	if(ReadOnly)
		return {Height, CardRevision};

	const vec2 Center = Preview.Center();
	const float Radius = Height * 0.5f;
	const int Count = (int)vVisible.size();
	const float Step = 2.0f * pi / std::max(1, Count);
	const vec2 Offset = Ui()->MousePos() - Center;
	const float Distance = length(Offset);
	int Hovered = -1;
	if(Ui()->MouseHovered(&Preview) && Distance < Radius && !Ui()->IsPopupOpen())
	{
		if(Count && Distance > Radius * 0.25f)
		{
			Hovered = CQmBindWheelState::SelectedWheel(Offset, Count, Radius * 0.25f);
			if(Flow.Input())
			{
				if(Ui()->MouseButtonClicked(0))
					SelectEntry(Hovered);
				else if(Ui()->MouseButtonClicked(1) && s_Selected >= 0 && s_Selected < Count &&
					Wheel.SwapBinds(vVisible[s_Selected], vVisible[Hovered]))
					s_Selected = Hovered;
				else if(Ui()->MouseButtonClicked(2))
					s_Selected = Hovered;
			}
		}
		else if(Flow.Input() && Ui()->MouseButtonClicked(0))
			Clear();
	}

	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	Graphics()->SetColor(0.0f, 0.0f, 0.0f, 0.3f);
	Graphics()->DrawCircle(Center.x, Center.y, Radius, 64);
	Graphics()->QuadsEnd();
	for(int i = 0; i < Count; ++i)
	{
		const vec2 Pos = Center + direction(Step * i) * (Radius * 0.75f);
		const float Size = Metrics.m_BodySize * (i == s_Selected ? 1.7f : i == Hovered ? 1.35f : 1.1f);
		const float Width = std::min(Preview.w - 2.0f * std::abs(Pos.x - Center.x), std::max(Size * 2.0f, Step * Radius * 0.72f));
		CUIRect Rect{Pos.x - Width * 0.5f, Pos.y - Size, Width, Size * 2.0f};
		SLabelProperties Props;
		Props.m_MaxWidth = Width;
		Props.m_EllipsisAtEnd = true;
		Props.SetColor(i == s_Selected ? ColorRGBA(0.5f, 1.0f, 0.75f, 1.0f) : TextRender()->DefaultTextColor());
		Ui()->DoLabel(&Rect, vBinds[vVisible[i]].m_aName, Size, TEXTALIGN_MC, Props);
	}
	return {Height, CardRevision};
}
