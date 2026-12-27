#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_AXIOM_SCORES_DATA_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_AXIOM_SCORES_DATA_H

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// 计分板、选图菜单与服务器浏览器共用开放平台的请求额度。
class CExAxiomRequestBudget
{
	std::deque<int64_t> m_RecentStarts;
	int64_t m_RetryAfter = 0;

public:
	bool TryStart(int64_t Now, bool Authenticated);
	void RateLimited(int64_t Now);
};

enum class EExAxiomMode
{
	NONE,
	GORES,
	AXRACE,
};

// 判断当前服务器属于 Axiom 的哪个积分模式所需的最小环境信息。
struct SExAxiomServerContext
{
	const char *m_pCommunityType;
	const char *m_pServerName;
};

// 依据服务器社区分类/名称推断 Axiom 积分模式(无法判定返回 NONE)。
EExAxiomMode ExResolveAxiomModeFromServerContext(const SExAxiomServerContext &Context);

enum class EExAxiomParseResult
{
	SUCCESS,
	NOT_FOUND,
	AMBIGUOUS,
	API_ERROR,
	INVALID_RESPONSE,
};

struct SExAxiomSearchMatch
{
	int64_t m_UserId = 0;
	std::string m_PlayerName;
	std::string m_DummyName;
};

// 好友面板的按名查询只取用户身份，不触发积分/DDStats 预取。
struct SExAxiomPlayerSearchMatch
{
	int64_t m_UserId = 0;
	std::string m_PlayerName;
	std::string m_DummyName;
};

struct SExAxiomDifficultyStats
{
	std::string m_Name;
	int64_t m_Points = 0;
	std::optional<int64_t> m_GlobalRank;
	std::optional<int64_t> m_TeamRank;
	int64_t m_CompletedMaps = 0;
	int64_t m_RemainingMaps = 0;
	std::optional<int64_t> m_TotalPoints;
	std::optional<int64_t> m_TotalMaps;
};

struct SExAxiomModeScore
{
	std::string m_PlayerName;
	int64_t m_Points = 0;
	std::optional<int64_t> m_GlobalRank;
	std::optional<int64_t> m_TeamRank;
	int64_t m_TotalPlayTime = 0;
	int64_t m_TotalMapsCompleted = 0;
	int64_t m_PerformancePoints = 0;
	int64_t m_Mileage = 0;
	std::vector<SExAxiomDifficultyStats> m_vDifficulties;
};

struct SExDdStatsGameType
{
	std::string m_Name;
	int64_t m_PlayTimeSeconds = 0;
};

// 在线与持久化共用类型预算；重复记录另设扫描上限，避免按原始数量扩容。
constexpr unsigned EX_DDSTATS_MAX_GAME_TYPES = 1024;
constexpr unsigned EX_DDSTATS_MAX_GAME_TYPE_RECORDS = 4096;

struct SExAxiomPopupSize
{
	float m_Width = 0.0f;
	float m_Height = 0.0f;
};

const char *ExAxiomModeName(EExAxiomMode Mode);
// 把解析结果翻成可显示的简短原因；SUCCESS 返回空串。
const char *ExAxiomParseResultLabel(EExAxiomParseResult Result);
std::string ExBuildAxiomMapInfoUrl(const char *pMapName, EExAxiomMode Mode);
std::string ExBuildAxiomPointsUrl(const char *pPlayerName, EExAxiomMode Mode);
EExAxiomParseResult ExParseAxiomPointsResponse(const char *pData, size_t DataSize, const char *pPlayerName, EExAxiomMode Mode, int64_t &OutPoints);
std::string ExBuildAxiomSearchUrl(const char *pPlayerName);
std::string ExBuildAxiomPlayerSearchUrl(const char *pQuery);
std::string ExBuildAxiomClanRankingUrl();
std::string ExBuildAxiomInfoUrl(int64_t UserId, EExAxiomMode Mode);
std::string ExBuildDdStatsPlayerUrl(const char *pPlayerName);
// 失败保留调用方输出；分配异常按 INVALID_RESPONSE 交给既有失败回退。
EExAxiomParseResult ExParseAxiomSearchResponse(const char *pData, size_t DataSize, const char *pPlayerName, SExAxiomSearchMatch &OutMatch) noexcept;
EExAxiomParseResult ExParseAxiomPlayerSearchResponse(const char *pData, size_t DataSize, std::vector<SExAxiomPlayerSearchMatch> &OutMatches) noexcept;
EExAxiomParseResult ExParseAxiomClanRankingResponse(const char *pData, size_t DataSize, const char *pClanName, int64_t &OutMemberCount) noexcept;
EExAxiomParseResult ExParseAxiomInfoResponse(const char *pData, size_t DataSize, SExAxiomModeScore &OutScore) noexcept;
EExAxiomParseResult ExParseDdStatsPlayerResponse(const char *pData, size_t DataSize, const char *pPlayerName, std::vector<SExDdStatsGameType> &OutGameTypes) noexcept;
bool ExAxiomResponseIsCurrent(uint64_t CurrentGeneration, uint64_t ResponseGeneration, std::string_view CurrentPlayerName, std::string_view ResponsePlayerName);
SExAxiomPopupSize ExAxiomPopupSize(float ScreenWidth, float ScreenHeight);

#endif
