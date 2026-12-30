#include <base/os.h>
#include "steam_client_path.h"
#include "steam_probe.h"
#include "steam_startup.h"

#include <base/fs.h>
#include <base/system.h>

#include <engine/shared/config.h>
#include <engine/steam.h>
#include <engine/shared/ex_peers.h>
#include <cstring>

#include <game/version.h>

#include <steam/steam_api_flat.h>

#if defined(CONF_FAMILY_WINDOWS)
#include <base/windows.h>

#include <windows.h>

#include <shellapi.h>
#include <iphlpapi.h>
#if defined(_MSC_VER)
#pragma comment(lib, "iphlpapi.lib")
#endif

#include <cfenv>
#elif defined(CONF_PLATFORM_MACOS)
#include <base/os.h>
#elif defined(CONF_FAMILY_UNIX) && !defined(CONF_PLATFORM_ANDROID) && !defined(CONF_PLATFORM_EMSCRIPTEN)
#include <base/thread.h>

#include <sys/wait.h>

#include <cerrno>
#include <future>
#endif

namespace
{

	// Unix argv 拆分：引号内不拆词、引号本身去掉；没有引号语法的参数按空白切。
	std::vector<std::string> SplitSteamLaunchArguments(const char *pArguments)
	{
		std::vector<std::string> vArguments;
		if(pArguments == nullptr)
			return vArguments;
		std::string Current;
		char Quote = '\0';
		bool InToken = false;
		for(const char *pCursor = pArguments; *pCursor != '\0'; ++pCursor)
		{
			const char Ch = *pCursor;
			if(Quote != '\0')
			{
				if(Ch == Quote)
					Quote = '\0';
				else
					Current += Ch;
				continue;
			}
			if(Ch == '"' || Ch == '\'')
			{
				Quote = Ch;
				InToken = true;
			}
			else if(Ch == ' ' || Ch == '\t')
			{
				if(InToken)
				{
					vArguments.push_back(std::move(Current));
					Current.clear();
					InToken = false;
				}
			}
			else
			{
				Current += Ch;
				InToken = true;
			}
		}
		if(InToken)
			vArguments.push_back(std::move(Current));
		return vArguments;
	}

#if defined(CONF_FAMILY_WINDOWS)
	bool LaunchSteamWindows(const char *pPath, const char *pArguments)
	{
		const std::wstring WidePath = windows_utf8_to_wide(pPath);
		std::wstring WideParameters = windows_utf8_to_wide(pArguments != nullptr ? pArguments : "");
		if(!WideParameters.empty())
			WideParameters += L" ";
		WideParameters += L"-silent";
		SHELLEXECUTEINFOW Info = {};
		Info.cbSize = sizeof(Info);
		Info.lpVerb = L"open";
		Info.lpFile = WidePath.c_str();
		Info.lpParameters = WideParameters.c_str();
		Info.nShow = SW_SHOWMINNOACTIVE;
		// Steam 可能复用已启动的实例。这里只需要 shell 的启动结果。
		std::fenv_t Environment;
		const bool RestoreEnvironment = std::fegetenv(&Environment) == 0;
		const bool Launched = ShellExecuteExW(&Info) != 0;
		if(RestoreEnvironment)
			std::fesetenv(&Environment);
		return Launched;
	}
#elif defined(CONF_FAMILY_UNIX) && !defined(CONF_PLATFORM_ANDROID) && !defined(CONF_PLATFORM_MACOS) && !defined(CONF_PLATFORM_EMSCRIPTEN)
	bool LaunchSteamUnix(const char *pPath, const char *pArguments)
	{
		// 在启动前准备回收者，否则线程创建失败后就没有人等待子进程退出。
		std::promise<PROCESS> Launch;
		auto pResult = std::make_unique<std::future<PROCESS>>(Launch.get_future());
		void *pReaper = thread_try_init([](void *pUser) {
			const std::unique_ptr<std::future<PROCESS>> pChildResult(static_cast<std::future<PROCESS> *>(pUser));
			const PROCESS Child = pChildResult->get();
			if(Child == INVALID_PROCESS)
				return;
			while(true)
			{
				int Status;
				const pid_t Waited = waitpid(Child, &Status, 0);
				if(Waited == Child && (WIFEXITED(Status) || WIFSIGNALED(Status)))
					return;
				if(Waited < 0 && errno != EINTR)
					return;
			}
		},
			pResult.get(), "steam launch reaper");
		if(!pReaper)
			return false;
		pResult.release();
		thread_detach(pReaper);

		std::vector<std::string> vArguments = SplitSteamLaunchArguments(pArguments);
		vArguments.emplace_back("-silent");
		std::vector<const char *> apArguments;
		apArguments.reserve(vArguments.size());
		for(const std::string &Argument : vArguments)
			apArguments.push_back(Argument.c_str());
		const PROCESS Child = shell_execute(pPath, EShellExecuteWindowState::BACKGROUND, apArguments.data(), (int)apArguments.size());
		Launch.set_value(Child);
		return Child != INVALID_PROCESS;
	}
#endif

