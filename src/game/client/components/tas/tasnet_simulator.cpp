#include "tasnet_simulator.h"

#include <base/system.h>

#include <game/collision.h>
#include <game/mapitems.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
	void HashCombine(size_t &H, size_t V)
	{
		H ^= V + 0x9e3779b9 + (H << 6) + (H >> 2);
	}

	size_t HashVec2(const vec2 &V)
	{
		size_t H = 0;
		HashCombine(H, std::hash<float>{}(V.x));
		HashCombine(H, std::hash<float>{}(V.y));
		return H;
	}

	float ClampFloat(float V, float MinV, float MaxV)
	{
		return std::max(MinV, std::min(V, MaxV));
	}

	bool GetSwitchStateValue(const std::vector<CTasSwitchState> &vStates, int Number, bool &OutActive)
	{
		auto It = std::lower_bound(vStates.begin(), vStates.end(), CTasSwitchState(Number, false));
		if(It == vStates.end() || It->m_Number != Number)
			return false;
		OutActive = It->m_Active;
		return true;
	}

	void SetSwitchStateValue(std::vector<CTasSwitchState> &vStates, int Number, bool Active)
	{
		auto It = std::lower_bound(vStates.begin(), vStates.end(), CTasSwitchState(Number, false));
		if(It != vStates.end() && It->m_Number == Number)
			It->m_Active = Active;
		else
			vStates.insert(It, CTasSwitchState{Number, Active});
	}

	float ProjectileCurvatureAccel(float Curvature)
	{
		return (Curvature / 10000.0f) * 2.0f;
	}

	int QuantStateFloat(float V)
	{
		return (int)std::lround(V * 256.0f);
	}

	int QuantActionAngle(float A)
	{
		const float Pi = 3.14159265358979323846f;
		const float TwoPi = 2.0f * Pi;
		while(A < 0.0f)
			A += TwoPi;
		while(A >= TwoPi)
			A -= TwoPi;
		return (int)std::lround(A / TwoPi * 2047.0f);
	}

	uint64_t HashSwitchStatesExact(const std::vector<CTasSwitchState> &vStates)
	{
		uint64_t H = 1469598103934665603ull;
		for(const auto &Sw : vStates)
		{
			H ^= (uint64_t)(uint32_t)Sw.m_Number + 0x9e3779b97f4a7c15ull + (H << 6) + (H >> 2);
			H ^= (uint64_t)(Sw.m_Active ? 1u : 0u) + 0x9e3779b97f4a7c15ull + (H << 6) + (H >> 2);
		}
		return H;
	}
}

CTasAction::CTasAction() :
	m_Direction(0),
	m_Jump(false),
	m_Hook(false),
	m_Fire(false),
	m_WantedWeapon(0),
	m_TargetAngle(0.0f)
{
}

bool CTasAction::operator==(const CTasAction &Other) const
{
	return m_Direction == Other.m_Direction &&
	       m_Jump == Other.m_Jump &&
	       m_Hook == Other.m_Hook &&
	       m_Fire == Other.m_Fire &&
	       m_WantedWeapon == Other.m_WantedWeapon &&
	       m_TargetAngle == Other.m_TargetAngle;
}

CTasSwitchState::CTasSwitchState() :
	m_Number(0),
	m_Active(false)
{
}

CTasSwitchState::CTasSwitchState(int Number, bool Active) :
	m_Number(Number),
	m_Active(Active)
{
}

bool CTasSwitchState::operator==(const CTasSwitchState &Other) const
{
	return m_Number == Other.m_Number && m_Active == Other.m_Active;
}

bool CTasSwitchState::operator<(const CTasSwitchState &Other) const
{
	return m_Number < Other.m_Number;
}

CTasProjectile::CTasProjectile() :
	m_Pos(0.0f, 0.0f),
	m_StartPos(0.0f, 0.0f),
	m_Direction(0.0f, 0.0f),
	m_Type(0),
	m_LifeSpan(0),
	m_StartTick(0),
	m_Explosive(false),
	m_Curvature(0.0f),
	m_Speed(0.0f),
	m_BouncesLeft(0)
{
}

bool CTasProjectile::operator==(const CTasProjectile &Other) const
{
	return m_Pos == Other.m_Pos &&
	       m_StartPos == Other.m_StartPos &&
	       m_Direction == Other.m_Direction &&
	       m_Type == Other.m_Type &&
	       m_LifeSpan == Other.m_LifeSpan &&
	       m_StartTick == Other.m_StartTick &&
	       m_Explosive == Other.m_Explosive &&
	       m_Curvature == Other.m_Curvature &&
	       m_Speed == Other.m_Speed &&
	       m_BouncesLeft == Other.m_BouncesLeft;
}

CTasState::CTasState() :
	m_Pos(0.0f, 0.0f),
	m_Vel(0.0f, 0.0f),
	m_HookPos(0.0f, 0.0f),
	m_HookDir(0.0f, 0.0f),
	m_HookTeleBase(0.0f, 0.0f),
	m_HookTick(0),
	m_HookState(HOOK_IDLE),
	m_NewHook(false),
	m_Jumped(0),
	m_JumpedTotal(0),
	m_Jumps(2),
	m_Direction(0),
	m_Angle(0),
	m_ActiveWeapon(0),
	m_AttackTick(0),
	m_Jetpack(false),
	m_CollisionDisabled(false),
	m_EndlessHook(false),
	m_EndlessJump(false),
	m_HookHitDisabled(false),
	m_Super(false),
	m_Solo(false),
	m_DeepFrozen(false),
	m_LiveFrozen(false),
	m_IsInFreeze(false),
	m_FreezeTime(0),
	m_Grounded(false),
	m_Alive(true),
	m_TuneZone(0)
{
	for(int i = 0; i < NUM_WEAPONS; i++)
	{
		m_aWeapons[i] = false;
		m_aReloadTimer[i] = 0;
	}
	m_aWeapons[WEAPON_HAMMER] = true;
	m_aWeapons[WEAPON_GUN] = true;
}

void CTasState::FromCore(const CCharacterCore &Core)
{
	m_Pos = Core.m_Pos;
	m_Vel = Core.m_Vel;
	m_HookPos = Core.m_HookPos;
	m_HookDir = Core.m_HookDir;
	m_HookTeleBase = Core.m_HookTeleBase;
	m_HookTick = Core.m_HookTick;
	m_HookState = Core.m_HookState;
	m_NewHook = Core.m_NewHook;
	m_Jumped = Core.m_Jumped;
	m_JumpedTotal = Core.m_JumpedTotal;
	m_Jumps = Core.m_Jumps;
	m_Direction = Core.m_Direction;
	m_Angle = Core.m_Angle;
	m_ActiveWeapon = Core.m_ActiveWeapon;
	for(int i = 0; i < NUM_WEAPONS; i++)
		m_aWeapons[i] = Core.m_aWeapons[i].m_Got;
	m_Jetpack = Core.m_Jetpack;
	m_CollisionDisabled = Core.m_CollisionDisabled;
	m_EndlessHook = Core.m_EndlessHook;
	m_EndlessJump = Core.m_EndlessJump;
	m_HookHitDisabled = Core.m_HookHitDisabled;
	m_Super = Core.m_Super;
	m_Solo = Core.m_Solo;
	m_DeepFrozen = Core.m_DeepFrozen;
	m_LiveFrozen = Core.m_LiveFrozen;
	m_IsInFreeze = Core.m_IsInFreeze;
}

void CTasState::ToCore(CCharacterCore &Core) const
{
	Core.m_Pos = m_Pos;
	Core.m_Vel = m_Vel;
	Core.m_HookPos = m_HookPos;
	Core.m_HookDir = m_HookDir;
	Core.m_HookTeleBase = m_HookTeleBase;
	Core.m_HookTick = m_HookTick;
	Core.m_HookState = m_HookState;
	Core.m_NewHook = m_NewHook;
	Core.m_Jumped = m_Jumped;
	Core.m_JumpedTotal = m_JumpedTotal;
	Core.m_Jumps = m_Jumps;
	Core.m_Direction = m_Direction;
	Core.m_Angle = m_Angle;
	Core.m_ActiveWeapon = m_ActiveWeapon;
	for(int i = 0; i < NUM_WEAPONS; i++)
		Core.m_aWeapons[i].m_Got = m_aWeapons[i];
	Core.m_Jetpack = m_Jetpack;
	Core.m_CollisionDisabled = m_CollisionDisabled;
	Core.m_EndlessHook = m_EndlessHook;
	Core.m_EndlessJump = m_EndlessJump;
	Core.m_HookHitDisabled = m_HookHitDisabled;
	Core.m_Super = m_Super;
	Core.m_Solo = m_Solo;
	Core.m_DeepFrozen = m_DeepFrozen;
	Core.m_LiveFrozen = m_LiveFrozen;
	Core.m_IsInFreeze = m_IsInFreeze;
}

