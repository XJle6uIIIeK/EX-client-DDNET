#include <engine/storage.h>

#include <game/client/components/exclient/chat_emoji.h>

#include <gtest/gtest.h>
#include <test/test.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <thread>

namespace
{
	void Pixel(CImageInfo &Image)
	{
		Image.m_pData = static_cast<uint8_t *>(malloc(4));
		if(!Image.m_pData)
			throw std::bad_alloc();
		Image.m_Width = Image.m_Height = 1;
		Image.m_Format = CImageInfo::FORMAT_RGBA;
	}
	bool WaitFor(const std::function<bool()> &Condition)
	{
		const auto Deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
		while(!Condition())
		{
			if(std::chrono::steady_clock::now() >= Deadline)
				return false;
			std::this_thread::yield();
		}
		return true;
	}
	struct SDecodeGate
	{
		std::atomic<bool> m_Started{false}, m_Release{false}, m_Completed{false}, m_TimedOut{false};
	};
	bool AwaitDecodeRelease(const std::shared_ptr<SDecodeGate> &pGate)
	{
		pGate->m_Started = true;
		const bool Released = WaitFor([&] { return pGate->m_Release.load(); });
		pGate->m_TimedOut = !Released;
		return Released;
	}
	class ExChatEmojiLoadIntegration : public ::testing::Test
	{
	protected:
		CTestInfo m_Info;
		std::unique_ptr<IStorage> m_pStorage;
		CJobPool m_Pool;
		bool m_PoolRunning = false;
		CExChatEmojiLoadState m_State;
		void SetUp() override
		{
			m_PoolRunning = m_Pool.TryInit(1);
			ASSERT_TRUE(m_PoolRunning);
		}
		void TearDown() override
		{
			if(m_PoolRunning)
				m_Pool.Shutdown();
		}
		bool Start()
		{
			return m_State.TryStart([](EExChatEmoji) { return std::make_shared<CExChatEmojiLoadJob>(Pixel); },
				[&](const auto &pJob) { return m_Pool.TryAdd(pJob); });
		}
		bool WaitDone()
		{
			auto pJob = m_State.Job();
			return pJob && WaitFor([&] { return pJob->State() == IJob::STATE_DONE; });
		}
		void Consume()
		{
			m_State.Poll([] { return true; }, [](CImageInfo &Image, EExChatEmoji) {
				Image.Free();
				return true; });
		}
	};
}

TEST_F(ExChatEmojiLoadIntegration, BackgroundImageIsVisibleOnlyAfterDecodeCompletes)
{
	auto pGate = std::make_shared<SDecodeGate>();
	auto pJob = std::make_shared<CExChatEmojiLoadJob>([pGate](CImageInfo &Image) {
		Image.m_Width = 1260;
		if(AwaitDecodeRelease(pGate))
			Image.m_Height = 1244;
	});
	EXPECT_EQ(pJob->Image(), nullptr);
	ASSERT_TRUE(m_Pool.TryAdd(pJob));
	const bool Started = WaitFor([&] { return pGate->m_Started.load(); });
	EXPECT_TRUE(Started);
	EXPECT_EQ(pJob->Image(), nullptr);
	pGate->m_Release = true;
	ASSERT_TRUE(WaitFor([&] { return pJob->State() == IJob::STATE_DONE; }));
	EXPECT_FALSE(pGate->m_TimedOut);
	ASSERT_NE(pJob->Image(), nullptr);
	EXPECT_EQ(pJob->Image()->m_Width, 1260u);
	EXPECT_EQ(pJob->Image()->m_Height, 1244u);
}

TEST_F(ExChatEmojiLoadIntegration, ReleasingComponentReferenceDoesNotInvalidateTheLoad)
{
	auto pGate = std::make_shared<SDecodeGate>();
	auto pJob = std::make_shared<CExChatEmojiLoadJob>([pGate](CImageInfo &) {
		if(AwaitDecodeRelease(pGate))
			pGate->m_Completed = true;
	});
	ASSERT_TRUE(m_Pool.TryAdd(pJob));
	const bool Started = WaitFor([&] { return pGate->m_Started.load(); });
	EXPECT_TRUE(Started);
	std::weak_ptr<CExChatEmojiLoadJob> WeakJob = pJob;
	pJob.reset();
	EXPECT_FALSE(WeakJob.expired());
	pGate->m_Release = true;
	EXPECT_TRUE(WaitFor([&] { return pGate->m_Completed.load(); }));
	EXPECT_FALSE(pGate->m_TimedOut);
}

TEST_F(ExChatEmojiLoadIntegration, RealJobsKeepFifoOrderAndDeduplicateRequests)
{
	m_State.Request(EExChatEmoji::LOVE);
	m_State.Request(EExChatEmoji::NO);
	EXPECT_FALSE(m_State.Request(EExChatEmoji::LOVE));
	ASSERT_TRUE(Start());
	EXPECT_EQ(m_State.Loading(), EExChatEmoji::LOVE);
	ASSERT_TRUE(WaitDone());
	Consume();
	ASSERT_TRUE(Start());
	EXPECT_EQ(m_State.Loading(), EExChatEmoji::NO);
	ASSERT_TRUE(WaitDone());
	Consume();
	EXPECT_FALSE(m_State.Job());
	EXPECT_EQ(m_State.PendingCount(), 0u);
}

