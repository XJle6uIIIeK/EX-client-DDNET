#include "axiom_scores_data.h"

#include "ex_json_fields.h"

#include <base/math.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/http.h>
#include <engine/map.h>
#include <engine/shared/json.h>

#include <algorithm>
#include <limits>
#include <map>
#include <memory>

namespace
{
	constexpr float AXIOM_POPUP_HEIGHT = 390.0f;
	constexpr float AXIOM_POPUP_WIDTH = 360.0f;
	constexpr float AXIOM_POPUP_SCREEN_MARGIN = 5.0f;
	constexpr size_t MAX_AXIOM_JSON_BYTES = 8 * 1024 * 1024;
	constexpr unsigned long MAX_AXIOM_JSON_MEMORY = 32 * 1024 * 1024;
	constexpr unsigned MAX_AXIOM_SEARCH_RESULTS = 64;
	constexpr unsigned MAX_AXIOM_CLAN_RESULTS = 4096;
	constexpr unsigned MAX_AXIOM_DIFFICULTIES = 128;
	constexpr size_t MAX_AXIOM_PLAYER_NAME_BYTES = 256;
	constexpr size_t MAX_AXIOM_DIFFICULTY_NAME_BYTES = 192;
	constexpr size_t MAX_DDSTATS_GAMETYPE_NAME_BYTES = 256;

	// DDNet 社区信息里 Axiom 的服务器分类名，正好对应两个积分模式。
	constexpr const char *AXIOM_COMMUNITY_TYPE_GORES = "Gores";
	constexpr const char *AXIOM_COMMUNITY_TYPE_OTHER = "Other";
	// 分类缺失时的兜底：AXRace 服务器的名字里带 AXRace，Gores 服务器不带。
	constexpr const char *AXIOM_SERVER_NAME_MARKER = "AXRace";

	json_value *ParseResponse(const char *pData, size_t DataSize)
	{
		json_settings Settings{};
		Settings.max_memory = MAX_AXIOM_JSON_MEMORY;
		return JsonParseEx(&Settings, pData, DataSize, nullptr);
	}

	const json_value *JsonField(const json_value *pObject, const char *pName)
	{
		if(!pObject || pObject->type != json_object)
			return &json_value_none;
		const size_t NameLength = str_length(pName);
		for(unsigned Index = 0; Index < pObject->u.object.length; ++Index)
		{
			const auto &Entry = pObject->u.object.values[Index];
			if(Entry.name_length == NameLength && str_comp(Entry.name, pName) == 0)
				return Entry.value;
		}
		return &json_value_none;
	}

	bool ReadNonNegativeInteger(const json_value *pObject, const char *pName, int64_t &Out)
	{
		const json_value *pValue = JsonField(pObject, pName);
		if(pValue->type != json_integer || pValue->u.integer < 0)
			return false;
		Out = pValue->u.integer;
		return true;
	}

	bool ReadOptionalNonNegativeInteger(const json_value *pObject, const char *pName, std::optional<int64_t> &Out)
	{
		const json_value *pValue = JsonField(pObject, pName);
		// Axiom 对没有数据的难度会返回 null，缺失与 null 都表示「没有该统计」。
		if(pValue == &json_value_none || pValue->type == json_null)
		{
			Out.reset();
			return true;
		}
		if(pValue->type != json_integer || pValue->u.integer < 0)
			return false;
		Out = pValue->u.integer;
		return true;
	}

	bool ReadOptionalRank(const json_value *pObject, const char *pName, std::optional<int64_t> &Out)
	{
		const json_value *pValue = JsonField(pObject, pName);
		if(pValue == &json_value_none || pValue->type == json_null)
		{
			Out.reset();
			return true;
		}
		if(pValue->type != json_integer || pValue->u.integer <= 0)
			return false;
		Out = pValue->u.integer;
		return true;
	}

