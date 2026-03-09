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
#include <cmath>
#include <cstdlib>
#include <sstream>
#include <string>

namespace
{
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
	m_TrainEpisodesRemaining(0),
	m_TrainEpisodesPerSnapshot(32),
	m_TargetPos(0.0f, 0.0f)
{
	InitConfigs();
}

CTasNet::~CTasNet()
{
	ShutdownRuntimePlanner();
	m_TrainingWorker.Shutdown();
}

void CTasNet::InitConfigs()
{
	m_AgentConfig = CTasRLConfig();
	m_AgentConfig.m_WindowRadius = 5;
	m_AgentConfig.m_HookRayCount = 90;
	m_AgentConfig.m_HookRayLength = 380.0f;
	m_AgentConfig.m_Hidden1 = 512;
	m_AgentConfig.m_Hidden2 = 64;
	m_AgentConfig.m_LearningRate = 0.00025f;
	m_AgentConfig.m_Gamma = 0.99f;
	m_AgentConfig.m_TargetBlend = 0.005f;
	m_AgentConfig.m_ReplayCapacity = 50000;
	m_AgentConfig.m_BatchSize = 32;
	m_AgentConfig.m_WarmupTransitions = 5000;
	m_AgentConfig.m_EpsilonStart = 1.0f;
	m_AgentConfig.m_EpsilonEnd = 0.05f;
	m_AgentConfig.m_EpsilonDecaySteps = 200000;
	m_AgentConfig.m_TargetSyncInterval = 0;
	m_AgentConfig.m_Seed = 1337;
	m_AgentConfig.m_MaxMacroCount = 32;
	m_AgentConfig.m_ActionSampleCount = 8;

	m_TrainerConfig = CTasRLTrainerConfig();
	m_TrainerConfig.m_SubDiv = 2;
	m_TrainerConfig.m_GoalRadius = 28.0f;
	m_TrainerConfig.m_MaxDecisionSteps = 64;
	m_TrainerConfig.m_TrainUpdatesPerStep = 1;
	m_TrainerConfig.m_HindsightGoals = 4;
	m_TrainerConfig.m_MinGoalDistance = 32;
	m_TrainerConfig.m_MaxGoalDistance = 256;
	m_TrainerConfig.m_FieldProgressReward = 0.0f;
	m_TrainerConfig.m_DistProgressReward = 0.015f;
	m_TrainerConfig.m_PathProgressReward = 1.0f;
	m_TrainerConfig.m_GoalReward = 80.0f;
	m_TrainerConfig.m_DeathPenalty = 1000.0f;
	m_TrainerConfig.m_FreezePenalty = 20.0f;
	m_TrainerConfig.m_TimePenalty = 0.02f;
	m_TrainerConfig.m_StallPenalty = 0.5f;
	m_TrainerConfig.m_MaxStallSteps = 8;
	m_TrainerConfig.m_NoProgressPenalty = 0.25f;
	m_TrainerConfig.m_IdlePenalty = 0.35f;
	m_TrainerConfig.m_Seed = 7331;
	m_TrainerConfig.m_TeacherEpisodeProbability = 0.1f;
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
	m_TrainEpisodesRemaining = 0;
	m_vActions.clear();
	m_vPredictedStates.clear();
	m_vDebugPath.clear();
	m_LastTrainingStats = CTasRLTrainingStats();
	ResetRuntimePlannerState();
}

void CTasNet::InitRuntime()
{
	m_TrainingWorker.Shutdown();
	ShutdownRuntimePlanner();

	CCollision *pCollision = GameClient()->Collision();
	if(!pCollision)
	{
		ResetRuntime();
		return;
	}

	auto Tuning = GameClient()->m_aTuning[g_Config.m_ClDummy];
	m_Simulator.Init(pCollision, Tuning);

	if(!m_Agent.IsInitialized())
		m_Agent.Init(pCollision, m_AgentConfig);
	else
		m_Agent.RebindMap(pCollision, true);

	m_Teacher.SetSubDiv(m_TrainerConfig.m_SubDiv);
	m_Teacher.Init(&m_Simulator, pCollision);

	m_Trainer.Init(&m_Simulator, pCollision, &m_Agent, m_TrainerConfig);
	m_Trainer.SetTeacher(&m_Teacher);

	InitRuntimePlanner();

	m_TrainingWorker.Init(&m_Trainer, std::max(1, m_TrainEpisodesPerSnapshot));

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

		if(Job.m_StartState.m_Alive)
			Result.m_Success = BuildMacroWithSimulator(
				m_RuntimePlannerSimulator,
				Job.m_StartState,
				Job.m_PolicyGoal,
				Job.m_Waypoint1,
				Job.m_Waypoint2,
				Job.m_PathDir,
				Result.m_vActions,
				Result.m_vStates);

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
	m_BufferedNextMacro = CPlannerResult();
	m_HasBufferedNextMacro = false;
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

	m_Trainer.SelectPolicyContext(State.m_Pos, FinalGoal, OutGoal, OutWaypoint1, OutWaypoint2, OutPathDir);

	if(pOutPath)
		*pOutPath = std::move(vLocalPath);
}

void CTasNet::PrefetchNextMacro()
{
	if(m_TrainingWorker.IsActive() || !m_HasTarget || m_State != TAS_STATE_EXECUTING)
		return;
	if(m_vPredictedStates.empty())
		return;
	if(m_HasBufferedNextMacro)
		return;

	CTasState PredictedEnd = m_vPredictedStates.back();
	if(!PredictedEnd.m_Alive)
		return;

	vec2 PolicyGoal, Waypoint1, Waypoint2, PathDir;
	ResolvePolicyContext(PredictedEnd, PolicyGoal, Waypoint1, Waypoint2, PathDir, nullptr);
	QueuePlannerJob(PredictedEnd, PolicyGoal, Waypoint1, Waypoint2, PathDir);
}

void CTasNet::SyncTrainingStats()
{
	CTasRLTrainingStats Stats;
	while(m_TrainingWorker.FetchLatestStats(Stats))
		m_LastTrainingStats = Stats;

	m_TrainEpisodesRemaining = m_TrainingWorker.PendingEpisodes();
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

void CTasNet::ConTasTrain(IConsole::IResult *pResult, void *pUserData)
{
	CTasNet *pSelf = static_cast<CTasNet *>(pUserData);

	if(!pSelf->m_TrainingWorker.IsInitialized())
	{
		pSelf->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "training worker is not initialized");
		return;
	}

	const char *pLine = pResult->NumArguments() > 0 ? pResult->GetString(0) : "";
	const std::vector<std::string> vArgs = SplitArgs(pLine);

	if(vArgs.empty())
	{
		pSelf->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "usage: tas_train <episodes> | tas_train rate <n> | tas_train stop");
		return;
	}