	const char *SteamSourceName(ESteamClientSource Source)
	{
		switch(Source)
		{
		case ESteamClientSource::NOT_FOUND: return "not found";
		case ESteamClientSource::MANUAL: return "manual path";
		case ESteamClientSource::REGISTRY: return "registry";
		case ESteamClientSource::RUNNING_PROCESS: return "running process";
		case ESteamClientSource::COMMON_DIRECTORY: return "common directory";
		case ESteamClientSource::ENVIRONMENT_PATH: return "PATH";
		case ESteamClientSource::PLATFORM_DIRECTORY: return "platform directory";
		}
		return "unknown";
	}

	// A host may use localhost while guests connect to the host's LAN address.
	// Resolve only the matchmaking key. Never replace the real connection address.
	std::string LocalRoom(const NETADDR &ServerAddr, const char *pMapName)
	{
		if(!net_addr_is_local(&ServerAddr))
			return {};
		NETADDR RoomAddr = ServerAddr;
#if defined(CONF_FAMILY_WINDOWS)
		const unsigned char aLoopback[16] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
		if(((ServerAddr.type & NETTYPE_IPV4) && ServerAddr.ip[0] == 127) ||
			((ServerAddr.type & NETTYPE_IPV6) && !std::memcmp(ServerAddr.ip, aLoopback, sizeof(aLoopback))))
		{
			ULONG Size = 0;
			if(GetAdaptersInfo(nullptr, &Size) == ERROR_BUFFER_OVERFLOW && Size <= 1024 * 1024)
			{
				std::vector<IP_ADAPTER_INFO> vAdapters((Size + sizeof(IP_ADAPTER_INFO) - 1) / sizeof(IP_ADAPTER_INFO));
				if(GetAdaptersInfo(vAdapters.data(), &Size) == ERROR_SUCCESS)
				{
					for(auto *pAdapter = vAdapters.data(); pAdapter; pAdapter = pAdapter->Next)
					{
						NETADDR Candidate;
						if(net_addr_from_str(&Candidate, pAdapter->IpAddressList.IpAddress.String) != 0 ||
							!(Candidate.type & NETTYPE_IPV4) || Candidate.ip[0] == 127 || !net_addr_is_local(&Candidate))
							continue;
						RoomAddr = Candidate;
						RoomAddr.port = ServerAddr.port;
						if(str_comp(pAdapter->GatewayList.IpAddress.String, "0.0.0.0") != 0)
							break;
					}
				}
			}
		}
#endif
		char aAddress[NETADDR_MAXSTRSIZE];
		net_addr_str(&RoomAddr, aAddress, sizeof(aAddress), true);
		return std::string("lan:") + aAddress + "/" + pMapName;
	}

