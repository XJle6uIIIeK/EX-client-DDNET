#ifndef GAME_CLIENT_BESTCLIENT_CLIENT_BADGES_H
#define GAME_CLIENT_BESTCLIENT_CLIENT_BADGES_H
#include "browser_cache.h"
#include <engine/graphics.h>
#include <game/client/component.h>
#include <memory>

class CClientBadges : public CComponent
{
	CBrowserCache m_Cache;
	std::shared_ptr<class IHttpRequest> m_pRequest;
	int64_t m_Refresh = 0;
	int64_t m_Expiry = 0;
	IGraphics::CTextureHandle m_aIcons[CBrowserCache::COUNT - 1];

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnUpdate() override;
	void OnShutdown() override;
	int Badge(int ClientId) const;
	int Identify(const char *pAddress, const char *pName, int Body, int Feet) const;
	void Draw(int Badge, float X, float Y, float Size, float Alpha);
};
#endif
