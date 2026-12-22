#pragma once

#include <engine/shared/ex_peers.h>
#include <map>
#include <memory>

// Steam lobbies discover members. Only the host accepts edits and numbers snapshots.
// Each recipient has at most one snapshot in flight and eight unacknowledged chunks.
class CSteamCollab
{
	using Id = ExPeers::Id;
	static constexpr int CHANNEL = 0x455b;
	static constexpr size_t CHUNK = 48 * 1024;
	static constexpr size_t LIMIT = 18 * 1024 * 1024;
	static constexpr size_t HEADER = 29;
	struct CLink
	{
		bool m_Joined = false;
		std::shared_ptr<const std::string> m_pSend;
		uint32_t m_SendRevision = 0;
		size_t m_Sent = 0, m_Ack = 0;
		std::string m_Receive;
		uint32_t m_Revision = 0, m_Size = 0;
		int64_t m_LastProgress = 0;
	};
	std::map<Id, CLink> m_Links;
	std::shared_ptr<const std::string> m_pLatest;
	Id m_Owner = 0;
	int64_t m_NextHello = 0;
	uint32_t m_Latest = 0;
	std::string m_Code;

	static void Put(char *p, uint32_t Value)
	{
		for(int i = 0; i < 4; ++i)
			p[i] = static_cast<char>(Value >> (8 * i));
	}
	static uint32_t Get(const char *p)
	{
		uint32_t Value = 0;
		for(int i = 0; i < 4; ++i)
			Value |= uint32_t(static_cast<unsigned char>(p[i])) << (8 * i);
		return Value;
	}
	bool Send(Id User, char Kind, uint32_t Revision, uint32_t Total = 0, uint32_t Offset = 0, std::string_view Data = {})
	{
		auto &T = ExPeers::Transport;
		std::string Packet(HEADER, 0);
		Packet.replace(0, 14, m_Code);
		Packet[14] = 'E';
		Packet[15] = '2';
		Packet[16] = Kind;
		Put(Packet.data() + 17, Revision);
		Put(Packet.data() + 21, Total);
		Put(Packet.data() + 25, Offset);
		Packet.append(Data);
		return T.Send(T.m_pNetwork, User, Packet.data(), Packet.size(), 2, CHANNEL);
	}

public:
	bool m_Host;
	bool m_Waiting = false;
	int64_t m_Deadline;
	std::string m_Error;

	CSteamCollab(bool Host, const std::string &Code) :
		m_Code(Code), m_Host(Host), m_Deadline(time_get() + 45 * time_freq())
	{
		auto &T = ExPeers::Transport;
		T.Drop();
		T.m_Host = Host;
		T.m_Editor = Code;
	}

	void Publish(std::string Data, uint32_t Revision)
	{
		m_pLatest = std::make_shared<const std::string>(std::move(Data));
		m_Latest = Revision;
		if(!m_Host)
		{
			m_Waiting = true;
			m_Deadline = time_get() + 180 * time_freq();
		}
	}

