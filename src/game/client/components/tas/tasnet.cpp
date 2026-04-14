#include "tasnet.h"
#include "simulator.h"
#include "pathfinder.h"
#include "planner.h"
#include "agent.h"
#include "trainer.h"
#include "debug_render.h"

#include <base/mem.h>
#include <base/system.h>
#include <engine/shared/config.h>
#include <game/client/gameclient.h>
#include <game/client/render.h>
#include <game/collision.h>
#include <game/mapitems.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>

// ============================================================================
// Anonymous namespace: local helpers
// ============================================================================

namespace
{

// Expand a macro action into per-tick CAction instances
void ExpandMacroActions(const tas::CMacroAction &Macro, std::vector<tas::CAction> &vOutActions)
{
	vOutActions.clear();
	if(Macro.m_Ticks <= 0)
		return;

	for(int t = 0; t < Macro.m_Ticks; t++)
	{
		tas::CAction Action;

		// Direction
		if(Macro.m_SwitchTick >= 0 && t >= Macro.m_SwitchTick)
			Action.m_Direction = Macro.m_DirectionB;
		else
			Action.m_Direction = Macro.m_DirectionA;

		// Jump: trigger on exact tick
		Action.m_Jump = (t == Macro.m_JumpTick);

		// Hook: active between HookStartTick and HookStopTick
		Action.m_Hook = false;
		if(Macro.m_HookStartTick >= 0 && t >= Macro.m_HookStartTick)
		{
			if(Macro.m_HookStopTick < 0 || t < Macro.m_HookStopTick)
				Action.m_Hook = true;
		}

		// Fire: active between FireStartTick and FireStopTick
		Action.m_Fire = false;
		if(Macro.m_Fire && Macro.m_FireStartTick >= 0 && t >= Macro.m_FireStartTick)
		{
			if(Macro.m_FireStopTick < 0 || t < Macro.m_FireStopTick)
				Action.m_Fire = true;
		}

		// Angle
		if(Macro.m_AngleSwitchTick >= 0 && t >= Macro.m_AngleSwitchTick)
			Action.m_TargetAngle = Macro.m_AngleB;
		else
			Action.m_TargetAngle = Macro.m_AngleA;

		// Weapon
		Action.m_WantedWeapon = Macro.m_WantedWeapon;

		vOutActions.push_back(Action);
	}
}

// Score a macro using the scoring config
float ScoreMacro(
	const tas::CState &Start,
	const tas::CState &End,
	const vec2 &Goal,
	const vec2 &Waypoint1,
	const vec2 &Waypoint2,
	const vec2 &PathDir,
	const std::vector<tas::CState> &vStates,
	const tas::CScoringConfig &Scoring,
	const tas::CTrainerConfig &Trainer)
{
	const float StartGoalDist = distance(Start.m_Pos, Goal);
	const float EndGoalDist = distance(End.m_Pos, Goal);
	const float StartW1Dist = distance(Start.m_Pos, Waypoint1);
	const float EndW1Dist = distance(End.m_Pos, Waypoint1);
	const float StartW2Dist = distance(Start.m_Pos, Waypoint2);
	const float EndW2Dist = distance(End.m_Pos, Waypoint2);

	float Score = 0.0f;

	// Progress toward goal
	Score += (StartGoalDist - EndGoalDist) * Scoring.m_GoalProgressWeight;

	// Progress toward waypoints
	Score += (StartW1Dist - EndW1Dist) * Scoring.m_Waypoint1Weight;
	Score += (StartW2Dist - EndW2Dist) * Scoring.m_Waypoint2Weight;

	// Path alignment
	const vec2 Displacement = End.m_Pos - Start.m_Pos;
	const float PathLen = length(PathDir);
	if(PathLen > 0.0001f)
	{
		const vec2 Dir = PathDir / PathLen;
		Score += dot(Displacement, Dir) * Scoring.m_PathAlignmentWeight;
		const float Sideways = absolute(Displacement.x * Dir.y - Displacement.y * Dir.x);
		Score -= Sideways * Scoring.m_SidewaysPenalty;
	}

	// Per-state penalties and bonuses
	float BestGoalDist = StartGoalDist;
	float Travel = 0.0f;
	int StallTicks = 0;
	vec2 PrevPos = Start.m_Pos;

	for(const tas::CState &State : vStates)
	{
		BestGoalDist = std::min(BestGoalDist, distance(State.m_Pos, Goal));

		const float StepTravel = distance(PrevPos, State.m_Pos);
		Travel += StepTravel;
		if(StepTravel < 1.5f)
			StallTicks++;
		PrevPos = State.m_Pos;

		if(!State.m_Alive)
		{
			Score += Scoring.m_DeathPenalty * -1.0f;
			return Score;
		}

		if(State.m_DeepFrozen || State.m_LiveFrozen || State.m_IsInFreeze)
		{
			Score += Scoring.m_FreezePenalty * -1.0f;
		}
	}

	// Best distance bonus
	Score += (StartGoalDist - BestGoalDist) * Scoring.m_BestGoalDistBonus;

	// Stall penalty
	Score -= (float)StallTicks * Scoring.m_StallPenaltyPerTick;

	// Minimum travel penalty
	if(Travel < Scoring.m_MinTravelDistance)
		Score -= Scoring.m_MinTravelPenalty;

	// Speed delta bonus (when far from goal)
	if(StartGoalDist > Scoring.m_SpeedBonusMinDist)
	{
		const float SpeedDelta = std::clamp(length(End.m_Vel) - length(Start.m_Vel), -Scoring.m_SpeedDeltaClamp, Scoring.m_SpeedDeltaClamp);
		Score += SpeedDelta * Scoring.m_SpeedDeltaBonus;
	}

	// Regress penalty
	if(EndGoalDist > StartGoalDist + Scoring.m_RegressThreshold)
		Score -= (EndGoalDist - StartGoalDist) * Scoring.m_RegressPenalty;

	// Grounded goal bonus
	const float GoalRadius = std::max(Scoring.m_GroundedGoalRadius, Trainer.m_GoalRadius);
	if(End.m_Grounded && EndGoalDist <= GoalRadius)
		Score += Scoring.m_GroundedGoalBonus;
	else if(EndGoalDist <= std::max(Scoring.m_NearGoalRadius, Trainer.m_GoalRadius * 1.5f))
		Score += Scoring.m_NearGoalBonus;

	// Hook bonus
	if(End.m_HookState == HOOK_FLYING || End.m_HookState == HOOK_GRABBED)
		Score += Scoring.m_HookBonus;

	return Score;
}

// Map index death check using collision
bool MapIndexDeath(int Index, CCollision *pCollision)
{
	if(!pCollision || Index < 0)
		return false;
	const int Tile = pCollision->GetTileIndex(Index);
	const int Front = pCollision->GetFrontTileIndex(Index);
	return Tile == TILE_DEATH || Front == TILE_DEATH;
}

// Map index freeze check using collision
bool MapIndexFreeze(int Index, CCollision *pCollision)
{
	if(!pCollision || Index < 0)
		return false;
	const int Tile = pCollision->GetTileIndex(Index);
	const int Front = pCollision->GetFrontTileIndex(Index);
	return Tile == TILE_FREEZE || Front == TILE_FREEZE ||
	       Tile == TILE_DFREEZE || Front == TILE_DFREEZE ||
	       Tile == TILE_LFREEZE || Front == TILE_LFREEZE;
}

// Collect 5 tile indices around a position
void CollectTouchedIndices(const vec2 &Pos, int (&aIndices)[5], CCollision *pCollision)
{
	if(!pCollision)
	{
		for(int &Index : aIndices)
			Index = -1;
		return;
	}
	const float Hs = CCharacterCore::PhysicalSize() / 2.0f;
	aIndices[0] = pCollision->GetPureMapIndex(Pos);
	aIndices[1] = pCollision->GetPureMapIndex(vec2(Pos.x - Hs, Pos.y));
	aIndices[2] = pCollision->GetPureMapIndex(vec2(Pos.x + Hs, Pos.y));
	aIndices[3] = pCollision->GetPureMapIndex(vec2(Pos.x, Pos.y - Hs));
	aIndices[4] = pCollision->GetPureMapIndex(vec2(Pos.x, Pos.y + Hs));
}

// Multi-ring hazard penalty
float StateHazardPenalty(const tas::CState &State, bool &OutNearFreeze, bool &OutNearDeath,
	CCollision *pCollision, const tas::CHazardConfig &Hazard)
{
	OutNearFreeze = false;
	OutNearDeath = false;

	if(!pCollision)
		return 0.0f;

	// Dead state
	if(!State.m_Alive)
	{
		OutNearDeath = true;
		return Hazard.m_DeadPenalty;
	}

	float Penalty = 0.0f;

	// Frozen state
	if(State.m_DeepFrozen || State.m_LiveFrozen || (State.m_IsInFreeze && State.m_FreezeTime > 0))
	{
		OutNearFreeze = true;
		Penalty += Hazard.m_FrozenStatePenalty;
	}

	// Collision box in walls
	if(pCollision->TestBox(State.m_Pos, CCharacterCore::PhysicalSizeVec2()))
		Penalty += Hazard.m_CollisionPenalty;

	// Direct touch indices
	int aTouched[5];
	CollectTouchedIndices(State.m_Pos, aTouched, pCollision);

	// Deduplicate
	std::vector<int> vBase;
	vBase.reserve(5);
	auto AddUnique = [&vBase](int Idx) {
		if(Idx < 0) return;
		for(int E : vBase) { if(E == Idx) return; }
		vBase.push_back(Idx);
	};

	for(int Idx : aTouched)
		AddUnique(Idx);

	// Direct touch penalty
	for(int Idx : vBase)
	{
		if(MapIndexDeath(Idx, pCollision))
		{
			OutNearDeath = true;
			Penalty += Hazard.m_DeathDirectPenalty;
		}
		if(MapIndexFreeze(Idx, pCollision))
		{
			OutNearFreeze = true;
			Penalty += Hazard.m_FreezeDirectPenalty;
		}
	}

	// Build ring 1 and ring 2
	const int Width = pCollision->GetWidth();
	const int Height = pCollision->GetHeight();

	std::vector<int> vRing1;
	std::vector<int> vRing2;

	for(int Idx : vBase)
	{
		const int TileX = Idx % Width;
		const int TileY = Idx / Width;

		for(int dy = -2; dy <= 2; dy++)
		{
			for(int dx = -2; dx <= 2; dx++)
			{
				const int NX = TileX + dx;
				const int NY = TileY + dy;
				if(NX < 0 || NX >= Width || NY < 0 || NY >= Height)
					continue;

				const int Dist = std::max(std::abs(dx), std::abs(dy));
				if(Dist == 0) continue;

				const int Neighbor = NY * Width + NX;
				if(Dist == 1)
					AddUnique(Neighbor);
				else if(Dist == 2)
				{
					// Need separate lists for ring1 vs ring2
				}
			}
		}
	}

	// Rebuild rings properly
	vRing1.clear();
	vRing2.clear();
	for(int Idx : vBase)
	{
		const int TileX = Idx % Width;
		const int TileY = Idx / Width;

		for(int dy = -2; dy <= 2; dy++)
		{
			for(int dx = -2; dx <= 2; dx++)
			{
				const int NX = TileX + dx;
				const int NY = TileY + dy;
				if(NX < 0 || NX >= Width || NY < 0 || NY >= Height)
					continue;

				const int Dist = std::max(std::abs(dx), std::abs(dy));
				if(Dist == 0) continue;

				const int Neighbor = NY * Width + NX;

				auto RingAddUnique = [](std::vector<int> &v, int N) {
					if(N < 0) return;
					for(int E : v) { if(E == N) return; }
					v.push_back(N);
				};

				if(Dist == 1)
					RingAddUnique(vRing1, Neighbor);
				else if(Dist == 2)
					RingAddUnique(vRing2, Neighbor);
			}
		}
	}

	// Ring 1 penalty
	for(int Idx : vRing1)
	{
		if(MapIndexDeath(Idx, pCollision))
		{
			OutNearDeath = true;
			Penalty += Hazard.m_DeathRing1Penalty;
		}
		if(MapIndexFreeze(Idx, pCollision))
		{
			OutNearFreeze = true;
			Penalty += Hazard.m_FreezeRing1Penalty;
		}
	}

	// Ring 2 penalty
	for(int Idx : vRing2)
	{
		if(MapIndexDeath(Idx, pCollision))
		{
			OutNearDeath = true;
			Penalty += Hazard.m_DeathRing2Penalty;
		}
		if(MapIndexFreeze(Idx, pCollision))
		{
			OutNearFreeze = true;
			Penalty += Hazard.m_FreezeRing2Penalty;
		}
	}

	return Penalty;
}

} // namespace

