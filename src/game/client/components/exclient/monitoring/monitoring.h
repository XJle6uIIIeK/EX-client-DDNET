// 请抬头享受阳光｜日子很好 我很我---------致咩子
#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_MONITORING_MONITORING_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_MONITORING_MONITORING_H

#include <base/system.h>
#include <base/types.h>

#include <game/client/ExUi/UiTokens.h>
#include <game/client/component.h>
#include <game/client/ui.h>
#include <game/client/ui_rect.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <thread>

enum class EExConnectionGrade
{
	NORMAL,
	ELEVATED,
	SEVERE,
	DISCONNECTED,
};

enum class EExDiagnosticCause
{
	NONE,
	SNAPSHOT_GAP,
	PREDICTION,
	PREDICTION_JITTER,
	CLIENT_PERFORMANCE,
};

struct SExNetworkMetrics
{
	struct STrafficStats
	{
		uint64_t m_Packets = 0;
		uint64_t m_PayloadBytes = 0;
		uint64_t m_OverheadBytes = 0;
		uint64_t m_TotalBytes = 0;
		uint64_t m_AveragePayloadBytes = 0;
		float m_RateKibPerSec = -1.0f;
	};

	float m_PingMs = -1.0f;
	float m_PredictionLeadMs = -1.0f;
	float m_PredictionMarginMs = -1.0f;
	float m_PredictionJitterMs = -1.0f;
	float m_SnapshotGapMs = -1.0f;
	int m_SnapshotTickGap = -1;
	float m_SnapshotRatePerSec = -1.0f;
	float m_SnapshotPayloadBytesPerSec = -1.0f;
	float m_SnapshotPartRatePerSec = -1.0f;
	float m_GameTimeMarginMs = std::numeric_limits<float>::quiet_NaN();
	float m_GameTimeCorrectionMs = -1.0f;
	float m_GameTimeAheadRatePct = -1.0f;
	float m_DownPayloadBytesPerSec = -1.0f;
	float m_UpPayloadBytesPerSec = -1.0f;
	int m_VitalResendCount = -1;
	STrafficStats m_Send;
	STrafficStats m_Recv;
	bool m_ConnectionProblems = false;
	bool m_Connected = false;
};

struct SExPerformanceMetrics
{
	struct SGraphicsMemoryStats
	{
		uint64_t m_TextureKiB = 0;
		uint64_t m_BufferKiB = 0;
		uint64_t m_StreamedKiB = 0;
		uint64_t m_StagingKiB = 0;
	};

	float m_Fps = 0.0f;
	float m_FrameTimeMs = 0.0f;
	float m_FrameTimeP95Ms = -1.0f;
	float m_FrameTimeP99Ms = -1.0f;
	// 主循环 CPU 忙时（不含 vsync/休眠等待）。后台预算看这一组，不能看墙钟帧间隔。
	float m_MainThreadTimeMs = 0.0f;
	float m_MainThreadTimeP95Ms = -1.0f;
	float m_FpsOnePctLow = -1.0f;
	int m_LongFrameCount = 0;
	float m_FrameTimeUs = 0.0f;
	float m_CpuUsagePct = -1.0f;
	float m_TotalCpuUsagePct = -1.0f;
	float m_MemoryUsageMb = -1.0f;
	float m_GpuUtilPct = -1.0f;
	float m_GpuDedicatedVramMb = -1.0f;
	float m_GpuDedicatedVramBudgetMb = -1.0f;
	float m_GpuSharedVramMb = -1.0f;
	float m_DiskReadMbPerSec = -1.0f;
	float m_PredictionTimeMs = 0.0f;
	float m_PredictionStress = 0.0f;
	int m_GameTick = 0;
	int m_PredictedTick = 0;
	bool m_DeviceSampleAvailable = false;
	SGraphicsMemoryStats m_GraphicsMemory;
};

struct SExDevicePerfSample
{
	float m_CpuUsagePct = -1.0f;
	float m_TotalCpuUsagePct = -1.0f;
	float m_MemoryUsageMb = -1.0f;
	float m_GpuUtilPct = -1.0f;
	float m_GpuDedicatedVramMb = -1.0f;
	float m_GpuDedicatedVramBudgetMb = -1.0f;
	float m_GpuSharedVramMb = -1.0f;
	float m_GpuAdapterDedicatedUsedMiB = -1.0f;
	float m_GpuAdapterDedicatedTotalMiB = -1.0f;
	float m_GpuAdapterDedicatedHeadroomMiB = -1.0f;
	float m_DiskReadMbPerSec = -1.0f;
	bool m_Available = false;
};

