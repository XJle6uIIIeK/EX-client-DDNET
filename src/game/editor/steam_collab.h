#pragma once

#include <engine/shared/ex_peers.h>
#include <map>
#include <base/str.h>
#include <base/color.h>
#include <cmath>
#include <base/vmath.h>
#include <memory>
#include <zlib.h>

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
		bool m_Deltas = false;
		bool m_Patch = false;
		bool m_ReceivingPatch = false;
		std::shared_ptr<const std::string> m_pBase, m_pTarget;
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
	int64_t m_LastMissing = 0;
	int64_t m_NextCursor = 0;
	uint32_t m_Sequence = 0;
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
	// Copy unchanged spans from the last acknowledged map, including the
	// shifted tail after a compressed layer changes size.
	static uint32_t Check(std::string_view Data)
	{
		return crc32(0, reinterpret_cast<const Bytef *>(Data.data()), static_cast<uInt>(Data.size()));
	}

	static std::string Delta(std::string_view Base, std::string_view Map)
	{
		std::string Out(12, 0);
		Put(Out.data(), Check(Base));
		Put(Out.data() + 4, Check(Map));
		Put(Out.data() + 8, Map.size());
		auto Span = [&](size_t Offset, size_t Size) {
			const auto Pos = Out.size();
			Out.resize(Pos + 8);
			Put(Out.data() + Pos, Offset);
			Put(Out.data() + Pos + 4, Size);
		};
		size_t Start = 0;
		for(size_t i = 0; i < Map.size();)
		{
			size_t From = i;
			const size_t Left = Map.size() - i;
			auto Match = [&](size_t At) {
				return Left >= 16 && At + 16 <= Base.size() && !std::memcmp(Base.data() + At, Map.data() + i, 16);
			};
			if(!Match(From))
			{
				if(Left > Base.size() || !Match(Base.size() - Left))
				{
					++i;
					continue;
				}
				From = Base.size() - Left;
			}
			if(i > Start)
			{
				Span(UINT32_MAX, i - Start);
				Out.append(Map.substr(Start, i - Start));
			}
			size_t Count = 16;
			while(Count < Left && From + Count < Base.size() && Base[From + Count] == Map[i + Count])
				++Count;
			Span(From, Count);
			i += Count;
			Start = i;
		}
		if(Start < Map.size())
		{
			Span(UINT32_MAX, Map.size() - Start);
			Out.append(Map.substr(Start));
		}
		return Out;
	}

	static bool Expand(std::string_view Base, std::string &Data)
	{
		std::string_view Patch(Data);
		if(Patch.size() < 12 || Check(Base) != Get(Patch.data()))
			return false;
		const auto Expected = Get(Patch.data() + 4), Size = Get(Patch.data() + 8);
		if(!Size || Size > LIMIT)
			return false;
		Patch.remove_prefix(12);
		std::string Result;
		Result.reserve(Size);
		while(!Patch.empty())
		{
			if(Patch.size() < 8)
				return false;
			const auto From = Get(Patch.data()), Count = Get(Patch.data() + 4);
			Patch.remove_prefix(8);
			if(!Count || Count > Size - Result.size())
				return false;
			if(From == UINT32_MAX && Count <= Patch.size())
			{
				Result.append(Patch.substr(0, Count));
				Patch.remove_prefix(Count);
			}
			else if(From <= Base.size() && Count <= Base.size() - From)
				Result.append(Base.substr(From, Count));
			else
				return false;
		}
		if(Result.size() != Size || Check(Result) != Expected)
			return false;
		Data.swap(Result);
		return true;
	}

	bool Send(Id User, char Kind, uint32_t Revision, uint32_t Total = 0, uint32_t Offset = 0, std::string_view Data = {})
	{
		auto &T = ExPeers::EditorTransport;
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
	inline static int s_Color = 0;
	static ColorRGBA Color(int Index)
	{
		static constexpr ColorRGBA s_aColors[] = {
			{0.26f, 0.94f, 0.79f}, {0.32f, 0.76f, 1.0f}, {0.71f, 0.56f, 1.0f}, {1.0f, 0.50f, 0.76f},
			{1.0f, 0.42f, 0.38f}, {1.0f, 0.68f, 0.29f}, {0.93f, 0.89f, 0.29f}, {0.54f, 0.94f, 0.38f}};
		return s_aColors[Index & 7];
	}
	struct CCursor
	{
		vec2 m_Pos;
		int m_Group;
		int m_Action;
		int m_Width;
		int m_Height;
		int64_t m_When;
		uint32_t m_Sequence;
		int m_Color;
		std::string m_Name;
	};
	std::map<Id, CCursor> m_Cursors;

	// Ephemeral previews must not queue behind reliable map transfers.
	void UpdateCursor(bool Visible, vec2 Pos, int Group, int Action, int Width, int Height, const char *pName = "Player")
	{
		auto &T = ExPeers::EditorTransport;
		const int64_t Now = time_get();
		if(!T.m_Lobby || !T.m_pNetwork || T.m_InvalidSince || m_Code.size() != 14)
			return;
		constexpr int CursorChannel = CHANNEL + 1;
		char aData[59] = {};
		if(Visible && Now >= m_NextCursor && std::isfinite(Pos.x) && std::isfinite(Pos.y) &&
			std::abs(Pos.x) < 16000000 && std::abs(Pos.y) < 16000000 && Group >= 0)
		{
			m_NextCursor = Now + time_freq() / 30;
			std::memcpy(aData, m_Code.data(), 14);
			std::memcpy(aData + 14, "EXC1", 4);
			Put(aData + 18, ++m_Sequence);
			Put(aData + 22, static_cast<int>(Pos.x * 8));
			Put(aData + 26, static_cast<int>(Pos.y * 8));
			Put(aData + 30, Group);
			Put(aData + 34, Action);
			Put(aData + 38, std::clamp(Width, 0, 65535) | (uint32_t(std::clamp(Height, 0, 65535)) << 16));
			aData[42] = s_Color;
			str_copy(aData + 43, pName, 16);
			for(Id User : T.m_vUsers)
				T.Send(T.m_pNetwork, User, aData, sizeof(aData), 0, CursorChannel);
		}
		for(int i = 0; i < 64; ++i)
		{
			Id User = 0;
			uint32_t Size = 0;
			if(!T.Read(T.m_pNetwork, aData, sizeof(aData), &Size, &User, CursorChannel))
				break;
			if((Size != sizeof(aData) && Size != 42) || !T.Allowed(User) || std::memcmp(aData, m_Code.data(), 14) || std::memcmp(aData + 14, "EXC1", 4))
				continue;
			const uint32_t Sequence = Get(aData + 18);
			const vec2 Point(int32_t(Get(aData + 22)) / 8.0f, int32_t(Get(aData + 26)) / 8.0f);
			const uint32_t Dimensions = Get(aData + 38);
			auto It = m_Cursors.find(User);
			if(std::abs(Point.x) >= 16000000 || std::abs(Point.y) >= 16000000 || Get(aData + 34) > 4 ||
				(It != m_Cursors.end() && int32_t(Sequence - It->second.m_Sequence) <= 0))
				continue;
			if(Size == sizeof(aData) && (aData[58] || !str_utf8_check(aData + 43) || uint8_t(aData[42]) >= 8))
				continue;
			aData[58] = 0;
			str_sanitize_cc(aData + 43);
			m_Cursors[User] = {Point, int(Get(aData + 30)), int(Get(aData + 34)), int(Dimensions & 65535), int(Dimensions >> 16), Now, Sequence, Size == 42 ? int(User % 8) : int(aData[42]), Size == 42 || !aData[43] ? "Player" : aData + 43};
		}
		std::erase_if(m_Cursors, [&](const auto &Item) { return !T.Allowed(Item.first) || Now - Item.second.m_When > time_freq(); });
	}

	bool m_Host;
	bool m_Waiting = false;
	float DownloadProgress() const
	{
		const auto It = m_Links.find(m_Owner);
		if(It == m_Links.end() || !It->second.m_Size)
			return 0.0f;
		return float(It->second.m_Receive.size()) / It->second.m_Size;
	}

	// Keep the last applied map even if a transport retry invalidates its delta cache.
	std::shared_ptr<const std::string> m_pApplied;
	int64_t m_Deadline;
	std::string m_Error;

	CSteamCollab(bool Host, const std::string &Code) :
		m_Code(Code), m_Host(Host), m_Deadline(time_get() + 45 * time_freq())
	{
		auto &T = ExPeers::EditorTransport;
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
		auto &T = ExPeers::EditorTransport;
		const auto Now = time_get();
		auto Fail = [&](const char *pError) {
			m_Error = pError;
			return false;
		};
		if(!T.m_Lobby || !ExPeers::Enabled)
			return Fail("Steam room disconnected");
		const Id Owner = T.Owner(T.m_pMatch, T.m_Lobby);
		if(T.m_InvalidSince || !Owner || (m_Host != (Owner == T.m_Self)) || (m_Owner && m_Owner != Owner) || (!m_Host && !T.Allowed(Owner)))
		{
			if(!m_LastMissing)
				m_LastMissing = Now;
			return Now - m_LastMissing < 12 * time_freq() || Fail("The Steam room host left");
		}
		m_LastMissing = 0;
		m_Owner = Owner;
		for(auto It = m_Links.begin(); It != m_Links.end();)
			if(!T.Allowed(It->first))
				It = m_Links.erase(It);
			else
				++It;
		if(!m_Host)
		{
			auto &Host = m_Links[Owner];
			Host.m_Joined = true;
			if(Now >= m_NextHello)
			{
				Send(Owner, 'H', Revision, 1);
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
				Link.m_Deltas = Total == 1;
				if(Link.m_Deltas)
					Send(User, 'V', Revision);
				continue;
			}
			if(!Link.m_Joined)
				continue;
			if(Kind == 'V' && !m_Host)
				Link.m_Deltas = true;
			if(Kind == 'A' && Link.m_pSend && Link.m_SendRevision == Rev && Offset <= Link.m_Sent && Offset > Link.m_Ack)
			{
				Link.m_Ack = Offset;
				if(!m_Host && m_Waiting)
					m_Deadline = Now + 180 * time_freq();
				Link.m_LastProgress = Now;
				if(Offset == Link.m_pSend->size())
				{
					if(m_Host)
						Link.m_pBase = Link.m_pTarget;
					Link.m_pTarget.reset();
					Link.m_pSend.reset();
				}
				continue;
			}
			if(Kind == 'K' && !m_Host && m_Waiting && Rev == uint32_t(Revision + 1))
			{
				Revision = Rev;
				Link.m_pBase = m_pLatest;
				m_pApplied = m_pLatest;
				m_Waiting = false;
				m_pLatest.reset();
				Acknowledge();
				continue;
			}
			if(Kind == 'X' && !m_Host)
			{
				if(Total == 1)
					Link.m_pBase.reset();
				if(Rev > uint32_t(Revision))
					Send(User, 'R', Revision);
				else if(Rev == uint32_t(Revision) && m_Waiting)
					Link.m_SendRevision = 0;
				continue;
			}
			if(Kind == 'R' && m_Host && Rev < uint32_t(Revision))
			{
				Link.m_pBase.reset();
				if(!Link.m_pSend)
					Link.m_SendRevision = 0;
				continue;
			}
			if((Kind != 'D' && Kind != 'P') || Total == 0 || Total > LIMIT || Offset >= Total || Size - HEADER != std::min<size_t>(CHUNK, Total - Offset))
				continue;
			if(!Offset)
			{
				Link.m_ReceivingPatch = Kind == 'P';
				Link.m_Receive.clear();
				Link.m_Size = Total;
				Link.m_Revision = Rev;
			}
			if(Link.m_ReceivingPatch != (Kind == 'P') || Offset != Link.m_Receive.size() || Total != Link.m_Size || Rev != Link.m_Revision)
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
			const auto &pBase = m_Host ? m_pLatest : Link.m_pBase;
			if(Link.m_ReceivingPatch && (!pBase || !Expand(*pBase, Incoming)))
			{
				Link.m_pBase.reset();
				Link.m_SendRevision = 0;
				Link.m_pSend.reset();
				Send(User, m_Host ? 'X' : 'R', Revision, 1);
				continue;
			}
			if(Rev > 1000000000 || (m_Host && (!Revision || Rev != uint32_t(Revision))) ||
				!Apply(Incoming, m_Host ? Revision + 1 : int(Rev)))
			{
				if(!m_Host)
				{
					if(!Revision)
						return Fail("Could not load the initial map");
					// A newer host revision supersedes the pending upload. Allow
					// the editor to save any edits made during that transfer.
					m_Waiting = false;
					m_pLatest.reset();
					Link.m_pSend.reset();
					Link.m_SendRevision = 0;
					Send(User, 'R', Revision);
					continue;
				}
				Send(User, 'X', Revision);
				continue;
			}
			if(!m_Host)
			{
				Link.m_pBase = std::make_shared<const std::string>(std::move(Incoming));
				m_pApplied = Link.m_pBase;
				m_Waiting = false;
				m_pLatest.reset();
				Link.m_pSend.reset();
			}
			if(m_Host)
			{
				Send(User, 'K', Revision);
				Link.m_SendRevision = Revision;
				Link.m_pSend.reset();
				Publish(std::move(Incoming), Revision);
				Link.m_pBase = m_pLatest;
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
				Link.m_pTarget = m_pLatest;
				Link.m_Patch = false;
				if(Link.m_Deltas && Link.m_pBase)
				{
					auto Patch = Delta(*Link.m_pBase, *m_pLatest);
					if(Patch.size() < m_pLatest->size())
					{
						Link.m_pSend = std::make_shared<const std::string>(std::move(Patch));
						Link.m_Patch = true;
					}
				}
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
				if(!Send(User, Link.m_Patch ? 'P' : 'D', Link.m_SendRevision, Data.size(), Link.m_Sent, Part))
					break;
				Link.m_Sent += Part.size();
			}
		}
		return true;
	}
};
