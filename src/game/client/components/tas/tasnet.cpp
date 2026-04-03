#include "tasnet.h"

#include <base/mem.h>
#include <base/system.h>

#include <engine/console.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <game/client/gameclient.h>
#include <game/client/render.h>
#include <game/collision.h>
#include <game/mapitems.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <sstream>
#include <string>

namespace
{
	struct CProceduralScoredMacro
	{
		CTasRLMacroAction m_Macro;
		CTasState m_EndState;
		std::vector<CTasAction> m_vActions;
		std::vector<CTasState> m_vStates;
		float m_ImmediateScore = 0.0f;
		float m_TotalScore = 0.0f;
	};

	std::vector<std::string> SplitArgs(const char *pText)
	{
		std::vector<std::string> vOut;
		std::istringstream Ss(pText ? pText : "");
		std::string Tok;
		while(Ss >> Tok)
			vOut.push_back(Tok);
		return vOut;
	}

	bool TryParseInt(const std::string &Str, int &Out)
	{
		char *pEnd = nullptr;
		long Value = strtol(Str.c_str(), &pEnd, 10);
		if(pEnd == Str.c_str() || *pEnd != '\0')
			return false;
		Out = (int)Value;
		return true;
	}

	bool TryParseFloat(const std::string &Str, float &Out)
	{
		char *pEnd = nullptr;
		float Value = strtof(Str.c_str(), &pEnd);
		if(pEnd == Str.c_str() || *pEnd != '\0')
			return false;
		Out = Value;
		return true;
	}
}

CTasNet::CTasNet() :
	m_State(TAS_STATE_IDLE),
	m_Enabled(false),
	m_HasTarget(false),
	m_Debug(0),
	m_ExecuteTick(0),
	m_FireCounter(0),
	m_TargetPos(0.0f, 0.0f)
{
	InitConfigs();
}

CTasNet::~CTasNet()
{
	ShutdownRuntimePlanner();
}

void CTasNet::InitConfigs()
{
	m_TrainerConfig = CTasRLTrainerConfig();
	m_TrainerConfig.m_SubDiv = 5;
	m_TrainerConfig.m_GoalRadius = 28.0f;
	m_TrainerConfig.m_MaxDecisionSteps = 64;
	m_TrainerConfig.m_TrainUpdatesPerStep = 2;
	m_TrainerConfig.m_TrainEverySteps = 8;
	m_TrainerConfig.m_HindsightGoals = 4;
	m_TrainerConfig.m_MinGoalDistance = 32;
	m_TrainerConfig.m_MaxGoalDistance = 256;
	m_TrainerConfig.m_FieldProgressReward = 0.01f;
	m_TrainerConfig.m_DistProgressReward = 0.015f;
	m_TrainerConfig.m_PathProgressReward = 1.0f;
	m_TrainerConfig.m_GoalReward = 35.0f;
	m_TrainerConfig.m_DeathPenalty = 30.0f;
	m_TrainerConfig.m_FreezePenalty = 20.0f;
	m_TrainerConfig.m_TimePenalty = 0.2f;
	m_TrainerConfig.m_StallPenalty = 0.5f;
	m_TrainerConfig.m_MaxStallSteps = 8;
	m_TrainerConfig.m_NoProgressPenalty = 0.25f;
	m_TrainerConfig.m_IdlePenalty = 0.35f;
	m_TrainerConfig.m_Seed = 7331;
	m_TrainerConfig.m_TeacherEpisodeProbability = 0.4f;
	m_TrainerConfig.m_TeacherTrainUpdatesPerStep = 2;
	m_TrainerConfig.m_TeacherMatchMaxError = 24.0f;
	m_TrainerConfig.m_CurriculumEnabled = true;
	m_TrainerConfig.m_CurriculumStartMaxGoalDistance = 96;
	m_TrainerConfig.m_CurriculumStepGoalDistance = 64;
	m_TrainerConfig.m_CurriculumAdvanceEpisodes = 100;
	m_TrainerConfig.m_CurriculumAdvanceSuccessRate = 0.75f;
	m_TrainerConfig.m_EvalEnabled = true;
	m_TrainerConfig.m_EvalTaskCount = 8;
	m_TrainerConfig.m_EvalIntervalEpisodes = 500;
	m_TrainerConfig.m_EvalPatience = 3;
}

void CTasNet::ResetRuntime()
{
	m_State = TAS_STATE_IDLE;
	m_Enabled = false;
	m_ExecuteTick = 0;
	m_FireCounter = 0;
	m_LastIssuedAction = CTasAction();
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
	ResetRuntimePlannerState();
}

void CTasNet::InitRuntime()
{
	ShutdownRuntimePlanner();

	CCollision *pCollision = GameClient()->Collision();
	if(!pCollision)
	{
		ResetRuntime();
		return;
	}

	auto Tuning = GameClient()->m_aTuning[g_Config.m_ClDummy];
	m_Simulator.Init(pCollision, Tuning);
	CTasRLConfig AgentConfig;
	AgentConfig.m_Seed = m_TrainerConfig.m_Seed;
	m_Agent.Init(pCollision, AgentConfig);

	m_Teacher.SetSubDiv(m_TrainerConfig.m_SubDiv);
	m_Teacher.Init(&m_Simulator, pCollision);

	m_Trainer.Init(&m_Simulator, pCollision, &m_Agent, m_TrainerConfig);
	m_Trainer.SetTeacher(&m_Teacher);

	InitRuntimePlanner();

	ResetRuntime();
}

void CTasNet::InitRuntimePlanner()
{
	ResetRuntimePlannerState();

	CCollision *pCollision = GameClient()->Collision();
	if(!pCollision)
		return;

	m_RuntimePlannerSimulator.Init(pCollision, GameClient()->m_aTuning[g_Config.m_ClDummy]);

	{
		std::lock_guard<std::mutex> Lock(m_RuntimePlannerMutex);
		m_RuntimePlannerStop = false;
	}

	m_RuntimePlannerThread = std::thread(&CTasNet::RuntimePlannerThreadMain, this);
}

void CTasNet::ShutdownRuntimePlanner()
{
	{
		std::lock_guard<std::mutex> Lock(m_RuntimePlannerMutex);
		m_RuntimePlannerStop = true;
		m_RuntimePlannerHasJob = false;
		m_RuntimePlannerBusy = false;
	}
	m_RuntimePlannerCv.notify_all();

	if(m_RuntimePlannerThread.joinable())
		m_RuntimePlannerThread.join();

	ResetRuntimePlannerState();
}

void CTasNet::RuntimePlannerThreadMain()
{
	for(;;)
	{
		CPlannerJob Job;

		{
			std::unique_lock<std::mutex> Lock(m_RuntimePlannerMutex);
			m_RuntimePlannerCv.wait(Lock, [this]() {
				return m_RuntimePlannerStop || m_RuntimePlannerHasJob;
			});

			if(m_RuntimePlannerStop)
				break;

			Job = m_RuntimePlannerJob;
			m_RuntimePlannerHasJob = false;
			m_RuntimePlannerBusy = true;
		}

		CPlannerResult Result;
		Result.m_Generation = Job.m_Generation;
		Result.m_RequestId = Job.m_RequestId;
		Result.m_StartState = Job.m_StartState;

		m_RuntimePlannerSimulator.SetTuning(Job.m_Tuning);
		const auto PlanStart = std::chrono::steady_clock::now();

		if(Job.m_StartState.m_Alive)
			Result.m_Success = BuildMacroWithSimulator(
				m_RuntimePlannerSimulator,
				Job.m_StartState,
				Job.m_PolicyGoal,
				Job.m_Waypoint1,
				Job.m_Waypoint2,
				Job.m_PathDir,
				Job.m_Search,
				Result.m_vActions,
				Result.m_vStates,
				&Result.m_Diagnostics);
		Result.m_PlanningMs = (int)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - PlanStart).count();

		{
			std::lock_guard<std::mutex> Lock(m_RuntimePlannerMutex);
			if(m_RuntimePlannerStop)
				break;

			m_RuntimePlannerResult = std::move(Result);
			m_RuntimePlannerHasResult = true;
			m_RuntimePlannerBusy = false;
		}
	}
}

