#pragma once
#include "ex_fx_profile.h"

#include <base/system.h>

#include <game/client/ex_packs.h>
#include <game/client/gameclient.h>

#include <cmath>
#include <map>
#include <vector>

namespace ExFx
{
	struct SRemote
	{
		TProfile m_Profile{};
		int64_t m_Updated = 0;
	};
	inline std::map<ExPeers::Id, SRemote> Remote;
	inline bool Own(CGameClient *pGame, int Id)
	{
		return Id >= 0 && (Id == pGame->m_Snap.m_LocalClientId || Id == pGame->m_aLocalIds[0] || Id == pGame->m_aLocalIds[1]);
	}
	inline const TProfile *Profile(CGameClient *pGame, int Id)
	{
		if(!Enabled || Id < 0 || Id >= MAX_CLIENTS)
			return nullptr;
		if(Own(pGame, Id))
			return &Local;
		const auto &C = pGame->m_aClients[Id];
		if(!C.m_Active || (pGame->IsOtherTeam(Id) && !g_Config.m_ClShowOthersAlpha) || Filter == 3 || (Filter == 1 && !C.m_Friend) || (Filter == 2 && pGame->IsOtherTeam(Id)))
			return nullptr;
		if(Share && ExPeers::Enabled)
		{
			for(auto &[User, Fx] : Remote)
			{
				auto It = ExPeers::Peers.find(User);
				if(It == ExPeers::Peers.end() || time_get() - Fx.m_Updated > 12 * time_freq())
					continue;
				const auto &P = It->second;
				if((P.m_Client == Id && P.m_Name == C.m_aName) || (P.m_OtherClient == Id && P.m_OtherName == C.m_aName))
					return &Fx.m_Profile;
			}
		}
		return &Local;
	}
	inline float Phase(float Period)
	{
		return static_cast<float>(std::fmod(time_get() / double(time_freq()), Period) / Period);
	}
	inline int Budget = 0;
	inline void Draw(IGraphics *pG, const SSetting &S, vec2 Center, vec2 Extent, float Rotation, float T, float Alpha, bool Preview = false)
	{
		if(!S.m_Rate || !S.m_Alpha || Alpha <= 0 || !pG->HasProceduralRing() || (!Preview && Budget >= 160))
			return;
		if(!std::isfinite(Center.x) || !std::isfinite(Center.y) || !std::isfinite(Rotation) ||
			!(Extent.x > 0 && Extent.y > 0 && Extent.x <= 4096 && Extent.y <= 4096))
			return;
		float X, Y, R, B;
		pG->GetScreen(&X, &Y, &R, &B);
		const float Margin = (Extent.x + Extent.y) * 0.5f;
		if(Center.x < X - Margin || Center.x > R + Margin || Center.y < Y - Margin || Center.y > B + Margin)
			return;
		if(!Preview)
			++Budget;
		IGraphics::SProceduralRingParams P;
		P.m_Rect = vec4(Center.x - Extent.x / 2, Center.y - Extent.y / 2, Extent.x, Extent.y);
		P.m_Rotation = Rotation;
		P.m_Color = color_cast<ColorRGBA>(ColorHSLA(S.m_From)).WithAlpha(Alpha * S.m_Alpha * S.m_Rate * 0.0001f);
		// Tagged range outside normalized ring radii. RGB24 and even integers up to 2^24+200 are exact floats.
		P.m_RingInnerRadius = std::clamp(T, 0.0f, 1.0f);
		P.m_RingOuterRadius = 128.0f + S.m_Style;
		P.m_RingStartAngle = static_cast<float>(color_cast<ColorRGBA>(ColorHSLA(S.m_To)).Pack(false) & 0xffffff);
		P.m_RingEndAngle = 16777216.0f + 2 * S.m_Glow;
		pG->RenderProceduralRing(P);
	}
	inline void Line(IGraphics *pG, const SSetting &S, vec2 A, vec2 B, float Alpha = 1.0f)
	{
		if(!S.m_Rate || distance(A, B) < 1.0f)
			return;
		Draw(pG, S, (A + B) * 0.5f, vec2(distance(A, B), S.m_Size * 0.22f), std::atan2(B.y - A.y, B.x - A.x), Phase(S.m_Time * 0.01f), Alpha);
	}
	struct SBurst
	{
		SSetting m_Setting;
		vec2 m_Pos, m_Vel;
		float m_Size, m_Angle;
		int64_t m_Start;
		int m_Event;
	};
	inline std::vector<SBurst> Bursts;
	inline void Emit(const TProfile *p, int Event, vec2 Pos, float Size = 118, vec2 Vel = vec2(0, 0), float Angle = 0)
	{
		if(!Enabled || !p || !(*p)[Event].m_Rate || Bursts.size() >= 192)
			return;
		Bursts.push_back({(*p)[Event], Pos, Vel, Size, Angle, time_get(), Event});
	}
	inline int Nearest(CGameClient *pGame, vec2 Pos, float Limit)
	{
		int Best = -1;
		for(int i = 0; i < MAX_CLIENTS; ++i)
		{
			if(!pGame->m_Snap.m_aCharacters[i].m_Active)
				continue;
			float D = distance(Pos, pGame->m_aClients[i].m_RenderPos);
			if(D < Limit)
			{
				Best = i;
				Limit = D;
			}
		}
		return Best;
	}
	struct STee
	{
		bool m_Active = false, m_Frozen = false, m_Paused = false, m_Spec = false;
		vec2 m_Pos{}, m_Hook{};
		int m_HookState = 0, m_Attack = 0, m_Weapon = 0, m_Emote = -1, m_Jump = 0, m_Vy = 0;
		int64_t m_LastStep = 0;
	};
	inline std::array<STee, MAX_CLIENTS> Tees{};
	inline void Reset()
	{
		Tees = {};
		Bursts.clear();
		Budget = 0;
	}
	inline void Frame(CGameClient *pGame, IGraphics *pG)
	{
		if(pGame->IsRenderingDummyMiniMap())
			return;
		if(!Enabled || !pG->HasProceduralRing())
		{
			Reset();
			return;
		}
		const int64_t Now = time_get();
		const auto Second = time_freq();
		const int Tick = pGame->Client()->GameTick(g_Config.m_ClDummy);
		for(int n = 0; n < MAX_CLIENTS; ++n)
		{
			int Id = (std::max(0, pGame->m_Snap.m_LocalClientId) + n) % MAX_CLIENTS;
			auto &Prev = Tees[Id];
			const auto &C = pGame->m_aClients[Id];
			const auto *p = Profile(pGame, Id);
			if(!C.m_Active || !p || (pGame->IsOtherTeam(Id) && !g_Config.m_ClShowOthersAlpha))
			{
				Prev = {};
				continue;
			}
			const bool Spec = C.m_Spec || C.m_Team == TEAM_SPECTATORS;
			if(Prev.m_Active && ((Spec && !Prev.m_Spec) || (C.m_Paused && !Prev.m_Paused)))
				Emit(p, Spec ? Spectate : Pause, Prev.m_Pos);
			if(!pGame->m_Snap.m_aCharacters[Id].m_Active || Spec || C.m_Paused)
			{
				Prev = {};
				continue;
			}
			const auto &Cur = C.m_RenderCur;
			vec2 Pos = C.m_RenderPos;
			if(!std::isfinite(Pos.x) || !std::isfinite(Pos.y))
				continue;
			const bool Frozen = C.m_DeepFrozen || C.m_LiveFrozen || C.m_FreezeEnd > Tick || C.m_FreezeEnd == -1;
			const vec2 Aim = direction(Cur.m_Angle / 256.0f);
			vec2 Head(Cur.m_HookX, Cur.m_HookY);
			if(Cur.m_HookedPlayer >= 0 && Cur.m_HookedPlayer < MAX_CLIENTS && pGame->m_Snap.m_aCharacters[Cur.m_HookedPlayer].m_Active)
				Head = pGame->m_aClients[Cur.m_HookedPlayer].m_RenderPos;
			if(Cur.m_HookState == HOOK_FLYING || Cur.m_HookState == HOOK_GRABBED)
			{
				if(Prev.m_Active && Prev.m_HookState == HOOK_FLYING)
					Line(pG, (*p)[HookTrail], Prev.m_Hook, Head);
			}
			for(int E : {Orbit, Ambient})
			{
				const auto &S = (*p)[E];
				float D = S.m_Size * (E == Orbit ? 1.02f : 1.52f);
				if(S.m_Rate)
					Draw(pG, S, Pos, vec2(D, D), 0, Phase(S.m_Time * 0.04f), 1);
			}
			if(Prev.m_Active)
			{
				if(Prev.m_Frozen != Frozen)
					Emit(p, Frozen ? Freeze : Thaw, Pos);
				if(distance(Prev.m_Pos, Pos) > 128.0f)
				{
					Emit(p, Teleport, Prev.m_Pos);
					Emit(p, Teleport, Pos);
				}
				if((Cur.m_Jumped & ~Prev.m_Jump) && Cur.m_VelY < 0)
					Emit(p, Jump, Pos + vec2(0, 15), 82);
				if(Prev.m_Vy > 512 && Cur.m_VelY == 0 && !Frozen)
					Emit(p, Land, Pos + vec2(0, 15), std::clamp(Prev.m_Vy / 40.0f, 40.0f, 145.0f));
				if(Cur.m_HookState == HOOK_GRABBED && Prev.m_HookState != HOOK_GRABBED)
					Emit(p, Attach, Head, 64);
				if((Prev.m_HookState == HOOK_GRABBED || Prev.m_HookState == HOOK_FLYING) && Cur.m_HookState != HOOK_GRABBED && Cur.m_HookState != HOOK_FLYING)
				{
					vec2 V = Prev.m_Hook - Pos;
					Emit(p, Retract, (Prev.m_Hook + Pos) * 0.5f, length(V), vec2(0, 0), std::atan2(V.y, V.x));
				}
				if(Prev.m_Weapon != Cur.m_Weapon)
					Emit(p, Switch, Pos + Aim * 23.0f, 60);
				if(Prev.m_Attack != Cur.m_AttackTick && Cur.m_AttackTick > 0 && Cur.m_Weapon >= WEAPON_HAMMER && Cur.m_Weapon <= WEAPON_NINJA)
				{
					const int E = Cur.m_Weapon == WEAPON_HAMMER ? Swing : Gun + Cur.m_Weapon - WEAPON_GUN;
					Emit(p, E, Pos + Aim * 34.0f, 74, Aim * 30.0f, Cur.m_Angle / 256.0f);
					if(Cur.m_Weapon == WEAPON_GUN || Cur.m_Weapon == WEAPON_SHOTGUN)
						Emit(p, Shell, Pos + Aim * 18.0f, 28, vec2(-Aim.x * 75, -95));
				}
				if(std::abs(float(Cur.m_VelX)) > 500 && !Cur.m_VelY && Now - Prev.m_LastStep > Second / 7)
				{
					Emit(p, Steps, Pos + vec2(0, 13), 34);
					Prev.m_LastStep = Now;
				}
				if(C.m_EmoticonStartTick > Prev.m_Emote && C.m_EmoticonStartTick >= 0)
				{
					for(int j = 0; j < MAX_CLIENTS; ++j)
					{
						const auto &Other = pGame->m_aClients[j];
						if(j != Id && pGame->m_Snap.m_aCharacters[j].m_Active && Other.m_EmoticonStartTick >= 0 &&
							Other.m_Emoticon == C.m_Emoticon && std::abs(Other.m_EmoticonStartTick - C.m_EmoticonStartTick) < 75 &&
							distance(Pos, Other.m_RenderPos) < 140 && (Other.m_EmoticonStartTick < C.m_EmoticonStartTick || j < Id))
						{
							Emit(p, Gesture, (Pos + Other.m_RenderPos) * 0.5f - vec2(0, 28), 96, vec2(0, -32));
							break;
						}
					}
				}
			}
			Prev = {true, Frozen, C.m_Paused, Spec, Pos, Head, Cur.m_HookState, Cur.m_AttackTick, Cur.m_Weapon, C.m_EmoticonStartTick, Cur.m_Jumped, Cur.m_VelY, Prev.m_LastStep};
		}
		for(auto It = Bursts.begin(); It != Bursts.end();)
		{
			const auto &S = It->m_Setting;
			float Age = float(Now - It->m_Start) / Second;
			float T = Age * 100 / S.m_Time;
			if(T >= 1 || T < 0)
			{
				It = Bursts.erase(It);
				continue;
			}
			float W = It->m_Size * S.m_Size * 0.01f;
			vec2 P = It->m_Pos + It->m_Vel * Age;
			if(It->m_Event == Shell)
				P.y += 200 * Age * Age;
			vec2 Extent(W, W);
			if(It->m_Event == Retract)
				Extent = vec2(It->m_Size, 0.22f * S.m_Size);
			if(It->m_Event == Land || It->m_Event == Jump || It->m_Event == Steps)
				Extent.y *= 0.42f;
			Draw(pG, S, P, Extent, It->m_Angle, T, (1 - T * T));
			++It;
		}
	}
}
