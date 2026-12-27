#include <engine/shared/ex_visuals.h>
#include "ExCardCatalog.h"
#include "ExCardCatalogTClientInternal.h"
#include "ExWarListCardModel.h"

#include <base/str.h>

#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <game/client/ExUi/ExIconSwap.h>
#include <game/client/ExUi/UiButtons.h>
#include <game/client/ExUi/UiForms.h>
#include <game/client/ExUi/UiSurface.h>
#include <game/client/ExUi/UiTag.h>
#include <game/client/animstate.h>
#include <game/client/components/menus.h>
#include <game/client/components/settings_resource_jobs.h>
#include <game/client/gameclient.h>
#include <game/client/ex_icon.h>
#include <game/client/render.h>
#include <game/client/ui_listbox.h>
#include <game/localization.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <optional>
#include <vector>

using namespace FontIcons;
using namespace ex_tclient_cards;
using namespace ex_warlist_card;

namespace ex_tclient_cards
{
	float TClientDeclaredRegion(const char *pId, float Width, const std::function<void(CUIRect &)> &Render, CUIRect *pRect);
}

namespace
{
	constexpr auto NEW_GROUP_COLOR = ui_token::color::DANGER;
	constexpr int PLAYER_ROWS = 14;
	constexpr int ENTRY_ROWS = 14;
	constexpr int GROUP_ROWS = 9;

	struct SListBoxes
	{
		CListBox m_List;
		CListBox m_PreviewList;

		CListBox &Start(bool ReadOnly, const CUIRect &Rect, const SSettingsContentMetrics &Metrics, float RowHeight, int Count, int Rows, int Selection)
		{
			CListBox &List = ReadOnly ? m_PreviewList : m_List;
			List.SetActive(!ReadOnly);
			List.SetScrollProfile(EExScrollProfile::SETTINGS_INNER);
			List.SetWheelOwnerPriority(EUiWheelOwnerPriority::COMPOSITE_CONTROL);
			List.SetCapsuleRows(Metrics.m_BodySize);
			List.SetContainerPadding(Count > 0 ? ui_token::list::ContainerPadding(RowHeight) : 0.0f);
			List.SetVisibleRowRange(Rows, Rows);
			List.DoStart(RowHeight, Count, 1, 2, Selection, &Rect);
			return List;
		}
	};

	SSettingsSkinListVisibleRange VisibleRows(CListBox &List, float RowHeight, int Count)
	{
		const auto Range = SettingsSkinListVisibleRangeForScroll(List.ScrollOffsetY(), List.ViewHeight(),
			RowHeight + ui_token::list::ROW_SPACING, 1, Count, 1);
		List.SkipItems(Range.m_FirstItem);
		return Range;
	}

	struct SListItem
	{
		char m_Id = 0;
		CButtonContainer m_Action;
	};

	struct SRemoval
	{
		CUi::SConfirmPopupContext m_Confirm;
		std::optional<SWarListRemoval> m_Pending;
		bool m_Group = false;

		void Open(CUi &Ui, const CExWarListModel &Model, int Index, bool Group, const char *pLabel)
		{
			m_Group = Group;
			m_Pending = SWarListRemoval{Model.Revision(), static_cast<size_t>(Index)};
			m_Confirm.Reset();
			m_Confirm.DefaultButtons();
			m_Confirm.m_Tone = CUi::SConfirmPopupContext::ETone::DANGER;
			str_format(m_Confirm.m_aMessage, sizeof(m_Confirm.m_aMessage),
				Group ? Localize("Are you sure that you want to remove '%s' from your war groups?") :
					Localize("Are you sure that you want to remove '%s' from your war list?"),
				pLabel);
			if(Group)
			{
				str_append(m_Confirm.m_aMessage, " ");
				str_append(m_Confirm.m_aMessage, Localize("Entries in it will fall back to none."));
			}
			Ui.ShowPopupConfirm(Ui.MouseX(), Ui.MouseY(), &m_Confirm);
		}
	};

	struct SEntryView
	{
		std::vector<int> m_vRows;
		uint64_t m_Revision = UINT64_MAX;
		CWarType *m_pGroup = nullptr;
		bool m_Reversed = false;
		char m_aSearch[128] = "";

		void Prepare(const CExWarListModel &Model, const char *pSearch, CWarType *pGroup, bool Reversed)
		{
			if(m_Revision == Model.Revision() && m_pGroup == pGroup && m_Reversed == Reversed && str_comp(m_aSearch, pSearch) == 0)
				return;
			m_vRows.clear();
			for(int i = 0; i < static_cast<int>(Model.m_vWarEntries.size()); ++i)
				if(MatchesEntryFilter(Model.m_vWarEntries[i], pSearch, pGroup))
					m_vRows.push_back(i);
			if(Reversed)
				std::reverse(m_vRows.begin(), m_vRows.end());
			m_Revision = Model.Revision();
			m_pGroup = pGroup;
			m_Reversed = Reversed;
			str_copy(m_aSearch, pSearch);
		}
	};

	template<typename T>
	void EnsureItems(std::deque<T> &Items, size_t Count)
	{
		// 动作 ID 由容器中的对象提供。增加条目时保留已有地址。
		if(Items.size() < Count)
			Items.resize(Count);
	}
} // namespace