void CTasNet::ResetRuntimePlannerState()
{
	std::lock_guard<std::mutex> Lock(m_RuntimePlannerMutex);
	m_RuntimePlannerGeneration++;
	m_RuntimePlannerHasJob = false;
	m_RuntimePlannerBusy = false;
	m_RuntimePlannerHasResult = false;
	m_RuntimePlannerJob = CPlannerJob();
	m_RuntimePlannerResult = CPlannerResult();
	m_vBufferedMacros.clear();
}

void CTasNet::ResolvePolicyContext(const CTasState &State, vec2 &OutGoal, vec2 &OutWaypoint1, vec2 &OutWaypoint2, vec2 &OutPathDir, std::vector<vec2> *pOutPath)
{
	const vec2 FinalGoal = ResolveGoal();

	if(!m_Trainer.IsInitialized() || !State.m_Alive || !m_HasTarget)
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

	std::vector<vec2> vLocalPath;

	const int NowTick = Client() ? Client()->GameTick(g_Config.m_ClDummy) : 0;
	const bool PathEmpty = m_Trainer.LastDebugPath().empty();
	const bool GoalChanged = distance(FinalGoal, m_LastPathGoal) > 1.0f;
	const bool MovedFar = distance(State.m_Pos, m_LastPathStart) > m_PathRebuildMoveThreshold;
	const bool TimeExpired = m_LastPathBuildTick < 0 || (NowTick - m_LastPathBuildTick) >= m_PathRebuildInterval;
	const bool AllowRebuild = pOutPath != nullptr;
	const bool NeedRebuild = AllowRebuild && (PathEmpty || GoalChanged || MovedFar || TimeExpired);

	if(NeedRebuild)
	{
		if(!m_Trainer.BuildDebugPath(State.m_Pos, FinalGoal, vLocalPath))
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
		vLocalPath = m_Trainer.LastDebugPath();
	}

	m_Trainer.SelectPolicyContext(State.m_Pos, FinalGoal, OutGoal, OutWaypoint1, OutWaypoint2, OutPathDir);

	if(pOutPath)
		*pOutPath = std::move(vLocalPath);
}

void CTasNet::PrefetchNextMacro()
{
	if(!m_HasTarget || m_State != TAS_STATE_EXECUTING)
		return;

	if((int)m_vBufferedMacros.size() >= m_PlannerBufferMax)
		return;

	CTasState PredictedEnd;
	if(!m_vBufferedMacros.empty() && !m_vBufferedMacros.back().m_vStates.empty())
		PredictedEnd = m_vBufferedMacros.back().m_vStates.back();
	else if(!m_vPredictedStates.empty())
		PredictedEnd = m_vPredictedStates.back();
	else
		PredictedEnd = GetCurrentState();

	if(!PredictedEnd.m_Alive)
		return;
	if(HasReachedTarget(PredictedEnd))
		return;

	vec2 PolicyGoal, Waypoint1, Waypoint2, PathDir;
	ResolvePolicyContext(PredictedEnd, PolicyGoal, Waypoint1, Waypoint2, PathDir, nullptr);
	QueuePlannerJob(PredictedEnd, PolicyGoal, Waypoint1, Waypoint2, PathDir);
}


void CTasNet::ConTasToggle(IConsole::IResult *pResult, void *pUserData)
{
	static_cast<CTasNet *>(pUserData)->Toggle();
}

void CTasNet::ConTasPoint(IConsole::IResult *pResult, void *pUserData)
{
	CTasNet *pSelf = static_cast<CTasNet *>(pUserData);

	const char *pLine = pResult->NumArguments() > 0 ? pResult->GetString(0) : "";
	const std::vector<std::string> vArgs = SplitArgs(pLine);

	if(vArgs.empty())
	{
		vec2 Pos = pSelf->CursorWorldPos();
		Pos.x = std::floor(Pos.x / 32.0f) * 32.0f + 16.0f;
		Pos.y = std::floor(Pos.y / 32.0f) * 32.0f + 16.0f;
		pSelf->SetTargetPoint(Pos);
		return;
	}

	if(vArgs.size() == 1 && str_comp_nocase(vArgs[0].c_str(), "clear") == 0)
	{
		pSelf->ClearTargetPoint();
		return;
	}

	float X = 0.0f;
	float Y = 0.0f;
	if(vArgs.size() == 2 && TryParseFloat(vArgs[0], X) && TryParseFloat(vArgs[1], Y))
	{
		pSelf->SetTargetPoint(vec2(X * 32.0f + 16.0f, Y * 32.0f + 16.0f));
		return;
	}

	pSelf->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "usage: tas_point | tas_point <x> <y> | tas_point clear");
}


void CTasNet::ConTasDebug(IConsole::IResult *pResult, void *pUserData)
{
	static_cast<CTasNet *>(pUserData)->SetDebug(pResult->GetInteger(0));
}

void CTasNet::OnConsoleInit()
{
	Console()->Register("tas_toggle", "", CFGFLAG_CLIENT, ConTasToggle, this, "Toggle procedural TAS");
	Console()->Register("tas_point", "?r", CFGFLAG_CLIENT, ConTasPoint, this, "tas_point | tas_point <x> <y> | tas_point clear");
	Console()->Register("tas_debug", "i", CFGFLAG_CLIENT, ConTasDebug, this, "Set TAS debug level");
}

void CTasNet::OnReset()
{
	ResetRuntime();
}

void CTasNet::OnMapLoad()
{
	InitRuntime();
}

vec2 CTasNet::ResolveGoal() const
{
	return m_TargetPos;
}