bool CTasState::operator==(const CTasState &Other) const
{
	if(m_Pos != Other.m_Pos || m_Vel != Other.m_Vel)
		return false;
	if(m_HookPos != Other.m_HookPos || m_HookDir != Other.m_HookDir || m_HookTeleBase != Other.m_HookTeleBase)
		return false;
	if(m_HookTick != Other.m_HookTick || m_HookState != Other.m_HookState || m_NewHook != Other.m_NewHook)
		return false;
	if(m_Jumped != Other.m_Jumped || m_JumpedTotal != Other.m_JumpedTotal || m_Jumps != Other.m_Jumps)
		return false;
	if(m_Direction != Other.m_Direction || m_Angle != Other.m_Angle)
		return false;
	if(m_ActiveWeapon != Other.m_ActiveWeapon || m_AttackTick != Other.m_AttackTick)
		return false;

	for(int i = 0; i < NUM_WEAPONS; i++)
	{
		if(m_aWeapons[i] != Other.m_aWeapons[i] || m_aReloadTimer[i] != Other.m_aReloadTimer[i])
			return false;
	}

	if(m_Jetpack != Other.m_Jetpack ||
		m_CollisionDisabled != Other.m_CollisionDisabled ||
		m_EndlessHook != Other.m_EndlessHook ||
		m_EndlessJump != Other.m_EndlessJump ||
		m_HookHitDisabled != Other.m_HookHitDisabled ||
		m_Super != Other.m_Super ||
		m_Solo != Other.m_Solo)
	{
		return false;
	}

	if(m_DeepFrozen != Other.m_DeepFrozen ||
		m_LiveFrozen != Other.m_LiveFrozen ||
		m_IsInFreeze != Other.m_IsInFreeze ||
		m_FreezeTime != Other.m_FreezeTime)
	{
		return false;
	}

	if(m_Grounded != Other.m_Grounded || m_Alive != Other.m_Alive || m_TuneZone != Other.m_TuneZone)
		return false;

	if(m_vProjectiles.size() != Other.m_vProjectiles.size())
		return false;
	for(size_t i = 0; i < m_vProjectiles.size(); i++)
	{
		if(!(m_vProjectiles[i] == Other.m_vProjectiles[i]))
			return false;
	}

	return m_vSwitchStates == Other.m_vSwitchStates;
}

size_t CTasStateActionHash::operator()(const std::pair<CTasState, CTasAction> &p) const
{
	size_t H = 0;

	HashCombine(H, HashVec2(p.first.m_Pos));
	HashCombine(H, HashVec2(p.first.m_Vel));
	HashCombine(H, HashVec2(p.first.m_HookPos));
	HashCombine(H, HashVec2(p.first.m_HookDir));
	HashCombine(H, HashVec2(p.first.m_HookTeleBase));
	HashCombine(H, std::hash<int>{}(p.first.m_HookTick));
	HashCombine(H, std::hash<int>{}(p.first.m_HookState));
	HashCombine(H, std::hash<bool>{}(p.first.m_NewHook));
	HashCombine(H, std::hash<int>{}(p.first.m_Jumped));
	HashCombine(H, std::hash<int>{}(p.first.m_JumpedTotal));
	HashCombine(H, std::hash<int>{}(p.first.m_Jumps));
	HashCombine(H, std::hash<int>{}(p.first.m_Direction));
	HashCombine(H, std::hash<int>{}(p.first.m_Angle));
	HashCombine(H, std::hash<int>{}(p.first.m_ActiveWeapon));
	HashCombine(H, std::hash<int>{}(p.first.m_AttackTick));

	for(int i = 0; i < NUM_WEAPONS; i++)
	{
		HashCombine(H, std::hash<bool>{}(p.first.m_aWeapons[i]));
		HashCombine(H, std::hash<int>{}(p.first.m_aReloadTimer[i]));
	}

	HashCombine(H, std::hash<bool>{}(p.first.m_Jetpack));
	HashCombine(H, std::hash<bool>{}(p.first.m_CollisionDisabled));
	HashCombine(H, std::hash<bool>{}(p.first.m_EndlessHook));
	HashCombine(H, std::hash<bool>{}(p.first.m_EndlessJump));
	HashCombine(H, std::hash<bool>{}(p.first.m_HookHitDisabled));
	HashCombine(H, std::hash<bool>{}(p.first.m_Super));
	HashCombine(H, std::hash<bool>{}(p.first.m_Solo));
	HashCombine(H, std::hash<bool>{}(p.first.m_DeepFrozen));
	HashCombine(H, std::hash<bool>{}(p.first.m_LiveFrozen));
	HashCombine(H, std::hash<bool>{}(p.first.m_IsInFreeze));
	HashCombine(H, std::hash<int>{}(p.first.m_FreezeTime));
	HashCombine(H, std::hash<bool>{}(p.first.m_Grounded));
	HashCombine(H, std::hash<bool>{}(p.first.m_Alive));
	HashCombine(H, std::hash<int>{}(p.first.m_TuneZone));

	for(const auto &Proj : p.first.m_vProjectiles)
	{
		HashCombine(H, HashVec2(Proj.m_Pos));
		HashCombine(H, HashVec2(Proj.m_StartPos));
		HashCombine(H, HashVec2(Proj.m_Direction));
		HashCombine(H, std::hash<int>{}(Proj.m_Type));
		HashCombine(H, std::hash<int>{}(Proj.m_LifeSpan));
		HashCombine(H, std::hash<int>{}(Proj.m_StartTick));
		HashCombine(H, std::hash<bool>{}(Proj.m_Explosive));
		HashCombine(H, std::hash<float>{}(Proj.m_Curvature));
		HashCombine(H, std::hash<float>{}(Proj.m_Speed));
		HashCombine(H, std::hash<int>{}(Proj.m_BouncesLeft));
	}

	for(const auto &Sw : p.first.m_vSwitchStates)
	{
		HashCombine(H, std::hash<int>{}(Sw.m_Number));
		HashCombine(H, std::hash<bool>{}(Sw.m_Active));
	}

	HashCombine(H, std::hash<int>{}(p.second.m_Direction));
	HashCombine(H, std::hash<bool>{}(p.second.m_Jump));
	HashCombine(H, std::hash<bool>{}(p.second.m_Hook));
	HashCombine(H, std::hash<bool>{}(p.second.m_Fire));
	HashCombine(H, std::hash<int>{}(p.second.m_WantedWeapon));
	HashCombine(H, std::hash<float>{}(p.second.m_TargetAngle));

	return H;
}

bool CTasStateActionEqual::operator()(const std::pair<CTasState, CTasAction> &a, const std::pair<CTasState, CTasAction> &b) const
{
	return a.first == b.first && a.second == b.second;
}

bool CSimCache::CKey::operator==(const CKey &Other) const
{
	return m_PosX == Other.m_PosX &&
	       m_PosY == Other.m_PosY &&
	       m_VelX == Other.m_VelX &&
	       m_VelY == Other.m_VelY &&
	       m_HookPosX == Other.m_HookPosX &&
	       m_HookPosY == Other.m_HookPosY &&
	       m_HookDirX == Other.m_HookDirX &&
	       m_HookDirY == Other.m_HookDirY &&
	       m_HookTeleBaseX == Other.m_HookTeleBaseX &&
	       m_HookTeleBaseY == Other.m_HookTeleBaseY &&
	       m_HookTick == Other.m_HookTick &&
	       m_HookState == Other.m_HookState &&
	       m_Jumped == Other.m_Jumped &&
	       m_JumpedTotal == Other.m_JumpedTotal &&
	       m_Jumps == Other.m_Jumps &&
	       m_Direction == Other.m_Direction &&
	       m_Angle == Other.m_Angle &&
	       m_ActiveWeapon == Other.m_ActiveWeapon &&
	       m_AttackTick == Other.m_AttackTick &&
	       m_aReloadTimer == Other.m_aReloadTimer &&
	       m_WeaponsMask == Other.m_WeaponsMask &&
	       m_NewHook == Other.m_NewHook &&
	       m_Jetpack == Other.m_Jetpack &&
	       m_CollisionDisabled == Other.m_CollisionDisabled &&
	       m_EndlessHook == Other.m_EndlessHook &&
	       m_EndlessJump == Other.m_EndlessJump &&
	       m_HookHitDisabled == Other.m_HookHitDisabled &&
	       m_Super == Other.m_Super &&
	       m_Solo == Other.m_Solo &&
	       m_DeepFrozen == Other.m_DeepFrozen &&
	       m_LiveFrozen == Other.m_LiveFrozen &&
	       m_IsInFreeze == Other.m_IsInFreeze &&
	       m_Grounded == Other.m_Grounded &&
	       m_Alive == Other.m_Alive &&
	       m_FreezeTime == Other.m_FreezeTime &&
	       m_TuneZone == Other.m_TuneZone &&
	       m_SwitchHash == Other.m_SwitchHash &&
	       m_SwitchCount == Other.m_SwitchCount &&
	       m_ActionDirection == Other.m_ActionDirection &&
	       m_ActionJump == Other.m_ActionJump &&
	       m_ActionHook == Other.m_ActionHook &&
	       m_ActionFire == Other.m_ActionFire &&
	       m_ActionWantedWeapon == Other.m_ActionWantedWeapon &&
	       m_ActionAngle == Other.m_ActionAngle;
}


