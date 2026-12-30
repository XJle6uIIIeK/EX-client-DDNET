#pragma once

#include <base/secure.h>
#include <base/system.h>
#include <engine/client.h>
#include <engine/shared/ex_peers.h>
#include <array>
#include <memory>

// One socket per remote tee keeps DDNet transport state and tokens independent.
class CSteamGame
{
	using Id = ExPeers::Id;
	static constexpr int CHANNEL = 18471;
	static constexpr int CODE_SIZE = 12;
	static constexpr int HEADER = CODE_SIZE + 1;
	static constexpr int MAX_PACKET = 1400;
	static constexpr const char *ALPHABET = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";

	struct CLink
	{
		std::unique_ptr<NETSOCKET_INTERNAL, decltype(&net_udp_close)> m_pSocket{nullptr, net_udp_close};
		std::array<NETADDR, 2> m_aLocal{};
		int64_t m_LastPacket = 0;
	};

	std::unordered_map<Id, std::array<CLink, 2>> m_Peers;
	CLink m_Guest;
	Id m_Owner = 0;
	int64_t m_Started = 0;
	int64_t m_OfflineSince = 0;
	unsigned short m_Port = 0;
	bool m_Connected = false;
	std::string m_Code;

	static NETADDR Local(unsigned short Port, unsigned char Last = 1)
	{
		return NETADDR{NETTYPE_IPV4, {127, 0, 0, Last}, Port};
	}

	void Send(Id User, unsigned Slot, const unsigned char *pData, int Size)
	{
		auto &T = ExPeers::RelayTransport;
		if(Size <= 0 || Size > MAX_PACKET)
			return;
		unsigned char aPacket[HEADER + MAX_PACKET];
		std::memcpy(aPacket, m_Code.data(), CODE_SIZE);
		aPacket[CODE_SIZE] = (unsigned char)Slot;
		std::memcpy(aPacket + HEADER, pData, Size);
		// Steam's legacy unreliable datagrams are limited to 1200 bytes.
		T.Send(T.m_pNetwork, User, aPacket, HEADER + Size, HEADER + Size > 1200 ? 2 : 0, CHANNEL);
	}

	void Pump()
	{
		auto &T = ExPeers::RelayTransport;
		const int64_t Now = time_get();
		const NETADDR Server = Local(m_Port);
		for(int i = 0; i < 512; ++i)
		{
			unsigned char aPacket[HEADER + MAX_PACKET];
			uint32_t Size = 0;
			Id User = 0;
			if(!T.Read(T.m_pNetwork, aPacket, sizeof(aPacket), &Size, &User, CHANNEL))
				break;
			if(!T.Allowed(User) || Size <= HEADER || Size > sizeof(aPacket) ||
				std::memcmp(aPacket, m_Code.data(), CODE_SIZE) || aPacket[CODE_SIZE] > 1)
				continue;
			const unsigned Slot = aPacket[CODE_SIZE];
			if(m_Host)
			{
				auto &Link = m_Peers[User][Slot];
				if(!Link.m_pSocket)
				{
					// Use distinct loopback addresses for DDNet's per-IP limits.
					for(int Ip = 2; Ip <= 254; ++Ip)
					{
						const NETADDR Bind = Local(0, (unsigned char)Ip);
						if(std::any_of(m_Peers.begin(), m_Peers.end(), [&](const auto &Entry) {
							return Entry.first != User && (Entry.second[0].m_aLocal[0].ip[3] == Ip || Entry.second[1].m_aLocal[0].ip[3] == Ip);
						}))
							continue;
						Link.m_pSocket.reset(net_udp_create(Bind));
						if(!Link.m_pSocket)
							break;
						Link.m_aLocal[0] = Bind;
						break;
					}
				}
				Link.m_LastPacket = Now;
				if(Link.m_pSocket)
					net_udp_send(Link.m_pSocket.get(), &Server, aPacket + HEADER, Size - HEADER);
			}
			else if(User == m_Owner && m_Guest.m_aLocal[Slot].port)
				net_udp_send(m_Guest.m_pSocket.get(), &m_Guest.m_aLocal[Slot], aPacket + HEADER, Size - HEADER);
		}
		if(m_Host)
		{
			for(auto It = m_Peers.begin(); It != m_Peers.end();)
			{
				auto &Links = It->second;
				if(!T.Allowed(It->first) || Now - std::max(Links[0].m_LastPacket, Links[1].m_LastPacket) > 30 * time_freq())
				{
					It = m_Peers.erase(It);
					continue;
				}
				for(unsigned Slot = 0; Slot < 2; ++Slot)
				{
					auto &Link = Links[Slot];
					for(int i = 0; Link.m_pSocket && i < 128; ++i)
					{
						NETADDR From{};
						unsigned char *pData;
						const int Size = net_udp_recv(Link.m_pSocket.get(), &From, &pData);
						if(Size <= 0)
							break;
						if(From == Server)
							Send(It->first, Slot, pData, Size);
					}
				}
				++It;
			}
		}
		else
		{
			for(int i = 0; i < 128; ++i)
			{
				NETADDR From{};
				unsigned char *pData;
				const int Size = net_udp_recv(m_Guest.m_pSocket.get(), &From, &pData);
				if(Size <= 0)
					break;
				if(From != Local(From.port))
					continue;
				auto &aLocal = m_Guest.m_aLocal;
				unsigned Slot = 0;
				if(aLocal[0].port && From != aLocal[0])
					Slot = 1;
				aLocal[Slot] = From;
				Send(m_Owner, Slot, pData, Size);
			}
		}
	}

public:
	bool m_Host = false;
	const char *m_pError = nullptr;
	bool Active() const { return !m_Code.empty(); }
	bool Ready() const { return Active() && ExPeers::RelayTransport.m_Lobby && m_Owner; }
	const char *Code() const { return m_Code.c_str(); }
	void Stop(const char *pError = nullptr)
	{
		auto &T = ExPeers::RelayTransport;
		T.m_Editor.clear();
		T.m_Key.clear();
		T.m_Context.clear();
		T.Drop();
		T.m_Host = false;
		m_Peers.clear();
		m_Guest = {};
		m_Host = m_Connected = false;
		m_Code.clear();
		m_Owner = 0;
		m_Port = 0;
		m_OfflineSince = 0;
		m_pError = pError;
	}