bool CTasNet::HasReachedTarget(const CTasState &State) const
{
	CCollision *pCollision = GameClient()->Collision();
	if(!pCollision || !State.m_Alive || !m_HasTarget)
		return false;

	vec2 Goal = ResolveGoal();
	if(Goal.x < 0.0f || Goal.y < 0.0f)
		return false;

	int GoalIndex = pCollision->GetPureMapIndex(Goal);
	bool GoalIsFinish = false;
	if(GoalIndex >= 0)
	{
		int Tile = pCollision->GetTileIndex(GoalIndex);
		int Front = pCollision->GetFrontTileIndex(GoalIndex);
		GoalIsFinish = Tile == TILE_FINISH || Front == TILE_FINISH;
	}

	if(GoalIsFinish)
	{
		float Hs = CCharacterCore::PhysicalSize() / 2.0f;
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

	if(Dist <= m_TrainerConfig.m_GoalRadius && Speed <= 2.0f)
		return true;
	if(Dist <= m_TrainerConfig.m_GoalRadius * 0.75f && Speed <= 0.75f)
		return true;
	if(Dist <= 10.0f && Speed <= 0.10f && State.m_Grounded)
		return true;

	return false;
}

void CTasNet::CollectTouchedIndices(const vec2 &Pos, int (&aIndices)[5]) const
{
	CCollision *pCollision = GameClient()->Collision();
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

bool CTasNet::MapIndexDeath(int Index) const
{
	CCollision *pCollision = GameClient()->Collision();
	if(!pCollision || Index < 0)
		return false;

	const int Tile = pCollision->GetTileIndex(Index);
	const int Front = pCollision->GetFrontTileIndex(Index);
	return Tile == TILE_DEATH || Front == TILE_DEATH;
}

bool CTasNet::MapIndexFreeze(int Index) const
{
	CCollision *pCollision = GameClient()->Collision();
	if(!pCollision || Index < 0)
		return false;

	const int Tile = pCollision->GetTileIndex(Index);
	const int Front = pCollision->GetFrontTileIndex(Index);
	return Tile == TILE_FREEZE || Front == TILE_FREEZE ||
	       Tile == TILE_DFREEZE || Front == TILE_DFREEZE ||
	       Tile == TILE_LFREEZE || Front == TILE_LFREEZE;
}

float CTasNet::StateHazardPenalty(const CTasState &State, bool &OutNearFreeze, bool &OutNearDeath) const
{
	OutNearFreeze = false;
	OutNearDeath = false;

	CCollision *pCollision = GameClient()->Collision();
	if(!pCollision)
		return 0.0f;

	if(!State.m_Alive)
	{
		OutNearDeath = true;
		return 2400.0f;
	}

	float Penalty = 0.0f;

	if(State.m_DeepFrozen || State.m_LiveFrozen || (State.m_IsInFreeze && State.m_FreezeTime > 0))
	{
		OutNearFreeze = true;
		Penalty += 1200.0f;
	}

	if(pCollision->TestBox(State.m_Pos, CCharacterCore::PhysicalSizeVec2()))
		Penalty += 55.0f;

	int aTouched[5];
	CollectTouchedIndices(State.m_Pos, aTouched);

	std::vector<int> vBase;
	vBase.reserve(5);
	auto AddUnique = [](std::vector<int> &vIndices, int Index) {
		if(Index < 0)
			return;
		for(int Existing : vIndices)
		{
			if(Existing == Index)
				return;
		}
		vIndices.push_back(Index);
	};

	for(int Index : aTouched)
		AddUnique(vBase, Index);

	for(int Index : vBase)
	{
		if(MapIndexDeath(Index))
		{
			OutNearDeath = true;
			Penalty += 1800.0f;
		}
		if(MapIndexFreeze(Index))
		{
			OutNearFreeze = true;
			Penalty += 900.0f;
		}
	}

	const int Width = pCollision->GetWidth();
	const int Height = pCollision->GetHeight();

	std::vector<int> vRing1;
	std::vector<int> vRing2;
	for(int Index : vBase)
	{
		const int TileX = Index % Width;
		const int TileY = Index / Width;

		for(int dy = -2; dy <= 2; dy++)
		{
			for(int dx = -2; dx <= 2; dx++)
			{
				const int NX = TileX + dx;
				const int NY = TileY + dy;
				if(NX < 0 || NX >= Width || NY < 0 || NY >= Height)
					continue;

				const int Dist = std::max(std::abs(dx), std::abs(dy));
				if(Dist <= 0)
					continue;

				const int Neighbor = NY * Width + NX;
				if(Dist == 1)
					AddUnique(vRing1, Neighbor);
				else
					AddUnique(vRing2, Neighbor);
			}
		}
	}

	for(int Index : vRing1)
	{
		if(MapIndexDeath(Index))
		{
			OutNearDeath = true;
			Penalty += 140.0f;
		}
		if(MapIndexFreeze(Index))
		{
			OutNearFreeze = true;
			Penalty += 75.0f;
		}
	}

	for(int Index : vRing2)
	{
		if(MapIndexDeath(Index))
		{
			OutNearDeath = true;
			Penalty += 32.0f;
		}
		if(MapIndexFreeze(Index))
		{
			OutNearFreeze = true;
			Penalty += 18.0f;
		}
	}

	return Penalty;
}

void CTasNet::LogPlannerIssue(const char *pReason, const CTasState &State, const vec2 &Goal, const CTasRLMacroAction *pMacro, float Score)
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
			pMacro->m_DirectionA,
			pMacro->m_DirectionB,
			pMacro->m_JumpTick,
			pMacro->m_HookStartTick,
			Score,
			(int)m_vBufferedMacros.size(),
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
			(int)m_vBufferedMacros.size(),
			m_StarvedTicks,
			m_LastPlanningMs);
	}

	str_copy(m_aLastPlannerIssue, pReason, sizeof(m_aLastPlannerIssue));
	m_LastPlannerLogTick = NowTick;
	Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", aBuf);
}

int CTasNet::PlannedHorizonTicks() const
{
	int Horizon = std::max(0, (int)m_vActions.size() - m_ExecuteTick);
	for(const CPlannerResult &Buffered : m_vBufferedMacros)
		Horizon += (int)Buffered.m_vActions.size();
	return Horizon;
}

CTasNet::CPlannerSearchConfig CTasNet::BuildPlannerSearchConfig() const
{
	CPlannerSearchConfig Search;

	const int Horizon = PlannedHorizonTicks();
	const bool NoBufferedPlan = m_vBufferedMacros.empty();
	const bool RunningDry = Horizon <= m_ProceduralUrgentHorizonTicks;
	const bool Urgent = m_StarvedTicks > 0 || NoBufferedPlan || RunningDry;

	if(Urgent)
	{
		Search.m_TopK = m_ProceduralUrgentTopK;
		Search.m_BeamWidth = m_ProceduralUrgentBeamWidth;
		Search.m_BeamDepth = m_ProceduralUrgentBeamDepth;
		Search.m_RolloutDepth = m_ProceduralUrgentRolloutDepth;
		Search.m_MacroCount = m_ProceduralUrgentMacroCount;
		Search.m_BeamDiscount = m_ProceduralBeamDiscount;
		Search.m_Urgent = true;
	}
	else
	{
		Search.m_TopK = m_ProceduralTopK;
		Search.m_BeamWidth = m_ProceduralBeamWidth;
		Search.m_BeamDepth = m_ProceduralBeamDepth;
		Search.m_RolloutDepth = m_ProceduralRolloutDepth;
		Search.m_MacroCount = m_ProceduralMacroCount;
		Search.m_BeamDiscount = m_ProceduralBeamDiscount;
		Search.m_Urgent = false;
	}

	return Search;
}

bool CTasNet::AdoptBufferedMacro(const CTasState &Current)
{
	if(m_vBufferedMacros.empty())
		return false;

	if(!PlannerStartStateCompatible(Current, m_vBufferedMacros.front().m_StartState))
	{
		LogPlannerIssue("macro_rejected_desync", Current, ResolveGoal());
		m_vBufferedMacros.clear();
		return false;
	}

	m_vActions = std::move(m_vBufferedMacros.front().m_vActions);
	m_vPredictedStates = std::move(m_vBufferedMacros.front().m_vStates);
	m_ExecuteTick = 0;
	m_vBufferedMacros.pop_front();
	return true;
}

bool CTasNet::PlannerStartStateCompatible(const CTasState &Current, const CTasState &Planned) const
{
	if(!Current.m_Alive || !Planned.m_Alive)
		return false;

	const float PosTolerance = 48.0f + std::min(96.0f, (float)m_StarvedTicks * 12.0f);
	const float VelTolerance = 8.0f + std::min(16.0f, (float)m_StarvedTicks * 1.5f);

	if(distance(Current.m_Pos, Planned.m_Pos) > PosTolerance)
		return false;
	if(distance(Current.m_Vel, Planned.m_Vel) > VelTolerance)
		return false;

	if(Current.m_Grounded != Planned.m_Grounded && distance(Current.m_Pos, Planned.m_Pos) > std::min(48.0f, PosTolerance * 0.5f))
		return false;

	if(Current.m_HookState != Planned.m_HookState &&
		(Current.m_HookState == HOOK_GRABBED || Planned.m_HookState == HOOK_GRABBED))
		return false;

	return true;
}

void CTasNet::PumpPlannerResult()
{
	CPlannerResult Result;

	{
		std::lock_guard<std::mutex> Lock(m_RuntimePlannerMutex);
		if(!m_RuntimePlannerHasResult)
			return;

		Result = std::move(m_RuntimePlannerResult);
		m_RuntimePlannerResult = CPlannerResult();
		m_RuntimePlannerHasResult = false;
	}

	if(Result.m_Generation != m_RuntimePlannerGeneration)
		return;

	m_LastPlanningMs = Result.m_PlanningMs;
	if(Result.m_Diagnostics.m_aReason[0] != '\0')
		LogPlannerIssue(Result.m_Diagnostics.m_aReason, Result.m_StartState, ResolveGoal(), nullptr, Result.m_Diagnostics.m_BestScore);

	if(!Result.m_Success || Result.m_vActions.empty() || Result.m_vStates.empty())
		return;

	if((int)m_vBufferedMacros.size() < m_PlannerBufferMax)
		m_vBufferedMacros.push_back(std::move(Result));
}