size_t CSimCache::CKeyHash::operator()(const CKey &Key) const
{
	size_t H = 1469598103934665603ull;

	auto Mix = [&](uint64_t V) {
		H ^= (size_t)V + 0x9e3779b97f4a7c15ull + (H << 6) + (H >> 2);
	};

	Mix((uint32_t)Key.m_PosX);
	Mix((uint32_t)Key.m_PosY);
	Mix((uint32_t)Key.m_VelX);
	Mix((uint32_t)Key.m_VelY);
	Mix((uint32_t)Key.m_HookPosX);
	Mix((uint32_t)Key.m_HookPosY);
	Mix((uint32_t)Key.m_HookDirX);
	Mix((uint32_t)Key.m_HookDirY);
	Mix((uint32_t)Key.m_HookTeleBaseX);
	Mix((uint32_t)Key.m_HookTeleBaseY);
	Mix((uint32_t)Key.m_HookTick);
	Mix((uint32_t)Key.m_HookState);
	Mix((uint32_t)Key.m_Jumped);
	Mix((uint32_t)Key.m_JumpedTotal);
	Mix((uint32_t)Key.m_Jumps);
	Mix((uint32_t)Key.m_Direction);
	Mix((uint32_t)Key.m_Angle);
	Mix((uint32_t)Key.m_ActiveWeapon);
	Mix((uint32_t)Key.m_AttackTick);

	for(int Reload : Key.m_aReloadTimer)
		Mix((uint32_t)Reload);

	Mix(Key.m_WeaponsMask);
	Mix(Key.m_NewHook);
	Mix(Key.m_Jetpack);
	Mix(Key.m_CollisionDisabled);
	Mix(Key.m_EndlessHook);
	Mix(Key.m_EndlessJump);
	Mix(Key.m_HookHitDisabled);
	Mix(Key.m_Super);
	Mix(Key.m_Solo);
	Mix(Key.m_DeepFrozen);
	Mix(Key.m_LiveFrozen);
	Mix(Key.m_IsInFreeze);
	Mix(Key.m_Grounded);
	Mix(Key.m_Alive);
	Mix((uint32_t)Key.m_FreezeTime);
	Mix((uint32_t)Key.m_TuneZone);
	Mix(Key.m_SwitchHash);
	Mix((uint32_t)Key.m_SwitchCount);
	Mix((uint32_t)Key.m_ActionDirection);
	Mix(Key.m_ActionJump);
	Mix(Key.m_ActionHook);
	Mix(Key.m_ActionFire);
	Mix((uint32_t)Key.m_ActionWantedWeapon);
	Mix((uint32_t)Key.m_ActionAngle);

	return H;
}

bool CSimCache::BuildKey(const CTasState &State, const CTasAction &Action, CKey &OutKey) const
{
	if(!State.m_vProjectiles.empty())
		return false;

	OutKey.m_PosX = QuantStateFloat(State.m_Pos.x);
	OutKey.m_PosY = QuantStateFloat(State.m_Pos.y);
	OutKey.m_VelX = QuantStateFloat(State.m_Vel.x);
	OutKey.m_VelY = QuantStateFloat(State.m_Vel.y);
	OutKey.m_HookPosX = QuantStateFloat(State.m_HookPos.x);
	OutKey.m_HookPosY = QuantStateFloat(State.m_HookPos.y);
	OutKey.m_HookDirX = QuantStateFloat(State.m_HookDir.x);
	OutKey.m_HookDirY = QuantStateFloat(State.m_HookDir.y);
	OutKey.m_HookTeleBaseX = QuantStateFloat(State.m_HookTeleBase.x);
	OutKey.m_HookTeleBaseY = QuantStateFloat(State.m_HookTeleBase.y);
	OutKey.m_HookTick = State.m_HookTick;
	OutKey.m_HookState = State.m_HookState;
	OutKey.m_Jumped = State.m_Jumped;
	OutKey.m_JumpedTotal = State.m_JumpedTotal;
	OutKey.m_Jumps = State.m_Jumps;
	OutKey.m_Direction = State.m_Direction;
	OutKey.m_Angle = State.m_Angle;
	OutKey.m_ActiveWeapon = State.m_ActiveWeapon;
	OutKey.m_AttackTick = State.m_AttackTick;

	for(int i = 0; i < NUM_WEAPONS; i++)
		OutKey.m_aReloadTimer[(size_t)i] = State.m_aReloadTimer[i];

	uint32_t WeaponsMask = 0;
	for(int i = 0; i < NUM_WEAPONS; i++)
	{
		if(State.m_aWeapons[i])
			WeaponsMask |= (1u << i);
	}
	OutKey.m_WeaponsMask = WeaponsMask;

	OutKey.m_NewHook = State.m_NewHook ? 1 : 0;
	OutKey.m_Jetpack = State.m_Jetpack ? 1 : 0;
	OutKey.m_CollisionDisabled = State.m_CollisionDisabled ? 1 : 0;
	OutKey.m_EndlessHook = State.m_EndlessHook ? 1 : 0;
	OutKey.m_EndlessJump = State.m_EndlessJump ? 1 : 0;
	OutKey.m_HookHitDisabled = State.m_HookHitDisabled ? 1 : 0;
	OutKey.m_Super = State.m_Super ? 1 : 0;
	OutKey.m_Solo = State.m_Solo ? 1 : 0;
	OutKey.m_DeepFrozen = State.m_DeepFrozen ? 1 : 0;
	OutKey.m_LiveFrozen = State.m_LiveFrozen ? 1 : 0;
	OutKey.m_IsInFreeze = State.m_IsInFreeze ? 1 : 0;
	OutKey.m_Grounded = State.m_Grounded ? 1 : 0;
	OutKey.m_Alive = State.m_Alive ? 1 : 0;
	OutKey.m_FreezeTime = State.m_FreezeTime;
	OutKey.m_TuneZone = State.m_TuneZone;
	OutKey.m_SwitchHash = HashSwitchStatesExact(State.m_vSwitchStates);
	OutKey.m_SwitchCount = (int)State.m_vSwitchStates.size();

	OutKey.m_ActionDirection = Action.m_Direction;
	OutKey.m_ActionJump = Action.m_Jump ? 1 : 0;
	OutKey.m_ActionHook = Action.m_Hook ? 1 : 0;
	OutKey.m_ActionFire = Action.m_Fire ? 1 : 0;
	OutKey.m_ActionWantedWeapon = Action.m_WantedWeapon;
	OutKey.m_ActionAngle = QuantActionAngle(Action.m_TargetAngle);

	return true;
}

size_t CSimCache::ShardIndex(const CKey &Key) const
{
	return CKeyHash{}(Key) % SHARD_COUNT;
}

bool CSimCache::Get(const CTasState &State, const CTasAction &Action, CTasState &Out)
{
	CKey Key;
	if(!BuildKey(State, Action, Key))
		return false;

	CShard &Shard = m_aShards[ShardIndex(Key)];
	std::lock_guard<std::mutex> Lock(Shard.m_Mutex);

	auto It = Shard.m_Map.find(Key);
	if(It == Shard.m_Map.end())
		return false;

	Out = It->second;
	return true;
}

void CSimCache::Put(const CTasState &State, const CTasAction &Action, const CTasState &Result)
{
	CKey Key;
	if(!BuildKey(State, Action, Key))
		return;

	CShard &Shard = m_aShards[ShardIndex(Key)];
	std::lock_guard<std::mutex> Lock(Shard.m_Mutex);

	if(Shard.m_Map.size() >= MAX_SIZE / SHARD_COUNT)
		Shard.m_Map.clear();

	Shard.m_Map[Key] = Result;
}

void CSimCache::Clear()
{
	for(auto &Shard : m_aShards)
	{
		std::lock_guard<std::mutex> Lock(Shard.m_Mutex);
		Shard.m_Map.clear();
	}
}

size_t CSimCache::Size() const
{
	size_t Total = 0;
	for(const auto &Shard : m_aShards)
	{
		std::lock_guard<std::mutex> Lock(Shard.m_Mutex);
		Total += Shard.m_Map.size();
	}
	return Total;
}

CThreadPool::CThreadPool(int NumThreads) :
	m_Stop(false),
	m_ActiveTasks(0)
{
	for(int i = 0; i < NumThreads; i++)
	{
		m_vThreads.emplace_back([this]() {
			while(true)
			{
				std::function<void()> Task;
				{
					std::unique_lock<std::mutex> Lock(m_Mutex);
					m_Condition.wait(Lock, [this]() { return m_Stop.load() || !m_Tasks.empty(); });
					if(m_Stop.load() && m_Tasks.empty())
						return;
					Task = std::move(m_Tasks.front());
					m_Tasks.pop();
					m_ActiveTasks++;
				}

				Task();

				{
					std::lock_guard<std::mutex> Lock(m_Mutex);
					m_ActiveTasks--;
				}
				m_Done.notify_all();
			}
		});
	}
}

