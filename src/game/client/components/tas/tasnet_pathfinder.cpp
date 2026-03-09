#include "tasnet_pathfinder.h"

#include <base/dbg.h>

#include <game/collision.h>
#include <game/mapitems.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <limits>
#include <unordered_set>

namespace
{
	float NormalizeAngle(float A)
	{
		const float Pi = 3.14159265358979323846f;
		while(A > Pi)
			A -= 2.0f * Pi;
		while(A < -Pi)
			A += 2.0f * Pi;
		return A;
	}

	float AngleDiffAbs(float A, float B)
	{
		return std::fabs(NormalizeAngle(A - B));
	}

	int SignDir(float V, float Eps)
	{
		if(V > Eps)
			return 1;
		if(V < -Eps)
			return -1;
		return 0;
	}

	uint64_t HashMix64(uint64_t H, uint64_t V)
	{
		return H ^ (V + 0x9e3779b97f4a7c15ull + (H << 6) + (H >> 2));
	}

	class CRadixHeap
	{
		std::vector<std::pair<uint32_t, int>> m_aBuckets[33];
		uint32_t m_Last;
		size_t m_Size;

		static int BucketIndex(uint32_t Last, uint32_t Key)
		{
			const uint32_t Xor = Last ^ Key;
			int Bits = 0;
			uint32_t X = Xor;
			while(X)
			{
				Bits++;
				X >>= 1;
			}
			return Bits;
		}

	public:
		CRadixHeap() :
			m_Last(0),
			m_Size(0)
		{
		}

		bool Empty() const
		{
			return m_Size == 0;
		}

		void Push(uint32_t Key, int Value)
		{
			m_aBuckets[BucketIndex(m_Last, Key)].push_back({Key, Value});
			m_Size++;
		}

		std::pair<uint32_t, int> Pop()
		{
			if(m_aBuckets[0].empty())
			{
				int Bucket = 1;
				while(Bucket < 33 && m_aBuckets[Bucket].empty())
					Bucket++;

				uint32_t NewLast = std::numeric_limits<uint32_t>::max();
				for(const auto &P : m_aBuckets[Bucket])
					NewLast = std::min(NewLast, P.first);

				m_Last = NewLast;

				std::vector<std::pair<uint32_t, int>> Tmp;
				Tmp.swap(m_aBuckets[Bucket]);

				for(const auto &P : Tmp)
					m_aBuckets[BucketIndex(m_Last, P.first)].push_back(P);
			}

			const auto P = m_aBuckets[0].back();
			m_aBuckets[0].pop_back();
			m_Size--;
			return P;
		}
	};
}

CTasPathfinder::CTasPathfinder() :
	m_LogLevel(1),
	m_pSimulator(nullptr),
	m_pCollision(nullptr),
	m_Width(0),
	m_Height(0),
	m_SubDiv(2),
	m_SubWidth(0),
	m_SubHeight(0),
	m_CacheBuilt(false),
	m_SimBudgetUsed(0),
	m_MaxThreads((int)std::max(1u, std::thread::hardware_concurrency())),
	m_FieldBuildSerial(1),
	m_ThreadPoolStop(false),
	m_WorkerThreadCount(0),
	m_JobsPending(0)
{
}

CTasPathfinder::~CTasPathfinder()
{
	ShutdownThreadPool();
}

void CTasPathfinder::SetLogLevel(int Level)
{
	m_LogLevel = std::clamp(Level, 0, 3);
}

void CTasPathfinder::SetMaxThreads(int Threads)
{
	const int NewThreads = std::max(1, Threads);
	if(m_MaxThreads == NewThreads)
		return;

	m_MaxThreads = NewThreads;
	EnsureThreadPool();
}

void CTasPathfinder::SetSubDiv(int SubDiv)
{
	const int NewSubDiv = std::max(1, SubDiv);
	if(m_SubDiv == NewSubDiv)
		return;

	m_SubDiv = NewSubDiv;
	m_SubWidth = m_Width * m_SubDiv;
	m_SubHeight = m_Height * m_SubDiv;

	m_vSubPassable.clear();
	m_vSubGrounded.clear();
	m_vSubDanger.clear();
	m_vSubDistance.clear();
	m_vGuidePath.clear();

	if(m_pCollision && m_Width > 0 && m_Height > 0 && m_CacheBuilt)
		BuildSubGrid();
}

void CTasPathfinder::SetThreadSimulators(const std::vector<CTasSimulator *> &vSimulators)
{
	m_vThreadSimulators.clear();
	m_vThreadSimulators.reserve(vSimulators.size());

	for(CTasSimulator *pSim : vSimulators)
	{
		if(pSim && pSim->IsInitialized())
			m_vThreadSimulators.push_back(pSim);
	}
}

void CTasPathfinder::Log(int Level, const char *pFmt, ...) const
{
	if(m_LogLevel < Level)
		return;

	char aBuf[2048];
	va_list Args;
	va_start(Args, pFmt);
	vsnprintf(aBuf, sizeof(aBuf), pFmt, Args);
	va_end(Args);

	dbg_msg("tas_pf", "%s", aBuf);
}

void CTasPathfinder::Init(CTasSimulator *pSimulator, CCollision *pCollision)
{
	m_pSimulator = pSimulator;
	m_pCollision = pCollision;
	m_Width = 0;
	m_Height = 0;
	m_SubWidth = 0;
	m_SubHeight = 0;
	m_CacheBuilt = false;
	m_SimBudgetUsed = 0;

	m_vPassable.clear();
	m_vDeath.clear();
	m_vFreeze.clear();
	m_vFinish.clear();
	m_vDistance.clear();
	m_vSubPassable.clear();
	m_vSubGrounded.clear();
	m_vSubDanger.clear();
	m_vSubDistance.clear();
	m_vGuidePath.clear();

	if(!m_pCollision)
		return;

	m_Width = m_pCollision->GetWidth();
	m_Height = m_pCollision->GetHeight();

	if(m_Width <= 0 || m_Height <= 0)
		return;

	m_SubWidth = m_Width * std::max(1, m_SubDiv);
	m_SubHeight = m_Height * std::max(1, m_SubDiv);

	BuildCache();
	BuildSubGrid();
}

void CTasPathfinder::EnsureThreadPool()
{
	const int WantedThreads = std::max(0, m_MaxThreads - 1);
	if(m_WorkerThreadCount == WantedThreads && (int)m_vPoolThreads.size() == WantedThreads)
		return;

	ShutdownThreadPool();

	if(WantedThreads <= 0)
		return;

	{
		std::lock_guard<std::mutex> Lock(m_ThreadPoolMutex);
		m_ThreadPoolStop = false;
		m_WorkerThreadCount = WantedThreads;
		m_JobsPending = 0;
	}

	for(int i = 0; i < WantedThreads; i++)
	{
		m_vPoolThreads.emplace_back([this]() {
			for(;;)
			{
				std::function<void()> Job;

				{
					std::unique_lock<std::mutex> Lock(m_ThreadPoolMutex);
					m_ThreadPoolCv.wait(Lock, [this]() { return m_ThreadPoolStop || !m_vJobs.empty(); });

					if(m_ThreadPoolStop && m_vJobs.empty())
						return;

					Job = std::move(m_vJobs.front());
					m_vJobs.pop_front();
				}

				Job();

				{
					std::lock_guard<std::mutex> Lock(m_ThreadPoolMutex);
					m_JobsPending--;
					if(m_JobsPending == 0)
						m_ThreadPoolDoneCv.notify_all();
				}
			}
		});
	}
}

void CTasPathfinder::ShutdownThreadPool()
{
	{
		std::lock_guard<std::mutex> Lock(m_ThreadPoolMutex);
		m_ThreadPoolStop = true;
	}

	m_ThreadPoolCv.notify_all();

	for(auto &T : m_vPoolThreads)
	{
		if(T.joinable())
			T.join();
	}

	{
		std::lock_guard<std::mutex> Lock(m_ThreadPoolMutex);
		m_vPoolThreads.clear();
		m_vJobs.clear();
		m_ThreadPoolStop = false;
		m_WorkerThreadCount = 0;
		m_JobsPending = 0;
	}
}

void CTasPathfinder::EnqueueJob(std::function<void()> Job)
{
	{
		std::lock_guard<std::mutex> Lock(m_ThreadPoolMutex);
		m_vJobs.emplace_back(std::move(Job));
		m_JobsPending++;
	}
	m_ThreadPoolCv.notify_one();
}

void CTasPathfinder::WaitAllJobs()
{
	std::unique_lock<std::mutex> Lock(m_ThreadPoolMutex);
	m_ThreadPoolDoneCv.wait(Lock, [this]() { return m_JobsPending == 0; });
}

void CTasPathfinder::RunParallelRanges(
	const std::vector<CTasSimulator *> &vWorkers,
	int ItemCount,
	const std::function<void(int, int, int, CTasSimulator *)> &Fn)
{
	if(ItemCount <= 0 || vWorkers.empty())
		return;

	const int WorkerCount = std::min((int)vWorkers.size(), ItemCount);
	if(WorkerCount <= 1)
	{
		Fn(0, 0, ItemCount, vWorkers[0]);
		return;
	}

	EnsureThreadPool();

	int Offset = 0;
	int InlineBegin = 0;
	int InlineEnd = 0;

	for(int WorkerId = 0; WorkerId < WorkerCount; WorkerId++)
	{
		const int Count = ItemCount / WorkerCount + (WorkerId < ItemCount % WorkerCount ? 1 : 0);
		const int Begin = Offset;
		const int End = Offset + Count;
		Offset = End;

		if(WorkerId == 0)
		{
			InlineBegin = Begin;
			InlineEnd = End;
			continue;
		}

		EnqueueJob([&, WorkerId, Begin, End]() {
			Fn(WorkerId, Begin, End, vWorkers[WorkerId]);
		});
	}

	Fn(0, InlineBegin, InlineEnd, vWorkers[0]);
	WaitAllJobs();
}

bool CTasPathfinder::CellInBounds(int X, int Y) const
{
	return X >= 0 && X < m_Width && Y >= 0 && Y < m_Height;
}

int CTasPathfinder::CellIndex(int X, int Y) const
{
	return Y * m_Width + X;
}

vec2 CTasPathfinder::CellCenter(int X, int Y) const
{
	return vec2(X * 32.0f + 16.0f, Y * 32.0f + 16.0f);
}

bool CTasPathfinder::SubCellInBounds(int X, int Y) const
{
	return X >= 0 && X < m_SubWidth && Y >= 0 && Y < m_SubHeight;
}

int CTasPathfinder::SubCellIndex(int X, int Y) const
{
	return Y * m_SubWidth + X;
}

vec2 CTasPathfinder::SubCellCenter(int X, int Y) const
{
	const float SubTileSize = 32.0f / (float)std::max(1, m_SubDiv);
	return vec2(X * SubTileSize + SubTileSize * 0.5f, Y * SubTileSize + SubTileSize * 0.5f);
}

bool CTasPathfinder::SubCellPassable(int X, int Y) const
{
	if(!SubCellInBounds(X, Y) || !m_CacheBuilt)
		return false;

	const int Idx = SubCellIndex(X, Y);
	if(Idx < 0 || Idx >= (int)m_vSubPassable.size())
		return false;

	return m_vSubPassable[Idx] != 0;
}

bool CTasPathfinder::SubCellSafe(int X, int Y) const
{
	return SubCellPassable(X, Y);
}

bool CTasPathfinder::SubCellGrounded(int X, int Y) const
{
	if(!SubCellInBounds(X, Y) || !m_CacheBuilt)
		return false;

	const int Idx = SubCellIndex(X, Y);
	if(Idx < 0 || Idx >= (int)m_vSubGrounded.size())
		return false;

	return m_vSubGrounded[Idx] != 0;
}

bool CTasPathfinder::CellDeath(int X, int Y) const
{
	if(!CellInBounds(X, Y) || !m_CacheBuilt)
		return false;
	return m_vDeath[CellIndex(X, Y)] != 0;
}

bool CTasPathfinder::CellFreeze(int X, int Y) const
{
	if(!CellInBounds(X, Y) || !m_CacheBuilt)
		return false;
	return m_vFreeze[CellIndex(X, Y)] != 0;
}

bool CTasPathfinder::CellFinish(int X, int Y) const
{
	if(!CellInBounds(X, Y) || !m_CacheBuilt)
		return false;
	return m_vFinish[CellIndex(X, Y)] != 0;
}

