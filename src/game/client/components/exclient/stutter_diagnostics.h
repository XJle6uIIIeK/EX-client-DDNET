// 请抬头享受阳光｜日子很好 我很我---------致咩子
#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_STUTTER_DIAGNOSTICS_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_STUTTER_DIAGNOSTICS_H

#include <base/types.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

inline constexpr double EX_STUTTER_TARGET_FPS = 300.0;
inline constexpr double EX_STUTTER_RECOVERY_MS = 1000.0;
inline constexpr double EX_STUTTER_PERIODIC_FLUSH_MS = 10000.0;

constexpr double ExStutterFrameBudgetMs()
{
	return 1000.0 / EX_STUTTER_TARGET_FPS;
}

inline bool ExStutterFrameBelowTarget(double FrameMs)
{
	return std::isfinite(FrameMs) && FrameMs > ExStutterFrameBudgetMs();
}

// 限帧时允许半个周期的调度抖动。未知上限或未限帧时沿用 300 FPS 诊断预算。
inline bool ExStutterNeedsDetail(double FrameMs, int RenderLimit)
{
	if(RenderLimit <= 0 || RenderLimit >= EX_STUTTER_TARGET_FPS)
		return ExStutterFrameBelowTarget(FrameMs);
	return std::isfinite(FrameMs) && FrameMs >= 1500.0 / RenderLimit;
}

enum class EExStutterFlushReason
{
	NONE,
	PERIODIC,
	RECOVERED,
	DISABLED,
	SHUTDOWN,
};

enum class EExStutterLimitCause
{
	NONE,
	VSYNC,
	CONFIGURED_LIMIT,
	INACTIVE_LIMIT,
	IDLE_THROTTLE,
};

inline EExStutterLimitCause ExDetermineStutterLimitCause(bool Vsync, int ConfiguredRenderLimit, int InactiveRenderLimit, bool WindowActive, int IdleRenderLimit = 0)
{
	if(!WindowActive && InactiveRenderLimit > 0 && InactiveRenderLimit < (int)EX_STUTTER_TARGET_FPS)
		return EExStutterLimitCause::INACTIVE_LIMIT;
	if(ConfiguredRenderLimit > 0 && ConfiguredRenderLimit < (int)EX_STUTTER_TARGET_FPS)
		return EExStutterLimitCause::CONFIGURED_LIMIT;
	if(IdleRenderLimit > 0 && IdleRenderLimit < (int)EX_STUTTER_TARGET_FPS)
		return EExStutterLimitCause::IDLE_THROTTLE;
	if(Vsync)
		return EExStutterLimitCause::VSYNC;
	return EExStutterLimitCause::NONE;
}

inline const char *ExStutterFlushReasonName(EExStutterFlushReason Reason)
{
	switch(Reason)
	{
	case EExStutterFlushReason::PERIODIC: return "periodic";
	case EExStutterFlushReason::RECOVERED: return "recovered";
	case EExStutterFlushReason::DISABLED: return "diagnostics_disabled";
	case EExStutterFlushReason::SHUTDOWN: return "shutdown";
	case EExStutterFlushReason::NONE: return "none";
	}
	return "none";
}

inline const char *ExStutterLimitCauseName(EExStutterLimitCause Cause)
{
	switch(Cause)
	{
	case EExStutterLimitCause::VSYNC: return "vsync";
	case EExStutterLimitCause::CONFIGURED_LIMIT: return "configured_limit";
	case EExStutterLimitCause::INACTIVE_LIMIT: return "inactive_limit";
	case EExStutterLimitCause::IDLE_THROTTLE: return "idle_throttle";
	case EExStutterLimitCause::NONE: return "none";
	}
	return "none";
}

struct SExStutterFrameDecision
{
	bool m_Started = false;
	bool m_FlushWindow = false;
	bool m_Ended = false;
	bool m_BelowTarget = false;
	EExStutterFlushReason m_Reason = EExStutterFlushReason::NONE;
	uint64_t m_StutterId = 0;
	uint64_t m_Segment = 0;
};