	if(vArgs.size() == 1)
	{
		if(str_comp_nocase(vArgs[0].c_str(), "stop") == 0)
		{
			pSelf->m_TrainingWorker.ClearQueue();
			pSelf->SyncTrainingStats();

			if(pSelf->m_TrainingWorker.IsActive())
			{
				pSelf->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "training queue cleared, waiting current batch to finish");
			}
			else
			{
				if(pSelf->m_State == TAS_STATE_TRAINING)
				{
					pSelf->m_State = TAS_STATE_IDLE;
					pSelf->m_Enabled = false;
				}
				pSelf->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "training stopped");
			}
			return;
		}

		int Episodes = 0;
		if(TryParseInt(vArgs[0], Episodes))
		{
			Episodes = std::max(1, Episodes);

			pSelf->m_State = TAS_STATE_TRAINING;
			pSelf->m_Enabled = true;
			pSelf->m_vActions.clear();
			pSelf->m_vPredictedStates.clear();
			pSelf->m_ExecuteTick = 0;
			pSelf->m_FireCounter = 0;

			pSelf->m_TrainingWorker.SetBatchSize(std::max(1, pSelf->m_TrainEpisodesPerSnapshot));
			pSelf->m_TrainingWorker.QueueEpisodes(Episodes);
			pSelf->SyncTrainingStats();

			char aBuf[128];
			str_format(aBuf, sizeof(aBuf), "tas training queued: %d", pSelf->m_TrainingWorker.PendingEpisodes());
			pSelf->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", aBuf);
			return;
		}
	}

	if(vArgs.size() == 2 && str_comp_nocase(vArgs[0].c_str(), "rate") == 0)
	{
		int Rate = 0;
		if(TryParseInt(vArgs[1], Rate))
		{
			pSelf->m_TrainEpisodesPerSnapshot = std::clamp(Rate, 1, 1000);
			pSelf->m_TrainingWorker.SetBatchSize(pSelf->m_TrainEpisodesPerSnapshot);

			char aBuf[128];
			str_format(aBuf, sizeof(aBuf), "tas train rate = %d", pSelf->m_TrainEpisodesPerSnapshot);
			pSelf->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", aBuf);
			return;
		}
	}

	pSelf->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "usage: tas_train <episodes> | tas_train rate <n> | tas_train stop");
}