CThreadPool::~CThreadPool()
{
	{
		std::lock_guard<std::mutex> Lock(m_Mutex);
		m_Stop = true;
	}
	m_Condition.notify_all();

	for(auto &Thread : m_vThreads)
	{
		if(Thread.joinable())
			Thread.join();
	}
}

void CThreadPool::Submit(std::function<void()> Task)
{
	{
		std::lock_guard<std::mutex> Lock(m_Mutex);
		m_Tasks.push(std::move(Task));
	}
	m_Condition.notify_one();
}

void CThreadPool::WaitAll()
{
	std::unique_lock<std::mutex> Lock(m_Mutex);
	m_Done.wait(Lock, [this]() { return m_Tasks.empty() && m_ActiveTasks.load() == 0; });
}

CTasSimulatorWorker::CTasSimulatorWorker() :
	m_pCollision(nullptr),
	m_Initialized(false)
{
}

void CTasSimulatorWorker::Init(CCollision *pCollision, const CTuningParams &Tuning)
{
	m_pCollision = pCollision;
	m_Tuning = Tuning;
	m_ZoneTuning = Tuning;

	if(!m_pCollision)
	{
		m_Initialized = false;
		return;
	}

	for(auto &pCharacter : m_World.m_apCharacters)
		pCharacter = nullptr;
	m_World.m_pPrng = nullptr;

	m_Core.Init(&m_World, m_pCollision, &m_Teams);
	m_Core.Reset();
	m_Core.m_Id = 0;

	m_vDefaultSwitchStates.clear();
	m_vActiveSwitchStates.clear();
	m_Initialized = true;
}

void CTasSimulatorWorker::SetTuning(const CTuningParams &Tuning)
{
	m_Tuning = Tuning;
	m_ZoneTuning = Tuning;
}

void CTasSimulatorWorker::SetSwitchState(int Number, bool Active)
{
	SetSwitchStateValue(m_vDefaultSwitchStates, Number, Active);
}

bool CTasSimulatorWorker::GetSwitchState(int Number) const
{
	bool Active = false;
	return GetSwitchStateValue(m_vDefaultSwitchStates, Number, Active) && Active;
}

void CTasSimulatorWorker::ClearSwitchStates()
{
	m_vDefaultSwitchStates.clear();
	m_vActiveSwitchStates.clear();
}

void CTasSimulatorWorker::ImportSwitchStates(const CTasState &State)
{
	m_vActiveSwitchStates = m_vDefaultSwitchStates;
	for(const auto &Sw : State.m_vSwitchStates)
		SetSwitchStateValue(m_vActiveSwitchStates, Sw.m_Number, Sw.m_Active);
}

void CTasSimulatorWorker::ExportSwitchStates(CTasState &State) const
{
	State.m_vSwitchStates = m_vActiveSwitchStates;
}

bool CTasSimulatorWorker::IsGrounded(const CTasState &State) const
{
	if(!m_pCollision)
		return false;

	const float Hs = CCharacterCore::PhysicalSize() / 2.0f;
	return m_pCollision->CheckPoint(State.m_Pos.x + Hs, State.m_Pos.y + Hs + 5.0f) ||
	       m_pCollision->CheckPoint(State.m_Pos.x - Hs, State.m_Pos.y + Hs + 5.0f);
}

void CTasSimulatorWorker::CopyPersistentState(CTasState &Dst, const CTasState &Src) const
{
	Dst.m_AttackTick = Src.m_AttackTick;
	Dst.m_FreezeTime = Src.m_FreezeTime;
	Dst.m_Alive = Src.m_Alive;
	Dst.m_IsInFreeze = Src.m_IsInFreeze;
	Dst.m_DeepFrozen = Src.m_DeepFrozen;
	Dst.m_LiveFrozen = Src.m_LiveFrozen;
	Dst.m_TuneZone = Src.m_TuneZone;
	Dst.m_vProjectiles = Src.m_vProjectiles;
	Dst.m_vSwitchStates = Src.m_vSwitchStates;

	for(int i = 0; i < NUM_WEAPONS; i++)
		Dst.m_aReloadTimer[i] = Src.m_aReloadTimer[i];
}

void CTasSimulatorWorker::ApplyTuneZone(CTasState &State)
{
	if(!m_pCollision)
		return;

	int MapIndex = m_pCollision->GetPureMapIndex(State.m_Pos);
	if(MapIndex < 0)
		return;

	State.m_TuneZone = m_pCollision->IsTune(MapIndex);
	m_ZoneTuning = m_Tuning;
}

void CTasSimulatorWorker::ProcessStoppers(CTasState &State)
{
	if(!m_pCollision || !State.m_Alive)
		return;

	float Hs = CCharacterCore::PhysicalSize() / 2.0f;

	int Indices[5];
	Indices[0] = m_pCollision->GetPureMapIndex(State.m_Pos);
	Indices[1] = m_pCollision->GetPureMapIndex(vec2(State.m_Pos.x - Hs, State.m_Pos.y));
	Indices[2] = m_pCollision->GetPureMapIndex(vec2(State.m_Pos.x + Hs, State.m_Pos.y));
	Indices[3] = m_pCollision->GetPureMapIndex(vec2(State.m_Pos.x, State.m_Pos.y - Hs));
	Indices[4] = m_pCollision->GetPureMapIndex(vec2(State.m_Pos.x, State.m_Pos.y + Hs));

	for(int i = 0; i < 5; i++)
	{
		int Idx = Indices[i];
		if(Idx < 0)
			continue;

		int Tile = m_pCollision->GetTileIndex(Idx);
		int Front = m_pCollision->GetFrontTileIndex(Idx);
		int TileFlags = m_pCollision->GetTileFlags(Idx);
		int FrontFlags = m_pCollision->GetFrontTileFlags(Idx);

		auto ProcessStopper = [&](int T, int Flags) {
			if(T == TILE_STOP)
			{
				switch(Flags)
				{
				case ROTATION_0:
					if(State.m_Vel.y > 0)
						State.m_Vel.y = 0;
					break;
				case ROTATION_90:
					if(State.m_Vel.x < 0)
						State.m_Vel.x = 0;
					break;
				case ROTATION_180:
					if(State.m_Vel.y < 0)
						State.m_Vel.y = 0;
					break;
				case ROTATION_270:
					if(State.m_Vel.x > 0)
						State.m_Vel.x = 0;
					break;
				}
			}
			else if(T == TILE_STOPS)
			{
				switch(Flags)
				{
				case ROTATION_0:
				case ROTATION_180:
					State.m_Vel.y = 0;
					break;
				case ROTATION_90:
				case ROTATION_270:
					State.m_Vel.x = 0;
					break;
				}
			}
			else if(T == TILE_STOPA)
			{
				State.m_Vel = vec2(0.0f, 0.0f);
			}
		};

		ProcessStopper(Tile, TileFlags);
		ProcessStopper(Front, FrontFlags);
	}
}

void CTasSimulatorWorker::ProcessSwitches(CTasState &State)
{
	if(!m_pCollision || !State.m_Alive)
		return;

	int MapIndex = m_pCollision->GetPureMapIndex(State.m_Pos);
	if(MapIndex < 0)
		return;

	int SwitchType = m_pCollision->GetSwitchType(MapIndex);
	int SwitchNumber = m_pCollision->GetSwitchNumber(MapIndex);
	if(SwitchNumber <= 0)
		return;

	if(SwitchType == TILE_SWITCHOPEN || SwitchType == TILE_SWITCHTIMEDOPEN)
		SetSwitchStateValue(m_vActiveSwitchStates, SwitchNumber, true);
	else if(SwitchType == TILE_SWITCHCLOSE || SwitchType == TILE_SWITCHTIMEDCLOSE)
		SetSwitchStateValue(m_vActiveSwitchStates, SwitchNumber, false);
}