class CExStutterEpisodeTracker
{
public:
	SExStutterFrameDecision RecordFrame(uint64_t FrameId, double FrameMs)
	{
		SExStutterFrameDecision Decision;
		if(!std::isfinite(FrameMs) || FrameMs <= 0.0)
			return Decision;

		Decision.m_BelowTarget = ExStutterFrameBelowTarget(FrameMs);
		if(!m_Active)
		{
			if(!Decision.m_BelowTarget)
				return Decision;
			m_Active = true;
			++m_StutterId;
			m_Segment = 0;
			m_WindowElapsedMs = 0.0;
			m_RecoveryElapsedMs = 0.0;
			m_WindowStartFrame = FrameId;
			Decision.m_Started = true;
		}

		m_WindowElapsedMs += FrameMs;
		if(Decision.m_BelowTarget)
		{
			m_RecoveryElapsedMs = 0.0;
			m_LastBelowTargetFrame = FrameId;
		}
		else
		{
			m_RecoveryElapsedMs += FrameMs;
		}

		Decision.m_StutterId = m_StutterId;
		Decision.m_Segment = m_Segment;
		if(!Decision.m_BelowTarget && m_RecoveryElapsedMs >= EX_STUTTER_RECOVERY_MS)
		{
			Decision.m_FlushWindow = true;
			Decision.m_Ended = true;
			Decision.m_Reason = EExStutterFlushReason::RECOVERED;
			m_Active = false;
			m_WindowElapsedMs = 0.0;
			m_RecoveryElapsedMs = 0.0;
		}
		else if(m_WindowElapsedMs >= EX_STUTTER_PERIODIC_FLUSH_MS)
		{
			Decision.m_FlushWindow = true;
			Decision.m_Reason = EExStutterFlushReason::PERIODIC;
			m_WindowElapsedMs = 0.0;
			m_WindowStartFrame = FrameId + 1;
			++m_Segment;
		}
		return Decision;
	}

	SExStutterFrameDecision Flush(EExStutterFlushReason Reason)
	{
		SExStutterFrameDecision Decision;
		if(!m_Active)
			return Decision;
		Decision.m_FlushWindow = true;
		Decision.m_Ended = true;
		Decision.m_Reason = Reason;
		Decision.m_StutterId = m_StutterId;
		Decision.m_Segment = m_Segment;
		m_Active = false;
		m_WindowElapsedMs = 0.0;
		m_RecoveryElapsedMs = 0.0;
		return Decision;
	}

	bool Active() const { return m_Active; }
	uint64_t StutterId() const { return m_StutterId; }
	uint64_t Segment() const { return m_Segment; }
	uint64_t WindowStartFrame() const { return m_WindowStartFrame; }
	uint64_t LastBelowTargetFrame() const { return m_LastBelowTargetFrame; }

private:
	bool m_Active = false;
	uint64_t m_StutterId = 0;
	uint64_t m_Segment = 0;
	uint64_t m_WindowStartFrame = 0;
	uint64_t m_LastBelowTargetFrame = 0;
	double m_WindowElapsedMs = 0.0;
	double m_RecoveryElapsedMs = 0.0;
};

class CExStutterSampleSeries
{
public:
	// 在提交整帧前准备容量，避免多个序列中途分配留下半帧。
	void PrepareRecord(double Value)
	{
		if(!std::isfinite(Value) || Value < 0.0 || m_vSamples.size() < m_vSamples.capacity())
			return;
		const size_t Capacity = m_vSamples.capacity();
		const size_t Maximum = m_vSamples.max_size();
		if(m_vSamples.size() == Maximum)
			throw std::length_error("stutter sample series");
		const size_t Next = Capacity == 0 ? 1 : Capacity > Maximum - Capacity ? Maximum :
											Capacity * 2;
		m_vSamples.reserve(Next);
	}

	void Record(double Value, uint64_t FrameId)
	{
		if(!std::isfinite(Value) || Value < 0.0)
			return;
		m_vSamples.push_back(Value);
		m_Total += Value;
		if(m_vSamples.size() == 1 || Value > m_Max)
		{
			m_Max = Value;
			m_MaxFrame = FrameId;
		}
	}

	double Percentile(double Percent)
	{
		if(m_vSamples.empty() || std::isnan(Percent))
			return 0.0;
		const size_t Rank = (size_t)std::ceil(std::clamp(Percent, 0.0, 100.0) / 100.0 * m_vSamples.size());
		const size_t Index = std::min(m_vSamples.size() - 1, Rank > 0 ? Rank - 1 : (size_t)0);
		// 样本不暴露时序，累计值与最大帧单独维护；原地选择避免卡顿报告再次复制并完整排序。
		std::nth_element(m_vSamples.begin(), m_vSamples.begin() + Index, m_vSamples.end());
		return m_vSamples[Index];
	}

	void Reset()
	{
		m_vSamples.clear();
		m_Total = 0.0;
		m_Max = 0.0;
		m_MaxFrame = 0;
	}

	bool Empty() const { return m_vSamples.empty(); }
	size_t Count() const { return m_vSamples.size(); }
	double Total() const { return m_Total; }
	double Average() const { return m_vSamples.empty() ? 0.0 : m_Total / m_vSamples.size(); }
	double Max() const { return m_Max; }
	uint64_t MaxFrame() const { return m_MaxFrame; }

private:
	std::vector<double> m_vSamples;
	double m_Total = 0.0;
	double m_Max = 0.0;
	uint64_t m_MaxFrame = 0;
};

#endif
