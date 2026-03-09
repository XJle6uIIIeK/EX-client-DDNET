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

struct CTasRLTransition
{
	CTasState m_State;
	vec2 m_Goal;
	vec2 m_NextGoal;
	vec2 m_PathDir;
	vec2 m_NextPathDir;
	vec2 m_Waypoint1;
	vec2 m_Waypoint2;
	vec2 m_NextWaypoint1;
	vec2 m_NextWaypoint2;
	CTasRLMacroAction m_Action;
	float m_Reward;
	CTasState m_NextState;
	bool m_Done;

	CTasRLTransition();
};

struct CTasRLConfig
{
	int m_WindowRadius;
	int m_Hidden1;
	int m_Hidden2;
	float m_LearningRate;
	float m_Gamma;
	float m_TargetBlend;
	int m_ReplayCapacity;
	int m_BatchSize;
	int m_WarmupTransitions;
	float m_EpsilonStart;
	float m_EpsilonEnd;
	int m_EpsilonDecaySteps;
	int m_TargetSyncInterval;
	int m_Seed;
	int m_MaxMacroCount;
	int m_ActionSampleCount;
	int m_HookRayCount;
	float m_HookRayLength;

	CTasRLConfig();
};

class CTasReplayBuffer
{
	std::vector<CTasRLTransition> m_vData;
	size_t m_Head;
	size_t m_Size;
	std::mt19937 m_Rng;

public:
	CTasReplayBuffer();

	void Init(size_t Capacity, int Seed);
	void Clear();
	void Push(const CTasRLTransition &Transition);
	bool Sample(size_t Count, std::vector<CTasRLTransition> &vOut);
	size_t Size() const;
	size_t Capacity() const;
};

class CTasRLFeatureEncoder
{
	CCollision *m_pCollision;
	int m_WindowRadius;
	int m_MapWidth;
	int m_MapHeight;
	int m_HookRayCount;
	float m_HookRayLength;
	std::vector<float> m_vTileFeatures;
	bool m_HasTileCache;

	bool EncodeTileAt(int TileX, int TileY, std::vector<float> &Out) const;
	int ScalarFeatureCount() const;
	int TileFeatureCount() const;
	float NormVel(float V, float Scale) const;
	float NormPos(float V, float Scale) const;
	bool MapIndexNoHook(int Index) const;
	void EncodeHookRays(const CTasState &State, std::vector<float> &Out) const;

public:
	CTasRLFeatureEncoder();

	void Init(CCollision *pCollision, int WindowRadius, int HookRayCount, float HookRayLength);
	int WindowRadius() const;
	int StateGoalFeatureSize() const;
	int MacroFeatureSize() const;
	int FeatureSize() const;

	void EncodeStateGoal(const CTasState &State, const vec2 &Goal, std::vector<float> &Out,
		vec2 PathDir = vec2(0.0f, 0.0f),
		vec2 Waypoint1 = vec2(0.0f, 0.0f),
		vec2 Waypoint2 = vec2(0.0f, 0.0f)) const;

	void EncodeMacro(const CTasRLMacroAction &Macro, std::vector<float> &Out) const;

	void EncodeStateGoalMacro(const CTasState &State, const vec2 &Goal, const CTasRLMacroAction &Macro, std::vector<float> &Out,
		vec2 PathDir = vec2(0.0f, 0.0f),
		vec2 Waypoint1 = vec2(0.0f, 0.0f),
		vec2 Waypoint2 = vec2(0.0f, 0.0f)) const;
};

class CTasRLNetwork
{
	std::vector<int> m_vLayers;
	std::vector<std::vector<float>> m_vWeights;
	std::vector<std::vector<float>> m_vBiases;
	std::vector<std::vector<float>> m_vMWeights;
	std::vector<std::vector<float>> m_vVWeights;
	std::vector<std::vector<float>> m_vMBiases;
	std::vector<std::vector<float>> m_vVBiases;
	int m_TrainStep;
	float m_Beta1;
	float m_Beta2;
	float m_Eps;

public:
	CTasRLNetwork();

	void Init(const std::vector<int> &vLayers, int Seed);
	bool IsInitialized() const;
	int InputSize() const;

	float Predict(const std::vector<float> &Input) const;
	void PredictBatch(const std::vector<std::vector<float>> &vInputs, std::vector<float> &vOutputs) const;
	float TrainBatch(const std::vector<std::vector<float>> &vInputs, const std::vector<float> &vTargets, float LearningRate);

	void SoftUpdateFrom(const CTasRLNetwork &Src, float Tau);
	void CopyFrom(const CTasRLNetwork &Src);

	bool Save(const char *pFilename) const;
	bool Load(const char *pFilename);
};

class CTasRLAgent
{
	CTasRLConfig m_Config;
	CTasRLFeatureEncoder m_Encoder;
	CTasRLNetwork m_Online;
	CTasRLNetwork m_Target;
	CTasRLNetwork m_BestEvalModel;
	CTasReplayBuffer m_Replay;
	std::mt19937 m_Rng;
	CCollision *m_pCollision;
	bool m_Initialized;
	bool m_HasBestEvalModel;
	int m_TrainingSteps;
	int m_TargetSyncCounter;
	float m_CurrentEpsilon;

	void AddMacro(std::vector<CTasRLMacroAction> &vOut, const CTasRLMacroAction &Macro) const;
	int SignDir(float V, float Eps) const;
	float NormalizeAngle(float A) const;
	float UpAngle(int Dir) const;
	float SlightUpAngle(int Dir) const;

	float MacroHeuristicScore(const CTasState &State, const vec2 &Goal, const CTasRLMacroAction &Macro) const;
	void PruneMacroActions(const CTasState &State, const vec2 &Goal, std::vector<CTasRLMacroAction> &vMacros) const;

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
	CTasRLFeatureEncoder &Encoder();
	const CTasRLFeatureEncoder &Encoder() const;

	void BuildMacroActions(const CTasState &State, const vec2 &Goal, std::vector<CTasRLMacroAction> &vOut) const;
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

	bool SaveModel(const char *pFilename) const;
	bool LoadModel(const char *pFilename);
};

#endif