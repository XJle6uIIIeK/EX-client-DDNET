#ifndef GAME_CLIENT_COMPONENTS_TASNET_SIMULATOR_H
#define GAME_CLIENT_COMPONENTS_TASNET_SIMULATOR_H

#include <base/vmath.h>

#include <game/gamecore.h>

#include <atomic>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <queue>
#include <thread>
#include <unordered_map>
#include <vector>
#include <array>

class CCollision;

struct CTasAction
{
	int m_Direction;
	bool m_Jump;
	bool m_Hook;
	bool m_Fire;
	int m_WantedWeapon;
	float m_TargetAngle;

	CTasAction();
	bool operator==(const CTasAction &Other) const;
};

struct CTasSwitchState
{
	int m_Number;
	bool m_Active;

	CTasSwitchState();
	CTasSwitchState(int Number, bool Active);
	bool operator==(const CTasSwitchState &Other) const;
	bool operator<(const CTasSwitchState &Other) const;
};

struct CTasProjectile
{
	vec2 m_Pos;
	vec2 m_StartPos;
	vec2 m_Direction;
	int m_Type;
	int m_LifeSpan;
	int m_StartTick;
	bool m_Explosive;
	float m_Curvature;
	float m_Speed;
	int m_BouncesLeft;

	CTasProjectile();
	bool operator==(const CTasProjectile &Other) const;
};

struct CTasState
{
	vec2 m_Pos;
	vec2 m_Vel;

	vec2 m_HookPos;
	vec2 m_HookDir;
	vec2 m_HookTeleBase;
	int m_HookTick;
	int m_HookState;
	bool m_NewHook;

	int m_Jumped;
	int m_JumpedTotal;
	int m_Jumps;

	int m_Direction;
	int m_Angle;

	int m_ActiveWeapon;
	bool m_aWeapons[NUM_WEAPONS];
	int m_aReloadTimer[NUM_WEAPONS];
	int m_AttackTick;

	bool m_Jetpack;
	bool m_CollisionDisabled;
	bool m_EndlessHook;
	bool m_EndlessJump;
	bool m_HookHitDisabled;
	bool m_Super;
	bool m_Solo;

	bool m_DeepFrozen;
	bool m_LiveFrozen;
	bool m_IsInFreeze;
	int m_FreezeTime;

	bool m_Grounded;
	bool m_Alive;

	int m_TuneZone;
	std::vector<CTasProjectile> m_vProjectiles;
	std::vector<CTasSwitchState> m_vSwitchStates;

	CTasState();
	void FromCore(const CCharacterCore &Core);
	void ToCore(CCharacterCore &Core) const;
	bool operator==(const CTasState &Other) const;
};

struct CTasStateActionHash
{
	size_t operator()(const std::pair<CTasState, CTasAction> &p) const;
};

struct CTasStateActionEqual
{
	bool operator()(const std::pair<CTasState, CTasAction> &a, const std::pair<CTasState, CTasAction> &b) const;
};

class CSimCache
{
	static constexpr size_t MAX_SIZE = 200000;
	static constexpr size_t SHARD_COUNT = 16;

	struct CKey
	{
		int m_PosX;
		int m_PosY;
		int m_VelX;
		int m_VelY;
		int m_HookPosX;
		int m_HookPosY;
		int m_HookDirX;
		int m_HookDirY;
		int m_HookTeleBaseX;
		int m_HookTeleBaseY;
		int m_HookTick;
		int m_HookState;
		int m_Jumped;
		int m_JumpedTotal;
		int m_Jumps;
		int m_Direction;
		int m_Angle;
		int m_ActiveWeapon;
		int m_AttackTick;
		std::array<int, NUM_WEAPONS> m_aReloadTimer;
		uint32_t m_WeaponsMask;
		unsigned char m_NewHook;
		unsigned char m_Jetpack;
		unsigned char m_CollisionDisabled;
		unsigned char m_EndlessHook;
		unsigned char m_EndlessJump;
		unsigned char m_HookHitDisabled;
		unsigned char m_Super;
		unsigned char m_Solo;
		unsigned char m_DeepFrozen;
		unsigned char m_LiveFrozen;
		unsigned char m_IsInFreeze;
		unsigned char m_Grounded;
		unsigned char m_Alive;
		int m_FreezeTime;
		int m_TuneZone;
		uint64_t m_SwitchHash;
		int m_SwitchCount;
		int m_ActionDirection;
		unsigned char m_ActionJump;
		unsigned char m_ActionHook;
		unsigned char m_ActionFire;
		int m_ActionWantedWeapon;
		int m_ActionAngle;

		bool operator==(const CKey &Other) const;
	};

	struct CKeyHash
	{
		size_t operator()(const CKey &Key) const;
	};

	struct CShard
	{
		std::unordered_map<CKey, CTasState, CKeyHash> m_Map;
		mutable std::mutex m_Mutex;
	};

	std::array<CShard, SHARD_COUNT> m_aShards;

	bool BuildKey(const CTasState &State, const CTasAction &Action, CKey &OutKey) const;
	size_t ShardIndex(const CKey &Key) const;

public:
	bool Get(const CTasState &State, const CTasAction &Action, CTasState &Out);
	void Put(const CTasState &State, const CTasAction &Action, const CTasState &Result);
	void Clear();
	size_t Size() const;
};