	bool ReadString(const json_value *pObject, const char *pName, std::string &Out, size_t MaxBytes, bool AllowEmpty = false)
	{
		const json_value *pValue = JsonField(pObject, pName);
		if(pValue->type != json_string)
			return false;
		const char *pText = json_string_get(pValue);
		if(!pText || (!AllowEmpty && pValue->u.string.length == 0) || pValue->u.string.length > MaxBytes || (size_t)str_length(pText) != pValue->u.string.length || !str_utf8_check(pText))
			return false;
		Out = pText;
		return true;
	}

	bool ReadOptionalString(const json_value *pObject, const char *pName, std::string &Out)
	{
		const json_value *pValue = JsonField(pObject, pName);
		if(pValue == &json_value_none || pValue->type == json_null)
		{
			Out.clear();
			return true;
		}
		return ReadString(pObject, pName, Out, MAX_AXIOM_PLAYER_NAME_BYTES, true);
	}

	EExAxiomParseResult ParseSearchRoot(const json_value *pRoot, const char *pPlayerName, SExAxiomSearchMatch &OutMatch)
	{
		if(!pRoot || pRoot->type != json_object || !pPlayerName || pPlayerName[0] == '\0' || !str_utf8_check(pPlayerName))
			return EExAxiomParseResult::INVALID_RESPONSE;

		const json_value *pCode = JsonField(pRoot, "code");
		if(pCode->type != json_integer)
			return EExAxiomParseResult::INVALID_RESPONSE;
		if(pCode->u.integer != 200)
			return EExAxiomParseResult::API_ERROR;

		const json_value *pData = JsonField(pRoot, "data");
		const json_value *pResults = JsonField(pData, "results");
		if(pData->type != json_object || pResults->type != json_array || pResults->u.array.length > MAX_AXIOM_SEARCH_RESULTS)
			return EExAxiomParseResult::INVALID_RESPONSE;

		bool Found = false;
		SExAxiomSearchMatch Match;
		for(unsigned i = 0; i < pResults->u.array.length; ++i)
		{
			const json_value *pEntry = pResults->u.array.values[i];
			if(!pEntry || pEntry->type != json_object)
				continue;

			std::string PlayerName;
			std::string DummyName;
			if(!ReadString(pEntry, "player_name", PlayerName, MAX_AXIOM_PLAYER_NAME_BYTES) || !ReadOptionalString(pEntry, "dummy_name", DummyName))
				continue;
			if(PlayerName != pPlayerName && DummyName != pPlayerName)
				continue;

			const json_value *pUserId = JsonField(pEntry, "user_id");
			if(pUserId->type != json_integer || pUserId->u.integer <= 0)
				return EExAxiomParseResult::INVALID_RESPONSE;

			if(Found && Match.m_UserId != pUserId->u.integer)
				return EExAxiomParseResult::AMBIGUOUS;

			Found = true;
			Match.m_UserId = pUserId->u.integer;
			Match.m_PlayerName = std::move(PlayerName);
			Match.m_DummyName = std::move(DummyName);
		}

		if(!Found)
			return EExAxiomParseResult::NOT_FOUND;

		OutMatch = std::move(Match);
		return EExAxiomParseResult::SUCCESS;
	}