	class CSteam : public ISteam
	{
		std::string m_PrivateRoom;
		HSteamPipe m_SteamPipe;
		ISteamApps *m_pSteamApps;
		ISteamFriends *m_pSteamFriends;
		char m_aPlayerName[16];
		bool m_GotConnectAddr;
		NETADDR m_ConnectAddr;

		void SetClientPresence()
		{
			SteamAPI_ISteamFriends_SetRichPresence(m_pSteamFriends, "status", CLIENT_NAME);
			SteamAPI_ISteamFriends_SetRichPresence(m_pSteamFriends, "steam_display", "#Status");
		}
		void ResetClientPresence()
		{
			SteamAPI_ISteamFriends_ClearRichPresence(m_pSteamFriends);
			SetClientPresence();
		}

		int64_t m_NextBind = 0;
		void BindPeers()
		{
			m_NextBind = time_get() + 5 * time_freq();
#if defined(CONF_FAMILY_WINDOWS)
			// Bind only the flat interfaces exported by the loaded Steam runtime.
			auto Module = GetModuleHandleW(L"steam_api.dll");
			if(!Module)
				Module = GetModuleHandleW(L"steam_api64.dll");
			if(Module)
			{
				auto &T = ExPeers::Transport;
				T.m_pFriends = m_pSteamFriends;
				auto Network = reinterpret_cast<void *(*)()>(GetProcAddress(Module, "SteamAPI_SteamNetworking_v006"));
				auto Match = reinterpret_cast<void *(*)()>(GetProcAddress(Module, "SteamAPI_SteamMatchmaking_v009"));
				auto User = reinterpret_cast<void *(*)()>(GetProcAddress(Module, "SteamAPI_SteamUser_v021"));
				auto GetId = reinterpret_cast<ExPeers::Id (*)(void *)>(GetProcAddress(Module, "SteamAPI_ISteamUser_GetSteamID"));
				T.m_pMatch = Match ? Match() : nullptr;
				auto *pUser = User ? User() : nullptr;
				T.m_Self = pUser && GetId ? GetId(pUser) : 0;
				T.Filter = reinterpret_cast<decltype(T.Filter)>(GetProcAddress(Module, "SteamAPI_ISteamMatchmaking_AddRequestLobbyListStringFilter"));
				T.Distance = reinterpret_cast<decltype(T.Distance)>(GetProcAddress(Module, "SteamAPI_ISteamMatchmaking_AddRequestLobbyListDistanceFilter"));
				T.Search = reinterpret_cast<decltype(T.Search)>(GetProcAddress(Module, "SteamAPI_ISteamMatchmaking_RequestLobbyList"));
				T.ByIndex = reinterpret_cast<decltype(T.ByIndex)>(GetProcAddress(Module, "SteamAPI_ISteamMatchmaking_GetLobbyByIndex"));
				T.Create = reinterpret_cast<decltype(T.Create)>(GetProcAddress(Module, "SteamAPI_ISteamMatchmaking_CreateLobby"));
				T.Join = reinterpret_cast<decltype(T.Join)>(GetProcAddress(Module, "SteamAPI_ISteamMatchmaking_JoinLobby"));
				T.Leave = reinterpret_cast<decltype(T.Leave)>(GetProcAddress(Module, "SteamAPI_ISteamMatchmaking_LeaveLobby"));
				T.Set = reinterpret_cast<decltype(T.Set)>(GetProcAddress(Module, "SteamAPI_ISteamMatchmaking_SetLobbyData"));
				T.Get = reinterpret_cast<decltype(T.Get)>(GetProcAddress(Module, "SteamAPI_ISteamMatchmaking_GetLobbyData"));
				T.Count = reinterpret_cast<decltype(T.Count)>(GetProcAddress(Module, "SteamAPI_ISteamMatchmaking_GetNumLobbyMembers"));
				T.Member = reinterpret_cast<decltype(T.Member)>(GetProcAddress(Module, "SteamAPI_ISteamMatchmaking_GetLobbyMemberByIndex"));
				T.Owner = reinterpret_cast<decltype(T.Owner)>(GetProcAddress(Module, "SteamAPI_ISteamMatchmaking_GetLobbyOwner"));
				T.Result = reinterpret_cast<decltype(T.Result)>(GetProcAddress(Module, "SteamAPI_ManualDispatch_GetAPICallResult"));
				T.Relationship = reinterpret_cast<decltype(T.Relationship)>(GetProcAddress(Module, "SteamAPI_ISteamFriends_GetFriendRelationship"));
				T.Send = reinterpret_cast<decltype(T.Send)>(GetProcAddress(Module, "SteamAPI_ISteamNetworking_SendP2PPacket"));
				T.Read = reinterpret_cast<decltype(T.Read)>(GetProcAddress(Module, "SteamAPI_ISteamNetworking_ReadP2PPacket"));
				T.Accept = reinterpret_cast<decltype(T.Accept)>(GetProcAddress(Module, "SteamAPI_ISteamNetworking_AcceptP2PSessionWithUser"));
				T.Close = reinterpret_cast<decltype(T.Close)>(GetProcAddress(Module, "SteamAPI_ISteamNetworking_CloseP2PSessionWithUser"));
				if(Network && T.m_pFriends && T.m_Self && T.m_pMatch && T.Relationship && T.Send && T.Read && T.Accept && T.Close &&
					T.Filter && T.Distance && T.Search && T.ByIndex && T.Create && T.Join && T.Leave && T.Set &&
					T.Get && T.Count && T.Member && T.Owner && T.Result)
					T.m_pNetwork = Network();
				if(!T.m_pNetwork)
				{
					if(g_Config.m_Debug)
						dbg_msg("steam", "P2P pending: user=%d matchmaking=%d networking=%d", T.m_Self != 0, T.m_pMatch != nullptr, Network != nullptr);
					return;
				}
				ExPeers::EditorTransport = T;
				ExPeers::EditorTransport.m_Server.clear();
				auto &Relay = ExPeers::RelayTransport;
				Relay = T;
				Relay.m_Server.clear();
				Relay.m_Browsing = false;
				Relay.m_Relay = true;
				Relay.m_pOther = &T;
				Relay.m_pThird = &ExPeers::EditorTransport;
				T.m_pThird = ExPeers::EditorTransport.m_pThird = &Relay;
				T.m_pOther = &ExPeers::EditorTransport;
				ExPeers::EditorTransport.m_pOther = &T;
			}
#endif
			dbg_msg("steam", "P2P interfaces %s", ExPeers::Transport.m_pNetwork ? "ready" : "unavailable");
		}