// 后台采样回调，不访问客户端、配置或图形对象。
SExDevicePerfSample ExSampleProcessPerf();

struct SExDevicePerfSnapshot
{
	SExDevicePerfSample m_Sample;
	uint64_t m_Version = 0;
};

class CExDevicePerfVersionTracker
{
	uint64_t m_LastSeenVersion = 0;

public:
	void Reset() { m_LastSeenVersion = 0; }
	bool Observe(uint64_t Version)
	{
		if(Version == 0 || Version == m_LastSeenVersion)
			return false;
		m_LastSeenVersion = Version;
		return true;
	}
};

class CExDevicePerfSnapshotCache
{
public:
	SExDevicePerfSnapshot Publish(const SExDevicePerfSample &Sample);
	void Reset();
	SExDevicePerfSnapshot Snapshot() const;

private:
	mutable std::mutex m_Mutex;
	SExDevicePerfSnapshot m_Snapshot;
};

class CExAsyncDevicePerfSampler
{
public:
	using FSampleOverride = std::function<SExDevicePerfSample()>;

	class ISampleSource
	{
	public:
		virtual ~ISampleSource() = default;
		virtual SExDevicePerfSample Sample() = 0;
	};

	// 实际线程/设备源创建边界；借用的操作对象须覆盖采样器及工作线程的使用期。
	class COperations
	{
	public:
		virtual ~COperations() = default;
		virtual std::thread CreateThread(std::function<void()> Entry);
		virtual std::unique_ptr<ISampleSource> CreateSource();
	};

	explicit CExAsyncDevicePerfSampler(FSampleOverride SampleOverride = {}, std::chrono::milliseconds PollInterval = std::chrono::milliseconds(100), COperations *pOperations = nullptr);
	~CExAsyncDevicePerfSampler();

	// 启动/停止由调用方串行管理；暂停与快照可和工作线程并行。
	bool EnsureStarted() noexcept;
	void SetEnabled(bool Enabled);
	void Stop();
	SExDevicePerfSnapshot Snapshot() const;

private:
	void Run();

	FSampleOverride m_SampleOverride;
	std::chrono::milliseconds m_PollInterval;
	COperations *m_pOperations;
	CExDevicePerfSnapshotCache m_Cache;
	std::thread m_Thread;
	mutable std::mutex m_StateMutex;
	std::condition_variable m_StateCv;
	bool m_Started = false;
	bool m_Enabled = false;
	bool m_StopRequested = false;
	uint64_t m_EnableGeneration = 0;
};

void ExUpdateDevicePerfSamplerState(CExAsyncDevicePerfSampler &Sampler, bool Enabled);

struct SExDiagnosticVerdict
{
	EExConnectionGrade m_Grade = EExConnectionGrade::DISCONNECTED;
	EExDiagnosticCause m_PrimaryCause = EExDiagnosticCause::NONE;
	const char *m_pSummary = "";
	const char *m_pDetail = "";
};

struct SExMonitoringSnapshot
{
	SExNetworkMetrics m_Network;
	SExPerformanceMetrics m_Performance;
	SExDiagnosticVerdict m_Verdict;
};

struct SExMonitoringHudLayout
{
	CUIRect m_PanelRect;
	float m_Scale;
};

inline constexpr int EX_MONITORING_HISTORY_CAPACITY = 180;

inline float ExMonitoringBarFraction(const std::array<float, EX_MONITORING_HISTORY_CAPACITY> &aHistory, int HistoryHead, int HistoryCount, int Column)
{
	using namespace ui_token::hud::debug_graph;
	static_assert(BAR_COUNT <= EX_MONITORING_HISTORY_CAPACITY);
	const int Age = BAR_COUNT - 1 - Column;
	if(Age < 0 || Age >= std::min(HistoryCount, BAR_COUNT))
		return 0.0f;
	const int Index = (HistoryHead - 1 - Age + EX_MONITORING_HISTORY_CAPACITY) % EX_MONITORING_HISTORY_CAPACITY;
	const float Sample = aHistory[Index];
	return std::isfinite(Sample) ? std::clamp(Sample / GRAPH_MAX_MS, 0.0f, 1.0f) : 0.0f;
}

