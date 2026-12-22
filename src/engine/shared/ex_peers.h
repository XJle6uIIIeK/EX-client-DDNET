#pragma once

#include <base/hash.h>
#include <base/time.h>
#include <algorithm>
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

struct CTransport
{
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
	Id m_Lobby = 0, m_Call = 0, m_Target = 0;
	int m_Callback = 0;
	int64_t m_NextSearch = 0, m_NextScan = 0, m_Deadline = 0;
	std::vector<Id> m_vUsers;
	enum { ENTER = 504, LIST = 510, CREATED = 513 };
	static constexpr auto TAG = "ex_room_v2";

	bool Allowed(Id User) const
	{
		return Enabled && m_Lobby && std::find(m_vUsers.begin(), m_vUsers.end(), User) != m_vUsers.end();
	}

	void Scan()
	{
		std::vector<Id> vFound;
		if(Enabled && m_Lobby)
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
				Close(m_pNetwork, User);
		m_vUsers.swap(vFound);
	}

	void Drop()
	{
		if(m_Lobby)
			Leave(m_pMatch, m_Lobby);
		m_Lobby = 0;
		Scan();
		m_NextSearch = m_NextScan = 0;
	}

	void Reset()
	{
		m_Server.clear();
		if(m_Editor.empty())
			Drop();
	}

	void Start(Id Call, int Callback)
	{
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
		const bool Current = Enabled && !m_Key.empty() && m_Key == m_RequestKey;
		if(Type == LIST)
		{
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
				m_NextSearch = time_get() + 30 * time_freq();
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

	void Update()
	{
		if(!m_pNetwork)
			return;
		const std::string Context = !Enabled ? "" : !m_Editor.empty() ? "map:" + m_Editor : !m_Server.empty() ? "game:" + m_Server : "";
		if(Context != m_Context || (m_Key.empty() && !Context.empty()))
		{
			Drop();
			m_Context = Context;
			char aHash[SHA256_MAXSTRSIZE];
			sha256_str(sha256(Context.data(), Context.size()), aHash, sizeof(aHash));
			m_Key = Context.empty() ? "" : aHash;
		}
		const auto Now = time_get();
		if(m_Call && Now >= m_Deadline)
			m_Call = 0;
		if(m_Key.empty())
			return;
		if(m_Lobby && Now >= m_NextScan)
		{
			m_NextScan = Now + time_freq();
			if(Count(m_pMatch, m_Lobby) <= 0 || !Matches(m_Lobby))
				Drop();
			else
				Scan();
		}
		if(m_Call || Now < m_NextSearch || (m_Lobby && !m_Editor.empty()))
			return;
		if(!m_Editor.empty() && m_Host)
			Start(Create(m_pMatch, 3, 4), CREATED);
		else
		{
			Filter(m_pMatch, TAG, m_Key.c_str(), 0);
			Distance(m_pMatch, 3);
			Start(Search(m_pMatch), LIST);
		}
	}
};
inline CTransport Transport;
}