void CTasPathfinder::CollectTouchedIndices(const vec2 &Pos, int (&aIndices)[5]) const
{
	for(int i = 0; i < 5; i++)
		aIndices[i] = -1;

	if(!m_pCollision)
		return;

	const float Hs = CCharacterCore::PhysicalSize() / 2.0f;

	aIndices[0] = m_pCollision->GetPureMapIndex(Pos);
	aIndices[1] = m_pCollision->GetPureMapIndex(vec2(Pos.x - Hs, Pos.y));
	aIndices[2] = m_pCollision->GetPureMapIndex(vec2(Pos.x + Hs, Pos.y));
	aIndices[3] = m_pCollision->GetPureMapIndex(vec2(Pos.x, Pos.y - Hs));
	aIndices[4] = m_pCollision->GetPureMapIndex(vec2(Pos.x, Pos.y + Hs));
}

bool CTasPathfinder::MapIndexDeath(int Index) const
{
	if(!m_pCollision || Index < 0)
		return false;

	const int Tile = m_pCollision->GetTileIndex(Index);
	const int Front = m_pCollision->GetFrontTileIndex(Index);
	return Tile == TILE_DEATH || Front == TILE_DEATH;
}

bool CTasPathfinder::MapIndexFreeze(int Index) const
{
	if(!m_pCollision || Index < 0)
		return false;

	const int Tile = m_pCollision->GetTileIndex(Index);
	const int Front = m_pCollision->GetFrontTileIndex(Index);

	return Tile == TILE_FREEZE || Front == TILE_FREEZE ||
	       Tile == TILE_DFREEZE || Front == TILE_DFREEZE ||
	       Tile == TILE_LFREEZE || Front == TILE_LFREEZE;
}

bool CTasPathfinder::MapIndexFinish(int Index) const
{
	if(!m_pCollision || Index < 0)
		return false;

	const int Tile = m_pCollision->GetTileIndex(Index);
	const int Front = m_pCollision->GetFrontTileIndex(Index);
	return Tile == TILE_FINISH || Front == TILE_FINISH;
}

bool CTasPathfinder::IsPosInDeath(const vec2 &Pos) const
{
	int aIndices[5];
	CollectTouchedIndices(Pos, aIndices);

	for(int i = 0; i < 5; i++)
	{
		if(MapIndexDeath(aIndices[i]))
			return true;
	}

	return false;
}

bool CTasPathfinder::IsPosInFreeze(const vec2 &Pos) const
{
	int aIndices[5];
	CollectTouchedIndices(Pos, aIndices);

	for(int i = 0; i < 5; i++)
	{
		if(MapIndexFreeze(aIndices[i]))
			return true;
	}

	return false;
}

bool CTasPathfinder::IsPosInFinish(const vec2 &Pos) const
{
	int aIndices[5];
	CollectTouchedIndices(Pos, aIndices);

	for(int i = 0; i < 5; i++)
	{
		if(MapIndexFinish(aIndices[i]))
			return true;
	}

	return false;
}

bool CTasPathfinder::IsPosSafe(const vec2 &Pos) const
{
	if(!m_pCollision)
		return false;

	if(m_pCollision->TestBox(Pos, CCharacterCore::PhysicalSizeVec2()))
		return false;

	return !IsPosInDeath(Pos) && !IsPosInFreeze(Pos);
}

bool CTasPathfinder::IsGroundedPos(const vec2 &Pos) const
{
	if(!m_pCollision)
		return false;

	const float Hs = CCharacterCore::PhysicalSize() / 2.0f;
	return m_pCollision->CheckPoint(Pos.x + Hs, Pos.y + Hs + 5.0f) ||
	       m_pCollision->CheckPoint(Pos.x - Hs, Pos.y + Hs + 5.0f);
}

bool CTasPathfinder::FrozenState(const CTasState &State) const
{
	return State.m_DeepFrozen || State.m_LiveFrozen || (State.m_IsInFreeze && State.m_FreezeTime > 0);
}

void CTasPathfinder::BuildCache()
{
	if(!m_pCollision || m_Width <= 0 || m_Height <= 0)
		return;

	const size_t Size = (size_t)m_Width * (size_t)m_Height;
	m_vPassable.assign(Size, 0);
	m_vDeath.assign(Size, 0);
	m_vFreeze.assign(Size, 0);
	m_vFinish.assign(Size, 0);
	m_vDistance.assign(Size, FIELD_INF);

	for(int y = 0; y < m_Height; y++)
	{
		for(int x = 0; x < m_Width; x++)
		{
			const int Index = CellIndex(x, y);
			const int Tile = m_pCollision->GetTileIndex(Index);
			const int Front = m_pCollision->GetFrontTileIndex(Index);

			const bool Death = Tile == TILE_DEATH || Front == TILE_DEATH;
			const bool Freeze =
				Tile == TILE_FREEZE || Front == TILE_FREEZE ||
				Tile == TILE_DFREEZE || Front == TILE_DFREEZE ||
				Tile == TILE_LFREEZE || Front == TILE_LFREEZE;
			const bool Finish = Tile == TILE_FINISH || Front == TILE_FINISH;

			const vec2 Center = CellCenter(x, y);
			const bool Solid = m_pCollision->TestBox(Center, CCharacterCore::PhysicalSizeVec2());
			const bool Passable = !Death && !Freeze && !Solid;

			m_vPassable[Index] = Passable ? 1 : 0;
			m_vDeath[Index] = Death ? 1 : 0;
			m_vFreeze[Index] = Freeze ? 1 : 0;
			m_vFinish[Index] = Finish ? 1 : 0;
		}
	}

	m_CacheBuilt = true;
}

void CTasPathfinder::BuildSubGrid()
{
	if(!m_pCollision || m_SubWidth <= 0 || m_SubHeight <= 0)
		return;

	const int SubDiv = std::max(1, m_SubDiv);
	const size_t Size = (size_t)m_SubWidth * (size_t)m_SubHeight;
	m_vSubPassable.assign(Size, 0);
	m_vSubGrounded.assign(Size, 0);
	m_vSubDanger.assign(Size, 0);
	m_vSubDistance.assign(Size, FIELD_INF);

	for(int sy = 0; sy < m_SubHeight; sy++)
	{
		for(int sx = 0; sx < m_SubWidth; sx++)
		{
			const int Index = SubCellIndex(sx, sy);
			const vec2 Pos = SubCellCenter(sx, sy);
			const bool Safe = IsPosSafe(Pos);
			m_vSubPassable[Index] = Safe ? 1 : 0;
			m_vSubGrounded[Index] = Safe && IsGroundedPos(Pos) ? 1 : 0;
		}
	}

	for(int sy = 0; sy < m_SubHeight; sy++)
	{
		for(int sx = 0; sx < m_SubWidth; sx++)
		{
			const int Index = SubCellIndex(sx, sy);
			const int TileX = sx / SubDiv;
			const int TileY = sy / SubDiv;

			bool NearDeath = false;
			bool NearFreeze = false;

			for(int dy = -1; dy <= 1; dy++)
			{
				for(int dx = -1; dx <= 1; dx++)
				{
					if(CellDeath(TileX + dx, TileY + dy))
						NearDeath = true;
					if(CellFreeze(TileX + dx, TileY + dy))
						NearFreeze = true;
				}
			}

			int Penalty = 0;
			if(NearDeath)
				Penalty += 64;
			if(NearFreeze)
				Penalty += 36;

			m_vSubDanger[Index] = (unsigned short)Penalty;
		}
	}
}

int CTasPathfinder::DistanceAtCell(int X, int Y) const
{
	if(!CellInBounds(X, Y) || m_vDistance.empty())
		return FIELD_INF;
	return m_vDistance[CellIndex(X, Y)];
}

int CTasPathfinder::DistanceAtPos(const vec2 &Pos) const
{
	if(m_SubWidth <= 0 || m_SubHeight <= 0 || m_vSubDistance.empty())
		return FIELD_INF;

	thread_local std::unordered_map<uint64_t, int> s_Cache;
	if(s_Cache.size() > 32768)
		s_Cache.clear();

	const int QX = (int)std::floor(Pos.x * 0.25f);
	const int QY = (int)std::floor(Pos.y * 0.25f);

	uint64_t Key = 1469598103934665603ull;
	Key = HashMix64(Key, (uint64_t)(uintptr_t)this);
	Key = HashMix64(Key, m_FieldBuildSerial);
	Key = HashMix64(Key, (uint32_t)QX);
	Key = HashMix64(Key, (uint32_t)QY);

	const auto It = s_Cache.find(Key);
	if(It != s_Cache.end())
		return It->second;

	const float SubTileSize = 32.0f / (float)std::max(1, m_SubDiv);
	const int SX = std::clamp((int)(Pos.x / SubTileSize), 0, m_SubWidth - 1);
	const int SY = std::clamp((int)(Pos.y / SubTileSize), 0, m_SubHeight - 1);

	int Best = FIELD_INF;

	for(int Radius = 0; Radius <= 2; Radius++)
	{
		for(int DY = -Radius; DY <= Radius; DY++)
		{
			for(int DX = -Radius; DX <= Radius; DX++)
			{
				const int NX = SX + DX;
				const int NY = SY + DY;
				if(!SubCellInBounds(NX, NY))
					continue;

				const int Index = SubCellIndex(NX, NY);
				if(Index < 0 || Index >= (int)m_vSubDistance.size())
					continue;

				Best = std::min(Best, m_vSubDistance[Index]);
			}
		}
	}

	s_Cache.emplace(Key, Best);
	return Best;
}


int CTasPathfinder::DangerPenaltyAtSubCell(int X, int Y) const
{
	if(!SubCellInBounds(X, Y) || m_vSubDanger.empty())
		return 0;

	const int Idx = SubCellIndex(X, Y);
	if(Idx < 0 || Idx >= (int)m_vSubDanger.size())
		return 0;

	return (int)m_vSubDanger[Idx];
}

std::vector<CTasSimulator *> CTasPathfinder::CollectWorkerSimulators(int WorkItems) const
{
	std::vector<CTasSimulator *> vOut;

	if(!m_vThreadSimulators.empty())
	{
		for(CTasSimulator *pSim : m_vThreadSimulators)
		{
			if(pSim && pSim->IsInitialized())
				vOut.push_back(pSim);
		}
	}
	else if(m_pSimulator && m_pSimulator->IsInitialized())
	{
		vOut.push_back(m_pSimulator);
	}

	if(vOut.empty())
		return vOut;

	if(WorkItems > 0 && (int)vOut.size() > WorkItems)
		vOut.resize(WorkItems);

	if((int)vOut.size() > m_MaxThreads)
		vOut.resize(m_MaxThreads);

	return vOut;
}

vec2 CTasPathfinder::PickGuideLookAhead(const vec2 &Pos, const vec2 &FinalTarget, float LookAheadDist) const
{
	if(m_vGuidePath.size() < 2)
		return FinalTarget;

	float Progress = 0.0f;
	float Dist = 0.0f;
	vec2 Dir(0.0f, 0.0f);

	if(!SampleGuidePath(Pos, Progress, Dist, Dir))
		return FinalTarget;

	const float Wanted = Progress + std::max(32.0f, LookAheadDist);

	float Accum = 0.0f;
	for(size_t i = 1; i < m_vGuidePath.size(); i++)
	{
		const vec2 A = m_vGuidePath[i - 1];
		const vec2 B = m_vGuidePath[i];
		const vec2 AB = B - A;
		const float Len = length(AB);
		if(Len <= 0.001f)
			continue;

		if(Accum + Len >= Wanted)
		{
			const float T = std::clamp((Wanted - Accum) / Len, 0.0f, 1.0f);
			return A + AB * T;
		}

		Accum += Len;
	}

	return FinalTarget;
}

