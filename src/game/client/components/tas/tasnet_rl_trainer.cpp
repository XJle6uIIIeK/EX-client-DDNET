#include "tasnet_rl_trainer.h"

#include "tasnet_pathfinder.h"

#include <game/collision.h>
#include <game/mapitems.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>

namespace
{
	void BuildEpisodePreviewPath(const CTasRLEpisodeResult &Episode, std::vector<vec2> &vOut)
	{
		vOut.clear();
		if(!Episode.m_StartState.m_Alive)
			return;

		size_t TotalPoints = 1;
		for(const auto &Step : Episode.m_vSteps)
			TotalPoints += std::max<size_t>(1, Step.m_vStates.size());

		const size_t MaxPoints = 96;
		const size_t Stride = std::max<size_t>(1, (TotalPoints + MaxPoints - 1) / MaxPoints);

		auto PushPoint = [&](const vec2 &Pos) {
			if(vOut.empty() || distance(vOut.back(), Pos) >= 3.0f)
				vOut.push_back(Pos);
		};

		size_t PointIndex = 0;
		PushPoint(Episode.m_StartState.m_Pos);

		for(const auto &Step : Episode.m_vSteps)
		{
			if(Step.m_vStates.empty())
			{
				PointIndex++;
				if(PointIndex % Stride == 0)
					PushPoint(Step.m_NextState.m_Pos);
				continue;
			}

			for(const auto &State : Step.m_vStates)
			{
				PointIndex++;
				if(PointIndex % Stride == 0)
					PushPoint(State.m_Pos);
			}
		}

		if(vOut.empty() || distance(vOut.back(), Episode.m_EndState.m_Pos) >= 3.0f)
			vOut.push_back(Episode.m_EndState.m_Pos);
	}
}

CTasRLTrainerConfig::CTasRLTrainerConfig() :
	m_SubDiv(2),
	m_GoalRadius(28.0f),
	m_MaxDecisionSteps(64),
	m_TrainUpdatesPerStep(1),
	m_TrainEverySteps(8),
	m_HindsightGoals(4),
	m_MinGoalDistance(32),
	m_MaxGoalDistance(256),
	m_FieldProgressReward(0.0f),
	m_DistProgressReward(0.015f),
	m_PathProgressReward(1.0f),
	m_NoProgressPenalty(0.25f),
	m_IdlePenalty(0.35f),
	m_GoalReward(80.0f),
	m_DeathPenalty(1000.0f),
	m_FreezePenalty(20.f),
	m_TimePenalty(0.02f),
	m_StallPenalty(0.5f),
	m_MaxStallSteps(8),
	m_Seed(1),
	m_TeacherEpisodeProbability(0.0f),
	m_TeacherTrainUpdatesPerStep(2),
	m_TeacherMatchMaxError(24.0f),
	m_CurriculumEnabled(true),
	m_CurriculumStartMaxGoalDistance(96),
	m_CurriculumStepGoalDistance(64),
	m_CurriculumAdvanceEpisodes(100),
	m_CurriculumAdvanceSuccessRate(0.75f),
	m_EvalEnabled(true),
	m_EvalTaskCount(24),
	m_EvalIntervalEpisodes(200),
	m_EvalPatience(3)
{
}

CTasRLEpisodeStep::CTasRLEpisodeStep() :
	m_Goal(0.0f, 0.0f),
	m_Reward(0.0f),
	m_Done(false),
	m_Success(false),
	m_TicksUsed(0)
{
}

CTasRLEpisodeResult::CTasRLEpisodeResult() :
	m_Goal(0.0f, 0.0f),
	m_TotalReward(0.0f),
	m_DecisionSteps(0),
	m_TotalTicks(0),
	m_Success(false),
	m_Dead(false)
{
}

CTasRLTrainingStats::CTasRLTrainingStats() :
	m_Episodes(0),
	m_Successes(0),
	m_TotalDecisionSteps(0),
	m_TotalTicks(0),
	m_TrainUpdates(0),
	m_LastEpisodeReward(0.0f),
	m_AverageEpisodeReward(0.0f),
	m_CurrentEpsilon(0.0f),
	m_ReplaySize(0),
	m_LastEvalSuccessRate(0.0f),
	m_BestEvalSuccessRate(0.0f),
	m_LastEpisodeSuccess(false)
{
}

CTasRLTrainer::CTasRLTrainer() :
	m_pSimulator(nullptr),
	m_pCollision(nullptr),
	m_pAgent(nullptr),
	m_pTeacher(nullptr),
	m_Width(0),
	m_Height(0),
	m_SubWidth(0),
	m_SubHeight(0),
	m_Initialized(false),
	m_Rng(1),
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

void CTasRLTrainer::Init(CTasSimulator *pSimulator, CCollision *pCollision, CTasRLAgent *pAgent, const CTasRLTrainerConfig &Config)
{
	m_pSimulator = pSimulator;
	m_pCollision = pCollision;
	m_pAgent = pAgent;
	m_Config = Config;
	m_Rng.seed((uint32_t)m_Config.m_Seed);
	m_CurriculumStage = 0;
	m_CurriculumWindowEpisodes = 0;
	m_CurriculumWindowSuccesses = 0;
	m_EpisodesSinceEval = 0;
	m_EvalsWithoutImprovement = 0;
	m_BestEvalSuccessRate = 0.0f;
	m_LastEvalSuccessRate = 0.0f;
	m_TrainStepCounter = 0;

	m_Width = m_pCollision ? m_pCollision->GetWidth() : 0;
	m_Height = m_pCollision ? m_pCollision->GetHeight() : 0;
	m_SubWidth = m_Width * std::max(1, m_Config.m_SubDiv);
	m_SubHeight = m_Height * std::max(1, m_Config.m_SubDiv);

	m_vSubPassable.clear();
	m_vSubGrounded.clear();
	m_vSubFinish.clear();
	m_vSubDistance.clear();
	m_vSpawnPoints.clear();
	m_vGoalPoints.clear();
	m_vLastDebugPath.clear();
	m_vEvalTasks.clear();

	m_DebugPath.Init(m_pCollision, m_Config.m_SubDiv);

	m_MapCacheBuilt = false;
	m_EvalTasksBuilt = false;

	m_Initialized = m_pSimulator && m_pCollision &&
		m_pSimulator->IsInitialized() &&
		m_Width > 0 && m_Height > 0 && m_DebugPath.IsInitialized();
}

void CTasRLTrainer::MaybeTrainAgent(int UpdatesPerCall, int TrainEverySteps)
{
	if(!m_pAgent)
		return;

	m_TrainStepCounter++;
	if(m_TrainStepCounter % std::max(1, TrainEverySteps) != 0)
		return;

	for(int u = 0; u < std::max(1, UpdatesPerCall); u++)
		m_pAgent->TrainStep();
}

void CTasRLTrainer::BuildEvalTasks()
{
	m_vEvalTasks.clear();

	if(m_vSpawnPoints.empty() || m_vGoalPoints.empty())
		return;

	std::uniform_int_distribution<int> GoalPick(0, (int)m_vGoalPoints.size() - 1);
	std::uniform_int_distribution<int> SpawnPick(0, (int)m_vSpawnPoints.size() - 1);

	for(int Attempt = 0; Attempt < 1024 && (int)m_vEvalTasks.size() < std::max(1, m_Config.m_EvalTaskCount); Attempt++)
	{
		const vec2 Goal = m_vGoalPoints[(size_t)GoalPick(m_Rng)];
		if(!BuildDistanceField(Goal))
			continue;

		const vec2 StartPos = m_vSpawnPoints[(size_t)SpawnPick(m_Rng)];
		const float Dist = distance(StartPos, Goal);
		if(Dist < (float)m_Config.m_MinGoalDistance || Dist > (float)m_Config.m_MaxGoalDistance)
			continue;
		if(DistanceAtPos(StartPos) >= FIELD_INF)
			continue;

		CEvalTask Task;
		Task.m_Start = MakeStartState(StartPos);
		Task.m_Goal = Goal;
		m_vEvalTasks.push_back(Task);
	}
}

