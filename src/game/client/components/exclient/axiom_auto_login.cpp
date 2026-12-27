// 请抬头享受阳光｜日子很好 我很我---------致咩子
#include "axiom_auto_login.h"

#include <base/str.h>
#include <base/system.h>

#include <engine/client.h>
#include <engine/serverbrowser.h>
#include <engine/shared/config.h>

#include <generated/protocol.h>

#include <game/client/components/chat.h>
#include <game/client/gameclient.h>
#include <game/localization.h>

const char *CExAxiomAutoLogin::CurrentCommunityId() const
{
	// 直连服务器可能不在服务器列表中；在线后的 ServerInfo 是当前连接的权威来源。
	if(Client()->State() == IClient::STATE_ONLINE)
	{
		const char *pCurrentCommunityId = Client()->ServerInfo().m_aCommunityId;
		if(pCurrentCommunityId[0] != '\0')
			return pCurrentCommunityId;
	}

	IServerBrowser *pServerBrowser = ServerBrowser();
	if(!pServerBrowser)
		return nullptr;

	const char *pCommunityId = nullptr;
	const NETADDR *pServerAddr = Client()->ServerAddress();
	const IServerBrowser::CServerEntry *pEntry = pServerAddr ? pServerBrowser->Find(*pServerAddr) : nullptr;
	if(pEntry)
		pCommunityId = pEntry->m_Info.m_aCommunityId;
	else if(GameClient()->m_ConnectServerInfo)
		pCommunityId = GameClient()->m_ConnectServerInfo->m_aCommunityId;

	if(!pCommunityId || pCommunityId[0] == '\0')
		return nullptr;
	return pCommunityId;
}

bool CExAxiomAutoLogin::IsAxiomCommunity() const
{
	return false;
}

void CExAxiomAutoLogin::EnableDummyReconnectForServer()
{
	// Axiom account services are disabled.
}

void CExAxiomAutoLogin::DisableDummyReconnectForServer()
{
	m_DummyLoginState = {};
	m_aDummyAutoLoginServer[0] = '\0';
}

void CExAxiomAutoLogin::ResetState()
{
	m_AutoLoginState = {};
	m_aAutoLoginServer[0] = '\0';
	m_DummyLoginState = {};
	m_PasswordHintAnnounced = false;
	m_ExhaustionAnnounced = false;
	m_aDummyAutoLoginServer[0] = '\0';
}

void CExAxiomAutoLogin::TrySendLogin()
{
	// Axiom account services are disabled.
}

void CExAxiomAutoLogin::TrySendDummyLogin()
{
	// Axiom account services are disabled.
}

void CExAxiomAutoLogin::OnMessage(int MsgType, void *pRawMsg)
{
	// Axiom account services are disabled.
}

void CExAxiomAutoLogin::OnUpdate()
{
	// Axiom account services are disabled.
}

void CExAxiomAutoLogin::OnStateChange(int NewState, int OldState)
{
	CComponent::OnStateChange(NewState, OldState);
	// 地图切换通常是 ONLINE -> LOADING -> ONLINE，同一连接的认证状态应保留。
	if(NewState == IClient::STATE_OFFLINE || NewState == IClient::STATE_DEMOPLAYBACK || OldState == IClient::STATE_DEMOPLAYBACK)
		ResetState();
}
