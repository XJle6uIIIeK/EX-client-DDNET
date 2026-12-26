#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace ExPeers
{
// Cosmetic only. Lobby membership and peer permissions must always be live.
struct CBadgeLease
{
	std::string m_Name;
	int64_t m_Until = 0;

	bool Matches(const char *pName, int64_t Now) const
	{
		return Now < m_Until && m_Name == pName;
	}
};

template<std::size_t Slots>
class CServerBadges
{
	std::array<CBadgeLease, Slots> m_aSlots{};
	std::string m_Server;

public:
	void SetServer(std::string_view Server)
	{
		if(m_Server != Server)
		{
			m_aSlots = {};
			m_Server = Server;
		}
	}
	void Remember(std::size_t Slot, const std::string &Name, int64_t Until)
	{
		if(Slot < Slots && !m_Server.empty() && !Name.empty())
			m_aSlots[Slot] = {Name, Until};
	}
	void Validate(std::size_t Slot, const char *pName, int64_t Now)
	{
		if(Slot < Slots && m_aSlots[Slot].m_Until && (!pName || !m_aSlots[Slot].Matches(pName, Now)))
			m_aSlots[Slot] = {};
	}
	bool Has(std::size_t Slot, const char *pName, int64_t Now) const
	{
		return Slot < Slots && m_aSlots[Slot].Matches(pName, Now);
	}
};

template<std::size_t Slots>
inline CServerBadges<Slots> Badges;
}