bool CTasRLTrainer::EnsureMapCacheBuilt()
{
	if(!m_Initialized)
		return false;
	if(m_MapCacheBuilt)
		return true;

	BuildMapCache();
	m_MapCacheBuilt = !m_vGoalPoints.empty() && !m_vSpawnPoints.empty();
	return m_MapCacheBuilt;
}

bool CTasRLTrainer::EnsureEvalTasksBuilt()
{
	if(!m_Initialized)
		return false;
	if(m_EvalTasksBuilt)
		return true;

	if(!m_Config.m_EvalEnabled)
	{
		m_EvalTasksBuilt = true;
		return true;
	}

	if(!EnsureMapCacheBuilt())
		return false;

	BuildEvalTasks();
	m_EvalTasksBuilt = true;
	return true;
}

void CTasRLTrainer::SelectPolicyContext(const vec2 &Pos, const vec2 &FinalGoal, vec2 &OutGoal, vec2 &OutWaypoint1, vec2 &OutWaypoint2, vec2 &OutPathDir) const
{
	if(m_vLastDebugPath.size() < 2)
	{
		OutGoal = FinalGoal;
		OutWaypoint1 = FinalGoal;
		OutWaypoint2 = FinalGoal;

		const vec2 ToGoal = FinalGoal - Pos;
		const float Len = length(ToGoal);
		OutPathDir = Len > 0.0001f ? ToGoal / Len : vec2(0.0f, 0.0f);
		return;
	}

	float Progress = 0.0f;
	float PathDist = 0.0f;
	vec2 PathDir(0.0f, 0.0f);

	if(!m_DebugPath.SamplePathMetrics(m_vLastDebugPath, Pos, Progress, PathDist, PathDir))
	{
		OutGoal = FinalGoal;
		OutWaypoint1 = FinalGoal;
		OutWaypoint2 = FinalGoal;

		const vec2 ToGoal = FinalGoal - Pos;
		const float Len = length(ToGoal);
		OutPathDir = Len > 0.0001f ? ToGoal / Len : vec2(0.0f, 0.0f);
		return;
	}

	const float FinalDist = distance(Pos, FinalGoal);

	float LookAhead = 96.0f;
	if(FinalDist > 1536.0f)
		LookAhead = 320.0f;
	else if(FinalDist > 768.0f)
		LookAhead = 256.0f;
	else if(FinalDist > 384.0f)
		LookAhead = 192.0f;
	else if(FinalDist > 160.0f)
		LookAhead = 128.0f;
	else if(FinalDist < 96.0f)
		LookAhead = 48.0f;

	auto SampleAt = [&](float Wanted) {
		float Accum = 0.0f;
		for(size_t i = 1; i < m_vLastDebugPath.size(); i++)
		{
			const vec2 A = m_vLastDebugPath[i - 1];
			const vec2 B = m_vLastDebugPath[i];
			const vec2 AB = B - A;
			const float Len = length(AB);
			if(Len <= 0.001f)
				continue;

			if(Accum + Len >= Wanted)
			{
				const float T = std::clamp((Wanted - Accum) / Len, 0.0f, 1.0f);
				return A + AB * T;
			}

			Accum += Len;
		}
		return FinalGoal;
	};

	OutGoal = FinalDist <= std::max(48.0f, m_Config.m_GoalRadius * 2.0f) ? FinalGoal : SampleAt(Progress + LookAhead);
	OutWaypoint1 = SampleAt(Progress + LookAhead * 2.0f);
	OutWaypoint2 = SampleAt(Progress + LookAhead * 3.0f);

	if(length(PathDir) > 0.0001f)
		OutPathDir = normalize(PathDir);
	else
	{
		const vec2 ToGoal = OutGoal - Pos;
		const float Len = length(ToGoal);
		OutPathDir = Len > 0.0001f ? ToGoal / Len : vec2(0.0f, 0.0f);
	}
}

void CTasRLTrainer::SetTeacher(CTasPathfinder *pTeacher)
{
	m_pTeacher = pTeacher;
}

bool CTasRLTrainer::IsInitialized() const
{
	return m_Initialized;
}

bool CTasRLTrainer::SubCellInBounds(int X, int Y) const
{
	return X >= 0 && X < m_SubWidth && Y >= 0 && Y < m_SubHeight;
}

int CTasRLTrainer::SubCellIndex(int X, int Y) const
{
	return Y * m_SubWidth + X;
}

vec2 CTasRLTrainer::SubCellCenter(int X, int Y) const
{
	const float Size = 32.0f / (float)std::max(1, m_Config.m_SubDiv);
	return vec2(X * Size + Size * 0.5f, Y * Size + Size * 0.5f);
}

bool CTasRLTrainer::SubCellSafe(int X, int Y) const
{
	if(!SubCellInBounds(X, Y))
		return false;
	const int Index = SubCellIndex(X, Y);
	return Index >= 0 && Index < (int)m_vSubPassable.size() && m_vSubPassable[Index] != 0;
}

bool CTasRLTrainer::SubCellGrounded(int X, int Y) const
{
	if(!SubCellInBounds(X, Y))
		return false;
	const int Index = SubCellIndex(X, Y);
	return Index >= 0 && Index < (int)m_vSubGrounded.size() && m_vSubGrounded[Index] != 0;
}

bool CTasRLTrainer::SubCellFinish(int X, int Y) const
{
	if(!SubCellInBounds(X, Y))
		return false;
	const int Index = SubCellIndex(X, Y);
	return Index >= 0 && Index < (int)m_vSubFinish.size() && m_vSubFinish[Index] != 0;
}

void CTasRLTrainer::CollectTouchedIndices(const vec2 &Pos, int (&aIndices)[5]) const
{
	for(int i = 0; i < 5; i++)
		aIndices[i] = -1;

	if(!m_pCollision)
		return;

	const float Hs = CCharacterCore::PhysicalSize() / 2.0f;

	aIndices[0] = m_pCollision->GetPureMapIndex(Pos);
	aIndices[1] = m_pCollision->GetPureMapIndex(vec2(Pos.x - Hs, Pos.y));
	aIndices[2] = m_pCollision->GetPureMapIndex(vec2(Pos.x + Hs, Pos.y));
	aIndices[3] = m_pCollision->GetPureMapIndex(vec2(Pos.x, Pos.y - Hs));
	aIndices[4] = m_pCollision->GetPureMapIndex(vec2(Pos.x, Pos.y + Hs));
}

bool CTasRLTrainer::MapIndexDeath(int Index) const
{
	if(!m_pCollision || Index < 0)
		return false;

	const int Tile = m_pCollision->GetTileIndex(Index);
	const int Front = m_pCollision->GetFrontTileIndex(Index);
	return Tile == TILE_DEATH || Front == TILE_DEATH;
}

bool CTasRLTrainer::MapIndexFreeze(int Index) const
{
	if(!m_pCollision || Index < 0)
		return false;

	const int Tile = m_pCollision->GetTileIndex(Index);
	const int Front = m_pCollision->GetFrontTileIndex(Index);

	return Tile == TILE_FREEZE || Front == TILE_FREEZE ||
	       Tile == TILE_DFREEZE || Front == TILE_DFREEZE ||
	       Tile == TILE_LFREEZE || Front == TILE_LFREEZE;
}

bool CTasRLTrainer::MapIndexFinish(int Index) const
{
	if(!m_pCollision || Index < 0)
		return false;

	const int Tile = m_pCollision->GetTileIndex(Index);
	const int Front = m_pCollision->GetFrontTileIndex(Index);
	return Tile == TILE_FINISH || Front == TILE_FINISH;
}

bool CTasRLTrainer::IsPosInDeath(const vec2 &Pos) const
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

bool CTasRLTrainer::IsPosInFreeze(const vec2 &Pos) const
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

bool CTasRLTrainer::IsPosInFinish(const vec2 &Pos) const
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

bool CTasRLTrainer::IsPosSafe(const vec2 &Pos) const
{
	if(!m_pCollision)
		return false;

	if(m_pCollision->TestBox(Pos, CCharacterCore::PhysicalSizeVec2()))
		return false;

	return !IsPosInDeath(Pos) && !IsPosInFreeze(Pos);
}