void CTasSimulatorWorker::ProcessTeleports(CTasState &State, bool &PositionChanged)
{
	if(!m_pCollision || !State.m_Alive)
		return;

	int MapIndex = m_pCollision->GetPureMapIndex(State.m_Pos);
	if(MapIndex < 0)
		return;

	int TeleNr = m_pCollision->IsTeleport(MapIndex);
	if(TeleNr > 0)
	{
		const std::vector<vec2> &Outs = m_pCollision->TeleOuts(TeleNr - 1);
		if(!Outs.empty())
		{
			State.m_Pos = Outs[0];
			State.m_HookPos = State.m_Pos;
			State.m_HookState = HOOK_RETRACTED;
			State.m_HookTick = 0;
			State.m_NewHook = false;
			PositionChanged = true;
			return;
		}
	}

	int EvilTeleNr = m_pCollision->IsEvilTeleport(MapIndex);
	if(EvilTeleNr > 0)
	{
		const std::vector<vec2> &Outs = m_pCollision->TeleOuts(EvilTeleNr - 1);
		if(!Outs.empty())
		{
			State.m_Pos = Outs[0];
			State.m_Vel = vec2(0.0f, 0.0f);
			State.m_HookPos = State.m_Pos;
			State.m_HookState = HOOK_RETRACTED;
			State.m_HookTick = 0;
			State.m_NewHook = false;
			PositionChanged = true;
			return;
		}
	}

	if(m_pCollision->IsCheckTeleport(MapIndex))
	{
		int CheckTeleNr = m_pCollision->IsTeleCheckpoint(MapIndex);
		if(CheckTeleNr > 0)
		{
			const std::vector<vec2> &Outs = m_pCollision->TeleCheckOuts(CheckTeleNr - 1);
			if(!Outs.empty())
			{
				State.m_Pos = Outs[0];
				State.m_HookPos = State.m_Pos;
				State.m_HookState = HOOK_RETRACTED;
				State.m_HookTick = 0;
				State.m_NewHook = false;
				PositionChanged = true;
				return;
			}
		}
	}

	if(State.m_HookState == HOOK_FLYING)
	{
		int HookMapIndex = m_pCollision->GetPureMapIndex(State.m_HookPos);
		if(HookMapIndex >= 0)
		{
			int HookTeleNr = m_pCollision->IsTeleportHook(HookMapIndex);
			if(HookTeleNr > 0)
			{
				const std::vector<vec2> &Outs = m_pCollision->TeleOuts(HookTeleNr - 1);
				if(!Outs.empty())
				{
					State.m_HookPos = Outs[0];
					State.m_HookTeleBase = State.m_HookPos;
				}
			}
		}
	}
}

void CTasSimulatorWorker::ProcessSpeedups(CTasState &State)
{
	if(!m_pCollision || !State.m_Alive)
		return;

	int MapIndex = m_pCollision->GetPureMapIndex(State.m_Pos);
	if(MapIndex < 0)
		return;

	int SpeedupIndex = m_pCollision->IsSpeedup(MapIndex);
	if(SpeedupIndex <= 0)
		return;

	vec2 Dir;
	int Force = 0;
	int MaxSpeed = 0;
	int Type = 0;
	m_pCollision->GetSpeedup(SpeedupIndex, &Dir, &Force, &MaxSpeed, &Type);

	if(Force <= 0)
		return;

	if(MaxSpeed > 0 && MaxSpeed < 5)
		MaxSpeed = 5;

	if(Force == 255 && MaxSpeed)
	{
		State.m_Vel = Dir * (MaxSpeed / 5.0f);
	}
	else if(MaxSpeed > 0)
	{
		if(length(State.m_Vel) <= (float)MaxSpeed)
		{
			vec2 TempVel = State.m_Vel + Dir * (float)Force;
			float TempLen = length(TempVel);
			if(TempLen > (float)MaxSpeed && TempLen > 0.0001f)
				TempVel = TempVel / TempLen * (float)MaxSpeed;
			State.m_Vel = TempVel;
		}
	}
	else
	{
		State.m_Vel += Dir * (float)Force;
	}
}

void CTasSimulatorWorker::ProcessTiles(CTasState &State)
{
	if(!m_pCollision || !State.m_Alive)
		return;

	float Hs = CCharacterCore::PhysicalSize() / 2.0f;

	for(int Pass = 0; Pass < 8; Pass++)
	{
		int Indices[5];
		Indices[0] = m_pCollision->GetPureMapIndex(State.m_Pos);
		Indices[1] = m_pCollision->GetPureMapIndex(vec2(State.m_Pos.x - Hs, State.m_Pos.y));
		Indices[2] = m_pCollision->GetPureMapIndex(vec2(State.m_Pos.x + Hs, State.m_Pos.y));
		Indices[3] = m_pCollision->GetPureMapIndex(vec2(State.m_Pos.x, State.m_Pos.y - Hs));
		Indices[4] = m_pCollision->GetPureMapIndex(vec2(State.m_Pos.x, State.m_Pos.y + Hs));

		for(int i = 0; i < 5; i++)
		{
			int Idx = Indices[i];
			if(Idx < 0)
				continue;

			int Tile = m_pCollision->GetTileIndex(Idx);
			int Front = m_pCollision->GetFrontTileIndex(Idx);

			if(Tile == TILE_DEATH || Front == TILE_DEATH)
			{
				State.m_Alive = false;
				return;
			}
		}

		for(int i = 0; i < 5; i++)
		{
			int Idx = Indices[i];
			if(Idx < 0)
				continue;

			int Tile = m_pCollision->GetTileIndex(Idx);
			int Front = m_pCollision->GetFrontTileIndex(Idx);

			if(Tile == TILE_FREEZE || Front == TILE_FREEZE)
			{
				State.m_IsInFreeze = true;
				State.m_FreezeTime = 3 * 50;
			}

			if(Tile == TILE_DFREEZE || Front == TILE_DFREEZE)
			{
				State.m_DeepFrozen = true;
				State.m_IsInFreeze = true;
				State.m_FreezeTime = 3 * 50;
			}

			if(Tile == TILE_LFREEZE || Front == TILE_LFREEZE)
				State.m_LiveFrozen = true;

			if(Tile == TILE_UNFREEZE || Front == TILE_UNFREEZE)
			{
				State.m_IsInFreeze = false;
				State.m_DeepFrozen = false;
				State.m_FreezeTime = 0;
			}

			if(Tile == TILE_DUNFREEZE || Front == TILE_DUNFREEZE)
			{
				State.m_DeepFrozen = false;
				State.m_IsInFreeze = false;
				State.m_FreezeTime = 0;
			}

			if(Tile == TILE_LUNFREEZE || Front == TILE_LUNFREEZE)
				State.m_LiveFrozen = false;

			if(Tile == TILE_EHOOK_ENABLE || Front == TILE_EHOOK_ENABLE)
				State.m_EndlessHook = true;

			if(Tile == TILE_EHOOK_DISABLE || Front == TILE_EHOOK_DISABLE)
				State.m_EndlessHook = false;

			if(Tile == TILE_UNLIMITED_JUMPS_ENABLE || Front == TILE_UNLIMITED_JUMPS_ENABLE)
				State.m_EndlessJump = true;

			if(Tile == TILE_UNLIMITED_JUMPS_DISABLE || Front == TILE_UNLIMITED_JUMPS_DISABLE)
				State.m_EndlessJump = false;

			if(Tile == TILE_JETPACK_ENABLE || Front == TILE_JETPACK_ENABLE)
				State.m_Jetpack = true;

			if(Tile == TILE_JETPACK_DISABLE || Front == TILE_JETPACK_DISABLE)
				State.m_Jetpack = false;

			if(Tile == TILE_SOLO_ENABLE || Front == TILE_SOLO_ENABLE)
				State.m_Solo = true;

			if(Tile == TILE_SOLO_DISABLE || Front == TILE_SOLO_DISABLE)
				State.m_Solo = false;

			if(Tile == TILE_NPC_ENABLE || Front == TILE_NPC_ENABLE)
				State.m_CollisionDisabled = true;

			if(Tile == TILE_NPC_DISABLE || Front == TILE_NPC_DISABLE)
				State.m_CollisionDisabled = false;

			if(Tile == TILE_NPH_ENABLE || Front == TILE_NPH_ENABLE)
				State.m_HookHitDisabled = true;

			if(Tile == TILE_NPH_DISABLE || Front == TILE_NPH_DISABLE)
				State.m_HookHitDisabled = false;

			if(Tile == TILE_REFILL_JUMPS || Front == TILE_REFILL_JUMPS)
			{
				State.m_JumpedTotal = 0;
				State.m_Jumped &= ~2;
			}
		}

		bool PositionChanged = false;
		ProcessTeleports(State, PositionChanged);
		ProcessSwitches(State);

		if(!PositionChanged)
		{
			ProcessSpeedups(State);
			ProcessStoppers(State);
			break;
		}
	}
}

