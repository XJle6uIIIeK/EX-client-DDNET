#pragma once

#include <game/client/ex_packs.h>
#include <cstring>
#include <map>
#include <type_traits>
#include "draw_room.h"

namespace DrawRoom
{
// Private channel on the existing server-scoped Steam transport.
constexpr int CHANNEL = 0x455d;
enum class Op : uint32_t { OFFER, JOIN, VIEW, DRAW, LEAVE, STROKE, ERASE, CLEAR };
struct CHeader
{
	Id m_Session;
	uint32_t m_Map;
	Op m_Op;
	uint32_t m_Number, m_Lifetime;
};
static_assert(sizeof(CHeader) == 24 && sizeof(CBgDrawItemDataPoint) == 28 && std::is_trivially_copyable_v<CBgDrawItemDataPoint>);
struct CSession
{
	struct COffer
	{
		Id m_Token;
		int64_t m_Expires;
		std::vector<int> m_vMembers;
	};
	std::map<Id, COffer> m_Offers;
	std::map<Id, bool> m_Members;
	std::map<Id, int64_t> m_NextEdit;
	Id m_Token = 0;
	uint32_t m_Map = 0, m_Number = 0;
	int64_t m_NextOffer = 0, m_Expires = 0;
	std::list<CBgDrawItem> m_Private;
	bool m_Dirty = false;

	void Send(Id User, Op Type, uint32_t Number = 0, const CBgDrawItemData *pData = nullptr, uint32_t Life = 0)
	{
		auto &T = ExPeers::Transport;
		if(!T.m_pNetwork || !T.Allowed(User))
			return;
		CHeader Header{m_Token, m_Map, Type, Number, Life};
		const size_t Bytes = pData ? pData->size() * sizeof(CBgDrawItemDataPoint) : 0;
		std::vector<unsigned char> vPacket(sizeof(Header) + Bytes);
		std::memcpy(vPacket.data(), &Header, sizeof(Header));
		if(Bytes)
			std::memcpy(vPacket.data() + sizeof(Header), pData->data(), Bytes);
		T.Send(T.m_pNetwork, User, vPacket.data(), uint32_t(vPacket.size()), 2, CHANNEL);
	}
	void Advertise()
	{
		auto &T = ExPeers::Transport;
		// Roster uses game slots only. Steam IDs never leave the transport.
		std::array<unsigned char, sizeof(CHeader) + 64> aPacket{};
		const CHeader H{m_Token, m_Map, Op::OFFER, 0, 0};
		std::memcpy(aPacket.data(), &H, sizeof(H));
		uint32_t Size = sizeof(H);
		for(const auto &[User, Approved] : m_Members)
		{
			auto It = ExPeers::Peers.find(User);
			if(It != ExPeers::Peers.end() && It->second.m_Client >= 0 && It->second.m_Client < MAX_CLIENTS && Size < aPacket.size())
				aPacket[Size++] = static_cast<unsigned char>(It->second.m_Client);
		}
		for(Id User : T.m_vUsers)
		{
			if(!ExPeers::Peers.count(User) || ExPeers::Peers.at(User).m_Client < 0 || !T.Allowed(User))
				continue;
			if(m_Members.count(User))
				Send(User, m_Members.at(User) ? Op::DRAW : Op::VIEW);
			else if(Panel.m_Locked)
			{
				Send(User, Op::LEAVE);
				continue;
			}
			T.Send(T.m_pNetwork, User, aPacket.data(), Size, 2, CHANNEL);
		}
	}
	void Publish(Op Type, uint32_t Number = 0, const CBgDrawItemData *pData = nullptr, uint32_t Life = 0)
	{
		if(Panel.m_Host)
		{
			for(const auto &[User, Approved] : m_Members)
				Send(User, Type, Number, pData, Life);
		}
		else if(Panel.m_Draw)
			Send(Panel.m_Owner, Type, Number, pData);
	}
	void Close(std::list<CBgDrawItem> &Items, bool &Dirty)
	{
		if(Panel.m_Owner)
		{
			if(Panel.m_Host)
			{
				for(Id User : ExPeers::Transport.m_vUsers)
					Send(User, Op::LEAVE);
			}
			else
				Send(Panel.m_Owner, Op::LEAVE);
			Items.clear();
			Items.swap(m_Private);
			Dirty = m_Dirty;
		}
		Panel = {};
		m_Members.clear();
		m_NextEdit.clear();
		m_Token = 0;
		m_NextOffer = 0;
	}
	void Commit(CBgDrawItem &Item)
	{
		if(Panel.m_Host)
		{
			Item.m_Number = ++m_Number;
			Item.m_Life = g_Config.m_ExBgDrawFadeTime;
			Publish(Op::STROKE, Item.m_Number, &Item.Data(), Item.m_Life);
		}
		else
		{
			Publish(Op::STROKE, 0, &Item.Data());
			Item.m_Killed = true; // Only the owner can commit a stroke.
		}
	}
	void Erase(CBgDrawItem &Item)
	{
		if(Item.m_Erasing)
			return;
		if(!Panel.m_Owner || Panel.m_Host)
			Item.m_Erasing = true;
		if(Panel.m_Owner && Item.m_Number)
			Publish(Op::ERASE, Item.m_Number);
	}