// ============================================================================
// Console command dispatch
// ============================================================================

void CTasNet::ConTasToggle(IConsole::IResult *pResult, void *pUserData)
{
	CTasNet *pSelf = static_cast<CTasNet *>(pUserData);
	pSelf->Toggle();
}

void CTasNet::ConTasPoint(IConsole::IResult *pResult, void *pUserData)
{
	CTasNet *pSelf = static_cast<CTasNet *>(pUserData);

	const char *pLine = pResult->NumArguments() > 0 ? pResult->GetString(0) : "";

	// Parse arguments manually
	std::vector<const char *> vArgs;
	const char *pCur = pLine;
	while(pCur && *pCur)
	{
		while(*pCur == ' ' || *pCur == '\t')
			pCur++;
		if(!*pCur)
			break;
		vArgs.push_back(pCur);
		// Find end of token
		while(*pCur && *pCur != ' ' && *pCur != '\t')
			pCur++;
		if(*pCur)
			*(const_cast<char *>(pCur)) = '\0';
		pCur++;
	}

	if(vArgs.empty())
	{
		vec2 Pos = pSelf->CursorWorldPos();
		Pos.x = std::floor(Pos.x / 32.0f) * 32.0f + 16.0f;
		Pos.y = std::floor(Pos.y / 32.0f) * 32.0f + 16.0f;
		pSelf->SetTargetPoint(Pos);
		return;
	}

	if(vArgs.size() == 1 && str_comp_nocase(vArgs[0], "clear") == 0)
	{
		pSelf->ClearTargetPoint();
		return;
	}

	if(vArgs.size() == 2)
	{
		float X = 0.0f, Y = 0.0f;
		char *pEndX = nullptr;
		char *pEndY = nullptr;
		X = strtof(vArgs[0], &pEndX);
		Y = strtof(vArgs[1], &pEndY);
		if(pEndX != vArgs[0] && *pEndX == '\0' && pEndY != vArgs[1] && *pEndY == '\0')
		{
			pSelf->SetTargetPoint(vec2(X * 32.0f + 16.0f, Y * 32.0f + 16.0f));
			return;
		}
	}

	pSelf->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "usage: tas_point | tas_point <x> <y> | tas_point clear");
}

void CTasNet::ConTasDebug(IConsole::IResult *pResult, void *pUserData)
{
	CTasNet *pSelf = static_cast<CTasNet *>(pUserData);
	int Level = pResult->GetInteger(0);
	pSelf->SetDebug(Level);
}

// ============================================================================
// Construction / Destruction
// ============================================================================

CTasNet::CTasNet()
{
	m_State = TAS_STATE_IDLE;
	m_Enabled = false;
	m_HasTarget = false;
	m_Debug = 0;
	m_ExecuteTick = 0;
	m_FireCounter = 0;
	m_TargetPos = vec2(0.0f, 0.0f);
	m_LastIssuedAction = tas::CAction();
	m_HasLastIssuedAction = false;
	m_StarvedTicks = 0;
	m_LastPathBuildTick = -1;
	m_LastPathStart = vec2(0.0f, 0.0f);
	m_LastPathGoal = vec2(0.0f, 0.0f);
	m_LastPlanningMs = 0;
	m_LastPlannerLogTick = -100000;
	m_aLastPlannerIssue[0] = '\0';
	m_DisableResync = true;

	m_Config = tas::CTasConfig();
	m_PathRebuildInterval = m_Config.m_Planner.m_PathRebuildInterval;
	m_PathRebuildMoveThreshold = m_Config.m_Planner.m_PathRebuildMoveThreshold;

	m_PlannerStopRequested = false;
	m_PlannerHasJob = false;
	m_PlannerBusy = false;
	m_PlannerHasResult = false;
	m_PlannerGeneration = 1;
	m_PlannerNextRequestId = 1;
	m_PlannerJobGeneration = 0;
	m_PlannerJobRequestId = 0;
	m_PlannerResultGeneration = 0;
	m_PlannerResultRequestId = 0;
}

CTasNet::~CTasNet()
{
	ShutdownPlannerThread();
	ShutdownRuntime();
}

// ============================================================================
// CComponent interface
// ============================================================================

void CTasNet::OnConsoleInit()
{
	Console()->Register("tas_toggle", "", CFGFLAG_CLIENT, ConTasToggle, this, "Toggle TAS on/off");
	Console()->Register("tas_point", "?r", CFGFLAG_CLIENT, ConTasPoint, this, "Set target point");
	Console()->Register("tas_debug", "i", CFGFLAG_CLIENT, ConTasDebug, this, "Set TAS debug level (0-2)");
}

void CTasNet::OnReset()
{
	ResetRuntime();
}

void CTasNet::OnMapLoad()
{
	InitRuntime();
}

void CTasNet::OnNewSnapshot()
{
	if(!m_pSimulator || !m_pSimulator->IsInitialized())
		return;

	// Sync tuning
	if(GameClient())
	{
		m_pSimulator->SetTuning(GameClient()->m_aTuning[g_Config.m_ClDummy]);
	}

	if(m_State != TAS_STATE_EXECUTING)
		return;

	// Pump results from background planner
	PumpPlannerResult();

	// Check if still alive
	tas::CState Current = GetCurrentState();
	if(!Current.m_Alive)
	{
		LogPlannerIssue("death", Current, ResolveGoal());
		Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "player not alive - stopping TAS");
		Stop();
		return;
	}

	// Check if frozen
	if(Current.m_DeepFrozen || Current.m_LiveFrozen || (Current.m_IsInFreeze && Current.m_FreezeTime > 0))
	{
		LogPlannerIssue("freeze", Current, ResolveGoal());
	}

	// Check if target reached
	if(HasReachedTarget(Current))
	{
		Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "target reached");
		Stop();
		return;
	}

	// If we exhausted the current action buffer, try to adopt a buffered macro
	if(m_ExecuteTick >= (int)m_vActions.size())
	{
		m_vActions.clear();
		m_vPredictedStates.clear();
		m_ExecuteTick = 0;

		if(AdoptBufferedMacro(Current))
		{
			m_StarvedTicks = 0;
		}
		else
		{
			++m_StarvedTicks;
			if(m_StarvedTicks == 3 || (m_StarvedTicks > 0 && m_StarvedTicks % 8 == 0))
			{
				LogPlannerIssue("planner_starved", Current, ResolveGoal());
			}
		}
	}
	else
	{
		m_StarvedTicks = 0;
	}

	// Prefetch next macro in background
	PrefetchNextMacro();
}

void CTasNet::OnRender()
{
	if(!Client() || Client()->State() != IClient::STATE_ONLINE)
		return;

	if(!m_pSimulator || !m_pSimulator->IsInitialized())
		return;

	// Pump planner results every frame
	PumpPlannerResult();

	// Debug rendering
	if(m_pDebugRender && m_Debug > 0)
	{
		RenderPath();
		RenderHud();
	}

	// Render predicted states as dots (inline, not via debug render)
	if(m_Debug >= 1 && !m_vPredictedStates.empty())
	{
		if(!Graphics())
			return;

		vec2 ScreenCenter = GameClient() ? GameClient()->m_Camera.m_Center : vec2(0.0f, 0.0f);
		float Zoom = GameClient() ? GameClient()->m_Camera.m_Zoom : 1.0f;
		float ScreenWidth = Graphics()->ScreenWidth() / Zoom;
		float ScreenHeight = Graphics()->ScreenHeight() / Zoom;

		Graphics()->MapScreen(
			ScreenCenter.x - ScreenWidth / 2.0f,
			ScreenCenter.y - ScreenHeight / 2.0f,
			ScreenCenter.x + ScreenWidth / 2.0f,
			ScreenCenter.y + ScreenHeight / 2.0f);

		size_t StartIdx = (m_State == TAS_STATE_EXECUTING) ? (size_t)std::min(m_ExecuteTick, (int)m_vPredictedStates.size()) : 0;

		Graphics()->TextureClear();
		Graphics()->QuadsBegin();

		for(size_t i = StartIdx; i < m_vPredictedStates.size(); i++)
		{
			const float Alpha = 0.55f - 0.35f * ((float)(i - StartIdx) / std::max(1, (int)m_vPredictedStates.size() - (int)StartIdx));
			const tas::CState &State = m_vPredictedStates[i];

			if(State.m_HookState == HOOK_FLYING || State.m_HookState == HOOK_GRABBED)
				Graphics()->SetColor(1.0f, 0.5f, 0.0f, Alpha);
			else
				Graphics()->SetColor(0.25f, 1.0f, 0.35f, Alpha);

			const float Size = 5.0f;
			IGraphics::CQuadItem Quad(State.m_Pos.x - Size / 2.0f, State.m_Pos.y - Size / 2.0f, Size, Size);
			Graphics()->QuadsDrawTL(&Quad, 1);
		}

		Graphics()->QuadsEnd();

		// Hook lines
		Graphics()->LinesBegin();
		for(size_t i = StartIdx; i < m_vPredictedStates.size(); i++)
		{
			const tas::CState &State = m_vPredictedStates[i];
			if(State.m_HookState == HOOK_FLYING || State.m_HookState == HOOK_GRABBED)
			{
				Graphics()->SetColor(1.0f, 0.5f, 0.0f, 0.6f);
				IGraphics::CLineItem Line(State.m_Pos.x, State.m_Pos.y, State.m_HookPos.x, State.m_HookPos.y);
				Graphics()->LinesDraw(&Line, 1);
			}
		}
		Graphics()->LinesEnd();
	}
}