	EExAxiomParseResult ParsePlayerSearchRoot(const json_value *pRoot, std::vector<SExAxiomPlayerSearchMatch> &OutMatches)
	{
		if(!pRoot || pRoot->type != json_object)
			return EExAxiomParseResult::INVALID_RESPONSE;

		const json_value *pCode = JsonField(pRoot, "code");
		if(pCode->type != json_integer)
			return EExAxiomParseResult::INVALID_RESPONSE;
		if(pCode->u.integer != 200)
			return EExAxiomParseResult::API_ERROR;

		const json_value *pData = JsonField(pRoot, "data");
		const json_value *pItems = JsonField(pData, "items");
		if(pData->type != json_object || pItems->type != json_array || pItems->u.array.length > MAX_AXIOM_SEARCH_RESULTS)
			return EExAxiomParseResult::INVALID_RESPONSE;

		std::vector<SExAxiomPlayerSearchMatch> vMatches;
		vMatches.reserve(pItems->u.array.length);
		for(unsigned Index = 0; Index < pItems->u.array.length; ++Index)
		{
			const json_value *pItem = pItems->u.array.values[Index];
			if(!pItem || pItem->type != json_object)
				return EExAxiomParseResult::INVALID_RESPONSE;

			const json_value *pUser = JsonField(pItem, "user");
			const json_value *pUserId = JsonField(pUser, "user_id");
			if(pUser->type != json_object || pUserId->type != json_integer || pUserId->u.integer <= 0)
				return EExAxiomParseResult::INVALID_RESPONSE;

			SExAxiomPlayerSearchMatch Match;
			Match.m_UserId = pUserId->u.integer;
			if(!ReadOptionalString(JsonField(pUser, "player"), "name", Match.m_PlayerName) ||
				!ReadOptionalString(JsonField(pUser, "dummy"), "name", Match.m_DummyName))
			{
				return EExAxiomParseResult::INVALID_RESPONSE;
			}
			if(Match.m_PlayerName.empty() && Match.m_DummyName.empty())
				continue;

			const bool Duplicate = std::any_of(vMatches.begin(), vMatches.end(), [&](const SExAxiomPlayerSearchMatch &Existing) {
				return Existing.m_UserId == Match.m_UserId;
			});
			if(!Duplicate)
				vMatches.push_back(std::move(Match));
		}

		if(vMatches.empty())
			return EExAxiomParseResult::NOT_FOUND;
		OutMatches.swap(vMatches);
		return EExAxiomParseResult::SUCCESS;
	}

	EExAxiomParseResult ParseClanRankingRoot(const json_value *pRoot, const char *pClanName, int64_t &OutMemberCount)
	{
		if(!pRoot || pRoot->type != json_object || !pClanName || pClanName[0] == '\0' || !str_utf8_check(pClanName))
			return EExAxiomParseResult::INVALID_RESPONSE;

		const json_value *pCode = JsonField(pRoot, "code");
		if(pCode->type != json_integer)
			return EExAxiomParseResult::INVALID_RESPONSE;
		if(pCode->u.integer != 200)
			return EExAxiomParseResult::API_ERROR;

		const json_value *pData = JsonField(pRoot, "data");
		const json_value *pItems = JsonField(pData, "items");
		if(pData->type != json_object || pItems->type != json_array || pItems->u.array.length > MAX_AXIOM_CLAN_RESULTS)
			return EExAxiomParseResult::INVALID_RESPONSE;

		for(unsigned Index = 0; Index < pItems->u.array.length; ++Index)
		{
			const json_value *pItem = pItems->u.array.values[Index];
			std::string Name;
			std::optional<int64_t> MemberCount;
			if(!pItem || pItem->type != json_object ||
				!ReadString(pItem, "name", Name, MAX_AXIOM_PLAYER_NAME_BYTES) ||
				!ReadOptionalNonNegativeInteger(pItem, "member_count", MemberCount))
			{
				return EExAxiomParseResult::INVALID_RESPONSE;
			}
			if(str_comp_nocase(Name.c_str(), pClanName) != 0)
				continue;
			if(!MemberCount)
				return EExAxiomParseResult::INVALID_RESPONSE;
			OutMemberCount = *MemberCount;
			return EExAxiomParseResult::SUCCESS;
		}
		return EExAxiomParseResult::NOT_FOUND;
	}

