#ifndef GAME_CLIENT_COMPONENTS_TAS_CONFIG_H
#define GAME_CLIENT_COMPONENTS_TAS_CONFIG_H

#include <base/vmath.h>
#include <cmath>

/**
 * @file config.h
 * @brief Единая система конфигурации TAS модуля
 * 
 * Все параметры вынесены в структурированные конфиги вместо хардкода.
 * Это позволяет легко настраивать поведение и документировать коэффициенты.
 */

namespace tas
{

// ============================================================================
// Симулятор
// ============================================================================

struct CSimulatorConfig
{
	/// Размер кеша симуляции на один шард
	static constexpr size_t CACHE_SHARD_SIZE = 12500;
	/// Количество шардов кеша (для снижения contention)
	static constexpr size_t CACHE_SHARD_COUNT = 16;
	/// Количество потоков в пуле (0 = auto-detect)
	static constexpr int THREAD_POOL_SIZE = 0;
};

// ============================================================================
// Pathfinder
// ============================================================================

struct CPathfinderConfig
{
	/// Максимальный бюджет симуляций (защита от бесконечного поиска)
	static constexpr int MAX_SIM_BUDGET = 500000;
	/// subdivision для grid pathfinding
	static constexpr int SUB_DIV = 5;
	/// Бесконечное расстояние для field propagation
	static constexpr int FIELD_INF = 1 << 29;
	/// Максимальное количество потоков
	static constexpr int MAX_THREADS = 8;
};

// ============================================================================
// Процедурный планировщик (Beam Search)
// ============================================================================

struct CPlannerConfig
{
	// --- Параметры beam search по умолчанию ---
	
	/// Количество лучших кандидатов для рассмотрения
	int m_TopK = 6;
	/// Ширина beam (сколько ветвей сохранять на каждом уровне)
	int m_BeamWidth = 3;
	/// Глубина beam search
	int m_BeamDepth = 3;
	/// Глубина rollout для оценки листьев
	int m_RolloutDepth = 1;
	/// Количество генерируемых макросов
	int m_MacroCount = 32;
	/// Дисконтирование будущих наград
	float m_BeamDiscount = 0.90f;

	// --- Параметры для urgent режима ---
	
	/// TopK когда буфер пуст или горизонт мал
	int m_UrgentTopK = 4;
	/// BeamWidth в urgent режиме
	int m_UrgentBeamWidth = 2;
	/// BeamDepth в urgent режиме
	int m_UrgentBeamDepth = 2;
	/// RolloutDepth в urgent режиме (0 = без rollout)
	int m_UrgentRolloutDepth = 0;
	/// MacroCount в urgent режиме
	int m_UrgentMacroCount = 20;
	/// Порог горизонта для переключения в urgent (тики)
	int m_UrgentHorizonTicks = 18;

	// --- Буферизация ---
	
	/// Максимальный размер буфера макросов
	int m_BufferMaxSize = 12;
	/// Интервал перестроения пути (тики)
	int m_PathRebuildInterval = 8;
	/// Порог движения для перестроения пути (пиксели)
	float m_PathRebuildMoveThreshold = 96.0f;

	/// Проверка: валидны ли параметры
	bool IsValid() const
	{
		if(m_TopK <= 0 || m_BeamWidth <= 0 || m_BeamDepth <= 0)
			return false;
		if(m_MacroCount <= 0 || m_BeamDiscount <= 0.0f || m_BeamDiscount > 1.0f)
			return false;
		if(m_UrgentTopK <= 0 || m_UrgentHorizonTicks <= 0)
			return false;
		if(m_BufferMaxSize <= 0 || m_PathRebuildInterval <= 0)
			return false;
		return true;
	}
};

// ============================================================================
// Scoring (оценка макросов)
// ============================================================================

struct CScoringConfig
{
	// --- Веса для прогресса к цели ---
	
