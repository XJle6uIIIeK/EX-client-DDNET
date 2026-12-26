#pragma once

#include <base/vmath.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace GhostPace
{
	struct SSample
	{
		vec2 m_Pos;
		int m_Tick;
		int m_Departure;
	};

	class CComparison
	{
		std::vector<SSample> m_vPath;
		int m_Last = -1;
		int m_LastTick = -1;
		int m_LastMatchTick = -1;
		int m_FinishMs = 0;
		int m_Hz = 0;
		vec2 m_Anchor{};
		float m_ReferenceTick = 0;
	public:
		std::string m_Owner;
		std::optional<float> m_Delta;
		bool m_Estimated = false;

		void Restart()
		{
			m_Last = m_LastTick = m_LastMatchTick = -1;
			m_Estimated = false;
			m_Delta.reset();
		}

		bool Matches(const char *pName, int FinishMs) const
		{
			return m_Owner == pName && m_FinishMs == FinishMs && !m_vPath.empty();
		}

		template<typename TPath>
		void Remember(const TPath &Path, int Start, const char *pName, int FinishMs, int Hz)
		{
			if(FinishMs <= 0 || Hz <= 0 || (m_Owner == pName && m_FinishMs > 0 && m_FinishMs < FinishMs))
				return;
			Restart();
			m_Owner = pName;
			m_FinishMs = FinishMs;
			m_Hz = Hz;
			m_vPath.clear();
			const int64_t FinishTick = int64_t(FinishMs) * Hz / 1000;
			for(int i = 0; i < Path.Size(); ++i)
			{
				const auto *p = Path.Get(i);
				const int64_t Tick = int64_t(p->m_Tick) - Start;
				if(Tick < 0 || Tick > FinishTick || Tick > 100000000 || (!m_vPath.empty() && Tick <= m_vPath.back().m_Departure))
					continue;
				const vec2 Pos(p->m_X, p->m_Y);
				// Keep both ends of a wait without searching through every frozen tick.
				if(!m_vPath.empty() && m_vPath.back().m_Pos == Pos && Tick - m_vPath.back().m_Departure <= Hz)
					m_vPath.back().m_Departure = int(Tick);
				else
					m_vPath.push_back({Pos, int(Tick), int(Tick)});
			}
			// A partial or offset recording is not a valid clock for this finish.
			if(m_vPath.size() < 2 || m_vPath.front().m_Tick > Hz * 2 || FinishTick - m_vPath.back().m_Departure > Hz * 2)
				m_vPath.clear();
		}

		void Update(vec2 Pos, int Tick, int Hz)
		{
			if(Tick < 0 || Hz <= 0 || Hz != m_Hz || m_vPath.size() < 2)
			{
				Restart();
				return;
			}
			if(Tick < m_LastTick)
				Restart();
			if(Tick == m_LastTick)
				return;
			m_LastTick = Tick;
			if(m_Last >= 0 && distance(Pos, m_Anchor) < 1.0f)
			{
				m_Estimated = false;
				m_LastMatchTick = Tick;
				m_Delta = (Tick - m_ReferenceTick) / Hz;
				return;
			}
			// Snapshots can be sparse. Bound the search in race ticks, not sample indices.
			const int Previous = m_Last < 0 ? Tick : m_vPath[m_Last].m_Tick;
			const int Elapsed = m_Last < 0 ? 0 : Tick - m_LastMatchTick;
			const int Earliest = std::max(0, Previous - Hz);
			const int Departure = m_Last < 0 ? std::max(Tick, m_vPath.front().m_Departure) : m_vPath[m_Last].m_Departure;
			const int64_t Latest = int64_t(Departure) + 3 * Hz + std::min(Elapsed, 10 * Hz);
			const auto BeginIt = std::lower_bound(m_vPath.begin(), m_vPath.end(), Earliest,
				[](const SSample &Point, int Time) { return Point.m_Tick < Time; });
			const int Begin = std::max(1, int(BeginIt - m_vPath.begin()));
			float Best = 96 * 96;
			float Matched = 0;
			int Index = -1;
			for(int i = Begin; i < int(m_vPath.size()) && m_vPath[i].m_Tick <= Latest; ++i)
			{
				const auto &A = m_vPath[i - 1];
				const auto &B = m_vPath[i];
				const vec2 D = B.m_Pos - A.m_Pos;
				const float Len = dot(D, D);
				// Do not interpolate across teleports or long recording gaps.
				const float T = Len > 0 && Len < 128 * 128 && B.m_Tick - A.m_Departure <= Hz ?
					std::clamp(dot(Pos - A.m_Pos, D) / Len, 0.0f, 1.0f) : 1.0f;
				const vec2 Error = Pos - (A.m_Pos + D * T);
				const float Time = T <= 0 ? (float)A.m_Tick : A.m_Departure + T * (B.m_Tick - A.m_Departure);
				if(Time < Earliest)
					continue;
				const float Continuity = (Time - (Time > Departure ? Departure : Previous)) / Hz;
				const float Score = dot(Error, Error) + Continuity * Continuity * 4;
				if(Score < Best)
				{
					Best = Score;
					Matched = Time;
					Index = i;
				}
			}
			if(Index < 0)
			{
				if(m_Last >= 0)
				{
					m_Estimated = true;
					m_Delta = (Tick - m_ReferenceTick) / Hz;
				}
				return;
			}
			m_Estimated = false;
			m_Anchor = Pos;
			m_LastMatchTick = Tick;
			m_ReferenceTick = Matched;
			m_Last = Index;
			m_Delta = (Tick - m_ReferenceTick) / Hz;
		}
	};

	inline CComparison Run;
}
