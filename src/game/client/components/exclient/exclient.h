// 请抬头享受阳光｜日子很好 我很我---------致咩子
#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_EXCLIENT_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_EXCLIENT_H

#include "ddnet_player_stats_state.h"
#include "map_tags.h"
#include "markdown_cache_writer.h"
#include "ex_developer_badge.h"
#include "ex_markdown_broadcast.h"
#include "ex_markdown_broadcast_payload.h"
#include "ex_realtime.h"
#include "ex_realtime_users.h"
#include "ex_sponsors.h"
#include "ex_title_badge.h"
#include "exclient_utils.h"
#include "sponsor_chat_style.h"

#include <base/hash.h>

#include <engine/http.h>
#include <engine/shared/protocol.h>
#include <engine/shared/websocket_client.h>

#include <game/client/component.h>

#include <deque>
#include <memory>
#include <mutex>

class IJob;
class CExStatisticsSaveJob;

struct SExClientLocalModeStats
{
	std::string m_GameMode;
	std::string m_CommunityId;
	bool m_IsAxiom = false;
	int m_Maps = 0;
	int64_t m_Score = 0;
	int64_t m_PlaytimeSeconds = 0;
};

struct SExClientDdnetPlayerStats
{
	std::string m_PlayerName;
	std::string m_FavoritePartner;
	int m_TotalFinishes = -1;
	int64_t m_Points = -1;
	int64_t m_PointsTotal = -1;
	// 官方 json2 的 activity[] 逐日 hours_played 求和，即生涯累计游玩小时数。
	// 空 activity 为 0；字段缺失或不可用时为 -1。
	int64_t m_PlaytimeHours = -1;
	// 官方 hours_played_past_365_days，最近一年游玩小时数，-1 表示缺失。
	int64_t m_PlaytimeHoursPastYear = -1;
};

class CExClient : public CComponent
{
	std::shared_ptr<IHttpRequest> m_pTitleOperation;
	int64_t m_TitleProfileRefreshStarted = -1;
	char m_aTitleToken[65] = "";
	char m_aTitleText[EX_TITLE_TEXT_SIZE] = "";
	char m_aTitleBoundName[64] = "";
	char m_aTitleProfileStyle[64] = "";
	EExSponsorChatStyle m_TitleProfileChatStyle = EExSponsorChatStyle::NONE;
	bool m_TitleChatStyleSupported = false;
	bool m_TitleAppearanceSupported = false;
	bool m_TitleExtendedAppearanceSupported = false;
	bool m_TitleTextStyleSupported = false;
	SExTitleAppearance m_TitleAppearance;
	SExTitleAppearance m_aPlayerTitleAppearances[MAX_CLIENTS];
	char m_aaPlayerTitles[MAX_CLIENTS][EX_TITLE_TEXT_SIZE] = {};
	char m_aaPlayerTitleStyles[MAX_CLIENTS][48] = {};
	EExSponsorChatStyle m_aPlayerChatStyles[MAX_CLIENTS] = {};
	char m_aaTitleNames[MAX_CLIENTS][MAX_NAME_LENGTH] = {};
	int64_t m_aTitleExpires[MAX_CLIENTS] = {};
	double m_TitleServerTimeOffset = 0.0;
	bool m_TitleServerTimeOffsetValid = false;
	bool m_TitleAuthenticated = false;
	int m_TitleRevision = 0;
	const char *m_pTitleStatus = "Enter your sponsor code";
	void InitTitleAuthentication();
	void UpdateTitleAuthentication();
	void ResetTitlePresences();
	void StartTitleRequest(const char *pPath, const char *pBody, std::shared_ptr<IHttpRequest> &pTask);