inline float ExComputeMonitoringUiScale(float ScreenWidth, float ScreenHeight)
{
	const float WidthScale = ScreenWidth / 1920.0f;
	const float HeightScale = ScreenHeight / 1080.0f;
	const float AreaScale = std::sqrt(std::max(WidthScale * HeightScale, 0.0f));
	return std::clamp(AreaScale, 0.65f, 1.8f);
}

inline float ExComputeRateKibPerSec(float BytesPerSec)
{
	return !std::isfinite(BytesPerSec) || BytesPerSec <= 0.0f ? 0.0f : BytesPerSec / 1024.0f;
}

inline float ExComputeMonitoringPanelOpacity(int OpacityPercent)
{
	return std::clamp(OpacityPercent / 100.0f, 0.0f, 1.0f);
}

inline float ExNormalizeProcessCpuUsagePct(float RawCpuUsagePct, unsigned CpuCount)
{
	if(!std::isfinite(RawCpuUsagePct) || RawCpuUsagePct < 0.0f)
		return -1.0f;
	if(CpuCount == 0)
		return std::clamp(RawCpuUsagePct, 0.0f, 100.0f);
	return std::clamp(RawCpuUsagePct / (float)CpuCount, 0.0f, 100.0f);
}

inline float ExComputeTotalCpuUsagePct(uint64_t PrevIdle, uint64_t PrevTotal, uint64_t CurrentIdle, uint64_t CurrentTotal)
{
	if(PrevTotal == 0 || CurrentTotal <= PrevTotal || CurrentIdle < PrevIdle)
		return -1.0f;

	const uint64_t TotalDelta = CurrentTotal - PrevTotal;
	const uint64_t IdleDelta = CurrentIdle - PrevIdle;
	if(TotalDelta == 0)
		return -1.0f;
	return std::clamp((float)(TotalDelta - std::min(IdleDelta, TotalDelta)) * 100.0f / (float)TotalDelta, 0.0f, 100.0f);
}

inline float ExComputeRollbackMs(float GameTimeMarginMs)
{
	if(!std::isfinite(GameTimeMarginMs))
		return -1.0f;
	return GameTimeMarginMs < 0.0f ? -GameTimeMarginMs : 0.0f;
}

inline float ExComputeDiskReadMbPerSec(uint64_t PrevReadBytes, uint64_t PrevTickNs, uint64_t CurrentReadBytes, uint64_t CurrentTickNs)
{
	if(PrevTickNs == 0 || CurrentTickNs <= PrevTickNs || CurrentReadBytes < PrevReadBytes)
		return -1.0f;

	const uint64_t DeltaNs = CurrentTickNs - PrevTickNs;
	if(DeltaNs == 0)
		return -1.0f;

	const double DeltaBytes = (double)(CurrentReadBytes - PrevReadBytes);
	const double DeltaSeconds = (double)DeltaNs / 1000000000.0;
	return DeltaSeconds > 0.0 ? (float)(DeltaBytes / (1024.0 * 1024.0) / DeltaSeconds) : -1.0f;
}

inline SExNetworkMetrics::STrafficStats ExComputeTrafficStats(const NETSTATS &Prev, const NETSTATS &Current, float SampleIntervalSec)
{
	SExNetworkMetrics::STrafficStats Stats;
	constexpr uint64_t OverheadSize = 14 + 20 + 8;

	if(Current.sent_packets < Prev.sent_packets || Current.sent_bytes < Prev.sent_bytes)
		return Stats;

	Stats.m_Packets = Current.sent_packets - Prev.sent_packets;
	Stats.m_PayloadBytes = Current.sent_bytes - Prev.sent_bytes;
	Stats.m_OverheadBytes = Stats.m_Packets * OverheadSize;
	Stats.m_TotalBytes = Stats.m_PayloadBytes + Stats.m_OverheadBytes;
	Stats.m_AveragePayloadBytes = Stats.m_Packets == 0 ? 0 : Stats.m_PayloadBytes / Stats.m_Packets;
	if(std::isfinite(SampleIntervalSec) && SampleIntervalSec > 0.0f)
		Stats.m_RateKibPerSec = (float)Stats.m_TotalBytes / 1024.0f / SampleIntervalSec;
	return Stats;
}

inline float ExComputeCounterRate(uint64_t Previous, uint64_t Current, float SampleIntervalSec)
{
	if(Current < Previous || !std::isfinite(SampleIntervalSec) || SampleIntervalSec <= 0.0f)
		return -1.0f;
	return (float)(Current - Previous) / SampleIntervalSec;
}