bool CTasRLTrainer::IsGroundedPos(const vec2 &Pos) const
{
	if(!m_pCollision)
		return false;

	const float Hs = CCharacterCore::PhysicalSize() / 2.0f;
	return m_pCollision->CheckPoint(Pos.x + Hs, Pos.y + Hs + 5.0f) ||
	       m_pCollision->CheckPoint(Pos.x - Hs, Pos.y + Hs + 5.0f);
}

bool CTasRLTrainer::FrozenState(const CTasState &State) const
{
	return State.m_DeepFrozen || State.m_LiveFrozen || (State.m_IsInFreeze && State.m_FreezeTime > 0);
}

void CTasRLTrainer::BuildMapCache()
{
	const size_t SubSize = (size_t)m_SubWidth * (size_t)m_SubHeight;
	m_vSubPassable.assign(SubSize, 0);
	m_vSubGrounded.assign(SubSize, 0);
	m_vSubFinish.assign(SubSize, 0);
	m_vSubDistance.assign(SubSize, FIELD_INF);

	for(int sy = 0; sy < m_SubHeight; sy++)
	{
		for(int sx = 0; sx < m_SubWidth; sx++)
		{
			const int Index = SubCellIndex(sx, sy);
			const vec2 Pos = SubCellCenter(sx, sy);

			const bool Safe = IsPosSafe(Pos);
			const bool Grounded = Safe && IsGroundedPos(Pos);
			const bool Finish = IsPosInFinish(Pos);

			m_vSubPassable[Index] = Safe ? 1 : 0;
			m_vSubGrounded[Index] = Grounded ? 1 : 0;
			m_vSubFinish[Index] = Finish ? 1 : 0;
		}
	}

	m_vSpawnPoints.clear();
	m_vGoalPoints.clear();

	for(int y = 0; y < m_Height; y++)
	{
		for(int x = 0; x < m_Width; x++)
		{
			const vec2 Pos(x * 32.0f + 16.0f, y * 32.0f + 16.0f);
			if(!IsPosSafe(Pos))
				continue;

			m_vGoalPoints.push_back(Pos);
			if(IsGroundedPos(Pos))
				m_vSpawnPoints.push_back(Pos);
		}
	}

	if(m_vSpawnPoints.empty())
		m_vSpawnPoints = m_vGoalPoints;
}

vec2 CTasRLTrainer::FindNearestSafeSubCell(const vec2 &Pos, int MaxRadiusTiles) const
{
	if(m_SubWidth <= 0 || m_SubHeight <= 0)
		return vec2(-1.0f, -1.0f);

	const float Size = 32.0f / (float)std::max(1, m_Config.m_SubDiv);
	const int CX = std::clamp((int)(Pos.x / Size), 0, m_SubWidth - 1);
	const int CY = std::clamp((int)(Pos.y / Size), 0, m_SubHeight - 1);

	if(SubCellSafe(CX, CY))
		return SubCellCenter(CX, CY);

	const int MaxRadius = std::max(1, MaxRadiusTiles * std::max(1, m_Config.m_SubDiv));
	float BestDist = std::numeric_limits<float>::infinity();
	vec2 Best(-1.0f, -1.0f);

	for(int Radius = 1; Radius <= MaxRadius; Radius++)
	{
		for(int DY = -Radius; DY <= Radius; DY++)
		{
			for(int DX = -Radius; DX <= Radius; DX++)
			{
				if(std::abs(DX) != Radius && std::abs(DY) != Radius)
					continue;

				const int NX = CX + DX;
				const int NY = CY + DY;
				if(!SubCellSafe(NX, NY))
					continue;

				const vec2 Candidate = SubCellCenter(NX, NY);
				const float Dist = distance(Candidate, Pos);
				if(Dist < BestDist)
				{
					BestDist = Dist;
					Best = Candidate;
				}
			}
		}
	}

	return Best;
}

void CTasRLTrainer::CollectGoalSubCells(const vec2 &Goal, std::vector<int> &vGoals) const
{
	vGoals.clear();

	if(m_SubWidth <= 0 || m_SubHeight <= 0)
		return;

	if(IsPosInFinish(Goal))
	{
		for(int sy = 0; sy < m_SubHeight; sy++)
		{
			for(int sx = 0; sx < m_SubWidth; sx++)
			{
				if(SubCellSafe(sx, sy) && SubCellFinish(sx, sy))
					vGoals.push_back(SubCellIndex(sx, sy));
			}
		}
		if(!vGoals.empty())
			return;
	}

	const vec2 Base = FindNearestSafeSubCell(Goal, 8);
	if(Base.x < 0.0f || Base.y < 0.0f)
		return;

	const float Size = 32.0f / (float)std::max(1, m_Config.m_SubDiv);
	const int BX = std::clamp((int)(Base.x / Size), 0, m_SubWidth - 1);
	const int BY = std::clamp((int)(Base.y / Size), 0, m_SubHeight - 1);

	struct CGoalCand
	{
		float m_Score;
		int m_Index;
	};

	std::vector<CGoalCand> vCand;
	vCand.reserve(64);

	for(int DY = -3; DY <= 3; DY++)
	{
		for(int DX = -3; DX <= 3; DX++)
		{
			const int NX = BX + DX;
			const int NY = BY + DY;
			if(!SubCellSafe(NX, NY))
				continue;

			const vec2 P = SubCellCenter(NX, NY);
			float Score = distance(P, Goal);
			if(SubCellGrounded(NX, NY))
				Score -= 1.0f;
			vCand.push_back({Score, SubCellIndex(NX, NY)});
		}
	}

	std::sort(vCand.begin(), vCand.end(), [](const CGoalCand &A, const CGoalCand &B) {
		if(A.m_Score != B.m_Score)
			return A.m_Score < B.m_Score;
		return A.m_Index < B.m_Index;
	});

	for(size_t i = 0; i < vCand.size() && i < 6; i++)
		vGoals.push_back(vCand[i].m_Index);

	std::sort(vGoals.begin(), vGoals.end());
	vGoals.erase(std::unique(vGoals.begin(), vGoals.end()), vGoals.end());
}

int CTasRLTrainer::CurrentCurriculumMaxGoalDistance() const
{
	if(!m_Config.m_CurriculumEnabled)
		return m_Config.m_MaxGoalDistance;

	int StartMax = std::max(m_Config.m_MinGoalDistance, m_Config.m_CurriculumStartMaxGoalDistance);
	int Step = std::max(1, m_Config.m_CurriculumStepGoalDistance);
	int CurrentMax = StartMax + m_CurriculumStage * Step;
	return std::clamp(CurrentMax, m_Config.m_MinGoalDistance, m_Config.m_MaxGoalDistance);
}

void CTasRLTrainer::UpdateCurriculum(bool Success)
{
	if(!m_Config.m_CurriculumEnabled)
		return;

	m_CurriculumWindowEpisodes++;
	if(Success)
		m_CurriculumWindowSuccesses++;

	const int NeededEpisodes = std::max(1, m_Config.m_CurriculumAdvanceEpisodes);
	if(m_CurriculumWindowEpisodes < NeededEpisodes)
		return;

	const float SuccessRate = (float)m_CurriculumWindowSuccesses / (float)m_CurriculumWindowEpisodes;

	m_CurriculumWindowEpisodes = 0;
	m_CurriculumWindowSuccesses = 0;

	if(SuccessRate >= m_Config.m_CurriculumAdvanceSuccessRate &&
		CurrentCurriculumMaxGoalDistance() < m_Config.m_MaxGoalDistance)
	{
		m_CurriculumStage++;
	}
}