void CTasNet::QueuePlannerJob(const CTasState &Start, const vec2 &PolicyGoal, const vec2 &Waypoint1, const vec2 &Waypoint2, const vec2 &PathDir)
{
	if(!m_HasTarget || !Start.m_Alive)
		return;

	const CPlannerSearchConfig Search = BuildPlannerSearchConfig();

	std::lock_guard<std::mutex> Lock(m_RuntimePlannerMutex);

	if(m_RuntimePlannerStop || m_RuntimePlannerHasJob || m_RuntimePlannerBusy || (int)m_vBufferedMacros.size() >= m_PlannerBufferMax)
		return;

	m_RuntimePlannerJob = CPlannerJob();
	m_RuntimePlannerJob.m_Generation = m_RuntimePlannerGeneration;
	m_RuntimePlannerJob.m_RequestId = m_RuntimePlannerNextRequestId++;
	m_RuntimePlannerJob.m_StartState = Start;
	m_RuntimePlannerJob.m_PolicyGoal = PolicyGoal;
	m_RuntimePlannerJob.m_Waypoint1 = Waypoint1;
	m_RuntimePlannerJob.m_Waypoint2 = Waypoint2;
	m_RuntimePlannerJob.m_PathDir = PathDir;
	m_RuntimePlannerJob.m_Tuning = GameClient()->m_aTuning[g_Config.m_ClDummy];
	m_RuntimePlannerJob.m_Search = Search;
	m_RuntimePlannerHasJob = true;

	m_RuntimePlannerCv.notify_one();
}

float CTasNet::ScoreProceduralMacro(const CTasState &Start, const CTasState &End, const vec2 &PolicyGoal, const vec2 &Waypoint1, const vec2 &Waypoint2, const vec2 &PathDir,
	const std::vector<CTasState> &vStates, int DepthRemaining) const
{
	const float StartGoalDist = distance(Start.m_Pos, PolicyGoal);
	const float EndGoalDist = distance(End.m_Pos, PolicyGoal);
	const float StartWaypoint1Dist = distance(Start.m_Pos, Waypoint1);
	const float EndWaypoint1Dist = distance(End.m_Pos, Waypoint1);
	const float StartWaypoint2Dist = distance(Start.m_Pos, Waypoint2);
	const float EndWaypoint2Dist = distance(End.m_Pos, Waypoint2);

	float Score = 0.0f;
	Score += (StartGoalDist - EndGoalDist) * 3.0f;
	Score += (StartWaypoint1Dist - EndWaypoint1Dist) * 1.4f;
	Score += (StartWaypoint2Dist - EndWaypoint2Dist) * 0.7f;

	const vec2 Displacement = End.m_Pos - Start.m_Pos;
	const float PathLen = length(PathDir);
	if(PathLen > 0.0001f)
	{
		const vec2 Dir = PathDir / PathLen;
		Score += dot(Displacement, Dir) * 1.8f;
		const float Sideways = absolute(Displacement.x * Dir.y - Displacement.y * Dir.x);
		Score -= Sideways * 0.18f;
	}

	float BestGoalDist = StartGoalDist;
	float Travel = 0.0f;
	int StallTicks = 0;
	int FrozenTicks = 0;
	int HazardTicks = 0;
	float HazardPenalty = 0.0f;
	vec2 PrevPos = Start.m_Pos;

	for(const CTasState &State : vStates)
	{
		BestGoalDist = std::min(BestGoalDist, distance(State.m_Pos, PolicyGoal));

		const float StepTravel = distance(PrevPos, State.m_Pos);
		Travel += StepTravel;
		if(StepTravel < 1.5f)
			StallTicks++;
		PrevPos = State.m_Pos;

		if(!State.m_Alive)
		{
			Score -= 1500.0f;
			break;
		}

		if(State.m_DeepFrozen || State.m_LiveFrozen || State.m_IsInFreeze)
		{
			FrozenTicks++;
			Score -= 180.0f;
		}

		bool NearFreeze = false;
		bool NearDeath = false;
		const float StepHazard = StateHazardPenalty(State, NearFreeze, NearDeath);
		HazardPenalty += StepHazard;
		if(NearFreeze || NearDeath)
			HazardTicks++;
	}

	Score += (StartGoalDist - BestGoalDist) * 1.1f;
	Score -= (float)StallTicks * 2.5f;
	Score -= HazardPenalty;
	if(Travel < 8.0f)
		Score -= 20.0f;

	if(StartGoalDist > 80.0f)
	{
		const float SpeedDelta = std::clamp(length(End.m_Vel) - length(Start.m_Vel), -10.0f, 10.0f);
		Score += SpeedDelta * 0.35f;
	}

	if(EndGoalDist > StartGoalDist + 12.0f)
		Score -= (EndGoalDist - StartGoalDist) * 0.8f;

	if(End.m_Grounded && EndGoalDist <= std::max(24.0f, m_TrainerConfig.m_GoalRadius))
		Score += 80.0f;
	else if(EndGoalDist <= std::max(40.0f, m_TrainerConfig.m_GoalRadius * 1.5f))
		Score += 24.0f;

	if(End.m_HookState == HOOK_FLYING || End.m_HookState == HOOK_GRABBED)
		Score += 4.0f;

	if(FrozenTicks > 0)
		Score -= (float)FrozenTicks * 6.0f;

	if(HazardTicks > 0)
		Score -= (float)HazardTicks * (22.0f + 2.0f * (float)DepthRemaining);

	const vec2 ToGoal = PolicyGoal - End.m_Pos;
	const float ToGoalLen = length(ToGoal);
	if(ToGoalLen > 0.001f)
	{
		const vec2 GoalDir = ToGoal / ToGoalLen;
		Score += dot(End.m_Vel, GoalDir) * 0.55f;
	}

	return Score;
}

float CTasNet::EvaluateProceduralBeam(CTasSimulator &Simulator, const CTasState &Start, const vec2 &PolicyGoal, const vec2 &Waypoint1, const vec2 &Waypoint2, const vec2 &PathDir,
	const CPlannerSearchConfig &Search, int DepthRemaining)
{
	if(DepthRemaining <= 0 || !Start.m_Alive)
		return 0.0f;

	std::vector<CTasRLMacroAction> vCandidates;
	m_Agent.BuildMacroActions(Start, PolicyGoal, vCandidates, Search.m_MacroCount);
	if(vCandidates.empty())
		return 0.0f;

	std::vector<CProceduralScoredMacro> vScored;
	vScored.reserve(vCandidates.size());

	for(const CTasRLMacroAction &Macro : vCandidates)
	{
		CProceduralScoredMacro Candidate;
		Candidate.m_Macro = Macro;

		if(!m_Agent.SimulateMacro(Simulator, Start, Macro, Candidate.m_EndState, nullptr, &Candidate.m_vStates))
			continue;

		Candidate.m_ImmediateScore = ScoreProceduralMacro(Start, Candidate.m_EndState, PolicyGoal, Waypoint1, Waypoint2, PathDir, Candidate.m_vStates, DepthRemaining);
		Candidate.m_TotalScore = Candidate.m_ImmediateScore;
		vScored.push_back(std::move(Candidate));
	}

	if(vScored.empty())
		return 0.0f;

	const size_t KeepCount = (size_t)std::max(1, std::min(Search.m_BeamWidth, (int)vScored.size()));
	std::partial_sort(vScored.begin(), vScored.begin() + KeepCount, vScored.end(),
		[](const CProceduralScoredMacro &A, const CProceduralScoredMacro &B) {
			return A.m_ImmediateScore > B.m_ImmediateScore;
		});

	float BestScore = -std::numeric_limits<float>::infinity();
	for(size_t i = 0; i < KeepCount; i++)
	{
		CProceduralScoredMacro &Candidate = vScored[i];
		if(DepthRemaining > 1 && Candidate.m_EndState.m_Alive &&
			!Candidate.m_EndState.m_DeepFrozen && !Candidate.m_EndState.m_LiveFrozen && !Candidate.m_EndState.m_IsInFreeze)
		{
			Candidate.m_TotalScore += Search.m_BeamDiscount *
				EvaluateProceduralBeam(Simulator, Candidate.m_EndState, PolicyGoal, Waypoint1, Waypoint2, PathDir, Search, DepthRemaining - 1);
		}
		else if(Search.m_RolloutDepth > 0 && Candidate.m_EndState.m_Alive)
		{
			Candidate.m_TotalScore += 0.72f *
				EvaluateGreedyRollout(Simulator, Candidate.m_EndState, PolicyGoal, Waypoint1, Waypoint2, PathDir, Search, Search.m_RolloutDepth);
		}

		BestScore = std::max(BestScore, Candidate.m_TotalScore);
	}

	return std::isfinite(BestScore) ? BestScore : 0.0f;
}