void CTasSimulatorWorker::HandleWeapons(CTasState &State, const CTasAction &Action, bool Frozen)
{
	for(int i = 0; i < NUM_WEAPONS; i++)
	{
		if(State.m_aReloadTimer[i] > 0)
			State.m_aReloadTimer[i]--;
	}

	if(Frozen)
		return;

	if(Action.m_WantedWeapon > 0 && Action.m_WantedWeapon <= NUM_WEAPONS)
	{
		int Weapon = Action.m_WantedWeapon - 1;
		if(State.m_aWeapons[Weapon])
			State.m_ActiveWeapon = Weapon;
	}

	if(!Action.m_Fire)
		return;
	if(State.m_ActiveWeapon < 0 || State.m_ActiveWeapon >= NUM_WEAPONS)
		return;
	if(State.m_aReloadTimer[State.m_ActiveWeapon] > 0)
		return;

	State.m_AttackTick++;

	vec2 Direction = vec2(std::cos(Action.m_TargetAngle), std::sin(Action.m_TargetAngle));
	if(length(Direction) < 0.0001f)
		Direction = vec2(1.0f, 0.0f);
	else
		Direction = normalize(Direction);

	switch(State.m_ActiveWeapon)
	{
	case WEAPON_HAMMER:
		State.m_aReloadTimer[WEAPON_HAMMER] = SERVER_TICK_SPEED / 3;
		break;

	case WEAPON_GUN:
	{
		CTasProjectile Proj;
		Proj.m_Pos = State.m_Pos;
		Proj.m_StartPos = State.m_Pos;
		Proj.m_Direction = Direction;
		Proj.m_Type = WEAPON_GUN;
		Proj.m_LifeSpan = (int)(m_ZoneTuning.m_GunLifetime * SERVER_TICK_SPEED);
		Proj.m_Explosive = false;
		Proj.m_Curvature = m_ZoneTuning.m_GunCurvature;
		Proj.m_Speed = m_ZoneTuning.m_GunSpeed;
		Proj.m_BouncesLeft = 0;
		State.m_vProjectiles.push_back(Proj);

		if(State.m_Jetpack)
			State.m_Vel += Direction * -1.0f * (m_ZoneTuning.m_JetpackStrength / 100.0f / 6.11f);

		State.m_aReloadTimer[WEAPON_GUN] = SERVER_TICK_SPEED / 10;
	}
	break;

	case WEAPON_SHOTGUN:
	{
		CTasProjectile Proj;
		Proj.m_Pos = State.m_Pos;
		Proj.m_StartPos = State.m_Pos;
		Proj.m_Direction = Direction;
		Proj.m_Type = WEAPON_SHOTGUN;
		Proj.m_LifeSpan = (int)(m_ZoneTuning.m_ShotgunLifetime * SERVER_TICK_SPEED);
		Proj.m_Explosive = false;
		Proj.m_Curvature = m_ZoneTuning.m_ShotgunCurvature;
		Proj.m_Speed = m_ZoneTuning.m_ShotgunSpeed;
		Proj.m_BouncesLeft = 0;
		State.m_vProjectiles.push_back(Proj);

		State.m_aReloadTimer[WEAPON_SHOTGUN] = SERVER_TICK_SPEED / 3;
	}
	break;

	case WEAPON_GRENADE:
	{
		CTasProjectile Proj;
		Proj.m_Pos = State.m_Pos;
		Proj.m_StartPos = State.m_Pos;
		Proj.m_Direction = Direction;
		Proj.m_Type = WEAPON_GRENADE;
		Proj.m_LifeSpan = (int)(m_ZoneTuning.m_GrenadeLifetime * SERVER_TICK_SPEED);
		Proj.m_Explosive = true;
		Proj.m_Curvature = m_ZoneTuning.m_GrenadeCurvature;
		Proj.m_Speed = m_ZoneTuning.m_GrenadeSpeed;
		Proj.m_BouncesLeft = 4;
		State.m_vProjectiles.push_back(Proj);

		State.m_aReloadTimer[WEAPON_GRENADE] = SERVER_TICK_SPEED / 3;
	}
	break;

	case WEAPON_LASER:
		State.m_aReloadTimer[WEAPON_LASER] = SERVER_TICK_SPEED * 4 / 5;
		break;

	case WEAPON_NINJA:
		break;
	}
}

vec2 CTasSimulatorWorker::ProjectileVelocityAtTime(const CTasProjectile &Proj, float Time) const
{
	vec2 Vel = Proj.m_Direction * Proj.m_Speed;
	Vel.y += ProjectileCurvatureAccel(Proj.m_Curvature) * Time;
	return Vel;
}

vec2 CTasSimulatorWorker::CalcProjectilePos(const CTasProjectile &Proj, float Time) const
{
	return Proj.m_StartPos + Proj.m_Direction * (Proj.m_Speed * Time) + vec2(0.0f, Proj.m_Curvature / 10000.0f * Time * Time);
}

bool CTasSimulatorWorker::SweepBoxCollision(const vec2 &From, const vec2 &To, float Radius, vec2 &OutHitPos, vec2 &OutNormal) const
{
	OutHitPos = To;
	OutNormal = vec2(0.0f, 0.0f);

	if(!m_pCollision)
		return false;

	const vec2 Delta = To - From;
	const float Len = length(Delta);
	const int Steps = std::max(1, (int)std::ceil(Len / std::max(1.0f, Radius * 0.5f)));

	for(int i = 1; i <= Steps; i++)
	{
		const float T = (float)i / (float)Steps;
		const vec2 Pos = From + Delta * T;
		if(!m_pCollision->TestBox(Pos, vec2(Radius, Radius)))
			continue;

		OutHitPos = Pos;

		const vec2 Left = Pos + vec2(-Radius, 0.0f);
		const vec2 Right = Pos + vec2(Radius, 0.0f);
		const vec2 Up = Pos + vec2(0.0f, -Radius);
		const vec2 Down = Pos + vec2(0.0f, Radius);

		const bool HitLeft = m_pCollision->TestBox(Left, vec2(Radius, Radius));
		const bool HitRight = m_pCollision->TestBox(Right, vec2(Radius, Radius));
		const bool HitUp = m_pCollision->TestBox(Up, vec2(Radius, Radius));
		const bool HitDown = m_pCollision->TestBox(Down, vec2(Radius, Radius));

		if(HitLeft != HitRight)
			OutNormal.x = HitLeft ? 1.0f : -1.0f;
		if(HitUp != HitDown)
			OutNormal.y = HitUp ? 1.0f : -1.0f;

		if(OutNormal.x == 0.0f && OutNormal.y == 0.0f)
		{
			if(std::fabs(Delta.x) > std::fabs(Delta.y))
				OutNormal.x = Delta.x > 0.0f ? -1.0f : 1.0f;
			else
				OutNormal.y = Delta.y > 0.0f ? -1.0f : 1.0f;
		}

		return true;
	}

	return false;
}

void CTasSimulatorWorker::ApplyExplosionImpulse(CTasState &State, const vec2 &Center, float Radius, float Strength) const
{
	vec2 Delta = State.m_Pos - Center;
	float Dist = length(Delta);

	if(Dist > Radius)
		return;

	if(Dist < 0.0001f)
		Delta = vec2(0.0f, -1.0f), Dist = 1.0f;

	const float Force = Strength * (1.0f - ClampFloat(Dist / Radius, 0.0f, 1.0f));
	State.m_Vel += normalize(Delta) * Force;
}

void CTasSimulatorWorker::ApplyShotgunImpulse(CTasState &State, const vec2 &From, const vec2 &To, float Strength) const
{
	const vec2 Segment = To - From;
	const float LenSq = dot(Segment, Segment);
	if(LenSq <= 0.0001f)
		return;

	const float T = ClampFloat(dot(State.m_Pos - From, Segment) / LenSq, 0.0f, 1.0f);
	const vec2 Closest = From + Segment * T;
	const float Dist = distance(State.m_Pos, Closest);
	if(Dist > 32.0f)
		return;

	vec2 Dir = normalize(Segment);
	State.m_Vel += Dir * Strength * (1.0f - ClampFloat(Dist / 32.0f, 0.0f, 1.0f));
}

void CTasSimulatorWorker::SimulateProjectiles(CTasState &State)
{
	std::vector<CTasProjectile> vNext;
	vNext.reserve(State.m_vProjectiles.size());

	for(auto Proj : State.m_vProjectiles)
	{
		if(Proj.m_LifeSpan <= 0)
			continue;

		const float Time0 = (float)Proj.m_StartTick / (float)SERVER_TICK_SPEED;
		const float Time1 = (float)(Proj.m_StartTick + 1) / (float)SERVER_TICK_SPEED;

		const vec2 OldPos = CalcProjectilePos(Proj, Time0);
		const vec2 NewPos = CalcProjectilePos(Proj, Time1);

		vec2 HitPos;
		vec2 HitNormal;
		const bool HitSolid = SweepBoxCollision(OldPos, NewPos, 4.0f, HitPos, HitNormal);

		Proj.m_StartTick++;
		Proj.m_LifeSpan--;
		Proj.m_Pos = NewPos;

		if(Proj.m_Type == WEAPON_SHOTGUN)
			ApplyShotgunImpulse(State, OldPos, NewPos, 2.2f);

		if(HitSolid)
		{
			if(Proj.m_Type == WEAPON_GRENADE && Proj.m_BouncesLeft > 0)
			{
				float HitTime = Time1;
				const vec2 Vel = ProjectileVelocityAtTime(Proj, HitTime);
				vec2 Reflected = Vel;

				if(HitNormal.x != 0.0f)
					Reflected.x = -Reflected.x * 0.75f;
				if(HitNormal.y != 0.0f)
					Reflected.y = -Reflected.y * 0.75f;

				const float NewSpeed = length(Reflected);
				if(NewSpeed > 0.25f)
				{
					Proj.m_StartPos = HitPos;
					Proj.m_Pos = HitPos;
					Proj.m_StartTick = 0;
					Proj.m_Direction = Reflected / NewSpeed;
					Proj.m_Speed = NewSpeed;
					Proj.m_BouncesLeft--;
					vNext.push_back(Proj);
					continue;
				}

				ApplyExplosionImpulse(State, HitPos, 96.0f, 10.0f);
				continue;
			}

			if(Proj.m_Explosive)
				ApplyExplosionImpulse(State, HitPos, 96.0f, 10.0f);

			continue;
		}

		if(Proj.m_LifeSpan <= 0)
		{
			if(Proj.m_Explosive)
				ApplyExplosionImpulse(State, Proj.m_Pos, 96.0f, 10.0f);
			continue;
		}

		vNext.push_back(Proj);
	}

	State.m_vProjectiles.swap(vNext);
}

