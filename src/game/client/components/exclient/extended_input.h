#pragma once

#include <base/vmath.h>
#include <algorithm>
#include <cmath>

namespace ExtendedInput
{
inline int Ticks = 1;
inline int Extrapolation = 40;
inline int Interpolation = 65;
inline int Adaptive = 1;

// Compare whole simulation samples before interpolation splits a warp into small steps.
inline bool Discontinuous(vec2 From, vec2 To, float Travel, bool TeleExit)
{
	const float Gap = distance(From, To);
	return Gap > Travel + 64.0f || (TeleExit && Gap > Travel + 8.0f);
}

struct CTrack
{
	vec2 m_Target{};
	vec2 m_Position{};
	double m_Last = 0.0;
	double m_HookUntil = 0.0;
	double m_LastRelease = -1.0;
	double m_RehookUntil = 0.0;
	bool m_Incoming = false;

	void UpdateIncoming(bool Incoming, double Now)
	{
		if(m_Incoming && !Incoming)
		{
			m_LastRelease = Now;
			m_RehookUntil = Now + 0.20;
		}
		if(!m_Incoming && Incoming && Now - m_LastRelease < 0.5)
			m_RehookUntil = Now + 0.22;
		m_Incoming = Incoming;
	}
	vec2 m_CorrectionSpeed{};
	vec2 m_RenderSpeed{};

	// Only constrain the visual offset. Physics already resolved the actual character box.
	template<typename TBlocked>
	vec2 Constrain(TBlocked Blocked)
	{
		const vec2 Offset = m_Position - m_Target;
		const float Len = length(Offset);
		if(Len < 0.001f)
			return m_Position;
		// Sample from the simulated side so an offset cannot cross a one-tile wall.
		const int Steps = std::clamp(static_cast<int>(std::ceil(Len / 12.0f)), 1, 64);
		for(int i = 1; i <= Steps; ++i)
		{
			if(Len <= 768.0f && !Blocked(m_Target + Offset * (static_cast<float>(i) / Steps)))
				continue;
			m_Position = m_Target;
			m_CorrectionSpeed = m_RenderSpeed = vec2(0, 0);
			break;
		}
		return m_Position;
	}

	// Advance by normal movement immediately. Only smooth the residual correction.
	vec2 Update(vec2 Target, vec2 Velocity, double Now, float TickRate, float DurationMs, bool Hook = false, bool Pulling = false)
	{
		const float Dt = static_cast<float>(Now - m_Last);
		vec2 Result = Target;
		const vec2 PreviousSpeed = m_CorrectionSpeed;
		const vec2 PreviousMotion = m_RenderSpeed;
		m_RenderSpeed = Velocity * TickRate;
		m_CorrectionSpeed = vec2(0, 0);
		if(m_Last > 0 && Dt > 0 && Dt < 0.2f && DurationMs > 0 && distance(Target, m_Target) < (Hook ? 400.0f : 128.0f))
		{
			const vec2 Delta = Target - m_Target;
			const vec2 Motion = Velocity * (Dt * TickRate);
			const float Error = length(Delta - Motion);
			if(Hook)
			{
				// Follow the simulated movement. A late snapshot may reverse the
				// position error, but should not reverse the correction in one frame.
				const vec2 Base = m_Position + Motion;
				const vec2 Residual = Target - Base;
				const float Len = length(Residual);
				const float Speed = length(Velocity) * TickRate;
				const bool Rehook = Now < m_RehookUntil;
				const float Limit = std::min(Rehook ? 550.0f : 420.0f, 125.0f + 0.14f * Speed + 2.8f * Len);
				const float Response = std::clamp(DurationMs * 0.001f, 0.035f, 0.22f);
				// Exact critically damped step, in world units and seconds.
				const float Omega = std::min(75.0f, (Pulling ? 5.0f : 4.0f) / Response);
				const vec2 Goal = Residual * std::min(1.0f, 2.0f * Limit / (Omega * std::max(Len, 0.001f)));
				const float X = Omega * Dt;
				const float Decay = std::exp(-X);
				Result = Base + Goal * (1.0f - (1.0f + X) * Decay) + PreviousSpeed * (Dt * Decay);
				m_CorrectionSpeed = (PreviousSpeed * (1.0f - X) + Goal * (Omega * X)) * Decay;
				// Limit the combined acceleration, including reversals on resimulation.
				// Integrate the ramp for the part of the frame it actually occupies.
				const vec2 Desired = (Result - m_Position) / Dt;
				const vec2 Change = Desired - PreviousMotion;
				const float Jump = length(Change);
				if(Jump > 0.01f && (Rehook || Error > 60.0f * Dt || Len > 0.1f || length(PreviousSpeed) > 1.0f))
				{
					const float Accel = Rehook ? 8000.0f : (dot(PreviousMotion, Change) < 0.0f ? 16500.0f : 11500.0f);
					const float Ramp = std::min(Jump / Accel, Dt);
					m_RenderSpeed = PreviousMotion + Change * (Ramp * Accel / Jump);
					Result = m_Position + m_RenderSpeed * Dt + (PreviousMotion - m_RenderSpeed) * (0.5f * Ramp);
				}
				else
					m_RenderSpeed = Desired;
			}
			else
			{
				const vec2 Step = Error > 60.0f * Dt ? mix(Motion, Delta, 60.0f * Dt / Error) : Delta;
				const vec2 Offset = m_Position + Step - Target;
				const float Len = std::max(0.001f, length(Offset));
				Result += Offset * (std::exp(-3000.0f * Dt / DurationMs) * std::min(1.0f, 32.0f / Len));
			}
		}
		m_Last = Now;
		m_Target = Target;
		m_Position = Result;
		return Result;
	}
};
}