vec2 CTasPathfinder::FindNearestPassable(vec2 Pos, int MaxRadius) const
{
	if(m_SubWidth <= 0 || m_SubHeight <= 0)
		return vec2(-1.0f, -1.0f);

	const int SubDiv = std::max(1, m_SubDiv);
	const float SubTileSize = 32.0f / (float)SubDiv;
	const int CX = std::clamp((int)(Pos.x / SubTileSize), 0, m_SubWidth - 1);
	const int CY = std::clamp((int)(Pos.y / SubTileSize), 0, m_SubHeight - 1);

	if(SubCellSafe(CX, CY))
		return SubCellCenter(CX, CY);

	const int MaxSubRadius = MaxRadius * SubDiv;
	float BestDist = std::numeric_limits<float>::infinity();
	vec2 Best(-1.0f, -1.0f);

	for(int Radius = 1; Radius <= MaxSubRadius; Radius++)
	{
		for(int DY = -Radius; DY <= Radius; DY++)
		{
			for(int DX = -Radius; DX <= Radius; DX++)
			{
				if(std::abs(DX) != Radius && std::abs(DY) != Radius)
					continue;

				const int NX = CX + DX;
				const int NY = CY + DY;
				if(!SubCellSafe(NX, NY))
					continue;

				const vec2 Candidate = SubCellCenter(NX, NY);
				const float Dist = distance(Candidate, Pos);

				if(Dist < BestDist)
				{
					BestDist = Dist;
					Best = Candidate;
				}
			}
		}
	}

	return Best;
}

bool CTasPathfinder::HasLineClear(const vec2 &From, const vec2 &To) const
{
	if(!m_pCollision)
		return false;

	thread_local std::unordered_map<uint64_t, unsigned char> s_Cache;
	if(s_Cache.size() > 16384)
		s_Cache.clear();

	int AX = (int)std::lround(From.x / 8.0f);
	int AY = (int)std::lround(From.y / 8.0f);
	int BX = (int)std::lround(To.x / 8.0f);
	int BY = (int)std::lround(To.y / 8.0f);

	if(AX > BX || (AX == BX && AY > BY))
	{
		std::swap(AX, BX);
		std::swap(AY, BY);
	}

	uint64_t Key = 1469598103934665603ull;
	Key = HashMix64(Key, (uint64_t)(uintptr_t)this);
	Key = HashMix64(Key, (uint64_t)(uintptr_t)m_pCollision);
	Key = HashMix64(Key, (uint32_t)AX);
	Key = HashMix64(Key, (uint32_t)AY);
	Key = HashMix64(Key, (uint32_t)BX);
	Key = HashMix64(Key, (uint32_t)BY);

	const auto It = s_Cache.find(Key);
	if(It != s_Cache.end())
		return It->second != 0;

	const vec2 Delta = To - From;
	const float Len = length(Delta);

	bool Clear = true;

	if(Len <= 0.001f)
	{
		Clear = IsPosSafe(From);
	}
	else
	{
		const int Steps = std::max(1, (int)std::ceil(Len / 4.0f));
		for(int i = 0; i <= Steps; i++)
		{
			const float T = (float)i / (float)Steps;
			const vec2 Pos = From + Delta * T;

			if(!IsPosSafe(Pos))
			{
				Clear = false;
				break;
			}
		}
	}

	s_Cache.emplace(Key, Clear ? 1 : 0);
	return Clear;
}

void CTasPathfinder::CollectGoalCells(const vec2 &Target, std::vector<int> &vGoals) const
{
	vGoals.clear();

	if(!m_CacheBuilt || m_SubWidth <= 0 || m_SubHeight <= 0)
		return;

	const int SubDiv = std::max(1, m_SubDiv);
	const int TX = std::clamp((int)(Target.x / 32.0f), 0, m_Width - 1);
	const int TY = std::clamp((int)(Target.y / 32.0f), 0, m_Height - 1);

	if(CellFinish(TX, TY) || IsPosInFinish(Target))
	{
		for(int y = 0; y < m_Height; y++)
		{
			for(int x = 0; x < m_Width; x++)
			{
				if(!CellFinish(x, y))
					continue;

				for(int sdy = 0; sdy < SubDiv; sdy++)
				{
					for(int sdx = 0; sdx < SubDiv; sdx++)
					{
						const int sx = x * SubDiv + sdx;
						const int sy = y * SubDiv + sdy;
						if(SubCellSafe(sx, sy))
							vGoals.push_back(SubCellIndex(sx, sy));
					}
				}
			}
		}

		std::sort(vGoals.begin(), vGoals.end());
		vGoals.erase(std::unique(vGoals.begin(), vGoals.end()), vGoals.end());
		return;
	}

	const vec2 Base = FindNearestPassable(Target, 8);
	if(Base.x < 0.0f || Base.y < 0.0f)
		return;

	const float SubTileSize = 32.0f / (float)SubDiv;
	const int BSX = std::clamp((int)(Base.x / SubTileSize), 0, m_SubWidth - 1);
	const int BSY = std::clamp((int)(Base.y / SubTileSize), 0, m_SubHeight - 1);

	struct CGoalCandidate
	{
		float m_Score;
		int m_Index;
	};

	std::vector<CGoalCandidate> vCandidates;
	vCandidates.reserve(64);

	for(int DY = -3; DY <= 3; DY++)
	{
		for(int DX = -3; DX <= 3; DX++)
		{
			const int NX = BSX + DX;
			const int NY = BSY + DY;
			if(!SubCellSafe(NX, NY))
				continue;

			const vec2 P = SubCellCenter(NX, NY);
			float Score = distance(P, Target);
			if(HasLineClear(P, Target))
				Score -= 12.0f;
			if(SubCellGrounded(NX, NY))
				Score -= 1.0f;

			vCandidates.push_back({Score, SubCellIndex(NX, NY)});
		}
	}

	if(vCandidates.empty())
	{
		vGoals.push_back(SubCellIndex(BSX, BSY));
		return;
	}

	std::sort(vCandidates.begin(), vCandidates.end(), [](const CGoalCandidate &A, const CGoalCandidate &B) {
		if(A.m_Score != B.m_Score)
			return A.m_Score < B.m_Score;
		return A.m_Index < B.m_Index;
	});

	for(size_t i = 0; i < vCandidates.size() && i < 4; i++)
		vGoals.push_back(vCandidates[i].m_Index);

	std::sort(vGoals.begin(), vGoals.end());
	vGoals.erase(std::unique(vGoals.begin(), vGoals.end()), vGoals.end());
}

bool CTasPathfinder::BuildDistanceField(const vec2 &Target)
{
	if(!m_CacheBuilt || !m_pCollision || m_SubWidth <= 0 || m_SubHeight <= 0)
		return false;

	const int SubDiv = std::max(1, m_SubDiv);
	m_FieldBuildSerial++;

	std::fill(m_vSubDistance.begin(), m_vSubDistance.end(), FIELD_INF);
	std::fill(m_vDistance.begin(), m_vDistance.end(), FIELD_INF);

	std::vector<int> vGoals;
	CollectGoalCells(Target, vGoals);
	if(vGoals.empty())
		return false;

	CRadixHeap Open;

	for(int GoalIndex : vGoals)
	{
		if(GoalIndex < 0 || GoalIndex >= (int)m_vSubDistance.size())
			continue;

		const int GX = GoalIndex % m_SubWidth;
		const int GY = GoalIndex / m_SubWidth;
		if(!SubCellSafe(GX, GY))
			continue;

		m_vSubDistance[GoalIndex] = 0;
		Open.Push(0, GoalIndex);
	}

	if(Open.Empty())
		return false;

	const int DirX[8] = {1, -1, 0, 0, 1, 1, -1, -1};
	const int DirY[8] = {0, 0, -1, 1, -1, 1, -1, 1};
	const int MoveCost[8] = {10, 10, 10, 10, 14, 14, 14, 14};

	while(!Open.Empty())
	{
		const auto P = Open.Pop();
		const int CurIndex = P.second;
		const int CurDist = (int)P.first;

		if(CurIndex < 0 || CurIndex >= (int)m_vSubDistance.size())
			continue;
		if(CurDist != m_vSubDistance[CurIndex])
			continue;

		const int X = CurIndex % m_SubWidth;
		const int Y = CurIndex / m_SubWidth;
		const bool ToGrounded = SubCellGrounded(X, Y);

		for(int i = 0; i < 8; i++)
		{
			const int FromX = X + DirX[i];
			const int FromY = Y + DirY[i];

			if(!SubCellSafe(FromX, FromY))
				continue;

			if(i >= 4)
			{
				if(!SubCellSafe(FromX, Y) || !SubCellSafe(X, FromY))
					continue;
			}

			const int MoveDX = X - FromX;
			const int MoveDY = Y - FromY;

			int Step = MoveCost[i];
			const bool FromGrounded = SubCellGrounded(FromX, FromY);
			const bool Up = MoveDY < 0;
			const bool Down = MoveDY > 0;

			if(Up)
			{
				Step += FromGrounded ? 24 : 72;
				if(!ToGrounded)
					Step += 6;
			}
			else if(Down)
			{
				Step += FromGrounded ? 4 : 1;
				if(!FromGrounded)
					Step = std::max(5, Step - 2);
			}
			else if(!FromGrounded && !ToGrounded)
			{
				Step += 8;
			}

			if(i >= 4 && Up)
				Step += 8;
			else if(i >= 4 && Down)
				Step += 2;

			if(ToGrounded)
				Step = std::max(4, Step - 1);

			Step += DangerPenaltyAtSubCell(FromX, FromY);

			const int FromIndex = SubCellIndex(FromX, FromY);
			const uint32_t ND = (uint32_t)(CurDist + Step);

			if((int)ND >= m_vSubDistance[FromIndex])
				continue;

			m_vSubDistance[FromIndex] = (int)ND;
			Open.Push(ND, FromIndex);
		}
	}

	for(int y = 0; y < m_Height; y++)
	{
		for(int x = 0; x < m_Width; x++)
		{
			int Best = FIELD_INF;

			for(int sdy = 0; sdy < SubDiv; sdy++)
			{
				for(int sdx = 0; sdx < SubDiv; sdx++)
				{
					const int sx = x * SubDiv + sdx;
					const int sy = y * SubDiv + sdy;
					const int Index = SubCellIndex(sx, sy);
					if(Index < 0 || Index >= (int)m_vSubDistance.size())
						continue;

					Best = std::min(Best, m_vSubDistance[Index]);
				}
			}

			m_vDistance[CellIndex(x, y)] = Best;
		}
	}

	return true;
}

bool CTasPathfinder::GoalReached(const CTasState &State, const vec2 &Target) const
{
	if(m_Width <= 0 || m_Height <= 0)
		return false;

	const int TX = std::clamp((int)(Target.x / 32.0f), 0, m_Width - 1);
	const int TY = std::clamp((int)(Target.y / 32.0f), 0, m_Height - 1);

	if(CellFinish(TX, TY) || IsPosInFinish(Target))
		return IsPosInFinish(State.m_Pos);

	const float Dist = distance(State.m_Pos, Target);
	const float Speed = length(State.m_Vel);

	if(Dist <= 4.0f && Speed <= 1.0f)
		return true;
	if(Dist <= 6.0f && Speed <= 0.35f)
		return true;
	if(Dist <= 10.0f && Speed <= 0.10f && State.m_Grounded)
		return true;

	return false;
}

vec2 CTasPathfinder::ComputeGradientDir(const vec2 &Pos) const
{
	if(m_SubWidth <= 0 || m_SubHeight <= 0 || m_vSubDistance.empty())
		return vec2(0.0f, 0.0f);

	const int Center = DistanceAtPos(Pos);
	if(Center >= FIELD_INF)
		return vec2(0.0f, 0.0f);

	const float Step = 12.0f;

	auto Sample = [&](const vec2 &P) {
		const int D = DistanceAtPos(P);
		if(D >= FIELD_INF)
			return Center + 2000;
		return D;
	};

	const float gx = (float)(Sample(Pos + vec2(-Step, 0.0f)) - Sample(Pos + vec2(Step, 0.0f)));
	const float gy = (float)(Sample(Pos + vec2(0.0f, -Step)) - Sample(Pos + vec2(0.0f, Step)));

	vec2 G(gx, gy);
	const float GLen = length(G);
	if(GLen > 0.001f)
		return G / GLen;

	const float SubTileSize = 32.0f / (float)std::max(1, m_SubDiv);
	const int SX = std::clamp((int)(Pos.x / SubTileSize), 0, m_SubWidth - 1);
	const int SY = std::clamp((int)(Pos.y / SubTileSize), 0, m_SubHeight - 1);

	int BestX = SX;
	int BestY = SY;
	int BestD = Center;

	for(int DY = -1; DY <= 1; DY++)
	{
		for(int DX = -1; DX <= 1; DX++)
		{
			const int NX = SX + DX;
			const int NY = SY + DY;
			if(!SubCellSafe(NX, NY))
				continue;

			const int D = m_vSubDistance[SubCellIndex(NX, NY)];
			if(D < BestD)
			{
				BestD = D;
				BestX = NX;
				BestY = NY;
			}
		}
	}

	vec2 P = SubCellCenter(BestX, BestY) - Pos;
	const float PLen = length(P);
	if(PLen > 0.001f)
		return P / PLen;

	return vec2(0.0f, 0.0f);
}

