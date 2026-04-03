#ifndef GAME_CLIENT_COMPONENTS_TASNET_H
#define GAME_CLIENT_COMPONENTS_TASNET_H

#include "tasnet_rl.h"
#include "tasnet_rl_trainer.h"
#include "tasnet_pathfinder.h"
#include "tasnet_simulator.h"

#include <base/vmath.h>

#include <game/client/component.h>
#include <game/client/components/console.h>

#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

class CTasNet : public CComponent
{
public:
	enum ETasState
	{
		TAS_STATE_IDLE = 0,
		TAS_STATE_SELECTING_POINT,
		TAS_STATE_EXECUTING,
		TAS_STATE_PAUSED
	};

private:
	struct CPlannerDiagnostics
	{
		char m_aReason[128] = {0};
		float m_BestScore = 0.0f;
		int m_SafeCandidates = 0;
		int m_HazardousCandidates = 0;
		bool m_SelectedFreeze = false;
		bool m_SelectedDeath = false;
	};

	struct CPlannerSearchConfig
	{
		int m_TopK = 6;
		int m_BeamWidth = 3;
		int m_BeamDepth = 3;
		int m_RolloutDepth = 1;
		int m_MacroCount = 32;
		float m_BeamDiscount = 0.90f;
		bool m_Urgent = false;
	};

	struct CPlannerJob
	{
		uint64_t m_Generation = 0;
		uint64_t m_RequestId = 0;
		CTasState m_StartState;
		vec2 m_PolicyGoal = vec2(0.0f, 0.0f);
		vec2 m_Waypoint1 = vec2(0.0f, 0.0f);
		vec2 m_Waypoint2 = vec2(0.0f, 0.0f);
		vec2 m_PathDir = vec2(0.0f, 0.0f);
		CTuningParams m_Tuning;
		CPlannerSearchConfig m_Search;
	};

	struct CPlannerResult
	{
		uint64_t m_Generation = 0;
		uint64_t m_RequestId = 0;
		bool m_Success = false;
		CTasState m_StartState;
		std::vector<CTasAction> m_vActions;
		std::vector<CTasState> m_vStates;
		int m_PlanningMs = 0;
		CPlannerDiagnostics m_Diagnostics;
	};

	ETasState m_State;
	bool m_Enabled;
	bool m_HasTarget;
	int m_Debug;
	int m_ExecuteTick;
	int m_FireCounter;
	vec2 m_TargetPos;
	CTasAction m_LastIssuedAction;
	bool m_HasLastIssuedAction = false;
	int m_StarvedTicks = 0;

	CTasSimulator m_Simulator;
	CTasSimulator m_RuntimePlannerSimulator;
	CTasRLAgent m_Agent;
	CTasRLTrainer m_Trainer;
	CTasPathfinder m_Teacher;
	CTasRLTrainerConfig m_TrainerConfig;

	std::vector<CTasAction> m_vActions;
	std::vector<CTasState> m_vPredictedStates;
	std::vector<vec2> m_vDebugPath;
	int m_LastPathBuildTick = -1;
	vec2 m_LastPathStart = vec2(0.0f, 0.0f);
	vec2 m_LastPathGoal = vec2(0.0f, 0.0f);
	int m_PathRebuildInterval = 8;
	float m_PathRebuildMoveThreshold = 96.0f;
	int m_ProceduralTopK = 6;
	int m_ProceduralBeamWidth = 3;
	int m_ProceduralBeamDepth = 3;
	int m_ProceduralRolloutDepth = 1;
	int m_ProceduralMacroCount = 32;
	float m_ProceduralBeamDiscount = 0.90f;
	int m_ProceduralUrgentTopK = 4;
	int m_ProceduralUrgentBeamWidth = 2;
	int m_ProceduralUrgentBeamDepth = 2;
	int m_ProceduralUrgentRolloutDepth = 0;
	int m_ProceduralUrgentMacroCount = 20;
	int m_ProceduralUrgentHorizonTicks = 18;
	int m_LastPlanningMs = 0;
	int m_LastPlannerLogTick = -100000;
	char m_aLastPlannerIssue[256] = {0};

	std::thread m_RuntimePlannerThread;
	std::mutex m_RuntimePlannerMutex;
	std::condition_variable m_RuntimePlannerCv;
	bool m_RuntimePlannerStop = false;
	bool m_RuntimePlannerHasJob = false;
	bool m_RuntimePlannerBusy = false;
	bool m_RuntimePlannerHasResult = false;
	uint64_t m_RuntimePlannerGeneration = 1;
	uint64_t m_RuntimePlannerNextRequestId = 1;
	CPlannerJob m_RuntimePlannerJob;
	CPlannerResult m_RuntimePlannerResult;
	std::deque<CPlannerResult> m_vBufferedMacros;
	int m_PlannerBufferMax = 12;

	static void ConTasToggle(IConsole::IResult *pResult, void *pUserData);
	static void ConTasPoint(IConsole::IResult *pResult, void *pUserData);
	static void ConTasDebug(IConsole::IResult *pResult, void *pUserData);

