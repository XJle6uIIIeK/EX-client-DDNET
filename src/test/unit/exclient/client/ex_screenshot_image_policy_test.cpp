// 缩略图调度与请求入队策略：通过生产接口检查边界和失败恢复，不依赖图形设备。
#include <base/borrowed_allocator.h>

#include <game/client/components/exclient/screenshot_image_job.h>

#include <gtest/gtest.h>

#include <new>
#include <string>
#include <vector>

namespace
{
	class CRequestMemory : public IAllocationResource
	{
		void *Allocate(size_t Bytes, size_t Alignment) override
		{
			if(m_Reject)
				throw std::bad_alloc();
			return IAllocationResource::AllocateDefault(Bytes, Alignment);
		}
		void Deallocate(void *pData, size_t Bytes, size_t Alignment) noexcept override
		{
			IAllocationResource::DeallocateDefault(pData, Bytes, Alignment);
		}

	public:
		bool m_Reject = false;
	};
}

TEST(ExScreenshotImagePolicy, StartsJobsOnlyForVisibleRequests)
{
	EXPECT_EQ(ExScreenshotImageJobsToStart(0, 0, 4), 0);
	EXPECT_EQ(ExScreenshotImageJobsToStart(0, 6, 4), 4);
	EXPECT_EQ(ExScreenshotImageJobsToStart(3, 6, 4), 1);
	EXPECT_EQ(ExScreenshotImageJobsToStart(4, 6, 4), 0);
	EXPECT_EQ(ExScreenshotImageJobsToStart(2, 0, 4), 0);
}

TEST(ExScreenshotImagePolicy, IgnoresInvalidConcurrencyInput)
{
	EXPECT_EQ(ExScreenshotImageJobsToStart(-1, 3, 4), 0);
	EXPECT_EQ(ExScreenshotImageJobsToStart(0, 3, 0), 0);
	EXPECT_EQ(ExScreenshotImageJobsToStart(0, -3, 4), 0);
}

TEST(ExScreenshotImagePolicy, EvictsOnlyEntriesAboveResidentCap)
{
	EXPECT_EQ(ExScreenshotImageEvictionCount(0, EX_SCREENSHOT_THUMBNAIL_MAX_RESIDENT), 0);
	EXPECT_EQ(ExScreenshotImageEvictionCount(10, EX_SCREENSHOT_THUMBNAIL_MAX_RESIDENT), 0);
	EXPECT_EQ(ExScreenshotImageEvictionCount(EX_SCREENSHOT_THUMBNAIL_MAX_RESIDENT, EX_SCREENSHOT_THUMBNAIL_MAX_RESIDENT), 0);
	EXPECT_EQ(ExScreenshotImageEvictionCount(EX_SCREENSHOT_THUMBNAIL_MAX_RESIDENT + 1, EX_SCREENSHOT_THUMBNAIL_MAX_RESIDENT), 1);
	EXPECT_EQ(ExScreenshotImageEvictionCount(EX_SCREENSHOT_THUMBNAIL_MAX_RESIDENT + 7, EX_SCREENSHOT_THUMBNAIL_MAX_RESIDENT), 7);
	EXPECT_EQ(ExScreenshotImageEvictionCount(3, 0), 3);
	EXPECT_EQ(ExScreenshotImageEvictionCount(-1, 64), 0);
}

TEST(ExScreenshotImagePolicy, QueuesRequestAndPublishesFlag)
{
	std::vector<std::string> Requests;
	bool Requested = false;
	ASSERT_TRUE(ExTryQueueScreenshotThumbnailRequest(Requests, Requested, std::string("image.png")));
	ASSERT_EQ(Requests.size(), 1u);
	EXPECT_EQ(Requests.front(), "image.png");
	EXPECT_TRUE(Requested);
}

TEST(ExScreenshotImagePolicy, AlreadyQueuedRequestDoesNotAllocateOrDuplicate)
{
	CRequestMemory Memory;
	std::vector<std::string, CBorrowedAllocator<std::string>> Requests(&Memory);
	bool Requested = false;
	ASSERT_TRUE(ExTryQueueScreenshotThumbnailRequest(Requests, Requested, std::string("image.png")));
	Memory.m_Reject = true;
	EXPECT_TRUE(ExTryQueueScreenshotThumbnailRequest(Requests, Requested, std::string("image.png")));
	ASSERT_EQ(Requests.size(), 1u);
	EXPECT_EQ(Requests.front(), "image.png");
}

TEST(ExScreenshotImagePolicy, FailedRequestKeepsFlagClearAndCanRetry)
{
	CRequestMemory Memory;
	std::vector<std::string, CBorrowedAllocator<std::string>> Requests(&Memory);
	bool Requested = false;
	Memory.m_Reject = true;
	EXPECT_FALSE(ExTryQueueScreenshotThumbnailRequest(Requests, Requested, std::string("image.png")));
	EXPECT_FALSE(Requested);
	EXPECT_TRUE(Requests.empty());

	Memory.m_Reject = false;
	ASSERT_TRUE(ExTryQueueScreenshotThumbnailRequest(Requests, Requested, std::string("image.png")));
	EXPECT_TRUE(Requested);
	ASSERT_EQ(Requests.size(), 1u);
	EXPECT_EQ(Requests.front(), "image.png");
}

TEST(ExScreenshotImagePolicy, FailedGrowthPreservesOtherQueuedRequests)
{
	CRequestMemory Memory;
	std::vector<std::string, CBorrowedAllocator<std::string>> Requests(&Memory);
	Requests.emplace_back("other.png");
	while(Requests.size() < Requests.capacity())
		Requests.emplace_back("other.png");
	const auto Before = std::vector<std::string>(Requests.begin(), Requests.end());
	Memory.m_Reject = true;
	bool Requested = false;
	EXPECT_FALSE(ExTryQueueScreenshotThumbnailRequest(Requests, Requested, std::string("new.png")));
	EXPECT_FALSE(Requested);
	EXPECT_EQ(std::vector<std::string>(Requests.begin(), Requests.end()), Before);
}