void CTasPathfinder::BuildMacroActions(const CTasState &State, const vec2 &Target, std::vector<CMacroAction> &vOut) const
{
	vOut.clear();

	if(FrozenState(State))
		return;

	struct CMacroKey
	{
		int m_Ticks;
		int m_DirectionA;
		int m_DirectionB;
		int m_SwitchTick;
		int m_JumpTick;
		int m_HookStartTick;
		int m_HookStopTick;
		int m_AngleA;
		int m_AngleB;
		int m_AngleSwitchTick;
		int m_Fire;
		int m_FireStartTick;
		int m_FireStopTick;
		int m_WantedWeapon;

		bool operator==(const CMacroKey &Other) const
		{
			return m_Ticks == Other.m_Ticks &&
			       m_DirectionA == Other.m_DirectionA &&
			       m_DirectionB == Other.m_DirectionB &&
			       m_SwitchTick == Other.m_SwitchTick &&
			       m_JumpTick == Other.m_JumpTick &&
			       m_HookStartTick == Other.m_HookStartTick &&
			       m_HookStopTick == Other.m_HookStopTick &&
			       m_AngleA == Other.m_AngleA &&
			       m_AngleB == Other.m_AngleB &&
			       m_AngleSwitchTick == Other.m_AngleSwitchTick &&
			       m_Fire == Other.m_Fire &&
			       m_FireStartTick == Other.m_FireStartTick &&
			       m_FireStopTick == Other.m_FireStopTick &&
			       m_WantedWeapon == Other.m_WantedWeapon;
		}
	};

	struct CMacroKeyHash
	{
		size_t operator()(const CMacroKey &K) const
		{
			size_t H = 1469598103934665603ull;
			auto Mix = [&](uint64_t V) {
				H ^= (size_t)V + 0x9e3779b97f4a7c15ull + (H << 6) + (H >> 2);
			};

			Mix((uint32_t)K.m_Ticks);
			Mix((uint32_t)K.m_DirectionA);
			Mix((uint32_t)K.m_DirectionB);
			Mix((uint32_t)K.m_SwitchTick);
			Mix((uint32_t)K.m_JumpTick);
			Mix((uint32_t)K.m_HookStartTick);
			Mix((uint32_t)K.m_HookStopTick);
			Mix((uint32_t)K.m_AngleA);
			Mix((uint32_t)K.m_AngleB);
			Mix((uint32_t)K.m_AngleSwitchTick);
			Mix((uint32_t)K.m_Fire);
			Mix((uint32_t)K.m_FireStartTick);
			Mix((uint32_t)K.m_FireStopTick);
			Mix((uint32_t)K.m_WantedWeapon);
			return H;
		}
	};

	std::unordered_set<CMacroKey, CMacroKeyHash> Seen;
	Seen.reserve(128);

	vec2 Flow = ComputeGradientDir(State.m_Pos);
	vec2 ToTarget = Target - State.m_Pos;

	if(length(Flow) < 0.001f)
	{
		const float Len = length(ToTarget);
		if(Len > 0.001f)
			Flow = ToTarget / Len;
	}

	const float Pi = 3.14159265358979323846f;
	const float BaseAngle = NormalizeAngle(std::atan2(Flow.y, Flow.x));
	const float TargetAngle = NormalizeAngle(std::atan2(ToTarget.y, ToTarget.x));
	const float VelAngle = length(State.m_Vel) > 0.001f ? NormalizeAngle(std::atan2(State.m_Vel.y, State.m_Vel.x)) : BaseAngle;

	const int FlowDir = SignDir(Flow.x, 0.15f);
	const int TargetDir = SignDir(ToTarget.x, 8.0f);
	const int VelDir = SignDir(State.m_Vel.x, 0.4f);

	const bool Grounded = State.m_Grounded;
	const bool Hooked = State.m_HookState == HOOK_FLYING || State.m_HookState == HOOK_GRABBED;
	const bool Rising = State.m_Vel.y < -0.5f;
	const bool Falling = State.m_Vel.y > 0.5f;
	const bool CanJump = State.m_Grounded || State.m_EndlessJump || !(State.m_Jumped & 2);
	const bool CanJetpack = State.m_Jetpack && State.m_aWeapons[WEAPON_GUN];

	auto UpAngle = [&](int Dir) {
		if(Dir < 0)
			return NormalizeAngle(-3.0f * Pi / 4.0f);
		if(Dir > 0)
			return NormalizeAngle(-Pi / 4.0f);
		return NormalizeAngle(-Pi / 2.0f);
	};

	auto SlightUpAngle = [&](int Dir) {
		if(Dir < 0)
			return NormalizeAngle(-2.0f * Pi / 3.0f);
		if(Dir > 0)
			return NormalizeAngle(-Pi / 3.0f);
		return NormalizeAngle(-Pi / 2.0f);
	};

	auto Make = [&]() {
		CMacroAction M;
		M.m_Ticks = 6;
		M.m_DirectionA = 0;
		M.m_DirectionB = 0;
		M.m_SwitchTick = -1;
		M.m_JumpTick = -1;
		M.m_HookStartTick = -1;
		M.m_HookStopTick = -1;
		M.m_AngleA = TargetAngle;
		M.m_AngleB = TargetAngle;
		M.m_AngleSwitchTick = -1;
		M.m_Fire = false;
		M.m_FireStartTick = -1;
		M.m_FireStopTick = -1;
		M.m_WantedWeapon = 0;
		return M;
	};

	auto QuantAngle = [&](float A) {
		const float N = NormalizeAngle(A);
		const float T = (N + Pi) / (2.0f * Pi);
		return std::clamp((int)std::lround(T * 2047.0f), 0, 2047);
	};

	auto Add = [&](CMacroAction M) {
		M.m_Ticks = std::clamp(M.m_Ticks, 1, 20);
		if(M.m_SwitchTick >= M.m_Ticks)
			M.m_SwitchTick = -1;
		if(M.m_AngleSwitchTick >= M.m_Ticks)
			M.m_AngleSwitchTick = -1;
		if(M.m_JumpTick >= M.m_Ticks)
			M.m_JumpTick = -1;
		if(M.m_HookStartTick >= M.m_Ticks)
			M.m_HookStartTick = -1;
		if(M.m_HookStopTick >= M.m_Ticks)
			M.m_HookStopTick = -1;
		if(M.m_FireStartTick >= M.m_Ticks)
			M.m_FireStartTick = -1;
		if(M.m_FireStopTick >= M.m_Ticks)
			M.m_FireStopTick = -1;
		M.m_AngleA = NormalizeAngle(M.m_AngleA);
		M.m_AngleB = NormalizeAngle(M.m_AngleB);

		const CMacroKey Key{
			M.m_Ticks,
			M.m_DirectionA,
			M.m_DirectionB,
			M.m_SwitchTick,
			M.m_JumpTick,
			M.m_HookStartTick,
			M.m_HookStopTick,
			QuantAngle(M.m_AngleA),
			QuantAngle(M.m_AngleB),
			M.m_AngleSwitchTick,
			M.m_Fire ? 1 : 0,
			M.m_FireStartTick,
			M.m_FireStopTick,
			M.m_WantedWeapon};

		if(!Seen.insert(Key).second)
			return;

		vOut.push_back(M);
	};

	for(int Ticks : {2, 4, 6})
	{
		CMacroAction M = Make();
		M.m_Ticks = Ticks;
		M.m_DirectionA = TargetDir;
		M.m_AngleA = TargetAngle;
		Add(M);
	}

	for(int Ticks : {4, 6, 8})
	{
		CMacroAction M = Make();
		M.m_Ticks = Ticks;
		M.m_DirectionA = FlowDir;
		M.m_AngleA = BaseAngle;
		Add(M);
	}

	for(int Dir : {-1, 1})
	{
		CMacroAction M = Make();
		M.m_Ticks = 5;
		M.m_DirectionA = Dir;
		M.m_AngleA = TargetAngle;
		Add(M);
	}

	{
		CMacroAction M = Make();
		M.m_Ticks = 6;
		M.m_DirectionA = FlowDir;
		M.m_DirectionB = TargetDir;
		M.m_SwitchTick = 2;
		M.m_AngleA = BaseAngle;
		M.m_AngleB = TargetAngle;
		M.m_AngleSwitchTick = 2;
		Add(M);
	}

	{
		CMacroAction M = Make();
		M.m_Ticks = 6;
		M.m_DirectionA = VelDir;
		M.m_DirectionB = TargetDir;
		M.m_SwitchTick = 2;
		M.m_AngleA = VelAngle;
		M.m_AngleB = TargetAngle;
		M.m_AngleSwitchTick = 2;
		Add(M);
	}

	if(CanJump)
	{
		for(int Ticks : {4, 6, 8})
		{
			CMacroAction M = Make();
			M.m_Ticks = Ticks;
			M.m_DirectionA = TargetDir;
			M.m_AngleA = TargetAngle;
			M.m_JumpTick = 0;
			Add(M);
		}

		for(int Delay : {1, 2, 3})
		{
			CMacroAction M = Make();
			M.m_Ticks = 8;
			M.m_DirectionA = TargetDir;
			M.m_AngleA = TargetAngle;
			M.m_JumpTick = Delay;
			Add(M);
		}

		{
			CMacroAction M = Make();
			M.m_Ticks = 8;
			M.m_DirectionA = FlowDir;
			M.m_AngleA = BaseAngle;
			M.m_JumpTick = 2;
			Add(M);
		}
	}

	if(Grounded)
	{
		for(int Dir : {-1, 0, 1})
		{
			CMacroAction M = Make();
			M.m_Ticks = 6;
			M.m_DirectionA = Dir;
			M.m_AngleA = SlightUpAngle(Dir);
			Add(M);
		}

		{
			CMacroAction M = Make();
			M.m_Ticks = 6;
			M.m_DirectionA = TargetDir;
			M.m_HookStartTick = 0;
			M.m_HookStopTick = 5;
			M.m_AngleA = UpAngle(TargetDir);
			Add(M);
		}

		if(CanJump)
		{
			CMacroAction M = Make();
			M.m_Ticks = 8;
			M.m_DirectionA = TargetDir;
			M.m_JumpTick = 0;
			M.m_HookStartTick = 1;
			M.m_HookStopTick = 6;
			M.m_AngleA = UpAngle(TargetDir);
			Add(M);
		}

		if(CanJump)
		{
			CMacroAction M = Make();
			M.m_Ticks = 9;
			M.m_DirectionA = FlowDir;
			M.m_JumpTick = 2;
			M.m_HookStartTick = 3;
			M.m_HookStopTick = 7;
			M.m_AngleA = SlightUpAngle(FlowDir);
			Add(M);
		}
	}

	if(!Grounded)
	{
		for(int Ticks : {3, 5, 7})
		{
			CMacroAction M = Make();
			M.m_Ticks = Ticks;
			M.m_DirectionA = TargetDir;
			M.m_AngleA = TargetAngle;
			Add(M);
		}

		for(int Ticks : {3, 5, 7})
		{
			CMacroAction M = Make();
			M.m_Ticks = Ticks;
			M.m_DirectionA = FlowDir;
			M.m_AngleA = BaseAngle;
			Add(M);
		}

		if(CanJump)
		{
			CMacroAction M = Make();
			M.m_Ticks = 5;
			M.m_DirectionA = TargetDir;
			M.m_JumpTick = 0;
			M.m_AngleA = TargetAngle;
			Add(M);
		}
	}

	if(!Hooked)
	{
		{
			CMacroAction M = Make();
			M.m_Ticks = 5;
			M.m_DirectionA = TargetDir;
			M.m_HookStartTick = 0;
			M.m_HookStopTick = 4;
			M.m_AngleA = TargetAngle;
			Add(M);
		}

		{
			CMacroAction M = Make();
			M.m_Ticks = 6;
			M.m_DirectionA = FlowDir;
			M.m_HookStartTick = 0;
			M.m_HookStopTick = 5;
			M.m_AngleA = BaseAngle;
			Add(M);
		}

		for(int Dir : {-1, 0, 1})
		{
			CMacroAction M = Make();
			M.m_Ticks = 6;
			M.m_DirectionA = Dir;
			M.m_HookStartTick = 0;
			M.m_HookStopTick = 5;
			M.m_AngleA = UpAngle(Dir);
			Add(M);
		}

		for(int Dir : {-1, 0, 1})
		{
			CMacroAction M = Make();
			M.m_Ticks = 7;
			M.m_DirectionA = Dir;
			M.m_HookStartTick = 1;
			M.m_HookStopTick = 5;
			M.m_AngleA = SlightUpAngle(Dir);
			Add(M);
		}
	}

	if(Falling)
	{
		for(int Dir : {-1, 0, 1})
		{
			CMacroAction M = Make();
			M.m_Ticks = 6;
			M.m_DirectionA = Dir;
			M.m_HookStartTick = 0;
			M.m_HookStopTick = 4;
			M.m_AngleA = UpAngle(Dir);
			Add(M);
		}

		{
			CMacroAction M = Make();
			M.m_Ticks = 7;
			M.m_DirectionA = TargetDir;
			M.m_DirectionB = FlowDir;
			M.m_SwitchTick = 2;
			M.m_AngleA = UpAngle(TargetDir);
			M.m_AngleB = TargetAngle;
			M.m_AngleSwitchTick = 3;
			M.m_HookStartTick = 0;
			M.m_HookStopTick = 4;
			Add(M);
		}
	}

	if(Rising)
	{
		CMacroAction M = Make();
		M.m_Ticks = 6;
		M.m_DirectionA = FlowDir;
		M.m_HookStartTick = 2;
		M.m_HookStopTick = 5;
		M.m_AngleA = BaseAngle;
		Add(M);
	}

	if(Hooked)
	{
		{
			CMacroAction M = Make();
			M.m_Ticks = 5;
			M.m_DirectionA = FlowDir;
			M.m_HookStartTick = 0;
			M.m_HookStopTick = -1;
			M.m_AngleA = BaseAngle;
			Add(M);
		}

		{
			CMacroAction M = Make();
			M.m_Ticks = 5;
			M.m_DirectionA = TargetDir;
			M.m_HookStartTick = 0;
			M.m_HookStopTick = 2;
			M.m_AngleA = TargetAngle;
			Add(M);
		}

		{
			CMacroAction M = Make();
			M.m_Ticks = 6;
			M.m_DirectionA = TargetDir;
			M.m_HookStartTick = 0;
			M.m_HookStopTick = 4;
			M.m_AngleA = UpAngle(-1);
			M.m_AngleB = UpAngle(1);
			M.m_AngleSwitchTick = 3;
			Add(M);
		}

		{
			CMacroAction M = Make();
			M.m_Ticks = 6;
			M.m_DirectionA = TargetDir;
			M.m_HookStartTick = 0;
			M.m_HookStopTick = 4;
			M.m_AngleA = UpAngle(1);
			M.m_AngleB = UpAngle(-1);
			M.m_AngleSwitchTick = 3;
			Add(M);
		}
	}

	if(CanJetpack)
	{
		for(int Dir : {-1, 0, 1})
		{
			CMacroAction M = Make();
			M.m_Ticks = 4;
			M.m_DirectionA = Dir;
			M.m_AngleA = UpAngle(Dir);
			M.m_Fire = true;
			M.m_FireStartTick = 0;
			M.m_FireStopTick = 4;
			M.m_WantedWeapon = WEAPON_GUN + 1;
			Add(M);
		}

		{
			CMacroAction M = Make();
			M.m_Ticks = 5;
			M.m_DirectionA = TargetDir;
			M.m_AngleA = TargetAngle;
			M.m_Fire = true;
			M.m_FireStartTick = 0;
			M.m_FireStopTick = 5;
			M.m_WantedWeapon = WEAPON_GUN + 1;
			Add(M);
		}
	}

	const float DistToTarget = distance(State.m_Pos, Target);
	if(DistToTarget <= 128.0f)
	{
		int BrakeDir = 0;
		if(State.m_Vel.x > 0.15f)
			BrakeDir = -1;
		else if(State.m_Vel.x < -0.15f)
			BrakeDir = 1;

		for(int Ticks : {1, 2, 3, 4, 6})
		{
			CMacroAction M = Make();
			M.m_Ticks = Ticks;
			M.m_DirectionA = 0;
			M.m_AngleA = TargetAngle;
			M.m_AngleB = TargetAngle;
			Add(M);
		}

		if(BrakeDir != 0)
		{
			for(int Ticks : {1, 2, 3, 4, 6})
			{
				CMacroAction M = Make();
				M.m_Ticks = Ticks;
				M.m_DirectionA = BrakeDir;
				M.m_AngleA = TargetAngle;
				M.m_AngleB = TargetAngle;
				Add(M);
			}
		}

		if(Grounded)
		{
			for(int Dir : {-1, 1})
			{
				CMacroAction M = Make();
				M.m_Ticks = 1;
				M.m_DirectionA = Dir;
				M.m_AngleA = TargetAngle;
				Add(M);
			}
		}

		if(Hooked)
		{
			CMacroAction M = Make();
			M.m_Ticks = 1;
			M.m_DirectionA = 0;
			M.m_AngleA = TargetAngle;
			Add(M);
		}
	}

	if((int)vOut.size() > 96)
		vOut.resize(96);
}

