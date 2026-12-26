#pragma once

#include <base/math.h>
#include <cmath>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace DrawRoom
{
using Id = uint64_t;
enum class Action { NONE, CREATE, JOIN, LEAVE, ACCESS, LOCK, CLEAR };
struct CEntry
{
	Id m_User;
	std::string m_Name;
	bool m_Approved;
	std::vector<int> m_vPlayers;
};
struct CPanel
{
	bool m_Ready = false, m_Host = false, m_Locked = false, m_Draw = false;
	Id m_Owner = 0, m_Target = 0;
	Action m_Action = Action::NONE;
	std::vector<CEntry> m_vEntries;
	int m_Page = 0;
};
inline CPanel Panel;
inline int Tool = 0;
inline bool Wheel = false;
inline float X = 0, Y = 0;
inline constexpr std::array<const char *, 6> Tools = {"Pencil", "Line", "Arrow", "Ellipse", "Rectangle", "Eraser"};
inline int Selection()
{
	if(X * X + Y * Y < 22 * 22)
		return Tool;
	return int(std::floor(std::atan2(Y, X) * 3.0f / pi + 6.5f)) % 6;
}
}
