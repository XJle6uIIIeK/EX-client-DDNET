#pragma once

#include <base/vmath.h>
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

namespace GhostPace
{
	struct SSample
	{
		vec2 m_Pos;
		int m_Tick;
	};

	class CComparison
	{
		std::vector<SSample> m_vPath;
		int m_Last = -1;
		int m_LastTick = -1;
		vec2 m_Anchor{};
		float m_ReferenceTick = 0;
	public:
		std::string m_Owner;
		std::optional<float> m_Delta;
		bool m_Estimated = false;

		void Restart()
		{
			m_Last = m_LastTick = -1;
			m_Estimated = false;
			m_Delta.reset();
		}

		template<typename TPath>
		void Remember(TPath &Path, int Start, const char *pName)
		{
			Restart();
			m_Owner = pName;
			m_vPath.clear();
			for(int i = 0; i < Path.Size(); ++i)
			{
				const auto *p = Path.Get(i);
				const int64_t Tick = int64_t(p->m_Tick) - Start;
				if(Tick < 0 || Tick > 100000000 || (!m_vPath.empty() && Tick <= m_vPath.back().m_Tick))
					continue;
				m_vPath.push_back({vec2(p->m_X, p->m_Y), int(Tick)});
			}
		}

		void Update(vec2 Pos, int Tick, int Hz)
		{
			if(Tick < 0 || Hz <= 0 || m_vPath.size() < 2)
				return;
			if(Tick < m_LastTick)
				Restart();
			if(Tick == m_LastTick)
				return;
			m_LastTick = Tick;
			if(m_Last >= 0 && distance(Pos, m_Anchor) < 1.0f)
			{
				m_Estimated = false;
				m_Delta = (Tick - m_ReferenceTick) / Hz;
				return;
			}
			const int Begin = std::max(1, m_Last - 2 * Hz);
			const int End = std::min(int(m_vPath.size()), std::max(30 * Hz, m_Last + 30 * Hz));
			float Best = 96 * 96;
			float Matched = 0;
			int Index = -1;
			for(int i = Begin; i < End; ++i)
			{
				const auto &A = m_vPath[i - 1];
				const auto &B = m_vPath[i];
				const vec2 D = B.m_Pos - A.m_Pos;
				const float Len = dot(D, D);
				// Do not interpolate across teleports or long recording gaps.
				const float T = Len > 0 && Len < 128 * 128 && B.m_Tick - A.m_Tick <= Hz ?
					std::clamp(dot(Pos - A.m_Pos, D) / Len, 0.0f, 1.0f) : 1.0f;
				const vec2 Error = Pos - (A.m_Pos + D * T);
				const float Time = A.m_Tick + T * (B.m_Tick - A.m_Tick);
				const float Continuity = (Time - (m_Last < 0 ? Tick : m_vPath[m_Last].m_Tick)) / Hz;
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
			m_ReferenceTick = Matched;
			m_Last = Index;
			const float Delta = (Tick - Matched) / Hz;
			m_Delta = m_Delta ? *m_Delta + (Delta - *m_Delta) * 0.3f : Delta;
		}
	};

	inline CComparison Run;
}
