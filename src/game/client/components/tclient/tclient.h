#ifndef GAME_CLIENT_COMPONENTS_TCLIENT_TCLIENT_H
#define GAME_CLIENT_COMPONENTS_TCLIENT_TCLIENT_H

#include <base/color.h>
#include <base/hash.h>
#include <base/io.h>
#include <base/str.h>

#include <engine/client/enums.h>
#include <engine/external/regex.h>
#include <engine/graphics.h>
#include <engine/http.h>
#include <engine/shared/console.h>
#include <engine/shared/json.h>
#include <engine/shared/jsonwriter.h>
#include <engine/shared/protocol.h>
#include <engine/storage.h>
#include <engine/textrender.h>

#include <generated/protocol.h>

#include <game/client/component.h>
#include <game/client/components/exclient/auto_reply.h>
#include <game/client/components/exclient/friend_enter_notify.h>
#include <game/client/components/exclient/friend_online_notify.h>
#include <game/client/components/exclient/friend_online_scan.h>
#include <game/client/components/exclient/hammer_hit_detection.h>
#include <game/client/components/exclient/keyword_reply_rules.h>
#include <game/client/components/exclient/local_saves.h>
#include <game/client/components/exclient/map_history_session.h>
#include <game/client/components/exclient/map_history_storage.h>
#include <game/client/components/exclient/map_progress.h>
#include <game/client/components/exclient/modes.h>
#include <game/client/components/exclient/practice_rescue.h>
#include <game/client/components/exclient/red_packet_auto_claim.h>
#include <game/client/components/exclient/route_render_cache.h>
#include <game/client/components/exclient/route_start_index.h>
#include <game/client/components/exclient/route_visited.h>
#include <game/client/components/exclient/solo_split_state.h>
#include <game/client/components/exclient/update_manifest.h>
#include <game/client/components/exclient/update_proxy.h>
#include <game/client/components/exclient/update_survey.h>
#include <game/client/components/tclient/map_history.h>
#include <game/client/components/tclient/swap_countdown_message.h>

#include <array>
#include <deque>
#include <memory>
#include <queue>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

class IJob;
namespace ex_update
{
	class CPackageDownload;
}
struct CNetMsg_Sv_Chat;

namespace ex_tclient_map_data
{
	struct SFile
	{
		const char *m_pPath;
		const char *m_pKey;
	};

	inline constexpr SFile NOTES{ex_storage::MAP_NOTES_FILE, "notes"};
	inline constexpr SFile CATEGORIES{ex_storage::MAP_CATEGORIES_FILE, "maps"};

	inline bool FormatFavoriteCommand(const char *pMapName, char (&aLine)[IConsole::CMDLINE_LENGTH])
	{
		if(!str_utf8_check(pMapName))
			return false;
		constexpr char PREFIX[] = "add_favorite_map \"";
		size_t Length = sizeof(PREFIX) + 1;
		for(const char *pChar = pMapName; *pChar; ++pChar)
		{
			if(static_cast<unsigned char>(*pChar) < ' ' && *pChar != '\t')
				return false;
			Length += (*pChar == '"' || *pChar == '\\') ? 2 : 1;
			if(Length > sizeof(aLine))
				return false;
		}
		str_copy(aLine, PREFIX);
		char *pEnd = aLine + sizeof(PREFIX) - 1;
		str_escape(&pEnd, pMapName, aLine + sizeof(aLine) - 1);
		*pEnd++ = '"';
		*pEnd = '\0';
		return true;
	}

