#include "trainer.h"

#include "agent.h"
#include "pathfinder.h"
#include "simulator.h"

#include <game/collision.h>
#include <game/gamecore.h>
#include <game/mapitems.h>

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <numeric>
#include <queue>
#include <random>
#include <utility>

namespace tas
{

// ============================================================================
// Construction / Initialization
// ============================================================================

CTrainer::CTrainer() :
	m_pSimulator(nullptr),
	m_pCollision(nullptr),
	m_pAgent(nullptr),
	m_pTeacher(nullptr),
	m_Width(0),
	m_Height(0),
	m_SubWidth(0),
	m_SubHeight(0),
	m_Initialized(false),
	m_Rng(7331),
	m_CurriculumStage(0),
	m_CurriculumWindowEpisodes(0),
	m_CurriculumWindowSuccesses(0),
	m_EpisodesSinceEval(0),
	m_EvalsWithoutImprovement(0),
	m_BestEvalSuccessRate(0.0f),
	m_LastEvalSuccessRate(0.0f),
	m_TrainStepCounter(0),
	m_MapCacheBuilt(false),
	m_EvalTasksBuilt(false)
{
}

void CTrainer::Init(CSimulator *pSimulator, CCollision *pCollision, CAgent *pAgent, const CTrainerConfig &Config)
{
	m_pSimulator = pSimulator;
	m_pCollision = pCollision;
	m_pAgent = pAgent;
	m_pTeacher = nullptr;
	m_Config = Config;

	if(!m_pSimulator || !m_pCollision || !m_pAgent)
	{
		m_Initialized = false;
		return;
	}

	if(!m_pSimulator->IsInitialized() || !m_pAgent->IsInitialized())
	{
		m_Initialized = false;
		return;
	}

	m_Width = m_pCollision->GetWidth();
	m_Height = m_pCollision->GetHeight();

	if(m_Width <= 0 || m_Height <= 0)
	{
		m_Initialized = false;
		return;
	}

	m_SubWidth = m_Width * m_Config.m_SubDiv;
	m_SubHeight = m_Height * m_Config.m_SubDiv;

	m_Rng.seed(7331);
	m_CurriculumStage = 0;
	m_CurriculumWindowEpisodes = 0;
	m_CurriculumWindowSuccesses = 0;
	m_EpisodesSinceEval = 0;
	m_EvalsWithoutImprovement = 0;
	m_BestEvalSuccessRate = 0.0f;
	m_LastEvalSuccessRate = 0.0f;
	m_TrainStepCounter = 0;
	m_MapCacheBuilt = false;
	m_EvalTasksBuilt = false;

	m_vSubPassable.clear();
	m_vSubGrounded.clear();
	m_vSubFinish.clear();
	m_vSubDistance.clear();
	m_vSpawnPoints.clear();
	m_vGoalPoints.clear();
	m_vLastDebugPath.clear();
	m_vEvalTasks.clear();

	m_Initialized = true;
}

void CTrainer::SetTeacher(CPathfinder *pTeacher)
{
	m_pTeacher = pTeacher;
}

bool CTrainer::IsInitialized() const
{
	return m_Initialized;
}

const std::vector<vec2> &CTrainer::LastDebugPath() const
{
	return m_vLastDebugPath;
}

const CTrainerConfig &CTrainer::Config() const
{
	return m_Config;
}

// ============================================================================
// Sub-cell helpers
// ============================================================================

bool CTrainer::SubCellInBounds(int X, int Y) const
{
	return X >= 0 && X < m_SubWidth && Y >= 0 && Y < m_SubHeight;
}

int CTrainer::SubCellIndex(int X, int Y) const
{
	return Y * m_SubWidth + X;
}

vec2 CTrainer::SubCellCenter(int X, int Y) const
{
	const float CellSize = 32.0f / (float)m_Config.m_SubDiv;
	return vec2(
		(float)X * CellSize + CellSize * 0.5f,
		(float)Y * CellSize + CellSize * 0.5f
	);
}

bool CTrainer::SubCellSafe(int X, int Y) const
{
	const int Idx = SubCellIndex(X, Y);
	if(Idx < 0 || Idx >= (int)m_vSubPassable.size())
		return false;
	return m_vSubPassable[Idx] != 0;
}

bool CTrainer::SubCellGrounded(int X, int Y) const
{
	const int Idx = SubCellIndex(X, Y);
	if(Idx < 0 || Idx >= (int)m_vSubGrounded.size())
		return false;
	return m_vSubGrounded[Idx] != 0;
}

bool CTrainer::SubCellFinish(int X, int Y) const
{
	const int Idx = SubCellIndex(X, Y);
	if(Idx < 0 || Idx >= (int)m_vSubFinish.size())
		return false;
	return m_vSubFinish[Idx] != 0;
}

// ============================================================================
// Collision helpers
// ============================================================================

void CTrainer::CollectTouchedIndices(const vec2 &Pos, int (&aIndices)[5]) const
{
	const float HalfSize = CCharacterCore::PhysicalSize() * 0.5f;

	for(int i = 0; i < 5; i++)
		aIndices[i] = -1;

	// Center
	aIndices[0] = m_pCollision->GetMapIndex(Pos);

	// Four corners of the bounding box
	aIndices[1] = m_pCollision->GetMapIndex(vec2(Pos.x - HalfSize, Pos.y - HalfSize));
	aIndices[2] = m_pCollision->GetMapIndex(vec2(Pos.x + HalfSize, Pos.y - HalfSize));
	aIndices[3] = m_pCollision->GetMapIndex(vec2(Pos.x - HalfSize, Pos.y + HalfSize));
	aIndices[4] = m_pCollision->GetMapIndex(vec2(Pos.x + HalfSize, Pos.y + HalfSize));
}

bool CTrainer::MapIndexDeath(int Index) const
{
	if(Index < 0)
		return false;
	const int Tile = m_pCollision->GetTileIndex(Index);
	const int Front = m_pCollision->GetFrontTileIndex(Index);
	return Tile == TILE_DEATH || Front == TILE_DEATH;
}

bool CTrainer::MapIndexFreeze(int Index) const
{
	if(Index < 0)
		return false;
	const int Tile = m_pCollision->GetTileIndex(Index);
	const int Front = m_pCollision->GetFrontTileIndex(Index);
	return Tile == TILE_FREEZE || Front == TILE_FREEZE ||
	       Tile == TILE_DFREEZE || Front == TILE_DFREEZE ||
	       Tile == TILE_LFREEZE;
}

bool CTrainer::MapIndexFinish(int Index) const
{
	if(Index < 0)
		return false;
	const int Tile = m_pCollision->GetTileIndex(Index);
	const int Front = m_pCollision->GetFrontTileIndex(Index);
	return Tile == TILE_FINISH || Front == TILE_FINISH;
}

bool CTrainer::IsPosInDeath(const vec2 &Pos) const
{
	int aIndices[5];
	CollectTouchedIndices(Pos, aIndices);
	for(int i = 0; i < 5; i++)
	{
		if(MapIndexDeath(aIndices[i]))
			return true;
	}
	return false;
}

bool CTrainer::IsPosInFreeze(const vec2 &Pos) const
{
	int aIndices[5];
	CollectTouchedIndices(Pos, aIndices);
	for(int i = 0; i < 5; i++)
	{
		if(MapIndexFreeze(aIndices[i]))
			return true;
	}
	return false;
}

bool CTrainer::IsPosInFinish(const vec2 &Pos) const
{
	int aIndices[5];
	CollectTouchedIndices(Pos, aIndices);
	for(int i = 0; i < 5; i++)
	{
		if(MapIndexFinish(aIndices[i]))
			return true;
	}
	return false;
}

bool CTrainer::IsPosSafe(const vec2 &Pos) const
{
	return !IsPosInDeath(Pos) && !IsPosInFreeze(Pos);
}

bool CTrainer::IsGroundedPos(const vec2 &Pos) const
{
	if(!m_pCollision)
		return false;
	const float CheckY = Pos.y + CCharacterCore::PhysicalSize() * 0.75f;
	return m_pCollision->CheckPoint(Pos.x - 14.0f, CheckY) ||
	       m_pCollision->CheckPoint(Pos.x + 14.0f, CheckY);
}

bool CTrainer::FrozenState(const CState &State) const
{
	return State.m_DeepFrozen || State.m_LiveFrozen || State.m_IsInFreeze;
}

// ============================================================================
// Map cache & distance field
// ============================================================================

void CTrainer::BuildMapCache()
{
	if(!m_pCollision || m_Width <= 0 || m_Height <= 0)
		return;

	const int SubDiv = m_Config.m_SubDiv;
	m_SubWidth = m_Width * SubDiv;
	m_SubHeight = m_Height * SubDiv;

	const int TotalCells = m_SubWidth * m_SubHeight;
	m_vSubPassable.assign(TotalCells, 0);
	m_vSubGrounded.assign(TotalCells, 0);
	m_vSubFinish.assign(TotalCells, 0);
	m_vSubDistance.assign(TotalCells, 1 << 29);

	m_vSpawnPoints.clear();
	m_vGoalPoints.clear();

	const float CellSize = 32.0f / (float)SubDiv;

	for(int SubY = 0; SubY < m_SubHeight; SubY++)
	{
		for(int SubX = 0; SubX < m_SubWidth; SubX++)
		{
			const vec2 Pos = SubCellCenter(SubX, SubY);
			const int MapIndex = m_pCollision->GetPureMapIndex(Pos);

			bool Passable = true;
			bool Finish = false;

			if(MapIndex >= 0)
			{
				const int Tile = m_pCollision->GetTileIndex(MapIndex);
				const int Front = m_pCollision->GetFrontTileIndex(MapIndex);

				// Death/Freeze = непроходимо
				if(Tile == TILE_DEATH || Front == TILE_DEATH ||
				   Tile == TILE_FREEZE || Front == TILE_FREEZE ||
				   Tile == TILE_DFREEZE || Front == TILE_DFREEZE)
				{
					Passable = false;
				}

				// Solid tiles (не air, не finish) = непроходимы
				if(Passable && Tile > 0 && Tile != TILE_FINISH)
					Passable = false;

				if(Tile == TILE_FINISH || Front == TILE_FINISH)
					Finish = true;
			}

			// Grounded check: check tiles below the character
			const float GroundCheckY = Pos.y + CCharacterCore::PhysicalSize() * 0.75f;
			const bool Grounded = m_pCollision->CheckPoint(Pos.x - 14.0f, GroundCheckY) ||
			                      m_pCollision->CheckPoint(Pos.x + 14.0f, GroundCheckY);

			const int Idx = SubCellIndex(SubX, SubY);
			m_vSubPassable[Idx] = Passable ? 1 : 0;
			m_vSubGrounded[Idx] = Grounded ? 1 : 0;
			m_vSubFinish[Idx] = Finish ? 1 : 0;

			if(Passable)
			{
				// Collect spawn points: grounded, safe cells
				if(Grounded)
					m_vSpawnPoints.push_back(Pos);

				// Collect goal points: finish cells
				if(Finish)
					m_vGoalPoints.push_back(Pos);
			}
		}
	}

	m_MapCacheBuilt = true;
}

void CTrainer::BuildEvalTasks()
{
	if(!m_MapCacheBuilt)
		return;

	if(m_vSpawnPoints.empty() || m_vGoalPoints.empty())
		return;

	m_vEvalTasks.clear();

	std::mt19937 LocalRng(m_Rng());
	const int TaskCount = m_Config.m_EvalTaskCount;

	for(int i = 0; i < TaskCount; i++)
	{
		CEvalTask Task;

		// Random spawn point
		if(!m_vSpawnPoints.empty())
		{
			std::uniform_int_distribution<int> Dist(0, (int)m_vSpawnPoints.size() - 1);
			Task.m_Start = MakeStartState(m_vSpawnPoints[Dist(LocalRng)]);
		}

		// Random goal point
		if(!m_vGoalPoints.empty())
		{
			std::uniform_int_distribution<int> Dist(0, (int)m_vGoalPoints.size() - 1);
			Task.m_Goal = m_vGoalPoints[Dist(LocalRng)];
		}

		m_vEvalTasks.push_back(Task);
	}

	m_EvalTasksBuilt = true;
}

bool CTrainer::EnsureMapCacheBuilt()
{
	if(m_MapCacheBuilt)
		return true;
	BuildMapCache();
	return m_MapCacheBuilt;
}

bool CTrainer::EnsureEvalTasksBuilt()
{
	if(m_EvalTasksBuilt)
		return true;
	if(!EnsureMapCacheBuilt())
		return false;
	BuildEvalTasks();
	return m_EvalTasksBuilt;
}

vec2 CTrainer::FindNearestSafeSubCell(const vec2 &Pos, int MaxRadiusTiles) const
{
	if(!m_MapCacheBuilt)
		return Pos;

	const int SubDiv = m_Config.m_SubDiv;
	const int StartX = (int)(Pos.x * SubDiv / 32.0f);
	const int StartY = (int)(Pos.y * SubDiv / 32.0f);

	// Spiral outward from the starting position
	for(int Radius = 0; Radius <= MaxRadiusTiles; Radius++)
	{
		for(int dy = -Radius; dy <= Radius; dy++)
		{
			for(int dx = -Radius; dx <= Radius; dx++)
			{
				// Only process the perimeter of the current radius
				if(Radius == 0)
				{
					if(SubCellInBounds(StartX, StartY) && SubCellSafe(StartX, StartY))
						return SubCellCenter(StartX, StartY);
					continue;
				}

				// Check if on perimeter
				if(std::abs(dx) != Radius && std::abs(dy) != Radius)
					continue;

				const int NX = StartX + dx;
				const int NY = StartY + dy;

				if(SubCellInBounds(NX, NY) && SubCellSafe(NX, NY))
					return SubCellCenter(NX, NY);
			}
		}
	}

	// If nothing found within radius, return original position
	return Pos;
}

void CTrainer::CollectGoalSubCells(const vec2 &Goal, std::vector<int> &vGoals) const
{
	vGoals.clear();

	if(!m_MapCacheBuilt)
		return;

	const int SubDiv = m_Config.m_SubDiv;
	const int GoalX = (int)(Goal.x * SubDiv / 32.0f);
	const int GoalY = (int)(Goal.y * SubDiv / 32.0f);

	// Radius in sub-cells that corresponds to GoalRadius in pixels
	const int RadiusCells = (int)std::ceil(m_Config.m_GoalRadius * SubDiv / 32.0f) + 1;

	for(int dy = -RadiusCells; dy <= RadiusCells; dy++)
	{
		for(int dx = -RadiusCells; dx <= RadiusCells; dx++)
		{
			const int NX = GoalX + dx;
			const int NY = GoalY + dy;

			if(!SubCellInBounds(NX, NY))
				continue;

			const vec2 CellPos = SubCellCenter(NX, NY);
			const float Dist = distance(CellPos, Goal);

			if(Dist <= m_Config.m_GoalRadius * 1.5f)
			{
				if(SubCellSafe(NX, NY))
					vGoals.push_back(SubCellIndex(NX, NY));
			}
		}
	}
}

bool CTrainer::BuildDistanceField(const vec2 &Goal)
{
	if(!m_MapCacheBuilt)
		return false;

	const int Infinity = 1 << 29;
	m_vSubDistance.assign(m_SubWidth * m_SubHeight, Infinity);

	// Find nearest safe sub-cell to goal
	const int SubDiv = m_Config.m_SubDiv;
	int GoalSubX = (int)(Goal.x * SubDiv / 32.0f);
	int GoalSubY = (int)(Goal.y * SubDiv / 32.0f);

	// Clamp to bounds
	GoalSubX = std::clamp(GoalSubX, 0, m_SubWidth - 1);
	GoalSubY = std::clamp(GoalSubY, 0, m_SubHeight - 1);

	// Find nearest safe cell
	int StartX = -1, StartY = -1;

	for(int Radius = 0; Radius < 20; Radius++)
	{
		for(int dy = -Radius; dy <= Radius; dy++)
		{
			for(int dx = -Radius; dx <= Radius; dx++)
			{
				if(Radius > 0 && std::abs(dx) != Radius && std::abs(dy) != Radius)
					continue;

				const int NX = GoalSubX + dx;
				const int NY = GoalSubY + dy;

				if(SubCellInBounds(NX, NY) && SubCellSafe(NX, NY))
				{
					StartX = NX;
					StartY = NY;
					break;
				}
			}
			if(StartX >= 0)
				break;
		}
		if(StartX >= 0)
			break;
	}

	if(StartX < 0 || StartY < 0)
		return false;

	// BFS from start
	std::queue<std::pair<int, int>> Queue;
	m_vSubDistance[SubCellIndex(StartX, StartY)] = 0;
	Queue.push({StartX, StartY});

	static const int Dir4[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

	while(!Queue.empty())
	{
		const auto [CX, CY] = Queue.front();
		Queue.pop();

		const int CIdx = SubCellIndex(CX, CY);
		const int CDist = m_vSubDistance[CIdx];

		for(int d = 0; d < 4; d++)
		{
			const int NX = CX + Dir4[d][0];
			const int NY = CY + Dir4[d][1];

			if(!SubCellInBounds(NX, NY))
				continue;

			const int NIdx = SubCellIndex(NX, NY);
			if(m_vSubDistance[NIdx] != Infinity)
				continue;
			if(!SubCellSafe(NX, NY))
				continue;

			m_vSubDistance[NIdx] = CDist + 1;
			Queue.push({NX, NY});
		}
	}

	return true;
}

int CTrainer::DistanceAtPos(const vec2 &Pos) const
{
	if(!m_MapCacheBuilt)
		return 1 << 29;

	const int SubDiv = m_Config.m_SubDiv;
	const int SubX = (int)(Pos.x * SubDiv / 32.0f);
	const int SubY = (int)(Pos.y * SubDiv / 32.0f);

	if(!SubCellInBounds(SubX, SubY))
		return 1 << 29;

	return m_vSubDistance[SubCellIndex(SubX, SubY)];
}

// ============================================================================
// Policy / Task sampling
// ============================================================================

vec2 CTrainer::SelectPolicyGoal(const vec2 &Pos, const vec2 &FinalGoal) const
{
	// If close to final goal, use final goal directly
	const float DistToFinal = distance(Pos, FinalGoal);
	if(DistToFinal < m_Config.m_GoalRadius * 2.0f)
		return FinalGoal;

	// Otherwise select an intermediate waypoint along the path direction
	const vec2 Dir = normalize(FinalGoal - Pos);
	const float IntermediateDist = std::min(DistToFinal * 0.5f, 400.0f);
	return Pos + Dir * IntermediateDist;
}

CState CTrainer::MakeStartState(const vec2 &Pos) const
{
	CState State;
	State.m_Pos = Pos;
	State.m_Vel = vec2(0.0f, 0.0f);
	State.m_HookPos = Pos;
	State.m_HookDir = vec2(0.0f, 1.0f);
	State.m_HookTick = 0;
	State.m_HookState = HOOK_IDLE;
	State.m_NewHook = false;
	State.m_Jumped = 0;
	State.m_JumpedTotal = 0;
	State.m_Jumps = 2;
	State.m_Direction = 0;
	State.m_Angle = 0;
	State.m_ActiveWeapon = WEAPON_HAMMER;
	State.m_aWeapons[WEAPON_HAMMER] = true;
	State.m_aWeapons[WEAPON_GUN] = true;
	State.m_AttackTick = 0;
	State.m_Jetpack = false;
	State.m_CollisionDisabled = false;
	State.m_EndlessHook = false;
	State.m_EndlessJump = false;
	State.m_HookHitDisabled = false;
	State.m_Super = false;
	State.m_Solo = false;
	State.m_DeepFrozen = false;
	State.m_LiveFrozen = false;
	State.m_IsInFreeze = false;
	State.m_FreezeTime = 0;
	State.m_Grounded = IsGroundedPos(Pos);
	State.m_Alive = true;
	State.m_TuneZone = 0;
	State.m_vProjectiles.clear();
	State.m_vSwitchStates.clear();
	return State;
}

bool CTrainer::SampleRandomTask(CState &OutStart, vec2 &OutGoal)
{
	if(!EnsureMapCacheBuilt())
		return false;

	if(m_vSpawnPoints.empty() || m_vGoalPoints.empty())
		return false;

	std::mt19937 LocalRng(m_Rng());

	const int MaxDist = CurrentCurriculumMaxGoalDistance();

	// Try up to 50 times to find a valid spawn-goal pair
	for(int Attempt = 0; Attempt < 50; Attempt++)
	{
		// Random spawn
		std::uniform_int_distribution<int> SpawnDist(0, (int)m_vSpawnPoints.size() - 1);
		const vec2 SpawnPos = m_vSpawnPoints[SpawnDist(LocalRng)];

		// Find goals within curriculum distance
		std::vector<int> CandidateGoals;
		const int SubDiv = m_Config.m_SubDiv;
		const int SpawnSubX = (int)(SpawnPos.x * SubDiv / 32.0f);
		const int SpawnSubY = (int)(SpawnPos.y * SubDiv / 32.0f);
		const int MaxSubCells = (int)std::ceil((float)MaxDist * SubDiv / 32.0f);
		const int MinSubCells = (int)std::floor((float)m_Config.m_MinGoalDistance * SubDiv / 32.0f);

		for(int dy = -MaxSubCells; dy <= MaxSubCells; dy++)
		{
			for(int dx = -MaxSubCells; dx <= MaxSubCells; dx++)
			{
				const int NX = SpawnSubX + dx;
				const int NY = SpawnSubY + dy;

				if(!SubCellInBounds(NX, NY))
					continue;

				const int ManhattanDist = std::abs(dx) + std::abs(dy);
				if(ManhattanDist < MinSubCells)
					continue;
				if(ManhattanDist > MaxSubCells)
					continue;

				if(SubCellSafe(NX, NY))
					CandidateGoals.push_back(SubCellIndex(NX, NY));
			}
		}

		if(CandidateGoals.empty())
			continue;

		// Build distance field from a random candidate to check reachability
		std::uniform_int_distribution<int> GoalPick(0, (int)CandidateGoals.size() - 1);
		const int GoalIdx = CandidateGoals[GoalPick(LocalRng)];
		const int GoalX = GoalIdx % m_SubWidth;
		const int GoalY = GoalIdx / m_SubWidth;
		const vec2 GoalPos = SubCellCenter(GoalX, GoalY);

		// Build distance field from goal
		if(!BuildDistanceField(GoalPos))
			continue;

		// Check if spawn is reachable from goal (reverse check via distance field)
		const int SpawnDistVal = DistanceAtPos(SpawnPos);
		if(SpawnDistVal >= (1 << 29) - 1)
			continue; // Unreachable

		OutStart = MakeStartState(SpawnPos);
		OutGoal = GoalPos;
		return true;
	}

	// Fallback: use any spawn-goal pair
	{
		std::uniform_int_distribution<int> SpawnDist(0, (int)m_vSpawnPoints.size() - 1);
		std::uniform_int_distribution<int> GoalDist(0, (int)m_vGoalPoints.size() - 1);

		OutStart = MakeStartState(m_vSpawnPoints[SpawnDist(LocalRng)]);
		OutGoal = m_vGoalPoints[GoalDist(LocalRng)];
		return true;
	}
}

int CTrainer::CurrentCurriculumMaxGoalDistance() const
{
	if(!m_Config.m_CurriculumEnabled)
		return m_Config.m_MaxGoalDistance;

	return std::min(
		m_Config.m_CurriculumStartMaxGoalDistance + m_CurriculumStage * m_Config.m_CurriculumStepGoalDistance,
		m_Config.m_MaxGoalDistance
	);
}

void CTrainer::UpdateCurriculum(bool Success)
{
	if(!m_Config.m_CurriculumEnabled)
		return;

	m_CurriculumWindowEpisodes++;
	if(Success)
		m_CurriculumWindowSuccesses++;

	// Check if we've collected enough episodes to evaluate
	if(m_CurriculumWindowEpisodes >= m_Config.m_CurriculumAdvanceEpisodes)
	{
		const float SuccessRate = (float)m_CurriculumWindowSuccesses / (float)m_CurriculumWindowEpisodes;

		if(SuccessRate >= m_Config.m_CurriculumAdvanceSuccessRate)
		{
			// Advance curriculum stage
			m_CurriculumStage++;
		}

		// Reset window
		m_CurriculumWindowEpisodes = 0;
		m_CurriculumWindowSuccesses = 0;
	}
}

// ============================================================================
// Eval
// ============================================================================

bool CTrainer::RunEvalTask(const CState &Start, const vec2 &Goal, CEpisodeResult &OutEpisode)
{
	OutEpisode = CEpisodeResult();
	OutEpisode.m_StartState = Start;
	OutEpisode.m_Goal = Goal;

	CState CurrentState = Start;
	const int MaxSteps = m_Config.m_MaxDecisionSteps;

	for(int Step = 0; Step < MaxSteps; Step++)
	{
		if(!CurrentState.m_Alive)
		{
			OutEpisode.m_Dead = true;
			OutEpisode.m_EndState = CurrentState;
			return false;
		}

		// Check goal reached
		if(GoalReached(CurrentState, Goal))
		{
			OutEpisode.m_Success = true;
			OutEpisode.m_EndState = CurrentState;
			return true;
		}

		// Get macro from agent (no exploration during eval)
		std::vector<CMacroAction> vCandidates;
		m_pAgent->BuildMacroActions(CurrentState, Goal, vCandidates, -1);

		CMacroAction SelectedMacro;
		if(!m_pAgent->SelectMacro(CurrentState, Goal, vCandidates, SelectedMacro, false))
		{
			OutEpisode.m_EndState = CurrentState;
			return false;
		}

		// Execute macro through simulator
		std::vector<CAction> vActions;
		std::vector<CState> vStates;
		CState SimState = CurrentState;

		for(int Tick = 0; Tick < SelectedMacro.m_Ticks; Tick++)
		{
			CAction Action;
			Action.m_Direction = (Tick < SelectedMacro.m_SwitchTick) ? SelectedMacro.m_DirectionA : SelectedMacro.m_DirectionB;
			Action.m_Jump = (Tick == SelectedMacro.m_JumpTick);
			Action.m_Hook = (Tick >= SelectedMacro.m_HookStartTick && Tick <= SelectedMacro.m_HookStopTick);
			Action.m_Fire = (Tick >= SelectedMacro.m_FireStartTick && Tick <= SelectedMacro.m_FireStopTick);
			Action.m_WantedWeapon = SelectedMacro.m_WantedWeapon;

			if(Tick == SelectedMacro.m_AngleSwitchTick)
				Action.m_TargetAngle = SelectedMacro.m_AngleB;
			else
				Action.m_TargetAngle = SelectedMacro.m_AngleA;

			const CState PrevState = SimState;
			SimState = m_pSimulator->Simulate(PrevState, Action);

			vActions.push_back(Action);
			vStates.push_back(SimState);

			if(!SimState.m_Alive)
				break;
		}

		// Compute reward for this step
		const float Reward = ComputeReward(
			CurrentState, SimState, Goal,
			SelectedMacro.m_Ticks,
			!SimState.m_Alive || GoalReached(SimState, Goal),
			GoalReached(SimState, Goal)
		);

		CEpisodeStep StepData;
		StepData.m_State = CurrentState;
		StepData.m_Macro = SelectedMacro;
		StepData.m_Goal = Goal;
		StepData.m_NextState = SimState;
		StepData.m_Reward = Reward;
		StepData.m_Done = !SimState.m_Alive || GoalReached(SimState, Goal);
		StepData.m_Success = GoalReached(SimState, Goal);
		StepData.m_TicksUsed = SelectedMacro.m_Ticks;
		StepData.m_vActions = vActions;
		StepData.m_vStates = vStates;

		OutEpisode.m_vSteps.push_back(StepData);
		OutEpisode.m_TotalReward += Reward;
		OutEpisode.m_TotalTicks += SelectedMacro.m_Ticks;
		OutEpisode.m_DecisionSteps++;

		CurrentState = SimState;

		if(!CurrentState.m_Alive)
		{
			OutEpisode.m_Dead = true;
			OutEpisode.m_EndState = CurrentState;
			return false;
		}
	}

	// Max steps reached
	OutEpisode.m_EndState = CurrentState;
	return GoalReached(CurrentState, Goal);
}

// ============================================================================
// Reward computation
// ============================================================================

bool CTrainer::GoalReached(const CState &State, const vec2 &Goal) const
{
	return distance(State.m_Pos, Goal) <= m_Config.m_GoalRadius;
}

bool CTrainer::HasProgress(const CState &Before, const CState &After, const vec2 &Goal, const std::vector<vec2> *pPath) const
{
	(void)pPath;

	// Check distance-based progress
	const float DistBefore = distance(Before.m_Pos, Goal);
	const float DistAfter = distance(After.m_Pos, Goal);

	if(DistAfter < DistBefore - 1.0f)
		return true;

	// Check field-based progress (distance field)
	if(m_MapCacheBuilt)
	{
		const int FieldBefore = DistanceAtPos(Before.m_Pos);
		const int FieldAfter = DistanceAtPos(After.m_Pos);

		if(FieldAfter < FieldBefore && FieldBefore < (1 << 29))
			return true;
	}

	// Check velocity magnitude as progress indicator
	const float SpeedBefore = length(Before.m_Vel);
	const float SpeedAfter = length(After.m_Vel);

	if(SpeedAfter > SpeedBefore + 0.5f && SpeedAfter > 5.0f)
		return true;

	return false;
}

float CTrainer::ComputeReward(const CState &Before, const CState &After, const vec2 &Goal, int TicksUsed, bool Done, bool Success, const std::vector<vec2> *pPath) const
{
	(void)pPath;

	float Reward = 0.0f;

	// --- Terminal rewards ---
	if(Success)
	{
		Reward += m_Config.m_GoalReward;

		// Bonus for being grounded at goal
		if(After.m_Grounded && distance(After.m_Pos, Goal) < m_Config.m_GoalRadius * 0.5f)
			Reward += 20.0f;

		return Reward;
	}

	if(!After.m_Alive || FrozenState(After))
	{
		Reward -= m_Config.m_DeathPenalty;
		return Reward;
	}

	if(Done)
	{
		// Episode ended without success (timeout or other)
		Reward -= m_Config.m_TimePenalty * (float)TicksUsed;
		return Reward;
	}

	// --- Progress rewards ---
	const float DistBefore = distance(Before.m_Pos, Goal);
	const float DistAfter = distance(After.m_Pos, Goal);
	const float DistDelta = DistBefore - DistAfter;

	// Distance-based progress
	Reward += m_Config.m_DistProgressReward * DistDelta;

	// Field-based progress
	if(m_MapCacheBuilt)
	{
		const int FieldBefore = DistanceAtPos(Before.m_Pos);
		const int FieldAfter = DistanceAtPos(After.m_Pos);

		if(FieldAfter < FieldBefore && FieldBefore < (1 << 29))
			Reward += m_Config.m_FieldProgressReward * (float)(FieldBefore - FieldAfter);
	}

	// Path alignment progress
	if(pPath && !pPath->empty())
	{
		const float PathDistBefore = distance(Before.m_Pos, pPath->front());
		const float PathDistAfter = distance(After.m_Pos, pPath->front());
		if(PathDistAfter < PathDistBefore)
			Reward += m_Config.m_PathProgressReward;
	}

	// --- Penalties ---

	// Time penalty
	Reward -= m_Config.m_TimePenalty * (float)TicksUsed;

	// Death/freeze detection
	if(IsPosInDeath(After.m_Pos))
		Reward -= m_Config.m_DeathPenalty;

	if(IsPosInFreeze(After.m_Pos))
		Reward -= m_Config.m_FreezePenalty;

	// Stall detection: minimal movement
	const float TravelDistance = distance(Before.m_Pos, After.m_Pos);
	if(TravelDistance < 1.5f)
		Reward -= m_Config.m_StallPenalty;

	// No progress penalty
	if(!HasProgress(Before, After, Goal, pPath))
		Reward -= m_Config.m_NoProgressPenalty;

	// Idle penalty: zero velocity
	if(length(After.m_Vel) < 0.5f)
		Reward -= m_Config.m_IdlePenalty;

	// Grounded bonus near goal
	if(After.m_Grounded && DistAfter < 64.0f)
		Reward += 2.0f;

	// Hook bonus
	if(After.m_HookState == HOOK_FLYING || After.m_HookState == HOOK_GRABBED)
		Reward += 0.5f;

	return Reward;
}

float CTrainer::ComputeTransitionPenaltyFromStates(const std::vector<CState> &vStates) const
{
	if(vStates.empty())
		return 0.0f;

	float Penalty = 0.0f;

	for(size_t i = 0; i < vStates.size(); i++)
	{
		if(!vStates[i].m_Alive)
		{
			Penalty += m_Config.m_DeathPenalty;
			break;
		}

		if(FrozenState(vStates[i]))
		{
			Penalty += m_Config.m_FreezePenalty;
			break;
		}

		if(IsPosInDeath(vStates[i].m_Pos))
			Penalty += m_Config.m_DeathPenalty;

		if(IsPosInFreeze(vStates[i].m_Pos))
			Penalty += m_Config.m_FreezePenalty;
	}

	return Penalty;
}

// ============================================================================
// Macro selection / Teacher matching / Hindsight
// ============================================================================

bool CTrainer::ChooseMacro(const CState &State, const vec2 &Goal, bool Explore, CMacroAction &OutMacro,
	vec2 PathDir, vec2 Waypoint1, vec2 Waypoint2)
{
	if(!m_pAgent || !m_pAgent->IsInitialized())
		return false;

	// Build candidate macros
	std::vector<CMacroAction> vCandidates;
	m_pAgent->BuildMacroActions(State, Goal, vCandidates, -1);

	if(vCandidates.empty())
		return false;

	// Select macro using agent's epsilon-greedy selection
	if(!m_pAgent->SelectMacro(State, Goal, vCandidates, OutMacro, Explore, PathDir))
		return false;

	return true;
}

void CTrainer::ApplyHindsight(CEpisodeResult &Episode)
{
	if(!m_pAgent || Episode.m_vSteps.empty())
		return;

	const int HindsightGoals = m_Config.m_HindsightGoals;
	if(HindsightGoals <= 0)
		return;

	std::mt19937 LocalRng(m_Rng());

	// Generate hindsight goals from episode states
	// Use states further along the episode as potential goals
	std::vector<vec2> vHindsightGoals;

	// Add the final state as a goal
	if(Episode.m_EndState.m_Alive)
		vHindsightGoals.push_back(Episode.m_EndState.m_Pos);

	// Sample intermediate states as goals
	for(int i = 0; i < HindsightGoals - 1 && (size_t)i < Episode.m_vSteps.size(); i++)
	{
		const int StepIdx = (int)(Episode.m_vSteps.size() * (float)(i + 1) / (float)HindsightGoals);
		if(StepIdx >= 0 && StepIdx < (int)Episode.m_vSteps.size())
		{
			const CState &StepState = Episode.m_vSteps[StepIdx].m_NextState;
			if(StepState.m_Alive && !FrozenState(StepState))
				vHindsightGoals.push_back(StepState.m_Pos);
		}
	}

	// Add some random states from the episode
	std::vector<int> vIndices;
	for(int i = 0; i < (int)Episode.m_vSteps.size(); i++)
		vIndices.push_back(i);

	std::shuffle(vIndices.begin(), vIndices.end(), LocalRng);

	for(int i = 0; i < HindsightGoals / 2 && i < (int)vIndices.size(); i++)
	{
		const CState &StepState = Episode.m_vSteps[vIndices[i]].m_NextState;
		if(StepState.m_Alive && !FrozenState(StepState))
			vHindsightGoals.push_back(StepState.m_Pos);
	}

	// Relabel steps with hindsight goals
	// This is a simplified version: in a full implementation, we would
	// re-simulate and re-compute rewards for each hindsight goal
	for(const vec2 &Hg : vHindsightGoals)
	{
		if(Hg == Episode.m_Goal)
			continue;

		// Build distance field from hindsight goal
		if(!BuildDistanceField(Hg))
			continue;

		// For each step, check if hindsight goal was reached
		for(auto &Step : Episode.m_vSteps)
		{
			if(Step.m_Success)
				continue;

			const float DistToHg = distance(Step.m_NextState.m_Pos, Hg);
			if(DistToHg <= m_Config.m_GoalRadius)
			{
				// Mark this step as reaching the hindsight goal
				// Update reward accordingly
				Step.m_Success = true;
				Step.m_Done = true;
				Step.m_Reward += m_Config.m_GoalReward * 0.5f;
			}
		}
	}
}

bool CTrainer::MatchTeacherMacro(
	const CState &State,
	const vec2 &Goal,
	const std::vector<CState> &vTeacherStates,
	int TeacherTick,
	CMacroAction &OutMacro,
	CState &OutNextState,
	int &OutConsumedTicks,
	std::vector<CAction> *pOutActions,
	std::vector<CState> *pOutStates)
{
	if(vTeacherStates.empty() || TeacherTick <= 0)
		return false;

	if(!m_pSimulator || !m_pSimulator->IsInitialized())
		return false;

	const float MaxError = m_Config.m_TeacherMatchMaxError;
	CMacroAction BestMacro;
	CState BestNextState;
	int BestConsumedTicks = 0;
	float BestError = MaxError;
	bool Found = false;

	// Try matching teacher states by simulating actions
	// We look for a sequence of teacher states that we can replicate
	CState CurrentState = State;

	for(int StartIdx = 0; StartIdx < (int)vTeacherStates.size() && StartIdx < TeacherTick; StartIdx++)
	{
		CState SimState = CurrentState;
		std::vector<CAction> vActions;
		std::vector<CState> vStates;
		float TotalError = 0.0f;
		int TicksMatched = 0;

		for(int t = StartIdx; t < (int)vTeacherStates.size() && t < TeacherTick; t++)
		{
			const CState &TargetState = vTeacherStates[t];

			// Infer action from teacher state transition
			CAction InferredAction;
			const vec2 Delta = TargetState.m_Pos - SimState.m_Pos;

			// Direction
			if(Delta.x > 2.0f)
				InferredAction.m_Direction = 1;
			else if(Delta.x < -2.0f)
				InferredAction.m_Direction = -1;
			else
				InferredAction.m_Direction = SimState.m_Direction;

			// Jump detection
			InferredAction.m_Jump = (TargetState.m_Vel.y < SimState.m_Vel.y - 2.0f && SimState.m_Grounded);

			// Hook detection
			InferredAction.m_Hook = (TargetState.m_HookState == HOOK_FLYING || TargetState.m_HookState == HOOK_GRABBED);

			// Angle
			InferredAction.m_TargetAngle = TargetState.m_Angle;

			// Weapon
			InferredAction.m_WantedWeapon = TargetState.m_ActiveWeapon;

			// Simulate
			const CState PrevState = SimState;
			SimState = m_pSimulator->Simulate(PrevState, InferredAction);

			vActions.push_back(InferredAction);
			vStates.push_back(SimState);

			// Compute error
			const float PosError = distance(SimState.m_Pos, TargetState.m_Pos);
			TotalError += PosError;

			if(PosError < MaxError)
			{
				TicksMatched++;
			}
			else
			{
				// Error too large, stop matching
				break;
			}
		}

		if(TicksMatched > BestConsumedTicks && TotalError < BestError)
		{
			BestConsumedTicks = TicksMatched;
			BestError = TotalError;
			BestNextState = SimState;

			// Build macro from matched actions
			if(!vActions.empty())
			{
				BestMacro.m_Ticks = (int)vActions.size();
				BestMacro.m_DirectionA = vActions.front().m_Direction;
				BestMacro.m_DirectionB = vActions.back().m_Direction;
				BestMacro.m_AngleA = vActions.front().m_TargetAngle;
				BestMacro.m_AngleB = vActions.back().m_TargetAngle;
				BestMacro.m_JumpTick = -1;
				BestMacro.m_HookStartTick = -1;
				BestMacro.m_HookStopTick = -1;
				BestMacro.m_Fire = false;
				BestMacro.m_FireStartTick = -1;
				BestMacro.m_FireStopTick = -1;
				BestMacro.m_WantedWeapon = vActions.front().m_WantedWeapon;
				BestMacro.m_SwitchTick = -1;
				BestMacro.m_AngleSwitchTick = -1;

				for(int t = 0; t < (int)vActions.size(); t++)
				{
					if(vActions[t].m_Jump)
						BestMacro.m_JumpTick = t;
					if(vActions[t].m_Hook && BestMacro.m_HookStartTick < 0)
						BestMacro.m_HookStartTick = t;
					if(vActions[t].m_Hook)
						BestMacro.m_HookStopTick = t;
					if(vActions[t].m_Fire && BestMacro.m_FireStartTick < 0)
						BestMacro.m_FireStartTick = t;
					if(vActions[t].m_Fire)
						BestMacro.m_FireStopTick = t;
					if(vActions[t].m_Direction != BestMacro.m_DirectionA)
						BestMacro.m_SwitchTick = t;
					if(vActions[t].m_TargetAngle != BestMacro.m_AngleA)
						BestMacro.m_AngleSwitchTick = t;
				}
			}

			if(pOutActions)
				*pOutActions = vActions;
			if(pOutStates)
				*pOutStates = vStates;

			Found = true;
		}
	}

	if(Found)
	{
		OutMacro = BestMacro;
		OutNextState = BestNextState;
		OutConsumedTicks = BestConsumedTicks;
		return true;
	}

	return false;
}

bool CTrainer::RunTeacherEpisode(CEpisodeResult &OutEpisode)
{
	if(!m_pTeacher || !m_pTeacher->IsInitialized())
		return false;

	// Sample a random task
	CState StartState;
	vec2 GoalPos;

	if(!SampleRandomTask(StartState, GoalPos))
		return false;

	OutEpisode = CEpisodeResult();
	OutEpisode.m_StartState = StartState;
	OutEpisode.m_Goal = GoalPos;

	// Use pathfinder to find a path
	std::vector<CAction> vActions;
	std::vector<CState> vStates;
	std::vector<vec2> vGridPath;

	if(!m_pTeacher->FindPath(StartState, GoalPos, vActions, vStates, vGridPath))
	{
		// Fallback: try grid path
		vGridPath = m_pTeacher->FindGridPath(StartState.m_Pos, GoalPos);
		if(vGridPath.empty())
			return false;
	}

	// Build episode result from teacher path
	CState CurrentState = StartState;

	for(size_t i = 0; i < vActions.size(); i++)
	{
		const CAction &Action = vActions[i];
		const CState PrevState = CurrentState;

		if(i < vStates.size())
			CurrentState = vStates[i];
		else
			CurrentState = m_pSimulator->Simulate(PrevState, Action);

		if(!CurrentState.m_Alive)
		{
			OutEpisode.m_Dead = true;
			OutEpisode.m_EndState = CurrentState;
			OutEpisode.m_TotalTicks++;
			break;
		}

		OutEpisode.m_TotalTicks++;
	}

	// If we used grid path, simulate manually
	if(vActions.empty() && !vGridPath.empty())
	{
		for(size_t i = 0; i < vGridPath.size(); i++)
		{
			const vec2 &NextPos = vGridPath[i];
			const vec2 Dir = normalize(NextPos - CurrentState.m_Pos);

			CAction Action;
			if(Dir.x > 0.1f)
				Action.m_Direction = 1;
			else if(Dir.x < -0.1f)
				Action.m_Direction = -1;
			else
				Action.m_Direction = CurrentState.m_Direction;

			Action.m_Jump = false;
			Action.m_Hook = false;

			// Simple jump heuristic when needed
			if(!CurrentState.m_Grounded && CurrentState.m_Jumps > 0 && CurrentState.m_Vel.y > 5.0f)
				Action.m_Jump = true;

			const CState PrevState = CurrentState;
			CurrentState = m_pSimulator->Simulate(PrevState, Action);

			if(!CurrentState.m_Alive)
			{
				OutEpisode.m_Dead = true;
				OutEpisode.m_EndState = CurrentState;
				OutEpisode.m_TotalTicks++;
				break;
			}

			OutEpisode.m_TotalTicks++;

			if(distance(CurrentState.m_Pos, GoalPos) <= m_Config.m_GoalRadius)
			{
				OutEpisode.m_Success = true;
				OutEpisode.m_EndState = CurrentState;
				return true;
			}
		}
	}

	OutEpisode.m_EndState = CurrentState;
	OutEpisode.m_Success = GoalReached(CurrentState, GoalPos);
	OutEpisode.m_DecisionSteps = (int)vActions.size();

	return OutEpisode.m_Success;
}

// ============================================================================
// Debug path
// ============================================================================

bool CTrainer::BuildDebugPathInternal(const vec2 &Start, const vec2 &Goal, std::vector<vec2> &vOutPath)
{
	vOutPath.clear();

	if(!EnsureMapCacheBuilt())
		return false;

	if(!BuildDistanceField(Goal))
		return false;

	// Find nearest safe start
	const vec2 SafeStart = FindNearestSafeSubCell(Start, 16);

	// Greedy descent through distance field
	vec2 Current = SafeStart;
	const int Infinity = 1 << 29;

	static const int Dir4[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

	for(int Step = 0; Step < 2000; Step++)
	{
		vOutPath.push_back(Current);

		const int SubDiv = m_Config.m_SubDiv;
		const int SubX = (int)(Current.x * SubDiv / 32.0f);
		const int SubY = (int)(Current.y * SubDiv / 32.0f);

		if(!SubCellInBounds(SubX, SubY))
			break;

		const int CurrentDist = m_vSubDistance[SubCellIndex(SubX, SubY)];

		if(CurrentDist >= Infinity)
			break;

		if(CurrentDist == 0)
			break; // Reached goal

		int BestX = SubX;
		int BestY = SubY;
		int BestDist = CurrentDist;

		for(int d = 0; d < 4; d++)
		{
			const int NX = SubX + Dir4[d][0];
			const int NY = SubY + Dir4[d][1];

			if(!SubCellInBounds(NX, NY))
				continue;

			const int NDist = m_vSubDistance[SubCellIndex(NX, NY)];
			if(NDist < BestDist)
			{
				BestDist = NDist;
				BestX = NX;
				BestY = NY;
			}
		}

		if(BestX == SubX && BestY == SubY)
			break; // No progress

		Current = SubCellCenter(BestX, BestY);

		if(distance(Current, Goal) <= m_Config.m_GoalRadius)
		{
			vOutPath.push_back(Current);
			break;
		}
	}

	return vOutPath.size() >= 2;
}

// ============================================================================
// Public API
// ============================================================================

bool CTrainer::BuildDebugPath(const vec2 &Start, const vec2 &Goal, std::vector<vec2> &vOutPath)
{
	const bool Result = BuildDebugPathInternal(Start, Goal, vOutPath);
	if(Result)
		m_vLastDebugPath = vOutPath;
	else
		m_vLastDebugPath.clear();
	return Result;
}

bool CTrainer::PlanPath(const CState &Start, const vec2 &Goal, std::vector<CAction> &vOutActions, std::vector<CState> &vOutStates, int MaxDecisionSteps)
{
	vOutActions.clear();
	vOutStates.clear();

	if(!m_Initialized || !Start.m_Alive)
		return false;

	if(!EnsureMapCacheBuilt())
		return false;

	// Build distance field from goal
	if(!BuildDistanceField(Goal))
		return false;

	CState CurrentState = Start;
	const int Steps = MaxDecisionSteps > 0 ? MaxDecisionSteps : m_Config.m_MaxDecisionSteps;

	for(int Step = 0; Step < Steps; Step++)
	{
		if(GoalReached(CurrentState, Goal))
			return true;

		// Get macro from agent
		std::vector<CMacroAction> vCandidates;
		m_pAgent->BuildMacroActions(CurrentState, Goal, vCandidates, -1);

		CMacroAction SelectedMacro;
		if(!m_pAgent->SelectMacro(CurrentState, Goal, vCandidates, SelectedMacro, false))
			return !vOutActions.empty();

		// Execute macro
		for(int Tick = 0; Tick < SelectedMacro.m_Ticks; Tick++)
		{
			CAction Action;
			Action.m_Direction = (Tick < SelectedMacro.m_SwitchTick) ? SelectedMacro.m_DirectionA : SelectedMacro.m_DirectionB;
			Action.m_Jump = (Tick == SelectedMacro.m_JumpTick);
			Action.m_Hook = (Tick >= SelectedMacro.m_HookStartTick && Tick <= SelectedMacro.m_HookStopTick);
			Action.m_Fire = (Tick >= SelectedMacro.m_FireStartTick && Tick <= SelectedMacro.m_FireStopTick);
			Action.m_WantedWeapon = SelectedMacro.m_WantedWeapon;

			if(Tick == SelectedMacro.m_AngleSwitchTick)
				Action.m_TargetAngle = SelectedMacro.m_AngleB;
			else
				Action.m_TargetAngle = SelectedMacro.m_AngleA;

			const CState PrevState = CurrentState;
			CurrentState = m_pSimulator->Simulate(PrevState, Action);

			vOutActions.push_back(Action);
			vOutStates.push_back(CurrentState);

			if(!CurrentState.m_Alive)
				return false;

			if(GoalReached(CurrentState, Goal))
				return true;
		}
	}

	return GoalReached(CurrentState, Goal);
}

bool CTrainer::RunEpisode(CEpisodeResult &OutEpisode, bool Explore)
{
	OutEpisode = CEpisodeResult();

	if(!m_Initialized || !m_pAgent || !m_pSimulator)
		return false;

	if(!m_pAgent->IsInitialized() || !m_pSimulator->IsInitialized())
		return false;

	// Sample task
	CState StartState;
	vec2 GoalPos;

	if(!SampleRandomTask(StartState, GoalPos))
		return false;

	OutEpisode.m_StartState = StartState;
	OutEpisode.m_Goal = GoalPos;

	// Check if we should use teacher
	bool UseTeacher = false;
	if(m_pTeacher && m_pTeacher->IsInitialized() && m_Config.m_TeacherEpisodeProbability > 0.0f)
	{
		std::uniform_real_distribution<float> TeacherChance(0.0f, 1.0f);
		UseTeacher = TeacherChance(m_Rng) < m_Config.m_TeacherEpisodeProbability;
	}

	if(UseTeacher)
	{
		const bool Success = RunTeacherEpisode(OutEpisode);

		// Compute rewards for teacher episode steps
		if(!OutEpisode.m_vSteps.empty())
		{
			CState PrevState = OutEpisode.m_StartState;
			for(auto &Step : OutEpisode.m_vSteps)
			{
				Step.m_Reward = ComputeReward(
					PrevState, Step.m_NextState, GoalPos,
					Step.m_TicksUsed, Step.m_Done, Step.m_Success
				);
				OutEpisode.m_TotalReward += Step.m_Reward;
				PrevState = Step.m_NextState;
			}
		}

		return Success;
	}

	// Run agent episode
	CState CurrentState = StartState;
	const int MaxSteps = m_Config.m_MaxDecisionSteps;
	int StallCounter = 0;
	vec2 BestGoalPos = StartState.m_Pos;
	float BestGoalDist = distance(StartState.m_Pos, GoalPos);

	// Build distance field for field-based rewards
	BuildDistanceField(GoalPos);

	for(int Step = 0; Step < MaxSteps; Step++)
	{
		if(!CurrentState.m_Alive)
		{
			OutEpisode.m_Dead = true;
			OutEpisode.m_EndState = CurrentState;
			ApplyHindsight(OutEpisode);
			return false;
		}

		// Check goal reached
		if(GoalReached(CurrentState, GoalPos))
		{
			OutEpisode.m_Success = true;
			OutEpisode.m_EndState = CurrentState;
			ApplyHindsight(OutEpisode);
			return true;
		}

		// Track best distance to goal
		const float CurrentDist = distance(CurrentState.m_Pos, GoalPos);
		if(CurrentDist < BestGoalDist)
		{
			BestGoalDist = CurrentDist;
			BestGoalPos = CurrentState.m_Pos;
		}

		// Select macro
		vec2 PolicyGoal = SelectPolicyGoal(CurrentState.m_Pos, GoalPos);
		vec2 Waypoint1 = vec2(0.0f, 0.0f);
		vec2 Waypoint2 = vec2(0.0f, 0.0f);
		vec2 PathDir = vec2(0.0f, 0.0f);

		CMacroAction SelectedMacro;
		if(!ChooseMacro(CurrentState, PolicyGoal, Explore, SelectedMacro, PathDir, Waypoint1, Waypoint2))
		{
			OutEpisode.m_EndState = CurrentState;
			ApplyHindsight(OutEpisode);
			return false;
		}

		// Execute macro through simulator
		std::vector<CAction> vActions;
		std::vector<CState> vStates;
		CState SimState = CurrentState;

		for(int Tick = 0; Tick < SelectedMacro.m_Ticks; Tick++)
		{
			CAction Action;
			Action.m_Direction = (Tick < SelectedMacro.m_SwitchTick) ? SelectedMacro.m_DirectionA : SelectedMacro.m_DirectionB;
			Action.m_Jump = (Tick == SelectedMacro.m_JumpTick);
			Action.m_Hook = (Tick >= SelectedMacro.m_HookStartTick && Tick <= SelectedMacro.m_HookStopTick);
			Action.m_Fire = (Tick >= SelectedMacro.m_FireStartTick && Tick <= SelectedMacro.m_FireStopTick);
			Action.m_WantedWeapon = SelectedMacro.m_WantedWeapon;

			if(Tick == SelectedMacro.m_AngleSwitchTick)
				Action.m_TargetAngle = SelectedMacro.m_AngleB;
			else
				Action.m_TargetAngle = SelectedMacro.m_AngleA;

			const CState PrevState = SimState;
			SimState = m_pSimulator->Simulate(PrevState, Action);

			vActions.push_back(Action);
			vStates.push_back(SimState);

			if(!SimState.m_Alive)
				break;
		}

		// Check for stall
		const float TravelDist = distance(CurrentState.m_Pos, SimState.m_Pos);
		if(TravelDist < 1.5f)
			StallCounter++;
		else
			StallCounter = 0;

		const bool IsStalled = StallCounter >= m_Config.m_MaxStallSteps;

		// Compute reward
		const bool Done = !SimState.m_Alive || GoalReached(SimState, GoalPos) || IsStalled;
		const bool Success = GoalReached(SimState, GoalPos);

		float Reward = ComputeReward(
			CurrentState, SimState, GoalPos,
			SelectedMacro.m_Ticks, Done, Success
		);

		// Additional stall penalty
		if(IsStalled)
			Reward -= m_Config.m_StallPenalty * (float)(StallCounter - m_Config.m_MaxStallSteps);

		// Build episode step
		CEpisodeStep StepData;
		StepData.m_State = CurrentState;
		StepData.m_Macro = SelectedMacro;
		StepData.m_Goal = GoalPos;
		StepData.m_NextState = SimState;
		StepData.m_Reward = Reward;
		StepData.m_Done = Done;
		StepData.m_Success = Success;
		StepData.m_TicksUsed = SelectedMacro.m_Ticks;
		StepData.m_vActions = vActions;
		StepData.m_vStates = vStates;

		OutEpisode.m_vSteps.push_back(StepData);
		OutEpisode.m_TotalReward += Reward;
		OutEpisode.m_TotalTicks += SelectedMacro.m_Ticks;
		OutEpisode.m_DecisionSteps++;

		CurrentState = SimState;

		if(!CurrentState.m_Alive)
		{
			OutEpisode.m_Dead = true;
			OutEpisode.m_EndState = CurrentState;
			ApplyHindsight(OutEpisode);
			return false;
		}

		if(Done && !Success)
		{
			OutEpisode.m_EndState = CurrentState;
			ApplyHindsight(OutEpisode);
			return false;
		}
	}

	// Max steps reached
	OutEpisode.m_EndState = CurrentState;
	ApplyHindsight(OutEpisode);
	return GoalReached(CurrentState, GoalPos);
}

bool CTrainer::TrainEpisodes(int EpisodeCount, CTrainingStats &OutStats)
{
	if(!m_Initialized)
		return false;

	OutStats.m_Episodes = 0;
	OutStats.m_Successes = 0;
	OutStats.m_TotalDecisionSteps = 0;
	OutStats.m_TotalTicks = 0;
	OutStats.m_TrainUpdates = 0;
	OutStats.m_LastEpisodeReward = 0.0f;
	OutStats.m_CurrentEpsilon = m_pAgent ? m_pAgent->Epsilon() : 0.0f;
	OutStats.m_LastEvalSuccessRate = m_LastEvalSuccessRate;
	OutStats.m_BestEvalSuccessRate = m_BestEvalSuccessRate;

	float TotalReward = 0.0f;
	int TotalSuccess = 0;

	for(int i = 0; i < EpisodeCount; i++)
	{
		CEpisodeResult Episode;
		const bool Explore = true;
		const bool Success = RunEpisode(Episode, Explore);

		OutStats.m_Episodes++;
		OutStats.m_TotalDecisionSteps += Episode.m_DecisionSteps;
		OutStats.m_TotalTicks += Episode.m_TotalTicks;
		OutStats.m_LastEpisodeReward = Episode.m_TotalReward;
		OutStats.m_LastEpisodeSuccess = Success;

		if(Success)
		{
			OutStats.m_Successes++;
			TotalSuccess++;
		}

		TotalReward += Episode.m_TotalReward;

		// Build path visualization for last episode
		if(!Episode.m_vSteps.empty())
		{
			OutStats.m_vLastEpisodePath.clear();
			OutStats.m_vLastEpisodePath.push_back(Episode.m_StartState.m_Pos);
			for(const auto &Step : Episode.m_vSteps)
				OutStats.m_vLastEpisodePath.push_back(Step.m_NextState.m_Pos);
		}

		// Update curriculum
		UpdateCurriculum(Success);

		// Run periodic evaluation
		m_EpisodesSinceEval++;
		if(m_Config.m_EvalEnabled && m_EpisodesSinceEval >= m_Config.m_EvalIntervalEpisodes)
		{
			m_EpisodesSinceEval = 0;
			RunEvaluation();
		}

		// Advance agent epsilon
		if(m_pAgent)
			m_pAgent->AdvanceEpsilon();

		m_TrainStepCounter++;
	}

	if(OutStats.m_Episodes > 0)
		OutStats.m_AverageEpisodeReward = TotalReward / (float)OutStats.m_Episodes;

	if(m_pAgent)
		OutStats.m_CurrentEpsilon = m_pAgent->Epsilon();

	OutStats.m_ReplaySize = 0; // Agent-managed

	return OutStats.m_Episodes > 0;
}

void CTrainer::MaybeTrainAgent(int UpdatesPerCall, int TrainEverySteps)
{
	if(!m_Initialized || !m_pAgent)
		return;

	m_TrainStepCounter++;

	// Train every N steps
	if(m_TrainStepCounter % TrainEverySteps != 0)
		return;

	const int Updates = UpdatesPerCall > 0 ? UpdatesPerCall : m_Config.m_TrainUpdatesPerStep;

	// In a heuristic-based agent, "training" primarily means:
	// 1. Running evaluation to track performance
	// 2. Adjusting exploration rate
	// 3. Updating curriculum difficulty
	// The agent itself doesn't have learnable weights, but we
	// track statistics and adapt behavior

	// Trigger evaluation if needed
	if(m_Config.m_EvalEnabled && m_EpisodesSinceEval >= m_Config.m_EvalIntervalEpisodes)
	{
		m_EpisodesSinceEval = 0;
		RunEvaluation();
	}

	// Advance exploration
	m_pAgent->AdvanceEpsilon();
}

// ============================================================================
// Evaluation
// ============================================================================

void CTrainer::RunEvaluation()
{
	if(!m_Config.m_EvalEnabled)
		return;

	if(!EnsureEvalTasksBuilt())
		return;

	if(m_vEvalTasks.empty())
		return;

	int Successes = 0;
	int TotalTasks = 0;

	for(const auto &Task : m_vEvalTasks)
	{
		CEpisodeResult Episode;
		const bool Success = RunEvalTask(Task.m_Start, Task.m_Goal, Episode);
		TotalTasks++;
		if(Success)
			Successes++;
	}

	m_LastEvalSuccessRate = (TotalTasks > 0) ? (float)Successes / (float)TotalTasks : 0.0f;

	// Track improvement
	if(m_LastEvalSuccessRate > m_BestEvalSuccessRate)
	{
		m_BestEvalSuccessRate = m_LastEvalSuccessRate;
		m_EvalsWithoutImprovement = 0;
	}
	else
	{
		m_EvalsWithoutImprovement++;
	}
}

// ============================================================================
// Policy context
// ============================================================================

void CTrainer::SelectPolicyContext(const vec2 &Pos, const vec2 &FinalGoal, vec2 &OutGoal, vec2 &OutWaypoint1, vec2 &OutWaypoint2, vec2 &OutPathDir) const
{
	const float DistToFinal = distance(Pos, FinalGoal);

	// Path direction
	if(DistToFinal > 1.0f)
		OutPathDir = normalize(FinalGoal - Pos);
	else
		OutPathDir = vec2(0.0f, 0.0f);

	// If close to final goal, use it directly
	if(DistToFinal < m_Config.m_GoalRadius * 2.0f)
	{
		OutGoal = FinalGoal;
		OutWaypoint1 = FinalGoal;
		OutWaypoint2 = FinalGoal;
		return;
	}

	// Otherwise select intermediate goal
	const float IntermediateDist = std::min(DistToFinal * 0.5f, 400.0f);
	OutGoal = Pos + OutPathDir * IntermediateDist;

	// Waypoints along the path
	OutWaypoint1 = OutGoal;
	OutWaypoint2 = FinalGoal;

	// If we have a distance field, snap goal to nearest safe cell
	if(m_MapCacheBuilt)
	{
		const int SubDiv = m_Config.m_SubDiv;
		const int GoalSubX = (int)(OutGoal.x * SubDiv / 32.0f);
		const int GoalSubY = (int)(OutGoal.y * SubDiv / 32.0f);

		if(SubCellInBounds(GoalSubX, GoalSubY) && SubCellSafe(GoalSubX, GoalSubY))
		{
			OutGoal = SubCellCenter(GoalSubX, GoalSubY);
		}
	}
}

} // namespace tas