bool CTasRLTrainer::BuildDistanceField(const vec2 &Goal)
{
	if(m_SubWidth <= 0 || m_SubHeight <= 0 || m_vSubDistance.empty())
		return false;

	std::fill(m_vSubDistance.begin(), m_vSubDistance.end(), FIELD_INF);

	std::vector<int> vGoals;
	CollectGoalSubCells(Goal, vGoals);
	if(vGoals.empty())
		return false;

	using COpenNode = std::pair<int, int>;
	std::priority_queue<COpenNode, std::vector<COpenNode>, std::greater<COpenNode>> Open;

	for(int GoalIndex : vGoals)
	{
		if(GoalIndex < 0 || GoalIndex >= (int)m_vSubDistance.size())
			continue;
		m_vSubDistance[GoalIndex] = 0;
		Open.push({0, GoalIndex});
	}

	const int DirX[8] = {1, -1, 0, 0, 1, 1, -1, -1};
	const int DirY[8] = {0, 0, -1, 1, -1, 1, -1, 1};
	const int MoveCost[8] = {10, 10, 10, 10, 14, 14, 14, 14};

	while(!Open.empty())
	{
		const int CurDist = Open.top().first;
		const int CurIndex = Open.top().second;
		Open.pop();

		if(CurIndex < 0 || CurIndex >= (int)m_vSubDistance.size())
			continue;
		if(CurDist != m_vSubDistance[CurIndex])
			continue;

		const int X = CurIndex % m_SubWidth;
		const int Y = CurIndex / m_SubWidth;

		for(int i = 0; i < 8; i++)
		{
			const int NX = X + DirX[i];
			const int NY = Y + DirY[i];
			if(!SubCellSafe(NX, NY))
				continue;

			if(i >= 4)
			{
				if(!SubCellSafe(X, NY) || !SubCellSafe(NX, Y))
					continue;
			}

			int Step = MoveCost[i];

			if(DirY[i] < 0)
				Step += SubCellGrounded(NX, NY) ? 12 : 36;
			else if(DirY[i] > 0)
				Step += SubCellGrounded(NX, NY) ? 2 : 0;
			else if(!SubCellGrounded(NX, NY))
				Step += 4;

			if(SubCellGrounded(X, Y))
				Step = std::max(4, Step - 1);

			const int NIndex = SubCellIndex(NX, NY);
			const int ND = CurDist + Step;
			if(ND >= m_vSubDistance[NIndex])
				continue;

			m_vSubDistance[NIndex] = ND;
			Open.push({ND, NIndex});
		}
	}

	return true;
}

int CTasRLTrainer::DistanceAtPos(const vec2 &Pos) const
{
	if(m_SubWidth <= 0 || m_SubHeight <= 0 || m_vSubDistance.empty())
		return FIELD_INF;

	const float Size = 32.0f / (float)std::max(1, m_Config.m_SubDiv);
	const int SX = std::clamp((int)(Pos.x / Size), 0, m_SubWidth - 1);
	const int SY = std::clamp((int)(Pos.y / Size), 0, m_SubHeight - 1);

	int Best = FIELD_INF;

	for(int Radius = 0; Radius <= 2; Radius++)
	{
		for(int DY = -Radius; DY <= Radius; DY++)
		{
			for(int DX = -Radius; DX <= Radius; DX++)
			{
				const int NX = SX + DX;
				const int NY = SY + DY;
				if(!SubCellInBounds(NX, NY))
					continue;

				const int Index = SubCellIndex(NX, NY);
				if(Index < 0 || Index >= (int)m_vSubDistance.size())
					continue;

				Best = std::min(Best, m_vSubDistance[Index]);
			}
		}
	}

	return Best;
}

vec2 CTasRLTrainer::SelectPolicyGoal(const vec2 &Pos, const vec2 &FinalGoal) const
{
	if(m_vLastDebugPath.size() < 2)
		return FinalGoal;

	float Progress = 0.0f;
	float PathDist = 0.0f;
	vec2 PathDir(0.0f, 0.0f);

	if(!m_DebugPath.SamplePathMetrics(m_vLastDebugPath, Pos, Progress, PathDist, PathDir))
		return FinalGoal;

	const float FinalDist = distance(Pos, FinalGoal);
	if(FinalDist <= std::max(48.0f, m_Config.m_GoalRadius * 2.0f))
		return FinalGoal;

	float LookAhead = 96.0f;
	if(FinalDist > 1536.0f)
		LookAhead = 320.0f;
	else if(FinalDist > 768.0f)
		LookAhead = 256.0f;
	else if(FinalDist > 384.0f)
		LookAhead = 192.0f;
	else if(FinalDist > 160.0f)
		LookAhead = 128.0f;
	else if(FinalDist < 96.0f)
		LookAhead = 48.0f;

	const float Wanted = Progress + LookAhead;

	float Accum = 0.0f;
	for(size_t i = 1; i < m_vLastDebugPath.size(); i++)
	{
		const vec2 A = m_vLastDebugPath[i - 1];
		const vec2 B = m_vLastDebugPath[i];
		const vec2 AB = B - A;
		const float Len = length(AB);
		if(Len <= 0.001f)
			continue;

		if(Accum + Len >= Wanted)
		{
			const float T = std::clamp((Wanted - Accum) / Len, 0.0f, 1.0f);
			return A + AB * T;
		}

		Accum += Len;
	}

	return FinalGoal;
}

CTasState CTasRLTrainer::MakeStartState(const vec2 &Pos) const
{
	CTasState State;
	State.m_Pos = Pos;
	State.m_Vel = vec2(0.0f, 0.0f);
	State.m_HookPos = Pos;
	State.m_HookState = HOOK_IDLE;
	State.m_HookTick = 0;
	State.m_NewHook = false;
	State.m_IsInFreeze = false;
	State.m_DeepFrozen = false;
	State.m_LiveFrozen = false;
	State.m_FreezeTime = 0;
	State.m_Alive = true;
	State.m_Grounded = m_pSimulator ? m_pSimulator->IsGrounded(State) : false;
	return State;
}

bool CTasRLTrainer::SampleRandomTask(CTasState &OutStart, vec2 &OutGoal)
{
	if(!EnsureMapCacheBuilt())
		return false;
	if(m_vSpawnPoints.empty() || m_vGoalPoints.empty())
		return false;

	const int MaxGoalDistance = CurrentCurriculumMaxGoalDistance();

	std::uniform_int_distribution<int> GoalPick(0, (int)m_vGoalPoints.size() - 1);
	std::uniform_int_distribution<int> SpawnPick(0, (int)m_vSpawnPoints.size() - 1);

	for(int GoalAttempt = 0; GoalAttempt < 64; GoalAttempt++)
	{
		const vec2 Goal = m_vGoalPoints[(size_t)GoalPick(m_Rng)];
		if(!BuildDistanceField(Goal))
			continue;

		for(int SpawnAttempt = 0; SpawnAttempt < 16; SpawnAttempt++)
		{
			const vec2 StartPos = m_vSpawnPoints[(size_t)SpawnPick(m_Rng)];
			const float Dist = distance(StartPos, Goal);

			if(Dist < (float)m_Config.m_MinGoalDistance || Dist > (float)MaxGoalDistance)
				continue;

			const int Field = DistanceAtPos(StartPos);
			if(Field >= FIELD_INF)
				continue;

			OutStart = MakeStartState(StartPos);
			OutGoal = Goal;
			return true;
		}
	}

	return false;
}

float CTasRLTrainer::ComputeTransitionPenaltyFromStates(const std::vector<CTasState> &vStates) const
{
	if(vStates.empty())
		return 0.0f;

	bool TouchedFreeze = false;
	bool TouchedDeepFreeze = false;
	bool TouchedLiveFreeze = false;
	bool Died = false;

	for(const auto &State : vStates)
	{
		if(!State.m_Alive)
			Died = true;
		if(State.m_IsInFreeze && State.m_FreezeTime > 0)
			TouchedFreeze = true;
		if(State.m_DeepFrozen)
			TouchedDeepFreeze = true;
		if(State.m_LiveFrozen)
			TouchedLiveFreeze = true;
	}

	float Penalty = 0.0f;

	if(TouchedFreeze)
		Penalty -= m_Config.m_FreezePenalty * 0.35f;
	if(TouchedDeepFreeze || TouchedLiveFreeze)
		Penalty -= m_Config.m_FreezePenalty;
	if(Died)
		Penalty -= m_Config.m_DeathPenalty;

	return Penalty;
}

bool CTasRLTrainer::GoalReached(const CTasState &State, const vec2 &Goal) const
{
	if(!State.m_Alive)
		return false;

	if(IsPosInFinish(Goal))
		return IsPosInFinish(State.m_Pos);

	const float Dist = distance(State.m_Pos, Goal);
	const float Speed = length(State.m_Vel);

	if(Dist <= m_Config.m_GoalRadius && Speed <= 2.0f)
		return true;
	if(Dist <= m_Config.m_GoalRadius * 0.75f && Speed <= 0.75f)
		return true;
	if(Dist <= 10.0f && Speed <= 0.10f && State.m_Grounded)
		return true;

	return false;
}