int CTasPathfinder::MacroSimulationLimit(const CTasState &State, const vec2 &Target) const
{
	const float Dist = distance(State.m_Pos, Target);

	int Limit = 48;
	if(Dist > 2048.0f)
		Limit = 64;
	else if(Dist > 1024.0f)
		Limit = 60;
	else if(Dist > 512.0f)
		Limit = 56;
	else if(Dist > 192.0f)
		Limit = 48;
	else
		Limit = 40;

	if(State.m_HookState == HOOK_GRABBED || State.m_HookState == HOOK_FLYING)
		Limit += 6;
	if(State.m_Grounded)
		Limit += 4;

	return std::clamp(Limit, 32, 72);
}

void CTasPathfinder::PruneMacros(const CTasState &State, const vec2 &Target, std::vector<CMacroAction> &vMacros) const
{
	if(vMacros.empty())
		return;

	const int Limit = std::min((int)vMacros.size(), MacroSimulationLimit(State, Target));
	if((int)vMacros.size() <= Limit)
		return;

	const vec2 Flow = ComputeGradientDir(State.m_Pos);
	const vec2 ToTarget = Target - State.m_Pos;
	const float GoalDist = length(ToTarget);

	const float TargetAngle = NormalizeAngle(std::atan2(ToTarget.y, ToTarget.x));
	const float BaseAngle = length(Flow) > 0.001f ? NormalizeAngle(std::atan2(Flow.y, Flow.x)) : TargetAngle;

	const int TargetDir = SignDir(ToTarget.x, 8.0f);
	const int FlowDir = SignDir(Flow.x, 0.15f);
	const int VelDir = SignDir(State.m_Vel.x, 0.4f);

	int BrakeDir = 0;
	if(State.m_Vel.x > 0.15f)
		BrakeDir = -1;
	else if(State.m_Vel.x < -0.15f)
		BrakeDir = 1;

	enum
	{
		CAT_MOVE = 0,
		CAT_JUMP,
		CAT_HOOK,
		CAT_JUMP_HOOK,
		CAT_FIRE,
		CAT_BRAKE,
		CAT_MISC,
		CAT_COUNT
	};

	struct CRankedMacro
	{
		float m_Score;
		int m_Order;
		int m_Category;
		CMacroAction m_Macro;
	};

	std::vector<CRankedMacro> vAll;
	vAll.reserve(vMacros.size());

	auto DirScore = [&](int Dir, float WTarget, float WFlow) {
		float S = 0.0f;
		if(Dir == TargetDir)
			S += WTarget;
		if(Dir == FlowDir)
			S += WFlow;
		if(Dir == VelDir && GoalDist > 256.0f)
			S += 0.8f;
		if(Dir == 0 && GoalDist < 96.0f)
			S += 1.2f;
		if(BrakeDir != 0 && Dir == BrakeDir && GoalDist < 128.0f)
			S += 3.0f;
		return S;
	};

	auto AngleScore = [&](float A, float WTarget, float WFlow) {
		return -AngleDiffAbs(A, TargetAngle) * WTarget - AngleDiffAbs(A, BaseAngle) * WFlow;
	};

	for(size_t i = 0; i < vMacros.size(); i++)
	{
		const CMacroAction &M = vMacros[i];

		float Score = 0.0f;
		Score += DirScore(M.m_DirectionA, 3.0f, 4.5f);
		if(M.m_SwitchTick >= 0)
			Score += DirScore(M.m_DirectionB, 1.5f, 2.5f);

		Score += AngleScore(M.m_AngleA, 0.9f, 1.2f);
		if(M.m_AngleSwitchTick >= 0)
			Score += AngleScore(M.m_AngleB, 0.45f, 0.6f);

		if(M.m_JumpTick >= 0)
		{
			Score += 2.5f;
			if(ToTarget.y < -8.0f)
				Score += 3.5f;
			if(State.m_Grounded)
				Score += 1.5f;
		}

		if(M.m_HookStartTick >= 0)
		{
			Score += 2.0f;
			if(ToTarget.y < -16.0f)
				Score += 3.0f;
			if(State.m_Vel.y > 0.5f)
				Score += 1.5f;
		}

		if(M.m_JumpTick >= 0 && M.m_HookStartTick >= 0)
			Score += 2.0f;

		if(M.m_Fire)
		{
			if(State.m_Jetpack)
				Score += 2.0f;
			else
				Score -= 4.0f;
		}

		if(GoalDist < 96.0f)
		{
			if(M.m_DirectionA == 0)
				Score += 1.5f;
			if(BrakeDir != 0 && M.m_DirectionA == BrakeDir)
				Score += 2.5f;
			Score -= (float)M.m_Ticks * 0.18f;
		}
		else if(GoalDist > 512.0f)
		{
			Score += (float)M.m_Ticks * 0.06f;
		}

		int Category = CAT_MISC;
		const bool HasJump = M.m_JumpTick >= 0;
		const bool HasHook = M.m_HookStartTick >= 0;
		const bool HasFire = M.m_Fire;
		const bool BrakeLike =
			GoalDist < 128.0f &&
			((BrakeDir != 0 && M.m_DirectionA == BrakeDir) ||
				(M.m_DirectionA == 0 && (M.m_SwitchTick < 0 || M.m_DirectionB == 0)));

		if(HasFire)
			Category = CAT_FIRE;
		else if(HasJump && HasHook)
			Category = CAT_JUMP_HOOK;
		else if(HasHook)
			Category = CAT_HOOK;
		else if(HasJump)
			Category = CAT_JUMP;
		else if(BrakeLike)
			Category = CAT_BRAKE;
		else if(M.m_DirectionA == TargetDir || M.m_DirectionA == FlowDir ||
			(M.m_SwitchTick >= 0 && (M.m_DirectionB == TargetDir || M.m_DirectionB == FlowDir)))
			Category = CAT_MOVE;

		vAll.push_back({Score, (int)i, Category, M});
	}

	auto Better = [&](int A, int B) {
		if(vAll[A].m_Score != vAll[B].m_Score)
			return vAll[A].m_Score > vAll[B].m_Score;
		return vAll[A].m_Order < vAll[B].m_Order;
	};

	std::vector<int> vAllIdx(vAll.size());
	for(int i = 0; i < (int)vAll.size(); i++)
		vAllIdx[i] = i;

	std::sort(vAllIdx.begin(), vAllIdx.end(), Better);

	std::vector<int> vCats[CAT_COUNT];
	for(int Idx : vAllIdx)
		vCats[vAll[Idx].m_Category].push_back(Idx);

	const int WantJumpHook = std::max(4, Limit / 10);
	const int WantHook = std::max(6, Limit / 8);
	const int WantJump = std::max(6, Limit / 8);
	const int WantFire = State.m_Jetpack ? std::max(2, Limit / 20) : 0;
	const int WantBrake = GoalDist < 128.0f ? std::max(4, Limit / 10) : 1;
	const int WantMove = std::max(12, Limit / 3);
	const int WantMisc = std::max(4, Limit / 12);

	std::vector<unsigned char> vUsed(vAll.size(), 0);
	std::vector<int> vSelected;
	vSelected.reserve(Limit);

	auto TakeFrom = [&](int Category, int Count) {
		for(int Idx : vCats[Category])
		{
			if((int)vSelected.size() >= Limit || Count <= 0)
				break;
			if(vUsed[Idx])
				continue;
			vUsed[Idx] = 1;
			vSelected.push_back(Idx);
			Count--;
		}
	};

	TakeFrom(CAT_JUMP_HOOK, WantJumpHook);
	TakeFrom(CAT_HOOK, WantHook);
	TakeFrom(CAT_JUMP, WantJump);
	TakeFrom(CAT_FIRE, WantFire);
	TakeFrom(CAT_BRAKE, WantBrake);
	TakeFrom(CAT_MOVE, WantMove);
	TakeFrom(CAT_MISC, WantMisc);

	for(int Idx : vAllIdx)
	{
		if((int)vSelected.size() >= Limit)
			break;
		if(vUsed[Idx])
			continue;
		vUsed[Idx] = 1;
		vSelected.push_back(Idx);
	}

	std::sort(vSelected.begin(), vSelected.end(), Better);

	vMacros.clear();
	vMacros.reserve(vSelected.size());
	for(int Idx : vSelected)
		vMacros.push_back(vAll[Idx].m_Macro);
}

