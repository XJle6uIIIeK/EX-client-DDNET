#ifndef GAME_CLIENT_COMPONENTS_TASNET_PATHFINDER_H
#define GAME_CLIENT_COMPONENTS_TASNET_PATHFINDER_H

#include "tasnet_simulator.h"

#include <base/vmath.h>

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>

class CCollision;

class CTasPathfinder
{
public:
	CTasPathfinder();
	~CTasPathfinder();

	void Init(CTasSimulator *pSimulator, CCollision *pCollision);
	void SetLogLevel(int Level);
	void SetMaxThreads(int Threads);
	void SetThreadSimulators(const std::vector<CTasSimulator *> &vSimulators);
	void SetSubDiv(int SubDiv);

	bool FindPath(
		const CTasState &Start,
		const vec2 &Target,
		std::vector<CTasAction> &vOutActions,
		std::vector<CTasState> &vOutStates,
		std::vector<vec2> &vOutGridPath);

	std::vector<vec2> FindGridPath(const vec2 &Start, const vec2 &End);

private:
	static constexpr int FIELD_INF = 1 << 29;
	static constexpr int MAX_SIMS_TOTAL = 120000000;

	struct CSubCell
	{
		int m_Index;
		int m_Dist;
	};

	struct CMacroAction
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
	};

	struct CNodeKey
	{
		int m_PX;
		int m_PY;
		int m_VX;
		int m_VY;
		unsigned char m_Grounded;
		unsigned char m_HookState;
		unsigned char m_Jumped;
		unsigned char m_Direction;

		bool operator==(const CNodeKey &Other) const
		{
			return m_PX == Other.m_PX &&
			       m_PY == Other.m_PY &&
			       m_VX == Other.m_VX &&
			       m_VY == Other.m_VY &&
			       m_Grounded == Other.m_Grounded &&
			       m_HookState == Other.m_HookState &&
			       m_Jumped == Other.m_Jumped &&
			       m_Direction == Other.m_Direction;
		}
	};

	struct CNodeKeyHash
	{
		size_t operator()(const CNodeKey &K) const
		{
			size_t H = 1469598103934665603ull;
			auto Mix = [&](uint64_t V) {
				H ^= (size_t)V + 0x9e3779b97f4a7c15ull + (H << 6) + (H >> 2);
			};

			Mix((uint32_t)K.m_PX);
			Mix((uint32_t)K.m_PY);
			Mix((uint32_t)K.m_VX);
			Mix((uint32_t)K.m_VY);
			Mix(K.m_Grounded);
			Mix(K.m_HookState);
			Mix(K.m_Jumped);
			Mix(K.m_Direction);
			return H;
		}
	};

	struct CSearchNode
	{
		CTasState m_State;
		int m_Parent;
		CMacroAction m_Macro;
		int m_Field;
		float m_GoalDist;
		float m_Score;
		int m_Depth;
	};

	int m_LogLevel;
	CTasSimulator *m_pSimulator;
	CCollision *m_pCollision;
	int m_Width;
	int m_Height;
	int m_SubDiv;
	int m_SubWidth;
	int m_SubHeight;

	std::vector<vec2> m_vGuidePath;
	std::vector<unsigned char> m_vPassable;
	std::vector<unsigned char> m_vDeath;
	std::vector<unsigned char> m_vFreeze;
	std::vector<unsigned char> m_vFinish;
	std::vector<int> m_vDistance;

	std::vector<unsigned char> m_vSubPassable;
	std::vector<unsigned char> m_vSubGrounded;
	std::vector<unsigned short> m_vSubDanger;
	std::vector<int> m_vSubDistance;

	bool m_CacheBuilt;
	int m_SimBudgetUsed;

	int m_MaxThreads;
	std::vector<CTasSimulator *> m_vThreadSimulators;

	uint64_t m_FieldBuildSerial;

	std::vector<std::thread> m_vPoolThreads;
	std::deque<std::function<void()>> m_vJobs;
	std::mutex m_ThreadPoolMutex;
	std::condition_variable m_ThreadPoolCv;
	std::condition_variable m_ThreadPoolDoneCv;
	bool m_ThreadPoolStop;
	int m_WorkerThreadCount;
	int m_JobsPending;

	void Log(int Level, const char *pFmt, ...) const;

	void BuildCache();
	void BuildSubGrid();

	bool CellInBounds(int X, int Y) const;
	int CellIndex(int X, int Y) const;
	vec2 CellCenter(int X, int Y) const;

	bool SubCellInBounds(int X, int Y) const;
	int SubCellIndex(int X, int Y) const;
	vec2 SubCellCenter(int X, int Y) const;
	bool SubCellPassable(int X, int Y) const;
	bool SubCellSafe(int X, int Y) const;
	bool SubCellGrounded(int X, int Y) const;

	bool SampleGuidePath(const vec2 &Pos, float &OutProgress, float &OutDistance, vec2 &OutDir) const;
	float ScoreGuidePathFollow(const CTasState &CurState, const CTasState &NextState, const vec2 &Target) const;

	bool CellDeath(int X, int Y) const;
	bool CellFreeze(int X, int Y) const;
	bool CellFinish(int X, int Y) const;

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

	int DistanceAtCell(int X, int Y) const;
	int DistanceAtPos(const vec2 &Pos) const;
	int DangerPenaltyAtSubCell(int X, int Y) const;

	vec2 FindNearestPassable(vec2 Pos, int MaxRadius) const;
	bool HasLineClear(const vec2 &From, const vec2 &To) const;

	void CollectGoalCells(const vec2 &Target, std::vector<int> &vGoals) const;
	bool BuildDistanceField(const vec2 &Target);

	bool GoalReached(const CTasState &State, const vec2 &Target) const;
	vec2 ComputeGradientDir(const vec2 &Pos) const;

	void BuildMacroActions(const CTasState &State, const vec2 &Target, std::vector<CMacroAction> &vOut) const;
	int MacroSimulationLimit(const CTasState &State, const vec2 &Target) const;
	void PruneMacros(const CTasState &State, const vec2 &Target, std::vector<CMacroAction> &vMacros) const;

	bool SimulateMacroOn(
		CTasSimulator *pSimulator,
		const CTasState &Start,
		const CMacroAction &Macro,
		CTasState &OutState,
		std::vector<CTasAction> *pOutActions = nullptr,
		std::vector<CTasState> *pOutStates = nullptr,
		int *pBudgetUsed = nullptr,
		int BudgetLimit = MAX_SIMS_TOTAL) const;

	bool SimulateMacro(
		const CTasState &Start,
		const CMacroAction &Macro,
		CTasState &OutState,
		std::vector<CTasAction> *pOutActions = nullptr,
		std::vector<CTasState> *pOutStates = nullptr,
		bool CountBudget = true);

	CNodeKey MakeNodeKey(const CTasState &State, float GoalDist) const;
	float ScoreNode(const CSearchNode &Cur, const CTasState &Next, const vec2 &Target) const;
	bool PreferNode(const CSearchNode &A, const CSearchNode &B) const;

	bool ReconstructNodePath(
		const CTasState &Start,
		const std::vector<CSearchNode> &vNodes,
		int NodeIndex,
		std::vector<CTasAction> &vOutActions,
		std::vector<CTasState> &vOutStates);

	bool PlanFallback(
		const CTasState &Start,
		const vec2 &Target,
		std::vector<CTasAction> &vOutActions,
		std::vector<CTasState> &vOutStates);

	bool PlanChunk(
		const CTasState &Start,
		const vec2 &Target,
		std::vector<CTasAction> &vOutActions,
		std::vector<CTasState> &vOutStates);

	std::vector<CTasSimulator *> CollectWorkerSimulators(int WorkItems) const;
	vec2 PickGuideLookAhead(const vec2 &Pos, const vec2 &FinalTarget, float LookAheadDist) const;

	void EnsureThreadPool();
	void ShutdownThreadPool();
	void EnqueueJob(std::function<void()> Job);
	void WaitAllJobs();
	void RunParallelRanges(
		const std::vector<CTasSimulator *> &vWorkers,
		int ItemCount,
		const std::function<void(int, int, int, CTasSimulator *)> &Fn);

	std::vector<vec2> BuildDebugPath(const vec2 &Start, const vec2 &Target) const;
};

#endif