float CTasNet::EvaluateGreedyRollout(CTasSimulator &Simulator, const CTasState &Start, const vec2 &PolicyGoal, const vec2 &Waypoint1, const vec2 &Waypoint2, const vec2 &PathDir,
	const CPlannerSearchConfig &Search, int DepthRemaining)
{
	if(DepthRemaining <= 0 || !Start.m_Alive)
		return 0.0f;

	std::vector<CTasRLMacroAction> vCandidates;
	m_Agent.BuildMacroActions(Start, PolicyGoal, vCandidates, Search.m_MacroCount);
	if(vCandidates.empty())
		return 0.0f;

	float BestScore = -std::numeric_limits<float>::infinity();
	CTasState BestEnd;
	bool HaveBest = false;

	for(const CTasRLMacroAction &Macro : vCandidates)
	{
		CTasState EndState;
		std::vector<CTasState> vStates;
		if(!m_Agent.SimulateMacro(Simulator, Start, Macro, EndState, nullptr, &vStates))
			continue;

		const float Score = ScoreProceduralMacro(Start, EndState, PolicyGoal, Waypoint1, Waypoint2, PathDir, vStates, 0);
		if(Score > BestScore)
		{
			BestScore = Score;
			BestEnd = EndState;
			HaveBest = true;
		}
	}

	if(!HaveBest || !std::isfinite(BestScore))
		return 0.0f;

	if(DepthRemaining <= 1 || !BestEnd.m_Alive || BestEnd.m_DeepFrozen || BestEnd.m_LiveFrozen || BestEnd.m_IsInFreeze)
		return BestScore;

	return BestScore + 0.72f * EvaluateGreedyRollout(Simulator, BestEnd, PolicyGoal, Waypoint1, Waypoint2, PathDir, Search, DepthRemaining - 1);
}

bool CTasNet::SelectProceduralMacro(CTasSimulator &Simulator, const CTasState &Start, const vec2 &PolicyGoal, const vec2 &Waypoint1, const vec2 &Waypoint2, const vec2 &PathDir,
	const CPlannerSearchConfig &Search, std::vector<CTasAction> &vOutActions, std::vector<CTasState> &vOutStates, CPlannerDiagnostics *pOutDiagnostics)
{
	vOutActions.clear();
	vOutStates.clear();
	if(pOutDiagnostics)
		*pOutDiagnostics = CPlannerDiagnostics();

	std::vector<CTasRLMacroAction> vCandidates;
	m_Agent.BuildMacroActions(Start, PolicyGoal, vCandidates, Search.m_MacroCount);
	if(vCandidates.empty())
	{
		if(pOutDiagnostics)
			str_copy(pOutDiagnostics->m_aReason, "no_candidates", sizeof(pOutDiagnostics->m_aReason));
		return false;
	}

	std::vector<CProceduralScoredMacro> vScored;
	vScored.reserve(vCandidates.size());
	int SafeCandidates = 0;
	int HazardousCandidates = 0;

	for(const CTasRLMacroAction &Macro : vCandidates)
	{
		CProceduralScoredMacro Candidate;
		Candidate.m_Macro = Macro;

		if(!m_Agent.SimulateMacro(Simulator, Start, Macro, Candidate.m_EndState, &Candidate.m_vActions, &Candidate.m_vStates))
			continue;

		Candidate.m_ImmediateScore = ScoreProceduralMacro(Start, Candidate.m_EndState, PolicyGoal, Waypoint1, Waypoint2, PathDir, Candidate.m_vStates, Search.m_BeamDepth);
		Candidate.m_TotalScore = Candidate.m_ImmediateScore;

		bool NearFreeze = false;
		bool NearDeath = false;
		const float Hazard = StateHazardPenalty(Candidate.m_EndState, NearFreeze, NearDeath);
		if(Hazard >= 220.0f || NearFreeze || NearDeath)
			HazardousCandidates++;
		else
			SafeCandidates++;

		vScored.push_back(std::move(Candidate));
	}

	if(vScored.empty())
	{
		if(pOutDiagnostics)
			str_copy(pOutDiagnostics->m_aReason, "no_simulated_candidates", sizeof(pOutDiagnostics->m_aReason));
		return false;
	}

	const size_t KeepCount = (size_t)std::max(1, std::min(Search.m_TopK, (int)vScored.size()));
	std::partial_sort(vScored.begin(), vScored.begin() + KeepCount, vScored.end(),
		[](const CProceduralScoredMacro &A, const CProceduralScoredMacro &B) {
			return A.m_ImmediateScore > B.m_ImmediateScore;
		});

	float BestScore = -std::numeric_limits<float>::infinity();
	size_t BestIndex = 0;

	for(size_t i = 0; i < KeepCount; i++)
	{
		CProceduralScoredMacro &Candidate = vScored[i];
		if(Search.m_BeamDepth > 1 && Candidate.m_EndState.m_Alive &&
			!Candidate.m_EndState.m_DeepFrozen && !Candidate.m_EndState.m_LiveFrozen && !Candidate.m_EndState.m_IsInFreeze)
		{
			Candidate.m_TotalScore += Search.m_BeamDiscount *
				EvaluateProceduralBeam(Simulator, Candidate.m_EndState, PolicyGoal, Waypoint1, Waypoint2, PathDir, Search, Search.m_BeamDepth - 1);
		}
		if(Search.m_RolloutDepth > 0 && Candidate.m_EndState.m_Alive &&
			!Candidate.m_EndState.m_DeepFrozen && !Candidate.m_EndState.m_LiveFrozen && !Candidate.m_EndState.m_IsInFreeze)
		{
			Candidate.m_TotalScore += 0.68f *
				EvaluateGreedyRollout(Simulator, Candidate.m_EndState, PolicyGoal, Waypoint1, Waypoint2, PathDir, Search, Search.m_RolloutDepth);
		}

		if(Candidate.m_TotalScore > BestScore)
		{
			BestScore = Candidate.m_TotalScore;
			BestIndex = i;
		}
	}

	if(pOutDiagnostics)
	{
		pOutDiagnostics->m_BestScore = BestScore;
		pOutDiagnostics->m_SafeCandidates = SafeCandidates;
		pOutDiagnostics->m_HazardousCandidates = HazardousCandidates;
		pOutDiagnostics->m_SelectedDeath = !vScored[BestIndex].m_EndState.m_Alive;
		pOutDiagnostics->m_SelectedFreeze =
			vScored[BestIndex].m_EndState.m_DeepFrozen ||
			vScored[BestIndex].m_EndState.m_LiveFrozen ||
			(vScored[BestIndex].m_EndState.m_IsInFreeze && vScored[BestIndex].m_EndState.m_FreezeTime > 0);
		if(pOutDiagnostics->m_SelectedDeath)
			str_copy(pOutDiagnostics->m_aReason, "selected_macro_dies", sizeof(pOutDiagnostics->m_aReason));
		else if(pOutDiagnostics->m_SelectedFreeze)
			str_copy(pOutDiagnostics->m_aReason, "selected_macro_freezes", sizeof(pOutDiagnostics->m_aReason));
		else if(SafeCandidates == 0 && HazardousCandidates > 0)
			str_copy(pOutDiagnostics->m_aReason, "all_candidates_hazardous", sizeof(pOutDiagnostics->m_aReason));
	}

	vOutActions = std::move(vScored[BestIndex].m_vActions);
	vOutStates = std::move(vScored[BestIndex].m_vStates);
	return !vOutActions.empty() && !vOutStates.empty();
}

bool CTasNet::BuildMacroWithSimulator(CTasSimulator &Simulator, const CTasState &Start, const vec2 &PolicyGoal, const vec2 &Waypoint1, const vec2 &Waypoint2, const vec2 &PathDir,
	const CPlannerSearchConfig &Search, std::vector<CTasAction> &vOutActions, std::vector<CTasState> &vOutStates, CPlannerDiagnostics *pOutDiagnostics)
{
	vOutActions.clear();
	vOutStates.clear();
	if(pOutDiagnostics)
		*pOutDiagnostics = CPlannerDiagnostics();

	if(!Simulator.IsInitialized() || !Start.m_Alive)
		return false;

	return SelectProceduralMacro(Simulator, Start, PolicyGoal, Waypoint1, Waypoint2, PathDir, Search, vOutActions, vOutStates, pOutDiagnostics);
}