bool CTasRLTrainer::HasProgress(const CTasState &Before, const CTasState &After, const vec2 &Goal, const std::vector<vec2> *pPath) const
{
	if(GoalReached(After, Goal))
		return true;

	const float BeforeDist = distance(Before.m_Pos, Goal);
	const float AfterDist = distance(After.m_Pos, Goal);

	if(AfterDist + 8.0f < BeforeDist)
		return true;

	const std::vector<vec2> *pUsePath = nullptr;
	if(pPath && !pPath->empty())
		pUsePath = pPath;
	else if(!m_vLastDebugPath.empty())
		pUsePath = &m_vLastDebugPath;

	if(pUsePath)
	{
		const float PathScore = m_DebugPath.ScorePathFollow(*pUsePath, Before.m_Pos, After.m_Pos);
		if(PathScore > 0.1f)
			return true;
		if(distance(Before.m_Pos, After.m_Pos) > 24.0f && PathScore >= 0.0f)
			return true;
	}
	else
	{
		const int BeforeField = DistanceAtPos(Before.m_Pos);
		const int AfterField = DistanceAtPos(After.m_Pos);

		if(BeforeField >= FIELD_INF && AfterField < FIELD_INF)
			return true;
		if(BeforeField < FIELD_INF && AfterField < FIELD_INF && AfterField + 8 < BeforeField)
			return true;
		if(distance(Before.m_Pos, After.m_Pos) > 24.0f && AfterField <= BeforeField + 8)
			return true;
	}

	return false;
}

float CTasRLTrainer::ComputeReward(const CTasState &Before, const CTasState &After, const vec2 &Goal, int TicksUsed, bool Done, bool Success, const std::vector<vec2> *pPath) const
{
	float Reward = 0.0f;

	const float BeforeDist = distance(Before.m_Pos, Goal);
	const float AfterDist = distance(After.m_Pos, Goal);
	const float MoveDist = distance(Before.m_Pos, After.m_Pos);
	const float EndSpeed = length(After.m_Vel);

	const std::vector<vec2> *pUsePath = nullptr;
	if(pPath && !pPath->empty())
		pUsePath = pPath;
	else if(!m_vLastDebugPath.empty())
		pUsePath = &m_vLastDebugPath;

	if(!pUsePath)
	{
		const int BeforeField = DistanceAtPos(Before.m_Pos);
		const int AfterField = DistanceAtPos(After.m_Pos);

		if(BeforeField < FIELD_INF && AfterField < FIELD_INF)
			Reward += (float)(BeforeField - AfterField) * m_Config.m_FieldProgressReward;
	}

	Reward += (BeforeDist - AfterDist) * m_Config.m_DistProgressReward;
	Reward -= (float)std::max(1, TicksUsed) * m_Config.m_TimePenalty;

	if(pUsePath)
		Reward += m_DebugPath.ScorePathFollow(*pUsePath, Before.m_Pos, After.m_Pos) * m_Config.m_PathProgressReward;

	const bool Progress = HasProgress(Before, After, Goal, pPath);
	const bool FarFromGoal = AfterDist > m_Config.m_GoalRadius * 1.25f;

	if(!Success && FarFromGoal)
	{
		if(!Progress)
			Reward -= m_Config.m_NoProgressPenalty;

		if(MoveDist < 2.0f && EndSpeed < 0.5f)
			Reward -= m_Config.m_IdlePenalty;
	}

	if(After.m_DeepFrozen || After.m_LiveFrozen)
		Reward -= m_Config.m_FreezePenalty;

	if(After.m_IsInFreeze && After.m_FreezeTime > 0)
		Reward -= m_Config.m_FreezePenalty * 0.8f;

	if(!After.m_Alive)
		Reward -= m_Config.m_DeathPenalty;

	if(Success)
		Reward += m_Config.m_GoalReward;

	if(Done && !Success && MoveDist < 8.0f)
		Reward -= m_Config.m_StallPenalty;

	return Reward;
}

bool CTasRLTrainer::ChooseMacro(const CTasState &State, const vec2 &Goal, bool Explore, CTasRLMacroAction &OutMacro, vec2 PathDir, vec2 Waypoint1, vec2 Waypoint2)
{
	if(!m_pAgent)
		return false;

	std::vector<CTasRLMacroAction> vCandidates;
	m_pAgent->BuildMacroActions(State, Goal, vCandidates);
	if(vCandidates.empty())
		return false;

	return m_pAgent->SelectMacro(State, Goal, vCandidates, OutMacro, Explore, PathDir, Waypoint1, Waypoint2);
}

bool CTasRLTrainer::RunEvalTask(const CTasState &Start, const vec2 &Goal, CTasRLEpisodeResult &OutEpisode)
{
	if(!m_pAgent)
		return false;

	OutEpisode = CTasRLEpisodeResult();
	OutEpisode.m_StartState = Start;
	OutEpisode.m_Goal = Goal;

	CTasState Cur = Start;
	int StallSteps = 0;

	m_vLastDebugPath.clear();
	m_DebugPath.BuildPath(Cur.m_Pos, Goal, m_vLastDebugPath);

	vec2 PolicyGoal, Waypoint1, Waypoint2, PathDir;
	SelectPolicyContext(Cur.m_Pos, Goal, PolicyGoal, Waypoint1, Waypoint2, PathDir);

	for(int StepIndex = 0; StepIndex < m_Config.m_MaxDecisionSteps; StepIndex++)
	{
		if(GoalReached(Cur, Goal))
		{
			OutEpisode.m_Success = true;
			break;
		}

		if(GoalReached(Cur, PolicyGoal))
		{
			m_vLastDebugPath.clear();
			m_DebugPath.BuildPath(Cur.m_Pos, Goal, m_vLastDebugPath);
			SelectPolicyContext(Cur.m_Pos, Goal, PolicyGoal, Waypoint1, Waypoint2, PathDir);
		}

		CTasRLMacroAction Macro;
		if(!ChooseMacro(Cur, PolicyGoal, false, Macro, PathDir, Waypoint1, Waypoint2))
			break;

		CTasRLEpisodeStep Step;
		Step.m_State = Cur;
		Step.m_Macro = Macro;
		Step.m_Goal = PolicyGoal;

		CTasState NextState;
		m_pAgent->SimulateMacro(*m_pSimulator, Cur, Macro, NextState, &Step.m_vActions, &Step.m_vStates);
		Step.m_NextState = NextState;
		Step.m_TicksUsed = std::max(1, (int)Step.m_vActions.size());

		const bool LocalSuccess = GoalReached(NextState, PolicyGoal);
		const bool FinalSuccess = GoalReached(NextState, Goal);
		const bool Progress = HasProgress(Cur, NextState, PolicyGoal, &m_vLastDebugPath);

		if(!Progress)
			StallSteps++;
		else
			StallSteps = 0;

		Step.m_Success = LocalSuccess || FinalSuccess;
		Step.m_Done = Step.m_Success || !NextState.m_Alive || FrozenState(NextState) || StallSteps >= m_Config.m_MaxStallSteps;
		Step.m_Reward = ComputeReward(Cur, NextState, PolicyGoal, Step.m_TicksUsed, Step.m_Done, Step.m_Success, &m_vLastDebugPath);
		Step.m_Reward += ComputeTransitionPenaltyFromStates(Step.m_vStates);

		OutEpisode.m_vSteps.push_back(Step);
		OutEpisode.m_TotalReward += Step.m_Reward;
		OutEpisode.m_DecisionSteps++;
		OutEpisode.m_TotalTicks += Step.m_TicksUsed;

		Cur = NextState;
		OutEpisode.m_EndState = Cur;

		if(FinalSuccess)
		{
			OutEpisode.m_Success = true;
			break;
		}
		if(!Cur.m_Alive)
		{
			OutEpisode.m_Dead = true;
			break;
		}
		if(FrozenState(Cur) || StallSteps >= m_Config.m_MaxStallSteps)
			break;

		if(LocalSuccess)
		{
			m_vLastDebugPath.clear();
			m_DebugPath.BuildPath(Cur.m_Pos, Goal, m_vLastDebugPath);
		}

		SelectPolicyContext(Cur.m_Pos, Goal, PolicyGoal, Waypoint1, Waypoint2, PathDir);
	}

	return true;
}

