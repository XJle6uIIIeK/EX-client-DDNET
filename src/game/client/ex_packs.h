#pragma once

#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/shared/ex_peers.h>
#include <generated/protocol.h>
#include <array>
#include <map>

namespace ExPeers
{
using Texture = IGraphics::CTextureHandle;
constexpr int HOOK_HEAD = NUM_WEAPONS + NUM_EMOTICONS;
constexpr int HOOK_CHAIN = HOOK_HEAD + 1;
constexpr int PROJECTILES = HOOK_CHAIN + 1;
constexpr int MUZZLES = PROJECTILES + 4;
constexpr int TEXTURE_COUNT = MUZZLES + 9;
inline int Muzzle(int Weapon, int Index)
{
	if(Index < 0 || Index >= 3)
		return -1;
	switch(Weapon)
	{
	case WEAPON_GUN: return MUZZLES + Index;
	case WEAPON_SHOTGUN: return MUZZLES + 3 + Index;
	case WEAPON_NINJA: return MUZZLES + 6 + Index;
	default: return -1;
	}
}
struct CPack
{
	std::vector<uint8_t> m_vBytes;
	uint32_t m_Crc = 0;
};
struct CPeer
{
	int m_Client = -1, m_OtherClient = -1;
	std::string m_Name, m_OtherName;
	bool m_Voice = false;
	int64_t m_LastSeen = 0, m_OtherUntil = 0, m_NextEmote = 0;
	std::array<uint32_t, 2> m_Crc{};
	std::array<int64_t, 2> m_NextSend{}, m_NextLoad{};
	std::array<Texture, TEXTURE_COUNT> m_Textures;

	void Clear(IGraphics *pGraphics)
	{
		for(auto &Handle : m_Textures)
			if(Handle.IsValid())
				pGraphics->UnloadTexture(&Handle);
		*this = {};
	}
};
inline std::map<Id, CPeer> Peers;
inline std::array<CPack, 2> Local;
inline bool SyncPack(int Kind)
{
	return Enabled && (Kind == 0 ? g_Config.m_ExSyncGuns : g_Config.m_ExSyncEmotes);
}
inline Texture Select(int Client, int Offset, Texture Fallback)
{
	if(Client >= 0 && Offset >= 0 && Offset < TEXTURE_COUNT && SyncPack(Offset >= NUM_WEAPONS && Offset < HOOK_HEAD))
		for(auto &[User, Peer] : Peers)
			if((Peer.m_Client == Client || Peer.m_OtherClient == Client) && Peer.m_Textures[Offset].IsValid())
				return Peer.m_Textures[Offset];
	return Fallback;
}

inline int Width(int Kind) { return Kind ? 256 : 512; }
inline constexpr int HEIGHT = 256;
}