	/// Вес за приближение к основной цели (за единицу расстояния)
	float m_GoalProgressWeight = 3.0f;
	/// Вес за приближение к waypoint 1 (ближайшая точка пути)
	float m_Waypoint1Weight = 1.4f;
	/// Вес за приближение к waypoint 2 (далёкая точка пути)
	float m_Waypoint2Weight = 0.7f;
	/// Вес за движение в направлении пути
	float m_PathAlignmentWeight = 1.8f;
	/// Штраф за отклонение от направления пути (sideways movement)
	float m_SidewaysPenalty = 0.18f;

	// --- Штрафы за состояние ---
	
	/// Штраф за смерть/выход за пределы карты
	float m_DeathPenalty = 1500.0f;
	/// Штраф за заморозку (freeze tile)
	float m_FreezePenalty = 180.0f;
	/// Штраф за остановку (тиков без движения < 1.5px)
	float m_StallPenaltyPerTick = 2.5f;
	/// Штраф за маленькое перемещение
	float m_MinTravelPenalty = 20.0f;
	/// Минимальное перемещение для избежания штрафа
	float m_MinTravelDistance = 8.0f;

	// --- Hazard penalties (многослойная система) ---
	
	/// Базовый штраф за hazard (death/freeze tile рядом)
	float m_HazardBasePenalty = 22.0f;
	/// Дополнительный штраф за hazard на каждый уровень глубины
	float m_HazardDepthPenalty = 2.0f;
	/// Радиус проверки hazard ring 1 (соседние тайлы)
	int m_HazardRing1Radius = 1;
	/// Радиус проверки hazard ring 2 (тайлы на расстоянии 2)
	int m_HazardRing2Radius = 2;

	// --- Бонусы ---
	
	/// Бонус за приближение к цели с учётом лучшего достигнутого расстояния
	float m_BestGoalDistBonus = 1.1f;
	/// Бонус за увеличение скорости (когда далеко от цели)
	float m_SpeedDeltaBonus = 0.35f;
	/// Минимальное расстояние для бонуса скорости
	float m_SpeedBonusMinDist = 80.0f;
	/// Максимальный clamping для delta скорости
	float m_SpeedDeltaClamp = 10.0f;
	/// Штраф за удаление от цели (если значительно хуже start)
	float m_RegressPenalty = 0.8f;
	/// Порог регресса (расстояние)
	float m_RegressThreshold = 12.0f;

	// --- Бонусы за состояние ---
	
	/// Бонус за grounded состояние рядом с целью
	float m_GroundedGoalBonus = 80.0f;
	/// Радиус для grounded бонуса
	float m_GroundedGoalRadius = 24.0f;
	/// Бонус за близость к цели (без grounded)
	float m_NearGoalBonus = 24.0f;
	/// Радиус для near goal бонуса
	float m_NearGoalRadius = 40.0f;
	/// Бонус за активный hook (flying или grabbed)
	float m_HookBonus = 4.0f;

	// --- Проверка валидности ---
	
	bool IsValid() const
	{
		if(m_GoalProgressWeight < 0.0f || m_Waypoint1Weight < 0.0f)
			return false;
		if(m_DeathPenalty <= 0.0f || m_FreezePenalty <= 0.0f)
			return false;
		if(m_HazardBasePenalty <= 0.0f)
			return false;
		return true;
	}
};

// ============================================================================
// Hazard detection
// ============================================================================

struct CHazardConfig
{
	/// Штраф за мёртвое состояние (уже умер)
	float m_DeadPenalty = 2400.0f;
	/// Штраф за замороженное состояние
	float m_FrozenStatePenalty = 1200.0f;
	/// Штраф за collision box внутри стен
	float m_CollisionPenalty = 55.0f;
	/// Штраф за смерть в текущей позиции (direct touch)
	float m_DeathDirectPenalty = 1800.0f;
	/// Штраф за фриз в текущей позиции (direct touch)
	float m_FreezeDirectPenalty = 900.0f;
	/// Штраф за смерть в ring 1
	float m_DeathRing1Penalty = 140.0f;
	/// Штраф за фриз в ring 1
	float m_FreezeRing1Penalty = 75.0f;
	/// Штраф за смерть в ring 2
	float m_DeathRing2Penalty = 32.0f;
	/// Штраф за фриз в ring 2
	float m_FreezeRing2Penalty = 18.0f;
};

// ============================================================================
// RL Agent / Heuristic Agent
// ============================================================================

struct CAgentConfig
{
	/// Seed для RNG
	int m_Seed = 7331;
	/// Epsilon для exploration (start)
	float m_EpsilonStart = 1.0f;
	/// Epsilon для exploration (end)
	float m_EpsilonEnd = 0.05f;
	/// Steps для decay epsilon
	int m_EpsilonDecaySteps = 10000;
	/// Максимальное количество макросов
	int m_MaxMacroCount = 64;
};

// ============================================================================
// Trainer
// ============================================================================

struct CTrainerConfig
{
	/// Subdivision для grid
	int m_SubDiv = 5;
	/// Радиус достижения цели
	float m_GoalRadius = 28.0f;
	/// Максимальное количество decision steps
	int m_MaxDecisionSteps = 64;
	/// Количество обновлений обучения на шаг
	int m_TrainUpdatesPerStep = 2;
	/// Обучать каждые N шагов
	int m_TrainEverySteps = 8;
	/// Количество hindsight goals
	int m_HindsightGoals = 4;
	/// Минимальное расстояние до цели
	int m_MinGoalDistance = 32;
	/// Максимальное расстояние до цели
	int m_MaxGoalDistance = 256;

