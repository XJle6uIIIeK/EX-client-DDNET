#ifndef GAME_CLIENT_COMPONENTS_TASNET_RL_H
#define GAME_CLIENT_COMPONENTS_TASNET_RL_H

#include "tasnet_simulator.h"

#include <base/vmath.h>

#include <random>
#include <vector>

class CCollision;

struct CTasRLMacroAction
{
	int m_Ticks;
	int m_DirectionA;
	int m_DirectionB;
	int m_SwitchTick;
	int m_JumpTick;
	int m_HookStartTick;
	int m_HookStopTick;
	float m_AngleA;
	float m_AngleB;
	int m_AngleSwitchTick;
	bool m_Fire;
	int m_FireStartTick;
	int m_FireStopTick;
	int m_WantedWeapon;

	CTasRLMacroAction();
	bool operator==(const CTasRLMacroAction &Other) const;
};

struct CTasRLConfig
{
	float m_EpsilonStart;
	float m_EpsilonEnd;
	int m_EpsilonDecaySteps;
	int m_Seed;
	int m_MaxMacroCount;

	CTasRLConfig();
};

class CTasRLAgent
{
	CTasRLConfig m_Config;
	std::mt19937 m_Rng;
	CCollision *m_pCollision;
	bool m_Initialized;
	int m_DecisionSteps;
	float m_CurrentEpsilon;

	void AddMacro(std::vector<CTasRLMacroAction> &vOut, const CTasRLMacroAction &Macro) const;
	int SignDir(float V, float Eps) const;
	float NormalizeAngle(float A) const;
	float UpAngle(int Dir) const;

	float MacroHeuristicScore(const CTasState &State, const vec2 &Goal, const CTasRLMacroAction &Macro) const;
	void PruneMacroActions(const CTasState &State, const vec2 &Goal, std::vector<CTasRLMacroAction> &vMacros, int MaxCountOverride = -1) const;

	bool EvaluateCandidates(const CTasState &State, const vec2 &Goal, const std::vector<CTasRLMacroAction> &vCandidates, std::vector<float> &vOutScores,
		vec2 PathDir = vec2(0.0f, 0.0f),
		vec2 Waypoint1 = vec2(0.0f, 0.0f),
		vec2 Waypoint2 = vec2(0.0f, 0.0f)) const;

public:
	CTasRLAgent();

	void Init(CCollision *pCollision, const CTasRLConfig &Config);
	void RebindMap(CCollision *pCollision, bool ClearReplay = true);
	void ResetTraining();

	bool IsInitialized() const;
	const CTasRLConfig &Config() const;

	void BuildMacroActions(const CTasState &State, const vec2 &Goal, std::vector<CTasRLMacroAction> &vOut, int MaxCountOverride = -1) const;
	bool SimulateMacro(CTasSimulator &Simulator, const CTasState &Start, const CTasRLMacroAction &Macro, CTasState &OutState,
		std::vector<CTasAction> *pOutActions = nullptr, std::vector<CTasState> *pOutStates = nullptr) const;

	float Evaluate(const CTasState &State, const vec2 &Goal, const CTasRLMacroAction &Macro,
		vec2 PathDir = vec2(0.0f, 0.0f),
		vec2 Waypoint1 = vec2(0.0f, 0.0f),
		vec2 Waypoint2 = vec2(0.0f, 0.0f)) const;

	float EvaluateState(const CTasState &State, const vec2 &Goal,
		vec2 PathDir = vec2(0.0f, 0.0f),
		vec2 Waypoint1 = vec2(0.0f, 0.0f),
		vec2 Waypoint2 = vec2(0.0f, 0.0f)) const;

	bool SelectMacro(const CTasState &State, const vec2 &Goal, const std::vector<CTasRLMacroAction> &vCandidates, CTasRLMacroAction &OutMacro, bool Explore,
		vec2 PathDir = vec2(0.0f, 0.0f),
		vec2 Waypoint1 = vec2(0.0f, 0.0f),
		vec2 Waypoint2 = vec2(0.0f, 0.0f));

	void Remember(const CTasState &State, const vec2 &Goal, const CTasRLMacroAction &Action, float Reward, const CTasState &NextState, bool Done,
		vec2 PathDir, const vec2 &NextGoal, vec2 NextPathDir,
		vec2 Waypoint1, vec2 Waypoint2,
		vec2 NextWaypoint1, vec2 NextWaypoint2);

	bool TrainStep();

	void CaptureBestEvalModel();
	bool RestoreBestEvalModel();

	size_t ReplaySize() const;
	float Epsilon() const;
	void SetEpsilon(float Epsilon);
	void AdvanceEpsilon();
};

#endif