inline SExNetworkMetrics::STrafficStats ExComputeTrafficStats(uint64_t PrevPackets, uint64_t PrevBytes, uint64_t CurrentPackets, uint64_t CurrentBytes, float SampleIntervalSec)
{
	NETSTATS Prev = {};
	Prev.sent_packets = PrevPackets;
	Prev.sent_bytes = PrevBytes;
	NETSTATS Current = {};
	Current.sent_packets = CurrentPackets;
	Current.sent_bytes = CurrentBytes;
	return ExComputeTrafficStats(Prev, Current, SampleIntervalSec);
}

inline void FormatMetricValue(char *pBuf, int BufSize, const char *pUnit, float Value, int Precision = 0)
{
	if(!std::isfinite(Value) || Value < 0.0f)
	{
		str_copy(pBuf, "--", BufSize);
		return;
	}
	if(Precision <= 0)
		str_format(pBuf, BufSize, "%.0f%s", Value, pUnit);
	else
		str_format(pBuf, BufSize, "%.*f%s", Precision, Value, pUnit);
}

inline void FormatRateValue(char *pBuf, int BufSize, float BytesPerSec)
{
	if(!std::isfinite(BytesPerSec) || BytesPerSec < 0.0f)
	{
		str_copy(pBuf, "--", BufSize);
		return;
	}

	const float KibPerSec = ExComputeRateKibPerSec(BytesPerSec);
	if(KibPerSec >= 1024.0f)
		str_format(pBuf, BufSize, "%.1fMiB/s", KibPerSec / 1024.0f);
	else
		str_format(pBuf, BufSize, "%.1fKiB/s", KibPerSec);
}

inline void FormatCpuRatioValue(char *pBuf, int BufSize, float ProcessCpuPct, float TotalCpuPct)
{
	if(!std::isfinite(ProcessCpuPct) || ProcessCpuPct < 0.0f)
	{
		str_copy(pBuf, "--", BufSize);
		return;
	}
	if(!std::isfinite(TotalCpuPct) || TotalCpuPct < 0.0f)
	{
		str_format(pBuf, BufSize, "%.0f%%", ProcessCpuPct);
		return;
	}
	str_format(pBuf, BufSize, "%.0f%%/%.0f%%", ProcessCpuPct, TotalCpuPct);
}

template<size_t N>
inline float ExComputeHistoryPercentile(const std::array<float, N> &aHistory, int HistoryHead, int HistoryCount, float Percentile)
{
	if(HistoryCount <= 0)
		return -1.0f;

	const int Count = std::min(HistoryCount, (int)aHistory.size());
	const int Start = (HistoryHead - Count + (int)aHistory.size()) % (int)aHistory.size();
	std::array<float, N> aValues = {};
	int ValidCount = 0;
	for(int i = 0; i < Count; ++i)
	{
		const float Value = aHistory[(Start + i) % (int)aHistory.size()];
		if(std::isfinite(Value))
			aValues[ValidCount++] = Value;
	}
	if(ValidCount == 0)
		return -1.0f;
	std::sort(aValues.begin(), aValues.begin() + ValidCount);

	const float NormalizedPercentile = std::clamp(Percentile, 0.0f, 100.0f) / 100.0f;
	const int Index = std::clamp((int)std::ceil(NormalizedPercentile * (ValidCount - 1)), 0, ValidCount - 1);
	return aValues[Index];
}

inline EExConnectionGrade ExDetermineConnectionGrade(const SExNetworkMetrics &Net)
{
	if(!Net.m_Connected)
		return EExConnectionGrade::DISCONNECTED;
	if(Net.m_PredictionJitterMs >= 25.0f || Net.m_SnapshotGapMs >= 180.0f || Net.m_PingMs >= 180.0f || Net.m_PredictionLeadMs >= 180.0f || Net.m_ConnectionProblems)
		return EExConnectionGrade::SEVERE;
	if(Net.m_PredictionJitterMs >= 10.0f || Net.m_SnapshotGapMs >= 90.0f || Net.m_PingMs >= 90.0f || Net.m_PredictionLeadMs >= 90.0f)
		return EExConnectionGrade::ELEVATED;
	return EExConnectionGrade::NORMAL;
}

