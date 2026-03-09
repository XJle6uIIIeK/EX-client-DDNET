#ifndef GAME_CLIENT_COMPONENTS_TASNET_H
#define GAME_CLIENT_COMPONENTS_TASNET_H

#include "tasnet_rl.h"
#include "tasnet_rl_trainer.h"
#include "tasnet_pathfinder.h"
#include "tasnet_simulator.h"
#include "tasnet_training_worker.h"

#include <base/vmath.h>

#include <game/client/component.h>
#include <game/client/components/console.h>

#include <condition_variable>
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
		TAS_STATE_PAUSED,
		TAS_STATE_TRAINING
	};

private:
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
	};

	struct CPlannerResult
	{
		uint64_t m_Generation = 0;
		uint64_t m_RequestId = 0;
		bool m_Success = false;
		CTasState m_StartState;
		std::vector<CTasAction> m_vActions;
		std::vector<CTasState> m_vStates;
	};

	ETasState m_State;
	bool m_Enabled;
	bool m_HasTarget;
	int m_Debug;
	int m_ExecuteTick;
	int m_FireCounter;
	int m_TrainEpisodesRemaining;
	int m_TrainEpisodesPerSnapshot;
	vec2 m_TargetPos;

	CTasSimulator m_Simulator;
	CTasSimulator m_RuntimePlannerSimulator;
	CTasRLAgent m_Agent;
	CTasRLTrainer m_Trainer;
	CTasPathfinder m_Teacher;
	CTasTrainingWorker m_TrainingWorker;
	CTasRLConfig m_AgentConfig;
	CTasRLTrainerConfig m_TrainerConfig;
	CTasRLTrainingStats m_LastTrainingStats;

	std::vector<CTasAction> m_vActions;
	std::vector<CTasState> m_vPredictedStates;
	std::vector<vec2> m_vDebugPath;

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
	CPlannerResult m_BufferedNextMacro;
	bool m_HasBufferedNextMacro = false;

	static void ConTasToggle(IConsole::IResult *pResult, void *pUserData);
	static void ConTasPoint(IConsole::IResult *pResult, void *pUserData);
	static void ConTasDebug(IConsole::IResult *pResult, void *pUserData);
	static void ConTasTrain(IConsole::IResult *pResult, void *pUserData);
	static void ConTasEpsilon(IConsole::IResult *pResult, void *pUserData);
	static void ConTasLoad(IConsole::IResult *pResult, void *pUserData);
	static void ConTasSave(IConsole::IResult *pResult, void *pUserData);

	void InitConfigs();
	void ResetRuntime();
	void InitRuntime();
	void SyncTrainingStats();
	vec2 ResolveGoal() const;
	void ResolvePolicyContext(const CTasState &State, vec2 &OutGoal, vec2 &OutWaypoint1, vec2 &OutWaypoint2, vec2 &OutPathDir, std::vector<vec2> *pOutPath = nullptr);
	bool HasReachedTarget(const CTasState &State) const;
	bool BuildMacroWithSimulator(CTasSimulator &Simulator, const CTasState &Start, const vec2 &PolicyGoal, const vec2 &Waypoint1, const vec2 &Waypoint2, const vec2 &PathDir,
		std::vector<CTasAction> &vOutActions, std::vector<CTasState> &vOutStates);
	bool BuildNextMacro();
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
	const CTasRLTrainingStats &LastTrainingStats() const { return m_LastTrainingStats; }
};
#endif