	std::shared_ptr<IJob> m_pExClientUsersParseJob = nullptr;
	std::shared_ptr<IJob> m_pExClientLifecycleMarkerWriteJob = nullptr;
	std::shared_ptr<std::mutex> m_pExClientLifecycleMarkerMutex = std::make_shared<std::mutex>();
	std::shared_ptr<IHttpRequest> m_pExDdnetPlayerTask = nullptr;
	std::shared_ptr<IJob> m_pExDdnetPlayerParseJob = nullptr;
	CExDdnetPlayerStatsState m_ExDdnetPlayerState;
	CExMarkdownBroadcast m_ExMarkdownBroadcast;
	ex_news::CReceiver m_ExMarkdownBroadcastReceiver;
	// 每个缓存文件一个写作业实例：界面立即更新，磁盘只保留最新完整快照。
	CExMarkdownCacheWriter m_ExMarkdownBroadcastCacheWriter;
	bool m_ExMarkdownBroadcastCacheDirty = false;
	int64_t m_ExMarkdownCacheNextRetryTick = 0;
	std::string m_ExNewsDraft;
	std::shared_ptr<IHttpRequest> m_pExNewsPublishTask;
	enum class EExNewsStatus
	{
		IDLE,
		PUBLISHING,
		PUBLISHED,
		PUBLISH_DENIED,
		PUBLISH_TOO_LARGE,
		PUBLISH_FAILED,
	};
	EExNewsStatus m_ExNewsStatus = EExNewsStatus::IDLE;
	CExMarkdownCacheWriter m_ExSponsorsCacheWriter;
	bool m_ExSponsorsCacheDirty = false;
	ex_sponsors::CSnapshot m_ExSponsors;
	std::string m_ExSponsorsDraft;
	std::vector<std::string> m_vExSponsorDraftNames;
	std::shared_ptr<IHttpRequest> m_pExSponsorsPublishTask;
	enum class EExSponsorsStatus
	{
		IDLE,
		EMPTY,
		READY,
		PUBLISHING,
		PUBLISHED,
		PUBLISH_DENIED,
		PUBLISH_TOO_LARGE,
		PUBLISH_FAILED,
	};
	EExSponsorsStatus m_ExSponsorsStatus = EExSponsorsStatus::IDLE;
	int m_ExSponsorsStatusRevision = 0;
	std::unique_ptr<IExWebSocketClient> m_pExRealtimeTransport;
	char m_aExRealtimeUrl[512] = "";
	bool m_ExRealtimeFailureLogged = false;
	std::unique_ptr<IExWebSocketClient> m_pExAnonymousEmote;
	char m_aExAnonymousClientId[65] = "";
	char m_aExAnonymousSessionId[65] = "";
	int64_t m_ExAnonymousConnectedTick = 0;
	int64_t m_ExAnonymousNextHelloCheck = 0;
	std::string m_ExAnonymousHelloBody;
	std::deque<SExRealtimeMessage> m_ExRealtimeEvents;
	std::deque<SExRealtimeMessage> m_ExRealtimeEmoticonEvents;
	std::shared_ptr<const json_value> m_pExRealtimeUsersPayload;
	CExRealtimeUsersState m_ExRealtimeUsersState;
	int64_t m_ExRealtimeNextUsersResync = 0;
	char m_aExRealtimeUsersServer[NETADDR_MAXSTRSIZE] = "";
	int64_t m_ExRealtimeUsersExpireTick = 0;
	bool m_ExRealtimeHelloSent = false;
	int m_ExRealtimeTitleRevision = -1;
	int64_t m_ExRealtimeConnectedTick = 0;
	int64_t m_ExRealtimeLastPresence = 0;
	int64_t m_ExRealtimeNextPresenceCheck = 0;
	std::string m_ExRealtimePresenceBody;
	int64_t m_ExClientPlaytimeManualRefreshTick = 0;

