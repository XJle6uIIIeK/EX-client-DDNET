#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_FRIEND_LAST_SEEN_DATA_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_FRIEND_LAST_SEEN_DATA_H

#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>

enum class EExFriendLastSeenStatus
{
	LOADING,
	READY,
	NO_DATA,
	ERROR,
};

struct SExFriendLastSeenEntry
{
	std::string m_Date;
	std::string m_SkinName;
	bool m_CustomSkinColors = false;
	int m_SkinColorBody = 0;
	int m_SkinColorFeet = 0;
	// 旧版缓存只有日期；读取后允许补查一次完整档案（含皮肤），避免默认头像
	// 一直保留到 24 小时缓存自然过期。
	bool m_ProfileFetched = false;
	EExFriendLastSeenStatus m_Status = EExFriendLastSeenStatus::LOADING;
	int64_t m_CheckedAt = 0;
	int64_t m_RetryAt = 0;
	int64_t m_VisibleAt = 0;
	bool m_Queued = false;
};

struct SExDdStatsPlayerProfile
{
	std::string m_Date;
	std::string m_SkinName;
	bool m_CustomSkinColors = false;
	int m_SkinColorBody = 0;
	int m_SkinColorFeet = 0;
};

struct SExFriendLastSeenRequest
{
	uint64_t m_Id;
	std::string m_Name;
};

// 空字符串表示没有历史记录，nullopt 表示响应无效；日期保持 DDStats 的 UTC 日精度。
std::optional<std::string> ExParseDdStatsLastSeen(std::string_view Body, const char *pPlayerName);
// 同时解析最近在线日期与最近使用皮肤；同名记录取 last_seen 最新，同日取 seconds_played 更大者。
std::optional<SExDdStatsPlayerProfile> ExParseDdStatsPlayerProfile(std::string_view Body, const char *pPlayerName);

class CExFriendLastSeenCache
{
	std::map<std::string, SExFriendLastSeenEntry, std::less<>> m_Entries;
	std::deque<std::string> m_Queue;
	std::optional<SExFriendLastSeenRequest> m_ActiveRequest;
	uint64_t m_RequestId = 0;
	int64_t m_NextRequestAt = 0;
	bool m_Dirty = false;

public:
	static constexpr int64_t CACHE_SECONDS = 24 * 60 * 60;
	static constexpr int64_t RETRY_SECONDS = 15 * 60;

	const SExFriendLastSeenEntry *Get(const char *pName, int64_t Now);
	const SExFriendLastSeenEntry *Find(const char *pName) const;
	std::optional<SExFriendLastSeenRequest> NextRequest(int64_t Now);
	const SExFriendLastSeenRequest *CurrentRequest() const noexcept { return m_ActiveRequest ? &*m_ActiveRequest : nullptr; }
	bool IsCurrent(uint64_t RequestId) const;
	void Complete(uint64_t RequestId, std::optional<std::string> Date, int64_t Now, int64_t RetryAfterSeconds = 0);
	void CompleteProfile(uint64_t RequestId, std::optional<SExDdStatsPlayerProfile> Profile, int64_t Now, int64_t RetryAfterSeconds = 0);
	void CancelRequests();
	void RetainNames(const std::unordered_set<std::string> &Names);
	std::string Serialize() const;
	bool TrySerialize(std::string &Body) const;
	bool Load(std::string_view Body, int64_t Now);
	bool Dirty() const { return m_Dirty; }
};

#endif