// ============================================================================
// CursorWorldPos
// ============================================================================

vec2 CTasNet::CursorWorldPos() const
{
	if(!GameClient())
		return vec2(0.0f, 0.0f);

	vec2 Pos;
	if(GameClient()->m_Snap.m_SpecInfo.m_Active)
	{
		Pos = GameClient()->m_Camera.m_Center;
	}
	else
	{
		Pos = (GameClient()->m_Controls.m_aTargetPos[g_Config.m_ClDummy] - GameClient()->m_Camera.m_Center) * GameClient()->m_Camera.m_Zoom + GameClient()->m_Camera.m_Center;
	}

	CCollision *pCollision = Collision();
	if(!pCollision)
		return Pos;

	const float MaxX = std::max(0.0f, pCollision->GetWidth() * 32.0f - 1.0f);
	const float MaxY = std::max(0.0f, pCollision->GetHeight() * 32.0f - 1.0f);

	Pos.x = std::clamp(Pos.x, 0.0f, MaxX);
	Pos.y = std::clamp(Pos.y, 0.0f, MaxY);
	return Pos;
}

// ============================================================================
// GetCurrentState
// ============================================================================

tas::CState CTasNet::GetCurrentState() const
{
	tas::CState State;
	State.m_Alive = false;

	if(!GameClient() || !GameClient()->m_Snap.m_pLocalCharacter)
		return State;

	const CCharacterCore &Core = GameClient()->m_PredictedChar;
	State.FromCore(Core);

	int LocalId = GameClient()->m_Snap.m_LocalClientId;
	if(LocalId >= 0 && LocalId < MAX_CLIENTS)
	{
		const CGameClient::CClientData &ClientData = GameClient()->m_aClients[LocalId];
		State.m_Jetpack = ClientData.m_Jetpack;
		State.m_Solo = ClientData.m_Solo;
		State.m_CollisionDisabled = ClientData.m_CollisionDisabled;
		State.m_EndlessHook = ClientData.m_EndlessHook;
		State.m_EndlessJump = ClientData.m_EndlessJump;
		State.m_HookHitDisabled = ClientData.m_HookHitDisabled;
		State.m_Super = ClientData.m_Super;
		State.m_DeepFrozen = ClientData.m_DeepFrozen;
		State.m_LiveFrozen = ClientData.m_LiveFrozen;
		State.m_IsInFreeze = ClientData.m_FreezeEnd > 0;
		State.m_FreezeTime = State.m_IsInFreeze ? 50 : 0;
	}

	State.m_Alive = true;

	// Compute grounded state from collision
	if(m_pSimulator && m_pSimulator->IsInitialized() && m_pSimulator->Collision())
	{
		CCollision *pCol = m_pSimulator->Collision();
		const float Hs = CCharacterCore::PhysicalSize() / 2.0f;
		State.m_Grounded = pCol->CheckPoint(State.m_Pos.x + Hs, State.m_Pos.y + Hs + 5.0f) ||
		                   pCol->CheckPoint(State.m_Pos.x - Hs, State.m_Pos.y + Hs + 5.0f);
	}

	return State;
}

// ============================================================================
// State machine
// ============================================================================

void CTasNet::Start()
{
	if(!m_pSimulator || !m_pSimulator->IsInitialized())
	{
		Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "TAS not initialized");
		return;
	}

	if(!m_HasTarget)
	{
		Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "no target point set (use tas_point)");
		return;
	}

	tas::CState Current = GetCurrentState();
	if(!Current.m_Alive)
	{
		Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "player not alive");
		return;
	}

	if(GameClient())
		m_pSimulator->SetTuning(GameClient()->m_aTuning[g_Config.m_ClDummy]);

	m_vActions.clear();
	m_vPredictedStates.clear();
	m_ExecuteTick = 0;
	m_FireCounter = 0;
	m_LastIssuedAction = tas::CAction();
	m_HasLastIssuedAction = false;
	m_StarvedTicks = 0;
	m_LastPlanningMs = 0;
	m_aLastPlannerIssue[0] = '\0';
	m_vMacroBuffer.clear();

	m_Enabled = true;
	m_State = TAS_STATE_EXECUTING;

	if(m_Debug >= 1)
		RebuildDebugPath();

	PrefetchNextMacro();

	vec2 Goal = ResolveGoal();
	char aBuf[128];
	str_format(aBuf, sizeof(aBuf), "TAS started to (%.1f, %.1f)", Goal.x, Goal.y);
	Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", aBuf);
}

void CTasNet::Stop()
{
	ResetPlannerState();

	m_State = TAS_STATE_IDLE;
	m_Enabled = false;
	m_ExecuteTick = 0;
	m_FireCounter = 0;
	m_vActions.clear();
	m_vPredictedStates.clear();
	m_vDebugPath.clear();
	m_LastIssuedAction = tas::CAction();
	m_HasLastIssuedAction = false;
	m_StarvedTicks = 0;
	m_LastPlanningMs = 0;
	m_aLastPlannerIssue[0] = '\0';
	m_vMacroBuffer.clear();

	Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "TAS stopped");
}

void CTasNet::Toggle()
{
	if(IsActive())
		Stop();
	else
		Start();
}

void CTasNet::Pause()
{
	if(m_State == TAS_STATE_EXECUTING)
	{
		m_State = TAS_STATE_PAUSED;
		Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "TAS paused");
	}
}

void CTasNet::Resume()
{
	if(m_State == TAS_STATE_PAUSED)
	{
		m_State = TAS_STATE_EXECUTING;
		Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "TAS resumed");
	}
}

// ============================================================================
// Goal management
// ============================================================================

void CTasNet::BeginPointSelection()
{
	m_Enabled = true;
	m_State = TAS_STATE_SELECTING_POINT;
	Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "click to select target point (or use tas_point)");
}

void CTasNet::SetTargetPoint(const vec2 &Pos)
{
	CCollision *pCollision = Collision();
	if(pCollision)
	{
		const float MaxX = pCollision->GetWidth() * 32.0f;
		const float MaxY = pCollision->GetHeight() * 32.0f;
		if(Pos.x < 0.0f || Pos.y < 0.0f || Pos.x >= MaxX || Pos.y >= MaxY)
		{
			Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "target point out of map bounds");
			return;
		}
	}

	m_TargetPos = Pos;
	m_HasTarget = true;

	ResetPlannerState();
	m_LastPathBuildTick = -1;
	m_LastPathStart = vec2(0.0f, 0.0f);
	m_LastPathGoal = m_TargetPos;
	m_LastPlanningMs = 0;
	m_aLastPlannerIssue[0] = '\0';

	char aBuf[128];
	str_format(aBuf, sizeof(aBuf), "TAS target set to (%.1f, %.1f)", m_TargetPos.x, m_TargetPos.y);
	Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", aBuf);

	if(m_Debug >= 1)
		RebuildDebugPath();

	if(m_State == TAS_STATE_SELECTING_POINT)
		m_State = TAS_STATE_IDLE;
}

void CTasNet::ClearTargetPoint()
{
	m_HasTarget = false;
	m_TargetPos = vec2(0.0f, 0.0f);
	m_vActions.clear();
	m_vPredictedStates.clear();
	m_vDebugPath.clear();
	m_ExecuteTick = 0;
	m_LastPathBuildTick = -1;
	m_LastPathStart = vec2(0.0f, 0.0f);
	m_LastPathGoal = vec2(0.0f, 0.0f);
	m_LastIssuedAction = tas::CAction();
	m_HasLastIssuedAction = false;
	m_StarvedTicks = 0;
	m_LastPlanningMs = 0;
	m_aLastPlannerIssue[0] = '\0';
	m_vMacroBuffer.clear();
	ResetPlannerState();

	Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "TAS target point cleared");
}

// ============================================================================
// Debug
// ============================================================================

void CTasNet::SetDebug(int Debug)
{
	m_Debug = std::clamp(Debug, 0, 2);

	if(m_pDebugRender)
		m_pDebugRender->SetDebugLevel(m_Debug);

	if(m_Debug >= 1)
		RebuildDebugPath();
	else
		m_vDebugPath.clear();

	char aBuf[64];
	str_format(aBuf, sizeof(aBuf), "TAS debug = %d", m_Debug);
	Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", aBuf);
}

// ============================================================================
// SetComputedPath
// ============================================================================

void CTasNet::SetComputedPath(const std::vector<tas::CAction> &vActions)
{
	m_vActions = vActions;
	m_ExecuteTick = 0;
	m_FireCounter = 0;
	m_vPredictedStates.clear();
	m_vDebugPath.clear();
	m_LastIssuedAction = tas::CAction();
	m_HasLastIssuedAction = false;
	m_StarvedTicks = 0;
	m_LastPlanningMs = 0;
	m_aLastPlannerIssue[0] = '\0';

	if(m_vActions.empty())
	{
		m_State = TAS_STATE_IDLE;
		m_Enabled = false;
		Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "TAS path is empty");
		return;
	}

	if(m_pSimulator && m_pSimulator->IsInitialized())
	{
		tas::CState SimState = GetCurrentState();
		for(const auto &Action : m_vActions)
		{
			SimState = m_pSimulator->Simulate(SimState, Action);
			m_vPredictedStates.push_back(SimState);
		}
	}

	m_State = TAS_STATE_EXECUTING;
	m_Enabled = true;

	char aBuf[64];
	str_format(aBuf, sizeof(aBuf), "TAS path ready: %d ticks", (int)m_vActions.size());
	Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", aBuf);
}