class CThreadPool
{
	std::vector<std::thread> m_vThreads;
	std::queue<std::function<void()>> m_Tasks;
	std::mutex m_Mutex;
	std::condition_variable m_Condition;
	std::condition_variable m_Done;
	std::atomic<bool> m_Stop;
	std::atomic<int> m_ActiveTasks;

public:
	CThreadPool(int NumThreads);
	~CThreadPool();

	void Submit(std::function<void()> Task);
	void WaitAll();
	int NumThreads() const { return (int)m_vThreads.size(); }
};

class CTasSimulatorWorker
{
	CCollision *m_pCollision;
	CWorldCore m_World;
	CTeamsCore m_Teams;
	CCharacterCore m_Core;
	CTuningParams m_Tuning;
	CTuningParams m_ZoneTuning;
	bool m_Initialized;

	std::vector<CTasSwitchState> m_vDefaultSwitchStates;
	std::vector<CTasSwitchState> m_vActiveSwitchStates;

	void ImportSwitchStates(const CTasState &State);
	void ExportSwitchStates(CTasState &State) const;

	void ProcessTiles(CTasState &State);
	void ProcessStoppers(CTasState &State);
	void ProcessSwitches(CTasState &State);
	void ProcessTeleports(CTasState &State, bool &PositionChanged);
	void ProcessSpeedups(CTasState &State);
	void ApplyTuneZone(CTasState &State);
	void CopyPersistentState(CTasState &Dst, const CTasState &Src) const;
	void HandleWeapons(CTasState &State, const CTasAction &Action, bool Frozen);

	vec2 ProjectileVelocityAtTime(const CTasProjectile &Proj, float Time) const;
	vec2 CalcProjectilePos(const CTasProjectile &Proj, float Time) const;
	bool SweepBoxCollision(const vec2 &From, const vec2 &To, float Radius, vec2 &OutHitPos, vec2 &OutNormal) const;
	void ApplyExplosionImpulse(CTasState &State, const vec2 &Center, float Radius, float Strength) const;
	void ApplyShotgunImpulse(CTasState &State, const vec2 &From, const vec2 &To, float Strength) const;
	void SimulateProjectiles(CTasState &State);

public:
	CTasSimulatorWorker();
	void Init(CCollision *pCollision, const CTuningParams &Tuning);
	void SetTuning(const CTuningParams &Tuning);
	void SetSwitchState(int Number, bool Active);
	bool GetSwitchState(int Number) const;
	void ClearSwitchStates();
	CTasState Simulate(const CTasState &Current, const CTasAction &Action);
	bool IsGrounded(const CTasState &State) const;
	bool IsInitialized() const { return m_Initialized; }
};

struct CPathGoal
{
	vec2 m_TargetPos;
	float m_Radius;
	bool m_AvoidFreeze;
	bool m_AvoidDeath;
	bool m_MustBeGrounded;
	float m_MaxTime;

	CPathGoal();
};

struct CTasPath
{
	std::vector<CTasAction> m_vActions;
	std::vector<CTasState> m_vStates;
	float m_Score;
	bool m_ReachedGoal;

	CTasPath();
};

class CTasSimulator
{
	CCollision *m_pCollision;
	CTuningParams m_Tuning;
	bool m_Initialized;

	CTasSimulatorWorker m_MainWorker;
	std::vector<std::unique_ptr<CTasSimulatorWorker>> m_vWorkers;
	std::unique_ptr<CThreadPool> m_pThreadPool;
	CSimCache m_Cache;
	int m_NumThreads;

	float ScoreState(const CTasState &State, const CPathGoal &Goal) const;
	std::vector<CTasAction> GenerateActionCandidates(int AngleSteps, bool IncludeFire) const;

public:
	CTasSimulator();
	~CTasSimulator();

	void Init(CCollision *pCollision, const CTuningParams &Tuning);
	void SetTuning(const CTuningParams &Tuning);

	CTasState Simulate(const CTasState &Current, const CTasAction &Action);
	CTasState SimulateCached(const CTasState &Current, const CTasAction &Action);

	struct CSimJob
	{
		CTasState m_Input;
		CTasAction m_Action;
		CTasState m_Result;
	};

	void SimulateBatch(std::vector<CSimJob> &vJobs);
	void SimulateBatchCached(std::vector<CSimJob> &vJobs);

	CTasPath SimulatePath(const CTasState &Start, const std::vector<CTasAction> &vActions);
	std::vector<CTasPath> EvaluatePaths(const CTasState &Start, const std::vector<std::vector<CTasAction>> &vCandidates);

	CTasAction FindBestAction(const CTasState &Current, const CPathGoal &Goal, int LookaheadTicks, int AngleSteps);
	CTasPath FindPath(const CTasState &Start, const CPathGoal &Goal, int MaxTicks, int BeamWidth);

	void SetSwitchState(int Number, bool Active);
	bool GetSwitchState(int Number) const;
	void ClearSwitchStates();
	void ClearCache();

	bool IsGrounded(const CTasState &State) const;
	CCollision *Collision() const { return m_pCollision; }
	const CTuningParams &Tuning() const { return m_Tuning; }
	int NumThreads() const { return m_NumThreads; }
	bool IsInitialized() const { return m_Initialized; }
	size_t CacheSize() const { return m_Cache.Size(); }
};

#endif