	inline bool Save(IStorage &Storage, const SFile &File, const std::unordered_map<std::string, std::string> &Entries, bool &Dirty) noexcept
	try
	{
		char aCandidate[IO_MAX_PATH_LENGTH];
		IStorage::FormatTmpPath(aCandidate, sizeof(aCandidate), File.m_pPath);
		char aRoot[IO_MAX_PATH_LENGTH] = "";
		Storage.GetCompletePath(IStorage::TYPE_SAVE, "", aRoot, sizeof(aRoot));
		if(str_length(aRoot) + str_length(aCandidate) >= IO_MAX_PATH_LENGTH)
			return false;
		ex_storage::EnsureFolder(&Storage, ex_storage::STATE_MAPS_DIR);
		ex_map_history_storage::STemporaryFile Candidate{Storage, aCandidate};
		std::unique_ptr<void, decltype(&io_close)> pFile(Storage.OpenFile(aCandidate, IOFLAG_WRITE | IOFLAG_EXCLUSIVE, IStorage::TYPE_SAVE), io_close);
		if(!pFile)
			return false;
		Candidate.m_Owned = true;
		CJsonFileWriter Writer(pFile.get());
		pFile.release();
		Writer.BeginObject();
		Writer.WriteAttribute("version");
		Writer.WriteIntValue(1);
		Writer.WriteAttribute(File.m_pKey);
		Writer.BeginObject();
		for(const auto &[Map, Value] : Entries)
		{
			if(Map.empty() || Value.empty())
				continue;
			if(!str_utf8_check(Map.c_str()) || !str_utf8_check(Value.c_str()))
				return false;
			Writer.WriteAttribute(Map.c_str());
			Writer.WriteStrValue(Value.c_str());
		}
		Writer.EndObject();
		Writer.EndObject();
		// 候选写入、同步和关闭都成功后才能替换，重命名失败时保留旧文件。
		if(!Writer.Finish() || !Storage.RenameFile(aCandidate, File.m_pPath, IStorage::TYPE_SAVE, false))
			return false;
		Candidate.m_Owned = false;
		Dirty = false;
		return true;
	}
	catch(...)
	{
		return false;
	}
}

template<typename TPickFlagCode>
void ExApplyRandomFlag(int &CountryCode, size_t FlagCount, TPickFlagCode &&PickFlagCode)
{
	if(FlagCount != 0)
		CountryCode = PickFlagCode(FlagCount);
}

class CTClient : public CComponent
{
	std::deque<vec2> m_aAirRescuePositions[NUM_DUMMIES];
	void AirRescue();
	static void ConAirRescue(IConsole::IResult *pResult, void *pUserData);

	static void ConCalc(IConsole::IResult *pResult, void *pUserData);
	static void ConRandomTee(IConsole::IResult *pResult, void *pUserData);
	static void ConchainRandomColor(IConsole::IResult *pResult, void *pUserData, IConsole::FCommandCallback pfnCallback, void *pCallbackUserData);
	static void RandomBodyColor();
	static void RandomFeetColor();
	static void RandomSkin(void *pUserData);
	static void RandomFlag(void *pUserData);

	static void ConSpecId(IConsole::IResult *pResult, void *pUserData);
	void SpecId(int ClientId);

	// 单刷模式：支持一键切换与独立的进队/出队命令。
	static void ConSoloSplit(IConsole::IResult *pResult, void *pUserData);
	static void ConSoloSplitEnter(IConsole::IResult *pResult, void *pUserData);
	static void ConSoloSplitLeave(IConsole::IResult *pResult, void *pUserData);
	void SoloSplitToggle();
	void SoloSplitEnter();
	void SoloSplitLeave();
	void SoloSplitStart(int Action);
	void SoloSplitUpdate();
	void ResetSoloSplitLockRetries();
	void ScheduleSoloSplitLockRetry(int Connection, int Team);
	void UpdateSoloSplitLockRetries();
	CExSoloSplitState m_SoloSplit;
	CExSoloSplitLockHints m_SoloSplitLockHints;
	std::array<int64_t, NUM_DUMMIES> m_aSoloSplitLockRetryAt = {};
	std::array<int, NUM_DUMMIES> m_aSoloSplitLockRetryAttempts = {};

	int m_EmoteCycle = 0;
	static void ConEmoteCycle(IConsole::IResult *pResult, void *pUserData);

	class IEngineGraphics *m_pGraphics = nullptr;

	char m_PreviousOwnMessage[2048] = {};

	bool SendNonDuplicateMessage(int Team, const char *pLine);
	void TryAppendKeywordReplyRenameSuffix(bool UseDummy);

	float m_FinishTextTimeout = 0.0f;
	bool m_aFinishRenamePending[NUM_DUMMIES] = {false, false};
	int m_aFinishRenameAttempts[NUM_DUMMIES] = {0, 0};
	int64_t m_aFinishRenamePendingSince[NUM_DUMMIES] = {0, 0};
	char m_aaFinishRenameTarget[NUM_DUMMIES][MAX_NAME_LENGTH] = {};
	void ResetFinishRenameState(int Dummy = -1);
	void DoFinishCheck();
	const char *CurrentCommunityIdForFinishCheck() const;
	void StartUpdateDownload(bool NextSource = false);
	void FailUpdateDownloadPreparation() noexcept;
	void FailUpdateMetadataCheck(const char *pMessage, bool NetworkError) noexcept;
	void StartUpdateSourceSurvey();
	void PollUpdateRequests();
	// 请求只被转发给 HTTP 层或被记入代理等待表，两条路径都会自己留引用，不需要再复制一次。
	void RunUpdateHttp(const std::shared_ptr<IHttpRequest> &pRequest);
	void PollUpdateProxyRequests();
	void ResetUpdateDownloadTasks();
	void RemoveUpdateTempFiles();
	bool LaunchUpdateInstaller();
	void ResetUpdateTasks();
	void StartUpdateCheckIfDue();
	void FinishUpdateDownloads();