CTasState CTasSimulatorWorker::Simulate(const CTasState &Current, const CTasAction &InputAction)
{
	if(!m_Initialized || !m_pCollision)
		return Current;
	if(!Current.m_Alive)
		return Current;

	CTasState InputState = Current;
	ImportSwitchStates(InputState);

	const bool Frozen = InputState.m_DeepFrozen || InputState.m_LiveFrozen ||
			    (InputState.m_IsInFreeze && InputState.m_FreezeTime > 0);

	ApplyTuneZone(InputState);

	InputState.ToCore(m_Core);
	m_Core.m_Tuning = m_ZoneTuning;
	m_Core.m_AttachedPlayers.clear();

	mem_zero(&m_Core.m_Input, sizeof(m_Core.m_Input));

	if(Frozen)
	{
		m_Core.m_Input.m_Direction = 0;
		m_Core.m_Input.m_Jump = 0;
		m_Core.m_Input.m_Hook = 0;
	}
	else
	{
		m_Core.m_Input.m_Direction = InputAction.m_Direction;
		m_Core.m_Input.m_Jump = InputAction.m_Jump ? 1 : 0;
		m_Core.m_Input.m_Hook = InputAction.m_Hook ? 1 : 0;
	}

	m_Core.m_Input.m_TargetX = (int)(std::cos(InputAction.m_TargetAngle) * 100.0f);
	m_Core.m_Input.m_TargetY = (int)(std::sin(InputAction.m_TargetAngle) * 100.0f);
	if(!m_Core.m_Input.m_TargetX && !m_Core.m_Input.m_TargetY)
		m_Core.m_Input.m_TargetX = 1;

	m_Core.Tick(true, true);
	m_Core.Move();
	m_Core.Quantize();

	CTasState Result;
	Result.FromCore(m_Core);
	CopyPersistentState(Result, InputState);

	if(Result.m_FreezeTime > 0)
		Result.m_FreezeTime--;
	if(Result.m_FreezeTime <= 0 && !Result.m_DeepFrozen && !Result.m_LiveFrozen)
		Result.m_IsInFreeze = false;

	HandleWeapons(Result, InputAction, Frozen);
	SimulateProjectiles(Result);
	ProcessTiles(Result);
	ApplyTuneZone(Result);
	Result.m_Grounded = IsGrounded(Result);
	ExportSwitchStates(Result);

	return Result;
}

CPathGoal::CPathGoal() :
	m_TargetPos(0.0f, 0.0f),
	m_Radius(32.0f),
	m_AvoidFreeze(true),
	m_AvoidDeath(true),
	m_MustBeGrounded(false),
	m_MaxTime(0.0f)
{
}

CTasPath::CTasPath() :
	m_Score(0.0f),
	m_ReachedGoal(false)
{
}

CTasSimulator::CTasSimulator() :
	m_pCollision(nullptr),
	m_Initialized(false),
	m_NumThreads(1)
{
}

CTasSimulator::~CTasSimulator()
{
	m_pThreadPool.reset();
	m_vWorkers.clear();
}

void CTasSimulator::Init(CCollision *pCollision, const CTuningParams &Tuning)
{
	m_pCollision = pCollision;
	m_Tuning = Tuning;

	if(!m_pCollision)
	{
		m_Initialized = false;
		return;
	}

	m_MainWorker.Init(pCollision, Tuning);

	m_NumThreads = (int)std::thread::hardware_concurrency();
	if(m_NumThreads < 1)
		m_NumThreads = 1;
	if(m_NumThreads > 32)
		m_NumThreads = 32;

	m_vWorkers.clear();
	m_vWorkers.reserve(m_NumThreads);
	for(int i = 0; i < m_NumThreads; i++)
	{
		auto pWorker = std::make_unique<CTasSimulatorWorker>();
		pWorker->Init(pCollision, Tuning);
		m_vWorkers.push_back(std::move(pWorker));
	}

	m_pThreadPool = std::make_unique<CThreadPool>(m_NumThreads);
	m_Cache.Clear();
	m_Initialized = m_MainWorker.IsInitialized();
}

void CTasSimulator::SetTuning(const CTuningParams &Tuning)
{
	m_Tuning = Tuning;
	m_MainWorker.SetTuning(Tuning);
	for(auto &pWorker : m_vWorkers)
		pWorker->SetTuning(Tuning);
	m_Cache.Clear();
}

void CTasSimulator::SetSwitchState(int Number, bool Active)
{
	m_MainWorker.SetSwitchState(Number, Active);
	for(auto &pWorker : m_vWorkers)
		pWorker->SetSwitchState(Number, Active);
	m_Cache.Clear();
}

bool CTasSimulator::GetSwitchState(int Number) const
{
	return m_MainWorker.GetSwitchState(Number);
}

void CTasSimulator::ClearSwitchStates()
{
	m_MainWorker.ClearSwitchStates();
	for(auto &pWorker : m_vWorkers)
		pWorker->ClearSwitchStates();
	m_Cache.Clear();
}

void CTasSimulator::ClearCache()
{
	m_Cache.Clear();
}

CTasState CTasSimulator::Simulate(const CTasState &Current, const CTasAction &Action)
{
	if(!m_Initialized)
		return Current;
	return m_MainWorker.Simulate(Current, Action);
}

CTasState CTasSimulator::SimulateCached(const CTasState &Current, const CTasAction &Action)
{
	if(!m_Initialized)
		return Current;

	CTasState Cached;
	if(m_Cache.Get(Current, Action, Cached))
		return Cached;

	CTasState Result = m_MainWorker.Simulate(Current, Action);
	m_Cache.Put(Current, Action, Result);
	return Result;
}

void CTasSimulator::SimulateBatch(std::vector<CSimJob> &vJobs)
{
	if(!m_Initialized || vJobs.empty())
		return;

	const size_t JobCount = vJobs.size();
	if(JobCount < 32 || m_NumThreads <= 1 || !m_pThreadPool)
	{
		for(auto &Job : vJobs)
			Job.m_Result = m_MainWorker.Simulate(Job.m_Input, Job.m_Action);
		return;
	}

	size_t JobsPerThread = (JobCount + (size_t)m_NumThreads - 1) / (size_t)m_NumThreads;

	for(int t = 0; t < m_NumThreads; t++)
	{
		size_t Start = (size_t)t * JobsPerThread;
		size_t End = std::min(Start + JobsPerThread, JobCount);
		if(Start >= End)
			break;

		m_pThreadPool->Submit([this, &vJobs, Start, End, t]() {
			CTasSimulatorWorker *pWorker = m_vWorkers[t].get();
			for(size_t i = Start; i < End; i++)
				vJobs[i].m_Result = pWorker->Simulate(vJobs[i].m_Input, vJobs[i].m_Action);
		});
	}

	m_pThreadPool->WaitAll();
}

void CTasSimulator::SimulateBatchCached(std::vector<CSimJob> &vJobs)
{
	if(!m_Initialized || vJobs.empty())
		return;

	std::vector<size_t> vUncached;
	vUncached.reserve(vJobs.size());

	for(size_t i = 0; i < vJobs.size(); i++)
	{
		CTasState Cached;
		if(m_Cache.Get(vJobs[i].m_Input, vJobs[i].m_Action, Cached))
			vJobs[i].m_Result = Cached;
		else
			vUncached.push_back(i);
	}

	if(vUncached.empty())
		return;

	if(vUncached.size() < 32 || m_NumThreads <= 1 || !m_pThreadPool)
	{
		for(size_t idx : vUncached)
		{
			vJobs[idx].m_Result = m_MainWorker.Simulate(vJobs[idx].m_Input, vJobs[idx].m_Action);
			m_Cache.Put(vJobs[idx].m_Input, vJobs[idx].m_Action, vJobs[idx].m_Result);
		}
		return;
	}

	size_t JobsPerThread = (vUncached.size() + (size_t)m_NumThreads - 1) / (size_t)m_NumThreads;

	for(int t = 0; t < m_NumThreads; t++)
	{
		size_t Start = (size_t)t * JobsPerThread;
		size_t End = std::min(Start + JobsPerThread, vUncached.size());
		if(Start >= End)
			break;

		m_pThreadPool->Submit([this, &vJobs, &vUncached, Start, End, t]() {
			CTasSimulatorWorker *pWorker = m_vWorkers[t].get();
			for(size_t i = Start; i < End; i++)
			{
				size_t idx = vUncached[i];
				vJobs[idx].m_Result = pWorker->Simulate(vJobs[idx].m_Input, vJobs[idx].m_Action);
			}
		});
	}

	m_pThreadPool->WaitAll();

	for(size_t idx : vUncached)
		m_Cache.Put(vJobs[idx].m_Input, vJobs[idx].m_Action, vJobs[idx].m_Result);
}