inline EExDiagnosticCause ExDeterminePrimaryCause(const SExNetworkMetrics &Net, const SExPerformanceMetrics &Perf, EExConnectionGrade Grade)
{
	if(Grade == EExConnectionGrade::DISCONNECTED)
		return EExDiagnosticCause::NONE;
	if(Grade == EExConnectionGrade::NORMAL &&
		(Perf.m_FrameTimeP95Ms > 16.7f || Perf.m_CpuUsagePct >= 75.0f || Perf.m_PredictionStress >= 12.0f))
		return EExDiagnosticCause::CLIENT_PERFORMANCE;
	if(Net.m_SnapshotGapMs >= 90.0f || Net.m_ConnectionProblems)
		return EExDiagnosticCause::SNAPSHOT_GAP;
	if(Net.m_PredictionJitterMs >= 10.0f)
		return EExDiagnosticCause::PREDICTION_JITTER;
	if(Net.m_PredictionLeadMs >= 90.0f)
		return EExDiagnosticCause::PREDICTION;
	return EExDiagnosticCause::NONE;
}

inline SExMonitoringHudLayout ExComputeMonitoringHudLayout(float ScreenWidth, float ScreenHeight, int Content = 2)
{
	using namespace ui_token::hud::debug_graph;
	const float Scale = std::max(0.0f, std::min({ExComputeMonitoringUiScale(ScreenWidth, ScreenHeight), ScreenWidth / WIDTH, ScreenHeight / HEIGHT}));
	const float Width = (Content == 0 ? WIDTH * 0.45f : WIDTH) * Scale;
	const float Height = (Content == 0 ? SUMMARY_HEIGHT + 2.0f * PADDING : HEIGHT) * Scale;
	const float GraphSpacing = std::round(ScreenWidth / 100.0f);
	const float GraphX = ScreenWidth - GraphSpacing;
	const float Left = std::clamp(GraphX - GraphSpacing - Width, 0.0f, std::max(0.0f, ScreenWidth - Width));
	const float Top = std::clamp(GraphSpacing * 2.0f, 0.0f, std::max(0.0f, ScreenHeight - Height));
	return {{Left, Top, Width, Height}, Scale};
}

class CExMonitoring : public CComponent
{
	mutable CUIElement m_HudText;
	SExMonitoringSnapshot m_Snapshot;
	std::array<float, EX_MONITORING_HISTORY_CAPACITY> m_aGameTimeMarginHistory = {};
	std::array<float, EX_MONITORING_HISTORY_CAPACITY> m_aFrameTimeHistory = {};
	std::array<float, EX_MONITORING_HISTORY_CAPACITY> m_aMainThreadTimeHistory = {};
	int m_HistoryHead = 0;
	int m_HistoryCount = 0;
	int64_t m_LastSampleTick = 0;
	int64_t m_LastPercentileTick = 0;
	float m_CachedFrameTimeP95Ms = -1.0f;
	float m_CachedFrameTimeP99Ms = -1.0f;
	float m_CachedMainThreadP95Ms = -1.0f;
	float m_CachedFpsOnePctLow = -1.0f;
	int m_CachedLongFrameCount = 0;
	int64_t m_LastSnapshotRateSampleTime = 0;
	uint64_t m_LastSnapshotCount = 0;
	uint64_t m_LastSnapshotPartCount = 0;
	uint64_t m_LastSnapshotPayloadBytes = 0;
	float m_SnapshotRatePerSec = -1.0f;
	float m_SnapshotPartRatePerSec = -1.0f;
	float m_SnapshotPayloadBytesPerSec = -1.0f;
	int m_SnapshotRateConnection = -1;
	float m_LastPredictionLeadMs = 0.0f;
	float m_PredictionJitterMs = -1.0f;
	bool m_HasPredictionLeadSample = false;

	void ResetHistory();
	void UpdateNetworkMetrics(SExNetworkMetrics &Net);
	void UpdatePerformanceMetrics(SExPerformanceMetrics &Perf);
	void UpdateDiagnosticVerdict(SExDiagnosticVerdict &Verdict, const SExNetworkMetrics &Net, const SExPerformanceMetrics &Perf);
	void PushFrameTimeSample(float FrameTimeMs, float MainThreadTimeMs);

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnShutdown() override;
	void OnStateChange(int NewState, int OldState) override;
	void OnRender() override;

	void UpdateSnapshot();
	void RenderHud(const SExMonitoringHudLayout &Layout) const;

	const SExMonitoringSnapshot &Snapshot() const { return m_Snapshot; }
};

#endif