bool CTasPathfinder::SimulateMacroOn(
	CTasSimulator *pSimulator,
	const CTasState &Start,
	const CMacroAction &Macro,
	CTasState &OutState,
	std::vector<CTasAction> *pOutActions,
	std::vector<CTasState> *pOutStates,
	int *pBudgetUsed,
	int BudgetLimit) const
{
	if(!pSimulator || !pSimulator->IsInitialized())
		return false;

	CTasState Cur = Start;

	for(int i = 0; i < Macro.m_Ticks; i++)
	{
		if(pBudgetUsed)
		{
			if(*pBudgetUsed >= BudgetLimit)
				return false;
			(*pBudgetUsed)++;
		}

		CTasAction A;
		A.m_Direction = (Macro.m_SwitchTick >= 0 && i >= Macro.m_SwitchTick) ? Macro.m_DirectionB : Macro.m_DirectionA;
		A.m_Jump = Macro.m_JumpTick == i;
		A.m_Hook = Macro.m_HookStartTick >= 0 && i >= Macro.m_HookStartTick && (Macro.m_HookStopTick < 0 || i < Macro.m_HookStopTick);
		A.m_TargetAngle = (Macro.m_AngleSwitchTick >= 0 && i >= Macro.m_AngleSwitchTick) ? Macro.m_AngleB : Macro.m_AngleA;
		A.m_Fire = Macro.m_Fire && Macro.m_FireStartTick >= 0 && i >= Macro.m_FireStartTick && (Macro.m_FireStopTick < 0 || i < Macro.m_FireStopTick);
		A.m_WantedWeapon = Macro.m_WantedWeapon;

		Cur = pSimulator->SimulateCached(Cur, A);

		if(!Cur.m_Alive)
			return false;
		if(FrozenState(Cur))
			return false;
		if(!IsPosSafe(Cur.m_Pos))
			return false;

		if(pOutActions)
			pOutActions->push_back(A);
		if(pOutStates)
			pOutStates->push_back(Cur);
	}

	OutState = Cur;
	return true;
}

bool CTasPathfinder::SimulateMacro(
	const CTasState &Start,
	const CMacroAction &Macro,
	CTasState &OutState,
	std::vector<CTasAction> *pOutActions,
	std::vector<CTasState> *pOutStates,
	bool CountBudget)
{
	int LocalBudgetUsed = 0;
	const int RemainingBudget = MAX_SIMS_TOTAL - m_SimBudgetUsed;
	if(CountBudget && RemainingBudget <= 0)
		return false;

	const bool Ok = SimulateMacroOn(
		m_pSimulator,
		Start,
		Macro,
		OutState,
		pOutActions,
		pOutStates,
		CountBudget ? &LocalBudgetUsed : nullptr,
		CountBudget ? RemainingBudget : MAX_SIMS_TOTAL);

	if(CountBudget)
		m_SimBudgetUsed += LocalBudgetUsed;

	return Ok;
}

CTasPathfinder::CNodeKey CTasPathfinder::MakeNodeKey(const CTasState &State, float GoalDist) const
{
	(void)GoalDist;

	CNodeKey Key;
	Key.m_PX = (int)std::round(State.m_Pos.x / 16.0f);
	Key.m_PY = (int)std::round(State.m_Pos.y / 16.0f);
	Key.m_VX = (int)std::round(State.m_Vel.x / 1.5f);
	Key.m_VY = (int)std::round(State.m_Vel.y / 1.5f);
	Key.m_Grounded = State.m_Grounded ? 1 : 0;
	Key.m_HookState = State.m_HookState == HOOK_GRABBED ? 2 : (State.m_HookState == HOOK_FLYING ? 1 : 0);
	Key.m_Jumped = (unsigned char)(State.m_Jumped & 3);
	Key.m_Direction = (unsigned char)(State.m_Direction + 1);
	return Key;
}

bool CTasPathfinder::SampleGuidePath(const vec2 &Pos, float &OutProgress, float &OutDistance, vec2 &OutDir) const
{
	OutProgress = 0.0f;
	OutDistance = 0.0f;
	OutDir = vec2(0.0f, 0.0f);

	if(m_vGuidePath.size() < 2)
		return false;

	float BestDistSq = std::numeric_limits<float>::infinity();
	float BestProgress = 0.0f;
	vec2 BestDir(0.0f, 0.0f);

	float AccumLen = 0.0f;

	for(size_t i = 1; i < m_vGuidePath.size(); i++)
	{
		const vec2 A = m_vGuidePath[i - 1];
		const vec2 B = m_vGuidePath[i];
		const vec2 AB = B - A;
		const float LenSq = dot(AB, AB);
		if(LenSq <= 0.0001f)
			continue;

		const float Len = std::sqrt(LenSq);
		const float T = std::clamp(dot(Pos - A, AB) / LenSq, 0.0f, 1.0f);
		const vec2 Closest = A + AB * T;
		const vec2 Delta = Pos - Closest;
		const float DistSq = dot(Delta, Delta);

		if(DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			BestProgress = AccumLen + Len * T;
			BestDir = AB / Len;
		}

		AccumLen += Len;
	}

	if(!std::isfinite(BestDistSq))
		return false;

	OutProgress = BestProgress;
	OutDistance = std::sqrt(BestDistSq);
	OutDir = BestDir;
	return true;
}

float CTasPathfinder::ScoreGuidePathFollow(const CTasState &CurState, const CTasState &NextState, const vec2 &Target) const
{
	float CurProgress = 0.0f;
	float CurDist = 0.0f;
	vec2 CurDir(0.0f, 0.0f);

	float NextProgress = 0.0f;
	float NextDist = 0.0f;
	vec2 NextDir(0.0f, 0.0f);

	if(!SampleGuidePath(CurState.m_Pos, CurProgress, CurDist, CurDir))
		return 0.0f;
	if(!SampleGuidePath(NextState.m_Pos, NextProgress, NextDist, NextDir))
		return 0.0f;

	float Score = 0.0f;

	Score += (NextProgress - CurProgress) * 1.2f;
	Score += (CurDist - NextDist) * 2.0f;
	Score -= std::max(0.0f, NextDist - 24.0f) * 1.0f;

	const float NextSpeed = length(NextState.m_Vel);
	const float NextGoalDist = distance(NextState.m_Pos, Target);

	if(NextGoalDist > 96.0f)
	{
		const float SpeedAlongPath = dot(NextState.m_Vel, NextDir);
		Score += std::max(0.0f, SpeedAlongPath) * 3.0f;

		if(NextSpeed > 0.1f)
		{
			const vec2 VelDir = NextState.m_Vel / NextSpeed;
			Score += std::max(0.0f, dot(VelDir, NextDir)) * 2.5f;
		}
	}
	else
	{
		Score -= NextSpeed * 2.5f;
	}

	return Score;
}

float CTasPathfinder::ScoreNode(const CSearchNode &Cur, const CTasState &Next, const vec2 &Target) const
{
	float Score = Cur.m_Score;
	const int NextField = DistanceAtPos(Next.m_Pos);
	const float NextGoalDist = distance(Next.m_Pos, Target);
	const float CurSpeed = length(Cur.m_State.m_Vel);
	const float NextSpeed = length(Next.m_Vel);

	if(Cur.m_Field >= FIELD_INF && NextField < FIELD_INF)
		Score += 120.0f;
	else if(Cur.m_Field < FIELD_INF && NextField < FIELD_INF)
		Score += (float)(Cur.m_Field - NextField) * 5.5f;
	else if(NextField >= FIELD_INF)
		Score -= 30.0f;

	const float GoalWeight = NextGoalDist < 96.0f ? 0.25f : 0.55f;
	Score += (Cur.m_GoalDist - NextGoalDist) * GoalWeight;

	Score += ScoreGuidePathFollow(Cur.m_State, Next, Target);

	if(NextGoalDist < 160.0f && HasLineClear(Next.m_Pos, Target))
		Score += 6.0f;

	if(Next.m_HookState == HOOK_GRABBED)
		Score += 2.0f;
	else if(Next.m_HookState == HOOK_FLYING)
		Score += 0.75f;

	if(NextGoalDist < 128.0f)
	{
		const float NearK = (128.0f - NextGoalDist) / 128.0f;
		Score -= NextSpeed * (4.0f + 14.0f * NearK);

		vec2 ToGoal = Target - Next.m_Pos;
		const float ToGoalLen = length(ToGoal);
		if(ToGoalLen > 0.001f)
		{
			const vec2 Dir = ToGoal / ToGoalLen;
			const float Toward = dot(Next.m_Vel, Dir);
			Score -= std::fabs(Toward) * (2.0f + 8.0f * NearK);
		}

		if(NextGoalDist < 48.0f && NextSpeed + 0.25f < CurSpeed)
			Score += (CurSpeed - NextSpeed) * 16.0f;

		if(NextGoalDist < 24.0f && Next.m_Grounded)
			Score += 8.0f;

		if(NextGoalDist < 12.0f)
			Score += 24.0f;

		if(NextGoalDist < 8.0f && NextSpeed <= 1.0f)
			Score += 40.0f;
	}
	else
	{
		if(Next.m_Grounded)
			Score += 0.3f;
		if(NextSpeed < 0.2f)
			Score -= 1.5f;
	}

	Score -= 0.4f;
	return Score;
}

bool CTasPathfinder::PreferNode(const CSearchNode &A, const CSearchNode &B) const
{
	const int AF = A.m_Field >= FIELD_INF ? FIELD_INF : A.m_Field;
	const int BF = B.m_Field >= FIELD_INF ? FIELD_INF : B.m_Field;

	if(AF != BF)
		return AF < BF;

	if(std::fabs(A.m_GoalDist - B.m_GoalDist) > 1.0f)
		return A.m_GoalDist < B.m_GoalDist;

	if(std::fabs(A.m_Score - B.m_Score) > 0.01f)
		return A.m_Score > B.m_Score;

	return A.m_Depth < B.m_Depth;
}

bool CTasPathfinder::ReconstructNodePath(
	const CTasState &Start,
	const std::vector<CSearchNode> &vNodes,
	int NodeIndex,
	std::vector<CTasAction> &vOutActions,
	std::vector<CTasState> &vOutStates)
{
	vOutActions.clear();
	vOutStates.clear();

	if(NodeIndex <= 0 || NodeIndex >= (int)vNodes.size())
		return false;

	std::vector<CMacroAction> vMacros;
	vMacros.reserve((size_t)vNodes[NodeIndex].m_Depth);

	int Walk = NodeIndex;
	int SafeGuard = 0;

	while(Walk > 0 && Walk < (int)vNodes.size() && SafeGuard < (int)vNodes.size())
	{
		vMacros.push_back(vNodes[Walk].m_Macro);
		Walk = vNodes[Walk].m_Parent;
		SafeGuard++;
	}

	if(vMacros.empty())
		return false;

	std::reverse(vMacros.begin(), vMacros.end());

	CTasState Cur = Start;
	for(const auto &Macro : vMacros)
	{
		if(!SimulateMacro(Cur, Macro, Cur, &vOutActions, &vOutStates, false))
		{
			vOutActions.clear();
			vOutStates.clear();
			return false;
		}
	}

	return !vOutActions.empty();
}

