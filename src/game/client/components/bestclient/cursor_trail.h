#ifndef GAME_CLIENT_COMPONENTS_BESTCLIENT_CURSOR_TRAIL_H
#define GAME_CLIENT_COMPONENTS_BESTCLIENT_CURSOR_TRAIL_H

#include "motion_blur.h"
#include <base/vmath.h>
#include <array>

class CCursorTrail
{
	struct SSample
	{
		vec2 m_Pos;
		int64_t m_Time;
	};
	std::array<SSample, 12> m_aSamples{};
	int m_Next = 0;
	int64_t m_Last = 0;

public:
	template<typename F>
	void Draw(vec2 Pos, F DrawSample)
	{
		if(!BcMotionBlurEnabled())
		{
			m_Last = 0;
			return;
		}

		const int64_t Now = time_get();
		const float Strength = g_Config.m_BcMotionBlurStrength / 95.0f;
		const float Lifetime = (0.032f + Strength * 0.068f) * time_freq();
		if(!m_Last || Now - m_Last > Lifetime)
			m_aSamples = {};
		else
		{
			for(size_t i = 0; i < m_aSamples.size(); ++i)
			{
				const auto &Sample = m_aSamples[(m_Next + i) % m_aSamples.size()];
				const float Fade = 1.0f - (Now - Sample.m_Time) / Lifetime;
				if(Sample.m_Time && Fade > 0.0f && distance(Sample.m_Pos, Pos) > 0.5f)
					DrawSample(Sample.m_Pos, Fade * (0.14f + Strength * 0.28f));
			}
			if(Now - m_Last < Lifetime / m_aSamples.size())
				return;
		}
		m_aSamples[m_Next] = {Pos, Now};
		m_Next = (m_Next + 1) % m_aSamples.size();
		m_Last = Now;
	}
};

#endif