	public:
		CSteam()
		{
			SteamAPI_ManualDispatch_Init();
			m_SteamPipe = SteamAPI_GetHSteamPipe();
			m_pSteamApps = SteamAPI_SteamApps_v008();
			m_pSteamFriends = SteamAPI_SteamFriends_v017();

			BindPeers();
			ReadLaunchCommandLine();
			str_copy(m_aPlayerName, SteamAPI_ISteamFriends_GetPersonaName(m_pSteamFriends));
			ResetClientPresence();
		}
		~CSteam() override
		{
			ExPeers::RelayTransport.Drop();
			ExPeers::RelayTransport = {};
			ExPeers::EditorTransport.Drop();
			ExPeers::EditorTransport = {};
			ExPeers::Transport.Drop();
			ExPeers::Transport = {};
			SteamAPI_Shutdown();
		}

		void ParseConnectString(const char *pConnect)
		{
			if(pConnect[0])
			{
				NETADDR Connect;
				if(net_host_lookup(pConnect, &Connect, NETTYPE_ALL) == 0)
				{
					m_ConnectAddr = Connect;
					m_GotConnectAddr = true;
				}
				else
				{
					dbg_msg("steam", "got unparsable connect string: '%s'", pConnect);
				}
			}
		}

		void ReadLaunchCommandLine()
		{
			char aConnect[NETADDR_MAXSTRSIZE];
			int ConnectSize = SteamAPI_ISteamApps_GetLaunchCommandLine(m_pSteamApps, aConnect, sizeof(aConnect));
			if(ConnectSize >= NETADDR_MAXSTRSIZE)
			{
				ConnectSize = NETADDR_MAXSTRSIZE - 1;
			}
			aConnect[ConnectSize] = 0;
			m_GotConnectAddr = false;
			ParseConnectString(aConnect);
		}

