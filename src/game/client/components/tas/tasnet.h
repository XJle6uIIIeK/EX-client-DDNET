#ifndef GAME_CLIENT_COMPONENTS_TASNET_H
#define GAME_CLIENT_COMPONENTS_TASNET_H

/**
 * @file tasnet.h
 * @brief Главный компонент TAS (Tool-Assisted Speedrun)
 * 
 * Переписан с нуля с улучшенной архитектурой:
 * - Единая система конфигов (config.h)
 * - Чистые типы данных (types.h)  
 * - Детерминированный симулятор с кешированием
 * - Безопасный thread pool с обработкой ошибок
 * - A* pathfinder с fallback
 * - Beam search procedural planner
 * - Heuristic agent (вместо pseudo-RL)
 * - Trainer с curriculum learning
 * - Разделённый debug rendering
 */

#include "config.h"
#include "types.h"

#include <base/vmath.h>

#include <game/client/component.h>
#include <game/client/components/console.h>
#include <game/gamecore.h>

#include <array>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

class CCollision;
class CTuningParams;

// Forward declarations внутренних компонентов
namespace tas
{
	class CSimulator;
	class CPathfinder;
	class CPlanner;
	class CAgent;
	class CTrainer;
	class CDebugRender;
}

/**
 * @brief CTasState — type alias для обратной совместимости
 * 
 * В новом коде используйте tas::CState
 */
using CTasState = tas::CState;

/**
 * @brief CTasAction — type alias для обратной совместимости
 * 
 * В новом коде используйте tas::CAction
 */
using CTasAction = tas::CAction;

/**
 * @brief CTasRLMacroAction — type alias для обратной совместимости
 * 
 * В новом коде используйте tas::CMacroAction
 */
using CTasRLMacroAction = tas::CMacroAction;

/**
 * @brief CTasRLTrainerConfig — type alias для обратной совместимости
 */
using CTasRLTrainerConfig = tas::CTrainerConfig;

/**
 * @brief CTasRLConfig — type alias для обратной совместимости
 */
using CTasRLConfig = tas::CAgentConfig;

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
	// --- Состояние ---
	
	ETasState m_State = TAS_STATE_IDLE;
	bool m_Enabled = false;
	bool m_HasTarget = false;
	int m_Debug = 0;
	int m_ExecuteTick = 0;
	int m_FireCounter = 0;
	vec2 m_TargetPos = vec2(0.0f, 0.0f);
	
	// --- Трекинг выполнения ---
	
	tas::CAction m_LastIssuedAction;
	bool m_HasLastIssuedAction = false;
	int m_StarvedTicks = 0;
	
	// --- Данные пути ---
	
	std::vector<tas::CAction> m_vActions;
	std::vector<tas::CState> m_vPredictedStates;
	std::vector<vec2> m_vDebugPath;
	int m_LastPathBuildTick = -1;
	vec2 m_LastPathStart = vec2(0.0f, 0.0f);
	vec2 m_LastPathGoal = vec2(0.0f, 0.0f);
	int m_LastPlanningMs = 0;
	int m_LastPlannerLogTick = -100000;
	char m_aLastPlannerIssue[256] = {0};

	// --- Конфиги ---
	
	tas::CTasConfig m_Config;
	int m_PathRebuildInterval = 8;
	float m_PathRebuildMoveThreshold = 96.0f;

	// --- Компоненты ---
	
	std::unique_ptr<tas::CSimulator> m_pSimulator;
	std::unique_ptr<tas::CSimulator> m_pPlannerSimulator;
	std::unique_ptr<tas::CAgent> m_pAgent;
	std::unique_ptr<tas::CTrainer> m_pTrainer;
	std::unique_ptr<tas::CPathfinder> m_pPathfinder;
	std::unique_ptr<tas::CDebugRender> m_pDebugRender;

	// --- Freeze danger map (BFS от freeze tiles) ---

	static constexpr int FREEZE_DIST_INF = 1 << 29;
	static constexpr int FREEZE_DIST_SUBDIV = 4;
	int m_FreezeDistWidth = 0;
	int m_FreezeDistHeight = 0;
	std::vector<int> m_vFreezeDist;
	bool m_FreezeDistBuilt = false;

	void BuildFreezeDistanceMap();
	int FreezeDistanceAtPos(const vec2 &Pos) const;

	// --- Фоновый планировщик ---
	
	std::thread m_PlannerThread;
	std::mutex m_PlannerMutex;
	std::condition_variable m_PlannerCv;
	
	bool m_PlannerStopRequested = false;
	bool m_PlannerHasJob = false;
	bool m_PlannerBusy = false;
	bool m_PlannerHasResult = false;
	
	uint64_t m_PlannerGeneration = 1;
	uint64_t m_PlannerNextRequestId = 1;
	
	// Job (передаётся в поток)
	tas::CState m_PlannerJobStartState;
	vec2 m_PlannerJobGoal = vec2(0.0f, 0.0f);
	vec2 m_PlannerJobWaypoint1 = vec2(0.0f, 0.0f);
	vec2 m_PlannerJobWaypoint2 = vec2(0.0f, 0.0f);
	vec2 m_PlannerJobPathDir = vec2(0.0f, 0.0f);
	CTuningParams m_PlannerJobTuning;
	tas::CPlannerConfig m_PlannerJobSearchConfig;
	uint64_t m_PlannerJobGeneration = 0;
	uint64_t m_PlannerJobRequestId = 0;
	
	// Result (возвращается из потока)
	tas::CSearchResult m_PlannerResult;
	uint64_t m_PlannerResultGeneration = 0;
	uint64_t m_PlannerResultRequestId = 0;
	
	// Буфер макросов
	std::deque<tas::CSearchResult> m_vMacroBuffer;

	// --- Console commands ---
	
	static void ConTasToggle(IConsole::IResult *pResult, void *pUserData);
	static void ConTasPoint(IConsole::IResult *pResult, void *pUserData);
	static void ConTasDebug(IConsole::IResult *pResult, void *pUserData);

	// --- Инициализация и сброс ---
	
	void ResetRuntime();
	void InitRuntime();
	void ShutdownRuntime();

	// --- Внутренние функции ---
	
	vec2 ResolveGoal() const;
	void ResolvePolicyContext(const tas::CState &State, vec2 &OutGoal, vec2 &OutWaypoint1, vec2 &OutWaypoint2, vec2 &OutPathDir, std::vector<vec2> *pOutPath = nullptr);
	bool HasReachedTarget(const tas::CState &State) const;
	
	// Hazard detection
	void CollectTouchedIndices(const vec2 &Pos, int (&aIndices)[5]) const;
	bool MapIndexDeath(int Index) const;
	bool MapIndexFreeze(int Index) const;
	float StateHazardPenalty(const tas::CState &State, bool &OutNearFreeze, bool &OutNearDeath) const;
	
	// Логирование
	void LogPlannerIssue(const char *pReason, const tas::CState &State, const vec2 &Goal, const tas::CMacroAction *pMacro = nullptr, float Score = 0.0f);
	
	// Планирование
	int PlannedHorizonTicks() const;
	tas::CPlannerConfig BuildPlannerSearchConfig() const;
	
	// Фоновый планировщик
	void InitPlannerThread();
	void ShutdownPlannerThread();
	void ResetPlannerState();
	void PlannerThreadMain();
	void QueuePlannerJob(const tas::CState &Start, const vec2 &Goal, const vec2 &Waypoint1, const vec2 &Waypoint2, const vec2 &PathDir);
	void PumpPlannerResult();
	void PrefetchNextMacro();
	bool PlannerStartStateCompatible(const tas::CState &Current, const tas::CState &Planned) const;
	bool AdoptBufferedMacro(const tas::CState &Current);
	
	// Debug
	void RebuildDebugPath();
	void RenderPath();
	void RenderHud();

