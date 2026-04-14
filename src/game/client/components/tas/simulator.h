#ifndef GAME_CLIENT_COMPONENTS_TAS_SIMULATOR_H
#define GAME_CLIENT_COMPONENTS_TAS_SIMULATOR_H

#include "config.h"
#include "types.h"
#include "thread_pool.h"

#include <base/vmath.h>
#include <game/gamecore.h>

#include <array>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

class CCollision;

/**
 * @file simulator.h
 * @brief Детерминированный симулятор состояния с кешированием
 * 
 * Улучшения над оригиналом:
 * - Sharded cache с защитой от переполнения
 * - Thread pool для параллельных симуляций
 * - Валидация входных данных
 * - Чёткое разделение: Worker (один поток) vs Simulator (multi-thread)
 */

namespace tas
{

// ============================================================================
// Sim Cache — sharded кеш для снижения contention
// ============================================================================

class CSimCache
{
	struct CKey
	{
		// Квантованные значения для хеширования
		int m_PosX, m_PosY;
		int m_VelX, m_VelY;
		int m_HookState, m_HookTick;
		int m_Jumped, m_Jumps;
		int m_Direction;
		int m_Grounded, m_Alive;
		uint32_t m_WeaponsMask;
		uint64_t m_SwitchHash;
		int m_ActionDirection;
		bool m_ActionJump, m_ActionHook;
		int m_ActionWantedWeapon;

		bool operator==(const CKey &Other) const
		{
			return m_PosX == Other.m_PosX && m_PosY == Other.m_PosY &&
			       m_VelX == Other.m_VelX && m_VelY == Other.m_VelY &&
			       m_HookState == Other.m_HookState && m_HookTick == Other.m_HookTick &&
			       m_Jumped == Other.m_Jumped && m_Jumps == Other.m_Jumps &&
			       m_Direction == Other.m_Direction &&
			       m_Grounded == Other.m_Grounded && m_Alive == Other.m_Alive &&
			       m_WeaponsMask == Other.m_WeaponsMask &&
			       m_SwitchHash == Other.m_SwitchHash &&
			       m_ActionDirection == Other.m_ActionDirection &&
			       m_ActionJump == Other.m_ActionJump && m_ActionHook == Other.m_ActionHook &&
			       m_ActionWantedWeapon == Other.m_ActionWantedWeapon;
		}
	};

	struct CKeyHash
	{
		size_t operator()(const CKey &K) const
		{
			size_t H = 1469598103934665603ull;
			auto Mix = [&](uint64_t V) {
				H ^= (size_t)V + 0x9e3779b97f4a7c15ull + (H << 6) + (H >> 2);
			};
			Mix((uint32_t)K.m_PosX); Mix((uint32_t)K.m_PosY);
			Mix((uint32_t)K.m_VelX); Mix((uint32_t)K.m_VelY);
			Mix((uint32_t)K.m_HookState); Mix((uint32_t)K.m_HookTick);
			Mix((uint32_t)K.m_Jumped); Mix((uint32_t)K.m_Jumps);
			Mix((uint32_t)K.m_Direction);
			Mix((uint32_t)K.m_Grounded); Mix((uint32_t)K.m_Alive);
			Mix(K.m_WeaponsMask); Mix(K.m_SwitchHash);
			Mix((uint32_t)K.m_ActionDirection);
			Mix(K.m_ActionJump ? 1 : 0); Mix(K.m_ActionHook ? 1 : 0);
			Mix((uint32_t)K.m_ActionWantedWeapon);
			return H;
		}
	};

	struct CShard
	{
		std::unordered_map<CKey, CState, CKeyHash> m_Map;
		mutable std::mutex m_Mutex;
	};

	std::array<CShard, CSimulatorConfig::CACHE_SHARD_COUNT> m_aShards;

	static CKey BuildKey(const CState &State, const CAction &Action);
	static uint64_t HashSwitchStates(const std::vector<CSwitchState> &vStates);
	size_t ShardIndex(const CKey &Key) const { return CKeyHash{}(Key) % CSimulatorConfig::CACHE_SHARD_COUNT; }

public:
	bool Get(const CState &State, const CAction &Action, CState &Out);
	void Put(const CState &State, const CAction &Action, const CState &Result);
	void Clear();
	size_t Size() const;
};

// ============================================================================
// Sim Worker — симулятор для одного потока
// ============================================================================

class CSimWorker
{
	CCollision *m_pCollision;
	CWorldCore m_World;
	CTeamsCore m_Teams;
	CCharacterCore m_Core;
	CTuningParams m_Tuning;
	CTuningParams m_ZoneTuning;
	bool m_Initialized;

	std::vector<CSwitchState> m_vSwitchStates;

	void ImportSwitchStates(const CState &State);
	void ExportSwitchStates(CState &State) const;
	void ProcessTiles(CState &State);
	void HandleWeapons(CState &State, const CAction &Action);
	void ApplyTuneZone(CState &State);

public:
	CSimWorker();
	void Init(CCollision *pCollision, const CTuningParams &Tuning);
	void SetTuning(const CTuningParams &Tuning);
	CState Simulate(const CState &Current, const CAction &Action);
	bool IsGrounded(const CState &State) const;
	bool IsInitialized() const { return m_Initialized; }
};

// ============================================================================
// CSimulator — главный симулятор (multi-thread)
// ============================================================================

class CSimulator
{
	CCollision *m_pCollision;
	CTuningParams m_Tuning;
	bool m_Initialized;

	CSimWorker m_MainWorker;
	std::vector<std::unique_ptr<CSimWorker>> m_vWorkers;
	std::unique_ptr<CThreadPool> m_pThreadPool;
	CSimCache m_Cache;
	int m_NumThreads;

public:
	CSimulator();
	~CSimulator();

	void Init(CCollision *pCollision, const CTuningParams &Tuning);
	void SetTuning(const CTuningParams &Tuning);

	/// Симуляция одного шага
	CState Simulate(const CState &Current, const CAction &Action);
	
	/// Симуляция с кешированием
	CState SimulateCached(const CState &Current, const CAction &Action);

	/// Пакетная симуляция (parallel)
	struct CSimJob
	{
		CState m_Input;
		CAction m_Action;
		CState m_Result;
		bool m_UseCache = true;
	};
	
	void SimulateBatch(std::vector<CSimJob> &vJobs);

	/// Утилиты
	void SetSwitchState(int Number, bool Active);
	bool GetSwitchState(int Number) const;
	void ClearSwitchStates();
	void ClearCache();

	bool IsInitialized() const { return m_Initialized; }
	CCollision *Collision() const { return m_pCollision; }
	const CTuningParams &Tuning() const { return m_Tuning; }
	int NumThreads() const { return m_NumThreads; }
};

} // namespace tas

#endif // GAME_CLIENT_COMPONENTS_TAS_SIMULATOR_H
