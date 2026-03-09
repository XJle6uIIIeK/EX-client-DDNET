#pragma once

#include "tasnet_rl.h"
#include "tasnet_debug_path.h"

#include <random>
#include <vector>

class CCollision;
class CTasSimulator;
class CTasPathfinder;

struct CTasRLTrainerConfig
{
	int m_SubDiv;
	float m_GoalRadius;
	int m_MaxDecisionSteps;
	int m_TrainUpdatesPerStep;
	int m_HindsightGoals;
	int m_MinGoalDistance;
	int m_MaxGoalDistance;
	float m_FieldProgressReward;
	float m_DistProgressReward;
	float m_PathProgressReward;
	float m_NoProgressPenalty;
	float m_IdlePenalty;
	float m_GoalReward;
	float m_DeathPenalty;
	float m_FreezePenalty;
	float m_TimePenalty;
	float m_StallPenalty;
	int m_MaxStallSteps;
	int m_Seed;
	float m_TeacherEpisodeProbability;
	int m_TeacherTrainUpdatesPerStep;
	float m_TeacherMatchMaxError;
	bool m_CurriculumEnabled;
	int m_CurriculumStartMaxGoalDistance;
	int m_CurriculumStepGoalDistance;
	int m_CurriculumAdvanceEpisodes;
	float m_CurriculumAdvanceSuccessRate;
	bool m_EvalEnabled;
	int m_EvalTaskCount;
	int m_EvalIntervalEpisodes;
	int m_EvalPatience;

	CTasRLTrainerConfig();
};

struct CTasRLEpisodeStep
{
	CTasState m_State;
	CTasRLMacroAction m_Macro;
	vec2 m_Goal;
	CTasState m_NextState;
	float m_Reward;
	bool m_Done;
	bool m_Success;
	int m_TicksUsed;
	std::vector<CTasAction> m_vActions;
	std::vector<CTasState> m_vStates;

	CTasRLEpisodeStep();
};

struct CTasRLEpisodeResult
{
	CTasState m_StartState;
	CTasState m_EndState;
	vec2 m_Goal;
	float m_TotalReward;
	int m_DecisionSteps;
	int m_TotalTicks;
	bool m_Success;
	bool m_Dead;
	std::vector<CTasRLEpisodeStep> m_vSteps;

	CTasRLEpisodeResult();
};

struct CTasRLTrainingStats
{
	int m_Episodes;
	int m_Successes;
	int m_TotalDecisionSteps;
	int m_TotalTicks;
	int m_TrainUpdates;
	float m_LastEpisodeReward;
	float m_AverageEpisodeReward;
	float m_CurrentEpsilon;
	int m_ReplaySize;
	float m_LastEvalSuccessRate;
	float m_BestEvalSuccessRate;

	CTasRLTrainingStats();
};

class CTasRLTrainer
{
	struct CEvalTask
	{
		CTasState m_Start;
		vec2 m_Goal;
	};

	CTasSimulator *m_pSimulator;
	CCollision *m_pCollision;
	CTasRLAgent *m_pAgent;
	CTasPathfinder *m_pTeacher;
	int m_Width;
	int m_Height;
	int m_SubWidth;
	int m_SubHeight;
	bool m_Initialized;
	CTasRLTrainerConfig m_Config;
	std::mt19937 m_Rng;
	int m_CurriculumStage;
	int m_CurriculumWindowEpisodes;
	int m_CurriculumWindowSuccesses;
	int m_EpisodesSinceEval;
	int m_EvalsWithoutImprovement;
	float m_BestEvalSuccessRate;
	float m_LastEvalSuccessRate;
	int m_TrainStepCounter;

	std::vector<unsigned char> m_vSubPassable;
	std::vector<unsigned char> m_vSubGrounded;
	std::vector<unsigned char> m_vSubFinish;
	std::vector<int> m_vSubDistance;
	std::vector<vec2> m_vSpawnPoints;
	std::vector<vec2> m_vGoalPoints;
	std::vector<vec2> m_vLastDebugPath;
	std::vector<CEvalTask> m_vEvalTasks;

	CTasDebugPath m_DebugPath;

	static constexpr int FIELD_INF = 1 << 29;

	bool SubCellInBounds(int X, int Y) const;
	int SubCellIndex(int X, int Y) const;
	vec2 SubCellCenter(int X, int Y) const;
	bool SubCellSafe(int X, int Y) const;
	bool SubCellGrounded(int X, int Y) const;
	bool SubCellFinish(int X, int Y) const;