	bool Begin(const char *pCode)
	{
		auto &T = ExPeers::RelayTransport;
		if(Active())
			return false;
		if(!T.m_pNetwork)
		{
			m_pError = "Steam P2P is unavailable";
			return false;
		}
		std::string Code;
		if(pCode)
		{
			for(char Ch : std::string(pCode))
			{
				if(Ch == '-' || Ch == ' ')
					continue;
				if(Ch >= 'a' && Ch <= 'z')
					Ch -= 'a' - 'A';
				if(!std::strchr(ALPHABET, Ch))
				{
					m_pError = "Invalid server code";
					return false;
				}
				Code += Ch;
			}
			if(Code.size() != CODE_SIZE)
			{
				m_pError = "Invalid server code";
				return false;
			}
		}
		else
		{
			unsigned char aRandom[CODE_SIZE];
			secure_random_fill(aRandom, sizeof(aRandom));
			for(unsigned char Value : aRandom)
				Code += ALPHABET[Value & 31];
		}
		m_pError = nullptr;
		m_Host = pCode == nullptr;
		m_Code = Code;
		m_Started = time_get();
		T.m_Host = m_Host;
		if(!m_Host)
			T.m_Editor = Code;
		return true;
	}

	void Update(IClient *pClient, int ServerPort)
	{
		if(!Active())
			return;
		auto &T = ExPeers::RelayTransport;
		const int64_t Now = time_get();
		if(!T.m_pNetwork || (!m_Owner && Now - m_Started > 25 * time_freq()))
			return Stop("Steam server unavailable or code expired");
		if(m_Host)
		{
			if(!ServerPort)
				return;
			m_Port = (unsigned short)ServerPort;
			T.m_Editor = m_Code;
		}
		if(!T.m_Lobby)
		{
			if(m_Owner)
				return Stop("Steam room closed");
			return;
		}
		const Id Owner = T.Owner(T.m_pMatch, T.m_Lobby);
		if(!Owner || (m_Owner && Owner != m_Owner) || (Owner == T.m_Self) != m_Host)
			return Stop("Steam room closed");
		m_Owner = Owner;
		if(!m_Host && !m_Connected)
		{
			if(!T.Allowed(Owner))
				return Stop("Steam server unavailable or code expired");
			for(int i = 0; i < 16 && !m_Guest.m_pSocket; ++i)
			{
				unsigned short Random;
				secure_random_fill(&Random, sizeof(Random));
				m_Port = 20000 + Random % 25000;
				m_Guest.m_pSocket.reset(net_udp_create(Local(m_Port)));
			}
			if(!m_Guest.m_pSocket)
				return Stop("Could not open the local Steam relay");
			char aAddr[32];
			str_format(aAddr, sizeof(aAddr), "127.0.0.1:%d", m_Port);
			m_Connected = true;
			pClient->Connect(aAddr);
		}
		if(!m_Host)
		{
			if(pClient->State() == IClient::STATE_OFFLINE)
			{
				if(!m_OfflineSince)
					m_OfflineSince = Now;
				if(Now - m_OfflineSince > 2 * time_freq())
					return Stop();
			}
			else
				m_OfflineSince = 0;
			if(pClient->State() == IClient::STATE_ONLINE && pClient->ServerAddress() && *pClient->ServerAddress() != Local(m_Port))
				return Stop();
		}
		Pump();
	}
};

inline CSteamGame g_SteamGame;
