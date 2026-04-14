#include "planner.h"

#include <game/collision.h>
#include <game/mapitems.h>
#include <algorithm>
#include <cmath>
#include <chrono>

namespace tas
{

CPlanner::CPlanner() : m_pSimulator(nullptr) {}
CPlanner::~CPlanner() = default;

void CPlanner::Init(CSimulator *pSimulator)
{
	m_pSimulator = pSimulator;
}

bool CPlanner::MapIndexDeath(int Index) const
{
	if(!m_pSimulator || !m_pSimulator->Collision() || Index < 0)
		return false;
	int Tile = m_pSimulator->Collision()->GetTileIndex(Index);
	int Front = m_pSimulator->Collision()->GetFrontTileIndex(Index);
	return Tile == TILE_DEATH || Front == TILE_DEATH;
}

bool CPlanner::MapIndexFreeze(int Index) const
{
	if(!m_pSimulator || !m_pSimulator->Collision() || Index < 0)
		return false;
	int Tile = m_pSimulator->Collision()->GetTileIndex(Index);
	int Front = m_pSimulator->Collision()->GetFrontTileIndex(Index);
	return Tile == TILE_FREEZE || Front == TILE_FREEZE ||
	       Tile == TILE_DFREEZE || Front == TILE_DFREEZE ||
	       Tile == TILE_LFREEZE || Front == TILE_LFREEZE;
}

float CPlanner::HazardPenalty(const CState &State, bool &OutNearFreeze, bool &OutNearDeath) const
{
	OutNearFreeze = false;
	OutNearDeath = false;

	if(!m_pSimulator || !m_pSimulator->Collision())
		return 0.0f;

	if(!State.m_Alive)
	{
		OutNearDeath = true;
		return m_Hazard.m_DeadPenalty;
	}

	float Penalty = 0.0f;
	if(State.m_DeepFrozen || State.m_LiveFrozen || (State.m_IsInFreeze && State.m_FreezeTime > 0))
	{
		OutNearFreeze = true;
		Penalty += m_Hazard.m_FrozenStatePenalty;
	}

	// Check 5 points
	const float Hs = CCharacterCore::PhysicalSize() / 2.0f;
	vec2 Points[5] = {
		State.m_Pos,
		vec2(State.m_Pos.x - Hs, State.m_Pos.y),
		vec2(State.m_Pos.x + Hs, State.m_Pos.y),
		vec2(State.m_Pos.x, State.m_Pos.y - Hs),
		vec2(State.m_Pos.x, State.m_Pos.y + Hs)
	};

	for(auto &P : Points)
	{
		int Idx = m_pSimulator->Collision()->GetPureMapIndex(P);
		if(Idx < 0) continue;
		int Tile = m_pSimulator->Collision()->GetTileIndex(Idx);
		int Front = m_pSimulator->Collision()->GetFrontTileIndex(Idx);

		if(Tile == TILE_DEATH || Front == TILE_DEATH)
		{
			OutNearDeath = true;
			Penalty += m_Hazard.m_DeathDirectPenalty;
		}

		// Freeze tiles = HARD penalty
		if(Tile == TILE_FREEZE || Front == TILE_FREEZE ||
		   Tile == TILE_DFREEZE || Front == TILE_DFREEZE ||
		   Tile == TILE_LFREEZE || Front == TILE_LFREEZE)
		{
			OutNearFreeze = true;
			Penalty += 500.0f; // Очень большой штраф
		}
	}

	return Penalty;
}

float CPlanner::ScoreMacro(const CState &Start, const CState &End, const vec2 &Goal,
	const vec2 &Waypoint1, const vec2 &Waypoint2, const vec2 &PathDir,
	const std::vector<CState> &vStates, int DepthRemaining) const
{
	float Score = 0.0f;
	
	const float StartGoalDist = distance(Start.m_Pos, Goal);
	const float EndGoalDist = distance(End.m_Pos, Goal);
	
	// Progress towards goal
	Score += (StartGoalDist - EndGoalDist) * m_Scoring.m_GoalProgressWeight;
	Score += (distance(Start.m_Pos, Waypoint1) - distance(End.m_Pos, Waypoint1)) * m_Scoring.m_Waypoint1Weight;
	Score += (distance(Start.m_Pos, Waypoint2) - distance(End.m_Pos, Waypoint2)) * m_Scoring.m_Waypoint2Weight;
	
	// Path alignment
	const vec2 Displacement = End.m_Pos - Start.m_Pos;
	const float PathLen = length(PathDir);
	if(PathLen > 0.0001f)
	{
		const vec2 Dir = PathDir / PathLen;
		Score += dot(Displacement, Dir) * m_Scoring.m_PathAlignmentWeight;
		const float Sideways = std::abs(Displacement.x * Dir.y - Displacement.y * Dir.x);
		Score -= Sideways * m_Scoring.m_SidewaysPenalty;
	}
	
	// Simulate and check hazards
	float BestGoalDist = StartGoalDist;
	float Travel = 0.0f;
	int StallTicks = 0;
	float HazardPenaltyTotal = 0.0f;
	vec2 PrevPos = Start.m_Pos;
	
	for(const CState &S : vStates)
	{
		BestGoalDist = std::min(BestGoalDist, distance(S.m_Pos, Goal));
		const float StepTravel = distance(PrevPos, S.m_Pos);
		Travel += StepTravel;
		if(StepTravel < 1.5f) StallTicks++;
		PrevPos = S.m_Pos;
		
		if(!S.m_Alive)
		{
			Score -= m_Scoring.m_DeathPenalty;
			break;
		}
		
		bool NearFreeze = false, NearDeath = false;
		HazardPenaltyTotal += HazardPenalty(S, NearFreeze, NearDeath);
	}
	
	Score += (StartGoalDist - BestGoalDist) * m_Scoring.m_BestGoalDistBonus;
	Score -= (float)StallTicks * m_Scoring.m_StallPenaltyPerTick;
	Score -= HazardPenaltyTotal;
	if(Travel < m_Scoring.m_MinTravelDistance) Score -= m_Scoring.m_MinTravelPenalty;
	
	// Speed bonus
	if(StartGoalDist > m_Scoring.m_SpeedBonusMinDist)
	{
		const float SpeedDelta = std::clamp(length(End.m_Vel) - length(Start.m_Vel),
			-m_Scoring.m_SpeedDeltaClamp, m_Scoring.m_SpeedDeltaClamp);
		Score += SpeedDelta * m_Scoring.m_SpeedDeltaBonus;
	}
	
	// Regress penalty
	if(EndGoalDist > StartGoalDist + m_Scoring.m_RegressThreshold)
		Score -= (EndGoalDist - StartGoalDist) * m_Scoring.m_RegressPenalty;
	
	// Grounded/hook bonuses
	float GoalRadius = std::max(m_Scoring.m_GroundedGoalRadius, m_Scoring.m_GroundedGoalRadius);
	if(End.m_Grounded && EndGoalDist <= GoalRadius)
		Score += m_Scoring.m_GroundedGoalBonus;
	else if(EndGoalDist <= m_Scoring.m_NearGoalRadius)
		Score += m_Scoring.m_NearGoalBonus;
	
	if(End.m_HookState == HOOK_FLYING || End.m_HookState == HOOK_GRABBED)
		Score += m_Scoring.m_HookBonus;
	
	return Score;
}

std::vector<CPlanner::CBeamCandidate> CPlanner::GenerateCandidates(CSimulator &Sim, const CState &Start,
	const vec2 &Goal, const vec2 &Waypoint1, const vec2 &Waypoint2, const vec2 &PathDir,
	const CPlannerConfig &Search) const
{
	std::vector<CBeamCandidate> Candidates;

	// Длина макроса — ограничиваем для реалистичности
	const int MacroLen = std::min(Search.m_MacroCount, 8);

	// Generate diverse action combinations
	struct CBaseAction { int Dir; bool Jump; bool Hook; };

	// Базовые действия для коротких макросов
	std::vector<CBaseAction> BaseActions = {
		// Движение
		{0, false, false}, // idle
		{1, false, false}, // right
		{-1, false, false}, // left

		// Прыжки
		{0, true, false}, // jump in place
		{1, true, false}, // jump right
		{-1, true, false}, // jump left

		// Hook
		{0, false, true}, // hook up
		{1, false, true}, // hook right
		{-1, false, true}, // hook left

		// Прыжок + hook
		{1, true, true}, // jump + hook right
		{-1, true, true}, // jump + hook left
	};

	for(const auto &BA : BaseActions)
	{
		CAction Action;
		Action.m_Direction = BA.Dir;
		Action.m_Jump = BA.Jump;
		Action.m_Hook = BA.Hook;

		// Hook direction зависит от направления
		if(BA.Hook)
		{
			if(BA.Dir > 0)
				Action.m_TargetAngle = -0.7854f; // hook вправо-вверх (45 градусов)
			else if(BA.Dir < 0)
				Action.m_TargetAngle = -2.3562f; // hook влево-вверх (135 градусов)
			else
				Action.m_TargetAngle = -1.5708f; // hook вверх
		}

		CState CurState = Start;
		std::vector<CState> vStates;
		bool Valid = true;

		for(int Tick = 0; Tick < MacroLen; Tick++)
		{
			CState Next = Sim.Simulate(CurState, Action);
			if(!Next.m_Alive)
			{
				Valid = false;
				break;
			}
			vStates.push_back(Next);
			CurState = Next;
		}

		if(Valid && !vStates.empty())
		{
			// HARD REJECT: конечное состояние мертво или заморожено
			if(!CurState.m_Alive)
				Valid = false;
			else if(CurState.m_DeepFrozen || CurState.m_LiveFrozen ||
			        (CurState.m_IsInFreeze && CurState.m_FreezeTime > 0))
				Valid = false;

			// Проверяем все промежуточные состояния
			if(Valid)
			{
				for(const auto &S : vStates)
				{
					if(!S.m_Alive) { Valid = false; break; }
					// Если состояние во фризе — отвергаем
					if(S.m_DeepFrozen || S.m_LiveFrozen ||
					   (S.m_IsInFreeze && S.m_FreezeTime > 0))
					{
						Valid = false;
						break;
					}
				}
			}
		}

		if(Valid && !vStates.empty())
		{
			CBeamCandidate Cand;
			Cand.m_EndState = CurState;
			Cand.m_vStates = vStates;
			for(size_t i = 0; i < vStates.size(); i++)
				Cand.m_vActions.push_back(Action);
			Cand.m_Score = ScoreMacro(Start, CurState, Goal, Waypoint1, Waypoint2, PathDir, vStates, 0);
			Candidates.push_back(std::move(Cand));
		}
	}

	// Sort by score descending
	std::sort(Candidates.begin(), Candidates.end(),
		[](const CBeamCandidate &A, const CBeamCandidate &B) { return A.m_Score > B.m_Score; });
	
	// Keep top-K
	if((int)Candidates.size() > Search.m_TopK)
		Candidates.resize(Search.m_TopK);
	
	return Candidates;
}

float CPlanner::EvaluateBeam(CSimulator &Sim, const CState &Start, const vec2 &Goal,
	const vec2 &Waypoint1, const vec2 &Waypoint2, const vec2 &PathDir,
	const CPlannerConfig &Search, int DepthRemaining) const
{
	if(DepthRemaining <= 0)
	{
		CState Dummy = Start;
		std::vector<CState> vStates = {Start};
		return ScoreMacro(Start, Dummy, Goal, Waypoint1, Waypoint2, PathDir, vStates, 0);
	}
	
	auto Candidates = GenerateCandidates(Sim, Start, Goal, Waypoint1, Waypoint2, PathDir, Search);
	if(Candidates.empty())
		return -10000.0f;
	
	float BestScore = -1e9f;
	for(int i = 0; i < std::min((int)Candidates.size(), Search.m_BeamWidth); i++)
	{
		float FutureScore = EvaluateBeam(Sim, Candidates[i].m_EndState, Goal,
			Waypoint1, Waypoint2, PathDir, Search, DepthRemaining - 1);
		float Total = Candidates[i].m_Score + Search.m_BeamDiscount * FutureScore;
		BestScore = std::max(BestScore, Total);
	}
	
	return BestScore;
}

bool CPlanner::BuildMacro(
	CSimulator &Simulator,
	const CState &Start,
	const vec2 &Goal,
	const vec2 &Waypoint1,
	const vec2 &Waypoint2,
	const vec2 &PathDir,
	const CPlannerConfig &Search,
	std::vector<CAction> &vOutActions,
	std::vector<CState> &vOutStates,
	CSearchResult *pOutDiagnostics)
{
	auto Candidates = GenerateCandidates(Simulator, Start, Goal, Waypoint1, Waypoint2, PathDir, Search);
	
	if(Candidates.empty())
	{
		if(pOutDiagnostics)
			str_copy(pOutDiagnostics->m_aReason, "no_valid_candidates", sizeof(pOutDiagnostics->m_aReason));
		return false;
	}
	
	// Select best candidate
	const auto &Best = Candidates[0];
	vOutActions = Best.m_vActions;
	vOutStates = Best.m_vStates;
	
	if(pOutDiagnostics)
	{
		pOutDiagnostics->m_Success = true;
		pOutDiagnostics->m_Score = Best.m_Score;
		pOutDiagnostics->m_SafeCandidates = 0;
		pOutDiagnostics->m_HazardousCandidates = 0;
	}
	
	return true;
}

} // namespace tas