	EExAxiomParseResult ParseInfoRoot(const json_value *pRoot, SExAxiomModeScore &OutScore)
	{
		if(!pRoot || pRoot->type != json_object)
			return EExAxiomParseResult::INVALID_RESPONSE;

		const json_value *pCode = JsonField(pRoot, "code");
		if(pCode->type != json_integer)
			return EExAxiomParseResult::INVALID_RESPONSE;
		if(pCode->u.integer != 200)
			return EExAxiomParseResult::API_ERROR;

		const json_value *pData = JsonField(pRoot, "data");
		const json_value *pPlayer = JsonField(pData, "player");
		const json_value *pDifficultyData = JsonField(pData, "difficultyData");
		if(pData->type != json_object || pPlayer->type != json_object || pDifficultyData->type != json_object || pDifficultyData->u.object.length > MAX_AXIOM_DIFFICULTIES)
			return EExAxiomParseResult::INVALID_RESPONSE;

		SExAxiomModeScore Score;
		if(!ReadString(pPlayer, "player_name", Score.m_PlayerName, MAX_AXIOM_PLAYER_NAME_BYTES) ||
			!ReadNonNegativeInteger(pPlayer, "points", Score.m_Points) ||
			!ReadOptionalRank(pPlayer, "global_rank", Score.m_GlobalRank) ||
			!ReadOptionalRank(pPlayer, "team_rank", Score.m_TeamRank) ||
			!ReadNonNegativeInteger(pPlayer, "total_play_time", Score.m_TotalPlayTime) ||
			!ReadNonNegativeInteger(pPlayer, "total_maps_completed", Score.m_TotalMapsCompleted) ||
			!ReadNonNegativeInteger(pPlayer, "performance_points", Score.m_PerformancePoints) ||
			!ReadNonNegativeInteger(pPlayer, "mileage", Score.m_Mileage))
		{
			return EExAxiomParseResult::INVALID_RESPONSE;
		}

		Score.m_vDifficulties.reserve(pDifficultyData->u.object.length);
		for(unsigned i = 0; i < pDifficultyData->u.object.length; ++i)
		{
			const auto &Entry = pDifficultyData->u.object.values[i];
			const char *pName = Entry.name;
			const json_value *pDifficulty = Entry.value;
			if(!pName || Entry.name_length == 0 || Entry.name_length > MAX_AXIOM_DIFFICULTY_NAME_BYTES || (size_t)str_length(pName) != Entry.name_length || !str_utf8_check(pName) || !pDifficulty || pDifficulty->type != json_object)
				return EExAxiomParseResult::INVALID_RESPONSE;

			const json_value *pStats = JsonField(pDifficulty, "stats");
			SExAxiomDifficultyStats Difficulty;
			Difficulty.m_Name = pName;
			if(pStats->type != json_object ||
				!ReadNonNegativeInteger(pStats, "points", Difficulty.m_Points) ||
				!ReadOptionalRank(pStats, "global_rank", Difficulty.m_GlobalRank) ||
				!ReadOptionalRank(pStats, "team_rank", Difficulty.m_TeamRank) ||
				!ReadNonNegativeInteger(pStats, "completed_maps", Difficulty.m_CompletedMaps) ||
				!ReadNonNegativeInteger(pStats, "remaining_maps", Difficulty.m_RemainingMaps) ||
				!ReadOptionalNonNegativeInteger(pStats, "total_points", Difficulty.m_TotalPoints) ||
				!ReadOptionalNonNegativeInteger(pStats, "total_maps", Difficulty.m_TotalMaps))
			{
				return EExAxiomParseResult::INVALID_RESPONSE;
			}
			Score.m_vDifficulties.push_back(std::move(Difficulty));
		}

		OutScore = std::move(Score);
		return EExAxiomParseResult::SUCCESS;
	}

