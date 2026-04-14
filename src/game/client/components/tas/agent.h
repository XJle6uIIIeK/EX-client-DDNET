#ifndef GAME_CLIENT_COMPONENTS_TAS_AGENT_H
#define GAME_CLIENT_COMPONENTS_TAS_AGENT_H

#include "config.h"
#include "types.h"
#include "simulator.h"

/**
 * @file agent.h
 * @brief Heuristic Agent (вместо pseudo-RL из оригинала)
 * 
 * Улучшения:
 * - Честные эвристики вместо фейковой "policy network"
 * - Детерминированный выбор макросов
 * - Exploration через epsilon-greedy
 */

namespace tas
{

class CAgent
{
	CAgentConfig m_Config;
	CCollision *m_pCollision;
	bool m_Initialized;
	float m_CurrentEpsilon;
	int m_DecisionSteps;

	int SignDir(float V, float Eps) const;
	float NormalizeAngle(float A) const;
	
public:
	CAgent();
	void Init(CCollision *pCollision, const CAgentConfig &Config);
	bool IsInitialized() const { return m_Initialized; }
	const CAgentConfig &Config() const { return m_Config; }
	
	/// Build macro actions using heuristics
	void BuildMacroActions(const CState &State, const vec2 &Goal,
		std::vector<CMacroAction> &vOut, int MaxCountOverride = -1) const;

	void PruneMacroActions(const CState &State, const vec2 &Goal, std::vector<CMacroAction> &vMacros, int MaxCountOverride) const;
	
	float MacroHeuristicScore(const CState &State, const vec2 &Goal, const CMacroAction &Macro) const;

	/// Evaluate a macro action
	float Evaluate(const CState &State, const vec2 &Goal, const CMacroAction &Macro,
		vec2 PathDir = vec2(0.0f, 0.0f)) const;
	
	/// Select macro with exploration
	bool SelectMacro(const CState &State, const vec2 &Goal,
		const std::vector<CMacroAction> &vCandidates, CMacroAction &OutMacro, bool Explore,
		vec2 PathDir = vec2(0.0f, 0.0f));
	
	/// Advance exploration
	void AdvanceEpsilon() { m_CurrentEpsilon = std::max(m_Config.m_EpsilonEnd, m_CurrentEpsilon - 1.0f / m_Config.m_EpsilonDecaySteps); }
	float Epsilon() const { return m_CurrentEpsilon; }
};

} // namespace tas

#endif