void CTasNet::ConTasEpsilon(IConsole::IResult *pResult, void *pUserData)
{
	CTasNet *pSelf = static_cast<CTasNet *>(pUserData);
	if(pSelf->m_TrainingWorker.IsActive())
	{
		pSelf->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "cannot change epsilon while training is active");
		return;
	}

	pSelf->m_Agent.SetEpsilon(pResult->GetFloat(0));

	char aBuf[128];
	str_format(aBuf, sizeof(aBuf), "tas epsilon = %.3f", pSelf->m_Agent.Epsilon());
	pSelf->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", aBuf);
}

void CTasNet::ConTasLoad(IConsole::IResult *pResult, void *pUserData)
{
	CTasNet *pSelf = static_cast<CTasNet *>(pUserData);
	if(pSelf->m_TrainingWorker.IsActive())
	{
		pSelf->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "cannot load model while training is active");
		return;
	}

	const bool Ok = pSelf->m_Agent.LoadModel(pResult->GetString(0));
	pSelf->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", Ok ? "tas model loaded" : "tas model load failed");
}

void CTasNet::ConTasSave(IConsole::IResult *pResult, void *pUserData)
{
	CTasNet *pSelf = static_cast<CTasNet *>(pUserData);
	if(pSelf->m_TrainingWorker.IsActive())
	{
		pSelf->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "cannot save model while training is active");
		return;
	}

	const bool Ok = pSelf->m_Agent.SaveModel(pResult->GetString(0));
	pSelf->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", Ok ? "tas model saved" : "tas model save failed");
}

void CTasNet::OnConsoleInit()
{
	Console()->Register("tas_toggle", "", CFGFLAG_CLIENT, ConTasToggle, this, "Toggle RL TAS");
	Console()->Register("tas_point", "?r", CFGFLAG_CLIENT, ConTasPoint, this, "tas_point | tas_point <x> <y> | tas_point clear");
	Console()->Register("tas_debug", "i", CFGFLAG_CLIENT, ConTasDebug, this, "Set TAS debug level");
	Console()->Register("tas_train", "?r", CFGFLAG_CLIENT, ConTasTrain, this, "tas_train <episodes> | tas_train rate <n> | tas_train stop");
	Console()->Register("tas_epsilon", "f", CFGFLAG_CLIENT, ConTasEpsilon, this, "Set exploration epsilon");
	Console()->Register("tas_load", "s", CFGFLAG_CLIENT, ConTasLoad, this, "Load RL model");
	Console()->Register("tas_save", "s", CFGFLAG_CLIENT, ConTasSave, this, "Save RL model");
}