vec2 CTasRLTrainer::SelectPolicyPathDir(const vec2 &Pos, const vec2 &FinalGoal) const
{
	float Progress = 0.0f;
	float Dist = 0.0f;
	vec2 Dir(0.0f, 0.0f);

	if(m_vLastDebugPath.size() >= 2 && m_DebugPath.SamplePathMetrics(m_vLastDebugPath, Pos, Progress, Dist, Dir))
	{
		const float Len = length(Dir);
		if(Len > 0.0001f)
			return Dir / Len;
	}

	const vec2 ToGoal = FinalGoal - Pos;
	const float ToGoalLen = length(ToGoal);
	if(ToGoalLen > 0.0001f)
		return ToGoal / ToGoalLen;

	return vec2(0.0f, 0.0f);
}

void CTasRLTrainer::ApplyHindsight(const CTasRLEpisodeResult &Episode)
{
	if(!m_pAgent || m_Config.m_HindsightGoals <= 0 || Episode.m_vSteps.size() < 2)
		return;

	for(size_t i = 0; i < Episode.m_vSteps.size(); i++)
	{
		const CTasRLEpisodeStep &Step = Episode.m_vSteps[i];
		if(!Step.m_State.m_Alive)
			continue;

		const size_t Remaining = Episode.m_vSteps.size() - i - 1;
		if(Remaining == 0)
			break;

		std::uniform_int_distribution<int> OffsetPick(1, (int)Remaining);

		for(int k = 0; k < m_Config.m_HindsightGoals; k++)
		{
			const size_t FutureIndex = i + (size_t)OffsetPick(m_Rng);
			const vec2 NewGoal = Episode.m_vSteps[FutureIndex].m_NextState.m_Pos;

			std::vector<vec2> vHindsightPath;
			m_DebugPath.BuildPath(Step.m_State.m_Pos, NewGoal, vHindsightPath);

			vec2 PathDir(0.0f, 0.0f);
			vec2 NextPathDir(0.0f, 0.0f);
			float Progress = 0.0f;
			float Dist = 0.0f;

			if(m_DebugPath.SamplePathMetrics(vHindsightPath, Step.m_State.m_Pos, Progress, Dist, PathDir))
			{
				const float Len = length(PathDir);
				if(Len > 0.0001f)
					PathDir = PathDir / Len;
			}

			if(m_DebugPath.SamplePathMetrics(vHindsightPath, Step.m_NextState.m_Pos, Progress, Dist, NextPathDir))
			{
				const float Len = length(NextPathDir);
				if(Len > 0.0001f)
					NextPathDir = NextPathDir / Len;
			}

			const bool Success = GoalReached(Step.m_NextState, NewGoal);
			const bool Done = Success || !Step.m_NextState.m_Alive || FrozenState(Step.m_NextState);
			const float Reward = ComputeReward(Step.m_State, Step.m_NextState, NewGoal, Step.m_TicksUsed, Done, Success, &vHindsightPath);

			m_pAgent->Remember(
				Step.m_State,
				NewGoal,
				Step.m_Macro,
				Reward,
				Step.m_NextState,
				Done,
				PathDir,
				NewGoal,
				NextPathDir,
				NewGoal,
				NewGoal,
				NewGoal,
				NewGoal);
		}
	}
}

bool CTasRLTrainer::MatchTeacherMacro(
	const CTasState &State,
	const vec2 &Goal,
	const std::vector<CTasState> &vTeacherStates,
	int TeacherTick,
	CTasRLMacroAction &OutMacro,
	CTasState &OutNextState,
	int &OutConsumedTicks,
	std::vector<CTasAction> *pOutActions,
	std::vector<CTasState> *pOutStates)
{
	OutConsumedTicks = 0;

	if(pOutActions)
		pOutActions->clear();
	if(pOutStates)
		pOutStates->clear();

	if(!m_pAgent || !m_pSimulator)
		return false;
	if(TeacherTick < 0 || TeacherTick >= (int)vTeacherStates.size())
		return false;

	std::vector<CTasRLMacroAction> vCandidates;
	m_pAgent->BuildMacroActions(State, Goal, vCandidates);
	if(vCandidates.empty())
		return false;

	auto HookClass = [](const CTasState &S) {
		if(S.m_HookState == HOOK_GRABBED)
			return 2;
		if(S.m_HookState == HOOK_FLYING)
			return 1;
		return 0;
	};

	bool Found = false;
	float BestScore = std::numeric_limits<float>::infinity();

	CTasRLMacroAction BestMacro;
	CTasState BestNextState;
	int BestConsumedTicks = 0;
	std::vector<CTasAction> vBestActions;
	std::vector<CTasState> vBestStates;

	for(const auto &Cand : vCandidates)
	{
		CTasState NextState;
		std::vector<CTasAction> vSimActions;
		std::vector<CTasState> vSimStates;

		m_pAgent->SimulateMacro(*m_pSimulator, State, Cand, NextState, &vSimActions, &vSimStates);

		if(vSimStates.empty())
			continue;
		if(!NextState.m_Alive || FrozenState(NextState))
			continue;

		const int CompareTicks = (int)vSimStates.size();
		if(TeacherTick + CompareTicks > (int)vTeacherStates.size())
			continue;

		float Score = 0.0f;

		for(int i = 0; i < CompareTicks; i++)
		{
			const CTasState &A = vSimStates[i];
			const CTasState &B = vTeacherStates[TeacherTick + i];

			Score += distance(A.m_Pos, B.m_Pos) * 1.0f;
			Score += distance(A.m_Vel, B.m_Vel) * 4.0f;

			if(A.m_Grounded != B.m_Grounded)
				Score += 6.0f;
			if(HookClass(A) != HookClass(B))
				Score += 4.0f;
		}

		Score /= (float)CompareTicks;

		const CTasState &TeacherEnd = vTeacherStates[TeacherTick + CompareTicks - 1];
		Score += distance(NextState.m_Pos, TeacherEnd.m_Pos) * 0.5f;
		Score += distance(NextState.m_Vel, TeacherEnd.m_Vel) * 2.0f;

		if(GoalReached(TeacherEnd, Goal) && !GoalReached(NextState, Goal))
			Score += 12.0f;

		if(Score < BestScore)
		{
			BestScore = Score;
			BestMacro = Cand;
			BestNextState = NextState;
			BestConsumedTicks = CompareTicks;
			vBestActions = std::move(vSimActions);
			vBestStates = std::move(vSimStates);
			Found = true;
		}
	}

	if(!Found)
		return false;
	if(BestScore > m_Config.m_TeacherMatchMaxError)
		return false;

	OutMacro = BestMacro;
	OutNextState = BestNextState;
	OutConsumedTicks = BestConsumedTicks;

	if(pOutActions)
		*pOutActions = std::move(vBestActions);
	if(pOutStates)
		*pOutStates = std::move(vBestStates);

	return true;
}