bool CTasPathfinder::PlanFallback(
	const CTasState &Start,
	const vec2 &Target,
	std::vector<CTasAction> &vOutActions,
	std::vector<CTasState> &vOutStates)
{
	vOutActions.clear();
	vOutStates.clear();

	std::vector<CMacroAction> vMacros;
	BuildMacroActions(Start, Target, vMacros);
	if(vMacros.empty())
		return false;

	std::vector<CTasSimulator *> vWorkers = CollectWorkerSimulators((int)vMacros.size());
	if(vWorkers.empty())
		return false;

	const int RemainingBudget = MAX_SIMS_TOTAL - m_SimBudgetUsed;
	if(RemainingBudget <= 0)
		return false;

	const int WorkerCount = (int)vWorkers.size();
	const int StartField = DistanceAtPos(Start.m_Pos);
	const float StartGoalDist = distance(Start.m_Pos, Target);

	CSearchNode Root;
	Root.m_State = Start;
	Root.m_Parent = -1;
	Root.m_Field = StartField;
	Root.m_GoalDist = StartGoalDist;
	Root.m_Score = 0.0f;
	Root.m_Depth = 0;

	struct CWorkerResult
	{
		int m_BudgetUsed = 0;
		bool m_HaveBest = false;
		float m_BestScore = -1e18f;
		float m_BestGoal = std::numeric_limits<float>::infinity();
		int m_BestField = FIELD_INF;
		std::vector<CTasAction> m_vBestActions;
		std::vector<CTasState> m_vBestStates;
	};

	std::vector<CWorkerResult> vResults(WorkerCount);

	RunParallelRanges(vWorkers, (int)vMacros.size(), [&](int WorkerId, int Begin, int End, CTasSimulator *pSim) {
		CWorkerResult &Res = vResults[WorkerId];
		const int BudgetLimit = RemainingBudget / WorkerCount + (WorkerId < RemainingBudget % WorkerCount ? 1 : 0);

		for(int i = Begin; i < End; i++)
		{
			if(Res.m_BudgetUsed >= BudgetLimit)
				break;

			std::vector<CTasAction> vActions;
			std::vector<CTasState> vStates;
			CTasState EndState;

			if(!SimulateMacroOn(pSim, Start, vMacros[i], EndState, &vActions, &vStates, &Res.m_BudgetUsed, BudgetLimit))
				continue;
			if(vStates.empty())
				continue;

			const int EndField = DistanceAtPos(EndState.m_Pos);
			const float EndGoalDist = distance(EndState.m_Pos, Target);
			const float Score = ScoreNode(Root, EndState, Target);

			bool Better = false;
			if(!Res.m_HaveBest)
				Better = true;
			else if(EndField != Res.m_BestField)
				Better = EndField < Res.m_BestField;
			else if(std::fabs(EndGoalDist - Res.m_BestGoal) > 1.0f)
				Better = EndGoalDist < Res.m_BestGoal;
			else
				Better = Score > Res.m_BestScore;

			if(Better)
			{
				Res.m_HaveBest = true;
				Res.m_BestScore = Score;
				Res.m_BestGoal = EndGoalDist;
				Res.m_BestField = EndField;
				Res.m_vBestActions = std::move(vActions);
				Res.m_vBestStates = std::move(vStates);
			}
		}
	});

	for(const auto &Res : vResults)
		m_SimBudgetUsed += Res.m_BudgetUsed;

	bool HaveBest = false;
	float BestScore = -1e18f;
	float BestGoal = std::numeric_limits<float>::infinity();
	int BestField = FIELD_INF;

	for(const auto &Res : vResults)
	{
		if(!Res.m_HaveBest || Res.m_vBestStates.empty())
			continue;

		bool Better = false;
		if(!HaveBest)
			Better = true;
		else if(Res.m_BestField != BestField)
			Better = Res.m_BestField < BestField;
		else if(std::fabs(Res.m_BestGoal - BestGoal) > 1.0f)
			Better = Res.m_BestGoal < BestGoal;
		else
			Better = Res.m_BestScore > BestScore;

		if(Better)
		{
			HaveBest = true;
			BestScore = Res.m_BestScore;
			BestGoal = Res.m_BestGoal;
			BestField = Res.m_BestField;
			vOutActions = Res.m_vBestActions;
			vOutStates = Res.m_vBestStates;
		}
	}

	if(vOutStates.empty())
		return false;

	const CTasState &EndState = vOutStates.back();
	const int EndField = DistanceAtPos(EndState.m_Pos);
	const float EndGoalDist = distance(EndState.m_Pos, Target);
	const float MoveDist = distance(Start.m_Pos, EndState.m_Pos);

	bool Improved = false;
	if(StartField >= FIELD_INF && EndField < FIELD_INF)
		Improved = true;
	else if(StartField < FIELD_INF && EndField < FIELD_INF && EndField + 24 < StartField)
		Improved = true;

	if(EndGoalDist + 24.0f < StartGoalDist)
		Improved = true;

	if(MoveDist < 12.0f)
		Improved = false;

	const float StartSpeed = length(Start.m_Vel);
	const float EndSpeed = length(EndState.m_Vel);

	if(StartGoalDist <= 96.0f && EndGoalDist <= StartGoalDist + 8.0f && EndSpeed + 0.75f < StartSpeed)
		Improved = true;

	if(!Improved)
		return false;

	return true;
}

bool CTasPathfinder::PlanChunk(
	const CTasState &Start,
	const vec2 &Target,
	std::vector<CTasAction> &vOutActions,
	std::vector<CTasState> &vOutStates)
{
	vOutActions.clear();
	vOutStates.clear();

	if(!m_pSimulator || !m_pSimulator->IsInitialized())
		return false;
	if(!Start.m_Alive || FrozenState(Start))
		return false;
	if(m_SimBudgetUsed >= MAX_SIMS_TOTAL)
		return false;

	std::vector<CTasSimulator *> vAllWorkers = CollectWorkerSimulators(512);
	if(vAllWorkers.empty())
		return false;

	const float StartGoalDist = distance(Start.m_Pos, Target);
	const int ChunkDepth =
		StartGoalDist > 4096.0f ? 96 :
		StartGoalDist > 2048.0f ? 80 :
		StartGoalDist > 1024.0f ? 64 :
		StartGoalDist > 384.0f  ? 48 :
					  36;

	const int BeamWidth =
		(int)vAllWorkers.size() > 1 ?
			(StartGoalDist > 2048.0f       ? 256 :
				StartGoalDist > 768.0f ? 192 :
							 160) :
			(StartGoalDist > 2048.0f       ? 144 :
				StartGoalDist > 768.0f ? 112 :
							 88);

	const int KeepPerKey =
		StartGoalDist > 1536.0f ? 3 :
		StartGoalDist > 256.0f  ? 2 :
					  1;

	const int EliteCount =
		StartGoalDist > 2048.0f ? 24 :
		StartGoalDist > 768.0f  ? 16 :
					  10;

	const int StartField = DistanceAtPos(Start.m_Pos);

	CSearchNode Root;
	Root.m_State = Start;
	Root.m_Parent = -1;
	Root.m_Macro = {};
	Root.m_Field = StartField;
	Root.m_GoalDist = StartGoalDist;
	Root.m_Score = 0.0f;
	Root.m_Depth = 0;

	std::vector<CSearchNode> vNodes;
	vNodes.reserve((size_t)ChunkDepth * (size_t)BeamWidth * (size_t)KeepPerKey + 1);
	vNodes.push_back(Root);

	std::vector<int> vBeam;
	vBeam.push_back(0);

	int BestPartialNode = -1;

	auto BetterNodeIndex = [&](int A, int B) -> bool {
		if(B < 0)
			return true;
		return PreferNode(vNodes[A], vNodes[B]);
	};

	for(int Depth = 0; Depth < ChunkDepth; Depth++)
	{
		const int RemainingBudget = MAX_SIMS_TOTAL - m_SimBudgetUsed;
		if(RemainingBudget <= 0 || vBeam.empty())
			break;

		const int WorkerCount = std::min((int)vAllWorkers.size(), (int)vBeam.size());
		if(WorkerCount <= 0)
			break;

		std::vector<CTasSimulator *> vWorkers(vAllWorkers.begin(), vAllWorkers.begin() + WorkerCount);

		struct CWorkerResult
		{
			int m_BudgetUsed = 0;
			std::vector<CSearchNode> m_vCandidates;
			bool m_HasGoal = false;
			CSearchNode m_BestGoal;
		};

		std::vector<CWorkerResult> vResults(WorkerCount);

		RunParallelRanges(vWorkers, (int)vBeam.size(), [&](int WorkerId, int Begin, int End, CTasSimulator *pSim) {
			CWorkerResult &Res = vResults[WorkerId];
			const int BudgetLimit = RemainingBudget / WorkerCount + (WorkerId < RemainingBudget % WorkerCount ? 1 : 0);
			Res.m_vCandidates.reserve((size_t)std::max(1, End - Begin) * 40);

			for(int k = Begin; k < End; k++)
			{
				if(Res.m_BudgetUsed >= BudgetLimit)
					break;

				const int NodeIndex = vBeam[k];
				if(NodeIndex < 0 || NodeIndex >= (int)vNodes.size())
					continue;

				const CSearchNode &Cur = vNodes[NodeIndex];

				std::vector<CMacroAction> vMacros;
				BuildMacroActions(Cur.m_State, Target, vMacros);

				const bool KeepFullBranch =
					Depth == 0 ||
					k < EliteCount ||
					(Cur.m_GoalDist > 512.0f && k < EliteCount * 2);

				if(!KeepFullBranch)
					PruneMacros(Cur.m_State, Target, vMacros);

				if(vMacros.empty())
					continue;

				for(const auto &Macro : vMacros)
				{
					if(Res.m_BudgetUsed >= BudgetLimit)
						break;

					CTasState NextState;
					if(!SimulateMacroOn(pSim, Cur.m_State, Macro, NextState, nullptr, nullptr, &Res.m_BudgetUsed, BudgetLimit))
						continue;

					CSearchNode NewNode;
					NewNode.m_State = NextState;
					NewNode.m_Parent = NodeIndex;
					NewNode.m_Macro = Macro;
					NewNode.m_Field = DistanceAtPos(NextState.m_Pos);
					NewNode.m_GoalDist = distance(NextState.m_Pos, Target);
					NewNode.m_Score = ScoreNode(Cur, NextState, Target);
					NewNode.m_Depth = Cur.m_Depth + 1;

					if(GoalReached(NextState, Target))
					{
						if(!Res.m_HasGoal || PreferNode(NewNode, Res.m_BestGoal))
						{
							Res.m_HasGoal = true;
							Res.m_BestGoal = NewNode;
						}
					}

					Res.m_vCandidates.push_back(NewNode);
				}
			}
		});

		for(const auto &Res : vResults)
			m_SimBudgetUsed += Res.m_BudgetUsed;

		bool HasGoal = false;
		CSearchNode BestGoalNode;

		for(const auto &Res : vResults)
		{
			if(!Res.m_HasGoal)
				continue;

			if(!HasGoal || PreferNode(Res.m_BestGoal, BestGoalNode))
			{
				HasGoal = true;
				BestGoalNode = Res.m_BestGoal;
			}
		}

		if(HasGoal)
		{
			vNodes.push_back(BestGoalNode);
			return ReconstructNodePath(Start, vNodes, (int)vNodes.size() - 1, vOutActions, vOutStates);
		}

		struct CKeyBucket
		{
			int m_Count = 0;
			CSearchNode m_aNodes[3];
		};

		std::unordered_map<CNodeKey, CKeyBucket, CNodeKeyHash> Buckets;
		Buckets.reserve((size_t)BeamWidth * 16);

		auto SortBucket = [&](CKeyBucket &B) {
			for(int i = 0; i < B.m_Count; i++)
			{
				for(int j = i + 1; j < B.m_Count; j++)
				{
					if(PreferNode(B.m_aNodes[j], B.m_aNodes[i]))
						std::swap(B.m_aNodes[i], B.m_aNodes[j]);
				}
			}
		};

		auto InsertBucket = [&](CKeyBucket &B, const CSearchNode &Cand) {
			if(B.m_Count < KeepPerKey)
			{
				B.m_aNodes[B.m_Count++] = Cand;
				SortBucket(B);
				return;
			}

			int Worst = 0;
			for(int i = 1; i < B.m_Count; i++)
			{
				if(PreferNode(B.m_aNodes[Worst], B.m_aNodes[i]))
					Worst = i;
			}

			if(PreferNode(Cand, B.m_aNodes[Worst]))
			{
				B.m_aNodes[Worst] = Cand;
				SortBucket(B);
			}
		};

		for(const auto &Res : vResults)
		{
			for(const auto &Cand : Res.m_vCandidates)
			{
				const CNodeKey Key = MakeNodeKey(Cand.m_State, Cand.m_GoalDist);
				InsertBucket(Buckets[Key], Cand);
			}
		}

		if(Buckets.empty())
			break;

		std::vector<CSearchNode> vNextNodes;
		vNextNodes.reserve(Buckets.size() * (size_t)KeepPerKey);

		for(auto &It : Buckets)
		{
			CKeyBucket &B = It.second;
			for(int i = 0; i < B.m_Count; i++)
				vNextNodes.push_back(B.m_aNodes[i]);
		}

		std::sort(vNextNodes.begin(), vNextNodes.end(), [&](const CSearchNode &A, const CSearchNode &B) {
			return PreferNode(A, B);
		});

		const int NextBeamCap = BeamWidth * KeepPerKey;
		if((int)vNextNodes.size() > NextBeamCap)
			vNextNodes.resize(NextBeamCap);

		vBeam.clear();
		vBeam.reserve(vNextNodes.size());

		for(auto &Node : vNextNodes)
		{
			vNodes.push_back(std::move(Node));
			const int NewIndex = (int)vNodes.size() - 1;
			vBeam.push_back(NewIndex);

			if(BetterNodeIndex(NewIndex, BestPartialNode))
				BestPartialNode = NewIndex;
		}
	}

	if(BestPartialNode < 0)
		return false;

	const CSearchNode &Best = vNodes[BestPartialNode];
	const float MoveDist = distance(Start.m_Pos, Best.m_State.m_Pos);

	bool Improved = false;

	if(StartField >= FIELD_INF && Best.m_Field < FIELD_INF)
		Improved = true;
	else if(StartField < FIELD_INF && Best.m_Field < FIELD_INF && Best.m_Field + 24 < StartField)
		Improved = true;

	if(Best.m_GoalDist + 32.0f < StartGoalDist)
		Improved = true;

	float StartGuideProgress = 0.0f;
	float StartGuideDistance = 0.0f;
	vec2 StartGuideDir(0.0f, 0.0f);
	float EndGuideProgress = 0.0f;
	float EndGuideDistance = 0.0f;
	vec2 EndGuideDir(0.0f, 0.0f);

	if(SampleGuidePath(Start.m_Pos, StartGuideProgress, StartGuideDistance, StartGuideDir) &&
		SampleGuidePath(Best.m_State.m_Pos, EndGuideProgress, EndGuideDistance, EndGuideDir))
	{
		if(EndGuideProgress > StartGuideProgress + 20.0f)
			Improved = true;
		if(EndGuideProgress > StartGuideProgress + 8.0f && EndGuideDistance <= StartGuideDistance + 24.0f)
			Improved = true;
	}

	if(StartGoalDist > 512.0f && MoveDist > 48.0f)
	{
		if(StartField >= FIELD_INF || Best.m_Field <= StartField + 16)
			Improved = true;
	}

	if(MoveDist < 16.0f)
		Improved = false;

	const float StartSpeed = length(Start.m_Vel);
	const float EndSpeed = length(Best.m_State.m_Vel);

	if(StartGoalDist <= 96.0f && Best.m_GoalDist <= StartGoalDist + 8.0f && EndSpeed + 0.75f < StartSpeed)
		Improved = true;

	if(!Improved)
		return false;

	return ReconstructNodePath(Start, vNodes, BestPartialNode, vOutActions, vOutStates);
}

