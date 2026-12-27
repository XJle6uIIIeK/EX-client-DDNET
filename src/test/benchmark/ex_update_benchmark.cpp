// 更新源规划在冷路径执行；计时包含候选构造、排序和分组去重，不包含网络。
#include <game/client/components/exclient/update_manifest.h>
#include <game/client/components/exclient/update_package.h>
#include <game/client/components/exclient/update_sources.h>

#include <benchmark/benchmark.h>

static void BM_ExUpdateSourcePlanning(benchmark::State &State)
{
	ex_update::CSourceRegistry Sources;
	Sources.SetRecent("https://gh-proxy.org/");
	const std::string Url = "https://github.com/wxj881027/QmClient/releases/download/v3.4/QmClient-windows.7z";
	if(Sources.Candidates(Url, ex_update::RELEASE, 0).size() != 3)
	{
		State.SkipWithError("approved release candidates are incomplete");
		return;
	}
	for(auto _ : State)
	{
		auto Candidates = Sources.Candidates(Url, ex_update::RELEASE, 0);
		benchmark::DoNotOptimize(Candidates.data());
		benchmark::DoNotOptimize(Candidates.size());
	}
	State.SetItemsProcessed(State.iterations());
}
BENCHMARK(BM_ExUpdateSourcePlanning);

// 每帧下载进度监控：每轮更新时间与字节数，避免只测固定的过期结果。
static void BM_ExUpdateProgressDeadline(benchmark::State &State)
{
	ex_update::CProgressDeadline Deadline;
	Deadline.Begin(0);
	double Now = 0;
	for(auto _ : State)
	{
		Now += 0.01;
		const bool Expired = Deadline.Expired(Now, Now * 1024);
		benchmark::DoNotOptimize(Expired);
	}
	State.SetItemsProcessed(State.iterations());
}
BENCHMARK(BM_ExUpdateProgressDeadline);

// 元数据只有一组支持 API；失败降级后仍保留官方，测量退化路径规划成本。
static void BM_ExUpdateDegradedMetadataPlanning(benchmark::State &State)
{
	ex_update::CSourceRegistry Sources;
	Sources.Failed(ex_update::BuiltinSources().front(), 0);
	const std::string Url = "https://api.github.com/repos/wxj881027/QmClient/releases/latest";
	if(Sources.Candidates(Url, ex_update::API, 1).size() != 1)
	{
		State.SkipWithError("official fallback is missing");
		return;
	}
	for(auto _ : State)
	{
		auto Candidates = Sources.Candidates(Url, ex_update::API, 1);
		benchmark::DoNotOptimize(Candidates.data());
		benchmark::DoNotOptimize(Candidates.size());
	}
	State.SetItemsProcessed(State.iterations());
}
BENCHMARK(BM_ExUpdateDegradedMetadataPlanning);

// 无下载任务时的截止时间检查，不分配内存；生产每帧检查路径。
static void BM_ExUpdateFirstByteDeadline(benchmark::State &State)
{
	ex_update::CProgressDeadline Deadline;
	Deadline.Begin(0);
	double Now = 0;
	for(auto _ : State)
	{
		Now += 0.01;
		const bool Expired = Deadline.Expired(Now, 0);
		benchmark::DoNotOptimize(Expired);
	}
	State.SetItemsProcessed(State.iterations());
}
BENCHMARK(BM_ExUpdateFirstByteDeadline);

// 每帧持续低速监控：推进真实窗口和传输字节，计时不包含网络或候选构造。
static void BM_ExUpdateDownloadSpeedMonitor(benchmark::State &State)
{
	ex_update::CDownloadSpeedMonitor Monitor;
	Monitor.Begin(0);
	if(!Monitor.ShouldSwitch(20, 20 * 40 * 1024, 0, 1024 * 1024))
	{
		State.SkipWithError("slow package did not switch to its alternative");
		return;
	}
	Monitor.Begin(0);
	double Now = 0;
	for(auto _ : State)
	{
		Now += 0.01;
		benchmark::DoNotOptimize(Monitor.ShouldSwitch(Now, Now * 512 * 1024, 0, 1024 * 1024));
	}
	State.SetItemsProcessed(State.iterations());
}
BENCHMARK(BM_ExUpdateDownloadSpeedMonitor);

// 冷路径规划：每次生成完整的大包分段，计时包括向量构造，不包含 HTTP 或磁盘。
static void BM_ExUpdatePackageRanges(benchmark::State &State)
{
	const int64_t Size = State.range(0);
	const auto Check = ex_update::PlanPackageRanges(Size);
	if(Check.empty() || Check.front().m_First != 0 || Check.back().m_Last != Size - 1)
	{
		State.SkipWithError("package range precheck failed");
		return;
	}
	for(auto _ : State)
	{
		auto Ranges = ex_update::PlanPackageRanges(Size);
		benchmark::DoNotOptimize(Ranges.data());
		benchmark::DoNotOptimize(Ranges.size());
	}
	State.SetItemsProcessed(State.iterations());
}
BENCHMARK(BM_ExUpdatePackageRanges)->Arg(1024)->Arg(100 * 1024 * 1024)->Arg(5LL * 1024 * 1024 * 1024);

// 每轮解析一份有效发布信息，计时包含 JSON、版本/附件检查和说明存储，不包含网络。
static void BM_ExReleaseInfo(benchmark::State &State)
{
	const std::string Json = R"({"tag_name":"v3.4","draft":false,"prerelease":false,"body":"## Changes\nReliable update downloads","assets":[{"name":"ExClient-windows.zip","browser_download_url":"https://github.com/wxj881027/QmClient/releases/download/v3.4/QmClient-windows.zip"}]})";
	const char *pCurrent = State.range(0) == 0 ? "3.4" : "3.3";
	SExClientUpdateRelease Release;
	char aError[256];
	if(!ParseExClientReleaseInfo(Json.c_str(), Json.size(), pCurrent, Release, aError, sizeof(aError), false, true) || Release.m_PackageAvailable || Release.m_Notes.empty())
	{
		State.SkipWithError("release information precheck failed");
		return;
	}
	for(auto _ : State)
	{
		benchmark::DoNotOptimize(pCurrent);
		const bool Valid = ParseExClientReleaseInfo(Json.c_str(), Json.size(), pCurrent, Release, aError, sizeof(aError), false, true);
		benchmark::DoNotOptimize(Valid);
		benchmark::DoNotOptimize(Release);
	}
	State.SetItemsProcessed(State.iterations());
}
BENCHMARK(BM_ExReleaseInfo)->Arg(0)->Arg(1);
