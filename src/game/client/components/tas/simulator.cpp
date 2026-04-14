#include "simulator.h"
#include "thread_pool.h"

#include <base/mem.h>
#include <game/collision.h>
#include <game/mapitems.h>

#include <algorithm>
#include <cmath>

namespace tas
{

// ============================================================================
// CSimCache implementation
// ============================================================================

uint64_t CSimCache::HashSwitchStates(const std::vector<CSwitchState> &vStates)
{
	uint64_t H = 1469598103934665603ull;
	for(const auto &Sw : vStates)
	{
		H ^= (uint64_t)(uint32_t)Sw.m_Number + 0x9e3779b97f4a7c15ull + (H << 6) + (H >> 2);
		H ^= (uint64_t)(Sw.m_Active ? 1u : 0u) + 0x9e3779b97f4a7c15ull + (H << 6) + (H >> 2);
	}
	return H;
}

CSimCache::CKey CSimCache::BuildKey(const CState &State, const CAction &Action)
{
	CKey Key{};
	Key.m_PosX = QuantizeFloat(State.m_Pos.x);
	Key.m_PosY = QuantizeFloat(State.m_Pos.y);
	Key.m_VelX = QuantizeFloat(State.m_Vel.x);
	Key.m_VelY = QuantizeFloat(State.m_Vel.y);
	Key.m_HookState = State.m_HookState;
	Key.m_HookTick = State.m_HookTick;
	Key.m_Jumped = State.m_Jumped;
	Key.m_Jumps = State.m_Jumps;
	Key.m_Direction = State.m_Direction;
	Key.m_Grounded = State.m_Grounded ? 1 : 0;
	Key.m_Alive = State.m_Alive ? 1 : 0;

	uint32_t Mask = 0;
	for(int i = 0; i < NUM_WEAPONS; i++)
		if(State.m_aWeapons[i])
			Mask |= (1u << i);
	Key.m_WeaponsMask = Mask;

	Key.m_SwitchHash = HashSwitchStates(State.m_vSwitchStates);
	Key.m_ActionDirection = Action.m_Direction;
	Key.m_ActionJump = Action.m_Jump;
	Key.m_ActionHook = Action.m_Hook;
	Key.m_ActionWantedWeapon = Action.m_WantedWeapon;

	return Key;
}

bool CSimCache::Get(const CState &State, const CAction &Action, CState &Out)
{
	if(!State.m_vProjectiles.empty())
		return false;

	CKey Key = BuildKey(State, Action);
	CShard &Shard = m_aShards[ShardIndex(Key)];
	std::lock_guard<std::mutex> Lock(Shard.m_Mutex);

	auto It = Shard.m_Map.find(Key);
	if(It == Shard.m_Map.end())
		return false;

	Out = It->second;
	return true;
}

void CSimCache::Put(const CState &State, const CAction &Action, const CState &Result)
{
	if(!State.m_vProjectiles.empty())
		return;

	CKey Key = BuildKey(State, Action);
	CShard &Shard = m_aShards[ShardIndex(Key)];
	std::lock_guard<std::mutex> Lock(Shard.m_Mutex);

	if(Shard.m_Map.size() >= CSimulatorConfig::CACHE_SHARD_SIZE)
		Shard.m_Map.clear();

	Shard.m_Map[Key] = Result;
}

void CSimCache::Clear()
{
	for(auto &Shard : m_aShards)
	{
		std::lock_guard<std::mutex> Lock(Shard.m_Mutex);
		Shard.m_Map.clear();
	}
}

size_t CSimCache::Size() const
{
	size_t Total = 0;
	for(const auto &Shard : m_aShards)
	{
		std::lock_guard<std::mutex> Lock(Shard.m_Mutex);
		Total += Shard.m_Map.size();
	}
	return Total;
}

// ============================================================================
// CSimWorker implementation
// ============================================================================

CSimWorker::CSimWorker() :
	m_pCollision(nullptr),
	m_Initialized(false)
{
}

void CSimWorker::Init(CCollision *pCollision, const CTuningParams &Tuning)
{
	m_pCollision = pCollision;
	m_Tuning = Tuning;
	m_ZoneTuning = Tuning;

	if(!m_pCollision)
	{
		m_Initialized = false;
		return;
	}

	// Инициализация мира
	for(auto &pChar : m_World.m_apCharacters)
		pChar = nullptr;
	m_World.m_pPrng = nullptr;

	m_Core.Init(&m_World, m_pCollision, &m_Teams);
	m_Core.Reset();
	m_Core.m_Id = 0;

	m_Initialized = true;
}

void CSimWorker::SetTuning(const CTuningParams &Tuning)
{
	m_Tuning = Tuning;
	m_ZoneTuning = Tuning;
}

void CSimWorker::ImportSwitchStates(const CState &State)
{
	m_vSwitchStates = State.m_vSwitchStates;
}

void CSimWorker::ExportSwitchStates(CState &State) const
{
	State.m_vSwitchStates = m_vSwitchStates;
}

void CSimWorker::ProcessTiles(CState &State)
{
	if(!m_pCollision || !State.m_Alive)
		return;

	const float Hs = CCharacterCore::PhysicalSize() / 2.0f;
	int Indices[5];
	Indices[0] = m_pCollision->GetPureMapIndex(State.m_Pos);
	Indices[1] = m_pCollision->GetPureMapIndex(vec2(State.m_Pos.x - Hs, State.m_Pos.y));
	Indices[2] = m_pCollision->GetPureMapIndex(vec2(State.m_Pos.x + Hs, State.m_Pos.y));
	Indices[3] = m_pCollision->GetPureMapIndex(vec2(State.m_Pos.x, State.m_Pos.y - Hs));
	Indices[4] = m_pCollision->GetPureMapIndex(vec2(State.m_Pos.x, State.m_Pos.y + Hs));

	for(int i = 0; i < 5; i++)
	{
		int Idx = Indices[i];
		if(Idx < 0) continue;

		int Tile = m_pCollision->GetTileIndex(Idx);
		int Front = m_pCollision->GetFrontTileIndex(Idx);
		int TileFlags = m_pCollision->GetTileFlags(Idx);
		int FrontFlags = m_pCollision->GetFrontTileFlags(Idx);

		// Death / Freeze
		if(Tile == TILE_DEATH || Front == TILE_DEATH)
			State.m_Alive = false;
		if(Tile == TILE_FREEZE || Front == TILE_FREEZE ||
		   Tile == TILE_DFREEZE || Front == TILE_DFREEZE)
		{
			State.m_LiveFrozen = true;
		}

		// Endless hook
		if(Tile == TILE_EHOOK_ENABLE || Front == TILE_EHOOK_ENABLE)
			State.m_EndlessHook = true;
		if(Tile == TILE_EHOOK_DISABLE || Front == TILE_EHOOK_DISABLE)
			State.m_EndlessHook = false;
	}
}

void CSimWorker::HandleWeapons(CState &State, const CAction &Action)
{
	if(!State.m_Alive) return;

	// Упрощённая обработка оружия
	if(Action.m_Fire && State.m_aReloadTimer[State.m_ActiveWeapon] <= 0)
	{
		State.m_aReloadTimer[State.m_ActiveWeapon] = 10;
	}

	for(int i = 0; i < NUM_WEAPONS; i++)
		if(State.m_aReloadTimer[i] > 0)
			State.m_aReloadTimer[i]--;
}

void CSimWorker::ApplyTuneZone(CState &State)
{
	// TuneZone — упрощённо, CCollision не имеет GetTunezoneIndex в этой версии
	(void)State;
}

bool CSimWorker::IsGrounded(const CState &State) const
{
	if(!m_pCollision)
		return false;

	const float Hs = CCharacterCore::PhysicalSize() / 2.0f;
	return m_pCollision->CheckPoint(State.m_Pos.x + Hs, State.m_Pos.y + Hs + 5.0f) ||
	       m_pCollision->CheckPoint(State.m_Pos.x - Hs, State.m_Pos.y + Hs + 5.0f);
}

CState CSimWorker::Simulate(const CState &Current, const CAction &Action)
{
	if(!m_Initialized || !m_pCollision)
		return Current;
	if(!Current.m_Alive)
		return Current;

	CState InputState = Current;
	ImportSwitchStates(InputState);

	// Проверяем заморозку
	const bool Frozen = InputState.m_DeepFrozen || InputState.m_LiveFrozen ||
		(InputState.m_IsInFreeze && InputState.m_FreezeTime > 0);

	// TuneZone
	ApplyTuneZone(InputState);

	// Конвертируем состояние в CCharacterCore
	InputState.ToCore(m_Core);
	m_Core.m_Tuning = m_ZoneTuning;
	m_Core.m_AttachedPlayers.clear();

	// Очищаем ввод
	mem_zero(&m_Core.m_Input, sizeof(m_Core.m_Input));

	if(Frozen)
	{
		m_Core.m_Input.m_Direction = 0;
		m_Core.m_Input.m_Jump = 0;
		m_Core.m_Input.m_Hook = 0;
	}
	else
	{
		m_Core.m_Input.m_Direction = Action.m_Direction;
		m_Core.m_Input.m_Jump = Action.m_Jump ? 1 : 0;
		m_Core.m_Input.m_Hook = Action.m_Hook ? 1 : 0;
	}

	m_Core.m_Input.m_TargetX = (int)(std::cos(Action.m_TargetAngle) * 100.0f);
	m_Core.m_Input.m_TargetY = (int)(std::sin(Action.m_TargetAngle) * 100.0f);
	if(!m_Core.m_Input.m_TargetX && !m_Core.m_Input.m_TargetY)
		m_Core.m_Input.m_TargetX = 1;

	// Тикаем ядро — вся физика, hook, collision обрабатываются здесь
	m_Core.Tick(true, true);
	m_Core.Move();
	m_Core.Quantize();

	// Конвертируем обратно в CState
	CState Result;
	Result.FromCore(m_Core);

	// Копируем персистентные данные (switch states, projectiles)
	Result.m_vSwitchStates = InputState.m_vSwitchStates;
	Result.m_vProjectiles = InputState.m_vProjectiles;

	// Freeze tick countdown
	if(Result.m_FreezeTime > 0)
		Result.m_FreezeTime--;
	if(Result.m_FreezeTime <= 0 && !Result.m_DeepFrozen && !Result.m_LiveFrozen)
		Result.m_IsInFreeze = false;

	// Обработка оружия
	HandleWeapons(Result, Action);

	// Обработка tiles (death, freeze, endless hook tiles)
	ProcessTiles(Result);

	// Teleport check
	{
		int MapIndex = m_pCollision->GetPureMapIndex(Result.m_Pos);
		if(MapIndex >= 0)
		{
			int TeleNr = m_pCollision->IsTeleport(MapIndex);
			if(TeleNr > 0)
			{
				const std::vector<vec2> &Outs = m_pCollision->TeleOuts(TeleNr - 1);
				if(!Outs.empty())
				{
					Result.m_Pos = Outs[0];
					Result.m_HookPos = Result.m_Pos;
					Result.m_HookState = HOOK_RETRACTED;
					Result.m_HookTick = 0;
					Result.m_NewHook = false;
				}
			}

			// Teleport hook check
			if(Result.m_HookState == HOOK_FLYING)
			{
				int HookMapIndex = m_pCollision->GetPureMapIndex(Result.m_HookPos);
				if(HookMapIndex >= 0)
				{
					int HookTeleNr = m_pCollision->IsTeleportHook(HookMapIndex);
					if(HookTeleNr > 0)
					{
						const std::vector<vec2> &Outs = m_pCollision->TeleOuts(HookTeleNr - 1);
						if(!Outs.empty())
						{
							Result.m_HookPos = Outs[0];
							Result.m_HookTeleBase = Result.m_HookPos;
						}
					}
				}
			}
		}
	}

	// Grounded check через CCharacterCore::IsGrounded или collision
	Result.m_Grounded = IsGrounded(Result);

	// Export switch states
	ExportSwitchStates(Result);

	return Result;
}

// ============================================================================
// CSimulator implementation
// ============================================================================

CSimulator::CSimulator() :
	m_pCollision(nullptr),
	m_Initialized(false),
	m_NumThreads(0)
{
}

CSimulator::~CSimulator() = default;

void CSimulator::Init(CCollision *pCollision, const CTuningParams &Tuning)
{
	m_pCollision = pCollision;
	m_Tuning = Tuning;

	if(!m_pCollision)
	{
		m_Initialized = false;
		return;
	}

	m_MainWorker.Init(pCollision, Tuning);

	// Создание worker потоков
	m_NumThreads = std::thread::hardware_concurrency();
	if(m_NumThreads == 0) m_NumThreads = 4;
	m_NumThreads = std::min(m_NumThreads, 8);

	m_pThreadPool = std::make_unique<CThreadPool>(m_NumThreads);

	for(int i = 0; i < m_NumThreads; i++)
	{
		auto pWorker = std::make_unique<CSimWorker>();
		pWorker->Init(pCollision, Tuning);
		m_vWorkers.push_back(std::move(pWorker));
	}

	m_Cache.Clear();
	m_Initialized = true;
}

void CSimulator::SetTuning(const CTuningParams &Tuning)
{
	m_Tuning = Tuning;
	m_MainWorker.SetTuning(Tuning);
	for(auto &pWorker : m_vWorkers)
		pWorker->SetTuning(Tuning);
}

CState CSimulator::Simulate(const CState &Current, const CAction &Action)
{
	return m_MainWorker.Simulate(Current, Action);
}

CState CSimulator::SimulateCached(const CState &Current, const CAction &Action)
{
	CState Result;
	if(m_Cache.Get(Current, Action, Result))
		return Result;

	Result = m_MainWorker.Simulate(Current, Action);
	m_Cache.Put(Current, Action, Result);
	return Result;
}

void CSimulator::SimulateBatch(std::vector<CSimJob> &vJobs)
{
	if(vJobs.empty() || !m_Initialized)
		return;

	if(m_vWorkers.empty())
	{
		for(auto &Job : vJobs)
		{
			if(Job.m_UseCache)
				Job.m_Result = SimulateCached(Job.m_Input, Job.m_Action);
			else
				Job.m_Result = Simulate(Job.m_Input, Job.m_Action);
		}
		return;
	}

	std::vector<std::shared_ptr<CThreadPool::CTask>> vTasks;

	int WorkerIdx = 0;
	for(auto &Job : vJobs)
	{
		if(Job.m_UseCache)
		{
			if(m_Cache.Get(Job.m_Input, Job.m_Action, Job.m_Result))
				continue;
		}

		int Idx = WorkerIdx % (int)m_vWorkers.size();
		CSimWorker *pWorker = m_vWorkers[Idx].get();
		CSimJob *pJob = &Job;

		auto Task = m_pThreadPool->Submit([pWorker, pJob]() {
			pJob->m_Result = pWorker->Simulate(pJob->m_Input, pJob->m_Action);
		});
		vTasks.push_back(Task);
		WorkerIdx++;
	}

	m_pThreadPool->WaitAll(30000);

	for(const auto &Job : vJobs)
	{
		if(Job.m_UseCache)
			m_Cache.Put(Job.m_Input, Job.m_Action, Job.m_Result);
	}
}

void CSimulator::SetSwitchState(int Number, bool Active)
{
	// Заглушка — в полной версии нужен метод
	(void)Number;
	(void)Active;
}

bool CSimulator::GetSwitchState(int Number) const
{
	(void)Number;
	return false;
}

void CSimulator::ClearSwitchStates()
{
}

void CSimulator::ClearCache()
{
	m_Cache.Clear();
}

} // namespace tas
