// 请抬头享受阳光｜日子很好 我很我---------致咩子
#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_EXCLIENT_UTILS_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_EXCLIENT_UTILS_H

#include "ex_title_appearance.h"
#include "sponsor_chat_style.h"

#include <base/color.h>

#include <engine/shared/client_brand.h>
#include <engine/shared/ex_storage_layout.h>

#include <game/client/ExUi/UiTokens.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class IStorage;
typedef struct _json_value json_value;

inline constexpr const char *EXCLIENT_LIFECYCLE_MARKER_FILE = ex_storage::LIFECYCLE_MARKER_FILE;
inline constexpr unsigned EXCLIENT_LIFECYCLE_MARKER_MAX_BYTES = 383;
inline constexpr const char *EXCLIENT_NEWS_DRAFT_FILE = ex_storage::NEWS_DRAFT_FILE;
inline constexpr std::size_t EXCLIENT_NEWS_MAX_BYTES = 64 * 1024;

// 返回是否有待恢复标记。标记内容不可用时，两个时间都为 0。
bool ExReadLifecycleMarker(IStorage &Storage, int64_t &OutStartedAt, int64_t &OutLastSeenAt) noexcept;
// 调用方串行提交标记。提交失败时保留上次完整写入的文件。
bool ExWriteLifecycleMarker(IStorage &Storage, const char *pContent) noexcept;
bool ExLoadNewsDraft(IStorage &Storage, std::string &Output) noexcept;

// 地址标准化失败或分配失败返回空串。
std::string NormalizeExServerAddress(const char *pServerAddress);

struct SExTitlePresence
{
	int m_PlayerId = -1;
	std::string m_PlayerName;
	std::string m_Title;
	std::string m_Style;
	int64_t m_RemainingSeconds = 0;
	EExSponsorChatStyle m_ChatStyle = EExSponsorChatStyle::NONE;
	SExTitleAppearance m_Appearance;
};

struct SExTitlePresenceParseResult
{
	bool m_Parsed = false;
	int64_t m_ServerTime = 0;
	std::vector<SExTitlePresence> m_vPresences;
};

// 成功空快照与解析失败分开；失败不发布时间或部分记录。
bool ParseExTitlePresencesJson(const json_value *pRoot, const char *pServerAddress, SExTitlePresenceParseResult &OutResult);
bool IsValidExTitle(const char *pTitle);
// 缺字段兼容旧服务；不完整或非法的新外观整体回退，避免半份资料。
class CJsonWriter;
bool ParseExTitleAppearance(const json_value *pValue, SExTitleAppearance &Out, bool *pTextStyleSupported = nullptr, bool *pExtendedSupported = nullptr);
void WriteExTitleAppearance(CJsonWriter &Writer, const SExTitleAppearance &Appearance, bool TextStyleSupported, bool ExtendedSupported);

// 后端使用该标记表示包含多服分布的全局 USERS 快照。
inline constexpr const char *EXCLIENT_REALTIME_USERS_GLOBAL = "users";

// 全局快照可在菜单态使用，定向快照必须匹配当前服务器。
bool IsExClientUsersSnapshotForContext(const json_value *pRoot, const char *pCurrentServerAddress);

struct SExClientServerDistribution
{
	std::string m_ServerAddress;
	int m_UserCount = 0;
	int m_DummyCount = 0;
};

struct SExClientRecognitionMark
{
	std::string m_Name;
	bool m_FootParticlesEnabled = false;
	bool m_RemoteParticlesEnabled = false;
	bool m_VoiceSupported = false;
	EClientBrand m_ClientBrand = EClientBrand::EX;
	std::string m_Qid;
};

struct SExClientUsersParseResult
{
	bool m_Parsed = false;
	std::vector<SExClientServerDistribution> m_vServerDistribution;
	std::vector<SExClientRecognitionMark> m_vLocalServerMarks;
	int m_OnlineUserCount = 0;
	int m_OnlineDummyCount = 0;
};

bool ParseExClientUsersJson(const json_value *pRoot, const char *pServerAddress, SExClientUsersParseResult &OutResult);

// 展示沿用最近一次有效分布；租约到期只标记需要同步，不清空列表与计数。
struct SExClientDistributionSnapshot
{
	std::vector<SExClientServerDistribution> m_vServers;
	int m_OnlineUserCount = 0;
	int m_OnlineDummyCount = 0;
	int64_t m_ExpireTick = 0;

	bool Apply(SExClientUsersParseResult &Result, int64_t ExpireTick);
	bool IsStale(int64_t NowTick) const { return m_ExpireTick > 0 && NowTick >= m_ExpireTick; }
};

enum class EExDeveloperBadgeStyle
{
	BLACK,
	RAINBOW,
};

struct SExDeveloperPresence
{
	std::string m_DeveloperId;
	std::string m_ServerAddress;
	int m_PlayerId = -1;
	std::string m_PlayerName;
	bool m_Dummy = false;
	int64_t m_IssuedAt = 0;
	int64_t m_ExpiresAt = 0;
	int m_StyleBucket = 0;
};

struct SExDeveloperPresenceParseResult
{
	bool m_Parsed = false;
	int64_t m_ServerTime = 0;
	std::vector<SExDeveloperPresence> m_vPresences;
};

bool ParseExDeveloperPresencesJson(const json_value *pRoot, const char *pServerAddress, SExDeveloperPresenceParseResult &OutResult);
const SExDeveloperPresence *FindExDeveloperPresence(const std::vector<SExDeveloperPresence> &vPresences, const char *pServerAddress, int PlayerId, const char *pPlayerName, int64_t Now);
EExDeveloperBadgeStyle ExDeveloperBadgeStyleFromBucket(int StyleBucket);
bool ShouldShowExDeveloperBadge(bool Authenticated, bool ShowName, bool HideIdentity);
bool IsExDeveloperMarkCurrent(bool Active, const char *pMarkedName, const char *pCurrentName, int64_t ExpireTick, int64_t NowTick);

// [] 内头衔的本地配色方式。默认档保持既有表现：聊天沿用玩家名色，名牌沿用服务器下发的彩虹样式。
enum class EExTitleColorMode
{
	FOLLOW_SERVER = 0,
	SINGLE = 1,
	RAINBOW = 2,
};

struct SExTitleColorStyle
{
	EExTitleColorMode m_Mode = EExTitleColorMode::FOLLOW_SERVER;
	// 最终是否按彩虹渲染：彩虹档恒为 true；跟随服务器档取决于服务器样式。
	bool m_Rainbow = false;
	// 单色档的填充色，透明度已并入；跟随服务器档不使用该字段。
	ColorRGBA m_Color = ui_token::color::NEUTRAL_WHITE;
	// 本地配置的透明度，仅单色/彩虹档生效。
	float m_Alpha = 1.0f;

	bool operator==(const SExTitleColorStyle &Other) const
	{
		return m_Mode == Other.m_Mode && m_Rainbow == Other.m_Rainbow && m_Color == Other.m_Color && m_Alpha == Other.m_Alpha;
	}
	bool operator!=(const SExTitleColorStyle &Other) const { return !(*this == Other); }
};

SExTitleColorStyle ResolveExTitleColorStyle(int Mode, unsigned int PackedColor, int Opacity, bool ServerRainbow);
ColorRGBA ExTitleRainbowColor(int CharIndex, int CharCount, float Alpha);

// 与 ex_title_opacity 的配置默认值保持一致，供设置页重置按钮使用。
inline constexpr int EX_TITLE_OPACITY_DEFAULT = 100;

#endif