	bool ServerCommandExists(const char *pCommand);
	ex_auto_reply::CSendState m_AutoReplySendState;
	ExKeywordReplyRules::CRuleSet m_KeywordReplyRules;
	CExRedPacketAutoClaim m_RedPacketAutoClaim;
	bool TryHandleRedPacketAutoClaim(const CNetMsg_Sv_Chat *pMsg);

	CExDuoPracticeRescue m_ServerDuoRescue;
	void CheckDuoPracticeRescue();

	// Water Fall Detection
	bool m_aWasInDeath[NUM_DUMMIES] = {false, false};
	int64_t m_aLastWaterHeartTime[NUM_DUMMIES] = {0, 0}; // 添加爱心发送时间记录
	void CheckWaterFall();

	// Freeze Detection
	bool m_aWasInFreeze[NUM_DUMMIES] = {false, false};
	int64_t m_aLastFreezeEmoteTime[NUM_DUMMIES] = {0, 0};
	void CheckFreeze();

	struct SFreezeWakeupPopup
	{
		bool m_Active = false;
		int m_AnchorClientId = -1;
		int m_TextType = 0;
		float m_StartTime = 0.0f;
		float m_HorizontalSign = 1.0f;
		float m_ColorPhase = 0.0f;
		bool m_UseRollingColor = false;
		ColorRGBA m_Color = ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f);
	};
	static constexpr int FREEZE_WAKEUP_POPUP_MAX = 8;
	static constexpr int TEXT_POPUP_TEXTURE_MAX = 1;
	struct STextPopupCache
	{
		STextContainerIndex m_TextContainerIndex;
		vec2 m_TextSize = vec2(0.0f, 0.0f);
	};
	SFreezeWakeupPopup m_aFreezeWakeupPopups[FREEZE_WAKEUP_POPUP_MAX];
	STextPopupCache m_aTextPopupCaches[TEXT_POPUP_TEXTURE_MAX];
	char m_aTextPopupFont[256] = "";
	CExHammerWakeupActionTracker m_HammerWakeupActionTracker;
	void CheckHammerWakeupActions();
	void AddFreezeWakeupPopup(int WokenDummy);
	bool EnsureTextPopupCache(int TextType);
	bool AddTextPopup(int AnchorClientId, int TextType, bool UseRollingColor, ColorRGBA Color);
	void UnloadTextPopupCaches();
	void ClearFreezeWakeupPopups();

	// Auto Switch on Unfreeze (HJ大佬辅助)
	bool m_aWasInFreezeForSwitch[NUM_DUMMIES] = {false, false};
	void CheckAutoSwitchOnUnfreeze();
	bool m_aWasInFreezeForGoresHammer[NUM_DUMMIES] = {false, false};
	bool m_aGoresHammerWakeupFirePendingRelease[NUM_DUMMIES] = {false, false};

	// Auto Close Chat on Unfreeze (HJ大佬辅助)
	bool m_aWasInFreezeForChatClose[NUM_DUMMIES] = {false, false};
	void CheckAutoCloseChatOnUnfreeze();

	int m_aLastGameplayLogicTick[NUM_DUMMIES] = {-1, -1};

	// Kog 组队落水榜：救起后重新出钩才允许计入下一次落水。

	// 地图进度：保留 Gores 距离场，DDRace 使用计时 CP 分段路径场。
	ExMapProgress::CMap m_ExDDraceProgressMap;
	// 最后一个槽位独立跟踪当前观战对象，不覆盖本体和分身的路径状态。
	ExMapProgress::CPlayer m_aExDDraceProgress[NUM_DUMMIES + 1];
	const void *m_pExDDraceProgressGame = nullptr;
	const void *m_pExDDraceProgressFront = nullptr;
	const void *m_pExDDraceProgressTele = nullptr;
	int m_ExDDraceProgressWidth = 0;
	int m_ExDDraceProgressScanCursor = 0;
	int m_aMapProgressClientId[NUM_DUMMIES + 1] = {-1, -1, -1};
	int m_aExDDraceTeleCheckpoint[NUM_DUMMIES + 1] = {};
	vec2 m_aExDDraceProgressPreviousPos[NUM_DUMMIES + 1] = {};
	bool m_aExDDraceProgressHasPreviousPos[NUM_DUMMIES + 1] = {};
	int GoresMapProgressSlot(int Dummy) const;
	int GoresMapProgressClientId(int Slot) const;
	std::optional<vec2> GoresMapProgressPosition(int ClientId) const;
	bool IsDDraceMapProgressMap() const;
	void ResetDDraceMapProgress(bool KeepMap = false);
	void UpdateDDraceMapProgress();

	enum class EGoresDistanceFieldBuildStage
	{
		IDLE,
		SCAN_TILES,
		SCAN_VISUAL_LAYERS,
		BUILD_TERRAIN,
		INIT_QUEUE,
		DIJKSTRA,
		CHECK_REACHABLE_START,
	};
	bool m_GoresDistanceFieldValid = false;
	bool m_GoresDistanceFieldAttempted = false;
	int64_t m_GoresDistanceFieldNextBuildTryTick = 0;
	char m_aGoresDistanceFieldMap[128] = "";
	int m_GoresDistanceFieldWidth = 0;
	int m_GoresDistanceFieldHeight = 0;
	int m_GoresStartDistanceToFinish = -1;
	std::vector<unsigned char> m_vGoresCMap;
	std::vector<int> m_vGoresDistanceToFinish;
	ExMapProgress::CTerrainBuilder m_GoresTerrainBuilder;
	std::vector<int> m_vGoresTerrainPenalty;
	std::vector<int> m_vGoresRouteNext;
	CExRouteStartIndex m_GoresRouteStartIndex;
	CExRouteVisited m_GoresDebugRouteVisited;
	CExRouteRenderCache m_GoresDebugRouteCache;
	uint64_t m_GoresDebugRouteRevision = 0;
	std::vector<int> m_vDDraceDebugRouteIndices;
	std::vector<IGraphics::CQuadItem> m_vGoresDebugRouteDots;
	EGoresDistanceFieldBuildStage m_GoresDistanceFieldBuildStage = EGoresDistanceFieldBuildStage::IDLE;
	int m_GoresDistanceFieldBuildMapSize = 0;
	int m_GoresDistanceFieldBuildCursor = 0;
	int m_GoresDistanceFieldBuildGroup = 0;
	int m_GoresDistanceFieldBuildLayer = 0;
	int m_GoresDistanceFieldBuildLoadedVisualLayerData = -1;
	bool m_GoresDistanceFieldBuildHadStart = false;
	const void *m_pGoresDistanceFieldBuildMap = nullptr;
	const void *m_pGoresDistanceFieldBuildGameLayer = nullptr;
	const void *m_pGoresDistanceFieldBuildFrontLayer = nullptr;
	const void *m_pGoresDistanceFieldBuildTeleLayer = nullptr;
	int m_GoresDistanceFieldBuildPendingTeleNumber = 0;
	int m_GoresDistanceFieldBuildPendingTeleCursor = 0;
	int m_GoresDistanceFieldBuildPendingTeleOut = -1;
	ExMapProgress::SRouteCost m_GoresDistanceFieldBuildPendingTeleCost;
	std::array<bool, 256> m_aGoresDistanceFieldBuildHasTeleOut = {};
	std::vector<unsigned char> m_vGoresDistanceFieldBuildRestrictions;
	std::vector<unsigned char> m_vGoresDistanceFieldBuildWaterImages;
	std::vector<int> m_vGoresDistanceFieldBuildFinishIndices;
	std::vector<std::vector<int>> m_vvGoresDistanceFieldBuildDirectTeleInputs;
	using TGoresDistanceNode = std::pair<ExMapProgress::SRouteCost, int>;
	std::vector<TGoresDistanceNode> m_vGoresFrontier;
	std::priority_queue<TGoresDistanceNode, std::vector<TGoresDistanceNode>, std::greater<TGoresDistanceNode>> m_GoresDistanceFieldBuildQueue;
	bool m_aGoresWasOnStartLastTick[NUM_DUMMIES] = {false, false};
	bool m_aGoresRunStarted[NUM_DUMMIES] = {false, false};
	int m_aGoresRunStartDistanceToFinish[NUM_DUMMIES] = {0, 0};
	bool m_aGoresMapProgressValid[NUM_DUMMIES + 1] = {};
	float m_aGoresMapProgress[NUM_DUMMIES + 1] = {};
	int m_aGoresPreHammerWeapon[NUM_DUMMIES] = {WEAPON_GUN, WEAPON_GUN};
	bool m_aGoresHasPreHammerWeapon[NUM_DUMMIES] = {false, false};
	bool m_aPrevFireForGores[NUM_DUMMIES] = {false, false};
	bool IsGoresMapProgressMap() const;
	bool IsGoresModuleEnabled() const;
	bool HasBlockingGoresWeapon() const;
	bool HasExtraGoresWeapon() const;
	void UpdateGoresWeaponCycle();
	void InvalidateGoresDistanceField();
	void EnsureGoresDistanceField();
	void ResetGoresDistanceFieldBuild();
	void ReleaseGoresDistanceFieldVisualLayerData();
	void StartGoresDistanceFieldBuild();
	void ContinueGoresDistanceFieldBuild();
	bool IsGoresDistanceFieldBuildContextCurrent() const;
	void FailGoresDistanceFieldBuild();
	void CompleteGoresDistanceFieldBuild();
	void StepGoresDistanceFieldTileScan(int Budget);
	void StepGoresDistanceFieldVisualLayers(int Budget);
	void StepGoresDistanceFieldTerrain(int Budget);
	void RelaxGoresDistance(int Index, int Next, const ExMapProgress::SRouteCost &Cost);
	void StepGoresDistanceFieldQueueInit(int Budget);
	void StepGoresDistanceFieldDijkstra(int Budget);
	void StepGoresDistanceFieldReachableStartCheck(int Budget);
	void UpdateGoresMapProgress();
	bool IsGoresMapProgressDebugRouteEnabled() const;
	int FindGoresDebugRouteStart(int Dummy) const;
	bool BuildGoresDebugRoute(std::vector<vec2> &vRoutePoints, int Dummy, int StartIndex);
	void RenderGoresDebugRoute();

	// 收藏地图功能
	std::set<std::string> m_FavoriteMaps;
	static void ConAddFavoriteMap(IConsole::IResult *pResult, void *pUserData);
	static void ConRemoveFavoriteMap(IConsole::IResult *pResult, void *pUserData);
	static void ConClearFavoriteMaps(IConsole::IResult *pResult, void *pUserData);
	static void ConfigSaveFavoriteMaps(IConfigManager *pConfigManager, void *pUserData);

	// Map category cache
	std::unordered_map<std::string, std::string> m_MapCategoryCache;
	bool m_MapCategoryCacheDirty = false;
	int64_t m_MapCategoryCacheNextSave = 0;
	void LoadMapCategoryCache();
	void SaveMapCategoryCache();
	void MaybeSaveMapCategoryCache();

	// Map notes
	std::unordered_map<std::string, std::string> m_MapNotes;
	bool m_MapNotesDirty = false;
	int64_t m_MapNotesNextSave = 0;
	void LoadMapNotes();
	void SaveMapNotes();
	void MaybeSaveMapNotes();

	// Map play history
	ExMapHistory::CMapHistory m_MapHistory;
	bool m_MapHistoryDirty = false;
	ExMapHistory::CSession m_MapHistorySession;
	std::string m_MapHistorySuppressedMapId;
	void LoadMapHistory();
	void SaveMapHistory();
	void MarkMapHistoryDirty();
	void EndMapHistorySession(bool SaveNow);
	void UpdateMapHistorySession();
	void TouchMapHistoryPlayTime();
	bool TryCurrentMapHistoryId(std::string &Output) const;
	int64_t CurrentMapHistoryPlayTimeMs() const;
	void HandleMapHistoryDeath(int ClientId);
	void HandleMapHistoryTeamDeath(int Team);
	void HandleMapHistoryFinish(int ClientId, int FinishTimeMs);

	// 本地存档列表
	using SLocalSaveEntry = ExLocalSaves::SEntry;
	char m_aLastLocalSaveHintMap[128] = "";
	std::vector<SLocalSaveEntry> m_vLocalSaveCandidates;
	bool m_LocalSavePromptActive = false;
	ExLocalSaves::CConfirmation m_LocalSaveConfirmation;
	ExLocalSaves::CRestore m_LocalSaveRestore;
	bool LoadLocalSaveEntries(std::vector<SLocalSaveEntry> &vEntries, bool *pFileExists = nullptr) const;
	bool RemoveLocalSaveByCode(const char *pMap, const char *pCode);
	void MaybeShowLocalSaveJoinHint();
	ExLocalSaves::CRestore::SWorld LocalSaveWorld() const;
	void UpdateLocalSaveRestore();
	void CompleteLocalSaveLoad(bool Success);
	static void ConSaveList(IConsole::IResult *pResult, void *pUserData);
	static void ConBindEditor(IConsole::IResult *pResult, void *pUserData);

	// 复读功能
	char m_aLastChatMessage[2048] = ""; // 最新一条公屏或队伍聊天消息
	int m_LastChatTeam = 0;
	int64_t m_LastRepeatTime = 0; // 上次发送复读时间
	int64_t m_LastRepeatKeyPressTime = 0; // 上次按下复读按键时间
	bool m_RepeatKeyDown = false; // 仅在按下沿计次，避免长按触发双击
	void RepeatLastMessage();
	static void ConRepeat(IConsole::IResult *pResult, void *pUserData);

	// Swap倒计时提示
	CSwapCountdownTracker m_aSwapCountdownTrackers[NUM_DUMMIES];
	void StartSwapCountdown(int Dummy, const char *pCounterpart, bool Outgoing);
	void ClearSwapCountdown(int Dummy = -1);

	// 好友上线提醒
	ex_friend_notify::COnlineNotifier m_FriendOnlineNotifier;
	ex_friend_notify::COnlineScanner m_FriendOnlineScanner;
	float m_FriendNotifyNextCheck = 0.0f;
	int m_FriendNotifyPrevEnabled = -1;
	int m_FriendNotifyPrevIgnoreClan = -1;
	uint64_t m_FriendNotifyPrevRevision = 0;
	float m_FriendAutoRefreshNext = 0.0f;
	int m_FriendAutoRefreshPrevEnabled = -1;
	int m_FriendAutoRefreshPrevSeconds = -1;
	void CheckFriendOnline();
	// 本服进服通知与问候由服务端出入提示驱动，共享事务状态。
	ex_friend_notify::CEnterNotifier m_FriendEnterNotifier;
	int m_FriendEnterPrevEnabled = -1;
	int m_FriendEnterPrevDummy = -1;
	uint64_t m_FriendEnterPrevRevision = 0;
	void ResetFriendEnter();
	bool SyncFriendEnterSettings();
	void CheckFriendEnterGreet();

	bool m_ExAspectApplyPending = false;
	int m_VoteCallerId = -1;

