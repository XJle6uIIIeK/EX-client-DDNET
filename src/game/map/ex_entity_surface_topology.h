#ifndef GAME_MAP_EX_ENTITY_SURFACE_TOPOLOGY_H
#define GAME_MAP_EX_ENTITY_SURFACE_TOPOLOGY_H

#include <game/map/ex_entity_overlay_build_plan.h>

#include <algorithm>
#include <array>
#include <bit>

enum
{
	EX_ENTITY_SURFACE_GRID_NONE = 0,
	EX_ENTITY_SURFACE_GRID_WALL_SOLID = 8,
	EX_ENTITY_SURFACE_GRID_WALL_NOHOOK = 9,
	EX_ENTITY_SURFACE_GRID_TELE_ENTRANCE = 10,
};

enum
{
	EX_ENTITY_SURFACE_NEIGHBOR_LEFT = 1 << 0,
	EX_ENTITY_SURFACE_NEIGHBOR_RIGHT = 1 << 1,
	EX_ENTITY_SURFACE_NEIGHBOR_TOP = 1 << 2,
	EX_ENTITY_SURFACE_NEIGHBOR_BOTTOM = 1 << 3,
};

enum
{
	EX_ENTITY_SURFACE_CORNER_TOP_LEFT = 1 << 0,
	EX_ENTITY_SURFACE_CORNER_TOP_RIGHT = 1 << 1,
	EX_ENTITY_SURFACE_CORNER_BOTTOM_RIGHT = 1 << 2,
	EX_ENTITY_SURFACE_CORNER_BOTTOM_LEFT = 1 << 3,
};

inline bool ExEntitySurfaceIsWall(int Type)
{
	return Type == EX_ENTITY_SURFACE_GRID_WALL_SOLID || Type == EX_ENTITY_SURFACE_GRID_WALL_NOHOOK;
}

struct SExEntitySurfaceVertex
{
	std::array<unsigned, 4> m_aNeighborEdges{};
	std::array<unsigned, 4> m_aConcaveCorners{};
	std::array<unsigned, 4> m_aOwnedFillets{};
	std::array<std::array<unsigned, 4>, 4> m_aaSeamMaterials{};
};

// Solve one shared grid vertex. Quadrants and corner bits use NW, NE, SE, SW order.
inline SExEntitySurfaceVertex ExResolveEntitySurfaceVertex(const std::array<int, 4> &aMaterials)
{
	SExEntitySurfaceVertex Result;
	const unsigned EmptyMask = static_cast<unsigned>(aMaterials[0] == 0) |
				   (static_cast<unsigned>(aMaterials[1] == 0) << 1) |
				   (static_cast<unsigned>(aMaterials[2] == 0) << 2) |
				   (static_cast<unsigned>(aMaterials[3] == 0) << 3);
	const int Occupied = 4 - std::popcount(EmptyMask);
	if(Occupied < 2)
		return Result;

	bool RoundConcave = false;
	int FilletMaterial = 0;
	constexpr int Water = CExEntityOverlayBuildPlan::FREEZE + 1;
	if(Occupied == 3)
	{
		const int Empty = std::countr_zero(EmptyMask);
		const int Next = aMaterials[(Empty + 1) % 4];
		const int Opposite = aMaterials[(Empty + 2) % 4];
		const int Prev = aMaterials[(Empty + 3) % 4];
		if(Next == Opposite && Opposite == Prev)
			RoundConcave = Next != EX_ENTITY_SURFACE_GRID_TELE_ENTRANCE;
		else if(ExEntitySurfaceIsWall(Opposite))
		{
			const bool NextWall = ExEntitySurfaceIsWall(Next);
			const bool PrevWall = ExEntitySurfaceIsWall(Prev);
			RoundConcave = (NextWall && (PrevWall || Prev == Water)) || (PrevWall && Next == Water);
			if(RoundConcave && !(NextWall && PrevWall))
				FilletMaterial = Water;
		}
		else if(Opposite == Water && ExEntitySurfaceIsWall(Next) && ExEntitySurfaceIsWall(Prev))
		{
			RoundConcave = true;
			FilletMaterial = std::max(Next, Prev);
		}
	}

	constexpr unsigned s_aNextEdge[] = {EX_ENTITY_SURFACE_NEIGHBOR_RIGHT, EX_ENTITY_SURFACE_NEIGHBOR_BOTTOM, EX_ENTITY_SURFACE_NEIGHBOR_LEFT, EX_ENTITY_SURFACE_NEIGHBOR_TOP};
	constexpr unsigned s_aPrevEdge[] = {EX_ENTITY_SURFACE_NEIGHBOR_BOTTOM, EX_ENTITY_SURFACE_NEIGHBOR_LEFT, EX_ENTITY_SURFACE_NEIGHBOR_TOP, EX_ENTITY_SURFACE_NEIGHBOR_RIGHT};
	for(int Quadrant = 0; Quadrant < 4; ++Quadrant)
	{
		if(aMaterials[Quadrant] == 0)
			continue;
		const int Next = aMaterials[(Quadrant + 1) % 4];
		const int Prev = aMaterials[(Quadrant + 3) % 4];
		const int Corner = (Quadrant + 2) % 4;
		const int Diagonal = aMaterials[Corner];
		if(Next)
			Result.m_aNeighborEdges[Quadrant] |= s_aNextEdge[Quadrant];
		if(Prev)
			Result.m_aNeighborEdges[Quadrant] |= s_aPrevEdge[Quadrant];
		if(RoundConcave)
		{
			Result.m_aConcaveCorners[Quadrant] |= 1u << Corner;
			if(Diagonal == 0)
				Result.m_aOwnedFillets[Quadrant] |= 1u << Corner;
		}
		if(FilletMaterial && Diagonal == 0)
			Result.m_aaSeamMaterials[Quadrant][Corner] = FilletMaterial;
		if(Occupied == 4 && Next == Prev && Next == Diagonal && Next != aMaterials[Quadrant] &&
			Next != EX_ENTITY_SURFACE_GRID_TELE_ENTRANCE && aMaterials[Quadrant] != EX_ENTITY_SURFACE_GRID_TELE_ENTRANCE &&
			!(ExEntitySurfaceIsWall(Next) && ExEntitySurfaceIsWall(aMaterials[Quadrant])))
			Result.m_aaSeamMaterials[Quadrant][Corner] = Next;
	}
	return Result;
}

#endif