bool CTasRLTrainer::RunTeacherEpisode(CTasRLEpisodeResult &OutEpisode)
{
	if(!m_pAgent)
		return false;

	OutEpisode = CTasRLEpisodeResult();

	if(!m_Initialized || !m_pTeacher || !m_pAgent || !m_pSimulator)
		return false;

	CTasState Start;
	vec2 Goal;
	if(!SampleRandomTask(Start, Goal))
		return false;

	std::vector<CTasAction> vTeacherActions;
	std::vector<CTasState> vTeacherStates;
	std::vector<vec2> vTeacherGridPath;

	if(!m_pTeacher->FindPath(Start, Goal, vTeacherActions, vTeacherStates, vTeacherGridPath))
		return false;
	if(vTeacherStates.empty())
		return false;

	OutEpisode.m_StartState = Start;
	OutEpisode.m_Goal = Goal;

	CTasState Cur = Start;
	int TeacherTick = 0;
	int StallSteps = 0;

	m_vLastDebugPath.clear();
	m_DebugPath.BuildPath(Cur.m_Pos, Goal, m_vLastDebugPath);

	vec2 PolicyGoal, Waypoint1, Waypoint2, PathDir;
	SelectPolicyContext(Cur.m_Pos, Goal, PolicyGoal, Waypoint1, Waypoint2, PathDir);

	for(int StepIndex = 0; StepIndex < m_Config.m_MaxDecisionSteps; StepIndex++)
	{
		if(GoalReached(Cur, Goal))
		{
			OutEpisode.m_Success = true;
			break;
		}

		if(TeacherTick >= (int)vTeacherStates.size())
			break;

		if(GoalReached(Cur, PolicyGoal))
		{
			m_vLastDebugPath.clear();
			m_DebugPath.BuildPath(Cur.m_Pos, Goal, m_vLastDebugPath);
			SelectPolicyContext(Cur.m_Pos, Goal, PolicyGoal, Waypoint1, Waypoint2, PathDir);
		}

		CTasRLEpisodeStep Step;
		Step.m_State = Cur;
		Step.m_Goal = PolicyGoal;

		int ConsumedTicks = 0;
		if(!MatchTeacherMacro(
			   Cur,
			   PolicyGoal,
			   vTeacherStates,
			   TeacherTick,
			   Step.m_Macro,
			   Step.m_NextState,
			   ConsumedTicks,
			   &Step.m_vActions,
			   &Step.m_vStates))
		{
			break;
		}

		if(ConsumedTicks <= 0 || Step.m_vStates.empty())
			break;

		Step.m_TicksUsed = std::max(1, (int)Step.m_vActions.size());

		const bool LocalSuccess = GoalReached(Step.m_NextState, PolicyGoal);
		const bool FinalSuccess = GoalReached(Step.m_NextState, Goal);
		bool TransitionDone = LocalSuccess || FinalSuccess || !Step.m_NextState.m_Alive || FrozenState(Step.m_NextState);

		const bool Progress = HasProgress(Cur, Step.m_NextState, PolicyGoal, &m_vLastDebugPath);
		if(!Progress)
			StallSteps++;
		else
			StallSteps = 0;

		const bool EpisodeStalled = StallSteps >= m_Config.m_MaxStallSteps;
		if(EpisodeStalled)
			TransitionDone = true;

		Step.m_Success = LocalSuccess || FinalSuccess;
		Step.m_Done = TransitionDone;
		Step.m_Reward = ComputeReward(Cur, Step.m_NextState, PolicyGoal, Step.m_TicksUsed, TransitionDone, Step.m_Success, &m_vLastDebugPath);

		if(TransitionDone && !Step.m_Success && !Progress)
			Step.m_Reward -= m_Config.m_StallPenalty;

		vec2 NextPolicyGoal = PolicyGoal;
		vec2 NextWaypoint1 = Waypoint1;
		vec2 NextWaypoint2 = Waypoint2;
		vec2 NextPathDir = PathDir;

		if(LocalSuccess)
		{
			std::vector<vec2> vNextPath;
			m_DebugPath.BuildPath(Step.m_NextState.m_Pos, Goal, vNextPath);
			const std::vector<vec2> OldPath = m_vLastDebugPath;
			m_vLastDebugPath = vNextPath;
			SelectPolicyContext(Step.m_NextState.m_Pos, Goal, NextPolicyGoal, NextWaypoint1, NextWaypoint2, NextPathDir);
			m_vLastDebugPath = OldPath;
		}
		else
		{
			SelectPolicyContext(Step.m_NextState.m_Pos, Goal, NextPolicyGoal, NextWaypoint1, NextWaypoint2, NextPathDir);
		}

		m_pAgent->Remember(
			Cur,
			PolicyGoal,
			Step.m_Macro,
			Step.m_Reward,
			Step.m_NextState,
			TransitionDone,
			PathDir,
			NextPolicyGoal,
			NextPathDir,
			Waypoint1,
			Waypoint2,
			NextWaypoint1,
			NextWaypoint2);

		MaybeTrainAgent(std::max(1, m_Config.m_TeacherTrainUpdatesPerStep), std::max(1, m_Config.m_TrainEverySteps));

		OutEpisode.m_vSteps.push_back(Step);
		OutEpisode.m_TotalReward += Step.m_Reward;
		OutEpisode.m_DecisionSteps++;
		OutEpisode.m_TotalTicks += Step.m_TicksUsed;

		Cur = Step.m_NextState;
		OutEpisode.m_EndState = Cur;

		TeacherTick += ConsumedTicks;

		if(FinalSuccess)
		{
			OutEpisode.m_Success = true;
			break;
		}
		if(!Cur.m_Alive)
		{
			OutEpisode.m_Dead = true;
			break;
		}
		if(FrozenState(Cur) || EpisodeStalled)
			break;

		if(LocalSuccess)
		{
			m_vLastDebugPath.clear();
			m_DebugPath.BuildPath(Cur.m_Pos, Goal, m_vLastDebugPath);
		}

		SelectPolicyContext(Cur.m_Pos, Goal, PolicyGoal, Waypoint1, Waypoint2, PathDir);
	}

	if(OutEpisode.m_DecisionSteps == 0)
		OutEpisode.m_EndState = Cur;

	ApplyHindsight(OutEpisode);
	return OutEpisode.m_DecisionSteps > 0;
}

bool CTasRLTrainer::RunEpisode(CTasRLEpisodeResult &OutEpisode, bool Explore)
{
	if(!m_pAgent)
		return false;

	OutEpisode = CTasRLEpisodeResult();

	if(!m_Initialized)
		return false;

	CTasState Start;
	vec2 Goal;
	if(!SampleRandomTask(Start, Goal))
		return false;

	OutEpisode.m_StartState = Start;
	OutEpisode.m_Goal = Goal;

	CTasState Cur = Start;
	int StallSteps = 0;

	m_vLastDebugPath.clear();
	m_DebugPath.BuildPath(Cur.m_Pos, Goal, m_vLastDebugPath);

	vec2 PolicyGoal, Waypoint1, Waypoint2, PathDir;
	SelectPolicyContext(Cur.m_Pos, Goal, PolicyGoal, Waypoint1, Waypoint2, PathDir);

	for(int StepIndex = 0; StepIndex < m_Config.m_MaxDecisionSteps; StepIndex++)
	{
		if(GoalReached(Cur, Goal))
		{
			OutEpisode.m_Success = true;
			break;
		}

		if(GoalReached(Cur, PolicyGoal))
		{
			m_vLastDebugPath.clear();
			m_DebugPath.BuildPath(Cur.m_Pos, Goal, m_vLastDebugPath);
			SelectPolicyContext(Cur.m_Pos, Goal, PolicyGoal, Waypoint1, Waypoint2, PathDir);
		}

		CTasRLMacroAction Macro;
		if(!ChooseMacro(Cur, PolicyGoal, Explore, Macro, PathDir, Waypoint1, Waypoint2))
			break;

		CTasRLEpisodeStep Step;
		Step.m_State = Cur;
		Step.m_Macro = Macro;
		Step.m_Goal = PolicyGoal;

		CTasState NextState;
		m_pAgent->SimulateMacro(*m_pSimulator, Cur, Macro, NextState, &Step.m_vActions, &Step.m_vStates);

		Step.m_NextState = NextState;
		Step.m_TicksUsed = std::max(1, (int)Step.m_vActions.size());

		const bool LocalSuccess = GoalReached(NextState, PolicyGoal);
		const bool FinalSuccess = GoalReached(NextState, Goal);
		bool TransitionDone = LocalSuccess || FinalSuccess || !NextState.m_Alive || FrozenState(NextState);

		const bool Progress = HasProgress(Cur, NextState, PolicyGoal, &m_vLastDebugPath);
		if(!Progress)
			StallSteps++;
		else
			StallSteps = 0;

		const bool EpisodeStalled = StallSteps >= m_Config.m_MaxStallSteps;
		if(EpisodeStalled)
			TransitionDone = true;

		Step.m_Success = LocalSuccess || FinalSuccess;
		Step.m_Done = TransitionDone;
		Step.m_Reward = ComputeReward(Cur, NextState, PolicyGoal, Step.m_TicksUsed, TransitionDone, Step.m_Success, &m_vLastDebugPath);
		Step.m_Reward += ComputeTransitionPenaltyFromStates(Step.m_vStates);

		if(TransitionDone && !Step.m_Success && !Progress)
			Step.m_Reward -= m_Config.m_StallPenalty;

		vec2 NextPolicyGoal = PolicyGoal;
		vec2 NextWaypoint1 = Waypoint1;
		vec2 NextWaypoint2 = Waypoint2;
		vec2 NextPathDir = PathDir;

		if(LocalSuccess)
		{
			std::vector<vec2> vNextPath;
			m_DebugPath.BuildPath(NextState.m_Pos, Goal, vNextPath);
			const std::vector<vec2> OldPath = m_vLastDebugPath;
			m_vLastDebugPath = vNextPath;
			SelectPolicyContext(NextState.m_Pos, Goal, NextPolicyGoal, NextWaypoint1, NextWaypoint2, NextPathDir);
			m_vLastDebugPath = OldPath;
		}
		else
		{
			SelectPolicyContext(NextState.m_Pos, Goal, NextPolicyGoal, NextWaypoint1, NextWaypoint2, NextPathDir);
		}

		m_pAgent->Remember(
			Cur,
			PolicyGoal,
			Macro,
			Step.m_Reward,
			NextState,
			TransitionDone,
			PathDir,
			NextPolicyGoal,
			NextPathDir,
			Waypoint1,
			Waypoint2,
			NextWaypoint1,
			NextWaypoint2);

		MaybeTrainAgent(m_Config.m_TrainUpdatesPerStep, std::max(1, m_Config.m_TrainEverySteps));

		OutEpisode.m_vSteps.push_back(Step);
		OutEpisode.m_TotalReward += Step.m_Reward;
		OutEpisode.m_DecisionSteps++;
		OutEpisode.m_TotalTicks += Step.m_TicksUsed;

		Cur = NextState;
		OutEpisode.m_EndState = Cur;

		if(FinalSuccess)
		{
			OutEpisode.m_Success = true;
			break;
		}
		if(!Cur.m_Alive)
		{
			OutEpisode.m_Dead = true;
			break;
		}
		if(FrozenState(Cur) || EpisodeStalled)
			break;

		if(LocalSuccess)
		{
			m_vLastDebugPath.clear();
			m_DebugPath.BuildPath(Cur.m_Pos, Goal, m_vLastDebugPath);
		}

		SelectPolicyContext(Cur.m_Pos, Goal, PolicyGoal, Waypoint1, Waypoint2, PathDir);
	}

	if(OutEpisode.m_DecisionSteps == 0)
		OutEpisode.m_EndState = Cur;

	ApplyHindsight(OutEpisode);
	return true;
}

