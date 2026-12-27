#include <game/client/components/exclient/music_app_watcher.h>
#include <game/client/components/exclient/ex_music_hook_registry.h>

#include <gtest/gtest.h>
#include <test/support/job_wait.h>

#include <atomic>
#include <cstddef>
#include <memory>
#include <optional>

TEST(ExMusicAppWatcher, SingleProcessSnapshotCombinesAllRegisteredApplications)
{
	const SExMusicHookEntry aHooks[] = {
		{L"cloudmusic.exe"},
		{L"SodaMusic.exe"},
		{L"Spotify.exe"},
		{nullptr},
	};
	uint64_t Mask = 0;
	for(const wchar_t *pName : {L"explorer.exe", L"CLOUDMUSIC.EXE", L"spotify.exe", L"Spotify.exe"})
		Mask |= ExMusicHookMaskForProcess(pName, aHooks, std::size(aHooks));
	EXPECT_EQ(Mask, uint64_t(5));
	EXPECT_EQ(ExMusicHookMaskForProcess(L"sodamusic.exe", aHooks, std::size(aHooks)), uint64_t(2));
	EXPECT_EQ(ExMusicHookMaskForProcess(L"cloudmusic.exe.bak", aHooks, std::size(aHooks)), uint64_t(0));
	EXPECT_EQ(ExMusicHookMaskForProcess(L"", aHooks, std::size(aHooks)), uint64_t(0));
}

TEST(ExMusicAppWatcher, PendingProcessScanDoesNotWaitOrExposePartialResult)
{
	CSemaphore Started;
	CSemaphore FinishScan;
	CJobPool Pool;
	Pool.Init(1);
	auto pScan = std::make_shared<CExMusicAppScanJob>([&] {
		Started.Signal();
		FinishScan.Wait();
		return uint64_t(5);
	});
	uint64_t Mask = 99;
	EXPECT_FALSE(pScan->TryGetResult(Mask));
	EXPECT_EQ(Mask, uint64_t(99));
	Pool.Add(pScan);
	Started.Wait();
	// worker 仍在枚举时，主线程轮询必须直接返回，且不能发布未完成的数据。
	EXPECT_FALSE(pScan->TryGetResult(Mask));
	EXPECT_EQ(Mask, uint64_t(99));
	FinishScan.Signal();
	Pool.Shutdown();
	ASSERT_TRUE(pScan->TryGetResult(Mask));
	EXPECT_EQ(Mask, uint64_t(5));
}

TEST(ExMusicAppWatcher, FailedProcessScanLeavesMaskUntouchedAndEmptySnapshotIsValid)
{
	CJobPool Pool;
	ASSERT_TRUE(Pool.TryInit(1));
	auto pFailedScan = std::make_shared<CExMusicAppScanJob>([] { return std::nullopt; });
	auto pEmptyScan = std::make_shared<CExMusicAppScanJob>([] { return uint64_t(0); });
	ASSERT_TRUE(Pool.TryAdd(pFailedScan));
	ASSERT_TRUE(Pool.TryAdd(pEmptyScan));
	ASSERT_TRUE(WaitForJobDone(*pFailedScan));
	ASSERT_TRUE(WaitForJobDone(*pEmptyScan));
	Pool.Shutdown();

	uint64_t Mask = 5;
	EXPECT_TRUE(pFailedScan->Done());
	EXPECT_FALSE(pFailedScan->TryGetResult(Mask));
	EXPECT_EQ(Mask, uint64_t(5));
	ASSERT_TRUE(pEmptyScan->TryGetResult(Mask));
	EXPECT_EQ(Mask, uint64_t(0));
}

TEST(ExMusicAppWatcher, ProcessScanOutlivesWatcherReferenceWithoutCallback)
{
	CSemaphore Started;
	CSemaphore FinishScan;
	std::atomic<bool> Completed = false;
	CJobPool Pool;
	Pool.Init(1);
	auto pScan = std::make_shared<CExMusicAppScanJob>([&] {
		Started.Signal();
		FinishScan.Wait();
		Completed = true;
		return uint64_t(0);
	});
	Pool.Add(pScan);
	Started.Wait();
	// 模拟组件退出时释放引用；后台任务只写自己的结果，无需访问组件。
	pScan.reset();
	FinishScan.Signal();
	Pool.Shutdown();
	EXPECT_TRUE(Completed.load());
}