	template<typename FApply, typename FAck>
	bool Pump(int &Revision, int &Members, FApply Apply, FAck Acknowledge)
	{
		auto &T = ExPeers::Transport;
		const auto Now = time_get();
		auto Fail = [&](const char *pError) {
			m_Error = pError;
			return false;
		};
		if(!T.m_Lobby || !ExPeers::Enabled)
			return Fail("Steam room disconnected");
		const Id Owner = T.Owner(T.m_pMatch, T.m_Lobby);
		if(!Owner || (m_Host != (Owner == T.m_Self)) || (m_Owner && m_Owner != Owner))
			return Fail("The Steam room host left");
		m_Owner = Owner;
		for(auto It = m_Links.begin(); It != m_Links.end();)
			if(!T.Allowed(It->first))
				It = m_Links.erase(It);
			else
				++It;
		if(!m_Host)
		{
			if(!T.Allowed(Owner))
				return Fail("Steam host is unavailable");
			auto &Host = m_Links[Owner];
			Host.m_Joined = true;
			if(Now >= m_NextHello)
			{
				Send(Owner, 'H', Revision);
				m_NextHello = Now + time_freq() * 5;
			}
			if((!Revision || m_Waiting) && Now >= m_Deadline)
				return Fail("Steam map transfer timed out");
		}
		Members = T.Count(T.m_pMatch, T.m_Lobby);
		static std::vector<char> s_vPacket(1024 * 1024);
		auto *p = s_vPacket.data();
		for(int n = 0; n < 32; ++n)
		{
			Id User = 0;
			uint32_t Size = 0;
			if(!T.Read(T.m_pNetwork, p, s_vPacket.size(), &Size, &User, CHANNEL))
				break;
			if(!T.Allowed(User) || (!m_Host && User != Owner) || Size < HEADER || Size > HEADER + CHUNK ||
				std::memcmp(p, m_Code.data(), 14) || p[14] != 'E' || p[15] != '2')
				continue;
			const char Kind = p[16];
			const uint32_t Rev = Get(p + 17), Total = Get(p + 21), Offset = Get(p + 25);
			auto &Link = m_Links[User];
			if(Kind == 'H' && m_Host)
			{
				Link.m_Joined = true;
				continue;
			}
			if(!Link.m_Joined)
				continue;
			if(Kind == 'A' && Link.m_pSend && Link.m_SendRevision == Rev && Offset <= Link.m_Sent && Offset > Link.m_Ack)
			{
				Link.m_Ack = Offset;
				Link.m_LastProgress = Now;
				if(Offset == Link.m_pSend->size())
					Link.m_pSend.reset();
				continue;
			}
			if(Kind == 'K' && !m_Host && m_Waiting && Rev == uint32_t(Revision + 1))
			{
				Revision = Rev;
				m_Waiting = false;
				m_pLatest.reset();
				Acknowledge();
				continue;
			}
			if(Kind == 'X' && !m_Host)
				return Fail("Edit conflict. Local changes kept. Save a copy before rejoining.");
			if(Kind != 'D' || Total == 0 || Total > LIMIT || Offset >= Total || Size - HEADER != std::min<size_t>(CHUNK, Total - Offset))
				continue;
			if(!Offset)
			{
				Link.m_Receive.clear();
				Link.m_Size = Total;
				Link.m_Revision = Rev;
			}
			if(Offset != Link.m_Receive.size() || Total != Link.m_Size || Rev != Link.m_Revision)
				continue;
			Link.m_Receive.append(p + HEADER, Size - HEADER);
			Send(User, 'A', Rev, Total, Link.m_Receive.size());
			if(!m_Host)
				m_Deadline = Now + 45 * time_freq();
			if(Link.m_Receive.size() != Total)
				continue;
			std::string Incoming;
			Incoming.swap(Link.m_Receive);
			if(!m_Host && Rev <= uint32_t(Revision))
				continue;
			if(Rev > 1000000000 || (m_Host && (!Revision || Rev != uint32_t(Revision))) || m_Waiting ||
				!Apply(Incoming, m_Host ? Revision + 1 : int(Rev)))
			{
				if(!m_Host)
					return Fail("Map conflict or invalid snapshot. Save your work before rejoining.");
				Send(User, 'X', Revision);
				continue;
			}
			if(m_Host)
			{
				Send(User, 'K', Revision);
				Link.m_SendRevision = Revision;
				Link.m_pSend.reset();
				Publish(std::move(Incoming), Revision);
			}
		}

		for(auto &[User, Link] : m_Links)
		{
			if(!Link.m_Joined)
				continue;
			if(Link.m_pSend && Now - Link.m_LastProgress > 30 * time_freq())
			{
				Link.m_pSend.reset();
				Link.m_SendRevision = 0;
			}
			if(!Link.m_pSend && m_pLatest && Link.m_SendRevision != m_Latest)
			{
				Link.m_pSend = m_pLatest;
				Link.m_SendRevision = m_Latest;
				Link.m_Sent = Link.m_Ack = 0;
				Link.m_LastProgress = Now;
			}
			if(!Link.m_pSend)
				continue;
			const std::string_view Data(*Link.m_pSend);
			for(int i = 0; i < 2 && Link.m_Sent < Data.size() && Link.m_Sent - Link.m_Ack < 8 * CHUNK; ++i)
			{
				const auto Part = Data.substr(Link.m_Sent, CHUNK);
				if(!Send(User, 'D', Link.m_SendRevision, Data.size(), Link.m_Sent, Part))
					break;
				Link.m_Sent += Part.size();
			}
		}
		return true;
	}
};
