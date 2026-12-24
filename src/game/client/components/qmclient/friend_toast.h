#pragma once

#include <algorithm>
#include <chrono>
#include <deque>
#include <string>
#include <string_view>

namespace FriendToast
{
	using TClock = std::chrono::steady_clock;
	enum class EKind { ONLINE, JOIN, GREETING };

	struct SToast
	{
		EKind m_Kind;
		std::string m_Name;
		std::string m_Map;
		std::string m_Detail;
		std::string m_Skin = "default";
		bool m_Custom = false;
		int m_Body = 0;
		int m_Feet = 0;
		TClock::time_point m_Start = TClock::now();
	};

	inline std::deque<SToast> g_Queue;

	inline void Push(const SToast &Toast)
	{
		auto &Queue = g_Queue;
		const auto It = std::find_if(Queue.begin(), Queue.end(), [&](const SToast &Old) {
			return Old.m_Name == Toast.m_Name && Old.m_Map == Toast.m_Map;
		});
		if(It != Queue.end())
		{
			if(Toast.m_Start - It->m_Start < std::chrono::seconds(5) &&
				(Toast.m_Kind == EKind::ONLINE || It->m_Kind == Toast.m_Kind))
				return;
			Queue.erase(It);
		}
		if(Queue.size() >= 3)
			Queue.pop_front();
		Queue.push_back(Toast);
	}

	inline bool IsGreeting(std::string_view Text)
	{
		const auto First = Text.find_first_not_of(" \t");
		if(First == Text.npos)
			return false;
		Text.remove_prefix(First);
		Text = Text.substr(0, Text.find_last_not_of(" \t!.,?") + 1);
		int Count = 0;
		while(!Text.empty() && Count < 4)
		{
			if(Text[0] == 'q' || Text[0] == 'Q')
				Text.remove_prefix(1);
			else if(Text.substr(0, 2) == "й" || Text.substr(0, 2) == "Й")
				Text.remove_prefix(2);
			else
				return false;
			++Count;
		}
		return Count > 0 && Text.empty();
	}
}