	void InitConfigs();
	void ResetRuntime();
	void InitRuntime();
	vec2 ResolveGoal() const;
	void ResolvePolicyContext(const CTasState &State, vec2 &OutGoal, vec2 &OutWaypoint1, vec2 &OutWaypoint2, vec2 &OutPathDir, std::vector<vec2> *pOutPath = nullptr);
	bool HasReachedTarget(const CTasState &State) const;
	void CollectTouchedIndices(const vec2 &Pos, int (&aIndices)[5]) const;
	bool MapIndexDeath(int Index) const;
	bool MapIndexFreeze(int Index) const;
	float StateHazardPenalty(const CTasState &State, bool &OutNearFreeze, bool &OutNearDeath) const;
	void LogPlannerIssue(const char *pReason, const CTasState &State, const vec2 &Goal, const CTasRLMacroAction *pMacro = nullptr, float Score = 0.0f);
	int PlannedHorizonTicks() const;
	CPlannerSearchConfig BuildPlannerSearchConfig() const;
	float ScoreProceduralMacro(const CTasState &Start, const CTasState &End, const vec2 &PolicyGoal, const vec2 &Waypoint1, const vec2 &Waypoint2, const vec2 &PathDir,
		const std::vector<CTasState> &vStates, int DepthRemaining) const;
	float EvaluateProceduralBeam(CTasSimulator &Simulator, const CTasState &Start, const vec2 &PolicyGoal, const vec2 &Waypoint1, const vec2 &Waypoint2, const vec2 &PathDir,
		const CPlannerSearchConfig &Search, int DepthRemaining);
	float EvaluateGreedyRollout(CTasSimulator &Simulator, const CTasState &Start, const vec2 &PolicyGoal, const vec2 &Waypoint1, const vec2 &Waypoint2, const vec2 &PathDir,
		const CPlannerSearchConfig &Search, int DepthRemaining);
	bool SelectProceduralMacro(CTasSimulator &Simulator, const CTasState &Start, const vec2 &PolicyGoal, const vec2 &Waypoint1, const vec2 &Waypoint2, const vec2 &PathDir,
		const CPlannerSearchConfig &Search, std::vector<CTasAction> &vOutActions, std::vector<CTasState> &vOutStates, CPlannerDiagnostics *pOutDiagnostics = nullptr);
	bool BuildMacroWithSimulator(CTasSimulator &Simulator, const CTasState &Start, const vec2 &PolicyGoal, const vec2 &Waypoint1, const vec2 &Waypoint2, const vec2 &PathDir,
		const CPlannerSearchConfig &Search, std::vector<CTasAction> &vOutActions, std::vector<CTasState> &vOutStates, CPlannerDiagnostics *pOutDiagnostics = nullptr);
	void RebuildDebugPath();
	void RenderPath();
	void RenderHud();

	void InitRuntimePlanner();
	void ShutdownRuntimePlanner();
	void ResetRuntimePlannerState();
	void RuntimePlannerThreadMain();
	void QueuePlannerJob(const CTasState &Start, const vec2 &PolicyGoal, const vec2 &Waypoint1, const vec2 &Waypoint2, const vec2 &PathDir);
	void PumpPlannerResult();
	void PrefetchNextMacro();
	bool PlannerStartStateCompatible(const CTasState &Current, const CTasState &Planned) const;
	bool AdoptBufferedMacro(const CTasState &Current);

public:
	CTasNet();
	~CTasNet() override;

	bool m_DisableResync = true;

	int Sizeof() const override { return sizeof(*this); }

	void OnConsoleInit() override;
	void OnReset() override;
	void OnMapLoad() override;
	void OnNewSnapshot() override;
	void OnRender() override;

	vec2 CursorWorldPos() const;
	CTasState GetCurrentState() const;

	void Start();
	void Stop();
	void Toggle();
	void Pause();
	void Resume();
	void BeginPointSelection();
	void SetTargetPoint(const vec2 &Pos);
	void ClearTargetPoint();
	void SetDebug(int Debug);
	void SetComputedPath(const std::vector<CTasAction> &vActions);
	void OnInputConsumed();

	bool FillInput(CNetObj_PlayerInput *pInput);

	ETasState GetState() const;
	const char *StateName() const;
	bool IsActive() const;
	bool IsExecuting() const;
	bool HasControl() const;
	bool HasTarget() const;
	vec2 GetTargetPos() const;

	CTasSimulator &Simulator() { return m_Simulator; }
	CTasRLAgent &Agent() { return m_Agent; }
	CTasRLTrainer &Trainer() { return m_Trainer; }

	const std::vector<CTasState> &GetPredictedStates() const { return m_vPredictedStates; }
	const std::vector<vec2> &GetDebugPath() const { return m_vDebugPath; }
	int GetExecuteTick() const { return m_ExecuteTick; }
	int GetTotalTicks() const { return (int)m_vActions.size(); }
};
#endif