ex_card_catalog::STClientCardResult CMenus::RunTClientWarListCard(const ex_card_catalog::SExCardBuildContext &Ctx, const char *pStableId, CUIRect &Content, ex_card_catalog::ETClientCardPass Pass)
{
	if(str_comp(pStableId, "deck:tclient-warlist") != 0)
		return {};
	auto &WarList = GameClient()->m_WarList;
	static CLineInputBuffered<MAX_WARLIST_TYPE_LENGTH> s_GroupName;
	static int s_Gradient = 0, s_Speed = 35;
	static unsigned s_EndColor = 0x9fffbb;
	static unsigned s_Color = color_cast<ColorHSLA>(NEW_GROUP_COLOR).Pack(false);
	static bool s_Reversed = true;
	static CEntryForm s_Form;
	static CLineInputBuffered<128> s_PlayerSearchInput;
	static CLineInputBuffered<128> s_EntriesFilterInput;
	uint64_t CardRevision = WarList.Revision();
	const auto Hash = [&](uint64_t Value) { CardRevision = CardRevision * 1099511628211ULL ^ Value; };
	Hash(s_Gradient);
	Hash(s_Form.Selected(WarList) + 1);
	Hash(static_cast<int>(s_Form.Match()));
	Hash(str_quickhash(s_EntriesFilterInput.GetString()));
	Hash(str_quickhash(s_PlayerSearchInput.GetString()));
	if(Pass == ex_card_catalog::ETClientCardPass::REVISION)
		return {0.0f, CardRevision};

	const auto &Metrics = Ctx.m_Metrics;
	const CTClientCardMetricsScope CardMetrics(Metrics);
	const float Gap = Metrics.m_LineSpacing;
	const float RowHeight = std::max(Metrics.m_ListRowHeight, Metrics.m_ButtonHeight);
	const bool ReadOnly = Ctx.m_ReadOnly || Pass != ex_card_catalog::ETClientCardPass::RENDER;
	const auto *pScope = CSettingsContentLayoutScope::Current();
	const bool CanInput = !ReadOnly && !Ui()->RenderOnly() && (pScope == nullptr || pScope->m_Pass == ESettingsContentPass::INPUT);

	IUiContext InputCtx = SettingsUiContext("settings_tclient_warlist", Metrics.m_UiScale);
	if(ReadOnly)
	{
		InputCtx.m_pAnim = nullptr;
		InputCtx.m_pTree = nullptr;
	}
	const auto CollectPlanText = [&](const char *pTextId, const char *pText, const CUIRect &Rect, float Size, int Align, const SLabelProperties &Props, const char *pSourceTag) {
		if(!m_MenuTextPlanCollecting || pText == nullptr || pText[0] == '\0')
			return;
		uint32_t Identity = str_quickhash(pText);
		Identity ^= static_cast<uint32_t>(static_cast<int>(Size * ui_token::tclient::warlist::PLAN_TEXT_SIZE_SCALE)) * 0x9e3779b9u;
		Identity ^= static_cast<uint32_t>(Align) * 0x85ebca6bu;
		char aTextId[64];
		str_format(aTextId, sizeof(aTextId), "tclient-warlist-%s-%08x", pTextId, Identity);
		CollectMenuTextPlanItem(MENU_TEXT_SCOPE_SETTINGS, SETTINGS_TCLIENT, TCLIENT_TAB_WARLIST, -1,
			aTextId, pText, &Rect, Size, Align, Props, BuildMenuTextStyleKey(&Rect, Size, Align, Props), pSourceTag);
	};
	const auto Label = [&](const CUIRect &Rect, const char *pText, float Size, ColorRGBA Color, int Align = TEXTALIGN_ML) {
		SLabelProperties Props;
		Props.m_MaxWidth = Rect.w;
		Props.m_EnableWidthCheck = false;
		Props.m_EllipsisAtEnd = true;
		Props.m_DisallowNewline = true;
		Props.SetColor(Color);
		CollectPlanText("label", pText, Rect, Size, Align, Props, "tclient-warlist-label");
		if(Rect.w > 0.0f)
			Ui()->DoLabel(&Rect, pText, Size, Align, Props);
	};
	const auto GroupLabel = [&](const CUIRect &Rect, const CWarType &Group, int Align) {
		const auto Gradient = Group.Gradient();
		const SGroupTextGradient Style{Group.m_Color, Gradient.m_EndColor, Gradient.m_Speed, Gradient.m_Gradient != 0};
		const auto *pPrevious = g_pGroupTextGradient;
		g_pGroupTextGradient = &Style;
		Label(Rect, Group.m_aWarName, Metrics.m_BodySize, Group.m_Color, Align);
		g_pGroupTextGradient = pPrevious;
	};
	const auto Body = [&](const CUIRect &Rect, const char *pText) {
		Label(Rect, pText, Metrics.m_BodySize, TextRender()->DefaultTextColor());
	};
	const auto Heading = [&](const CUIRect &Rect, const char *pText) {
		Label(Rect, pText, Metrics.m_HeadlineSize, TextRender()->DefaultTextColor());
	};
	const auto Tooltip = [&](const void *pId, const CUIRect &Rect, const char *pText) {
		GameClient()->m_Tooltips.DoToolTipForRect(pId, &Rect, pText);
	};
	const auto Icon = [&](CButtonContainer &Id, EExIcon Type, const char *pGlyph, const CUIRect &Rect, const char *pHint, bool Enabled = true) {
		const bool Clicked = Ui()->DoButton_ExIcon(&Id, Type, pGlyph, 0, &Rect, IGraphics::CORNER_ALL, IGraphics::CORNER_ALL, Enabled);
		Tooltip(&Id, Rect, pHint);
		return CanInput && Enabled && Clicked;
	};
	const auto Button = [&](CButtonContainer &Id, const char *pId, const char *pText, CUIRect Rect, bool Enabled = true) {
		return DoSettingsButton_Menu(SETTINGS_TCLIENT, TCLIENT_TAB_WARLIST, TCLIENT_TAB_WARLIST, &Id, pId, pText, Enabled ? 0 : -1, &Rect, Metrics) && CanInput && Enabled;
	};
	const auto Input = [&](CLineInput &Field, const CUIRect &Rect, const char *pPlaceholder, bool Search = false, bool Enabled = true) {
		ui_widget::SInputFieldOptions Options;
		Options.m_FontSize = Metrics.m_BodySize;
		Options.m_pPlaceholder = pPlaceholder;
		Options.m_Mode = Search ? ui_widget::EInputFieldMode::SEARCH : ui_widget::EInputFieldMode::TEXT;
		// 该行内的输入全部是可整体替换的文本（搜索、战队名、玩家名、理由），
		// 统一保留清除叉；不在此 helper 里处理任何数值输入。
		Options.m_Clearable = true;
		Options.m_ProcessInput = !ReadOnly && Enabled && !Ui()->IsPopupOpen() && !GameClient()->m_GameConsole.IsActive();
		SLabelProperties Props;
		Props.m_MaxWidth = Rect.w;
		Props.m_MinimumFontSize = Metrics.m_BodySize;
		Props.m_EllipsisAtEnd = true;
		CollectPlanText(Search ? "search-placeholder" : "input-placeholder", pPlaceholder, Rect, Metrics.m_BodySize, TEXTALIGN_ML, Props, "tclient-warlist-input");
		ui_widget::InputField(InputCtx, &Field, Rect, Options);
	};
	const auto Swatch = [&](const CUIRect &Rect, ColorRGBA Color) {
		DrawRoundedSurface(Ui(), Rect, Color, ui_token::color::COLOR_TRANSPARENT, ui_token::radius::TIGHT);
	};
	const auto SwatchRect = [&](CUIRect &Row) {
		CUIRect Chip;
		const float Side = std::min({Metrics.m_SmallSize, Row.h, Row.w});
		Row.VSplitLeft(Side, &Chip, &Row);
		Row.VSplitLeft(std::min(Row.w, Gap), nullptr, &Row);
		Chip.y += (Chip.h - Side) * ui_token::tclient::HALF;
		Chip.h = Side;
		return Chip;
	};
	const auto MatchChoice = [&](CUIRect Row, CButtonContainer(&aButtons)[2], EMatch Match, const char *pPlayer, const char *pClan) {
		const char *apLabels[] = {pPlayer, pClan};
		const int Selection = DoSegmentedChoice(aButtons, apLabels, 2, static_cast<int>(Match), Row, ui_token::radius::BASE, nullptr, Metrics.m_BodySize);
		return CanInput && Selection >= 0 && Selection < 2 ? static_cast<EMatch>(Selection) : Match;
	};
	const auto ListHeight = [&](int Count, int Rows) {
		const float Padding = Count > 0 ? ui_token::list::ContainerPadding(RowHeight) : 0.0f;
		return ui_token::list::PaddedRowsHeight(Rows, RowHeight, ui_token::list::ROW_SPACING, Padding);
	};
	const auto EmptyList = [&](const CUIRect &Rect, const char *pMessage) {
		Label(Rect, pMessage, Metrics.m_SmallSize, ui_token::color::TEXT_SECONDARY, TEXTALIGN_MC);
	};

	static CLineInputBuffered<MAX_NAME_LENGTH> s_NameInput;
	static CLineInputBuffered<MAX_CLAN_LENGTH> s_ClanInput;
	static CLineInputBuffered<MAX_WARLIST_REASON_LENGTH> s_ReasonInput;
	const auto RefreshEditorInputs = [&] {
		s_NameInput.Set(s_Form.m_aName);
		s_ClanInput.Set(s_Form.m_aClan);
		s_ReasonInput.Set(s_Form.m_aReason);
		(s_Form.Match() == EMatch::PLAYER ? static_cast<CLineInput &>(s_ClanInput) : static_cast<CLineInput &>(s_NameInput)).Deactivate();
	};
	const auto ExitEditor = [&] {
		s_Form.Exit();
		RefreshEditorInputs();
	};
	if(CanInput && s_Form.Synchronize(WarList))
		RefreshEditorInputs();

	static SRemoval s_Removal;
	if(CanInput && s_Removal.m_Pending)
	{
		if(s_Removal.m_Confirm.m_Result == CUi::SConfirmPopupContext::CONFIRMED)
		{
			const int Selected = s_Form.Selected(WarList);
			const auto Removal = *s_Removal.m_Pending;
			if(s_Removal.m_Group)
			{
				if(Removal.m_Revision == WarList.Revision() && Removal.m_Index < WarList.m_WarTypes.size())
				{
					const CWarType *pRemoved = WarList.m_WarTypes[Removal.m_Index];
					if(s_Form.m_pGroup == pRemoved)
						s_Form.m_pGroup = Selected >= 0 ? WarList.m_pWarTypeNone : nullptr;
					Removal.RemoveType(WarList);
					s_Form.AcceptRevision(WarList, Selected);
				}
			}
			else if(Removal.m_Revision == WarList.Revision() && Removal.m_Index < WarList.m_vWarEntries.size())
			{
				Removal.RemoveEntry(WarList);
				s_Form.AcceptRevision(WarList, Selected, static_cast<int>(Removal.m_Index));
				RefreshEditorInputs();
			}
			s_Removal.m_Pending.reset();
		}
		else if(s_Removal.m_Confirm.m_Result == CUi::SConfirmPopupContext::CANCELED || !Ui()->IsPopupOpen(&s_Removal.m_Confirm))
			s_Removal.m_Pending.reset();
	}

	const auto SelectGroup = [&](CWarType *pGroup) {
		s_Form.m_pGroup = pGroup;
		s_GroupName.Set(pGroup->m_aWarName);
		s_Color = color_cast<ColorHSLA>(pGroup->m_Color).Pack(false);
		const auto Style = pGroup->Gradient();
		s_Gradient = Style.m_Gradient;
		s_EndColor = Style.m_EndColor;
		s_Speed = Style.m_Speed;
	};
	if(CanInput && GroupIndex(WarList, s_Form.m_pGroup) < 0 && !WarList.m_WarTypes.empty())
		SelectGroup(TargetGroup(WarList, nullptr));

	const auto RenderPlayers = [&](CUIRect &Column) {
		CSettingsContentLayoutFlow Flow(Column);
		CUIRect Row;
		if(Flow.Control("players-title", Metrics.m_LineHeight, Row))
			Heading(Row, Localize("Online Players"));
		std::array<int, MAX_CLIENTS> aClients;
		int Count = 0;
		for(int i = 0; i < MAX_CLIENTS; ++i)
		{
			const auto &Client = GameClient()->m_aClients[i];
			if(GameClient()->m_Snap.m_apPlayerInfos[i] && MatchesCandidateFilter(ESource::ONLINE, Client.m_aName, Client.m_aClan, s_PlayerSearchInput.GetString()))
				aClients[Count++] = i;
		}
		if(Flow.Control("players-list", ListHeight(Count, PLAYER_ROWS), Row, Gap))
		{
			static SListBoxes s_Lists;
			static std::array<SListItem, MAX_CLIENTS> s_aItems;
			static std::array<CButtonContainer, MAX_CLIENTS> s_aClan;
			auto &List = s_Lists.Start(ReadOnly, Row, Metrics, RowHeight, Count, PLAYER_ROWS, -1);
			for(int i = 0; i < Count; ++i)
			{
				const int Id = aClients[i];
				auto &Controls = s_aItems[Id];
				const auto Item = List.DoNextItem(&Controls.m_Id);
				if(!Item.m_Visible)
					continue;
				const auto &Client = GameClient()->m_aClients[Id];
				CUIRect Avatar, Detail, Name, Clan;
				Item.m_ContentRect.VSplitLeft(std::min(RowHeight, Item.m_ContentRect.w), &Avatar, &Detail);
				Detail.VSplitMid(&Name, &Clan, Gap);
				if(Flow.Drawing())
				{
					CTeeRenderInfo Tee = Client.m_RenderInfo;
					Tee.m_Size = RowHeight;
					RenderTeeCute(CAnimState::GetIdle(), &Tee, 0, vec2(1.0f, 0.0f), Avatar.Center(), true);
				}
				const auto &Data = WarList.GetWarData(Id);
				const auto Pick = [&](CUIRect Rect, CButtonContainer &ButtonId, const char *pText, ColorRGBA Color, EMatch Match) {
					if(!pText[0])
						return;
					if(Ui()->VisualMouseHovered(&Rect))
						Rect.Draw(ColorRGBA(1, 1, 1, 0.18f), IGraphics::CORNER_ALL, Rect.h * 0.3f);
					Label(Rect, pText, Metrics.m_SmallSize, Color);
					Tooltip(&ButtonId, Rect, pText);
					if(Ui()->DoButtonLogic(&ButtonId, 0, &Rect, BUTTONFLAG_LEFT) && CanInput)
					{
						s_Form.ChangeMatch(Match);
						str_copy(s_Form.m_aName, Match == EMatch::PLAYER ? pText : "");
						str_copy(s_Form.m_aClan, Match == EMatch::CLAN ? pText : "");
						RefreshEditorInputs();
					}
				};
				Pick(Name, Controls.m_Action, Client.m_aName, Data.m_NameColor, EMatch::PLAYER);
				Pick(Clan, s_aClan[Id], Client.m_aClan, Data.m_ClanColor, EMatch::CLAN);
			}
			List.DoEnd();
			if(Count == 0)
				EmptyList(Row, s_PlayerSearchInput.IsEmpty() ? Localize("No players online") : Localize("No entries match"));
		}
		if(Flow.Control("players-search", Metrics.m_InputHeight, Row, Gap))
			Input(s_PlayerSearchInput, Row, Localize("Search"), true);
	};

	const auto RenderGroups = [&](CUIRect &Column) {
		CSettingsContentLayoutFlow Flow(Column);
		CUIRect Row;
		if(Flow.Control("groups-title", Metrics.m_LineHeight, Row))
			Heading(Row, Localize("War Groups"));
		const int Count = (int)WarList.m_WarTypes.size();
		const int Selected = GroupIndex(WarList, s_Form.m_pGroup);
		if(Flow.Control("groups-list", ListHeight(Count, GROUP_ROWS), Row, Gap))
		{
			static SListBoxes s_Lists;
			static std::deque<SListItem> s_Items;
			EnsureItems(s_Items, Count);
			auto &List = s_Lists.Start(ReadOnly, Row, Metrics, RowHeight, Count, GROUP_ROWS, Selected);
			bool Deleting = false;
			for(int i = 0; i < Count; ++i)
			{
				const auto Item = List.DoNextItem(&s_Items[i].m_Id);
				if(!Item.m_Visible)
					continue;
				const auto *pGroup = WarList.m_WarTypes[i];
				CUIRect Detail = Item.m_ContentRect;
				if(pGroup->m_Removable)
				{
					CUIRect Delete;
					Detail.VSplitRight(std::min(Detail.w, RowHeight), &Detail, &Delete);
					if(Icon(s_Items[i].m_Action, EExIcon::TRASH, FONT_ICON_TRASH, Delete, Localize("Delete group")))
					{
						Deleting = true;
						s_Removal.Open(*Ui(), WarList, i, true, pGroup->m_aWarName);
					}
				}
				Swatch(SwatchRect(Detail), pGroup->m_Color);
				GroupLabel(Detail, *pGroup, TEXTALIGN_ML);
			}
			const int Chosen = List.DoEnd();
			if(CanInput && !Deleting && Chosen >= 0 && Chosen < Count && (List.WasItemSelected() || Chosen != Selected))
				SelectGroup(WarList.m_WarTypes[Chosen]);
		}
		if(Flow.Control("groups-name", Metrics.m_InputHeight, Row, Gap))
			Input(s_GroupName, Row, Localize("Group name"));
		if(Flow.Control("groups-color", Metrics.m_ButtonHeight, Row, Gap))
		{
			static CButtonContainer s_Reset;
			DoLine_ColorPicker(&s_Reset, CurrentSettingsContentMetrics(), &Row, Localize("Color"), &s_Color, NEW_GROUP_COLOR, false, nullptr, false, false);
		}
		if(Flow.Control("group-gradient", Metrics.m_ButtonHeight, Row, Gap))
			DoTClientSettingsButton_CheckBoxAutoVMarginAndSet(&s_Gradient, "group-gradient", Localize("Gradient"), &s_Gradient, &Row, Metrics.m_ButtonHeight);
		if(s_Gradient)
		{
			static CButtonContainer s_ResetEnd;
			if(Flow.Control("group-end", Metrics.m_ButtonHeight, Row, Gap))
				DoLine_ColorPicker(&s_ResetEnd, CurrentSettingsContentMetrics(), &Row, Localize("End color"), &s_EndColor, color_cast<ColorRGBA>(ColorHSLA(0x9fffbb)), false, nullptr, false, false);
			if(Flow.Control("group-speed", Metrics.m_ButtonHeight, Row, Gap))
				DoSettingsScrollbarOption(SETTINGS_TCLIENT, TCLIENT_TAB_WARLIST, -1, "group-speed", &s_Speed, &s_Speed, &Row, Localize("Gradient speed"), 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
		}
		const auto SaveGradient = [](CWarType &Group) {
			Group.SetGradient({s_Gradient, s_EndColor, s_Speed});
		};
		if(Flow.Control("groups-actions", Metrics.m_ButtonHeight, Row, Gap))
		{
			CUIRect Override, Add;
			Row.VSplitMid(&Override, &Add, Gap);
			static CButtonContainer s_Override, s_Add;
			const char *pName = s_GroupName.GetString();
			const bool Valid = !s_GroupName.IsEmpty() && str_comp_nocase(pName, "none") != 0;
			const auto *pExisting = WarList.FindWarType(pName);
			const bool Unique = pExisting == WarList.m_pWarTypeNone;
			const auto Color = color_cast<ColorRGBA>(ColorHSLA(s_Color, false));
			const int Entry = s_Form.Selected(WarList);
			const int Index = GroupIndex(WarList, s_Form.m_pGroup);
			if(Button(s_Override, "groups-override", Localize("Override group"), Override, Valid && Index > 0 && ((s_Form.m_pGroup->m_Removable && Unique) || pExisting == s_Form.m_pGroup)))
			{
				if(s_Form.m_pGroup->m_Removable)
					RenameEditableWarType(WarList, s_Form.m_pGroup, pName, Color);
				else
					WarList.UpsertWarType(Index, pName, Color);
				SaveGradient(*WarList.m_WarTypes[Index]);
				s_Form.AcceptRevision(WarList, Entry);
			}
			if(Button(s_Add, "groups-add", Localize("Add group"), Add, Valid && Unique) && WarList.AddWarType(pName, Color))
			{
				SaveGradient(*WarList.FindWarType(pName));
				SelectGroup(WarList.FindWarType(pName));
				s_Form.AcceptRevision(WarList, Entry);
			}
		}
	};

	static int s_ScrollToEntry = -1;
	const auto RenderEntries = [&](CUIRect &Column) {
		CSettingsContentLayoutFlow Flow(Column);
		CUIRect Row;
		static SEntryView s_View;
		s_View.Prepare(WarList, s_EntriesFilterInput.GetString(), nullptr, s_Reversed);
		const int Total = static_cast<int>(WarList.m_vWarEntries.size());
		if(Flow.Control("entries-title", Metrics.m_LineHeight, Row))
		{
			char aTitle[96];
			if(!s_EntriesFilterInput.IsEmpty())
				str_format(aTitle, sizeof(aTitle), "%s (%d / %d)", Localize("War Entries"), static_cast<int>(s_View.m_vRows.size()), Total);
			else
				str_format(aTitle, sizeof(aTitle), "%s (%d)", Localize("War Entries"), Total);
			Heading(Row, aTitle);
		}
		const int Count = (int)s_View.m_vRows.size();
		const int Rows = ENTRY_ROWS;
		CUIRect Entries;
		const bool ShowList = Flow.Control("entries-list", ListHeight(Count, Rows), Entries, Gap);
		if(Flow.Control("entries-search", Metrics.m_InputHeight, Row, Gap))
		{
			CUIRect Sort;
			Row.VSplitRight(std::min(Metrics.m_ButtonHeight, Row.w), &Row, &Sort);
			Row.VSplitRight(std::min(Gap, Row.w), &Row, nullptr);
			Input(s_EntriesFilterInput, Row, Localize("Search entries or reasons"), true);
			static CButtonContainer s_Sort;
			const auto Swap = ui_widget::ResolveIconSwapBinding(InputCtx, EExIconSwapPair::CHEVRON,
				EExIcon::CHEVRON_DOWN, FONT_ICON_CHEVRON_DOWN, EExIcon::CHEVRON_UP, FONT_ICON_CHEVRON_UP,
				s_Reversed ? 1.0f : 0.0f, str_quickhash("warlist-sort"), &s_Sort);
			const ui_widget::SIconButtonIconDraw Draw{&ui_widget::DrawIconSwapBinding, &Swap};
			if(Ui()->DoButton_ExIcon(&s_Sort, EExIcon::COUNT, nullptr, 0, &Sort, IGraphics::CORNER_ALL, IGraphics::CORNER_ALL, true, std::nullopt, false, &Draw) && CanInput)
				s_Reversed = !s_Reversed;
			Tooltip(&s_Sort, Sort, Localize("Reverse order"));
		}
		if(!ShowList)
			return;
		Row = Entries;
		if(Count == 0)
		{
			Row.Draw(ColorRGBA(0.0f, 0.0f, 0.0f, 0.12f), IGraphics::CORNER_ALL, ui_token::radius::BASE);
			EmptyList(Row, Total == 0 ? Localize("No entries yet") : Localize("No entries match"));
			return;
		}

		static SListBoxes s_Lists;
		const int ModelSelection = s_Form.Selected(WarList);
		const int Index = CanInput && s_ScrollToEntry >= 0 ? s_ScrollToEntry : ModelSelection;
		const auto It = std::find(s_View.m_vRows.begin(), s_View.m_vRows.end(), Index);
		const int Selected = It == s_View.m_vRows.end() ? -1 : static_cast<int>(It - s_View.m_vRows.begin());
		auto &List = s_Lists.Start(ReadOnly, Row, Metrics, RowHeight, Count, Rows, Selected);
		if(CanInput && s_ScrollToEntry >= 0)
		{
			if(Selected >= 0)
				List.ScrollToSelected();
			s_ScrollToEntry = -1;
		}
		static std::deque<SListItem> s_Items;
		const auto Range = VisibleRows(List, RowHeight, Count);
		bool DeleteClicked = false;
		for(int i = Range.m_FirstItem; i < Range.m_EndItem; ++i)
		{
			const int EntryIndex = s_View.m_vRows[i];
			const auto &Entry = WarList.m_vWarEntries[EntryIndex];
			EnsureItems(s_Items, EntryIndex + 1);
			auto &Controls = s_Items[EntryIndex];
			const auto Item = List.DoNextItem(&Controls.m_Id);
			if(!Item.m_Visible)
				continue;
			const auto Blur = Item.SuppressGaussianBlur();
			const auto Identity = EntryIdentity(Entry);
			CUIRect Detail, Delete, Group, Avatar;
			Item.m_ContentRect.VSplitRight(std::min(Metrics.m_ButtonHeight, Item.m_ContentRect.w), &Detail, &Delete);
			Detail.VSplitRight(std::min(Metrics.m_LabelWidth, Detail.w * 0.32f), &Detail, &Group);
			Detail.VSplitRight(std::min(Gap, Detail.w), &Detail, nullptr);
			Detail.VSplitLeft(std::min(RowHeight, Detail.w), &Avatar, &Detail);
			if(Flow.Drawing())
				RenderFontIcon_ExIcon(Avatar, Identity.m_Match == EMatch::CLAN ? EExIcon::USERS : EExIcon::USER,
					Identity.m_Match == EMatch::CLAN ? FONT_ICON_USERS : nullptr, Metrics.m_BodySize, TEXTALIGN_MC);
			char aIdentity[96];
			if(Identity.m_Match == EMatch::CLAN)
				str_format(aIdentity, sizeof(aIdentity), Localize("[Clan] %s"), Identity.m_pText);
			else
				str_copy(aIdentity, Identity.m_pText);

			if(Entry.m_aReason[0] != '\0')
			{
				CUIRect Reason;
				const float NameWidth = TextRender()->TextWidth(Metrics.m_BodySize, aIdentity);
				Detail.VSplitLeft(std::min(NameWidth + Gap, Detail.w * ui_token::tclient::warlist::REASON_WIDTH_RATIO), &Detail, &Reason);
				Label(Reason, Entry.m_aReason, Metrics.m_SmallSize, ui_token::color::TEXT_SECONDARY);
				Tooltip(&Controls.m_Id, Item.m_Rect, Entry.m_aReason);
			}
			Body(Detail, aIdentity);
			GroupLabel(Group, *Entry.m_pWarType, TEXTALIGN_MC);
			if(Icon(Controls.m_Action, EExIcon::TRASH, FONT_ICON_TRASH, Delete, Localize("Delete entry")))
			{
				DeleteClicked = true;
				s_Removal.Open(*Ui(), WarList, EntryIndex, false, Identity.m_pText);
			}
		}
		List.SkipItems(Count - Range.m_EndItem);
		const int Chosen = List.DoEnd();
		if(CanInput && !DeleteClicked && (List.WasItemSelected() || Chosen != Selected) && Chosen >= 0 && Chosen < Count)
		{
			s_Form.ToggleSelection(WarList, s_View.m_vRows[Chosen]);
			if(s_Form.m_pGroup)
				SelectGroup(s_Form.m_pGroup);
			RefreshEditorInputs();
		}
	};

	const auto RenderEditor = [&](CUIRect &Column) {
		CSettingsContentLayoutFlow Flow(Column);
		const int Selected = s_Form.Selected(WarList);
		const bool Editing = Selected >= 0;
		CUIRect Row;
		if(Flow.Control("editor-title", Metrics.m_LineHeight, Row))
		{
			CUIRect Clear;
			Row.VSplitRight(std::min(Row.w, Row.h), &Row, &Clear);
			Heading(Row, Localize("Edit Entry"));
			static CButtonContainer s_Clear;
			if(Editing && Icon(s_Clear, EExIcon::CLOSE, nullptr, Clear, Localize("Exit editing")))
				ExitEditor();
		}
		if(Flow.Control("editor-identity", Metrics.m_InputHeight, Row, Gap))
		{
			CUIRect Name, Clan;
			Row.VSplitMid(&Name, &Clan, Gap);
			const bool ByName = s_Form.Match() == EMatch::PLAYER;
			Input(s_NameInput, Name, Localize("Name"), false, ByName);
			Input(s_ClanInput, Clan, Localize("Clan"), false, !ByName);
			if(CanInput)
			{
				str_copy(s_Form.m_aName, ByName ? s_NameInput.GetString() : "");
				str_copy(s_Form.m_aClan, ByName ? "" : s_ClanInput.GetString());
			}
		}
		if(Flow.Control("editor-match", Metrics.m_ButtonHeight, Row, Gap))
		{
			static CButtonContainer s_aMatch[2];
			const auto Match = MatchChoice(Row, s_aMatch, s_Form.Match(), Localize("Name"), Localize("Clan"));
			if(CanInput && Match != s_Form.Match())
			{
				s_Form.ChangeMatch(Match);
				RefreshEditorInputs();
			}
		}
		if(Flow.Control("editor-reason", Metrics.m_InputHeight, Row, Gap))
		{
			Input(s_ReasonInput, Row, Localize("Reason"));
			if(CanInput)
				str_copy(s_Form.m_aReason, s_ReasonInput.GetString());
		}
		if(Flow.Control("editor-actions", Metrics.m_ButtonHeight, Row, Gap))
		{
			CUIRect Override, Add;
			Row.VSplitMid(&Override, &Add, Gap);
			static CButtonContainer s_Save, s_Add;
			const bool Valid = s_Form.Identity().Valid();
			if(Button(s_Save, "warlist-save-entry", Localize("Override entry"), Override, Valid && s_Form.Selected(WarList) >= 0))
				s_Form.Submit(WarList);
			if(Button(s_Add, "warlist-add-entry", Localize("Add entry"), Add, Valid))
			{
				CEntryForm New;
				New.ChangeMatch(s_Form.Match());
				str_copy(New.m_aName, s_Form.m_aName);
				str_copy(New.m_aClan, s_Form.m_aClan);
				str_copy(New.m_aReason, s_Form.m_aReason);
				New.m_pGroup = s_Form.m_pGroup;
				if(New.Submit(WarList))
				{
					ExitEditor();
					s_Form.m_pGroup = New.m_pGroup;
					s_EntriesFilterInput.Clear();
					s_ScrollToEntry = (int)WarList.m_vWarEntries.size() - 1;
				}
			}
		}
		if(Flow.Control("editor-group", Metrics.m_LineHeight, Row, Gap))
		{
			const auto *pGroup = TargetGroup(WarList, s_Form.m_pGroup);
			if(pGroup)
			{
				GroupLabel(Row, *pGroup, TEXTALIGN_MC);
			}
		}
	};

	const auto RenderRules = [&](CUIRect &Column) {
		CSettingsContentLayoutFlow Flow(Column);
		CUIRect Row;
		if(Flow.Control("rules-title", Metrics.m_LineHeight, Row))
			Heading(Row, Localize("Settings"));
		const auto Toggle = [&](const char *pId, const char *pLabel, int &Value, bool Enabled) {
			if(!Flow.Control(pId, Metrics.m_LineHeight, Row, Gap))
				return;
			{
				const CUiScopedControlAlphaScale Alpha(Ui(), Enabled ? 1.0f : ui_token::color::TEXT_DISABLED.a);
				if(DoSettingsButton_CheckBox(SETTINGS_TCLIENT, TCLIENT_TAB_WARLIST, TCLIENT_TAB_WARLIST,
					   &Value, pId, pLabel, Value, &Row, SLabelProperties{}, CanInput && Enabled, Metrics.m_SmallSize) &&
					CanInput && Enabled)
					Value ^= 1;
			}
			if(!Enabled && g_Config.m_ExWarList == 0)
				Tooltip(&Value, Row, Localize("Enable the war list to change this setting"));
		};
		Toggle("tclient-warlist-allow-duplicates", Localize("Allow duplicates"), g_Config.m_ExWarListAllowDuplicates, true);
		Toggle("tclient-warlist-enable", Localize("Enable warlist"), g_Config.m_ExWarList, true);
		const bool Enabled = g_Config.m_ExWarList != 0;
		Toggle("tclient-warlist-colors-chat", Localize("Colors in chat"), g_Config.m_ExWarListChat, Enabled);
		Toggle("tclient-warlist-colors-scoreboard", Localize("Scoreboard colors"), g_Config.m_ExWarListScoreboard, Enabled);
		Toggle("tclient-warlist-colors-spectate", Localize("Spectator colors"), g_Config.m_ExWarListSpectate, Enabled);
		Toggle("tclient-warlist-colors-clan", Localize("Show enemy clans"), g_Config.m_ExWarListShowClan, Enabled);
		Toggle("tclient-warlist-reason", Localize("Show reasons"), g_Config.m_ExWarListReason, Enabled);
		Toggle("tclient-warlist-block-enemies", Localize("Block enemies"), g_Config.m_ExWarListBlockEnemies, Enabled);
		Toggle("tclient-warlist-block-enemy-chat", Localize("Block enemy chat"), g_Config.m_ExWarListBlockEnemyChat, Enabled);
	};

	const float Width = pScope && pScope->m_pLayout ? pScope->m_pLayout->Width() : Content.w;
	const float SectionGap = Metrics.m_SectionGap * 0.6f;
	const float TwoColumnMinWidth = 2.0f * Metrics.m_BodySize * 13.0f + SectionGap;
	const auto Columns = ResolveColumns(Width, TwoColumnMinWidth, SectionGap);
	const std::array<const char *, SECTION_COUNT> apRegionIds = {"warlist-entries", "warlist-editor", "warlist-rules", "warlist-groups", "warlist-players"};
	const std::array<std::function<void(CUIRect &)>, SECTION_COUNT> aRender = {RenderEntries, RenderEditor, RenderRules, RenderGroups, RenderPlayers};
	std::array<float, SECTION_COUNT> aHeights{};
	for(int i = 0; i < SECTION_COUNT; ++i)
		aHeights[i] = TClientDeclaredRegion(apRegionIds[i], Columns.m_Width, aRender[i], nullptr);

	CSettingsContentLayoutFlow Flow(Content);
	std::array<CUIRect, SECTION_COUNT> aSections;
	const float Height = Columns.Place(Content, aHeights, aSections);
	CUIRect Block;
	if(Flow.Control("tclient-warlist-columns", Height, Block))
	{
		Columns.Place(Block, aHeights, aSections);
		for(int i = 0; i < SECTION_COUNT; ++i)
			TClientDeclaredRegion(apRegionIds[i], Columns.m_Width, aRender[i], &aSections[i]);
	}
	return {Height, CardRevision};
}