		void OnGameRichPresenceJoinRequested(GameRichPresenceJoinRequested_t *pEvent)
		{
			ParseConnectString(pEvent->m_aRGCHConnect);
		}

		const char *GetPlayerName() override
		{
			return m_aPlayerName;
		}

		const NETADDR *GetConnectAddress() override
		{
			if(m_GotConnectAddr)
			{
				return &m_ConnectAddr;
			}
			else
			{
				return nullptr;
			}
		}
		void ClearConnectAddress() override
		{
			m_GotConnectAddr = false;
		}

		void Update() override
		{
			if(!ExPeers::Transport.m_pNetwork && time_get() >= m_NextBind && ExPeers::NetworkEnabled())
				BindPeers();
			ExPeers::RelayTransport.Update();
			ExPeers::EditorTransport.Update();
			ExPeers::Transport.Update(m_PrivateRoom);
			const auto PreviousLobby = ExPeers::Transport.m_Lobby;
			SteamAPI_ManualDispatch_RunFrame(m_SteamPipe);
			CallbackMsg_t Callback;
			while(SteamAPI_ManualDispatch_GetNextCallback(m_SteamPipe, &Callback))
			{
				switch(Callback.m_iCallback)
				{
				case 703: // SteamAPICallCompleted_t
					ExPeers::RelayTransport.Complete(m_SteamPipe, Callback.m_pubParam, Callback.m_cubParam);
					ExPeers::EditorTransport.Complete(m_SteamPipe, Callback.m_pubParam, Callback.m_cubParam);
					ExPeers::Transport.Complete(m_SteamPipe, Callback.m_pubParam, Callback.m_cubParam);
					break;
				case 1202: // P2PSessionRequest_t
				{
					ExPeers::Id User = 0;
					if(Callback.m_pubParam && Callback.m_cubParam >= (int)sizeof(User))
						std::memcpy(&User, Callback.m_pubParam, sizeof(User));
					auto &T = ExPeers::Transport;
					if(User && T.m_Lobby && !T.Allowed(User))
						T.Scan();
					auto &Editor = ExPeers::EditorTransport;
					if(User && Editor.m_Lobby && !Editor.Allowed(User))
						Editor.Scan();
					auto &Relay = ExPeers::RelayTransport;
					if(User && Relay.m_Lobby && !Relay.Allowed(User))
						Relay.Scan();
					if(User && (T.Allowed(User) || Editor.Allowed(User) || Relay.Allowed(User)))
						T.Accept(T.m_pNetwork, User);
					break;
				}
				case NewUrlLaunchParameters_t::k_iCallback:
					ReadLaunchCommandLine();
					break;
				case GameRichPresenceJoinRequested_t::k_iCallback:
					OnGameRichPresenceJoinRequested((GameRichPresenceJoinRequested_t *)Callback.m_pubParam);
					break;
				default:
					if(g_Config.m_Debug)
					{
						dbg_msg("steam/dbg", "unhandled callback id=%d", Callback.m_iCallback);
					}
				}
				SteamAPI_ManualDispatch_FreeLastCallback(m_SteamPipe);
			}
			if(!m_PrivateRoom.empty() && ExPeers::Transport.m_Lobby && PreviousLobby != ExPeers::Transport.m_Lobby)
				dbg_msg("steam", "LAN sync lobby joined");
		}
		void ClearGameInfo() override
		{
			ExPeers::Transport.Reset();
			m_PrivateRoom.clear();
			ResetClientPresence();
		}
		void SetGameInfo(const NETADDR &ServerAddr, const char *pMapName, bool AnnounceAddr) override
		{
			char aServerAddr[NETADDR_MAXSTRSIZE];
			net_addr_str(&ServerAddr, aServerAddr, sizeof(aServerAddr), true);
			auto &T = ExPeers::Transport;
			if(T.m_Server != aServerAddr)
				T.Reset();
			T.m_Server = aServerAddr;
			m_PrivateRoom = LocalRoom(ServerAddr, pMapName);
			if(!m_PrivateRoom.empty() && ExPeers::NetworkEnabled())
				dbg_msg("steam", "LAN sync ready for matchmaking");
			if(!AnnounceAddr || !m_PrivateRoom.empty())
				ResetClientPresence();
			else
			{
				SteamAPI_ISteamFriends_SetRichPresence(m_pSteamFriends, "connect", aServerAddr);
				SteamAPI_ISteamFriends_SetRichPresence(m_pSteamFriends, "steam_player_group", aServerAddr);
			}

			SteamAPI_ISteamFriends_SetRichPresence(m_pSteamFriends, "map", pMapName);
			SetClientPresence();
		}
	};