CTasPath CTasSimulator::SimulatePath(const CTasState &Start, const std::vector<CTasAction> &vActions)
{
	CTasPath Path;
	Path.m_vActions = vActions;
	Path.m_vStates.reserve(vActions.size() + 1);
	Path.m_vStates.push_back(Start);

	CTasState Current = Start;
	for(const auto &Action : vActions)
	{
		Current = Simulate(Current, Action);
		Path.m_vStates.push_back(Current);
		if(!Current.m_Alive)
			break;
	}

	return Path;
}

std::vector<CTasPath> CTasSimulator::EvaluatePaths(const CTasState &Start, const std::vector<std::vector<CTasAction>> &vCandidates)
{
	if(!m_Initialized || vCandidates.empty())
		return {};

	std::vector<CTasPath> Results(vCandidates.size());

	if(vCandidates.size() < 8 || m_NumThreads <= 1 || !m_pThreadPool)
	{
		for(size_t i = 0; i < vCandidates.size(); i++)
			Results[i] = SimulatePath(Start, vCandidates[i]);
		return Results;
	}

	size_t JobsPerThread = (vCandidates.size() + (size_t)m_NumThreads - 1) / (size_t)m_NumThreads;

	for(int t = 0; t < m_NumThreads; t++)
	{
		size_t S = (size_t)t * JobsPerThread;
		size_t E = std::min(S + JobsPerThread, vCandidates.size());
		if(S >= E)
			break;

		m_pThreadPool->Submit([this, &Results, &vCandidates, &Start, S, E, t]() {
			CTasSimulatorWorker *pWorker = m_vWorkers[t].get();
			for(size_t i = S; i < E; i++)
			{
				Results[i].m_vActions = vCandidates[i];
				Results[i].m_vStates.reserve(vCandidates[i].size() + 1);
				Results[i].m_vStates.push_back(Start);

				CTasState Cur = Start;
				for(const auto &Act : vCandidates[i])
				{
					Cur = pWorker->Simulate(Cur, Act);
					Results[i].m_vStates.push_back(Cur);
					if(!Cur.m_Alive)
						break;
				}
			}
		});
	}

	m_pThreadPool->WaitAll();
	return Results;
}

std::vector<CTasAction> CTasSimulator::GenerateActionCandidates(int AngleSteps, bool IncludeFire) const
{
	std::vector<CTasAction> Candidates;
	Candidates.reserve(3 * 2 * 2 * std::max(1, AngleSteps) * (IncludeFire ? 2 : 1));

	const float Pi = 3.14159265358979323846f;

	for(int Dir = -1; Dir <= 1; Dir++)
	{
		for(int Jump = 0; Jump <= 1; Jump++)
		{
			for(int Hook = 0; Hook <= 1; Hook++)
			{
				int FireMax = IncludeFire ? 1 : 0;
				for(int Fire = 0; Fire <= FireMax; Fire++)
				{
					for(int AngleStep = 0; AngleStep < std::max(1, AngleSteps); AngleStep++)
					{
						CTasAction Act;
						Act.m_Direction = Dir;
						Act.m_Jump = Jump != 0;
						Act.m_Hook = Hook != 0;
						Act.m_Fire = Fire != 0;
						Act.m_TargetAngle = (float)AngleStep / (float)std::max(1, AngleSteps) * 2.0f * Pi;
						Candidates.push_back(Act);
					}
				}
			}
		}
	}

	return Candidates;
}

float CTasSimulator::ScoreState(const CTasState &State, const CPathGoal &Goal) const
{
	if(!State.m_Alive)
		return -1e18f;

	float Score = 0.0f;
	float Dist = distance(State.m_Pos, Goal.m_TargetPos);
	Score -= Dist;

	if(Dist <= Goal.m_Radius)
		Score += 100000.0f;

	if(Goal.m_AvoidFreeze && State.m_IsInFreeze)
		Score -= 50000.0f;

	if(Goal.m_MustBeGrounded && !State.m_Grounded)
		Score -= 10000.0f;

	vec2 ToGoal = Goal.m_TargetPos - State.m_Pos;
	float ToGoalLen = length(ToGoal);
	if(ToGoalLen > 0.0001f)
	{
		ToGoal = ToGoal / ToGoalLen;
		float VelToward = dot(State.m_Vel, ToGoal);
		Score += VelToward * 10.0f;
	}

	return Score;
}

CTasAction CTasSimulator::FindBestAction(const CTasState &Current, const CPathGoal &Goal, int LookaheadTicks, int AngleSteps)
{
	if(!m_Initialized)
		return CTasAction();

	std::vector<CTasAction> vCandidates = GenerateActionCandidates(AngleSteps, false);

	if(LookaheadTicks <= 1)
	{
		std::vector<CSimJob> vJobs;
		vJobs.reserve(vCandidates.size());
		for(const auto &Act : vCandidates)
		{
			CSimJob Job;
			Job.m_Input = Current;
			Job.m_Action = Act;
			vJobs.push_back(Job);
		}

		SimulateBatch(vJobs);

		float BestScore = -1e18f;
		int BestIdx = 0;
		for(size_t i = 0; i < vJobs.size(); i++)
		{
			float Score = ScoreState(vJobs[i].m_Result, Goal);
			if(Score > BestScore)
			{
				BestScore = Score;
				BestIdx = (int)i;
			}
		}

		return vCandidates[(size_t)BestIdx];
	}

	std::vector<std::vector<CTasAction>> vPaths;
	vPaths.reserve(vCandidates.size());
	for(const auto &Act : vCandidates)
		vPaths.push_back(std::vector<CTasAction>((size_t)LookaheadTicks, Act));

	std::vector<CTasPath> Results = EvaluatePaths(Current, vPaths);

	float BestScore = -1e18f;
	int BestIdx = 0;
	for(size_t i = 0; i < Results.size(); i++)
	{
		float Score = Results[i].m_vStates.empty() ? -1e18f : ScoreState(Results[i].m_vStates.back(), Goal);
		if(Score > BestScore)
		{
			BestScore = Score;
			BestIdx = (int)i;
		}
	}

	return vCandidates[(size_t)BestIdx];
}

CTasPath CTasSimulator::FindPath(const CTasState &Start, const CPathGoal &Goal, int MaxTicks, int BeamWidth)
{
	if(!m_Initialized)
		return CTasPath();

	std::vector<CTasAction> vCandidates = GenerateActionCandidates(16, false);

	struct CBeamNode
	{
		CTasState m_State;
		std::vector<CTasAction> m_Actions;
		float m_Score;
	};

	std::vector<CBeamNode> Beam;
	Beam.push_back({Start, {}, 0.0f});

	CTasPath BestPath;
	BestPath.m_Score = -1e18f;

	for(int Tick = 0; Tick < MaxTicks; Tick++)
	{
		std::vector<CBeamNode> NextBeam;
		NextBeam.reserve(Beam.size() * vCandidates.size());

		for(const auto &Node : Beam)
		{
			if(!Node.m_State.m_Alive)
				continue;

			float Dist = distance(Node.m_State.m_Pos, Goal.m_TargetPos);
			if(Dist <= Goal.m_Radius)
			{
				if(Node.m_Score > BestPath.m_Score)
				{
					BestPath.m_vActions = Node.m_Actions;
					BestPath.m_vStates.clear();
					BestPath.m_Score = Node.m_Score;
					BestPath.m_ReachedGoal = true;
				}
				continue;
			}

			for(const auto &Act : vCandidates)
			{
				CBeamNode Next;
				Next.m_State = m_MainWorker.Simulate(Node.m_State, Act);
				Next.m_Actions = Node.m_Actions;
				Next.m_Actions.push_back(Act);
				Next.m_Score = ScoreState(Next.m_State, Goal);
				NextBeam.push_back(std::move(Next));
			}
		}

		if(NextBeam.empty())
			break;

		std::sort(NextBeam.begin(), NextBeam.end(), [](const CBeamNode &a, const CBeamNode &b) { return a.m_Score > b.m_Score; });
		if((int)NextBeam.size() > BeamWidth)
			NextBeam.resize((size_t)BeamWidth);

		Beam = std::move(NextBeam);

		if(BestPath.m_ReachedGoal)
			break;
	}

	if(!BestPath.m_ReachedGoal && !Beam.empty())
	{
		const auto &Best = Beam[0];
		BestPath.m_vActions = Best.m_Actions;
		BestPath.m_Score = Best.m_Score;
	}

	if(!BestPath.m_vActions.empty())
		BestPath = SimulatePath(Start, BestPath.m_vActions);

	return BestPath;
}

bool CTasSimulator::IsGrounded(const CTasState &State) const
{
	if(!m_Initialized)
		return false;
	return m_MainWorker.IsGrounded(State);
}