void CTasNet::OnReset()
{
	m_TrainingWorker.ClearQueue();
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

bool CTasNet::AdoptBufferedMacro(const CTasState &Current)
{
	if(!m_HasBufferedNextMacro)
		return false;

	if(!PlannerStartStateCompatible(Current, m_BufferedNextMacro.m_StartState))
	{
		m_BufferedNextMacro = CPlannerResult();
		m_HasBufferedNextMacro = false;
		return false;
	}

	m_vActions = std::move(m_BufferedNextMacro.m_vActions);
	m_vPredictedStates = std::move(m_BufferedNextMacro.m_vStates);
	m_ExecuteTick = 0;
	m_BufferedNextMacro = CPlannerResult();
	m_HasBufferedNextMacro = false;
	return true;
}

bool CTasNet::PlannerStartStateCompatible(const CTasState &Current, const CTasState &Planned) const
{
	if(!Current.m_Alive || !Planned.m_Alive)
		return false;

	if(distance(Current.m_Pos, Planned.m_Pos) > 48.0f)
		return false;
	if(distance(Current.m_Vel, Planned.m_Vel) > 8.0f)
		return false;

	if(Current.m_Grounded != Planned.m_Grounded && distance(Current.m_Pos, Planned.m_Pos) > 16.0f)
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
	if(!Result.m_Success || Result.m_vActions.empty() || Result.m_vStates.empty())
		return;

	m_BufferedNextMacro = std::move(Result);
	m_HasBufferedNextMacro = true;
}

void CTasNet::QueuePlannerJob(const CTasState &Start, const vec2 &PolicyGoal, const vec2 &Waypoint1, const vec2 &Waypoint2, const vec2 &PathDir)
{
	if(m_TrainingWorker.IsActive() || !m_HasTarget || !Start.m_Alive)
		return;

	std::lock_guard<std::mutex> Lock(m_RuntimePlannerMutex);

	if(m_RuntimePlannerStop || m_RuntimePlannerHasJob || m_RuntimePlannerBusy || m_HasBufferedNextMacro)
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
	m_RuntimePlannerHasJob = true;

	m_RuntimePlannerCv.notify_one();
}

bool CTasNet::BuildMacroWithSimulator(CTasSimulator &Simulator, const CTasState &Start, const vec2 &PolicyGoal, const vec2 &Waypoint1, const vec2 &Waypoint2, const vec2 &PathDir,
	std::vector<CTasAction> &vOutActions, std::vector<CTasState> &vOutStates)
{
	vOutActions.clear();
	vOutStates.clear();

	if(!Simulator.IsInitialized() || !m_Agent.IsInitialized() || !Start.m_Alive)
		return false;

	std::vector<CTasRLMacroAction> vCandidates;
	m_Agent.BuildMacroActions(Start, PolicyGoal, vCandidates);
	if(vCandidates.empty())
		return false;

	CTasRLMacroAction BestMacro;
	if(!m_Agent.SelectMacro(Start, PolicyGoal, vCandidates, BestMacro, false, PathDir, Waypoint1, Waypoint2))
		return false;

	CTasState EndState;
	if(!m_Agent.SimulateMacro(Simulator, Start, BestMacro, EndState, &vOutActions, &vOutStates))
		return false;

	return !vOutActions.empty() && !vOutStates.empty();
}

bool CTasNet::BuildNextMacro()
{
	if(!m_Simulator.IsInitialized() || !m_Agent.IsInitialized() || !m_HasTarget)
		return false;
	if(m_TrainingWorker.IsActive())
		return false;

	CTasState Current = GetCurrentState();
	if(!Current.m_Alive)
		return false;
	if(HasReachedTarget(Current))
		return false;

	m_Simulator.SetTuning(GameClient()->m_aTuning[g_Config.m_ClDummy]);

	vec2 PolicyGoal, Waypoint1, Waypoint2, PathDir;
	ResolvePolicyContext(Current, PolicyGoal, Waypoint1, Waypoint2, PathDir, &m_vDebugPath);

	std::vector<CTasAction> vActions;
	std::vector<CTasState> vStates;
	if(!BuildMacroWithSimulator(m_Simulator, Current, PolicyGoal, Waypoint1, Waypoint2, PathDir, vActions, vStates))
		return false;

	m_vActions = std::move(vActions);
	m_vPredictedStates = std::move(vStates);
	m_ExecuteTick = 0;

	PrefetchNextMacro();
	return true;
}

void CTasNet::RebuildDebugPath()
{
	m_vDebugPath.clear();

	if(!m_HasTarget || !m_Trainer.IsInitialized() || m_TrainingWorker.IsActive())
		return;

	CTasState Current = GetCurrentState();
	if(!Current.m_Alive)
		return;

	vec2 Goal, Waypoint1, Waypoint2, PathDir;
	ResolvePolicyContext(Current, Goal, Waypoint1, Waypoint2, PathDir, &m_vDebugPath);
}

void CTasNet::OnNewSnapshot()
{
	SyncTrainingStats();

	if(m_State == TAS_STATE_TRAINING)
	{
		if(!m_TrainingWorker.IsActive() && m_TrainingWorker.PendingEpisodes() <= 0)
		{
			m_State = TAS_STATE_IDLE;
			m_Enabled = false;
			Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "tas training finished");
		}
		return;
	}

	if(!m_Simulator.IsInitialized() || !m_Agent.IsInitialized())
		return;

	m_Simulator.SetTuning(GameClient()->m_aTuning[g_Config.m_ClDummy]);

	if(m_State != TAS_STATE_EXECUTING)
		return;

	PumpPlannerResult();

	CTasState Current = GetCurrentState();
	if(!Current.m_Alive)
	{
		Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "player not alive");
		Stop();
		return;
	}

	if(HasReachedTarget(Current))
	{
		Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "target reached");
		Stop();
		return;
	}

	if(m_ExecuteTick >= (int)m_vActions.size())
	{
		if(!AdoptBufferedMacro(Current))
		{
			if(!BuildNextMacro())
			{
				Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "no next macro");
				Stop();
				return;
			}
		}
		else
		{
			RebuildDebugPath();
			PrefetchNextMacro();
		}
	}
	else if((int)m_vActions.size() - m_ExecuteTick <= 4)
	{
		PrefetchNextMacro();
	}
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

	if(m_vPredictedStates.empty() && m_vDebugPath.empty() && !DrawGoal && !(m_HasBufferedNextMacro && !m_BufferedNextMacro.m_vStates.empty()))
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

	if(m_HasBufferedNextMacro && !m_BufferedNextMacro.m_vStates.empty())
	{
		Graphics()->SetColor(0.7f, 1.0f, 0.7f, 0.35f);
		for(size_t i = 1; i < m_BufferedNextMacro.m_vStates.size(); i++)
		{
			const vec2 From = m_BufferedNextMacro.m_vStates[i - 1].m_Pos;
			const vec2 To = m_BufferedNextMacro.m_vStates[i].m_Pos;
			IGraphics::CLineItem Line(From.x, From.y, To.x, To.y);
			Graphics()->LinesDraw(&Line, 1);
		}

		for(size_t i = 0; i < m_BufferedNextMacro.m_vStates.size(); i++)
		{
			const CTasState &State = m_BufferedNextMacro.m_vStates[i];
			if(State.m_HookState == HOOK_FLYING || State.m_HookState == HOOK_GRABBED)
			{
				Graphics()->SetColor(1.0f, 0.7f, 0.2f, 0.25f);
				IGraphics::CLineItem Line(State.m_Pos.x, State.m_Pos.y, State.m_HookPos.x, State.m_HookPos.y);
				Graphics()->LinesDraw(&Line, 1);
			}
		}
	}

	Graphics()->LinesEnd();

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
		else if(m_HasBufferedNextMacro && !m_BufferedNextMacro.m_vStates.empty())
		{
			MarkerPos = m_BufferedNextMacro.m_vStates.front().m_Pos;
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

	char aBuf[256];
	float FontSize = 12.0f;
	float X = 10.0f;
	float Y = 50.0f;

	str_format(aBuf, sizeof(aBuf), "[TAS] %s", StateName());
	TextRender()->Text(X, Y, FontSize, aBuf);
	Y += FontSize + 2.0f;

	float Epsilon = m_TrainingWorker.IsActive() ? m_LastTrainingStats.m_CurrentEpsilon : m_Agent.Epsilon();
	int ReplaySize = m_TrainingWorker.IsActive() ? (int)m_LastTrainingStats.m_ReplaySize : (int)m_Agent.ReplaySize();

	str_format(aBuf, sizeof(aBuf), "Replay: %d", ReplaySize);
	TextRender()->Text(X, Y, FontSize, aBuf);
	Y += FontSize + 2.0f;

	str_format(aBuf, sizeof(aBuf), "Epsilon: %.3f", Epsilon);
	TextRender()->Text(X, Y, FontSize, aBuf);
	Y += FontSize + 2.0f;

	if(m_State == TAS_STATE_TRAINING || m_TrainingWorker.IsActive())
	{
		str_format(aBuf, sizeof(aBuf), "Train queue: %d", m_TrainingWorker.PendingEpisodes());
		TextRender()->Text(X, Y, FontSize, aBuf);
		Y += FontSize + 2.0f;

		str_format(aBuf, sizeof(aBuf), "Last train: ep=%d succ=%d avg=%.2f",
			m_LastTrainingStats.m_Episodes,
			m_LastTrainingStats.m_Successes,
			m_LastTrainingStats.m_AverageEpisodeReward);
		TextRender()->Text(X, Y, FontSize, aBuf);
		Y += FontSize + 2.0f;
	}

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

		if(!m_TrainingWorker.IsActive())
		{
			CTasState Current = GetCurrentState();
			if(Current.m_Alive)
			{
				float Dist = distance(Current.m_Pos, Goal);
				str_format(aBuf, sizeof(aBuf), "Distance: %.0f", Dist);
				TextRender()->Text(X, Y, FontSize, aBuf);
				Y += FontSize + 2.0f;
			}
		}
	}

	if(m_Debug >= 1 && !m_vDebugPath.empty())
	{
		str_format(aBuf, sizeof(aBuf), "Debug path: %d nodes", (int)m_vDebugPath.size());
		TextRender()->Text(X, Y, FontSize, aBuf);
		Y += FontSize + 2.0f;
	}
}

