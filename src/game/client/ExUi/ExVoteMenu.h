#ifndef GAME_CLIENT_EXUI_EXVOTEMENU_H
#define GAME_CLIENT_EXUI_EXVOTEMENU_H

class CGameClient;

#include "ExPlayersMenu.h"
#include "ExVoteMapPreview.h"

#include <generated/protocol.h>

#include <game/client/components/exclient/map_preview_panel.h>
#include <game/client/components/exclient/server_vote_list.h>
#include <game/client/components/exclient/vote_map_loader.h>
#include <game/client/components/exclient/vote_menu_mode.h>

#include <array>
#include <cstdint>
#include <limits>
#include <new>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

enum class EExVoteMenuPage
{
	OPTIONS,
	KICK,
	SPECTATE,
};

inline bool ExVotePlayerEligible(EExVoteMenuPage Page, int Id, int LocalId, bool Present, bool Spectator)
{
	if(!Present || Id < 0 || Id >= MAX_CLIENTS || Id == LocalId)
		return false;
	return Page == EExVoteMenuPage::KICK || (Page == EExVoteMenuPage::SPECTATE && !Spectator);
}

struct SExVoteMenuState
{
	CExVoteMapLoader m_Loader;
	ExVoteMaps::SAxiomMenu m_AxiomMenu;
	uint64_t m_AxiomRevision = std::numeric_limits<uint64_t>::max();
	std::vector<const char *> m_vpAxiomCategoryLabels;
	std::vector<ExVoteMaps::SMap> m_vMaps;
	std::vector<int> m_vVisible;
	ExVoteMaps::SFilter m_Filter;
	ExVoteMaps::ESort m_Sort = ExVoteMaps::ESort::NAME;
	std::string m_SelectedName;
	uint64_t m_OptionsRevision = std::numeric_limits<uint64_t>::max();
	uint64_t m_CatalogRevision = std::numeric_limits<uint64_t>::max();
	EExVoteMenuPage m_Page = EExVoteMenuPage::OPTIONS;
	CExVoteMenuMode m_Mode;
	CExServerVoteList m_ServerList;
	CLineInputBuffered<64> m_ServerSearch;
	std::array<ExPlayersUi::CSelection, 2> m_PlayerSelections;
	std::array<CLineInputBuffered<64>, 2> m_PlayerSearch;
	std::array<CLineInputBuffered<64>, 2> m_PlayerExclude;
	// 预览地图：按钮容器与面板上下文跨帧保留，三张子页共用同一个入口。
	CButtonContainer m_MapPreviewButton;
	CExMapPreviewPanel::SContext m_MapPreview;
	bool m_Dirty = true;
	int m_FinishedCount = -1;
	std::string m_RankPlayer;
	std::set<std::string> m_Favorites;
};

inline bool ExTryPrepareDdnetVoteMaps(const std::vector<ExVoteMaps::SMap> &vCatalog, const CVoteOptionClient *pFirst, std::vector<ExVoteMaps::SMap> &vCandidate)
{
	try
	{
		vCandidate = ExVoteMaps::MergeCatalog(vCatalog, pFirst);
		return true;
	}
	catch(const std::bad_alloc &)
	{
		return false;
	}
	catch(const std::length_error &)
	{
		return false;
	}
}

template<typename FMatches>
bool ExTryRebuildVoteMapRows(const std::vector<ExVoteMaps::SMap> &vMaps, const ExVoteMaps::SFilter &CurrentFilter, ExVoteMaps::ESort Sort,
	bool Axiom, int AvailableStarMask, std::vector<int> &vVisible, const FMatches &Matches)
{
	vVisible.clear();
	try
	{
		auto Filter = CurrentFilter;
		if(Axiom)
		{
			// Axiom 由服务器下发当前分类，本地保存的分类筛选留给 DDNet 使用。
			Filter.m_Category.clear();
			Filter.m_StarMask &= AvailableStarMask;
		}
		for(size_t Index = 0; Index < vMaps.size(); ++Index)
			if(Matches(vMaps[Index], Filter))
				vVisible.push_back((int)Index);
		ExVoteMaps::Sort(vVisible, vMaps, Sort);
		return true;
	}
	catch(const std::bad_alloc &)
	{
	}
	catch(const std::length_error &)
	{
	}
	// 不向绘制和投票入口暴露只筛完一部分的索引。
	vVisible.clear();
	return false;
}

#endif
