// Adapted from BestProjectTeam/BestClient e1a4901.
#ifndef GAME_CLIENT_BESTCLIENT_BROWSER_CACHE_H
#define GAME_CLIENT_BESTCLIENT_BROWSER_CACHE_H
#include <string>
#include <unordered_map>

class CBrowserCache
{
	std::unordered_map<std::string, std::unordered_map<std::string, int>> m_Players;
public:
	enum { NONE, BEST, DEVELOPER, LIGHT, RUSH, FAKE, EX, COUNT };
	bool Load(const struct _json_value &Json);
	void Clear() { m_Players.clear(); }
	int Badge(const char *pAddress, const char *pName) const;
};
#endif