// ============================================================================
// OnInputConsumed
// ============================================================================

void CTasNet::OnInputConsumed()
{
	if(m_State != TAS_STATE_EXECUTING)
		return;

	++m_ExecuteTick;
	if(m_ExecuteTick >= (int)m_vActions.size())
	{
		m_ExecuteTick = (int)m_vActions.size();
	}
	else if((int)m_vActions.size() - m_ExecuteTick <= 8)
	{
		PrefetchNextMacro();
	}
}

// ============================================================================
// FillInput
// ============================================================================

bool CTasNet::FillInput(CNetObj_PlayerInput *pInput)
{
	if(!pInput)
		return false;
	if(m_State != TAS_STATE_EXECUTING)
		return false;

	const tas::CAction *pAction = nullptr;

	if(m_ExecuteTick >= 0 && m_ExecuteTick < (int)m_vActions.size())
	{
		pAction = &m_vActions[m_ExecuteTick];
	}

	if(!pAction)
	{
		if(!m_HasLastIssuedAction)
		{
			if(!m_HasTarget)
				return false;

			const tas::CState Current = GetCurrentState();
			if(!Current.m_Alive)
				return false;

			const vec2 ToGoal = ResolveGoal() - Current.m_Pos;
			tas::CAction Fallback;
			Fallback.m_Direction = ToGoal.x > 12.0f ? 1 : (ToGoal.x < -12.0f ? -1 : 0);
			Fallback.m_Jump = (Current.m_Grounded || Current.m_EndlessJump || !(Current.m_Jumped & 2)) && ToGoal.y < -24.0f;
			Fallback.m_Hook = false;
			Fallback.m_Fire = false;
			Fallback.m_WantedWeapon = Current.m_ActiveWeapon;
			Fallback.m_TargetAngle = std::atan2(ToGoal.y, ToGoal.x);
			m_LastIssuedAction = Fallback;
			m_HasLastIssuedAction = true;
		}
		pAction = &m_LastIssuedAction;
	}
	else
	{
		m_LastIssuedAction = *pAction;
		m_HasLastIssuedAction = true;
	}

	mem_zero(pInput, sizeof(*pInput));

	pInput->m_Direction = pAction->m_Direction;
	pInput->m_Jump = pAction->m_Jump ? 1 : 0;
	pInput->m_Hook = pAction->m_Hook ? 1 : 0;
	pInput->m_WantedWeapon = pAction->m_WantedWeapon;
	pInput->m_NextWeapon = 0;
	pInput->m_PrevWeapon = 0;
	pInput->m_PlayerFlags = PLAYERFLAG_PLAYING;

	if(pAction->m_Fire)
		++m_FireCounter;

	pInput->m_Fire = m_FireCounter;
	pInput->m_TargetX = (int)(std::cos(pAction->m_TargetAngle) * 100.0f);
	pInput->m_TargetY = (int)(std::sin(pAction->m_TargetAngle) * 100.0f);

	if(!pInput->m_TargetX && !pInput->m_TargetY)
		pInput->m_TargetX = 1;

	return true;
}

// ============================================================================
// Query methods
// ============================================================================

const char *CTasNet::StateName() const
{
	switch(m_State)
	{
	case TAS_STATE_IDLE: return "IDLE";
	case TAS_STATE_SELECTING_POINT: return "SELECTING";
	case TAS_STATE_EXECUTING: return "EXECUTING";
	case TAS_STATE_PAUSED: return "PAUSED";
	default: return "UNKNOWN";
	}
}

bool CTasNet::IsActive() const
{
	return m_State != TAS_STATE_IDLE;
}

bool CTasNet::IsExecuting() const
{
	return m_State == TAS_STATE_EXECUTING;
}

bool CTasNet::HasControl() const
{
	return m_State == TAS_STATE_EXECUTING || m_State == TAS_STATE_SELECTING_POINT;
}

// ============================================================================
// ResolveGoal
// ============================================================================

vec2 CTasNet::ResolveGoal() const
{
	return m_TargetPos;
}

// ============================================================================
// ResolvePolicyContext
// ============================================================================

void CTasNet::ResolvePolicyContext(const tas::CState &State, vec2 &OutGoal, vec2 &OutWaypoint1, vec2 &OutWaypoint2, vec2 &OutPathDir, std::vector<vec2> *pOutPath)
{
	const vec2 FinalGoal = ResolveGoal();

	if(!m_pTrainer || !m_pTrainer->IsInitialized() || !State.m_Alive || !m_HasTarget)
	{
		OutGoal = FinalGoal;
		OutWaypoint1 = FinalGoal;
		OutWaypoint2 = FinalGoal;

		const vec2 ToGoal = FinalGoal - State.m_Pos;
		const float Len = length(ToGoal);
		OutPathDir = Len > 0.0001f ? ToGoal / Len : vec2(0.0f, 0.0f);

		if(pOutPath)
			pOutPath->clear();
		return;
	}

	const int NowTick = Client() ? Client()->GameTick(g_Config.m_ClDummy) : 0;
	const bool PathEmpty = m_vDebugPath.empty();
	const bool GoalChanged = distance(FinalGoal, m_LastPathGoal) > 1.0f;
	const bool MovedFar = distance(State.m_Pos, m_LastPathStart) > m_PathRebuildMoveThreshold;
	const bool TimeExpired = m_LastPathBuildTick < 0 || (NowTick - m_LastPathBuildTick) >= m_PathRebuildInterval;
	const bool AllowRebuild = pOutPath != nullptr;
	const bool NeedRebuild = AllowRebuild && (PathEmpty || GoalChanged || MovedFar || TimeExpired);

	std::vector<vec2> vLocalPath;

	if(NeedRebuild)
	{
		if(!m_pTrainer->BuildDebugPath(State.m_Pos, FinalGoal, vLocalPath))
		{
			OutGoal = FinalGoal;
			OutWaypoint1 = FinalGoal;
			OutWaypoint2 = FinalGoal;

			const vec2 ToGoal = FinalGoal - State.m_Pos;
			const float Len = length(ToGoal);
			OutPathDir = Len > 0.0001f ? ToGoal / Len : vec2(0.0f, 0.0f);

			if(pOutPath)
				pOutPath->clear();
			return;
		}

		m_LastPathBuildTick = NowTick;
		m_LastPathStart = State.m_Pos;
		m_LastPathGoal = FinalGoal;
	}
	else
	{
		vLocalPath = m_vDebugPath;
	}

	if(m_pTrainer)
	{
		m_pTrainer->SelectPolicyContext(State.m_Pos, FinalGoal, OutGoal, OutWaypoint1, OutWaypoint2, OutPathDir);
	}
	else
	{
		OutGoal = FinalGoal;
		OutWaypoint1 = FinalGoal;
		OutWaypoint2 = FinalGoal;
		const vec2 ToGoal = FinalGoal - State.m_Pos;
		const float Len = length(ToGoal);
		OutPathDir = Len > 0.0001f ? ToGoal / Len : vec2(0.0f, 0.0f);
	}

	if(pOutPath)
		*pOutPath = std::move(vLocalPath);
}

// ============================================================================
// HasReachedTarget
// ============================================================================

bool CTasNet::HasReachedTarget(const tas::CState &State) const
{
	CCollision *pCollision = Collision();
	if(!pCollision || !State.m_Alive || !m_HasTarget)
		return false;

	vec2 Goal = ResolveGoal();
	if(Goal.x < 0.0f || Goal.y < 0.0f)
		return false;

	// Check if goal is a finish tile
	int GoalIndex = pCollision->GetPureMapIndex(Goal);
	bool GoalIsFinish = false;
	if(GoalIndex >= 0)
	{
		int Tile = pCollision->GetTileIndex(GoalIndex);
		int Front = pCollision->GetFrontTileIndex(GoalIndex);
		GoalIsFinish = (Tile == TILE_FINISH || Front == TILE_FINISH);
	}

	if(GoalIsFinish)
	{
		const float Hs = CCharacterCore::PhysicalSize() / 2.0f;
		int Indices[5];
		Indices[0] = pCollision->GetPureMapIndex(State.m_Pos);
		Indices[1] = pCollision->GetPureMapIndex(vec2(State.m_Pos.x - Hs, State.m_Pos.y));
		Indices[2] = pCollision->GetPureMapIndex(vec2(State.m_Pos.x + Hs, State.m_Pos.y));
		Indices[3] = pCollision->GetPureMapIndex(vec2(State.m_Pos.x, State.m_Pos.y - Hs));
		Indices[4] = pCollision->GetPureMapIndex(vec2(State.m_Pos.x, State.m_Pos.y + Hs));

		for(int i = 0; i < 5; i++)
		{
			if(Indices[i] < 0)
				continue;
			int Tile = pCollision->GetTileIndex(Indices[i]);
			int Front = pCollision->GetFrontTileIndex(Indices[i]);
			if(Tile == TILE_FINISH || Front == TILE_FINISH)
				return true;
		}
	}

	const float Dist = distance(State.m_Pos, Goal);
	const float Speed = length(State.m_Vel);
	const float GoalRadius = m_Config.m_Trainer.m_GoalRadius;

	if(Dist <= GoalRadius && Speed <= 2.0f)
		return true;

	if(Dist <= GoalRadius * 0.75f && Speed <= 0.75f)
		return true;

	if(Dist <= 10.0f && Speed <= 0.10f && State.m_Grounded)
		return true;

	return false;
}

// ============================================================================
// CollectTouchedIndices (member wrapper)
// ============================================================================

void CTasNet::CollectTouchedIndices(const vec2 &Pos, int (&aIndices)[5]) const
{
	::CollectTouchedIndices(Pos, aIndices, Collision());
}

// ============================================================================
// MapIndexDeath / MapIndexFreeze (member wrappers)
// ============================================================================

bool CTasNet::MapIndexDeath(int Index) const
{
	return ::MapIndexDeath(Index, Collision());
}

bool CTasNet::MapIndexFreeze(int Index) const
{
	return ::MapIndexFreeze(Index, Collision());
}

