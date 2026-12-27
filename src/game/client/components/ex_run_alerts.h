#pragma once

#include <base/str.h>
#include <cstdint>

namespace ExRunAlerts
{
inline int FreezeNotify = 0;
inline int FreezeSeconds = 5;
inline int SmartSave = 0;
inline int AutoSave = 0;
inline bool UseDefaultKey = true;

struct CFreeze
{
	int m_Id = -1;
	int m_Start = -1;

	bool Update(int Id, int Tick, bool Frozen, int MinimumTicks)
	{
		if(Id != m_Id || Tick < m_Start)
			m_Start = -1;
		m_Id = Id;
		if(Frozen)
		{
			if(m_Start < 0)
				m_Start = Tick;
			return false;
		}
		const bool Notify = m_Start >= 0 && Tick - m_Start >= MinimumTicks;
		m_Start = -1;
		return Notify;
	}
};
inline CFreeze Freeze;

inline bool IsMapVote(const char *pText)
{
	if(str_startswith_nocase(pText, "Kick ") || str_startswith_nocase(pText, "Pause ") ||
		str_startswith_nocase(pText, "Move ") || str_find_nocase(pText, "funvote") ||
		str_find_nocase(pText, "cooldown") || str_find(pText, "☐") || str_find(pText, "☒"))
		return false;
	return str_find_nocase(pText, "Map:") || str_find_nocase(pText, "random map") ||
		str_find_nocase(pText, "random unfinished") || str_find_nocase(pText, "change map to ") ||
		str_find_nocase(pText, "Карта:") || str_find(pText, "★") || str_find(pText, "✰");
}

struct COffer
{
	int64_t m_Vote = 0;
	bool m_Visible = false;
	bool m_Requested = false;
	bool m_Sent = false;
	bool m_AutoAttempted = false;
	bool m_DefaultKey = false;

	bool Pending() const { return m_Visible && !m_Sent; }

	bool ShouldSend(int Yes, int Total)
	{
		const bool Automatic = AutoSave && !m_AutoAttempted && Total > 0 && Yes <= Total && Yes > Total / 2;
		const bool Send = Pending() && (m_Requested || Automatic);
		m_Requested = false;
		if(Send)
			m_AutoAttempted = true;
		return Send;
	}
};
inline COffer Offer;
}