void CTasNet::Start()
{
	if(m_TrainingWorker.IsActive())
	{
		Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "cannot start while training is active");
		return;
	}

	if(!m_Simulator.IsInitialized() || !m_Agent.IsInitialized())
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
	m_Enabled = true;
	m_State = TAS_STATE_EXECUTING;

	if(m_Debug >= 1)
		RebuildDebugPath();

	if(!BuildNextMacro())
	{
		Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "failed to start");
		Stop();
		return;
	}

	vec2 Goal = ResolveGoal();
	char aBuf[128];
	str_format(aBuf, sizeof(aBuf), "tas started to %.2f %.2f", Goal.x / 32.0f, Goal.y / 32.0f);
	Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", aBuf);
}

void CTasNet::Stop()
{
	if(m_State == TAS_STATE_TRAINING || m_TrainingWorker.IsActive())
		m_TrainingWorker.ClearQueue();

	ResetRuntimePlannerState();

	m_State = TAS_STATE_IDLE;
	m_Enabled = false;
	m_ExecuteTick = 0;
	m_FireCounter = 0;
	m_TrainEpisodesRemaining = 0;
	m_vActions.clear();
	m_vPredictedStates.clear();
	m_vDebugPath.clear();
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

	char aBuf[128];
	str_format(aBuf, sizeof(aBuf), "tas target set to tile (%d, %d)",
		(int)(m_TargetPos.x / 32.0f), (int)(m_TargetPos.y / 32.0f));
	Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", aBuf);

	if(m_Debug >= 1 && !m_TrainingWorker.IsActive())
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
	ResetRuntimePlannerState();
	Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", "tas target point cleared");
}