// ============================================================================
// StateHazardPenalty (member wrapper)
// ============================================================================

float CTasNet::StateHazardPenalty(const tas::CState &State, bool &OutNearFreeze, bool &OutNearDeath) const
{
	return ::StateHazardPenalty(State, OutNearFreeze, OutNearDeath, Collision(), m_Config.m_Hazard);
}

// ============================================================================
// LogPlannerIssue
// ============================================================================

void CTasNet::LogPlannerIssue(const char *pReason, const tas::CState &State, const vec2 &Goal, const tas::CMacroAction *pMacro, float Score)
{
	if(!pReason || !pReason[0] || !Console())
		return;

	const int NowTick = Client() ? Client()->GameTick(g_Config.m_ClDummy) : 0;
	if(m_aLastPlannerIssue[0] != '\0' && str_comp(m_aLastPlannerIssue, pReason) == 0 && NowTick - m_LastPlannerLogTick < 20)
		return;

	char aBuf[256];
	if(pMacro)
	{
		str_format(aBuf, sizeof(aBuf),
			"[planner] %s pos=(%.0f %.0f) vel=(%.2f %.2f) goal=(%.0f %.0f) ticks=%d dir=%d->%d jump=%d hook=%d score=%.1f buf=%d wait=%d plan=%dms",
			pReason,
			State.m_Pos.x, State.m_Pos.y,
			State.m_Vel.x, State.m_Vel.y,
			Goal.x, Goal.y,
			pMacro->m_Ticks,
			pMacro->m_DirectionA, pMacro->m_DirectionB,
			pMacro->m_JumpTick,
			pMacro->m_HookStartTick,
			Score,
			(int)m_vMacroBuffer.size(),
			m_StarvedTicks,
			m_LastPlanningMs);
	}
	else
	{
		str_format(aBuf, sizeof(aBuf),
			"[planner] %s pos=(%.0f %.0f) vel=(%.2f %.2f) goal=(%.0f %.0f) score=%.1f buf=%d wait=%d plan=%dms",
			pReason,
			State.m_Pos.x, State.m_Pos.y,
			State.m_Vel.x, State.m_Vel.y,
			Goal.x, Goal.y,
			Score,
			(int)m_vMacroBuffer.size(),
			m_StarvedTicks,
			m_LastPlanningMs);
	}

	str_copy(m_aLastPlannerIssue, pReason, sizeof(m_aLastPlannerIssue));
	m_LastPlannerLogTick = NowTick;
	Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", aBuf);
}

// ============================================================================
// PlannedHorizonTicks
// ============================================================================

int CTasNet::PlannedHorizonTicks() const
{
	int Horizon = std::max(0, (int)m_vActions.size() - m_ExecuteTick);
	for(const tas::CSearchResult &Buffered : m_vMacroBuffer)
		Horizon += (int)Buffered.m_vActions.size();
	return Horizon;
}

// ============================================================================
// BuildPlannerSearchConfig
// ============================================================================

tas::CPlannerConfig CTasNet::BuildPlannerSearchConfig() const
{
	tas::CPlannerConfig Search = m_Config.m_Planner;

	const int Horizon = PlannedHorizonTicks();
	const bool NoBufferedPlan = m_vMacroBuffer.empty();
	const bool RunningDry = Horizon <= m_Config.m_Planner.m_UrgentHorizonTicks;
	const bool Urgent = m_StarvedTicks > 0 || NoBufferedPlan || RunningDry;

	if(Urgent)
	{
		Search.m_TopK = m_Config.m_Planner.m_UrgentTopK;
		Search.m_BeamWidth = m_Config.m_Planner.m_UrgentBeamWidth;
		Search.m_BeamDepth = m_Config.m_Planner.m_UrgentBeamDepth;
		Search.m_RolloutDepth = m_Config.m_Planner.m_UrgentRolloutDepth;
		Search.m_MacroCount = m_Config.m_Planner.m_UrgentMacroCount;
	}

	return Search;
}

// ============================================================================
// RebuildDebugPath
// ============================================================================

void CTasNet::RebuildDebugPath()
{
	m_vDebugPath.clear();

	if(!m_HasTarget || !m_pTrainer || !m_pTrainer->IsInitialized())
		return;

	tas::CState Current = GetCurrentState();
	if(!Current.m_Alive)
		return;

	m_pTrainer->BuildDebugPath(Current.m_Pos, ResolveGoal(), m_vDebugPath);
	m_LastPathBuildTick = Client() ? Client()->GameTick(g_Config.m_ClDummy) : 0;
	m_LastPathStart = Current.m_Pos;
	m_LastPathGoal = ResolveGoal();
}

// ============================================================================
// RenderPath
// ============================================================================

void CTasNet::RenderPath()
{
	vec2 GoalPos(-1.0f, -1.0f);
	bool DrawGoal = false;

	if(m_HasTarget)
	{
		GoalPos = ResolveGoal();
		DrawGoal = GoalPos.x >= 0.0f && GoalPos.y >= 0.0f;
	}

	if(m_vPredictedStates.empty() && m_vDebugPath.empty() && !DrawGoal && m_vMacroBuffer.empty())
		return;

	if(!Graphics())
		return;

	vec2 ScreenCenter = GameClient() ? GameClient()->m_Camera.m_Center : vec2(0.0f, 0.0f);
	float Zoom = GameClient() ? GameClient()->m_Camera.m_Zoom : 1.0f;
	float ScreenWidth = Graphics()->ScreenWidth() / Zoom;
	float ScreenHeight = Graphics()->ScreenHeight() / Zoom;

	Graphics()->MapScreen(
		ScreenCenter.x - ScreenWidth / 2.0f,
		ScreenCenter.y - ScreenHeight / 2.0f,
		ScreenCenter.x + ScreenWidth / 2.0f,
		ScreenCenter.y + ScreenHeight / 2.0f);

	// Debug path (A* nodes)
	if(!m_vDebugPath.empty() && m_Debug >= 1)
	{
		Graphics()->TextureClear();
		Graphics()->LinesBegin();
		Graphics()->SetColor(0.3f, 0.3f, 1.0f, 0.5f);
		for(size_t i = 1; i < m_vDebugPath.size(); i++)
		{
			IGraphics::CLineItem Line(m_vDebugPath[i - 1].x, m_vDebugPath[i - 1].y, m_vDebugPath[i].x, m_vDebugPath[i].y);
			Graphics()->LinesDraw(&Line, 1);
		}
		Graphics()->LinesEnd();

		Graphics()->QuadsBegin();
		Graphics()->SetColor(0.55f, 0.75f, 1.0f, 0.45f);
		for(const vec2 &Node : m_vDebugPath)
		{
			const float Size = 7.0f;
			IGraphics::CQuadItem Quad(Node.x - Size / 2.0f, Node.y - Size / 2.0f, Size, Size);
			Graphics()->QuadsDrawTL(&Quad, 1);
		}
		Graphics()->QuadsEnd();
	}

	// Predicted states path
	if(!m_vPredictedStates.empty())
	{
		Graphics()->TextureClear();
		Graphics()->LinesBegin();

		size_t StartIdx = (m_State == TAS_STATE_EXECUTING) ? (size_t)std::min(m_ExecuteTick, (int)m_vPredictedStates.size()) : 0;

		for(size_t i = StartIdx + 1; i < m_vPredictedStates.size(); i++)
		{
			vec2 From = m_vPredictedStates[i - 1].m_Pos;
			vec2 To = m_vPredictedStates[i].m_Pos;

			float Denom = (float)std::max((int)m_vPredictedStates.size() - (int)StartIdx, 1);
			float Progress = (float)(i - StartIdx) / Denom;

			float R = 0.0f, G = 1.0f, B = 0.0f;

			if(m_vPredictedStates[i].m_HookState == HOOK_FLYING || m_vPredictedStates[i].m_HookState == HOOK_GRABBED)
			{
				R = 1.0f; G = 1.0f; B = 0.0f;
			}
			else if(!m_vPredictedStates[i].m_Grounded)
			{
				R = 0.0f; G = 0.5f; B = 1.0f;
			}

			Graphics()->SetColor(R, G, B, 1.0f - Progress * 0.5f);
			IGraphics::CLineItem Line(From.x, From.y, To.x, To.y);
			Graphics()->LinesDraw(&Line, 1);
		}

		Graphics()->LinesEnd();
	}

	// Buffered macros
	for(size_t MacroIdx = 0; MacroIdx < m_vMacroBuffer.size(); MacroIdx++)
	{
		const tas::CSearchResult &Buffered = m_vMacroBuffer[MacroIdx];
		if(Buffered.m_vStates.empty())
			continue;

		const float Fade = 1.0f - (float)MacroIdx / (float)std::max((int)m_vMacroBuffer.size(), 1) * 0.55f;

		Graphics()->TextureClear();
		Graphics()->LinesBegin();
		Graphics()->SetColor(0.7f, 1.0f, 0.7f, 0.35f * Fade);
		for(size_t i = 1; i < Buffered.m_vStates.size(); i++)
		{
			const vec2 From = Buffered.m_vStates[i - 1].m_Pos;
			const vec2 To = Buffered.m_vStates[i].m_Pos;
			IGraphics::CLineItem Line(From.x, From.y, To.x, To.y);
			Graphics()->LinesDraw(&Line, 1);
		}
		Graphics()->LinesEnd();
	}

	// Goal marker
	if(DrawGoal)
	{
		Graphics()->TextureClear();
		Graphics()->QuadsBegin();
		Graphics()->SetColor(1.0f, 0.0f, 0.0f, 0.8f);
		const float Size = 16.0f;
		IGraphics::CQuadItem Quad(GoalPos.x - Size / 2.0f, GoalPos.y - Size / 2.0f, Size, Size);
		Graphics()->QuadsDrawTL(&Quad, 1);
		Graphics()->QuadsEnd();

		Graphics()->LinesBegin();
		Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
		IGraphics::CLineItem Lines[2] = {
			IGraphics::CLineItem(GoalPos.x - Size, GoalPos.y, GoalPos.x + Size, GoalPos.y),
			IGraphics::CLineItem(GoalPos.x, GoalPos.y - Size, GoalPos.x, GoalPos.y + Size)
		};
		Graphics()->LinesDraw(Lines, 2);
		Graphics()->LinesEnd();
	}
}

// ============================================================================
// RenderHud
// ============================================================================