void CTasNet::RebuildDebugPath()
{
	m_vDebugPath.clear();

	if(!m_HasTarget || !m_Trainer.IsInitialized())
		return;

	CTasState Current = GetCurrentState();
	if(!Current.m_Alive)
		return;

	vec2 Goal, Waypoint1, Waypoint2, PathDir;
	ResolvePolicyContext(Current, Goal, Waypoint1, Waypoint2, PathDir, &m_vDebugPath);
}

void CTasNet::OnNewSnapshot()
{
	if(!m_Simulator.IsInitialized())
		return;

	m_Simulator.SetTuning(GameClient()->m_aTuning[g_Config.m_ClDummy]);

	if(m_State != TAS_STATE_EXECUTING)
		return;

	PumpPlannerResult();

	CTasState Current = GetCurrentState();
	if(!Current.m_Alive)
	{
		LogPlannerIssue("death", Current, ResolveGoal());
		Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "player not alive");
		Stop();
		return;
	}

	if(Current.m_DeepFrozen || Current.m_LiveFrozen || (Current.m_IsInFreeze && Current.m_FreezeTime > 0))
		LogPlannerIssue("freeze", Current, ResolveGoal());

	if(HasReachedTarget(Current))
	{
		Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "target reached");
		Stop();
		return;
	}

	if(m_ExecuteTick >= (int)m_vActions.size())
	{
		m_vActions.clear();
		m_vPredictedStates.clear();
		m_ExecuteTick = 0;

		if(AdoptBufferedMacro(Current))
			m_StarvedTicks = 0;
		else
		{
			++m_StarvedTicks;
			if(m_StarvedTicks == 3 || (m_StarvedTicks > 0 && m_StarvedTicks % 8 == 0))
				LogPlannerIssue("planner_starved", Current, ResolveGoal());
		}
	}
	else
	{
		m_StarvedTicks = 0;
	}

	PrefetchNextMacro();
}

vec2 CTasNet::CursorWorldPos() const
{
	vec2 Pos;
	if(GameClient()->m_Snap.m_SpecInfo.m_Active)
		Pos = GameClient()->m_Camera.m_Center;
	else
		Pos = (GameClient()->m_Controls.m_aTargetPos[g_Config.m_ClDummy] - GameClient()->m_Camera.m_Center) * GameClient()->m_Camera.m_Zoom + GameClient()->m_Camera.m_Center;

	CCollision *pCollision = GameClient()->Collision();
	if(!pCollision)
		return Pos;

	const float MaxX = std::max(0.0f, pCollision->GetWidth() * 32.0f - 1.0f);
	const float MaxY = std::max(0.0f, pCollision->GetHeight() * 32.0f - 1.0f);

	Pos.x = std::clamp(Pos.x, 0.0f, MaxX);
	Pos.y = std::clamp(Pos.y, 0.0f, MaxY);
	return Pos;
}

void CTasNet::OnRender()
{
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;

	RenderPath();
	RenderHud();
}

