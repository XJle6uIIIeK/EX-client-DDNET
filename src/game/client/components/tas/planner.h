#ifndef GAME_CLIENT_COMPONENTS_TAS_PLANNER_H
#define GAME_CLIENT_COMPONENTS_TAS_PLANNER_H

#include "config.h"
#include "types.h"
#include "simulator.h"

#include <vector>

/**
 * @file planner.h
 * @brief Procedural Beam Search Planner
 * 
 * Улучшения над оригиналом:
 * - Все scoring coefficients вынесены в CScoringConfig
 * - Urgent mode автоматически при нехватке буфера
 * - Валидация входных данных
 */

namespace tas
{

class CPlanner
{
	CSimulator *m_pSimulator;
	CPlannerConfig m_Config;
	CScoringConfig m_Scoring;
	CHazardConfig m_Hazard;

	struct CBeamCandidate
	{
		CState m_EndState;
		std::vector<CAction> m_vActions;
		std::vector<CState> m_vStates;
		float m_Score = 0.0f;
		bool m_IsSafe = true;
	};

	// Scoring functions
	float ScoreMacro(const CState &Start, const CState &End, const vec2 &Goal,
		const vec2 &Waypoint1, const vec2 &Waypoint2, const vec2 &PathDir,
		const std::vector<CState> &vStates, int DepthRemaining) const;
	
	// Hazard detection
	float HazardPenalty(const CState &State, bool &OutNearFreeze, bool &OutNearDeath) const;
	bool MapIndexDeath(int Index) const;
	bool MapIndexFreeze(int Index) const;
	
	// Beam search
	std::vector<CBeamCandidate> GenerateCandidates(CSimulator &Sim, const CState &Start,
		const vec2 &Goal, const vec2 &Waypoint1, const vec2 &Waypoint2, const vec2 &PathDir,
		const CPlannerConfig &Search) const;
	
	float EvaluateBeam(CSimulator &Sim, const CState &Start, const vec2 &Goal,
		const vec2 &Waypoint1, const vec2 &Waypoint2, const vec2 &PathDir,
		const CPlannerConfig &Search, int DepthRemaining) const;

public:
	CPlanner();
	~CPlanner();
	
	void Init(CSimulator *pSimulator);
	void SetConfig(const CPlannerConfig &Config) { m_Config = Config; }
	void SetScoringConfig(const CScoringConfig &Config) { m_Scoring = Config; }
	void SetHazardConfig(const CHazardConfig &Config) { m_Hazard = Config; }
	
	/**
	 * @brief Построить макрос с помощью beam search
	 * @return true если макрос найден
	 */
	bool BuildMacro(
		CSimulator &Simulator,
		const CState &Start,
		const vec2 &Goal,
		const vec2 &Waypoint1,
		const vec2 &Waypoint2,
		const vec2 &PathDir,
		const CPlannerConfig &Search,
		std::vector<CAction> &vOutActions,
		std::vector<CState> &vOutStates,
		CSearchResult *pOutDiagnostics = nullptr);
};

} // namespace tas

#endif // GAME_CLIENT_COMPONENTS_TAS_PLANNER_H