void CTasNet::RenderHud()
{
	if(!TextRender() || !Graphics())
		return;

	if(m_State == TAS_STATE_IDLE && !m_HasTarget)
		return;

	Graphics()->MapScreen(0.0f, 0.0f, Graphics()->ScreenWidth(), Graphics()->ScreenHeight());

	char aBuf[256];
	const float FontSize = 12.0f;
	float X = 10.0f;
	float Y = 50.0f;

	str_format(aBuf, sizeof(aBuf), "[TAS] %s", StateName());
	TextRender()->Text(X, Y, FontSize, aBuf, -1);
	Y += FontSize + 2.0f;

	if(m_State == TAS_STATE_EXECUTING && !m_vActions.empty())
	{
		float Progress = (float)m_ExecuteTick / (float)std::max((int)m_vActions.size(), 1) * 100.0f;
		str_format(aBuf, sizeof(aBuf), "Tick: %d / %d (%.1f%%)", m_ExecuteTick, (int)m_vActions.size(), Progress);
		TextRender()->Text(X, Y, FontSize, aBuf, -1);
		Y += FontSize + 2.0f;
	}

	if(m_HasTarget)
	{
		vec2 Goal = ResolveGoal();
		str_format(aBuf, sizeof(aBuf), "Target: (%.0f, %.0f)", Goal.x, Goal.y);
		TextRender()->Text(X, Y, FontSize, aBuf, -1);
		Y += FontSize + 2.0f;

		tas::CState Current = GetCurrentState();
		if(Current.m_Alive)
		{
			float Dist = distance(Current.m_Pos, Goal);
			str_format(aBuf, sizeof(aBuf), "Distance: %.0f", Dist);
			TextRender()->Text(X, Y, FontSize, aBuf, -1);
			Y += FontSize + 2.0f;
		}
	}

	if(m_Debug >= 1 && !m_vDebugPath.empty())
	{
		str_format(aBuf, sizeof(aBuf), "Debug path: %d nodes", (int)m_vDebugPath.size());
		TextRender()->Text(X, Y, FontSize, aBuf, -1);
		Y += FontSize + 2.0f;
	}

	if(m_State == TAS_STATE_EXECUTING)
	{
		str_format(aBuf, sizeof(aBuf), "Planner buffer: %d / %d", (int)m_vMacroBuffer.size(), m_Config.m_Planner.m_BufferMaxSize);
		TextRender()->Text(X, Y, FontSize, aBuf, -1);
		Y += FontSize + 2.0f;

		str_format(aBuf, sizeof(aBuf), "Planner time: %d ms", m_LastPlanningMs);
		TextRender()->Text(X, Y, FontSize, aBuf, -1);
		Y += FontSize + 2.0f;

		if(m_StarvedTicks > 0)
		{
			str_format(aBuf, sizeof(aBuf), "Planner wait: %d ticks", m_StarvedTicks);
			TextRender()->Text(X, Y, FontSize, aBuf, -1);
			Y += FontSize + 2.0f;
		}
	}

	if(m_aLastPlannerIssue[0] != '\0')
	{
		str_format(aBuf, sizeof(aBuf), "Issue: %s", m_aLastPlannerIssue);
		TextRender()->Text(X, Y, FontSize, aBuf, -1);
		Y += FontSize + 2.0f;
	}
}

// ============================================================================
// Background planner thread lifecycle
// ============================================================================

void CTasNet::InitPlannerThread()
{
	if(m_PlannerThread.joinable())
	{
		ShutdownPlannerThread();
	}

	ResetPlannerState();

	CCollision *pCollision = Collision();
	if(!pCollision)
	{
		Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "cannot init planner thread: no collision");
		return;
	}

	if(!m_pPlannerSimulator)
	{
		m_pPlannerSimulator = std::make_unique<tas::CSimulator>();
	}

	try
	{
		m_pPlannerSimulator->Init(pCollision, GameClient() ? GameClient()->m_aTuning[g_Config.m_ClDummy] : CTuningParams());
	}
	catch(const std::exception &e)
	{
		char aBuf[256];
		str_format(aBuf, sizeof(aBuf), "planner simulator init failed: %s", e.what());
		Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", aBuf);
		return;
	}

	{
		std::lock_guard<std::mutex> Lock(m_PlannerMutex);
		m_PlannerStopRequested = false;
		m_PlannerHasJob = false;
		m_PlannerBusy = false;
		m_PlannerHasResult = false;
	}

	try
	{
		m_PlannerThread = std::thread(&CTasNet::PlannerThreadMain, this);
	}
	catch(const std::exception &e)
	{
		char aBuf[256];
		str_format(aBuf, sizeof(aBuf), "failed to create planner thread: %s", e.what());
		Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", aBuf);
	}
}

void CTasNet::ShutdownPlannerThread()
{
	{
		std::lock_guard<std::mutex> Lock(m_PlannerMutex);
		m_PlannerStopRequested = true;
		m_PlannerHasJob = false;
	}
	m_PlannerCv.notify_all();

	if(m_PlannerThread.joinable())
	{
		m_PlannerThread.join();
	}

	ResetPlannerState();
	m_pPlannerSimulator.reset();
}

void CTasNet::ResetPlannerState()
{
	std::lock_guard<std::mutex> Lock(m_PlannerMutex);
	m_PlannerGeneration++;
	m_PlannerHasJob = false;
	m_PlannerBusy = false;
	m_PlannerHasResult = false;
	m_PlannerJobGeneration = 0;
	m_PlannerJobRequestId = 0;
	m_PlannerResultGeneration = 0;
	m_PlannerResultRequestId = 0;
	m_vMacroBuffer.clear();
}

// ============================================================================
// PlannerThreadMain
// ============================================================================