public:
	CTClient();
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnMapLoad() override { InvalidateGoresDistanceField(); }
	void OnReset() override
	{
		CancelSoloSplit();
		m_VoteCallerId = -1;
	}
	void SetVoteCallerId(int ClientId) { m_VoteCallerId = ClientId; }
	void CancelSoloSplit()
	{
		m_SoloSplit.Reset();
		ResetSoloSplitLockRetries();
	}
	bool IsSoloSplitPending() const { return m_SoloSplit.Pending(); }
	bool IsSoloSplitTeamLocked(int Team) const { return m_SoloSplitLockHints.IsTeamLocked(Team); }
	void OnShutdown() override;
	void OnWindowResize() override;
	void OnMessage(int MsgType, void *pRawMsg) override;
	void OnChatMessage(const CNetMsg_Sv_Chat *pMsg, int Connection);
	void UpdateFriendPresence();
	void OnConsoleInit() override;
	void OnUpdate() override;
	void OnRender() override;
	bool OnInput(const IInput::CEvent &Event) override;
	bool ShouldAppendGoresPrevWeapon() const;
	// Gores 自动切锤是否正在接管武器（锤后自动切回，或拿到额外武器后的脉冲模式）。
	bool IsGoresWeaponCycleActive() const;
	// Gores 自动切锤引起的锤子切换是否要跳过切换动画（受 ex_gores_suppress_switch_anim 控制）。
	bool ShouldSkipGoresHammerSwitchAnimation(int ClientId, int PreviousWeapon, int CurrentWeapon) const;
	bool IsGoresGameMode() const;
	bool IsFinishRenamePending(int Dummy) const { return Dummy >= 0 && Dummy < NUM_DUMMIES && m_aFinishRenamePending[Dummy]; }

	void OnStateChange(int NewState, int OldState) override;
	void OnNewSnapshot() override;
	void QueueAspectApply();
	void SetForcedAspect();
	bool HasFreezeWakeupPopups() const;
	void RenderFreezeWakeupPopups();
	bool PrepareForShutdown(bool Force);
	const char *UpdateShutdownMessage() const;
	bool IsPreparingUpdateForShutdown() const { return m_UpdateShutdownRequested; }
	// 用户明确点了「退出并安装」：一次性的意图，优先于 ex_update_install_on_exit 开关。
	void RequestExClientUpdateInstallOnExit() { m_UpdateInstallOnExitRequested = true; }

	std::shared_ptr<IHttpRequest> m_pExClientUpdateInfoTask = nullptr;
	ex_update::CDownloadTasks m_UpdateDownloadTasks;
	std::shared_ptr<ex_update::CPackageDownload> m_pUpdatePackageDownload = nullptr;
	void TickUpdateLifecycle();
	void ShutdownUpdateLifecycle();
	void RegisterUpdateCommands();
	std::shared_ptr<IHttpRequest> CreateUpdateInfoRequest(const std::string &Url, bool Direct = false);
	void FetchExClientUpdateInfo();
	void FinishExClientUpdateInfo();
	// 更新通道：配置未指定时跟随安装包（预览包进预览通道，正式包进正式通道）。
	bool UsePreviewUpdateChannel() const;
	void ResetExClientUpdateInfoTask() noexcept;
	void RequestExClientUpdateCheck(bool UpdateAfterCheck = false);
	void RequestExClientUpdateCheckAndUpdate();
	bool CanDownloadExClientUpdate() const;
	EExClientUpdateStatus ExClientUpdateStatus() const;
	const char *ExClientUpdateStatusText() const;
	void RequestExClientUpdateDownload();
	void CancelExClientUpdate();
	bool IsUpdateChecking() const { return m_pExClientUpdateInfoTask != nullptr; }
	bool IsUpdateDownloading() const
	{
		return m_UpdateSurvey.Running() || m_UpdateDownloadTasks.Any();
	}

	void RenderCenterLines();
	void RenderCtfFlag(vec2 Pos, float Alpha, float Scale = 1.0f);

	bool ChatDoSpecId(const char *pInput);
	bool InfoTaskDone() const { return m_pExClientUpdateInfoTask && m_pExClientUpdateInfoTask->State() == EHttpState::DONE; }
	bool m_FetchedExClientUpdateInfo = false;
	bool m_ExClientUpdateCheckAttempted = false;
	bool m_UpdateDownloadAfterCheck = false;
	char m_aUpdatePackageTmp[IO_MAX_PATH_LENGTH] = "";
	char m_aUpdatePackageSignatureTmp[IO_MAX_PATH_LENGTH] = "";
	char m_aUpdateManifestTmp[IO_MAX_PATH_LENGTH] = "";
	char m_aUpdateManifestSignatureTmp[IO_MAX_PATH_LENGTH] = "";
	char m_aUpdateInstallerTmp[IO_MAX_PATH_LENGTH] = "";
	char m_aUpdateAssetDirectory[IO_MAX_PATH_LENGTH] = "";
	uint64_t m_UpdateDownloadSession = 0;
	SExClientUpdateRelease m_UpdateRelease;
	uint64_t m_UpdateInfoRevision = 0;
	ex_update::CSourceRegistry m_UpdateSources;
	ex_update::CUpdateRequest m_UpdateMetadataRequest;
	ex_update::CSourceAttempt m_UpdateDownloadAttempt;
	ex_update::CSourceSurvey m_UpdateSurvey;
	struct SPendingUpdateProxy
	{
		std::shared_ptr<ex_update::CSystemProxyJob> m_pJob;
		std::shared_ptr<IHttpRequest> m_pRequest;
		double m_Start;
	};
	std::vector<SPendingUpdateProxy> m_vUpdateProxyRequests;
	ex_update::CProgressDeadline m_UpdateDeadlines[4];
	ex_update::CDownloadSpeedMonitor m_UpdateSpeedMonitor;
	bool m_UpdateSwitchForSpeed = false;
	bool m_UpdatePopupRequested = false;
	bool m_UpdateShutdownRequested = false;
	bool m_UpdateInstallOnExitRequested = false;
	bool m_UpdateInstallerStarted = false;
	bool m_UpdateReady = false;
	bool m_UpdateUseSetup = false;
	bool m_UpdateDownloadDirect = false;
	bool m_UpdateCheckFailed = false;
	bool m_UpdateNetworkError = false;
	bool m_UpdateFailureNoticeShown = false;
	int64_t m_UpdateFailureExitAt = 0;
	int64_t m_UpdateNextCheck = 0;
	char m_aUpdateError[256] = "";

	Regex m_RegexChatIgnore;
	void ApplyRegexChatIgnore(const char *pPattern);

	// Swap倒计时公开接口
	void HandleSwapCountdownMessage(const char *pText, int Dummy);
	bool HasSwapCountdown(int Dummy = -1) const;
	const std::vector<SSwapCountdownState> &GetSwapCountdowns(int Dummy) const;

	// 收藏地图公开接口
	bool IsFavoriteMap(const char *pMapName) const;
	void AddFavoriteMap(const char *pMapName);
	void RemoveFavoriteMap(const char *pMapName);
	void ClearFavoriteMaps();
	const std::set<std::string> &GetFavoriteMaps() const { return m_FavoriteMaps; }

	const char *GetCachedMapCategoryKey(const char *pMapName) const;
	void UpdateMapCategoryCache(const char *pMapName, const char *pCategoryKey);
	const char *GetMapNote(const char *pMapName) const;
	void SetMapNote(const char *pMapName, const char *pNote);
	const ExMapHistory::CMapHistory &GetMapHistory() const { return m_MapHistory; }
	std::vector<ExMapHistory::SMapHistoryRecord> GetMapHistoryRecords(ExMapHistory::EMapHistoryFilter Filter) const { return m_MapHistory.Sorted(Filter); }
	void RemoveMapHistoryRecord(const char *pMapId);
	void ClearFinishedMapHistory();
	void ClearAllMapHistory();
	void TrackLocalSaveLoadCommand(int Conn, const char *pLine);
	bool TryHandleLocalSaveReply(const char *pLine);
	void HandleLocalSaveMessage(const CNetMsg_Sv_Chat *pMsg, int Conn);
	bool IsGoresMapProgressEnabled() const;
	bool HasGoresDistanceField() const;
	int QueryGoresDistanceToFinish(vec2 Pos) const;
	bool ShouldHideGoresGuides(bool ManualGuideVisible = false) const;
	int GetGoresMapProgressClientId(int Dummy = 0) const { return GoresMapProgressClientId(GoresMapProgressSlot(Dummy)); }
	bool HasGoresMapProgress(int Dummy = 0) const;
	float GetGoresMapProgress(int Dummy = 0) const
	{
		return HasGoresMapProgress(Dummy) ? m_aGoresMapProgress[GoresMapProgressSlot(Dummy)] : 0.0f;
	}

	// Focus Mode (Zen Mode)
	bool m_FocusModeStateKnown = false;
	bool m_PrevFocusModeActive = false;
	SExFocusConfigOverrideState m_FocusHudOverrideState;
	SExFocusConfigOverrideState m_FocusNamePlatesOverrideState;
	SExFocusConfigOverrideState m_FocusNamePlatesOwnOverrideState;
	SExFocusConfigOverrideState m_FocusNameplateShowScopeOverrideState;
	SExFocusConfigOverrideState m_FocusNameplateCoordsOverrideState;
	SExFocusConfigOverrideState m_FocusNameplateCoordsOwnOverrideState;
	SExFocusConfigOverrideState m_FocusNameplateCoordXOverrideState;
	SExFocusConfigOverrideState m_FocusNameplateCoordYOverrideState;
	SExFocusConfigOverrideState m_FocusDirectionOverrideState;
	void ApplyFocusModeEffects();

	// Gores 快速输入临时覆盖
	bool m_GoresModeStateKnown = false;
	bool m_PrevGoresModeActive = false;
	bool m_GoresGameModeStateKnown = false;
	bool m_PrevGoresGameMode = false;
	SExFocusConfigOverrideState m_GoresAutoEnableOverride;
	SExFocusConfigOverrideState m_GoresFastInputOverride;
	SExFocusConfigOverrideState m_GoresFastInputOthersOverride;
	SExFocusConfigOverrideState m_GoresDummyHammerOverride;
	void ResetGoresConfigOverrides();
	bool IsFastInputActive() const;
	bool IsFastInputOthersActive() const;
	void ApplyGoresFastInputLink();
};

#endif
