#pragma once

#include "map_difficulty_catalog.h"
#include <algorithm>
#include <string_view>

struct CEgoMap
{
	CExMapDifficultyCatalog::SEntry m_Info;
	const char *m_pAuthor;
	int m_Finishes;
	int m_AverageMs;
	int m_Id;
};

inline const CEgoMap *FindEgoMap(std::string_view Name)
{
	static const CEgoMap s_aMaps[] = {
#include "ego_maps.inc"
	};
	const auto *p = std::lower_bound(std::begin(s_aMaps), std::end(s_aMaps), Name,
		[](const CEgoMap &Map, std::string_view Key) { return Map.m_Info.m_MapName < Key; });
	return p != std::end(s_aMaps) && p->m_Info.m_MapName == Name ? p : nullptr;
}