	void CollectTouchedIndices(const vec2 &Pos, int (&aIndices)[5]) const;
	bool MapIndexDeath(int Index) const;
	bool MapIndexFreeze(int Index) const;
	bool MapIndexFinish(int Index) const;

	bool IsPosInDeath(const vec2 &Pos) const;
	bool IsPosInFreeze(const vec2 &Pos) const;
	bool IsPosInFinish(const vec2 &Pos) const;
	bool IsPosSafe(const vec2 &Pos) const;
	bool IsGroundedPos(const vec2 &Pos) const;
	bool FrozenState(const CTasState &State) const;

	void BuildMapCache();
	void BuildEvalTasks();
	vec2 FindNearestSafeSubCell(const vec2 &Pos, int MaxRadiusTiles) const;
	void CollectGoalSubCells(const vec2 &Goal, std::vector<int> &vGoals) const;
	bool BuildDistanceField(const vec2 &Goal);
	int DistanceAtPos(const vec2 &Pos) const;

	vec2 SelectPolicyGoal(const vec2 &Pos, const vec2 &FinalGoal) const;

	CTasState MakeStartState(const vec2 &Pos) const;
	bool SampleRandomTask(CTasState &OutStart, vec2 &OutGoal);
	int CurrentCurriculumMaxGoalDistance() const;
	void UpdateCurriculum(bool Success);
	bool RunEvalTask(const CTasState &Start, const vec2 &Goal, CTasRLEpisodeResult &OutEpisode);

	vec2 SelectPolicyPathDir(const vec2 &Pos, const vec2 &FinalGoal) const;

	float ComputeTransitionPenaltyFromStates(const std::vector<CTasState> &vStates) const;

	bool GoalReached(const CTasState &State, const vec2 &Goal) const;
	bool HasProgress(const CTasState &Before, const CTasState &After, const vec2 &Goal, const std::vector<vec2> *pPath = nullptr) const;
	float ComputeReward(const CTasState &Before, const CTasState &After, const vec2 &Goal, int TicksUsed, bool Done, bool Success, const std::vector<vec2> *pPath = nullptr) const;

	bool BuildBootstrapFeatures(const CTasState &State, const vec2 &Goal, std::vector<float> &OutFeatures, vec2 PathDir = vec2(0.0f, 0.0f), vec2 Waypoint1 = vec2(0.0f, 0.0f), vec2 Waypoint2 = vec2(0.0f, 0.0f)) const;
	bool ChooseMacro(const CTasState &State, const vec2 &Goal, bool Explore, CTasRLMacroAction &OutMacro, vec2 PathDir = vec2(0.0f, 0.0f), vec2 Waypoint1 = vec2(0.0f, 0.0f), vec2 Waypoint2 = vec2(0.0f, 0.0f));
	void ApplyHindsight(const CTasRLEpisodeResult &Episode);

	bool MatchTeacherMacro(
		const CTasState &State,
		const vec2 &Goal,
		const std::vector<CTasState> &vTeacherStates,
		int TeacherTick,
		CTasRLMacroAction &OutMacro,
		CTasState &OutNextState,
		int &OutConsumedTicks,
		std::vector<CTasAction> *pOutActions,
		std::vector<CTasState> *pOutStates);

	bool RunTeacherEpisode(CTasRLEpisodeResult &OutEpisode);

public:
	CTasRLTrainer();

	void Init(CTasSimulator *pSimulator, CCollision *pCollision, CTasRLAgent *pAgent, const CTasRLTrainerConfig &Config);
	void MaybeTrainAgent(int UpdatesPerCall, int TrainEverySteps);
	void SetTeacher(CTasPathfinder *pTeacher);

	bool IsInitialized() const;
	bool RunEpisode(CTasRLEpisodeResult &OutEpisode, bool Explore);
	bool TrainEpisodes(int EpisodeCount, CTasRLTrainingStats &OutStats);
	bool BuildDebugPath(const vec2 &Start, const vec2 &Goal, std::vector<vec2> &vOutPath);
	bool PlanPath(const CTasState &Start, const vec2 &Goal, std::vector<CTasAction> &vOutActions, std::vector<CTasState> &vOutStates, int MaxDecisionSteps);

	const std::vector<vec2> &LastDebugPath() const;
	const CTasRLTrainerConfig &Config() const;
	void SelectPolicyContext(const vec2 &Pos, const vec2 &FinalGoal, vec2 &OutGoal, vec2 &OutWaypoint1, vec2 &OutWaypoint2, vec2 &OutPathDir) const;
};