	// --- Rewards ---
	
	float m_FieldProgressReward = 0.01f;
	float m_DistProgressReward = 0.015f;
	float m_PathProgressReward = 1.0f;
	float m_GoalReward = 35.0f;
	float m_DeathPenalty = 30.0f;
	float m_FreezePenalty = 20.0f;
	float m_TimePenalty = 0.2f;
	float m_StallPenalty = 0.5f;
	int m_MaxStallSteps = 8;
	float m_NoProgressPenalty = 0.25f;
	float m_IdlePenalty = 0.35f;

	// --- Teacher ---
	
	float m_TeacherEpisodeProbability = 0.4f;
	int m_TeacherTrainUpdatesPerStep = 2;
	float m_TeacherMatchMaxError = 24.0f;

	// --- Curriculum ---
	
	bool m_CurriculumEnabled = true;
	int m_CurriculumStartMaxGoalDistance = 96;
	int m_CurriculumStepGoalDistance = 64;
	int m_CurriculumAdvanceEpisodes = 100;
	float m_CurriculumAdvanceSuccessRate = 0.75f;

	// --- Evaluation ---
	
	bool m_EvalEnabled = true;
	int m_EvalTaskCount = 8;
	int m_EvalIntervalEpisodes = 500;
	int m_EvalPatience = 3;
};

// ============================================================================
// Главный конфиг (объединяет все)
// ============================================================================

struct CTasConfig
{
	CSimulatorConfig m_Simulator;
	CPathfinderConfig m_Pathfinder;
	CPlannerConfig m_Planner;
	CScoringConfig m_Scoring;
	CHazardConfig m_Hazard;
	CAgentConfig m_Agent;
	CTrainerConfig m_Trainer;

	/// Валидация всех конфигов
	bool IsValid() const
	{
		return m_Planner.IsValid() &&
		       m_Scoring.IsValid();
	}
};

// ============================================================================
// Вспомогательные функции
// ============================================================================

/// Проверка: позиция внутри bounds карты
inline bool IsPosValid(vec2 Pos, int MapWidth, int MapHeight)
{
	return Pos.x >= 0.0f && Pos.y >= 0.0f &&
	       Pos.x < MapWidth * 32.0f && Pos.y < MapHeight * 32.0f;
}

/// Квантование float для хеширования (fixed-point 8.8)
inline int QuantizeFloat(float V)
{
	return (int)std::lround(V * 256.0f);
}

/// Квантование угла для хеширования (0..2047)
inline int QuantizeAngle(float A)
{
	const float Pi = 3.14159265358979323846f;
	const float TwoPi = 2.0f * Pi;
	while(A < 0.0f)
		A += TwoPi;
	while(A >= TwoPi)
		A -= TwoPi;
	return (int)std::lround(A / TwoPi * 2047.0f);
}

} // namespace tas

#endif // GAME_CLIENT_COMPONENTS_TAS_CONFIG_H