	EExAxiomParseResult ParseDdStatsRoot(const json_value *pRoot, const char *pPlayerName, std::vector<SExDdStatsGameType> &OutGameTypes)
	{
		if(!pRoot || pRoot->type != json_object || !pPlayerName || pPlayerName[0] == '\0' || !str_utf8_check(pPlayerName))
			return EExAxiomParseResult::INVALID_RESPONSE;

		const json_value *pProfile = JsonField(pRoot, "profile");
		std::string ProfileName;
		if(!ReadString(pProfile, "name", ProfileName, MAX_AXIOM_PLAYER_NAME_BYTES) || str_comp_nocase(ProfileName.c_str(), pPlayerName) != 0)
			return EExAxiomParseResult::INVALID_RESPONSE;

		const json_value *pGameTypes = JsonField(pRoot, "most_played_gametypes");
		if(pGameTypes->type != json_array || pGameTypes->u.array.length > EX_DDSTATS_MAX_GAME_TYPE_RECORDS)
			return EExAxiomParseResult::INVALID_RESPONSE;

		OutGameTypes.clear();
		OutGameTypes.reserve(std::min(pGameTypes->u.array.length, EX_DDSTATS_MAX_GAME_TYPES));
		const auto Less = [](std::string_view Left, std::string_view Right) {
			return str_comp_nocase(Left.data(), Right.data()) < 0;
		};
		// 完整预留保证名字地址稳定；索引只在候选构建期间借用它们。
		std::map<std::string_view, size_t, decltype(Less)> Indices(Less);
		for(unsigned Index = 0; Index < pGameTypes->u.array.length; ++Index)
		{
			const json_value *pGameType = pGameTypes->u.array.values[Index];
			std::string Name;
			int64_t Seconds = 0;
			if(!ReadString(pGameType, "key", Name, MAX_DDSTATS_GAMETYPE_NAME_BYTES) || !ReadNonNegativeInteger(pGameType, "seconds_played", Seconds))
				return EExAxiomParseResult::INVALID_RESPONSE;
			SExDdStatsGameType GameType;
			GameType.m_Name = std::move(Name);
			GameType.m_PlayTimeSeconds = Seconds;
			const auto Existing = Indices.find(GameType.m_Name);
			if(Existing == Indices.end())
			{
				if(OutGameTypes.size() >= EX_DDSTATS_MAX_GAME_TYPES)
					return EExAxiomParseResult::INVALID_RESPONSE;
				OutGameTypes.push_back(std::move(GameType));
				Indices.emplace(OutGameTypes.back().m_Name, OutGameTypes.size() - 1);
			}
			else
				OutGameTypes[Existing->second].m_PlayTimeSeconds = Seconds;
		}

		return EExAxiomParseResult::SUCCESS;
	}
}

bool CExAxiomRequestBudget::TryStart(int64_t Now, bool Authenticated)
{
	while(!m_RecentStarts.empty() && Now - m_RecentStarts.front() >= time_freq())
		m_RecentStarts.pop_front();
	if(Now < m_RetryAfter || m_RecentStarts.size() >= (Authenticated ? 10u : 3u))
		return false;
	m_RecentStarts.push_back(Now);
	return true;
}

void CExAxiomRequestBudget::RateLimited(int64_t Now)
{
	m_RetryAfter = Now + time_freq();
}

const char *ExAxiomModeName(EExAxiomMode Mode)
{
	switch(Mode)
	{
	case EExAxiomMode::NONE:
		return "";
	case EExAxiomMode::GORES:
		return "Gores";
	case EExAxiomMode::AXRACE:
		return "AXRace";
	}
	return "";
}

EExAxiomMode ExResolveAxiomModeFromServerContext(const SExAxiomServerContext &Context)
{
	const char *pCommunityType = Context.m_pCommunityType;
	if(pCommunityType != nullptr && pCommunityType[0] != '\0')
	{
		if(str_comp_nocase(pCommunityType, AXIOM_COMMUNITY_TYPE_GORES) == 0)
			return EExAxiomMode::GORES;
		if(str_comp_nocase(pCommunityType, AXIOM_COMMUNITY_TYPE_OTHER) == 0)
			return EExAxiomMode::AXRACE;
	}

	const char *pServerName = Context.m_pServerName;
	if(pServerName != nullptr && str_find_nocase(pServerName, AXIOM_SERVER_NAME_MARKER) != nullptr)
		return EExAxiomMode::AXRACE;

	return EExAxiomMode::GORES;
}

const char *ExAxiomParseResultLabel(EExAxiomParseResult Result)
{
	switch(Result)
	{
	case EExAxiomParseResult::SUCCESS:
		return "";
	case EExAxiomParseResult::NOT_FOUND:
		return "player not found";
	case EExAxiomParseResult::AMBIGUOUS:
		return "ambiguous player name";
	case EExAxiomParseResult::API_ERROR:
		return "api error";
	case EExAxiomParseResult::INVALID_RESPONSE:
		return "invalid response";
	}
	return "";
}