void CTasNet::PlannerThreadMain()
{
	for(;;)
	{
		tas::CState JobStart;
		vec2 JobGoal, JobWaypoint1, JobWaypoint2, JobPathDir;
		CTuningParams JobTuning;
		tas::CPlannerConfig JobSearchConfig;
		uint64_t JobGeneration, JobRequestId;

		{
			std::unique_lock<std::mutex> Lock(m_PlannerMutex);
			m_PlannerCv.wait(Lock, [this]() {
				return m_PlannerStopRequested || m_PlannerHasJob;
			});

			if(m_PlannerStopRequested)
				break;

			if(!m_PlannerHasJob)
				continue;

			JobStart = m_PlannerJobStartState;
			JobGoal = m_PlannerJobGoal;
			JobWaypoint1 = m_PlannerJobWaypoint1;
			JobWaypoint2 = m_PlannerJobWaypoint2;
			JobPathDir = m_PlannerJobPathDir;
			JobTuning = m_PlannerJobTuning;
			JobSearchConfig = m_PlannerJobSearchConfig;
			JobGeneration = m_PlannerJobGeneration;
			JobRequestId = m_PlannerJobRequestId;

			m_PlannerHasJob = false;
			m_PlannerBusy = true;
		}

		// Perform planning
		tas::CSearchResult Result;
		Result.m_Success = false;
		Result.m_PlanningMs = 0;

		try
		{
			if(!m_pPlannerSimulator || !m_pPlannerSimulator->IsInitialized())
			{
				str_copy(Result.m_aReason, "simulator_not_initialized", sizeof(Result.m_aReason));
			}
			else if(!JobStart.m_Alive)
			{
				str_copy(Result.m_aReason, "start_state_dead", sizeof(Result.m_aReason));
			}
			else
			{
				m_pPlannerSimulator->SetTuning(JobTuning);

				const auto PlanStart = std::chrono::steady_clock::now();

				if(m_pAgent && m_pAgent->IsInitialized() && m_Config.m_Planner.IsValid())
				{
					// Generate candidate macros using the agent
					std::vector<tas::CMacroAction> vCandidates;
					m_pAgent->BuildMacroActions(JobStart, JobGoal, vCandidates, JobSearchConfig.m_MacroCount);

					if(!vCandidates.empty())
					{
						// Score each candidate
						struct CScored
						{
							tas::CMacroAction m_Macro;
							tas::CState m_EndState;
							std::vector<tas::CAction> m_vActions;
							std::vector<tas::CState> m_vStates;
							float m_Score = -1e30f;
							bool m_IsSafe = true;
						};

						std::vector<CScored> vScored;
						vScored.reserve(vCandidates.size());

						int SafeCount = 0;
						int HazardCount = 0;

						for(const tas::CMacroAction &Macro : vCandidates)
						{
							CScored Entry;
							Entry.m_Macro = Macro;

							// Expand macro to actions
							ExpandMacroActions(Macro, Entry.m_vActions);

							// Simulate each action
							tas::CState EndState = JobStart;
							bool Valid = true;
							for(const auto &Action : Entry.m_vActions)
							{
								EndState = m_pPlannerSimulator->Simulate(EndState, Action);
								if(!EndState.m_Alive)
								{
									Valid = false;
									break;
								}
								Entry.m_vStates.push_back(EndState);
							}

							if(!Valid)
							{
								Entry.m_Score = m_Config.m_Scoring.m_DeathPenalty * -1.0f;
								Entry.m_IsSafe = false;
								Entry.m_EndState = EndState;
								HazardCount++;
								vScored.push_back(std::move(Entry));
								continue;
							}

							Entry.m_EndState = EndState;
							Entry.m_Score = ScoreMacro(JobStart, EndState, JobGoal, JobWaypoint1, JobWaypoint2, JobPathDir, Entry.m_vStates, m_Config.m_Scoring, m_Config.m_Trainer);

							// Freeze proximity: проверяем ВСЕ промежуточные состояния
							bool HasFreezeTile = false;
							CCollision *pCol = m_pPlannerSimulator->Collision();
							if(pCol)
							{
								const float Hs = CCharacterCore::PhysicalSize() / 2.0f;
								for(const auto &S : Entry.m_vStates)
								{
									vec2 CP[5] = {
										S.m_Pos,
										vec2(S.m_Pos.x - Hs, S.m_Pos.y),
										vec2(S.m_Pos.x + Hs, S.m_Pos.y),
										vec2(S.m_Pos.x, S.m_Pos.y - Hs),
										vec2(S.m_Pos.x, S.m_Pos.y + Hs)
									};
									for(const auto &P : CP)
									{
										int Idx = pCol->GetPureMapIndex(P);
										if(Idx < 0) continue;
										int T = pCol->GetTileIndex(Idx);
										int F = pCol->GetFrontTileIndex(Idx);
										if(T == TILE_FREEZE || F == TILE_FREEZE ||
										   T == TILE_DFREEZE || F == TILE_DFREEZE ||
										   T == TILE_LFREEZE || F == TILE_LFREEZE)
										{
											HasFreezeTile = true;
											break;
										}
									}
									if(HasFreezeTile) break;
								}
							}

							bool NearFreeze = false, NearDeath = false;
							const float Hazard = StateHazardPenalty(EndState, NearFreeze, NearDeath);
							if(Hazard >= 220.0f || NearFreeze || NearDeath || HasFreezeTile)
							{
								HazardCount++;
								Entry.m_IsSafe = false;
								if(HasFreezeTile)
									Entry.m_Score -= 1000.0f; // HARD reject для макросов на freeze tile
							}
							else
							{
								SafeCount++;
							}

							vScored.push_back(std::move(Entry));
						}

						if(!vScored.empty())
						{
							// Sort by score and take top-k
							const size_t KeepCount = (size_t)std::max(1, std::min(JobSearchConfig.m_TopK, (int)vScored.size()));
							std::partial_sort(vScored.begin(), vScored.begin() + KeepCount, vScored.end(),
								[](const CScored &A, const CScored &B) { return A.m_Score > B.m_Score; });

							// Beam search: deeper evaluation
							float BestScore = -1e30f;
							size_t BestIdx = 0;

							for(size_t i = 0; i < KeepCount; i++)
							{
								float TotalScore = vScored[i].m_Score;

								if(JobSearchConfig.m_BeamDepth > 0 && vScored[i].m_EndState.m_Alive &&
									!vScored[i].m_EndState.m_DeepFrozen && !vScored[i].m_EndState.m_LiveFrozen &&
									!vScored[i].m_EndState.m_IsInFreeze && m_pAgent)
								{
									// Multi-step rollout: 2 шага вперёд
									std::vector<tas::CMacroAction> vRollout;
									m_pAgent->BuildMacroActions(vScored[i].m_EndState, JobGoal, vRollout, JobSearchConfig.m_MacroCount);
									float RolloutBest = -1e30f;

									for(const auto &RM : vRollout)
									{
										std::vector<tas::CAction> vRA;
										ExpandMacroActions(RM, vRA);
										tas::CState RS = vScored[i].m_EndState;
										std::vector<tas::CState> vRS;
										bool RV = true;

										for(const auto &RA : vRA)
										{
											RS = m_pPlannerSimulator->Simulate(RS, RA);
											if(!RS.m_Alive) { RV = false; break; }
											if(RS.m_DeepFrozen || RS.m_LiveFrozen || (RS.m_IsInFreeze && RS.m_FreezeTime > 0))
											{
												RV = false; break;
											}

											// Freeze proximity check
											CCollision *pCol = m_pPlannerSimulator->Collision();
											if(pCol)
											{
												const float Hs = CCharacterCore::PhysicalSize() / 2.0f;
												vec2 CP[5] = {
													RS.m_Pos,
													vec2(RS.m_Pos.x - Hs, RS.m_Pos.y),
													vec2(RS.m_Pos.x + Hs, RS.m_Pos.y),
													vec2(RS.m_Pos.x, RS.m_Pos.y - Hs),
													vec2(RS.m_Pos.x, RS.m_Pos.y + Hs)
												};
												for(const auto &P : CP)
												{
													int Idx = pCol->GetPureMapIndex(P);
													if(Idx < 0) continue;
													int T = pCol->GetTileIndex(Idx);
													int F = pCol->GetFrontTileIndex(Idx);
													if(T == TILE_FREEZE || F == TILE_FREEZE ||
													   T == TILE_DFREEZE || F == TILE_DFREEZE ||
													   T == TILE_LFREEZE || F == TILE_LFREEZE)
													{
														RV = false;
														break;
													}
												}
											}
											if(!RV) break;

											vRS.push_back(RS);
										}
										if(!RV || vRS.empty()) continue;

										float RS2 = ScoreMacro(vScored[i].m_EndState, RS, JobGoal, JobWaypoint1, JobWaypoint2, JobPathDir, vRS, m_Config.m_Scoring, m_Config.m_Trainer);
										if(RS.m_Alive)
										{
											// Ещё один шаг lookahead
											std::vector<tas::CMacroAction> vRollout2;
											m_pAgent->BuildMacroActions(RS, JobGoal, vRollout2, JobSearchConfig.m_MacroCount);
											if(!vRollout2.empty())
											{
												const auto &RM2 = vRollout2[0]; // берём лучший
												std::vector<tas::CAction> vRA2;
												ExpandMacroActions(RM2, vRA2);
												tas::CState RS2S = RS;
												bool RV2 = true;
												for(const auto &RA2 : vRA2)
												{
													RS2S = m_pPlannerSimulator->Simulate(RS2S, RA2);
													if(!RS2S.m_Alive) { RV2 = false; break; }
													if(RS2S.m_DeepFrozen || RS2S.m_LiveFrozen || (RS2S.m_IsInFreeze && RS2S.m_FreezeTime > 0))
													{
														RV2 = false; break;
													}
												}
												if(RV2)
												{
													float LookAhead2 = distance(RS2S.m_Pos, JobGoal) < distance(RS.m_Pos, JobGoal) ? 10.0f : -5.0f;
													RS2 += LookAhead2;
												}
											}
										}
										RolloutBest = std::max(RolloutBest, RS2);
									}
									if(RolloutBest > -1e29f)
										TotalScore += JobSearchConfig.m_BeamDiscount * RolloutBest;
								}

								if(TotalScore > BestScore)
								{
									BestScore = TotalScore;
									BestIdx = i;
								}
							}

							Result.m_Success = true;
							Result.m_Score = BestScore;
							Result.m_SafeCandidates = SafeCount;
							Result.m_HazardousCandidates = HazardCount;
							Result.m_vActions = std::move(vScored[BestIdx].m_vActions);
							Result.m_vStates = std::move(vScored[BestIdx].m_vStates);

							if(!vScored[BestIdx].m_EndState.m_Alive)
								str_copy(Result.m_aReason, "selected_macro_dies", sizeof(Result.m_aReason));
							else if(vScored[BestIdx].m_EndState.m_DeepFrozen || vScored[BestIdx].m_EndState.m_LiveFrozen)
								str_copy(Result.m_aReason, "selected_macro_freezes", sizeof(Result.m_aReason));
							else if(SafeCount == 0 && HazardCount > 0)
								str_copy(Result.m_aReason, "all_candidates_hazardous", sizeof(Result.m_aReason));
						}
						else
						{
							str_copy(Result.m_aReason, "no_simulated", sizeof(Result.m_aReason));
						}
					}
					else
					{
						str_copy(Result.m_aReason, "no_candidates", sizeof(Result.m_aReason));
					}
				}
				else
				{
					str_copy(Result.m_aReason, "planner_or_agent_not_ready", sizeof(Result.m_aReason));
				}

				Result.m_PlanningMs = (int)std::chrono::duration_cast<std::chrono::milliseconds>(
					std::chrono::steady_clock::now() - PlanStart).count();
			}
		}
		catch(const std::exception &e)
		{
			Result.m_Success = false;
			str_copy(Result.m_aReason, "planning_exception", sizeof(Result.m_aReason));
			Result.m_PlanningMs = (int)std::chrono::duration_cast<std::chrono::milliseconds>(
				std::chrono::steady_clock::now() - std::chrono::steady_clock::now()).count();
		}
		catch(...)
		{
			Result.m_Success = false;
			str_copy(Result.m_aReason, "planning_unknown_exception", sizeof(Result.m_aReason));
		}

		// Store result
		{
			std::lock_guard<std::mutex> Lock(m_PlannerMutex);
			if(m_PlannerStopRequested)
				break;

			m_PlannerResult = std::move(Result);
			m_PlannerResultGeneration = JobGeneration;
			m_PlannerResultRequestId = JobRequestId;
			m_PlannerHasResult = true;
			m_PlannerBusy = false;
		}
	}
}

// ============================================================================
// QueuePlannerJob
// ============================================================================

void CTasNet::QueuePlannerJob(const tas::CState &Start, const vec2 &Goal, const vec2 &Waypoint1, const vec2 &Waypoint2, const vec2 &PathDir)
{
	if(!m_HasTarget || !Start.m_Alive)
		return;

	const tas::CPlannerConfig Search = BuildPlannerSearchConfig();

	std::lock_guard<std::mutex> Lock(m_PlannerMutex);

	if(m_PlannerStopRequested || m_PlannerHasJob || m_PlannerBusy ||
		(int)m_vMacroBuffer.size() >= m_Config.m_Planner.m_BufferMaxSize)
	{
		return;
	}

	m_PlannerJobStartState = Start;
	m_PlannerJobGoal = Goal;
	m_PlannerJobWaypoint1 = Waypoint1;
	m_PlannerJobWaypoint2 = Waypoint2;
	m_PlannerJobPathDir = PathDir;
	m_PlannerJobTuning = GameClient() ? GameClient()->m_aTuning[g_Config.m_ClDummy] : CTuningParams();
	m_PlannerJobSearchConfig = Search;
	m_PlannerJobGeneration = m_PlannerGeneration;
	m_PlannerJobRequestId = m_PlannerNextRequestId++;
	m_PlannerHasJob = true;

	m_PlannerCv.notify_one();
}

// ============================================================================
// PumpPlannerResult
// ============================================================================

void CTasNet::PumpPlannerResult()
{
	tas::CSearchResult Result;
	uint64_t ResGen = 0;

	{
		std::lock_guard<std::mutex> Lock(m_PlannerMutex);
		if(!m_PlannerHasResult)
			return;

		Result = std::move(m_PlannerResult);
		ResGen = m_PlannerResultGeneration;
		m_PlannerResult = tas::CSearchResult();
		m_PlannerResultGeneration = 0;
		m_PlannerResultRequestId = 0;
		m_PlannerHasResult = false;
	}

	if(ResGen != m_PlannerGeneration)
		return;

	m_LastPlanningMs = Result.m_PlanningMs;

	if(Result.m_aReason[0] != '\0')
	{
		tas::CState DummyState;
		LogPlannerIssue(Result.m_aReason, DummyState, ResolveGoal(), nullptr, Result.m_Score);
	}

	if(!Result.m_Success || Result.m_vActions.empty() || Result.m_vStates.empty())
		return;

	if((int)m_vMacroBuffer.size() < m_Config.m_Planner.m_BufferMaxSize)
	{
		m_vMacroBuffer.push_back(std::move(Result));
	}
}

// ============================================================================
// PrefetchNextMacro
// ============================================================================