	char m_aExClientMachineHash[SHA256_MAXSTRSIZE] = "";
	char m_aExClientLifecycleSessionId[64] = "";
	char m_aExClientPlaytimeClientId[65] = "";
	char m_aExDdnetPlayerName[MAX_NAME_LENGTH] = "";
	char m_aExDdnetFavoritePartner[MAX_NAME_LENGTH] = "";
	CExDeveloperBadge m_DeveloperBadge;
	CExTitleBadge m_TitleBadge;
	char m_aExDeveloperToken[65] = "";
	char m_aExDeveloperSessionId[33] = "";
	int64_t m_ExClientServerNow = 0;
	int64_t m_ExClientServerSessionStart = 0;
	int64_t m_ExClientServerTimeLastSync = 0;
	int64_t m_ExClientServerPlaytimeSeconds = -1;
	int64_t m_ExClientPlaytimeLastSync = 0;
	int64_t m_ExClientPlaytimeLastSuccessfulSyncTimestamp = 0;
	int64_t m_ExClientRecoveryStopAt = 0;
	int64_t m_ExClientMarkerStartedAt = 0;
	int64_t m_ExClientMarkerLastSeenAt = 0;
	int64_t m_ExClientMarkerLastFlushTick = 0;
	int m_ExDdnetTotalFinishes = -1;
	int64_t m_ExDdnetPoints = -1;
	int64_t m_ExDdnetPointsTotal = -1;
	int64_t m_ExDdnetPlaytimeHours = -1;
	int64_t m_ExDdnetPlaytimeHoursPastYear = -1;
	std::string SerializeExClientStatistics() const;
	void RetryExStatisticsSave(int64_t Now) const noexcept;
	mutable std::shared_ptr<CExStatisticsSaveJob> m_pExStatisticsSaveJob;
	mutable bool m_ExStatisticsFileExists = false;
	mutable bool m_ExStatisticsFileInvalid = false;
	mutable int64_t m_ExStatisticsNextSaveRetryTick = 0;
	// 本地统计在会话内被修改后置脏；落盘按 m_ExStatisticsLocalSaveDueTick
	// 节流，避免逐秒游玩时长触发逐秒写文件。崩溃时最多丢一个节流窗口。
	mutable bool m_ExStatisticsLocalStatsDirty = false;
	mutable int64_t m_ExStatisticsLocalSaveDueTick = 0;
	// 完成事件有两条通道：0.6 是聊天广播，0.7 是 RaceFinish 事件；官方
	// 服务端按协议二选一，个别魔改服可能都发，用 1 秒窗口去重兜底。
	int64_t m_ExLastLocalFinishRecordTime = -1;
	// 本次会话内是否成功拉取过 DDNet 档案；用于区分「查询中」与「查无此人」。
	bool m_ExDdnetStatsSucceededOnce = false;
	bool m_ExClientDistributionSuccessLatched = false;
	bool m_ExClientShutdownReported = false;
	bool m_ExClientAwaitingRecoveryStop = false;
	bool m_ExClientStartupSent = false;
	bool m_ExClientPlaytimeManualRefreshActive = false;
	bool m_ExClientPlaytimeManualRefreshFailed = false;
	SExClientDistributionSnapshot m_ExClientDistribution;
	std::vector<SExClientLocalModeStats> m_vExClientLocalModeStats;
	std::vector<SExClientDdnetPlayerStats> m_vExClientDdnetPlayerStats;
	std::string m_ExDdnetPrimaryPlayerName;
	std::string m_ExClientActiveLocalMode;
	std::string m_ExClientActiveLocalCommunityId;
	bool m_ExClientActiveLocalIsAxiom = false;
	int64_t m_ExClientLocalModeLastTick = 0;
	int64_t m_ExClientLocalModeTickRemainder = 0;

	void InitExClientLifecycle();
	void UpdateExClientLifecycleAndServerTime();
	bool EnsureExClientPlaytimeClientId();
	void TouchExClientLifecycleMarker(bool ForceWrite);
	void WriteExClientLifecycleMarker();
	void CancelExClientLifecycleMarkerWrite();
	void ClearExClientLifecycleMarker();

	void UpdateExClientRecognition();
	void FinishExClientUsers();
	bool ApplyExClientUsersResult(SExClientUsersParseResult &Result, int64_t ExpireTick);
	void ApplyExRealtimeUsersSync(const SExRealtimeMessage &Message);
	bool EnsureExClientMachineHash();
	bool PushExClientServerCounts(const std::vector<SExClientServerDistribution> &vServers);
	void InitExDeveloperAuthentication();
	void ResetExDeveloperPresenceTasks();