std::string ExBuildAxiomMapInfoUrl(const char *pMapName, EExAxiomMode Mode)
{
	return {};
}

std::string ExBuildAxiomPointsUrl(const char *pPlayerName, EExAxiomMode Mode)
{
	return {};
}

EExAxiomParseResult ExParseAxiomPointsResponse(const char *pData, size_t DataSize, const char *pPlayerName, EExAxiomMode Mode, int64_t &OutPoints)
try
{
	if(!pData || DataSize == 0 || DataSize > MAX_AXIOM_JSON_BYTES || !pPlayerName || pPlayerName[0] == '\0')
		return EExAxiomParseResult::INVALID_RESPONSE;
	const std::unique_ptr<json_value, decltype(&json_value_free)> pRoot(ParseResponse(pData, DataSize), json_value_free);
	const json_value *pCode = JsonField(pRoot.get(), "code");
	if(pCode->type != json_integer)
		return EExAxiomParseResult::INVALID_RESPONSE;
	if(pCode->u.integer == 404)
		return EExAxiomParseResult::NOT_FOUND;
	if(pCode->u.integer != 200)
		return EExAxiomParseResult::API_ERROR;
	const json_value *pPayload = JsonField(pRoot.get(), "data");
	const json_value *pUser = JsonField(pPayload, "user");
	const json_value *pMain = JsonField(JsonField(pUser, "player"), "name");
	const json_value *pDummy = JsonField(JsonField(pUser, "dummy"), "name");
	const bool NameMatches = ex_json::TextEquals(pMain, pPlayerName) || ex_json::TextEquals(pDummy, pPlayerName);
	const json_value *pMode = JsonField(pPayload, "mode");
	if(!NameMatches || !ex_json::Text(pMode, false) || str_comp_nocase(json_string_get(pMode), ExAxiomModeName(Mode)) != 0 ||
		!ReadNonNegativeInteger(pPayload, "points", OutPoints))
		return EExAxiomParseResult::INVALID_RESPONSE;
	return EExAxiomParseResult::SUCCESS;
}
catch(...)
{
	return EExAxiomParseResult::INVALID_RESPONSE;
}

std::string ExBuildAxiomSearchUrl(const char *pPlayerName)
{
	return {};
}

std::string ExBuildAxiomPlayerSearchUrl(const char *pQuery)
{
	return {};
}

std::string ExBuildAxiomClanRankingUrl()
{
	return {};
}

std::string ExBuildAxiomInfoUrl(int64_t UserId, EExAxiomMode Mode)
{
	return {};
}

std::string ExBuildDdStatsPlayerUrl(const char *pPlayerName)
{
	char aEncodedName[1024];
	EscapeUrl(aEncodedName, sizeof(aEncodedName), pPlayerName ? pPlayerName : "");
	char aUrl[1400];
	str_format(aUrl, sizeof(aUrl), "https://ddstats.tw/player/json?player=%s", aEncodedName);
	return aUrl;
}

EExAxiomParseResult ExParseAxiomSearchResponse(const char *pData, size_t DataSize, const char *pPlayerName, SExAxiomSearchMatch &OutMatch) noexcept
try
{
	if(!pData || DataSize == 0 || DataSize > MAX_AXIOM_JSON_BYTES)
		return EExAxiomParseResult::INVALID_RESPONSE;
	const std::unique_ptr<json_value, decltype(&json_value_free)> pRoot(ParseResponse(pData, DataSize), json_value_free);
	if(!pRoot)
		return EExAxiomParseResult::INVALID_RESPONSE;
	return ParseSearchRoot(pRoot.get(), pPlayerName, OutMatch);
}
catch(...)
{
	return EExAxiomParseResult::INVALID_RESPONSE;
}