TEST_F(ExChatEmojiLoadIntegration, ClosedPoolRejectionDoesNotPublishTheStillQueuedJob)
{
	CJobPool Closed;
	m_State.Request(EExChatEmoji::LOVE);
	auto pJob = std::make_shared<CExChatEmojiLoadJob>(Pixel);
	EXPECT_FALSE(m_State.TryStart([&](EExChatEmoji) { return pJob; }, [&](const auto &pCandidate) { return Closed.TryAdd(pCandidate); }));
	EXPECT_EQ(pJob->State(), IJob::STATE_QUEUED);
	EXPECT_FALSE(m_State.Job());
	EXPECT_EQ(m_State.PendingCount(), 1u);
	ASSERT_TRUE(Start());
	ASSERT_TRUE(WaitDone());
	Consume();
}

TEST_F(ExChatEmojiLoadIntegration, ResourceFailureDiscardsPartialPixelsAndRetriesBehindOtherRequests)
{
	m_State.Request(EExChatEmoji::LOVE);
	m_State.Request(EExChatEmoji::NO);
	ASSERT_TRUE(m_State.TryStart([](EExChatEmoji) { return std::make_shared<CExChatEmojiLoadJob>([](CImageInfo &Image) {
								Pixel(Image);
								throw std::bad_alloc();
							}); }, [&](const auto &pJob) { return m_Pool.TryAdd(pJob); }));
	ASSERT_TRUE(WaitDone());
	EXPECT_TRUE(m_State.Job()->RetryableFailure());
	EXPECT_EQ(m_State.Job()->Image()->m_pData, nullptr);
	Consume();
	EXPECT_EQ(m_State.PendingCount(), 2u);
	ASSERT_TRUE(Start());
	EXPECT_EQ(m_State.Loading(), EExChatEmoji::NO);
	ASSERT_TRUE(WaitDone());
	Consume();
	ASSERT_TRUE(Start());
	EXPECT_EQ(m_State.Loading(), EExChatEmoji::LOVE);
	ASSERT_TRUE(WaitDone());
	Consume();
}

TEST_F(ExChatEmojiLoadIntegration, UnknownDecodeExceptionFallsBackWithoutPublishingPartialPixels)
{
	m_State.Request(EExChatEmoji::LOVE);
	ASSERT_TRUE(m_State.TryStart([](EExChatEmoji) { return std::make_shared<CExChatEmojiLoadJob>([](CImageInfo &Image) {
								Pixel(Image);
								throw 7;
							}); }, [&](const auto &pJob) { return m_Pool.TryAdd(pJob); }));
	ASSERT_TRUE(WaitDone());
	EXPECT_FALSE(m_State.Job()->RetryableFailure());
	EXPECT_EQ(m_State.Job()->Image()->m_pData, nullptr);
	Consume();
	EXPECT_EQ(m_State.PendingCount(), 0u);
	EXPECT_FALSE(m_State.Request(EExChatEmoji::LOVE));
}

TEST_F(ExChatEmojiLoadIntegration, UploadBudgetRetainsTheCompletedImage)
{
	m_State.Request(EExChatEmoji::LOVE);
	ASSERT_TRUE(Start());
	ASSERT_TRUE(WaitDone());
	auto pJob = m_State.Job();
	const auto *pPixels = pJob->Image()->m_pData;
	bool Uploaded = false;
	m_State.Poll([] { return false; }, [&](CImageInfo &, EExChatEmoji) { Uploaded = true; return true; });
	EXPECT_FALSE(Uploaded);
	EXPECT_EQ(m_State.Job(), pJob);
	EXPECT_EQ(pJob->Image()->m_pData, pPixels);
	Consume();
	EXPECT_FALSE(m_State.Job());
}

TEST_F(ExChatEmojiLoadIntegration, UploadAllocationFailureBeforeConsumptionRetriesTheSameImage)
{
	m_State.Request(EExChatEmoji::LOVE);
	ASSERT_TRUE(Start());
	ASSERT_TRUE(WaitDone());
	auto pJob = m_State.Job();
	const auto *pPixels = pJob->Image()->m_pData;
	m_State.Poll([] { return true; }, [](CImageInfo &, EExChatEmoji) -> bool { throw std::bad_alloc(); });
	EXPECT_EQ(m_State.Job(), pJob);
	EXPECT_EQ(pJob->Image()->m_pData, pPixels);
	Consume();
}