	class CSteamConnection : public ISteam
	{
		std::unique_ptr<ISteam> m_pSteam;
		int64_t m_NextAttempt = 0;
		NETADDR m_Server{};
		std::string m_Map;
		bool m_HasServer = false;
		bool m_Announce = false;

		void TryConnect()
		{
			const bool First = m_NextAttempt == 0;
			m_NextAttempt = time_get() + 5 * time_freq();
			std::unique_ptr<ISteam> pEmpty;
			m_pSteam = steam_startup::Create(pEmpty, [] { return SteamAPI_Init(); }, [] { return std::make_unique<CSteam>(); }, []() noexcept { SteamAPI_Shutdown(); });
			if(!m_pSteam)
			{
				if(First)
					dbg_msg("steam", "Steam unavailable, retrying in 5 seconds");
				return;
			}
			if(!First)
			{
				dbg_msg("steam", "Steam connection restored");
				m_pSteam->ClearConnectAddress();
			}
			if(m_HasServer)
				m_pSteam->SetGameInfo(m_Server, m_Map.c_str(), m_Announce);
		}

	public:
		CSteamConnection() { TryConnect(); }
		const char *GetPlayerName() override { return m_pSteam ? m_pSteam->GetPlayerName() : nullptr; }
		const NETADDR *GetConnectAddress() override { return m_pSteam ? m_pSteam->GetConnectAddress() : nullptr; }
		void ClearConnectAddress() override
		{
			if(m_pSteam)
				m_pSteam->ClearConnectAddress();
		}
		void Update() override
		{
			if(!m_pSteam && time_get() >= m_NextAttempt && ExPeers::NetworkEnabled())
				TryConnect();
			if(m_pSteam)
				m_pSteam->Update();
		}
		void ClearGameInfo() override
		{
			m_HasServer = false;
			m_Map.clear();
			if(m_pSteam)
				m_pSteam->ClearGameInfo();
		}
		void SetGameInfo(const NETADDR &ServerAddr, const char *pMapName, bool AnnounceAddr) override
		{
			m_Server = ServerAddr;
			m_Map = pMapName;
			m_Announce = AnnounceAddr;
			m_HasServer = true;
			if(m_pSteam)
				m_pSteam->SetGameInfo(ServerAddr, pMapName, AnnounceAddr);
		}
	};

} // namespace