public:
	CTasNet();
	~CTasNet() override;

	/** @brief Отключение ресинхронизации (для совместимости) */
	bool m_DisableResync = true;

	// --- CComponent interface ---
	
	int Sizeof() const override { return sizeof(*this); }

	void OnConsoleInit() override;
	void OnReset() override;
	void OnMapLoad() override;
	void OnNewSnapshot() override;
	void OnRender() override;

	// --- Публичный API ---
	
	vec2 CursorWorldPos() const;
	tas::CState GetCurrentState() const;

	void Start();
	void Stop();
	void Toggle();
	void Pause();
	void Resume();
	void BeginPointSelection();
	void SetTargetPoint(const vec2 &Pos);
	void ClearTargetPoint();
	void SetDebug(int Debug);
	void SetComputedPath(const std::vector<tas::CAction> &vActions);
	void OnInputConsumed();

	/** @brief Заполнить структуру ввода для отправки на сервер */
	bool FillInput(CNetObj_PlayerInput *pInput);

	// --- Query методы ---
	
	ETasState GetState() const { return m_State; }
	const char *StateName() const;
	bool IsActive() const;
	bool IsExecuting() const;
	bool HasControl() const;
	bool HasTarget() const { return m_HasTarget; }
	vec2 GetTargetPos() const { return m_TargetPos; }

	// --- Доступ к компонентам (для trainer/debug) ---
	
	tas::CSimulator *Simulator() const { return m_pSimulator.get(); }
	tas::CAgent *Agent() const { return m_pAgent.get(); }
	tas::CTrainer *Trainer() const { return m_pTrainer.get(); }

	// --- Данные для debug rendering ---
	
	const std::vector<tas::CState> &GetPredictedStates() const { return m_vPredictedStates; }
	const std::vector<vec2> &GetDebugPath() const { return m_vDebugPath; }
	int GetExecuteTick() const { return m_ExecuteTick; }
	int GetTotalTicks() const { return (int)m_vActions.size(); }
};

#endif // GAME_CLIENT_COMPONENTS_TASNET_H
