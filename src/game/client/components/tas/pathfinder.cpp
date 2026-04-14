#include "pathfinder.h"

#include <game/collision.h>
#include <game/mapitems.h>

#include <algorithm>
#include <cmath>
#include <queue>

namespace tas
{

CPathfinder::CPathfinder() :
	m_pCollision(nullptr),
	m_pSimulator(nullptr),
	m_Width(0), m_Height(0),
	m_SubWidth(0), m_SubHeight(0),
	m_Initialized(false)
{
}

CPathfinder::~CPathfinder() = default;

void CPathfinder::Init(CSimulator *pSimulator, CCollision *pCollision)
{
	m_pSimulator = pSimulator;
	m_pCollision = pCollision;
	
	if(!m_pCollision || !m_pSimulator)
	{
		m_Initialized = false;
		return;
	}
	
	m_Width = m_pCollision->GetWidth();
	m_Height = m_pCollision->GetHeight();
	m_SubWidth = m_Width * SUB_DIV;
	m_SubHeight = m_Height * SUB_DIV;
	
	BuildCache();
	m_Initialized = true;
}

bool CPathfinder::SubInBounds(int X, int Y) const
{
	return X >= 0 && X < m_SubWidth && Y >= 0 && Y < m_SubHeight;
}

int CPathfinder::SubIdx(int X, int Y) const
{
	return Y * m_SubWidth + X;
}

vec2 CPathfinder::SubCenter(int X, int Y) const
{
	return vec2((float)(X * 32 + 16) / SUB_DIV, (float)(Y * 32 + 16) / SUB_DIV);
}

void CPathfinder::BuildCache()
{
	m_vSubPassable.assign(m_SubWidth * m_SubHeight, 0);
	m_vSubGrounded.assign(m_SubWidth * m_SubHeight, 0);
	m_vSubFinish.assign(m_SubWidth * m_SubHeight, 0);
	m_vSubDistance.assign(m_SubWidth * m_SubHeight, FIELD_INF);

	for(int SubY = 0; SubY < m_SubHeight; SubY++)
	{
		for(int SubX = 0; SubX < m_SubWidth; SubX++)
		{
			vec2 Pos = SubCenter(SubX, SubY);
			int MapIndex = m_pCollision->GetPureMapIndex(Pos);

			bool Passable = true;
			bool Finish = false;

			// Проверяем тайл на данной позиции
			if(MapIndex >= 0)
			{
				int Tile = m_pCollision->GetTileIndex(MapIndex);
				int Front = m_pCollision->GetFrontTileIndex(MapIndex);

				// Death/Freeze = непроходимо
				if(Tile == TILE_DEATH || Front == TILE_DEATH ||
				   Tile == TILE_FREEZE || Front == TILE_FREEZE ||
				   Tile == TILE_DFREEZE || Front == TILE_DFREEZE)
					Passable = false;

				// Solid tiles = непроходимо (если не hook-through и не air)
				if(Passable && Tile > 0)
				{
					// TILE_AIR = 0, все остальные тайлы непроходимы для тела
					// кроме finish
					if(Tile == TILE_FINISH)
					{
						// Finish проходим
					}
					else
					{
						Passable = false;
					}
				}

				if(Tile == TILE_FINISH || Front == TILE_FINISH)
					Finish = true;
			}

			// Grounded check
			bool Grounded = m_pCollision->CheckPoint(Pos.x - 14.0f, Pos.y + 21.0f) ||
			                m_pCollision->CheckPoint(Pos.x + 14.0f, Pos.y + 21.0f);

			m_vSubPassable[SubIdx(SubX, SubY)] = Passable ? 1 : 0;
			m_vSubGrounded[SubIdx(SubX, SubY)] = Grounded ? 1 : 0;
			m_vSubFinish[SubIdx(SubX, SubY)] = Finish ? 1 : 0;
		}
	}
}

bool CPathfinder::BuildDistanceField(const vec2 &Goal)
{
	m_vSubDistance.assign(m_SubWidth * m_SubHeight, FIELD_INF);
	
	// Найти ближайую passable sub-cell к Goal
	int GoalSubX = (int)(Goal.x * SUB_DIV / 32.0f);
	int GoalSubY = (int)(Goal.y * SUB_DIV / 32.0f);
	
	// BFS от цели
	std::queue<std::pair<int, int>> Queue;
	
	// Найти ближайшую безопасную клетку
	auto FindNearestSafe = [&]() {
		for(int R = 0; R < 20; R++)
		{
			for(int dy = -R; dy <= R; dy++)
			{
				for(int dx = -R; dx <= R; dx++)
				{
					if(std::abs(dx) != R && std::abs(dy) != R) continue;
					int NX = GoalSubX + dx;
					int NY = GoalSubY + dy;
					if(SubInBounds(NX, NY) && m_vSubPassable[SubIdx(NX, NY)])
					{
						return std::make_pair(NX, NY);
					}
				}
			}
		}
		return std::make_pair(-1, -1);
	};
	
	auto Start = FindNearestSafe();
	if(Start.first < 0)
		return false;
	
	m_vSubDistance[SubIdx(Start.first, Start.second)] = 0;
	Queue.push(Start);
	
	static const int Dir4[4][2] = {{1,0},{-1,0},{0,1},{0,-1}};
	
	while(!Queue.empty())
	{
		auto [CX, CY] = Queue.front();
		Queue.pop();
		
		int CIdx = SubIdx(CX, CY);
		int CDist = m_vSubDistance[CIdx];
		
		for(auto &D : Dir4)
		{
			int NX = CX + D[0];
			int NY = CY + D[1];
			
			if(!SubInBounds(NX, NY)) continue;
			
			int NIdx = SubIdx(NX, NY);
			if(m_vSubDistance[NIdx] != FIELD_INF) continue;
			if(!m_vSubPassable[NIdx]) continue;
			
			m_vSubDistance[NIdx] = CDist + 1;
			Queue.push({NX, NY});
		}
	}
	
	return true;
}

int CPathfinder::DistanceAtPos(const vec2 &Pos) const
{
	int SubX = (int)(Pos.x * SUB_DIV / 32.0f);
	int SubY = (int)(Pos.y * SUB_DIV / 32.0f);
	
	if(!SubInBounds(SubX, SubY))
		return FIELD_INF;
	
	return m_vSubDistance[SubIdx(SubX, SubY)];
}

bool CPathfinder::FindPath(
	const CState &Start,
	const vec2 &Target,
	std::vector<CAction> &vOutActions,
	std::vector<CState> &vOutStates,
	std::vector<vec2> &vOutGridPath)
{
	if(!m_Initialized || !Start.m_Alive)
		return false;
	
	// Build distance field от цели
	if(!BuildDistanceField(Target))
		return false;
	
	// Простой greedy descent по distance field
	CState CurState = Start;
	vOutStates.clear();
	vOutActions.clear();
	
	static const int Actions[][2] = {
		{1, 0}, {-1, 0}, {0, 0} // right, left, none
	};
	
	for(int Step = 0; Step < 500; Step++)
	{
		float BestDist = (float)DistanceAtPos(CurState.m_Pos);
		CAction BestAction;
		CState BestState = CurState;
		
		for(auto &A : Actions)
		{
			CAction Action;
			Action.m_Direction = A[0];
			Action.m_Jump = false;
			Action.m_Hook = false;
			
			CState Next = m_pSimulator->Simulate(CurState, Action);
			float D = (float)DistanceAtPos(Next.m_Pos);
			
			if(D < BestDist && Next.m_Alive)
			{
				BestDist = D;
				BestAction = Action;
				BestState = Next;
			}
		}
		
		// Попробовать jump
		if(CurState.m_Grounded && CurState.m_Jumps > 0)
		{
			CAction JumpAction;
			JumpAction.m_Direction = 1;
			JumpAction.m_Jump = true;
			
			CState Next = m_pSimulator->Simulate(CurState, JumpAction);
			float D = (float)DistanceAtPos(Next.m_Pos);
			
			if(D < BestDist && Next.m_Alive)
			{
				BestDist = D;
				BestAction = JumpAction;
				BestState = Next;
			}
		}
		
		if(BestDist >= (float)DistanceAtPos(CurState.m_Pos) && Step > 0)
			break; // no progress
		
		vOutActions.push_back(BestAction);
		vOutStates.push_back(BestState);
		CurState = BestState;
		
		// Check goal reached
		if(distance(CurState.m_Pos, Target) < 32.0f)
			break;
	}
	
	// Build grid path для visualization
	vOutGridPath.clear();
	for(const auto &S : vOutStates)
		vOutGridPath.push_back(S.m_Pos);
	
	return !vOutActions.empty();
}

std::vector<vec2> CPathfinder::FindGridPath(const vec2 &Start, const vec2 &End)
{
	std::vector<vec2> Result;
	
	if(!m_Initialized)
		return Result;
	
	BuildDistanceField(End);
	
	int SubX = (int)(Start.x * SUB_DIV / 32.0f);
	int SubY = (int)(Start.y * SUB_DIV / 32.0f);
	
	if(!SubInBounds(SubX, SubY))
		return Result;
	
	// Greedy descent
	static const int Dir4[4][2] = {{1,0},{-1,0},{0,1},{0,-1}};
	
	for(int Step = 0; Step < 1000; Step++)
	{
		Result.push_back(SubCenter(SubX, SubY));
		
		int BestDist = m_vSubDistance[SubIdx(SubX, SubY)];
		int BestX = SubX, BestY = SubY;
		
		for(auto &D : Dir4)
		{
			int NX = SubX + D[0];
			int NY = SubY + D[1];
			
			if(SubInBounds(NX, NY) && m_vSubDistance[SubIdx(NX, NY)] < BestDist)
			{
				BestDist = m_vSubDistance[SubIdx(NX, NY)];
				BestX = NX;
				BestY = NY;
			}
		}
		
		if(BestX == SubX && BestY == SubY)
			break;
		
		SubX = BestX;
		SubY = BestY;
		
		if(distance(SubCenter(SubX, SubY), End) < 32.0f)
			break;
	}
	
	return Result;
}

} // namespace tas
