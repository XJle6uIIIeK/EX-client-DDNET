#include <game/client/components/exclient/screenshot_manager.h>

#include <gtest/gtest.h>

#include <new>
#include <stdexcept>
#include <string>

TEST(ExScreenshotExportCleanup, ReportsSuccessfulRemovalOfTheRequestedPath)
{
	const std::string Path = "owned-candidate.tmp";
	int Calls = 0;
	EXPECT_TRUE(CExScreenshotExportControl::TryRemoveCandidate(Path, [&](const char *pPath) {
		++Calls;
		EXPECT_STREQ(pPath, Path.c_str());
		return 0;
	}));
	EXPECT_EQ(Calls, 1);
}

TEST(ExScreenshotExportCleanup, FailedRemovalIsReportedWithoutRetrying)
{
	int Calls = 0;
	EXPECT_FALSE(CExScreenshotExportControl::TryRemoveCandidate("owned-candidate.tmp", [&](const char *) {
		++Calls;
		return 1;
	}));
	EXPECT_EQ(Calls, 1);
}

TEST(ExScreenshotExportCleanup, AllocationFailureDoesNotEscapeTheCleanupBoundary)
{
	const std::string Path = "owned-candidate.tmp";
	int Calls = 0;
	bool Removed = true;
	EXPECT_NO_THROW(Removed = CExScreenshotExportControl::TryRemoveCandidate(Path, [&](const char *) -> int {
		++Calls;
		throw std::bad_alloc();
	}));
	EXPECT_FALSE(Removed);
	EXPECT_EQ(Calls, 1);
	EXPECT_EQ(Path, "owned-candidate.tmp");
}

TEST(ExScreenshotExportCleanup, DiagnosticExceptionDoesNotEscapeOrCauseAnotherRemoval)
{
	int Calls = 0;
	EXPECT_FALSE(CExScreenshotExportControl::TryRemoveCandidate("owned-candidate.tmp", [&](const char *) -> int {
		++Calls;
		throw std::runtime_error("diagnostic allocation failed");
	}));
	EXPECT_EQ(Calls, 1);
}

TEST(ExScreenshotExportCleanup, NonStandardExceptionIsAlsoContained)
{
	int Calls = 0;
	EXPECT_FALSE(CExScreenshotExportControl::TryRemoveCandidate("owned-candidate.tmp", [&](const char *) -> int {
		++Calls;
		throw 1;
	}));
	EXPECT_EQ(Calls, 1);
}