	template<typename TReset>
	void Tick(CGameClient &Game, std::list<CBgDrawItem> &Items, bool &Dirty, TReset ResetInput)
	{
		auto &T = ExPeers::Transport;
		const auto Now = time_get(), Second = time_freq();
		Panel.m_Ready = Game.Client()->State() == IClient::STATE_ONLINE && ExPeers::Enabled && T.m_pNetwork && T.m_Lobby && T.m_Self && T.m_Editor.empty() && !T.m_Server.empty();
		if(!Panel.m_Ready)
		{
			if(Panel.m_Owner)
				ResetInput();
			Close(Items, Dirty);
			m_Offers.clear();
			return;
		}
		m_Map = str_quickhash(Game.Client()->GetCurrentMap());
		std::erase_if(m_Offers, [&](const auto &Pair) { return Now > Pair.second.m_Expires || !T.Allowed(Pair.first); });
		std::erase_if(m_Members, [&](const auto &Pair) { return !T.Allowed(Pair.first); });
		std::erase_if(m_NextEdit, [&](const auto &Pair) { return !T.Allowed(Pair.first); });
		const auto Request = Panel.m_Action;
		Panel.m_Action = Action::NONE;
		if(Panel.m_Owner && (Request == Action::LEAVE || (!Panel.m_Host && (!T.Allowed(Panel.m_Owner) || Now > m_Expires))))
		{
			ResetInput();
			Close(Items, Dirty);
			return;
		}
		if(!Panel.m_Owner && (Request == Action::CREATE || (Request == Action::JOIN && m_Offers.count(Panel.m_Target))))
		{
			ResetInput();
			m_Private.swap(Items);
			m_Dirty = Dirty;
			Panel.m_Host = Panel.m_Draw = Request == Action::CREATE;
			Panel.m_Owner = Panel.m_Host ? T.m_Self : Panel.m_Target;
			m_Token = Panel.m_Host ? Id(Now) : m_Offers.at(Panel.m_Owner).m_Token;
			m_Expires = Now + 8 * Second;
			if(!Panel.m_Host)
				Send(Panel.m_Owner, Op::JOIN);
		}
		if(Panel.m_Host)
		{
			if(Request == Action::LOCK)
			{
				Panel.m_Locked = !Panel.m_Locked;
				m_NextOffer = 0;
			}
			if(Request == Action::CLEAR)
			{
				ResetInput();
				Items.clear();
				Publish(Op::CLEAR);
			}
			if(Request == Action::ACCESS && m_Members.count(Panel.m_Target))
			{
				bool &Approved = m_Members.at(Panel.m_Target);
				Approved = !Approved;
				Send(Panel.m_Target, Approved ? Op::DRAW : Op::VIEW);
			}
			if(Now >= m_NextOffer)
			{
				m_NextOffer = Now + 2 * Second;
				Advertise();
			}
		}
		unsigned char aPacket[sizeof(CHeader) + 1024 * sizeof(CBgDrawItemDataPoint)];
		for(int i = 0; i < 16; ++i)
		{
			uint32_t Size = 0;
			Id User = 0;
			if(!T.Read(T.m_pNetwork, aPacket, sizeof(aPacket), &Size, &User, CHANNEL))
				break;
			if(!T.Allowed(User) || !ExPeers::Peers.count(User) || ExPeers::Peers.at(User).m_Client < 0 || Size < sizeof(CHeader) || Size > sizeof(aPacket))
				continue;
			CHeader H;
			std::memcpy(&H, aPacket, sizeof(H));
			if(!H.m_Session || H.m_Map != m_Map || (H.m_Op != Op::STROKE && H.m_Op != Op::OFFER && Size != sizeof(H)))
				continue;
			if(H.m_Op == Op::OFFER)
			{
				if(Size > sizeof(H) + 64)
					continue;
				auto &Offer = m_Offers[User];
				Offer = {H.m_Session, Now + 6 * Second, {}};
				for(size_t j = sizeof(H); j < Size; ++j)
				{
					const int Slot = aPacket[j];
					if(Slot < MAX_CLIENTS && std::find(Offer.m_vMembers.begin(), Offer.m_vMembers.end(), Slot) == Offer.m_vMembers.end())
						Offer.m_vMembers.push_back(Slot);
				}
				continue;
			}
			if(H.m_Op == Op::LEAVE && m_Offers.count(User) && m_Offers.at(User).m_Token == H.m_Session)
				m_Offers.erase(User);
			if(!Panel.m_Owner || H.m_Session != m_Token)
				continue;
			if(Panel.m_Host)
			{
				if(H.m_Op == Op::LEAVE)
					m_Members.erase(User);
				if(H.m_Op == Op::JOIN && !Panel.m_Locked && !m_Members.count(User) && Now >= m_NextEdit[User])
				{
					m_Members[User] = false;
					m_NextOffer = 0;
					m_NextEdit[User] = Now + Second;
					Send(User, Op::VIEW);
					for(auto &Item : Items)
						if(Item.m_Number && !Item.m_Erasing)
							Send(User, Op::STROKE, Item.m_Number, &Item.Data(), Item.m_Life ? std::max(1, Item.m_Life - int(Item.m_SecondsAge)) : 0);
				}
				if(!m_Members.count(User) || !m_Members.at(User) || (H.m_Op == Op::STROKE && Now < m_NextEdit[User]))
					continue;
				if(H.m_Op == Op::STROKE)
					m_NextEdit[User] = Now + Second / 30;
			}
			else
			{
				if(User != Panel.m_Owner)
					continue;
				if(H.m_Op == Op::LEAVE)
				{
					m_Offers.erase(User);
					ResetInput();
					Close(Items, Dirty);
					return;
				}
				if(H.m_Op == Op::DRAW || H.m_Op == Op::VIEW)
				{
					Panel.m_Draw = H.m_Op == Op::DRAW;
					m_Expires = Now + 10 * Second;
				}
				if(H.m_Op == Op::CLEAR)
				{
					ResetInput();
					Items.clear();
				}
			}
			if(H.m_Op == Op::ERASE && H.m_Number)
			{
				for(auto &Item : Items)
					if(Item.m_Number == H.m_Number)
					{
						Item.m_Erasing = true;
						if(Panel.m_Host)
							Publish(Op::ERASE, H.m_Number);
						break;
					}
			}
			if(H.m_Op != Op::STROKE || Size == sizeof(H) || (Size - sizeof(H)) % sizeof(CBgDrawItemDataPoint))
				continue;
			CBgDrawItemData Data((Size - sizeof(H)) / sizeof(CBgDrawItemDataPoint), CBgDrawItemDataPoint(0,0,0,0,0,0,0));
			std::memcpy(Data.data(), aPacket + sizeof(H), Size - sizeof(H));
			if(!std::all_of(Data.begin(), Data.end(), [](const auto &P) {
				return ExBgDrawPointIsFinite(P) && std::abs(P.x) < 1e7f && std::abs(P.y) < 1e7f && P.w > 0 && P.w <= 4096 &&
					P.r >= 0 && P.r <= 1 && P.g >= 0 && P.g <= 1 && P.b >= 0 && P.b <= 1 && P.a >= 0 && P.a <= 1;
			}))
				continue;
			auto &Item = Items.emplace_back(Game, Data);
			if(Panel.m_Host)
				Commit(Item);
			else
			{
				Item.m_Number = H.m_Number;
				Item.m_Life = std::min(H.m_Lifetime, 600u);
			}
		}
		Panel.m_vEntries.clear();
		const auto Entry = [&](Id User, bool Approved) {
			const auto It = ExPeers::Peers.find(User);
			if(It != ExPeers::Peers.end() && It->second.m_Client >= 0)
			{
				CEntry Row{User, It->second.m_Name, Approved, {It->second.m_Client}};
				if(!Panel.m_Host)
					for(int Slot : m_Offers.at(User).m_vMembers)
						if(Slot != It->second.m_Client)
							Row.m_vPlayers.push_back(Slot);
				Panel.m_vEntries.push_back(std::move(Row));
			}
		};
		if(Panel.m_Host)
			for(const auto &[User, Approved] : m_Members)
				Entry(User, Approved);
		else
			for(const auto &[User, Offer] : m_Offers)
				if(!Panel.m_Owner || Panel.m_Owner == User)
					Entry(User, false);
	}
};
inline CSession Session;
}
