#include "client_badges.h"
#include <engine/shared/indicator_server_ca.h>
#include "marker.h"

#include <base/time.h>
#include <engine/external/json-parser/json.h>
#include <engine/shared/config.h>
#include <engine/http.h>
#include <engine/storage.h>
#include <game/client/gameclient.h>

void CClientBadges::OnInit()
{
	const char *apFiles[] = {"qmclient/best.png", "qmclient/best_dev.png", "qmclient/best_light.png", "qmclient/rushie.png"};
	for(size_t i = 0; i < std::size(apFiles); ++i)
		m_aIcons[i] = Graphics()->LoadTexture(apFiles[i], IStorage::TYPE_ALL);
}

void CClientBadges::OnUpdate()
{
	if(!g_Config.m_ExDetectBest)
	{
		if(m_pRequest)
			m_pRequest->Abort();
		m_pRequest.reset();
		if(m_Expiry)
			m_Cache.Clear();
		m_Expiry = 0;
		return;
	}
	const int64_t Now = time_get();
	if(m_Expiry && Now >= m_Expiry)
	{
		m_Cache.Clear();
		m_Expiry = 0;
	}
	if(m_pRequest && m_pRequest->Done())
	{
		if(m_pRequest->State() == EHttpState::DONE)
		{
			if(json_value *pJson = m_pRequest->ResultJson())
			{
				if(m_Cache.Load(*pJson))
					m_Expiry = Now + time_freq() * 60;
				json_value_free(pJson);
			}
		}
		m_pRequest.reset();
	}
	if(!m_pRequest && Now >= m_Refresh)
	{
		m_Refresh = Now + time_freq() * 15;
		m_pRequest = HttpGet(INDICATOR_SERVER_URL);
		m_pRequest->MaxResponseSize(8 * 1024 * 1024);
		m_pRequest->Timeout(CTimeout{10000, 0, 500, 5});
		Http()->Run(m_pRequest);
	}
}

void CClientBadges::OnShutdown()
{
	if(m_pRequest)
		m_pRequest->Abort();
	m_pRequest.reset();
	for(auto &Icon : m_aIcons)
		if(Icon.IsValid())
			Graphics()->UnloadTexture(&Icon);
}

int CClientBadges::Identify(const char *pAddress, const char *pName, int Body, int Feet) const
{
	if(g_Config.m_ExDetectBest)
	{
		const int Best = m_Cache.Badge(pAddress, pName);
		if(Best)
			return Best;
	}
	return g_Config.m_ExDetectRush && BestClientHasRushieMarker(Body, Feet) ? CBrowserCache::RUSH : CBrowserCache::NONE;
}

int CClientBadges::Badge(int ClientId) const
{
	if(ClientId < 0 || ClientId >= MAX_CLIENTS || !GameClient()->m_aClients[ClientId].m_Active)
		return 0;
	const auto &Player = GameClient()->m_aClients[ClientId];
	return Identify(Client()->ServerInfo().m_aAddress, Player.m_aName, Player.m_ColorBody, Player.m_ColorFeet);
}

void CClientBadges::Draw(int Badge, float X, float Y, float Size, float Alpha)
{
	if(Badge == CBrowserCache::FAKE)
	{
		Graphics()->TextureClear();
		Graphics()->DrawRect(X, Y, Size, Size, ColorRGBA(1.0f, 0.48f, 0.15f, Alpha), IGraphics::CORNER_ALL, Size * 0.5f);
		const ColorRGBA Ink(0.12f, 0.05f, 0.02f, Alpha);
		Graphics()->DrawRect(X + Size * 0.42f, Y + Size * 0.16f, Size * 0.16f, Size * 0.43f, Ink, IGraphics::CORNER_ALL, Size * 0.07f);
		Graphics()->DrawRect(X + Size * 0.42f, Y + Size * 0.68f, Size * 0.16f, Size * 0.16f, Ink, IGraphics::CORNER_ALL, Size * 0.08f);
		return;
	}
	if(Badge <= 0 || Badge >= CBrowserCache::COUNT || !m_aIcons[Badge - 1].IsValid())
		return;
	Graphics()->TextureSet(m_aIcons[Badge - 1]);
	Graphics()->QuadsBegin();
	Graphics()->SetColor(1, 1, 1, Alpha);
	IGraphics::CQuadItem Quad(X, Y, Size, Size);
	Graphics()->QuadsDrawTL(&Quad, 1);
	Graphics()->QuadsEnd();
	Graphics()->TextureClear();
}