std::vector<vec2> CTasPathfinder::BuildDebugPath(const vec2 &Start, const vec2 &Target) const
{
	std::vector<vec2> Out;

	if(!m_CacheBuilt || m_vSubDistance.empty() || m_SubWidth <= 0 || m_SubHeight <= 0)
		return Out;

	const vec2 StartCell = FindNearestPassable(Start, 8);
	if(StartCell.x < 0.0f || StartCell.y < 0.0f)
		return Out;

	const float SubTileSize = 32.0f / (float)std::max(1, m_SubDiv);
	int X = std::clamp((int)(StartCell.x / SubTileSize), 0, m_SubWidth - 1);
	int Y = std::clamp((int)(StartCell.y / SubTileSize), 0, m_SubHeight - 1);

	Out.push_back(Start);

	const int DirX[8] = {1, -1, 0, 0, 1, 1, -1, -1};
	const int DirY[8] = {0, 0, -1, 1, -1, 1, -1, 1};

	const int MaxSteps = std::max(1, m_SubWidth * m_SubHeight);

	for(int Step = 0; Step < MaxSteps; Step++)
	{
		if(!SubCellInBounds(X, Y))
			break;

		const int Index = SubCellIndex(X, Y);
		if(Index < 0 || Index >= (int)m_vSubDistance.size())
			break;

		const int CurDist = m_vSubDistance[Index];
		if(CurDist >= FIELD_INF)
			break;

		if(CurDist == 0)
		{
			const vec2 GoalPos = SubCellCenter(X, Y);
			if(distance(Out.back(), GoalPos) > 4.0f)
				Out.push_back(GoalPos);
			break;
		}

		int BestX = X;
		int BestY = Y;
		int BestDist = CurDist;

		for(int i = 0; i < 8; i++)
		{
			const int NX = X + DirX[i];
			const int NY = Y + DirY[i];

			if(!SubCellSafe(NX, NY))
				continue;

			if(i >= 4)
			{
				if(!SubCellSafe(NX, Y) || !SubCellSafe(X, NY))
					continue;
			}

			const int NIndex = SubCellIndex(NX, NY);
			if(NIndex < 0 || NIndex >= (int)m_vSubDistance.size())
				continue;

			const int ND = m_vSubDistance[NIndex];
			if(ND < BestDist)
			{
				BestDist = ND;
				BestX = NX;
				BestY = NY;
			}
		}

		if(BestX == X && BestY == Y)
			break;

		X = BestX;
		Y = BestY;

		const vec2 P = SubCellCenter(X, Y);
		if(distance(Out.back(), P) > 4.0f)
			Out.push_back(P);
	}

	if(!Out.empty() && distance(Out.back(), Target) > 8.0f)
	{
		if(distance(Out.back(), Target) <= 24.0f || HasLineClear(Out.back(), Target))
			Out.push_back(Target);
	}

	return Out;
}

bool CTasPathfinder::FindPath(
	const CTasState &Start,
	const vec2 &Target,
	std::vector<CTasAction> &vOutActions,
	std::vector<CTasState> &vOutStates,
	std::vector<vec2> &vOutGridPath)
{
	vOutActions.clear();
	vOutStates.clear();
	vOutGridPath.clear();
	m_SimBudgetUsed = 0;

	if(!m_pSimulator || !m_pSimulator->IsInitialized())
		return false;
	if(!m_CacheBuilt || m_Width <= 0 || m_Height <= 0)
		return false;
	if(!Start.m_Alive || FrozenState(Start))
		return false;

	if(GoalReached(Start, Target))
		return true;

	if(!BuildDistanceField(Target))
		return false;

	m_vGuidePath = BuildDebugPath(Start.m_Pos, Target);
	vOutGridPath = m_vGuidePath;
	if(vOutGridPath.empty())
	{
		vOutGridPath.push_back(Start.m_Pos);
		vOutGridPath.push_back(Target);
		m_vGuidePath = vOutGridPath;
	}

	CTasState Cur = Start;
	int NoProgressCounter = 0;

	for(int Segment = 0; Segment < 8192; Segment++)
	{
		if(GoalReached(Cur, Target))
			return true;

		if(m_SimBudgetUsed >= MAX_SIMS_TOTAL)
			return false;

		const int StartField = DistanceAtPos(Cur.m_Pos);
		const float StartGoalDist = distance(Cur.m_Pos, Target);

		float StartGuideProgress = 0.0f;
		float StartGuideDistance = 0.0f;
		vec2 StartGuideDir(0.0f, 0.0f);
		const bool HasStartGuide = SampleGuidePath(Cur.m_Pos, StartGuideProgress, StartGuideDistance, StartGuideDir);

		float LookAhead = 192.0f;
		if(StartGoalDist > 8192.0f)
			LookAhead = 1280.0f;
		else if(StartGoalDist > 4096.0f)
			LookAhead = 1024.0f;
		else if(StartGoalDist > 2048.0f)
			LookAhead = 896.0f;
		else if(StartGoalDist > 1024.0f)
			LookAhead = 768.0f;
		else if(StartGoalDist > 384.0f)
			LookAhead = 448.0f;

		vec2 LocalTarget = PickGuideLookAhead(Cur.m_Pos, Target, LookAhead);
		if(distance(LocalTarget, Cur.m_Pos) < 48.0f)
			LocalTarget = Target;

		std::vector<CTasAction> vSegActions;
		std::vector<CTasState> vSegStates;

		bool Planned = PlanChunk(Cur, LocalTarget, vSegActions, vSegStates);

		if((!Planned || vSegStates.empty()) && distance(LocalTarget, Target) > 64.0f)
		{
			vSegActions.clear();
			vSegStates.clear();
			Planned = PlanChunk(Cur, Target, vSegActions, vSegStates);
		}

		if((!Planned || vSegStates.empty()))
		{
			vSegActions.clear();
			vSegStates.clear();
			Planned = PlanFallback(Cur, LocalTarget, vSegActions, vSegStates);
		}

		if((!Planned || vSegStates.empty()) && distance(LocalTarget, Target) > 64.0f)
		{
			vSegActions.clear();
			vSegStates.clear();
			Planned = PlanFallback(Cur, Target, vSegActions, vSegStates);
		}

		if(!Planned || vSegStates.empty())
			return false;

		const CTasState &EndState = vSegStates.back();
		const int EndField = DistanceAtPos(EndState.m_Pos);
		const float EndGoalDist = distance(EndState.m_Pos, Target);
		const float MoveDist = distance(Cur.m_Pos, EndState.m_Pos);

		bool Progress = false;

		if(StartField >= FIELD_INF && EndField < FIELD_INF)
			Progress = true;
		else if(StartField < FIELD_INF && EndField < FIELD_INF && EndField + 16 < StartField)
			Progress = true;

		if(EndGoalDist + 16.0f < StartGoalDist)
			Progress = true;

		float EndGuideProgress = 0.0f;
		float EndGuideDistance = 0.0f;
		vec2 EndGuideDir(0.0f, 0.0f);
		if(HasStartGuide && SampleGuidePath(EndState.m_Pos, EndGuideProgress, EndGuideDistance, EndGuideDir))
		{
			if(EndGuideProgress > StartGuideProgress + 12.0f)
				Progress = true;
			if(EndGuideProgress > StartGuideProgress + 28.0f)
				Progress = true;
			if(EndGuideProgress > StartGuideProgress + 8.0f && EndGuideDistance <= StartGuideDistance + 24.0f)
				Progress = true;
		}

		if(MoveDist < 8.0f)
			Progress = false;

		if(StartGoalDist > 512.0f && MoveDist > 40.0f)
		{
			if(StartField >= FIELD_INF || EndField <= StartField + 16)
				Progress = true;
		}

		const float StartSpeed = length(Cur.m_Vel);
		const float EndSpeed = length(EndState.m_Vel);

		if(StartGoalDist <= 96.0f && EndGoalDist <= StartGoalDist + 8.0f && EndSpeed + 0.75f < StartSpeed)
			Progress = true;

		if(!Progress)
			NoProgressCounter++;
		else
			NoProgressCounter = 0;

		if(NoProgressCounter > 18)
			return false;

		vOutActions.insert(vOutActions.end(), vSegActions.begin(), vSegActions.end());
		vOutStates.insert(vOutStates.end(), vSegStates.begin(), vSegStates.end());
		Cur = EndState;
	}

	return GoalReached(Cur, Target);
}

std::vector<vec2> CTasPathfinder::FindGridPath(const vec2 &Start, const vec2 &End)
{
	if(!m_CacheBuilt || m_Width <= 0 || m_Height <= 0)
		return {};

	if(!BuildDistanceField(End))
		return {};

	m_vGuidePath = BuildDebugPath(Start, End);
	return m_vGuidePath;
}



