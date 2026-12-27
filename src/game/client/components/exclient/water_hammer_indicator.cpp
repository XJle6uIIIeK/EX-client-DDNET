#include "water_hammer_indicator.h"

#include <engine/shared/config.h>

#include <game/client/gameclient.h>
#include <game/collision.h>
#include <game/gamecore.h>

#include <algorithm>

void CExWaterHammerIndicator::OnReset()
{
	std::fill(m_aInputs.begin(), m_aInputs.end(), SExWaterHammerInputState{});
}

void CExWaterHammerIndicator::OnNewSnapshot()
{
	for(int ClientId = 0; ClientId < MAX_CLIENTS; ++ClientId)
	{
		if(!CanUseRemoteInput(ClientId))
			m_aInputs[ClientId] = SExWaterHammerInputState{};
	}
}

void CExWaterHammerIndicator::OnPreInput(const CNetMsg_Sv_PreInput &Message)
{
	if(Message.m_Owner < 0 || Message.m_Owner >= MAX_CLIENTS)
		return;

	m_aInputs[Message.m_Owner].Update(Message);
}

bool CExWaterHammerIndicator::CanUseRemoteInput(const int ClientId) const
{
	if(Client()->State() != IClient::STATE_ONLINE || ClientId < 0 || ClientId >= MAX_CLIENTS)
		return false;

	const int LocalClientId = GameClient()->m_Snap.m_LocalClientId;
	if(LocalClientId < 0 || LocalClientId >= MAX_CLIENTS || ClientId == LocalClientId)
		return false;

	const auto &ClientData = GameClient()->m_aClients[ClientId];
	return ClientData.m_Active && !ClientData.m_Spec &&
	       !GameClient()->m_aClients[LocalClientId].m_Spec &&
	       GameClient()->m_Snap.m_aCharacters[LocalClientId].m_Active &&
	       GameClient()->m_Snap.m_aCharacters[ClientId].m_Active &&
	       GameClient()->m_Teams.Team(ClientId) == GameClient()->m_Teams.Team(LocalClientId);
}

SExWaterDirectionState CExWaterHammerIndicator::DirectionInputs(const int ClientId) const
{
	if(ClientId < 0 || ClientId >= MAX_CLIENTS)
		return {};

	const auto &Character = GameClient()->m_Snap.m_aCharacters[ClientId];
	const auto &ClientData = GameClient()->m_aClients[ClientId];
	// 方向箭头沿用“显示按键”设置，不受卡锤、卡钩高亮开关影响。
	return ExResolveWaterDirection(ClientData.m_FreezeEnd, ClientData.m_LiveFrozen,
		Character.m_Cur.m_Direction, Character.m_Cur.m_Jumped,
		CanUseRemoteInput(ClientId) ? m_aInputs[ClientId] : SExWaterHammerInputState{});
}

bool CExWaterHammerIndicator::IsInPenaltyArea(const vec2 Position) const
{
	return ExIsWaterHammerPenaltyArea(*Collision(), Position);
}

SExWaterHeldState CExWaterHammerIndicator::MarkedInputs(const int ClientId) const
{
	if(!g_Config.m_ExWaterHammerHighlight || Client()->State() != IClient::STATE_ONLINE || ClientId < 0 || ClientId >= MAX_CLIENTS)
		return {};

	const int LocalClientId = GameClient()->m_Snap.m_LocalClientId;
	if(LocalClientId < 0 || LocalClientId >= MAX_CLIENTS)
		return {};

	const CGameClient::CClientData &ClientData = GameClient()->m_aClients[ClientId];
	if(!ClientData.m_Active || ClientData.m_Spec || !GameClient()->m_Snap.m_aCharacters[ClientId].m_Active)
		return {};

	const bool IsCurrent = ClientId == LocalClientId;
	const bool IsOtherLocal = Client()->DummyConnected() && ClientId == GameClient()->m_aLocalIds[!g_Config.m_ClDummy];
	if(!ExWaterInputScopeAllows(static_cast<EExWaterInputScope>(g_Config.m_ExWaterInputScope), IsCurrent || IsOtherLocal))
		return {};

	const CNetObj_PlayerInput *pLocalInput = nullptr;
	if(IsCurrent)
		pLocalInput = &GameClient()->m_Controls.m_aInputData[g_Config.m_ClDummy];
	else if(IsOtherLocal)
		pLocalInput = g_Config.m_ClDummyHammer ? &GameClient()->m_HammerInput : &GameClient()->m_DummyInput;
	else if(!CanUseRemoteInput(ClientId))
		return {};

	return {
		ExShouldMarkWaterHammer(ClientData.m_FreezeEnd, ClientData.m_LiveFrozen, ClientData.m_RenderCur.m_Weapon, m_aInputs[ClientId], pLocalInput),
		ExShouldMarkWaterHook(ClientData.m_FreezeEnd, ClientData.m_LiveFrozen, m_aInputs[ClientId], pLocalInput),
	};
}

std::optional<ColorRGBA> CExWaterHammerIndicator::HighlightColor(const int ClientId) const
{
	return MarkedInputs(ClientId).HighlightColor(g_Config.m_ExWaterHammerColor, g_Config.m_ExWaterHookColor);
}