	void UpdateExDdnetPlayerStats();
	void FetchExDdnetPlayerStats(const char *pPlayerName);
	void FinishExDdnetPlayerStats();
	void StoreExDdnetPlayerStats(const char *pPlayerName, const std::string &FavoritePartner, int TotalFinishes, int64_t Points, int64_t PointsTotal, int64_t PlaytimeHours, int64_t PlaytimeHoursPastYear);
	void SelectExDdnetPlayerStats(const char *pFallbackPlayerName = nullptr);
	const SExClientDdnetPlayerStats *FindExDdnetPlayerStats(const char *pPlayerName) const;
	void LoadExClientLocalModeStats() noexcept;
	void UpdateExClientLocalModePlaytime();
	void AccumulateExClientLocalModePlaytime(int64_t Now);
	void EndExClientLocalModePlaytime();
	void RecordExClientLocalRaceFinish(int TimeMs);
	void RefreshExDdnetPlayerStats();
	void RefreshExClientPlaytime();
	void UpdateExRealtime();
	void UpdateExAnonymousEmotes();
	void StopExAnonymousEmotes();
	std::string BuildExAnonymousEmoteHello() const;
	void SendExAnonymousEmoteHello(bool ForceSend);
	void QueueExAnonymousEmoticonEvent(SExRealtimeMessage Message);
	void ApplyExRealtimeServiceData(const SExRealtimeMessage &Message);
	void ApplyExRealtimeBroadcast(SExRealtimeMessage &Message);
	void ApplyExRealtimeTitles(const SExRealtimeMessage &Message);
	void ApplyExRealtimeUsers(const SExRealtimeMessage &Message);
	void ApplyExRealtimeDevelopers(const SExRealtimeMessage &Message);
	std::string BuildExRealtimePresence(bool Hello) const;
	bool SendExRealtimePresence(bool Hello, bool ForceSend);
	bool RequestExRealtimeTitleRefresh();
	void SendExRealtimeStop();
	// 广播 markdown 的磁盘缓存：Apply 成功后落盘（交给作业），启动时读回上次内容。
	void SaveExMarkdownBroadcastCache();
	void LoadExMarkdownBroadcastCache();
	void FinishExNewsPublish();
	void LoadExSponsorsCache();
	void SaveExSponsorsCache();
	bool ApplyExSponsorsPayload(const json_value *pPayload, bool SaveCache);
	void FinishExSponsorsPublish();

public:
	using ENewsStatus = EExNewsStatus;
	const char *ExNewsDraft() const { return m_ExNewsDraft.c_str(); }
	ENewsStatus ExNewsStatus() const { return m_ExNewsStatus; }
	bool ExNewsPublishing() const { return m_pExNewsPublishTask != nullptr; }
	void ExNewsReloadDraft();
	void ExNewsPublishDraft();
	using ESponsorsStatus = EExSponsorsStatus;
	const std::vector<std::string> &ExSponsorNames() const { return m_ExSponsors.Names(); }
	const std::vector<std::string> &ExSponsorDraftNames() const { return m_vExSponsorDraftNames; }
	const std::vector<std::string> &ExSponsorDisplayNames() const { return m_vExSponsorDraftNames.empty() ? m_ExSponsors.Names() : m_vExSponsorDraftNames; }
	const char *ExSponsorsDraft() const { return m_ExSponsorsDraft.c_str(); }
	ESponsorsStatus ExSponsorsStatus() const { return m_ExSponsorsStatus; }
	int ExSponsorsRevision() const { return m_ExSponsors.Revision() + m_ExSponsorsStatusRevision; }
	bool ExSponsorsPublishing() const { return m_pExSponsorsPublishTask != nullptr; }
	ExMapTags::CClient m_MapTags;
	bool HasDeveloperCredential() const { return m_aExDeveloperToken[0] != '\0'; }
	void ExSponsorsRefresh();
	void ExSponsorsReloadDraft();
	void ExSponsorsPublishDraft();
	void RedeemTitleCode(const char *pCode);
	void SaveTitleProfile(const char *pTitle, const char *pBoundName, const char *pStyle, EExSponsorChatStyle ChatStyle, const SExTitleAppearance &Appearance);
	void RefreshTitleProfile();
	bool TitleBusy() const { return m_pTitleOperation != nullptr || m_TitleProfileRefreshStarted >= 0; }
	bool CanRefreshTitleProfile() const { return !TitleBusy() && m_aTitleToken[0] != '\0'; }
	bool TitleAuthenticated() const { return m_TitleAuthenticated; }
	const char *TitleStatus() const { return m_pTitleStatus; }
	const char *TitleText() const { return m_aTitleText; }
	const char *TitleBoundName() const { return m_aTitleBoundName; }
	const char *TitleProfileStyle() const { return m_aTitleProfileStyle; }
	const SExTitleAppearance &TitleProfileAppearance() const { return m_TitleAppearance; }
	SExTitleAppearance PlayerTitleAppearance(int ClientId, bool ForNameplateLayout = false) const;
	const CExTitleBadge &TitleBadge() const { return m_TitleBadge; }
	EExSponsorChatStyle TitleProfileChatStyle() const { return m_TitleProfileChatStyle; }
	int TitleRevision() const { return m_TitleRevision; }
	// 名牌测量可读取被屏蔽内容，但绘制时仍须遵循隐私状态。
	const char *PlayerTitle(int ClientId, bool ForNameplateLayout = false) const;
	// 保存聊天作者快照时保留自定义头衔，重排时再应用当前显示模式。
	const char *PlayerCustomTitle(int ClientId, bool ForNameplateLayout = false) const;
	bool PlayerHasDeveloperBadge(int ClientId, bool ForNameplateLayout = false) const;
	const CExDeveloperBadge &DeveloperBadge() const { return m_DeveloperBadge; }
	bool ShouldShowPlayerTitle(int ClientId) const;
	const char *PlayerTitleStyle(int ClientId, bool ForNameplateLayout = false) const;
	EExSponsorChatStyle PlayerChatStyle(int ClientId) const;
	double TitleAnimationTime() const;
	bool HasExMarkdownBroadcast() const { return m_ExMarkdownBroadcast.HasMarkdown(); }
	const char *ExMarkdownBroadcast() const { return m_ExMarkdownBroadcast.Markdown(); }
	int ExMarkdownBroadcastVersion() const { return m_ExMarkdownBroadcast.Version(); }
	int ExMarkdownBroadcastRevision() const { return m_ExMarkdownBroadcast.Revision(); }
	bool HasUnreadExNews() const;
	void MarkExNewsRead();
	void EnqueueExRealtimeMessage(const char *pData, size_t Size, bool Compressed = false);
	bool PopExRealtimeMessage(SExRealtimeMessage &Message);
	bool PopExRealtimeEmoticon(SExRealtimeMessage &Message);
	void SendExAnonymousEmoticon(int Emoticon, int PlayerId, bool LaunchMode, bool SuperLaunch);
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnShutdown() override;
	void OnUpdate() override;
	void OnStateChange(int NewState, int OldState) override;