EExAxiomParseResult ExParseAxiomPlayerSearchResponse(const char *pData, size_t DataSize, std::vector<SExAxiomPlayerSearchMatch> &OutMatches) noexcept
try
{
	if(!pData || DataSize == 0 || DataSize > MAX_AXIOM_JSON_BYTES)
		return EExAxiomParseResult::INVALID_RESPONSE;
	const std::unique_ptr<json_value, decltype(&json_value_free)> pRoot(ParseResponse(pData, DataSize), json_value_free);
	if(!pRoot)
		return EExAxiomParseResult::INVALID_RESPONSE;
	return ParsePlayerSearchRoot(pRoot.get(), OutMatches);
}
catch(...)
{
	return EExAxiomParseResult::INVALID_RESPONSE;
}

EExAxiomParseResult ExParseAxiomClanRankingResponse(const char *pData, size_t DataSize, const char *pClanName, int64_t &OutMemberCount) noexcept
try
{
	if(!pData || DataSize == 0 || DataSize > MAX_AXIOM_JSON_BYTES)
		return EExAxiomParseResult::INVALID_RESPONSE;
	const std::unique_ptr<json_value, decltype(&json_value_free)> pRoot(ParseResponse(pData, DataSize), json_value_free);
	if(!pRoot)
		return EExAxiomParseResult::INVALID_RESPONSE;
	return ParseClanRankingRoot(pRoot.get(), pClanName, OutMemberCount);
}
catch(...)
{
	return EExAxiomParseResult::INVALID_RESPONSE;
}

EExAxiomParseResult ExParseAxiomInfoResponse(const char *pData, size_t DataSize, SExAxiomModeScore &OutScore) noexcept
try
{
	if(!pData || DataSize == 0 || DataSize > MAX_AXIOM_JSON_BYTES)
		return EExAxiomParseResult::INVALID_RESPONSE;
	const std::unique_ptr<json_value, decltype(&json_value_free)> pRoot(ParseResponse(pData, DataSize), json_value_free);
	if(!pRoot)
		return EExAxiomParseResult::INVALID_RESPONSE;
	return ParseInfoRoot(pRoot.get(), OutScore);
}
catch(...)
{
	return EExAxiomParseResult::INVALID_RESPONSE;
}

EExAxiomParseResult ExParseDdStatsPlayerResponse(const char *pData, size_t DataSize, const char *pPlayerName, std::vector<SExDdStatsGameType> &OutGameTypes) noexcept
try
{
	if(!pData || DataSize == 0 || DataSize > MAX_AXIOM_JSON_BYTES)
		return EExAxiomParseResult::INVALID_RESPONSE;
	const std::unique_ptr<json_value, decltype(&json_value_free)> pRoot(ParseResponse(pData, DataSize), json_value_free);
	if(!pRoot)
		return EExAxiomParseResult::INVALID_RESPONSE;
	// 先准备完整候选；后续条目非法或分配失败时不发布半份列表。
	std::vector<SExDdStatsGameType> vGameTypes;
	const EExAxiomParseResult Result = ParseDdStatsRoot(pRoot.get(), pPlayerName, vGameTypes);
	if(Result == EExAxiomParseResult::SUCCESS)
		OutGameTypes.swap(vGameTypes);
	return Result;
}
catch(...)
{
	return EExAxiomParseResult::INVALID_RESPONSE;
}

bool ExAxiomResponseIsCurrent(uint64_t CurrentGeneration, uint64_t ResponseGeneration, std::string_view CurrentPlayerName, std::string_view ResponsePlayerName)
{
	return CurrentGeneration == ResponseGeneration && CurrentPlayerName == ResponsePlayerName;
}

SExAxiomPopupSize ExAxiomPopupSize(float ScreenWidth, float ScreenHeight)
{
	const float MaxWidth = std::max(0.0f, ScreenWidth - AXIOM_POPUP_SCREEN_MARGIN * 2.0f);
	const float MaxHeight = std::max(0.0f, ScreenHeight - AXIOM_POPUP_SCREEN_MARGIN * 2.0f);
	return {std::min(AXIOM_POPUP_WIDTH, MaxWidth), std::min(AXIOM_POPUP_HEIGHT, MaxHeight)};
}