bool CTasRLTrainer::TrainEpisodes(int EpisodeCount, CTasRLTrainingStats &OutStats)
{
	OutStats = CTasRLTrainingStats();

	if(!m_Initialized || !m_pAgent || EpisodeCount <= 0)
		return false;

	if(m_Config.m_EvalEnabled)
		EnsureEvalTasksBuilt();

	float RewardSum = 0.0f;
	std::uniform_real_distribution<float> Prob01(0.0f, 1.0f);

	const int TargetEpisodes = EpisodeCount;
	const int MaxAttempts = std::max(TargetEpisodes * 8, TargetEpisodes + 32);

	for(int Attempt = 0; Attempt < MaxAttempts && OutStats.m_Episodes < TargetEpisodes; Attempt++)
	{
		CTasRLEpisodeResult Episode;
		bool UsedTeacher = false;

		const bool WantTeacher =
			m_pTeacher != nullptr &&
			Prob01(m_Rng) < m_Config.m_TeacherEpisodeProbability;

		bool Ok = false;
		if(WantTeacher)
		{
			Ok = RunTeacherEpisode(Episode);
			UsedTeacher = Ok;
		}

		if(!Ok)
		{
			Ok = RunEpisode(Episode, true);
			UsedTeacher = false;
		}

		if(!Ok)
			continue;

		UpdateCurriculum(Episode.m_Success);

		OutStats.m_Episodes++;
		if(Episode.m_Success)
			OutStats.m_Successes++;
		OutStats.m_TotalDecisionSteps += Episode.m_DecisionSteps;
		OutStats.m_TotalTicks += Episode.m_TotalTicks;
		OutStats.m_LastEpisodeReward = Episode.m_TotalReward;
		OutStats.m_LastEpisodeSuccess = Episode.m_Success;
		BuildEpisodePreviewPath(Episode, OutStats.m_vLastEpisodePath);
		RewardSum += Episode.m_TotalReward;

		if(UsedTeacher)
			OutStats.m_TrainUpdates += Episode.m_DecisionSteps * std::max(1, m_Config.m_TeacherTrainUpdatesPerStep);
		else
			OutStats.m_TrainUpdates += Episode.m_DecisionSteps * std::max(0, m_Config.m_TrainUpdatesPerStep);

		if(m_Config.m_EvalEnabled && !m_vEvalTasks.empty())
		{
			m_EpisodesSinceEval++;
			if(m_EpisodesSinceEval >= std::max(1, m_Config.m_EvalIntervalEpisodes))
			{
				m_EpisodesSinceEval = 0;

				int EvalSuccesses = 0;
				for(const auto &Task : m_vEvalTasks)
				{
					CTasRLEpisodeResult EvalEpisode;
					if(RunEvalTask(Task.m_Start, Task.m_Goal, EvalEpisode) && EvalEpisode.m_Success)
						EvalSuccesses++;
				}

				m_LastEvalSuccessRate = (float)EvalSuccesses / (float)std::max((int)m_vEvalTasks.size(), 1);

				if(m_LastEvalSuccessRate >= m_BestEvalSuccessRate)
				{
					m_BestEvalSuccessRate = m_LastEvalSuccessRate;
					m_EvalsWithoutImprovement = 0;
					if(m_pAgent)
						m_pAgent->CaptureBestEvalModel();
				}
				else
				{
					m_EvalsWithoutImprovement++;
					if(m_EvalsWithoutImprovement >= std::max(1, m_Config.m_EvalPatience))
					{
						if(m_pAgent)
							m_pAgent->RestoreBestEvalModel();
						m_EvalsWithoutImprovement = 0;
					}
				}
			}
		}
	}

	if(OutStats.m_Episodes > 0)
		OutStats.m_AverageEpisodeReward = RewardSum / (float)OutStats.m_Episodes;

	OutStats.m_CurrentEpsilon = m_pAgent ? m_pAgent->Epsilon() : 0.0f;
	OutStats.m_ReplaySize = m_pAgent ? m_pAgent->ReplaySize() : 0;
	OutStats.m_LastEvalSuccessRate = m_LastEvalSuccessRate;
	OutStats.m_BestEvalSuccessRate = m_BestEvalSuccessRate;

	return OutStats.m_Episodes > 0;
}

bool CTasRLTrainer::BuildDebugPath(const vec2 &Start, const vec2 &Goal, std::vector<vec2> &vOutPath)
{
	if(!m_Initialized)
	{
		vOutPath.clear();
		return false;
	}

	if(!EnsureMapCacheBuilt())
	{
		vOutPath.clear();
		return false;
	}

	const bool Ok = m_DebugPath.BuildPath(Start, Goal, vOutPath);
	if(Ok)
		m_vLastDebugPath = vOutPath;
	return Ok;
}

bool CTasRLTrainer::PlanPath(const CTasState &Start, const vec2 &Goal, std::vector<CTasAction> &vOutActions, std::vector<CTasState> &vOutStates, int MaxDecisionSteps)
{
	(void)MaxDecisionSteps;

	vOutActions.clear();
	vOutStates.clear();

	if(!m_Initialized || !Start.m_Alive)
		return false;

	std::vector<vec2> vPath;
	if(!BuildDebugPath(Start.m_Pos, Goal, vPath))
		return false;

	for(size_t i = 1; i < vPath.size(); i++)
	{
		CTasState S = Start;
		S.m_Pos = vPath[i];
		S.m_Grounded = IsGroundedPos(S.m_Pos);
		vOutStates.push_back(S);
	}

	return !vOutStates.empty();
}

const std::vector<vec2> &CTasRLTrainer::LastDebugPath() const
{
	return m_vLastDebugPath;
}

const CTasRLTrainerConfig &CTasRLTrainer::Config() const
{
	return m_Config;
}
