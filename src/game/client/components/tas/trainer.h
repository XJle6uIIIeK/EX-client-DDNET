#ifndef GAME_CLIENT_COMPONENTS_TAS_TRAINER_H
#define GAME_CLIENT_COMPONENTS_TAS_TRAINER_H

/**
 * @file trainer.h
 * @brief Trainer — curriculum learning, episodes, training statistics
 * 
 * Улучшения над оригиналом:
 * - Использует новые типы из types.h (CState, CAction, CMacroAction)
 * - Зависит от новых компонентов: CSimulator, CAgent, CPathfinder
 * - Нет зависимости от удалённых tasnet_*.h файлов
 */

#include "config.h"
#include "types.h"

#include <base/vmath.h>

#include <random>
#include <vector>

class CCollision;

namespace tas
{

// Forward declarations
class CSimulator;
class CAgent;
class CPathfinder;

// NOTE: CEpisodeStep and CEpisodeResult are defined in types.h

struct CTrainingStats
{
	int m_Episodes = 0;
	int m_Successes = 0;
	int m_TotalDecisionSteps = 0;
	int m_TotalTicks = 0;
	int m_TrainUpdates = 0;
	float m_LastEpisodeReward = 0.0f;
	float m_AverageEpisodeReward = 0.0f;
	float m_CurrentEpsilon = 0.0f;
	size_t m_ReplaySize = 0;
	float m_LastEvalSuccessRate = 0.0f;
	float m_BestEvalSuccessRate = 0.0f;
	bool m_LastEpisodeSuccess = false;
	std::vector<vec2> m_vLastEpisodePath;

	CTrainingStats() = default;
};

// ============================================================================
// CTrainer
// ============================================================================

class CTrainer
{
	struct CEvalTask
	{
		CState m_Start;
		vec2 m_Goal = vec2(0.0f, 0.0f);
	};

	CSimulator *m_pSimulator;
	CCollision *m_pCollision;
	CAgent *m_pAgent;
	CPathfinder *m_pTeacher;
	int m_Width = 0;
	int m_Height = 0;
	int m_SubWidth = 0;
	int m_SubHeight = 0;
	bool m_Initialized = false;
	CTrainerConfig m_Config;
	std::mt19937 m_Rng;
	int m_CurriculumStage = 0;
	int m_CurriculumWindowEpisodes = 0;
	int m_CurriculumWindowSuccesses = 0;
	int m_EpisodesSinceEval = 0;
	int m_EvalsWithoutImprovement = 0;
	float m_BestEvalSuccessRate = 0.0f;
	float m_LastEvalSuccessRate = 0.0f;
	int m_TrainStepCounter = 0;
	bool m_MapCacheBuilt = false;
	bool m_EvalTasksBuilt = false;

	std::vector<unsigned char> m_vSubPassable;
	std::vector<unsigned char> m_vSubGrounded;
	std::vector<unsigned char> m_vSubFinish;
	std::vector<int> m_vSubDistance;
	std::vector<vec2> m_vSpawnPoints;
	std::vector<vec2> m_vGoalPoints;
	std::vector<vec2> m_vLastDebugPath;
	std::vector<CEvalTask> m_vEvalTasks;

	// ----------------------------------------------------------------
	// Sub-cell helpers
	// ----------------------------------------------------------------
	bool SubCellInBounds(int X, int Y) const;
	int SubCellIndex(int X, int Y) const;
	vec2 SubCellCenter(int X, int Y) const;
	bool SubCellSafe(int X, int Y) const;
	bool SubCellGrounded(int X, int Y) const;
	bool SubCellFinish(int X, int Y) const;

	// ----------------------------------------------------------------
	// Collision helpers
	// ----------------------------------------------------------------
	void CollectTouchedIndices(const vec2 &Pos, int (&aIndices)[5]) const;
	bool MapIndexDeath(int Index) const;
	bool MapIndexFreeze(int Index) const;
	bool MapIndexFinish(int Index) const;

	bool IsPosInDeath(const vec2 &Pos) const;
	bool IsPosInFreeze(const vec2 &Pos) const;
	bool IsPosInFinish(const vec2 &Pos) const;
	bool IsPosSafe(const vec2 &Pos) const;
	bool IsGroundedPos(const vec2 &Pos) const;
	bool FrozenState(const CState &State) const;