void CTasNet::SetDebug(int Debug)
{
	m_Debug = std::clamp(Debug, 0, 2);

	if(m_Debug >= 1 && !m_TrainingWorker.IsActive())
		RebuildDebugPath();
	else
		m_vDebugPath.clear();

	char aBuf[64];
	str_format(aBuf, sizeof(aBuf), "tas debug = %d", m_Debug);
	Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tas", aBuf);
}

void CTasNet::SetComputedPath(const std::vector<CTasAction> &vActions)
{
	if(m_TrainingWorker.IsActive())
		return;

	m_vActions = vActions;
	m_ExecuteTick = 0;
	m_FireCounter = 0;
	m_vPredictedStates.clear();
	m_vDebugPath.clear();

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
	else if((int)m_vActions.size() - m_ExecuteTick <= 4)
		PrefetchNextMacro();
}

bool CTasNet::FillInput(CNetObj_PlayerInput *pInput)
{
	if(!pInput)
		return false;
	if(m_State != TAS_STATE_EXECUTING)
		return false;
	if(m_TrainingWorker.IsActive())
		return false;
	if(m_ExecuteTick < 0 || m_ExecuteTick >= (int)m_vActions.size())
		return false;

	mem_zero(pInput, sizeof(*pInput));

	const CTasAction &Action = m_vActions[m_ExecuteTick];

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
	case TAS_STATE_TRAINING: return "TRAINING";
	default: return "UNKNOWN";
	}
}

bool CTasNet::IsActive() const
{
	return m_State != TAS_STATE_IDLE || m_TrainingWorker.IsActive();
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
	if(!m_TrainingWorker.IsActive())
		State.m_Grounded = m_Simulator.IsGrounded(State);
	return State;
}