TEST_F(ExChatEmojiLoadIntegration, ConsumedUploadFailureSchedulesReloadWithoutDuplicateRequests)
{
	m_State.Request(EExChatEmoji::LOVE);
	ASSERT_TRUE(Start());
	ASSERT_TRUE(WaitDone());
	m_State.Poll([] { return true; }, [](CImageInfo &Image, EExChatEmoji) -> bool {
		Image.Free();
		throw std::length_error("upload"); });
	EXPECT_FALSE(m_State.Job());
	EXPECT_EQ(m_State.PendingCount(), 1u);
	EXPECT_FALSE(m_State.Request(EExChatEmoji::LOVE));
	ASSERT_TRUE(Start());
	ASSERT_TRUE(WaitDone());
	Consume();
}

TEST_F(ExChatEmojiLoadIntegration, RefusedUploadWithIntactPixelsRetainsTheCompletedImage)
{
	m_State.Request(EExChatEmoji::LOVE);
	ASSERT_TRUE(Start());
	ASSERT_TRUE(WaitDone());
	auto pJob = m_State.Job();
	m_State.Poll([] { return true; }, [](CImageInfo &, EExChatEmoji) { return false; });
	EXPECT_EQ(m_State.Job(), pJob);
	EXPECT_NE(pJob->Image()->m_pData, nullptr);
	Consume();
}

TEST_F(ExChatEmojiLoadIntegration, ClearDoesNotPublishTheResultOfAnAlreadyRunningJob)
{
	struct SControl
	{
		std::atomic<bool> m_Started{false}, m_Release{false};
	};
	auto pControl = std::make_shared<SControl>();
	m_State.Request(EExChatEmoji::LOVE);
	ASSERT_TRUE(m_State.TryStart([&](EExChatEmoji) { return std::make_shared<CExChatEmojiLoadJob>([pControl](CImageInfo &Image) {
								 pControl->m_Started = true;
								 const auto Deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
								 while(!pControl->m_Release && std::chrono::steady_clock::now() < Deadline)
									 std::this_thread::yield();
								 Pixel(Image);
							 }); }, [&](const auto &pJob) { return m_Pool.TryAdd(pJob); }));
	auto pJob = m_State.Job();
	const bool WasStarted = WaitFor([&] { return pControl->m_Started.load(); });
	m_State.Clear();
	pControl->m_Release = true;
	EXPECT_TRUE(WasStarted);
	ASSERT_TRUE(WaitFor([&] { return pJob->State() == IJob::STATE_DONE; }));
	bool Uploaded = false;
	m_State.Poll([] { return true; }, [&](CImageInfo &, EExChatEmoji) { Uploaded = true; return true; });
	EXPECT_FALSE(Uploaded);
	EXPECT_TRUE(m_State.Request(EExChatEmoji::LOVE));
}

TEST_F(ExChatEmojiLoadIntegration, NativeFactoryLoadsTheBundledImageThroughStorageAndWebP)
{
#if defined(CONF_WEBP)
	m_pStorage = m_Info.CreateTestStorage();
	ASSERT_NE(m_pStorage, nullptr);
	m_State.Request(EExChatEmoji::LOVE);
	ASSERT_TRUE(m_State.TryStart([&](EExChatEmoji Emoji) { return ExCreateChatEmojiLoadJob(m_pStorage.get(), Emoji); },
		[&](const auto &pJob) { return m_Pool.TryAdd(pJob); }));
	ASSERT_TRUE(WaitDone());
	ASSERT_NE(m_State.Job()->Image()->m_pData, nullptr);
	EXPECT_EQ(m_State.Job()->Image()->m_Width, 1260u);
	EXPECT_EQ(m_State.Job()->Image()->m_Height, 1244u);
	Consume();
#else
	GTEST_SKIP() << "WebP support is not enabled";
#endif
}

TEST_F(ExChatEmojiLoadIntegration, InvalidFileKeepsTheExistingOneAttemptTextFallback)
{
	m_pStorage = m_Info.CreateTestStorage();
	ASSERT_NE(m_pStorage, nullptr);
	const char *pPath = "invalid-emoji.webp";
	IOHANDLE File = m_pStorage->OpenFile(pPath, IOFLAG_WRITE, IStorage::TYPE_SAVE);
	ASSERT_NE(File, nullptr);
	const auto Written = io_write(File, "invalid", 7);
	const int Closed = io_close(File);
	ASSERT_EQ(Written, 7u);
	ASSERT_EQ(Closed, 0);
	m_State.Request(EExChatEmoji::LOVE);
	ASSERT_TRUE(m_State.TryStart([&](EExChatEmoji) { return std::make_shared<CExChatEmojiLoadJob>([pStorage = m_pStorage.get(), pPath](CImageInfo &Image) { ExLoadChatEmojiImage(pStorage, pPath, Image); }); }, [&](const auto &pJob) { return m_Pool.TryAdd(pJob); }));
	ASSERT_TRUE(WaitDone());
	EXPECT_EQ(m_State.Job()->Image()->m_pData, nullptr);
	Consume();
	EXPECT_EQ(m_State.PendingCount(), 0u);
	EXPECT_FALSE(m_State.Request(EExChatEmoji::LOVE));
}