void CTasNet::PrefetchNextMacro()
{
	if(!m_HasTarget || m_State != TAS_STATE_EXECUTING)
		return;

	if((int)m_vMacroBuffer.size() >= m_Config.m_Planner.m_BufferMaxSize)
		return;

	tas::CState PredictedEnd;
	if(!m_vMacroBuffer.empty() && !m_vMacroBuffer.back().m_vStates.empty())
	{
		PredictedEnd = m_vMacroBuffer.back().m_vStates.back();
	}
	else if(!m_vPredictedStates.empty())
	{
		PredictedEnd = m_vPredictedStates.back();
	}
	else
	{
		PredictedEnd = GetCurrentState();
	}

	if(!PredictedEnd.m_Alive)
		return;

	if(HasReachedTarget(PredictedEnd))
		return;

	vec2 PolicyGoal, Waypoint1, Waypoint2, PathDir;
	ResolvePolicyContext(PredictedEnd, PolicyGoal, Waypoint1, Waypoint2, PathDir, nullptr);
	QueuePlannerJob(PredictedEnd, PolicyGoal, Waypoint1, Waypoint2, PathDir);
}

// ============================================================================
// PlannerStartStateCompatible
// ============================================================================

bool CTasNet::PlannerStartStateCompatible(const tas::CState &Current, const tas::CState &Planned) const
{
	if(!Current.m_Alive || !Planned.m_Alive)
		return false;

	const float PosTolerance = 48.0f + std::min(96.0f, (float)m_StarvedTicks * 12.0f);
	const float VelTolerance = 8.0f + std::min(16.0f, (float)m_StarvedTicks * 1.5f);

	if(distance(Current.m_Pos, Planned.m_Pos) > PosTolerance)
		return false;
	if(distance(Current.m_Vel, Planned.m_Vel) > VelTolerance)
		return false;

	if(Current.m_Grounded != Planned.m_Grounded &&
		distance(Current.m_Pos, Planned.m_Pos) > std::min(48.0f, PosTolerance * 0.5f))
		return false;

	if(Current.m_HookState != Planned.m_HookState &&
		(Current.m_HookState == HOOK_GRABBED || Planned.m_HookState == HOOK_GRABBED))
		return false;

	return true;
}

// ============================================================================
// AdoptBufferedMacro
// ============================================================================

bool CTasNet::AdoptBufferedMacro(const tas::CState &Current)
{
	if(m_vMacroBuffer.empty())
		return false;

	const tas::CSearchResult &Next = m_vMacroBuffer.front();

	// Reconstruct the planned start state from the result's first predicted state
	tas::CState PlannedStart = Next.m_vStates.empty() ? Current : Next.m_vStates.front();
	// Step back: we need the actual start, but CSearchResult doesn't store it.
	// Use the current state's position as fallback for the compatibility check.
	// Since we can't reconstruct the exact planned start, use a relaxed check.
	// Try to match using the first predicted state.

	if(!PlannerStartStateCompatible(Current, PlannedStart))
	{
		LogPlannerIssue("macro_rejected_desync", Current, ResolveGoal());
		m_vMacroBuffer.clear();
		return false;
	}

	m_vActions = std::move(const_cast<std::vector<tas::CAction> &>(Next.m_vActions));
	m_vPredictedStates = std::move(const_cast<std::vector<tas::CState> &>(Next.m_vStates));
	m_ExecuteTick = 0;
	m_vMacroBuffer.pop_front();
	return true;
}

// ============================================================================
// ResetRuntime
// ============================================================================

void CTasNet::ResetRuntime()
{
	m_State = TAS_STATE_IDLE;
	m_Enabled = false;
	m_ExecuteTick = 0;
	m_FireCounter = 0;
	m_LastIssuedAction = tas::CAction();
	m_HasLastIssuedAction = false;
	m_StarvedTicks = 0;
	m_LastPlanningMs = 0;
	m_LastPlannerLogTick = -100000;
	m_aLastPlannerIssue[0] = '\0';
	m_vActions.clear();
	m_vPredictedStates.clear();
	m_vDebugPath.clear();
	m_LastPathBuildTick = -1;
	m_LastPathStart = vec2(0.0f, 0.0f);
	m_LastPathGoal = vec2(0.0f, 0.0f);
	m_vMacroBuffer.clear();

	ResetPlannerState();
}

// ============================================================================
// InitRuntime
// ============================================================================

void CTasNet::InitRuntime()
{
	ShutdownRuntime();

	CCollision *pCollision = Collision();
	if(!pCollision)
	{
		Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "no collision available for TAS init");
		ResetRuntime();
		return;
	}

	try
	{
		if(!m_pSimulator)
		{
			m_pSimulator = std::make_unique<tas::CSimulator>();
			m_pSimulator->Init(pCollision, GameClient() ? GameClient()->m_aTuning[g_Config.m_ClDummy] : CTuningParams());
		}

		if(!m_pPlannerSimulator)
		{
			m_pPlannerSimulator = std::make_unique<tas::CSimulator>();
			m_pPlannerSimulator->Init(pCollision, GameClient() ? GameClient()->m_aTuning[g_Config.m_ClDummy] : CTuningParams());
		}

		if(!m_pPathfinder)
		{
			m_pPathfinder = std::make_unique<tas::CPathfinder>();
			m_pPathfinder->Init(m_pSimulator.get(), pCollision);
		}

		if(!m_pAgent)
		{
			m_pAgent = std::make_unique<tas::CAgent>();
			m_pAgent->Init(pCollision, m_Config.m_Agent);
		}

		if(!m_pTrainer)
		{
			m_pTrainer = std::make_unique<tas::CTrainer>();
			tas::CTrainerConfig TrainerCfg;
			TrainerCfg.m_SubDiv = m_Config.m_Trainer.m_SubDiv;
			TrainerCfg.m_GoalRadius = m_Config.m_Trainer.m_GoalRadius;
			TrainerCfg.m_MaxDecisionSteps = m_Config.m_Trainer.m_MaxDecisionSteps;
			TrainerCfg.m_TrainUpdatesPerStep = m_Config.m_Trainer.m_TrainUpdatesPerStep;
			TrainerCfg.m_TrainEverySteps = m_Config.m_Trainer.m_TrainEverySteps;
			TrainerCfg.m_HindsightGoals = m_Config.m_Trainer.m_HindsightGoals;
			TrainerCfg.m_MinGoalDistance = m_Config.m_Trainer.m_MinGoalDistance;
			TrainerCfg.m_MaxGoalDistance = m_Config.m_Trainer.m_MaxGoalDistance;
			TrainerCfg.m_FieldProgressReward = m_Config.m_Trainer.m_FieldProgressReward;
			TrainerCfg.m_DistProgressReward = m_Config.m_Trainer.m_DistProgressReward;
			TrainerCfg.m_PathProgressReward = m_Config.m_Trainer.m_PathProgressReward;
			TrainerCfg.m_GoalReward = m_Config.m_Trainer.m_GoalReward;
			TrainerCfg.m_DeathPenalty = m_Config.m_Trainer.m_DeathPenalty;
			TrainerCfg.m_FreezePenalty = m_Config.m_Trainer.m_FreezePenalty;
			TrainerCfg.m_TimePenalty = m_Config.m_Trainer.m_TimePenalty;
			TrainerCfg.m_StallPenalty = m_Config.m_Trainer.m_StallPenalty;
			TrainerCfg.m_MaxStallSteps = m_Config.m_Trainer.m_MaxStallSteps;
			TrainerCfg.m_NoProgressPenalty = m_Config.m_Trainer.m_NoProgressPenalty;
			TrainerCfg.m_IdlePenalty = m_Config.m_Trainer.m_IdlePenalty;
			TrainerCfg.m_TeacherEpisodeProbability = m_Config.m_Trainer.m_TeacherEpisodeProbability;
			TrainerCfg.m_TeacherTrainUpdatesPerStep = m_Config.m_Trainer.m_TeacherTrainUpdatesPerStep;
			TrainerCfg.m_TeacherMatchMaxError = m_Config.m_Trainer.m_TeacherMatchMaxError;
			TrainerCfg.m_CurriculumEnabled = m_Config.m_Trainer.m_CurriculumEnabled;
			TrainerCfg.m_CurriculumStartMaxGoalDistance = m_Config.m_Trainer.m_CurriculumStartMaxGoalDistance;
			TrainerCfg.m_CurriculumStepGoalDistance = m_Config.m_Trainer.m_CurriculumStepGoalDistance;
			TrainerCfg.m_CurriculumAdvanceEpisodes = m_Config.m_Trainer.m_CurriculumAdvanceEpisodes;
			TrainerCfg.m_CurriculumAdvanceSuccessRate = m_Config.m_Trainer.m_CurriculumAdvanceSuccessRate;
			TrainerCfg.m_EvalEnabled = m_Config.m_Trainer.m_EvalEnabled;
			TrainerCfg.m_EvalTaskCount = m_Config.m_Trainer.m_EvalTaskCount;
			TrainerCfg.m_EvalIntervalEpisodes = m_Config.m_Trainer.m_EvalIntervalEpisodes;
			TrainerCfg.m_EvalPatience = m_Config.m_Trainer.m_EvalPatience;

			m_pTrainer->Init(m_pSimulator.get(), pCollision, m_pAgent.get(), TrainerCfg);

			// Set up teacher pathfinder
			if(m_pPathfinder)
			{
				m_pTrainer->SetTeacher(m_pPathfinder.get());
			}
		}

		if(!m_pDebugRender)
		{
			m_pDebugRender = std::make_unique<tas::CDebugRender>();
			m_pDebugRender->Init(this, GameClient(), Graphics(), TextRender());
			m_pDebugRender->SetDebugLevel(m_Debug);
		}
	}
	catch(const std::exception &e)
	{
		char aBuf[256];
		str_format(aBuf, sizeof(aBuf), "TAS init failed: %s", e.what());
		Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", aBuf);
		ResetRuntime();
		return;
	}

	InitPlannerThread();
	ResetRuntime();

	Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "TAS initialized");
}

// ============================================================================
// ShutdownRuntime
// ============================================================================

void CTasNet::ShutdownRuntime()
{
	ShutdownPlannerThread();

	m_pDebugRender.reset();
	m_pTrainer.reset();
	m_pAgent.reset();
	m_pPathfinder.reset();
	m_pPlannerSimulator.reset();
	m_pSimulator.reset();

	ResetRuntime();
}