void CTasNet::RenderPath()
{
	vec2 GoalPos(-1.0f, -1.0f);
	bool DrawGoal = false;

	if(m_HasTarget)
	{
		GoalPos = ResolveGoal();
		DrawGoal = GoalPos.x >= 0.0f && GoalPos.y >= 0.0f;
	}

	if(m_vPredictedStates.empty() && m_vDebugPath.empty() && !DrawGoal && m_vBufferedMacros.empty())
		return;

	vec2 ScreenCenter = GameClient()->m_Camera.m_Center;
	float Zoom = GameClient()->m_Camera.m_Zoom;
	float ScreenWidth = Graphics()->ScreenWidth() / Zoom;
	float ScreenHeight = Graphics()->ScreenHeight() / Zoom;

	Graphics()->MapScreen(
		ScreenCenter.x - ScreenWidth / 2.0f,
		ScreenCenter.y - ScreenHeight / 2.0f,
		ScreenCenter.x + ScreenWidth / 2.0f,
		ScreenCenter.y + ScreenHeight / 2.0f);

	Graphics()->TextureClear();
	Graphics()->LinesBegin();

	if(!m_vDebugPath.empty() && m_Debug >= 1)
	{
		Graphics()->SetColor(0.3f, 0.3f, 1.0f, 0.5f);
		for(size_t i = 1; i < m_vDebugPath.size(); i++)
		{
			IGraphics::CLineItem Line(m_vDebugPath[i - 1].x, m_vDebugPath[i - 1].y, m_vDebugPath[i].x, m_vDebugPath[i].y);
			Graphics()->LinesDraw(&Line, 1);
		}
	}

	if(!m_vPredictedStates.empty())
	{
		size_t StartIdx = (m_State == TAS_STATE_EXECUTING) ? (size_t)std::min(m_ExecuteTick, (int)m_vPredictedStates.size()) : 0;

		for(size_t i = StartIdx + 1; i < m_vPredictedStates.size(); i++)
		{
			vec2 From = m_vPredictedStates[i - 1].m_Pos;
			vec2 To = m_vPredictedStates[i].m_Pos;

			float Denom = (float)std::max((int)m_vPredictedStates.size() - (int)StartIdx, 1);
			float Progress = (float)(i - StartIdx) / Denom;

			float R = 0.0f;
			float G = 1.0f;
			float B = 0.0f;

			if(m_vPredictedStates[i].m_HookState == HOOK_FLYING || m_vPredictedStates[i].m_HookState == HOOK_GRABBED)
			{
				R = 1.0f;
				G = 1.0f;
				B = 0.0f;
			}
			else if(!m_vPredictedStates[i].m_Grounded)
			{
				R = 0.0f;
				G = 0.5f;
				B = 1.0f;
			}

			Graphics()->SetColor(R, G, B, 1.0f - Progress * 0.5f);
			IGraphics::CLineItem Line(From.x, From.y, To.x, To.y);
			Graphics()->LinesDraw(&Line, 1);
		}

		for(size_t i = StartIdx; i < m_vPredictedStates.size(); i++)
		{
			const CTasState &State = m_vPredictedStates[i];
			if(State.m_HookState == HOOK_FLYING || State.m_HookState == HOOK_GRABBED)
			{
				Graphics()->SetColor(1.0f, 0.5f, 0.0f, 0.6f);
				IGraphics::CLineItem Line(State.m_Pos.x, State.m_Pos.y, State.m_HookPos.x, State.m_HookPos.y);
				Graphics()->LinesDraw(&Line, 1);
			}
		}
	}

	for(size_t MacroIndex = 0; MacroIndex < m_vBufferedMacros.size(); MacroIndex++)
	{
		const CPlannerResult &Buffered = m_vBufferedMacros[MacroIndex];
		if(Buffered.m_vStates.empty())
			continue;

		const float Fade = 1.0f - (float)MacroIndex / (float)std::max((int)m_vBufferedMacros.size(), 1) * 0.55f;
		Graphics()->SetColor(0.7f, 1.0f, 0.7f, 0.35f * Fade);
		for(size_t i = 1; i < Buffered.m_vStates.size(); i++)
		{
			const vec2 From = Buffered.m_vStates[i - 1].m_Pos;
			const vec2 To = Buffered.m_vStates[i].m_Pos;
			IGraphics::CLineItem Line(From.x, From.y, To.x, To.y);
			Graphics()->LinesDraw(&Line, 1);
		}

		for(size_t i = 0; i < Buffered.m_vStates.size(); i++)
		{
			const CTasState &State = Buffered.m_vStates[i];
			if(State.m_HookState == HOOK_FLYING || State.m_HookState == HOOK_GRABBED)
			{
				Graphics()->SetColor(1.0f, 0.7f, 0.2f, 0.25f * Fade);
				IGraphics::CLineItem Line(State.m_Pos.x, State.m_Pos.y, State.m_HookPos.x, State.m_HookPos.y);
				Graphics()->LinesDraw(&Line, 1);
			}
		}
	}

	Graphics()->LinesEnd();

	Graphics()->QuadsBegin();

	if(!m_vDebugPath.empty() && m_Debug >= 1)
	{
		Graphics()->SetColor(0.55f, 0.75f, 1.0f, 0.45f);
		for(const vec2 &Node : m_vDebugPath)
		{
			const float Size = 7.0f;
			IGraphics::CQuadItem Quad(Node.x - Size / 2.0f, Node.y - Size / 2.0f, Size, Size);
			Graphics()->QuadsDrawTL(&Quad, 1);
		}
	}

	if(!m_vPredictedStates.empty())
	{
		size_t StartIdx = (m_State == TAS_STATE_EXECUTING) ? (size_t)std::min(m_ExecuteTick, (int)m_vPredictedStates.size()) : 0;
		for(size_t i = StartIdx; i < m_vPredictedStates.size(); i++)
		{
			const float Alpha = 0.55f - 0.35f * ((float)(i - StartIdx) / (float)std::max(1, (int)m_vPredictedStates.size() - (int)StartIdx));
			Graphics()->SetColor(0.25f, 1.0f, 0.35f, Alpha);
			const float Size = 5.0f;
			const vec2 Pos = m_vPredictedStates[i].m_Pos;
			IGraphics::CQuadItem Quad(Pos.x - Size / 2.0f, Pos.y - Size / 2.0f, Size, Size);
			Graphics()->QuadsDrawTL(&Quad, 1);
		}
	}

	for(size_t MacroIndex = 0; MacroIndex < m_vBufferedMacros.size(); MacroIndex++)
	{
		const CPlannerResult &Buffered = m_vBufferedMacros[MacroIndex];
		if(Buffered.m_vStates.empty())
			continue;

		const float Fade = 1.0f - (float)MacroIndex / (float)std::max((int)m_vBufferedMacros.size(), 1) * 0.55f;
		Graphics()->SetColor(0.75f, 1.0f, 0.55f, 0.18f * Fade);
		for(const CTasState &State : Buffered.m_vStates)
		{
			const float Size = 4.0f;
			IGraphics::CQuadItem Quad(State.m_Pos.x - Size / 2.0f, State.m_Pos.y - Size / 2.0f, Size, Size);
			Graphics()->QuadsDrawTL(&Quad, 1);
		}
	}

	Graphics()->QuadsEnd();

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
			IGraphics::CLineItem(GoalPos.x, GoalPos.y - Size, GoalPos.x, GoalPos.y + Size)};
		Graphics()->LinesDraw(Lines, 2);
		Graphics()->LinesEnd();
	}

	vec2 MarkerPos(0.0f, 0.0f);
	bool DrawMarker = false;

	if(m_State == TAS_STATE_EXECUTING)
	{
		if(!m_vPredictedStates.empty() && m_ExecuteTick >= 0 && m_ExecuteTick < (int)m_vPredictedStates.size())
		{
			MarkerPos = m_vPredictedStates[m_ExecuteTick].m_Pos;
			DrawMarker = true;
		}
		else if(!m_vBufferedMacros.empty() && !m_vBufferedMacros.front().m_vStates.empty())
		{
			MarkerPos = m_vBufferedMacros.front().m_vStates.front().m_Pos;
			DrawMarker = true;
		}
	}

	if(DrawMarker)
	{
		Graphics()->TextureClear();
		Graphics()->QuadsBegin();
		Graphics()->SetColor(0.0f, 1.0f, 0.0f, 0.8f);

		const float Size = 12.0f;
		IGraphics::CQuadItem Quad(MarkerPos.x - Size / 2.0f, MarkerPos.y - Size / 2.0f, Size, Size);
		Graphics()->QuadsDrawTL(&Quad, 1);
		Graphics()->QuadsEnd();
	}
}
void CTasNet::RenderHud()
{
	if(m_State == TAS_STATE_IDLE && !m_HasTarget)
		return;

	Graphics()->MapScreen(0.0f, 0.0f, Graphics()->ScreenWidth(), Graphics()->ScreenHeight());

	char aBuf[256];
	float FontSize = 12.0f;
	float X = 10.0f;
	float Y = 50.0f;

	str_format(aBuf, sizeof(aBuf), "[TAS] %s", StateName());
	TextRender()->Text(X, Y, FontSize, aBuf);
	Y += FontSize + 2.0f;

	if(m_State == TAS_STATE_EXECUTING && !m_vActions.empty())
	{
		float Progress = (float)m_ExecuteTick / (float)std::max((int)m_vActions.size(), 1) * 100.0f;
		str_format(aBuf, sizeof(aBuf), "Tick: %d / %d (%.1f%%)", m_ExecuteTick, (int)m_vActions.size(), Progress);
		TextRender()->Text(X, Y, FontSize, aBuf);
		Y += FontSize + 2.0f;
	}

	if(m_HasTarget)
	{
		vec2 Goal = ResolveGoal();
		str_format(aBuf, sizeof(aBuf), "Target: (%.0f, %.0f)", Goal.x, Goal.y);
		TextRender()->Text(X, Y, FontSize, aBuf);
		Y += FontSize + 2.0f;

		CTasState Current = GetCurrentState();
		if(Current.m_Alive)
		{
			float Dist = distance(Current.m_Pos, Goal);
			str_format(aBuf, sizeof(aBuf), "Distance: %.0f", Dist);
			TextRender()->Text(X, Y, FontSize, aBuf);
			Y += FontSize + 2.0f;
		}
	}

	if(m_Debug >= 1 && !m_vDebugPath.empty())
	{
		str_format(aBuf, sizeof(aBuf), "Debug path: %d nodes", (int)m_vDebugPath.size());
		TextRender()->Text(X, Y, FontSize, aBuf);
		Y += FontSize + 2.0f;
	}

	if(m_State == TAS_STATE_EXECUTING)
	{
		str_format(aBuf, sizeof(aBuf), "Planner buffer: %d / %d", (int)m_vBufferedMacros.size(), m_PlannerBufferMax);
		TextRender()->Text(X, Y, FontSize, aBuf);
		Y += FontSize + 2.0f;

		str_format(aBuf, sizeof(aBuf), "Planner time: %d ms", m_LastPlanningMs);
		TextRender()->Text(X, Y, FontSize, aBuf);
		Y += FontSize + 2.0f;

		if(m_StarvedTicks > 0)
		{
			str_format(aBuf, sizeof(aBuf), "Planner wait: %d ticks", m_StarvedTicks);
			TextRender()->Text(X, Y, FontSize, aBuf);
			Y += FontSize + 2.0f;
		}
	}

	if(m_aLastPlannerIssue[0] != '\0')
	{
		str_format(aBuf, sizeof(aBuf), "Issue: %s", m_aLastPlannerIssue);
		TextRender()->Text(X, Y, FontSize, aBuf);
		Y += FontSize + 2.0f;
	}
}

void CTasNet::Start()
{
	if(!m_Simulator.IsInitialized())
	{
		Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "tas is not initialized");
		return;
	}

	if(!m_HasTarget)
	{
		Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "no target point");
		return;
	}

	m_Simulator.SetTuning(GameClient()->m_aTuning[g_Config.m_ClDummy]);

	m_vActions.clear();
	m_vPredictedStates.clear();
	m_ExecuteTick = 0;
	m_FireCounter = 0;
	m_LastIssuedAction = CTasAction();
	m_HasLastIssuedAction = false;
	m_StarvedTicks = 0;
	m_LastPlanningMs = 0;
	m_aLastPlannerIssue[0] = '\0';
	m_Enabled = true;
	m_State = TAS_STATE_EXECUTING;

	RebuildDebugPath();

	PrefetchNextMacro();

	vec2 Goal = ResolveGoal();
	char aBuf[128];
	str_format(aBuf, sizeof(aBuf), "tas started to %.2f %.2f", Goal.x / 32.0f, Goal.y / 32.0f);
	Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", aBuf);
}

void CTasNet::Stop()
{
	ResetRuntimePlannerState();

	m_State = TAS_STATE_IDLE;
	m_Enabled = false;
	m_ExecuteTick = 0;
	m_FireCounter = 0;
	m_vActions.clear();
	m_vPredictedStates.clear();
	m_vDebugPath.clear();
	m_LastIssuedAction = CTasAction();
	m_HasLastIssuedAction = false;
	m_StarvedTicks = 0;
	m_LastPlanningMs = 0;
	m_aLastPlannerIssue[0] = '\0';
	Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "tas stopped");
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
		m_State = TAS_STATE_PAUSED;
}

