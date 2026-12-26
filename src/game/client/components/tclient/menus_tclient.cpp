#include "menus_tclient_internal.h"
#include <game/client/components/ex_display.h>
#include <game/client/lineinput.h>
#include <algorithm>

#include <base/perf_timer.h>
#include <base/str.h>
#include <base/system.h>

#include <engine/graphics.h>
#include <engine/shared/config.h>

#include <game/client/QmUi/QmLocalizedLabels.h>
#include <game/client/QmUi/UiNavigation.h>
#include <game/client/components/menus.h>
#include <game/client/gameclient.h>
#include <game/localization.h>

using namespace qm_tclient_cards;
using namespace qm_tclient_menu;

void CMenus::RenderSettingsTClient(CUIRect MainView, bool PrewarmOnly)
{
	const bool ReadOnly = PrewarmOnly || Ui()->RenderOnly();
	if(!ReadOnly)
		EnsureSettingsBindCache();

	const SSettingsContentMetrics Metrics = ResolveSettingsContentMetrics(MainView.w);
	const CTClientCardMetricsScope PageMetrics(Metrics);
	CPerfTimer RenderTimer;
	if(!ReadOnly)
		AdvancePreviewTime(Client()->RenderFrameTime());

	CUIRect TabBar;
	const int ActiveTab = ResolveTClientSettingsTab(m_TClientSettingsTab);

	MainView = TClientSettingsContentView(MainView, &TabBar);
	const int Tab = ActiveTab;
	CUIRect ContentView = MainView;
	// 子 Tab 的入场由设置 Card Deck 统一处理，避免和页面级位移动效叠加。
	const bool TransitionActive = false;

	{
		CPerfTimer StageTimer;
		switch(Tab)
		{
		case TCLIENT_TAB_BINDWHEEL: RenderSettingsTClientBindWheel(ContentView, ReadOnly); break;
		case TCLIENT_TAB_STATUSBAR:
		{
			const float Unit = std::min(Metrics.m_LineHeight, ContentView.h / 12);
			CUIRect Editor, Items, Controls, Header;
			ContentView.HSplitBottom(Unit * 4.4f, &ContentView, &Editor);
			RenderSettingsCatalogPage(ContentView, "tclient-statusbar", ReadOnly);
			if(PrewarmOnly)
				break;
			Editor.Margin(4, &Editor);
			Editor.HSplitTop(Unit, &Header, &Editor);
			Editor.HSplitBottom(Unit, &Items, &Controls);
			Items.HMargin(3, &Items);
			Items.Draw(ColorRGBA(0, 0, 0, 0.35f), IGraphics::CORNER_ALL, 6);
			auto &Scheme = ExDisplay::Scheme;
			static CLineInputBuffered<ExDisplay::MaxItems + 1> s_Input;
			static std::string s_LastScheme;
			static int s_Selected = -1, s_Type = 0, s_Page = 0;
			static bool s_Drag = false;
			static CButtonContainer s_Apply, s_Add, s_Remove, s_Prev, s_Next;
			const int Count = (int)Scheme.size();
			const int PerPage = std::max(1, int((Items.w - Unit * 2) / (Unit * 2.8f)));
			const int LastPage = std::max(0, Count - 1) / PerPage;
			if(s_LastScheme != Scheme)
			{
				s_Input.Set(Scheme.c_str());
				if(Scheme.size() > s_LastScheme.size())
					s_Page = LastPage;
				s_LastScheme = Scheme;
			}
			if(s_Selected >= Count)
				s_Selected = -1;
			if(!Ui()->MouseButton(0))
				s_Drag = false;
			const char *apNames[std::size(ExDisplay::Names)];
			for(size_t i = 0; i < std::size(apNames); ++i)
				apNames[i] = Localize(ExDisplay::Names[i]);
			const auto Type = [](char Code) {
				const auto *p = std::strchr(ExDisplay::Fields, Code);
				return p ? int(p - ExDisplay::Fields) : int(std::size(ExDisplay::Names) - 1);
			};
			Ui()->DoLabel(&Header, Localize("Drag to reorder · Use _ or a space to separate items"), Metrics.m_SmallSize, TEXTALIGN_ML);
			if(LastPage)
			{
				CUIRect Prev, Next;
				Items.VSplitLeft(Unit, &Prev, &Items);
				Items.VSplitRight(Unit, &Items, &Next);
				if(DoButton_Menu(&s_Prev, "<", 0, &Prev) && !ReadOnly)
					--s_Page;
				if(DoButton_Menu(&s_Next, ">", 0, &Next) && !ReadOnly)
					++s_Page;
			}
			s_Page = std::clamp(s_Page, 0, LastPage);
			const int First = s_Page * PerPage;
			const int Shown = std::min(PerPage, Count - First);
			const float W = Items.w / std::max(1, Shown);
			for(int i = First; i < First + Shown; ++i)
			{
				CUIRect Slot;
				Items.VSplitLeft(W, &Slot, &Items);
				Slot.Margin(2, &Slot);
				const bool Hot = !ReadOnly && Ui()->MouseInside(&Slot);
				if(Hot && Ui()->MouseButtonClicked(0))
				{
					s_Selected = i;
					s_Type = Type(Scheme[i]);
					s_Drag = true;
				}
				if(Hot && s_Drag && s_Selected >= 0 && s_Selected != i)
				{
					std::swap(Scheme[i], Scheme[s_Selected]);
					s_Selected = i;
				}
				Slot.Draw(i == s_Selected ? ColorRGBA(0.41f, 0.32f, 0.79f, 0.9f) : ColorRGBA(1, 1, 1, Hot ? 0.22f : 0.1f), IGraphics::CORNER_ALL, 5);
				const char *pName = apNames[Type(Scheme[i])];
				const float Size = Metrics.m_BodySize;
				Ui()->DoLabel(&Slot, pName, Size * std::min(1.0f, (Slot.w - 4) / std::max(1.0f, TextRender()->TextWidth(Size, pName))), TEXTALIGN_MC);
			}
			CUIRect Edit, Apply, Types, Add, Remove;
			const float Width = Controls.w;
			Controls.VSplitLeft(Width * 0.33f, &Edit, &Controls);
			Controls.VSplitLeft(Width * 0.12f, &Apply, &Controls);
			Controls.VSplitLeft(Width * 0.21f, &Types, &Controls);
			Controls.VSplitMid(&Add, &Remove, 4);
			Apply.VMargin(3, &Apply);
			Types.VMargin(3, &Types);
			Ui()->DoEditBox(&s_Input, &Edit, Metrics.m_BodySize);
			static CUi::SDropDownState s_State;
			static CScrollRegion s_Scroll;
			s_State.m_SelectionPopupContext.m_pScrollRegion = &s_Scroll;
			const int NewType = Ui()->DoDropDown(&Types, s_Type, apNames, std::size(apNames), s_State);
			if(!ReadOnly && NewType >= 0 && NewType < (int)std::size(apNames) && NewType != s_Type)
			{
				s_Type = NewType;
				if(s_Selected >= 0)
					Scheme[s_Selected] = ExDisplay::Fields[s_Type] ? ExDisplay::Fields[s_Type] : '_';
			}
			if(DoButton_Menu(&s_Apply, Localize("Apply"), 0, &Apply) && !ReadOnly)
			{
				ExDisplay::ApplyScheme(s_Input.GetString());
				s_Input.Set(Scheme.c_str());
				s_Selected = -1;
				s_Page = 0;
			}
			if(DoButton_Menu(&s_Add, Localize("Add item"), 0, &Add) && !ReadOnly && Scheme.size() < ExDisplay::MaxItems)
			{
				s_Selected = (int)Scheme.size();
				Scheme += ExDisplay::Fields[s_Type] ? ExDisplay::Fields[s_Type] : '_';
			}
			if(DoButton_Menu(&s_Remove, Localize("Remove item"), s_Selected < 0 ? -1 : 0, &Remove) && !ReadOnly && s_Selected >= 0)
			{
				Scheme.erase(s_Selected, 1);
				s_Selected = -1;
			}
			break;
		}
		case TCLIENT_TAB_WARLIST: RenderSettingsTClientWarList(ContentView, ReadOnly); break;
		}
		char aExtra[96];
		str_format(aExtra, sizeof(aExtra), "tab=%d transition=%d", Tab, TransitionActive ? 1 : 0);
		LogTClientPerfStageEx("tclient_tab", nullptr, ETClientSettingsPerfStage::TAB_SHELL, StageTimer.ElapsedMs(), TransitionActive, aExtra);
		LogTClientPerfStage("tclient_tab_content", StageTimer.ElapsedMs(), TransitionActive, aExtra);
	}

	char aExtra[96];
	str_format(aExtra, sizeof(aExtra), "tab=%d transition=%d", Tab, TransitionActive ? 1 : 0);
	LogTClientPerfStage("tclient_page_total", RenderTimer.ElapsedMs(), false, aExtra);
	if(!ReadOnly)
	{
		m_SettingsRuntimeMetadata.m_LastTClientTab = Tab;
		m_SettingsRuntimeMetadata.m_Valid = true;
	}
}

void CMenus::RenderSettingsTClientBindWheel(CUIRect MainView, bool PrewarmOnly)
{
	RenderSettingsCatalogPage(MainView, "tclient-bind-wheel", PrewarmOnly);
}

void CMenus::RenderSettingsTClientWarList(CUIRect MainView, bool PrewarmOnly)
{
	RenderSettingsCatalogPage(MainView, "tclient-warlist", PrewarmOnly);
}

void CMenus::RenderSettingsTClientProfiles(CUIRect MainView, bool PrewarmOnly)
{
	RenderSettingsCatalogPage(MainView, "tclient-profiles", PrewarmOnly);
}
