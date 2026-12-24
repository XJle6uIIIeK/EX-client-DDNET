#pragma once

#include <map>
#include <string>

namespace ClientBadgeSort
{
	inline int g_Selected = 0;
	inline std::map<std::string, int, std::less<>> g_Counts;

	inline int Count(const char *pAddress, int ExCount)
	{
		if(g_Selected == 0)
			return ExCount;
		const auto It = g_Counts.find(pAddress);
		return It == g_Counts.end() ? 0 : It->second;
	}
}
