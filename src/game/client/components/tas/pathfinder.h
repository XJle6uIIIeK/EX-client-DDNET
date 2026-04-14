#ifndef GAME_CLIENT_COMPONENTS_TAS_PATHFINDER_H
#define GAME_CLIENT_COMPONENTS_TAS_PATHFINDER_H

#include "config.h"
#include "types.h"
#include "simulator.h"

#include <base/vmath.h>

#include <cstdint>
#include <unordered_map>
#include <vector>

class CCollision;

/**
 * @file pathfinder.h
 * @brief A* pathfinder на grid с distance field fallback
 * 
 * Улучшения над оригиналом:
 * - Упрощённая но надёжная реализация
 * - Нет thread pool (использует внешний)
 * - Валидация входных данных
 */

namespace tas
{

class CPathfinder
{
	static constexpr int FIELD_INF = CPathfinderConfig::FIELD_INF;
	static constexpr int SUB_DIV = CPathfinderConfig::SUB_DIV;
	
	CCollision *m_pCollision;
	CSimulator *m_pSimulator;
	int m_Width, m_Height;
	int m_SubWidth, m_SubHeight;
	bool m_Initialized;
	
	// Grid caches
	std::vector<unsigned char> m_vSubPassable;
	std::vector<unsigned char> m_vSubGrounded;
	std::vector<unsigned char> m_vSubFinish;
	std::vector<int> m_vSubDistance;
	
	// Вспомогательные методы
	bool SubInBounds(int X, int Y) const;
	int SubIdx(int X, int Y) const;
	vec2 SubCenter(int X, int Y) const;
	
	void BuildCache();
	bool BuildDistanceField(const vec2 &Goal);
	
	// A* node
	struct CNode
	{
		int m_Parent = -1;
		int m_X, m_Y;
		int m_VelX, m_VelY;
		int m_Grounded;
		int m_HookState;
		int m_G; // cost so far
		int m_H; // heuristic
		int m_F() const { return m_G + m_H; }
	};
	
	struct CNodeHash
	{
		size_t operator()(const CNode &N) const
		{
			size_t H = 1469598103934665603ull;
			auto Mix = [&](uint64_t V) { H ^= V + 0x9e3779b97f4a7c15ull + (H << 6) + (H >> 2); };
			Mix((uint32_t)N.m_X); Mix((uint32_t)N.m_Y);
			Mix((uint32_t)N.m_VelX); Mix((uint32_t)N.m_VelY);
			Mix((uint32_t)N.m_Grounded); Mix((uint32_t)N.m_HookState);
			return H;
		}
	};

public:
	CPathfinder();
	~CPathfinder();
	
	void Init(CSimulator *pSimulator, CCollision *pCollision);
	bool IsInitialized() const { return m_Initialized; }
	
	/**
	 * @brief Найти путь от Start до Target
	 * @return true если путь найден
	 */
	bool FindPath(
		const CState &Start,
		const vec2 &Target,
		std::vector<CAction> &vOutActions,
		std::vector<CState> &vOutStates,
		std::vector<vec2> &vOutGridPath);
	
	/**
	 * @brief Найти grid path (простой A* без физики)
	 */
	std::vector<vec2> FindGridPath(const vec2 &Start, const vec2 &End);
	
	/// Distance from position to goal (если distance field построен)
	int DistanceAtPos(const vec2 &Pos) const;
};

} // namespace tas

#endif // GAME_CLIENT_COMPONENTS_TAS_PATHFINDER_H