TEST(ExMusicAppWatcher, RecognizesPlayersBySessionIdentifierWithoutMatchingHelpers)
{
	EXPECT_EQ(ExPlayingMusicSource(R"(C:\Music\CloudMusic.exe)"), EExMusicSource::NETEASE);
	EXPECT_EQ(ExPlayingMusicSource("SodaMusic.exe"), EExMusicSource::SODA);
	EXPECT_EQ(ExPlayingMusicSource("SpotifyAB.SpotifyMusic_zpdnekdrzrea0!Spotify"), EExMusicSource::SPOTIFY);
	EXPECT_EQ(ExPlayingMusicSource("kugou.exe"), EExMusicSource::KUGOU);
	EXPECT_EQ(ExPlayingMusicSource("com.tencent.QQMusic"), EExMusicSource::QQMUSIC);
	EXPECT_EQ(ExPlayingMusicSource("cn.toside.music.desktop"), EExMusicSource::LX_MUSIC);
	EXPECT_EQ(ExPlayingMusicSource("lx-music-desktop.exe"), EExMusicSource::LX_MUSIC);
	EXPECT_EQ(ExPlayingMusicSource("SpotifyHelper.exe"), EExMusicSource::NONE);
	EXPECT_EQ(ExPlayingMusicSource(R"(C:\Music\Spotify\Spotify.Helper.exe)"), EExMusicSource::NONE);
	EXPECT_EQ(ExPlayingMusicSource("C:/Music/CloudMusic/QQMusic.exe"), EExMusicSource::QQMUSIC);
	EXPECT_EQ(ExPlayingMusicSource("C:/Music/Spotify/helper.exe"), EExMusicSource::NONE);
	EXPECT_EQ(ExPlayingMusicSource("chrome.exe"), EExMusicSource::NONE);
	EXPECT_EQ(ExPlayingMusicSource(nullptr), EExMusicSource::NONE);
}

TEST(ExMusicAppWatcher, ChangingPlayersTakesPriorityOverLateScanResults)
{
	CExMusicSourceSelection Selection;
	EXPECT_TRUE(Selection.UpdateSession("Spotify.exe", true));
	EXPECT_EQ(Selection.Active(true), EExMusicSource::SPOTIFY);
	EXPECT_TRUE(Selection.UpdateSession("QQMusic.exe", true));
	Selection.UpdateRunningApps(1);
	EXPECT_EQ(Selection.Active(true), EExMusicSource::QQMUSIC);
	EXPECT_FALSE(Selection.UpdateSession(nullptr, false));
	EXPECT_EQ(Selection.Active(true), EExMusicSource::NONE);
}

TEST(ExMusicAppWatcher, PausedAndUnsupportedSessionsCannotActivateBackgroundPlayers)
{
	CExMusicSourceSelection Selection;
	Selection.UpdateSession("cloudmusic.exe", true);
	EXPECT_EQ(Selection.Active(true), EExMusicSource::NETEASE);
	EXPECT_EQ(Selection.Active(false), EExMusicSource::NONE);
	EXPECT_TRUE(Selection.UpdateSession("cloudmusic.exe", false));
	Selection.UpdateRunningApps(1);
	EXPECT_EQ(Selection.Active(true), EExMusicSource::NONE);
	EXPECT_TRUE(Selection.UpdateSession("chrome.exe", true));
	Selection.UpdateRunningApps(1);
	EXPECT_EQ(Selection.Active(true), EExMusicSource::NONE);
	Selection.UpdateSession("SodaMusic.exe", true);
	EXPECT_EQ(Selection.Active(true), EExMusicSource::SODA);
	Selection.Reset();
	EXPECT_EQ(Selection.Active(true), EExMusicSource::NONE);
}

TEST(ExMusicAppWatcher, SingleAppFallbackClearsWhenProcessesDisappearOrBecomeAmbiguous)
{
	size_t Count;
	const auto *pHooks = ExMusicHookRegistry(&Count);
	const uint64_t Spotify = ExMusicHookMaskForProcess(L"Spotify.exe", pHooks, Count);
	const uint64_t QQMusic = ExMusicHookMaskForProcess(L"QQMusic.exe", pHooks, Count);
	CExMusicSourceSelection Selection;
	EXPECT_FALSE(Selection.UpdateSession(nullptr, false));
	Selection.UpdateRunningApps(Spotify);
	EXPECT_EQ(Selection.Active(true), EExMusicSource::SPOTIFY);
	EXPECT_FALSE(Selection.UpdateSession(nullptr, false));
	EXPECT_EQ(Selection.Active(true), EExMusicSource::SPOTIFY);
	Selection.UpdateRunningApps(Spotify | QQMusic);
	EXPECT_EQ(Selection.Active(true), EExMusicSource::NONE);
	Selection.UpdateRunningApps(QQMusic);
	EXPECT_EQ(Selection.Active(true), EExMusicSource::QQMUSIC);
	Selection.UpdateRunningApps(0);
	EXPECT_EQ(Selection.Active(true), EExMusicSource::NONE);
}