	bool HasExClientRecognitionService() const;
	bool HasExServerTime() const { return m_ExClientServerNow > 0; }
	int64_t ExServerTimeNow() const { return m_ExClientServerNow; }
	int64_t ExServerSessionStartTime() const { return m_ExClientServerSessionStart; }
	bool HasExServerPlaytime() const { return m_ExClientServerPlaytimeSeconds >= 0; }
	int64_t ExServerPlaytimeSeconds() const { return m_ExClientServerPlaytimeSeconds; }
	const std::vector<SExClientServerDistribution> &ExClientServerDistribution() const { return m_ExClientDistribution.m_vServers; }
	int ExClientOnlineUserCount() const { return m_ExClientDistribution.m_OnlineUserCount; }
	int ExClientOnlineDummyCount() const { return m_ExClientDistribution.m_OnlineDummyCount; }
	bool ExClientDistributionSyncing() const;
	int ExDdnetTotalFinishes() const { return m_ExDdnetTotalFinishes; }
	int64_t ExDdnetPoints() const { return m_ExDdnetPoints; }
	int64_t ExDdnetPointsTotal() const { return m_ExDdnetPointsTotal; }
	// 官方 DDNet 统计给出的游玩时长，单位小时。-1 表示尚未取得。
	int64_t ExDdnetPlaytimeHours() const { return m_ExDdnetPlaytimeHours; }
	int64_t ExDdnetPlaytimeHoursPastYear() const { return m_ExDdnetPlaytimeHoursPastYear; }
	const char *ExDdnetPlayerName() const { return m_aExDdnetPlayerName; }
	const char *ExDdnetPrimaryPlayerName() const { return m_ExDdnetPrimaryPlayerName.c_str(); }
	const char *ExDdnetFavoritePartner() const { return m_aExDdnetFavoritePartner; }
	bool ExDdnetStatsIsFetching() const { return m_ExDdnetPlayerState.IsFetching(); }
	bool ExDdnetStatsLastRequestFailed() const { return m_ExDdnetPlayerState.LastRequestFailed(); }
	// 本次会话内是否完成过一次成功的 DDNet 档案查询（HTTP 200 且 JSON 可解析）。
	bool ExDdnetStatsSucceededOnce() const { return m_ExDdnetStatsSucceededOnce; }
	// 统计文件加载失败时为真；此时保存被拒绝，UI 应给出提示。
	bool ExStatisticsFileInvalid() const { return m_ExStatisticsFileInvalid; }
	int64_t ExDdnetStatsLastSuccessfulSyncTimestamp() const { return m_ExDdnetPlayerState.LastSuccessfulSyncTimestamp(); }
	bool ExStatisticsIsFetching() const { return m_ExDdnetPlayerState.IsFetching() || m_ExClientPlaytimeManualRefreshActive; }
	bool ExStatisticsLastRequestFailed() const { return m_ExDdnetPlayerState.LastRequestFailed() || m_ExClientPlaytimeManualRefreshFailed; }
	int64_t ExStatisticsLastSuccessfulSyncTimestamp() const;
	const std::vector<SExClientLocalModeStats> &ExClientLocalModeStats() const { return m_vExClientLocalModeStats; }
	const std::vector<SExClientDdnetPlayerStats> &ExClientDdnetPlayerStats() const { return m_vExClientDdnetPlayerStats; }
	bool SaveExClientStatistics() const noexcept;
	void RecordExClientLocalMapFinish(const char *pGameMode, int Score);
	void OnMessage(int MsgType, void *pRawMsg) override;
	void UseCurrentExDdnetPlayerName();
	void RefreshExClientStatistics();
};

#endif
