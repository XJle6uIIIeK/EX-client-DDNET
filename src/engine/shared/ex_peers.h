#pragma once

#include <base/hash.h>
#include <base/time.h>
#include <algorithm>
#include <charconv>
#include <functional>
#include <unordered_map>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace ExPeers
{
using Id = uint64_t;
inline int Enabled = 1;
inline int VoiceEnabled = 0;
inline bool Talking = false;
inline bool PushToTalkActive = false;
inline bool VoiceReady = false;
inline char aVoiceDevice[256]{};
inline int64_t MicSignalUntil = 0;
inline int64_t LastVoiceReceived = 0;
inline int64_t LastVoiceSent = 0;
inline int64_t VoiceOutputError = 0;
inline int64_t MicRetry = 0;
inline std::unordered_map<int, int64_t> SpeakingUntil;
inline bool NetworkEnabled() { return Enabled || VoiceEnabled; }

inline std::function<void()> BackgroundEditor;
struct CTransport
{
	CTransport *m_pOther = nullptr;
	CTransport *m_pThird = nullptr;
	bool m_Relay = false;
	bool Active() const { return m_Relay ? !m_Editor.empty() : NetworkEnabled(); }
	void *m_pFriends = nullptr;
	void *m_pNetwork = nullptr;
	void *m_pMatch = nullptr;
	Id m_Self = 0;
	int (*Relationship)(void *, Id) = nullptr;
	bool (*Send)(void *, Id, const void *, uint32_t, int, int) = nullptr;
	bool (*Read)(void *, void *, uint32_t, uint32_t *, Id *, int) = nullptr;
	bool (*Accept)(void *, Id) = nullptr;
	bool (*Close)(void *, Id) = nullptr;
	void (*Filter)(void *, const char *, const char *, int) = nullptr;
	void (*Distance)(void *, int) = nullptr;
	Id (*Search)(void *) = nullptr;
	Id (*ByIndex)(void *, int) = nullptr;
	Id (*Create)(void *, int, int) = nullptr;
	Id (*Join)(void *, Id) = nullptr;
	void (*Leave)(void *, Id) = nullptr;
	bool (*Set)(void *, Id, const char *, const char *) = nullptr;
	const char *(*Get)(void *, Id, const char *) = nullptr;
	int (*Count)(void *, Id) = nullptr;
	Id (*Member)(void *, Id, int) = nullptr;
	Id (*Owner)(void *, Id) = nullptr;
	bool (*Result)(int, Id, void *, int, int, bool *) = nullptr;

	std::string m_Server, m_Editor, m_Key, m_RequestKey, m_Context;
	bool m_Host = false;
	bool m_Browsing = false, m_DirectoryRequest = false;
	int64_t m_NextDirectory = 0, m_DirectoryExpires = 0;
	std::unordered_map<std::string, int> m_Directory;
	int m_PublishedCount = 0;

	static std::string RoomKey(const std::string &Context)
	{
		char aHash[SHA256_MAXSTRSIZE];
		sha256_str(sha256(Context.data(), Context.size()), aHash, sizeof(aHash));
		return aHash;
	}
	Id m_Lobby = 0, m_Call = 0, m_Target = 0;
	int m_Callback = 0;
	int64_t m_InvalidSince = 0;
	int64_t m_NextSearch = 0, m_NextScan = 0, m_Deadline = 0;
	std::vector<Id> m_vUsers;
	enum { ENTER = 504, LIST = 510, CREATED = 513 };
	static constexpr auto TAG = "ex_room_v2";

	bool Allowed(Id User) const
	{
		return Active() && m_Lobby && std::find(m_vUsers.begin(), m_vUsers.end(), User) != m_vUsers.end();
	}

	void Scan()
	{
		std::vector<Id> vFound;
		if(Active() && m_Lobby)
		{
			const int Num = std::min(Count(m_pMatch, m_Lobby), 64);
			for(int i = 0; i < Num; ++i)
			{
				const Id User = Member(m_pMatch, m_Lobby, i);
				if(!User || User == m_Self)
					continue;
				const int Relation = Relationship(m_pFriends, User);
				if(Relation != 1 && Relation != 5 && Relation != 6)
					vFound.push_back(User);
			}
		}
		for(Id User : m_vUsers)
			if(std::find(vFound.begin(), vFound.end(), User) == vFound.end())
				if((!m_pOther || !m_pOther->Allowed(User)) && (!m_pThird || !m_pThird->Allowed(User)))
					Close(m_pNetwork, User);
		m_vUsers.swap(vFound);
	}

	void Drop()
	{
		if(m_Lobby)
			Leave(m_pMatch, m_Lobby);
		m_Lobby = 0;
		m_PublishedCount = 0;
		Scan();
		m_InvalidSince = m_NextSearch = m_NextScan = 0;
	}

	void Reset()
	{
		m_Server.clear();
		if(m_Editor.empty())
			Drop();
	}

	void Start(Id Call, int Callback)
	{
		m_DirectoryRequest = false;
		m_RequestKey = m_Key;
		m_Call = Call;
		m_Callback = Callback;
		m_Deadline = time_get() + 20 * time_freq();
		m_NextSearch = time_get() + 4 * time_freq();
	}

	bool Matches(Id Lobby) const
	{
		const auto *pValue = Get(m_pMatch, Lobby, TAG);
		return pValue && m_Key == pValue;
	}

	void Complete(int Pipe, const void *pData, int Length)
	{
		// SteamAPICallCompleted_t carries the result handle, callback ID and payload size.
		if(!m_Call || !pData || Length < 16)
			return;
		Id Call;
		int Type, Size;
		const auto *p = static_cast<const uint8_t *>(pData);
		std::memcpy(&Call, p, 8);
		std::memcpy(&Type, p + 8, 4);
		std::memcpy(&Size, p + 12, 4);
		if(Call != m_Call || Type != m_Callback)
			return;
		m_Call = 0;
		bool Failed = false;
		alignas(8) uint8_t aData[32]{};
		if(Size < 4 || Size > 32 || !Result(Pipe, Call, aData, Size, Type, &Failed) || Failed)
			return;
		int Value;
		std::memcpy(&Value, aData, 4);
		const bool Current = Active() && !m_Key.empty() && m_Key == m_RequestKey;
		if(Type == LIST)
		{
			if(m_DirectoryRequest)
			{
				if(!Active() || !m_Editor.empty())
					return;
				m_Directory.clear();
				for(int i = 0; i < std::min(Value, 50); ++i)
				{
					const Id Found = ByIndex(m_pMatch, i);
					const char *pHash = Found ? Get(m_pMatch, Found, TAG) : nullptr;
					if(!pHash || std::strlen(pHash) != 64)
						continue;
					const std::string Hash(pHash);
					const char *pCount = Get(m_pMatch, Found, "ex_players");
					if(!pCount)
						continue;
					int Players = 0;
					const auto Parsed = std::from_chars(pCount, pCount + std::strlen(pCount), Players);
					if(Parsed.ec == std::errc{} && !*Parsed.ptr && Players > 0 && Players <= 64)
						m_Directory[Hash] = std::max(m_Directory[Hash], Players);
				}
				m_DirectoryExpires = time_get() + 45 * time_freq();
				return;
			}
			if(!Current)
				return;
			Id Best = m_Lobby;
			for(int i = 0; i < std::min(Value, 50); ++i)
			{
				const Id Found = ByIndex(m_pMatch, i);
				if(Found && (!Best || Found < Best) && Matches(Found))
					Best = Found;
			}
			if(Best && Best != m_Lobby)
			{
				m_Target = Best;
				Start(Join(m_pMatch, Best), ENTER);
			}
			else if(!Best && m_Editor.empty())
				Start(Create(m_pMatch, 3, 64), CREATED);
			else if(m_Lobby)
				m_NextSearch = time_get() + (m_vUsers.empty() ? 6 : 30) * time_freq();
			return;
		}

		Id Lobby = 0;
		if(Type == CREATED && Size >= 12 && Value == 1)
			std::memcpy(&Lobby, aData + Size - 8, 8);
		if(Type == ENTER && Size >= 20)
		{
			std::memcpy(&Value, aData + 16, 4);
			if(Value == 1)
				std::memcpy(&Lobby, aData, 8);
		}
		if(!Lobby)
			return;
		if(!Current || (Type == CREATED ? !Set(m_pMatch, Lobby, TAG, m_Key.c_str()) : Lobby != m_Target || !Matches(Lobby)))
		{
			Leave(m_pMatch, Lobby);
			return;
		}
		Drop();
		m_Lobby = Lobby;
		m_NextSearch = time_get() + 10 * time_freq();
		Scan();
	}

	void Update(const std::string &PrivateRoom = {})
	{
		if(!m_pNetwork)
			return;
		const std::string Context = !Active() ? "" : !m_Editor.empty() ? (m_Relay ? "relay:" : "map:") + m_Editor : m_Server.empty() ? "" : PrivateRoom.empty() ? "game:" + m_Server : PrivateRoom;
		if(Context != m_Context || (m_Key.empty() && !Context.empty()))
		{
			Drop();
			m_Context = Context;
			m_Key = Context.empty() ? "" : RoomKey(Context);
		}
		const auto Now = time_get();
		if(m_Call && Now >= m_Deadline)
			m_Call = 0;
		if(!Active() || Now >= m_DirectoryExpires)
			m_Directory.clear();
		// Steam allows one lobby list request at a time. Joining takes priority.
		const bool OtherSearching = (m_pOther && m_pOther->m_Call && m_pOther->m_Callback == LIST) ||
			(m_pThird && m_pThird->m_Call && m_pThird->m_Callback == LIST);
		if(!OtherSearching && !m_Call && Active() && m_Browsing && m_Editor.empty() && Now >= m_NextDirectory &&
			(m_Key.empty() || (m_Lobby && Now < m_NextSearch)))
		{
			Filter(m_pMatch, "ex_game_v1", "1", 0);
			Distance(m_pMatch, 3);
			const auto Next = m_NextSearch;
			Start(Search(m_pMatch), LIST);
			m_NextSearch = Next;
			m_DirectoryRequest = true;
			m_NextDirectory = Now + 15 * time_freq();
		}
		if(m_Key.empty())
			return;
		if(m_Lobby && Now >= m_NextScan)
		{
			m_NextScan = Now + time_freq();
			// Metadata may survive a disconnect even after Steam removed us.
			bool MemberHere = false;
			const int NumMembers = std::min(Count(m_pMatch, m_Lobby), 64);
			for(int i = 0; i < NumMembers && !MemberHere; ++i)
				MemberHere = Member(m_pMatch, m_Lobby, i) == m_Self;
			if(!MemberHere || !Matches(m_Lobby))
			{
				if(!m_InvalidSince)
					m_InvalidSince = Now;
				if(Now - m_InvalidSince >= (m_Editor.empty() ? 3 : 12) * time_freq())
					Drop();
			}
			else
			{
				m_InvalidSince = 0;
				Scan();
				if(m_Editor.empty() && Owner(m_pMatch, m_Lobby) == m_Self)
				{
					const int Players = Count(m_pMatch, m_Lobby);
					if(Players > 0 && Players != m_PublishedCount &&
						Set(m_pMatch, m_Lobby, "ex_players", std::to_string(Players).c_str()) &&
						Set(m_pMatch, m_Lobby, "ex_game_v1", "1"))
						m_PublishedCount = Players;
				}
			}
		}
		// If we lost the lobby, replace any pending directory scan with the room search.
		if(m_Call && m_DirectoryRequest && !m_Lobby)
			m_Call = 0;
		if(OtherSearching || m_Call || Now < m_NextSearch || (m_Lobby && !m_Editor.empty()))
			return;
		if(!m_Editor.empty() && m_Host)
			Start(Create(m_pMatch, 3, m_Relay ? 16 : 4), CREATED);
		else
		{
			Filter(m_pMatch, TAG, m_Key.c_str(), 0);
			Distance(m_pMatch, 3);
			Start(Search(m_pMatch), LIST);
		}
	}
};
inline CTransport Transport, EditorTransport, RelayTransport;
}