void CTasNet::Resume()
{
	if(m_State == TAS_STATE_PAUSED)
		m_State = TAS_STATE_EXECUTING;
}

void CTasNet::BeginPointSelection()
{
	m_Enabled = true;
	m_State = TAS_STATE_SELECTING_POINT;
	Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "click to select target point");
}

void CTasNet::SetTargetPoint(const vec2 &Pos)
{
	m_TargetPos = Pos;
	m_HasTarget = true;
	ResetRuntimePlannerState();
	m_LastPathBuildTick = -1;
	m_LastPathStart = vec2(0.0f, 0.0f);
	m_LastPathGoal = m_TargetPos;
	m_LastPlanningMs = 0;
	m_aLastPlannerIssue[0] = '\0';

	char aBuf[128];
	str_format(aBuf, sizeof(aBuf), "tas target set to tile (%d, %d)",
		(int)(m_TargetPos.x / 32.0f), (int)(m_TargetPos.y / 32.0f));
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
	m_LastIssuedAction = CTasAction();
	m_HasLastIssuedAction = false;
	m_StarvedTicks = 0;
	m_LastPlanningMs = 0;
	m_aLastPlannerIssue[0] = '\0';
	ResetRuntimePlannerState();
	Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "tas target point cleared");
}

void CTasNet::SetDebug(int Debug)
{
	m_Debug = std::clamp(Debug, 0, 2);

	if(m_Debug >= 1)
		RebuildDebugPath();
	else
		m_vDebugPath.clear();

	char aBuf[64];
	str_format(aBuf, sizeof(aBuf), "tas debug = %d", m_Debug);
	Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", aBuf);
}

void CTasNet::SetComputedPath(const std::vector<CTasAction> &vActions)
{
	m_vActions = vActions;
	m_ExecuteTick = 0;
	m_FireCounter = 0;
	m_vPredictedStates.clear();
	m_vDebugPath.clear();
	m_LastIssuedAction = CTasAction();
	m_HasLastIssuedAction = false;
	m_StarvedTicks = 0;
	m_LastPlanningMs = 0;
	m_aLastPlannerIssue[0] = '\0';

	if(m_vActions.empty())
	{
		m_State = TAS_STATE_IDLE;
		m_Enabled = false;
		Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "tas path is empty");
		return;
	}

	CTasState Current = GetCurrentState();
	for(const auto &Action : m_vActions)
	{
		Current = m_Simulator.Simulate(Current, Action);
		m_vPredictedStates.push_back(Current);
	}

	m_State = TAS_STATE_EXECUTING;
	m_Enabled = true;

	char aBuf[64];
	str_format(aBuf, sizeof(aBuf), "tas path ready: %d ticks", (int)m_vActions.size());
	Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", aBuf);
}

void CTasNet::OnInputConsumed()
{
	if(m_State != TAS_STATE_EXECUTING)
		return;

	++m_ExecuteTick;
	if(m_ExecuteTick >= (int)m_vActions.size())
		m_ExecuteTick = (int)m_vActions.size();
	else if((int)m_vActions.size() - m_ExecuteTick <= 8)
		PrefetchNextMacro();
}

bool CTasNet::FillInput(CNetObj_PlayerInput *pInput)
{
	if(!pInput)
		return false;
	if(m_State != TAS_STATE_EXECUTING)
		return false;
	if(m_ExecuteTick < 0 || m_ExecuteTick >= (int)m_vActions.size())
	{
		if(!m_HasLastIssuedAction)
		{
			if(!m_HasTarget)
				return false;

			const CTasState Current = GetCurrentState();
			if(!Current.m_Alive)
				return false;

			const vec2 ToGoal = ResolveGoal() - Current.m_Pos;
			CTasAction Fallback;
			Fallback.m_Direction = ToGoal.x > 12.0f ? 1 : (ToGoal.x < -12.0f ? -1 : 0);
			Fallback.m_Jump = (Current.m_Grounded || Current.m_EndlessJump || !(Current.m_Jumped & 2)) && ToGoal.y < -24.0f;
			Fallback.m_Hook = false;
			Fallback.m_Fire = false;
			Fallback.m_WantedWeapon = Current.m_ActiveWeapon;
			Fallback.m_TargetAngle = std::atan2(ToGoal.y, ToGoal.x);
			m_LastIssuedAction = Fallback;
			m_HasLastIssuedAction = true;
		}

		mem_zero(pInput, sizeof(*pInput));

		const CTasAction &Action = m_LastIssuedAction;

		pInput->m_Direction = Action.m_Direction;
		pInput->m_Jump = Action.m_Jump ? 1 : 0;
		pInput->m_Hook = Action.m_Hook ? 1 : 0;
		pInput->m_WantedWeapon = Action.m_WantedWeapon;
		pInput->m_NextWeapon = 0;
		pInput->m_PrevWeapon = 0;
		pInput->m_PlayerFlags = PLAYERFLAG_PLAYING;

		if(Action.m_Fire)
			++m_FireCounter;

		pInput->m_Fire = m_FireCounter;
		pInput->m_TargetX = (int)(std::cos(Action.m_TargetAngle) * 100.0f);
		pInput->m_TargetY = (int)(std::sin(Action.m_TargetAngle) * 100.0f);

		if(!pInput->m_TargetX && !pInput->m_TargetY)
			pInput->m_TargetX = 1;

		return true;
	}

	mem_zero(pInput, sizeof(*pInput));

	const CTasAction &Action = m_vActions[m_ExecuteTick];
	m_LastIssuedAction = Action;
	m_HasLastIssuedAction = true;

	pInput->m_Direction = Action.m_Direction;
	pInput->m_Jump = Action.m_Jump ? 1 : 0;
	pInput->m_Hook = Action.m_Hook ? 1 : 0;
	pInput->m_WantedWeapon = Action.m_WantedWeapon;
	pInput->m_NextWeapon = 0;
	pInput->m_PrevWeapon = 0;
	pInput->m_PlayerFlags = PLAYERFLAG_PLAYING;

	if(Action.m_Fire)
		++m_FireCounter;

	pInput->m_Fire = m_FireCounter;
	pInput->m_TargetX = (int)(std::cos(Action.m_TargetAngle) * 100.0f);
	pInput->m_TargetY = (int)(std::sin(Action.m_TargetAngle) * 100.0f);

	if(!pInput->m_TargetX && !pInput->m_TargetY)
		pInput->m_TargetX = 1;

	return true;
}

CTasNet::ETasState CTasNet::GetState() const
{
	return m_State;
}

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

bool CTasNet::HasTarget() const
{
	return m_HasTarget;
}

vec2 CTasNet::GetTargetPos() const
{
	return m_TargetPos;
}

CTasState CTasNet::GetCurrentState() const
{
	CTasState State;
	State.m_Alive = false;

	if(!GameClient()->m_Snap.m_pLocalCharacter)
		return State;

	State.FromCore(GameClient()->m_PredictedChar);

	int LocalId = GameClient()->m_Snap.m_LocalClientId;
	if(LocalId >= 0 && LocalId < MAX_CLIENTS)
	{
		const CGameClient::CClientData &Client = GameClient()->m_aClients[LocalId];
		State.m_Jetpack = Client.m_Jetpack;
		State.m_Solo = Client.m_Solo;
		State.m_CollisionDisabled = Client.m_CollisionDisabled;
		State.m_EndlessHook = Client.m_EndlessHook;
		State.m_EndlessJump = Client.m_EndlessJump;
		State.m_HookHitDisabled = Client.m_HookHitDisabled;
		State.m_Super = Client.m_Super;
		State.m_DeepFrozen = Client.m_DeepFrozen;
		State.m_LiveFrozen = Client.m_LiveFrozen;
		State.m_IsInFreeze = Client.m_FreezeEnd > 0;
		State.m_FreezeTime = State.m_IsInFreeze ? 50 : 0;
	}

	State.m_Alive = true;
	State.m_Grounded = m_Simulator.IsGrounded(State);
	return State;
}