#if defined(CONF_FAMILY_UNIX)
namespace
{
	// Unix 智能识别：标准安装脚本位置与常见二进制路径。
	bool SteamFindClientUnix(char *pBuffer, int BufferSize)
	{
#if defined(CONF_PLATFORM_MACOS)
		return steam_path::Accept("/Applications/Steam.app", pBuffer, BufferSize, fs_is_dir);
#else
		const char *apSystemCandidates[] = {"/usr/bin/steam", "/usr/local/bin/steam"};
		for(const char *pCandidate : apSystemCandidates)
		{
			if(steam_path::Accept(pCandidate, pBuffer, BufferSize, fs_is_file))
				return true;
		}
		const char *pHome = getenv("HOME");
		if(pHome == nullptr || pHome[0] == '\0')
			return false;
		const char *apHomeCandidates[] = {
			"/.steam/steam/steam.sh",
			"/.steam/root/steam.sh",
			"/.local/share/Steam/steam.sh",
		};
		for(const char *pCandidate : apHomeCandidates)
		{
			const auto Path = steam_path::Join(pHome, pCandidate);
			if(Path && steam_path::Accept(Path->data(), pBuffer, BufferSize, fs_is_file))
				return true;
		}
		return false;
#endif
	}
} // namespace
#endif

bool SteamFindClient(char *pBuffer, int BufferSize, ESteamClientSource *pSource, const char *pManualPath, std::string *pLaunchArguments)
{
	if(pLaunchArguments != nullptr)
		pLaunchArguments->clear();
	if(pSource != nullptr)
		*pSource = ESteamClientSource::NOT_FOUND;
	if(pBuffer == nullptr || BufferSize <= 0)
		return false;
	pBuffer[0] = '\0';
#if defined(CONF_PLATFORM_ANDROID)
	return false;
#else
	bool ManualFound = false;
	SSteamManualLaunch ManualLaunch;
#if defined(CONF_FAMILY_WINDOWS)
	ManualFound = SteamProbeValidateManualPath(pManualPath, pBuffer, BufferSize);
	if(ManualFound)
		ManualLaunch = ParseSteamManualLaunch(pManualPath, ESteamClientPlatform::WINDOWS);
#else
#if defined(CONF_PLATFORM_MACOS)
	ManualLaunch = ParseSteamManualLaunch(pManualPath, ESteamClientPlatform::MACOS);
	ManualFound = steam_path::Accept(ManualLaunch.m_Path.c_str(), pBuffer, BufferSize, fs_is_dir);
#else
	ManualLaunch = ParseSteamManualLaunch(pManualPath, ESteamClientPlatform::UNIX);
	ManualFound = steam_path::Accept(ManualLaunch.m_Path.c_str(), pBuffer, BufferSize, fs_is_file);
#endif
#endif
	if(ManualFound)
	{
		if(pSource != nullptr)
			*pSource = ESteamClientSource::MANUAL;
		if(pLaunchArguments != nullptr)
			*pLaunchArguments = ManualLaunch.m_Arguments;
		return true;
	}
#if defined(CONF_FAMILY_WINDOWS)
	return SteamProbeFindClientWindows(pBuffer, BufferSize, pSource);
#else
	const bool Found = SteamFindClientUnix(pBuffer, BufferSize);
	if(Found && pSource != nullptr)
		*pSource = ESteamClientSource::PLATFORM_DIRECTORY;
	return Found;
#endif
#endif
}

SSteamClientInfo SteamInspectClient(const char *pManualPath)
{
	SSteamClientInfo Info;
	SteamFindClient(Info.m_aPath, sizeof(Info.m_aPath), &Info.m_Source, pManualPath);
	Info.m_ManualPathRejected = pManualPath != nullptr && pManualPath[0] != '\0' && Info.m_Source != ESteamClientSource::MANUAL;
#if defined(CONF_FAMILY_WINDOWS)
	char aRunningPath[1024];
	Info.m_Running = SteamProbePathFromRunningProcess(aRunningPath, sizeof(aRunningPath));
	Info.m_RunningKnown = true;
#endif
	dbg_msg("steam", "detection: source=%s, path='%s', manual_rejected=%d", SteamSourceName(Info.m_Source), Info.m_aPath, Info.m_ManualPathRejected);
	return Info;
}

bool SteamOpenClient()
{
#if defined(CONF_PLATFORM_ANDROID)
	return false;
#else
	return os_open_link("steam://open/main") != 0;
#endif
}

ISteam *CreateSteam()
{
	return new CSteamConnection();
}