	// ----------------------------------------------------------------
	// Map cache & distance field
	// ----------------------------------------------------------------
	void BuildMapCache();
	void BuildEvalTasks();
	bool EnsureMapCacheBuilt();
	bool EnsureEvalTasksBuilt();

	vec2 FindNearestSafeSubCell(const vec2 &Pos, int MaxRadiusTiles) const;
	void CollectGoalSubCells(const vec2 &Goal, std::vector<int> &vGoals) const;
	bool BuildDistanceField(const vec2 &Goal);
	int DistanceAtPos(const vec2 &Pos) const;

	// ----------------------------------------------------------------
	// Policy / task sampling
	// ----------------------------------------------------------------
	vec2 SelectPolicyGoal(const vec2 &Pos, const vec2 &FinalGoal) const;
	CState MakeStartState(const vec2 &Pos) const;
	bool SampleRandomTask(CState &OutStart, vec2 &OutGoal);
	int CurrentCurriculumMaxGoalDistance() const;
	void UpdateCurriculum(bool Success);

	// ----------------------------------------------------------------
	// Eval
	// ----------------------------------------------------------------
	void RunEvaluation();
	bool RunEvalTask(const CState &Start, const vec2 &Goal, CEpisodeResult &OutEpisode);

	// ----------------------------------------------------------------
	// Reward
	// ----------------------------------------------------------------
	bool GoalReached(const CState &State, const vec2 &Goal) const;
	bool HasProgress(const CState &Before, const CState &After, const vec2 &Goal, const std::vector<vec2> *pPath = nullptr) const;
	float ComputeReward(const CState &Before, const CState &After, const vec2 &Goal, int TicksUsed, bool Done, bool Success, const std::vector<vec2> *pPath = nullptr) const;
	float ComputeTransitionPenaltyFromStates(const std::vector<CState> &vStates) const;

	// ----------------------------------------------------------------
	// Macro selection / teacher matching / hindsight
	// ----------------------------------------------------------------
	bool ChooseMacro(const CState &State, const vec2 &Goal, bool Explore, CMacroAction &OutMacro,
		vec2 PathDir = vec2(0.0f, 0.0f),
		vec2 Waypoint1 = vec2(0.0f, 0.0f),
		vec2 Waypoint2 = vec2(0.0f, 0.0f));
	void ApplyHindsight(CEpisodeResult &Episode);

	bool MatchTeacherMacro(
		const CState &State,
		const vec2 &Goal,
		const std::vector<CState> &vTeacherStates,
		int TeacherTick,
		CMacroAction &OutMacro,
		CState &OutNextState,
		int &OutConsumedTicks,
		std::vector<CAction> *pOutActions,
		std::vector<CState> *pOutStates);

	bool RunTeacherEpisode(CEpisodeResult &OutEpisode);

	// ----------------------------------------------------------------
	// Debug path helper (simple BFS-based path for visualization)
	// ----------------------------------------------------------------
	bool BuildDebugPathInternal(const vec2 &Start, const vec2 &Goal, std::vector<vec2> &vOutPath);

	// ----------------------------------------------------------------
	// Public API
	// ----------------------------------------------------------------
public:
	CTrainer();

	void Init(CSimulator *pSimulator, CCollision *pCollision, CAgent *pAgent, const CTrainerConfig &Config);
	void MaybeTrainAgent(int UpdatesPerCall, int TrainEverySteps);
	void SetTeacher(CPathfinder *pTeacher);

	bool IsInitialized() const;
	bool RunEpisode(CEpisodeResult &OutEpisode, bool Explore);
	bool TrainEpisodes(int EpisodeCount, CTrainingStats &OutStats);
	bool BuildDebugPath(const vec2 &Start, const vec2 &Goal, std::vector<vec2> &vOutPath);
	bool PlanPath(const CState &Start, const vec2 &Goal, std::vector<CAction> &vOutActions, std::vector<CState> &vOutStates, int MaxDecisionSteps);

	const std::vector<vec2> &LastDebugPath() const;
	const CTrainerConfig &Config() const;
	void SelectPolicyContext(const vec2 &Pos, const vec2 &FinalGoal, vec2 &OutGoal, vec2 &OutWaypoint1, vec2 &OutWaypoint2, vec2 &OutPathDir) const;
};

} // namespace tas

#endif // GAME_CLIENT_COMPONENTS_TAS_TRAINER_H
