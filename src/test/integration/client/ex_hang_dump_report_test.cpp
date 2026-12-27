#include <base/system.h>

#include <engine/client/ex_hang_diagnostics.h>
#include <engine/storage.h>

#include <gtest/gtest.h>
#include <test/test.h>

#include <memory>
#include <new>
#include <stdexcept>
#include <string>

#if defined(CONF_FAMILY_WINDOWS)
#include <base/crashdump_windows.h>

#include <windows.h>
#endif

namespace
{
	class CExHangDumpReportTest : public ::testing::Test
	{
	protected:
		CTestInfo m_Info;
		std::unique_ptr<IStorage> m_pStorage;
		char m_aReportPath[IO_MAX_PATH_LENGTH];
		char m_aDumpPath[IO_MAX_PATH_LENGTH];

		void SetUp() override
		{
			m_pStorage = m_Info.CreateTestStorage();
			ASSERT_NE(m_pStorage, nullptr);
			m_pStorage->GetCompletePath(IStorage::TYPE_SAVE, "hang_report.txt", m_aReportPath, sizeof(m_aReportPath));
			m_pStorage->GetCompletePath(IStorage::TYPE_SAVE, "hang_dump.dmp", m_aDumpPath, sizeof(m_aDumpPath));
			IOHANDLE File = io_open(m_aReportPath, IOFLAG_WRITE);
			ASSERT_TRUE(File);
			const char *pContent = "Report type: hang\nClient state: offline (0)\n";
			EXPECT_EQ(io_write(File, pContent, str_length(pContent)), str_length(pContent));
			EXPECT_EQ(io_close(File), 0);
		}

		std::string ReadReport()
		{
			IOHANDLE File = io_open(m_aReportPath, IOFLAG_READ);
			EXPECT_TRUE(File);
			if(!File)
				return {};
			std::string Content((size_t)io_length(File), '\0');
			EXPECT_EQ(io_read(File, Content.data(), Content.size()), Content.size());
			EXPECT_EQ(io_close(File), 0);
			return Content;
		}
	};
}

TEST_F(CExHangDumpReportTest, SuccessfulDumpIsRecordedWithoutReplacingTheHangReport)
{
	const ExHangDiagnostics::SDumpResult Result{ExHangDiagnostics::EDumpStage::COMPLETE, 0};
	ASSERT_TRUE(ExHangDiagnostics::AppendDumpResult(m_aReportPath, m_aDumpPath, Result));
	const std::string Expected = std::string("Report type: hang\nClient state: offline (0)\nMinidump status: written\nMinidump path: ") + m_aDumpPath + "\nMinidump stage: complete\nMinidump error: 0\n";
	EXPECT_EQ(ReadReport(), Expected);
}

TEST_F(CExHangDumpReportTest, FailedDumpRetainsThePathStageAndOriginalError)
{
	const ExHangDiagnostics::SDumpResult Result{ExHangDiagnostics::EDumpStage::WRITE_DUMP, 5};
	ASSERT_TRUE(ExHangDiagnostics::AppendDumpResult(m_aReportPath, m_aDumpPath, Result));
	const std::string Expected = std::string("Report type: hang\nClient state: offline (0)\nMinidump status: failed\nMinidump path: ") + m_aDumpPath + "\nMinidump stage: write_dump\nMinidump error: 5\n";
	EXPECT_EQ(ReadReport(), Expected);
}

TEST_F(CExHangDumpReportTest, AppendFailureIsReturnedToTheCaller)
{
	char aMissingReport[IO_MAX_PATH_LENGTH];
	m_pStorage->GetCompletePath(IStorage::TYPE_SAVE, "missing/hang_report.txt", aMissingReport, sizeof(aMissingReport));
	const ExHangDiagnostics::SDumpResult Result{ExHangDiagnostics::EDumpStage::WRITE_DUMP, 5};
	EXPECT_FALSE(ExHangDiagnostics::AppendDumpResult(aMissingReport, m_aDumpPath, Result));
	EXPECT_EQ(ReadReport(), "Report type: hang\nClient state: offline (0)\n");
}

TEST_F(CExHangDumpReportTest, FlushFailureIsRecordedWithoutClaimingACompletedDump)
{
	const ExHangDiagnostics::SDumpResult Result{ExHangDiagnostics::EDumpStage::FLUSH_FILE, 112};
	ASSERT_TRUE(ExHangDiagnostics::AppendDumpResult(m_aReportPath, m_aDumpPath, Result));
	EXPECT_NE(ReadReport().find("Minidump status: failed\n"), std::string::npos);
	EXPECT_NE(ReadReport().find("Minidump stage: flush_file\nMinidump error: 112\n"), std::string::npos);
}

TEST_F(CExHangDumpReportTest, CloseFailureIsRecordedWithoutClaimingACompletedDump)
{
	const ExHangDiagnostics::SDumpResult Result{ExHangDiagnostics::EDumpStage::CLOSE_FILE, 29};
	ASSERT_TRUE(ExHangDiagnostics::AppendDumpResult(m_aReportPath, m_aDumpPath, Result));
	EXPECT_NE(ReadReport().find("Minidump status: failed\n"), std::string::npos);
	EXPECT_NE(ReadReport().find("Minidump stage: close_file\nMinidump error: 29\n"), std::string::npos);
}

TEST_F(CExHangDumpReportTest, PublishFailureIsRecordedWithoutClaimingACompletedDump)
{
	const ExHangDiagnostics::SDumpResult Result{ExHangDiagnostics::EDumpStage::PUBLISH_FILE, 5};
	ASSERT_TRUE(ExHangDiagnostics::AppendDumpResult(m_aReportPath, m_aDumpPath, Result));
	EXPECT_NE(ReadReport().find("Minidump status: failed\n"), std::string::npos);
	EXPECT_NE(ReadReport().find("Minidump stage: publish_file\nMinidump error: 5\n"), std::string::npos);
}

#if defined(CONF_FAMILY_WINDOWS)
TEST_F(CExHangDumpReportTest, BusyDumpReturnsWithoutOpeningCandidate)
{
	char aCandidatePath[IO_MAX_PATH_LENGTH + 4];
	str_format(aCandidatePath, sizeof(aCandidatePath), "%s.tmp", m_aDumpPath);

	const crashdump_windows::CMiniDumpWriteGuard ActiveDump;
	ASSERT_TRUE(ActiveDump.Acquired());
	const auto Result = ExHangDiagnostics::WriteDump(m_aDumpPath);

	EXPECT_FALSE(Result.Written());
	EXPECT_EQ(Result.m_Stage, ExHangDiagnostics::EDumpStage::WRITE_DUMP);
	EXPECT_EQ(Result.m_Error, ERROR_BUSY);
	EXPECT_FALSE(fs_is_file(aCandidatePath));
	EXPECT_FALSE(fs_is_file(m_aDumpPath));
}

TEST_F(CExHangDumpReportTest, InvalidFilenameReturnsOpenFailureBeforeNativePreparation)
{
	const char aInvalid[] = {'x', static_cast<char>(0xff), '\0'};
	const char *apPaths[] = {nullptr, "", aInvalid};
	for(const char *pPath : apPaths)
	{
		const auto Result = ExHangDiagnostics::WriteDump(pPath);
		EXPECT_FALSE(Result.Written());
		EXPECT_EQ(Result.m_Stage, ExHangDiagnostics::EDumpStage::OPEN_FILE);
		EXPECT_EQ(Result.m_Error, ERROR_INVALID_PARAMETER);
	}
}

TEST_F(CExHangDumpReportTest, MissingDumpDirectoryReportsTheWindowsOpenError)
{
	char aMissingDump[IO_MAX_PATH_LENGTH];
	m_pStorage->GetCompletePath(IStorage::TYPE_SAVE, "missing/hang_dump.dmp", aMissingDump, sizeof(aMissingDump));
	const auto Result = ExHangDiagnostics::WriteDump(aMissingDump);
	EXPECT_FALSE(Result.Written());
	EXPECT_EQ(Result.m_Stage, ExHangDiagnostics::EDumpStage::OPEN_FILE);
	EXPECT_EQ(Result.m_Error, ERROR_PATH_NOT_FOUND);
	ASSERT_TRUE(ExHangDiagnostics::AppendDumpResult(m_aReportPath, aMissingDump, Result));
	const std::string Expected = std::string("Report type: hang\nClient state: offline (0)\nMinidump status: failed\nMinidump path: ") + aMissingDump + "\nMinidump stage: open_file\nMinidump error: 3\n";
	EXPECT_EQ(ReadReport(), Expected);
}
TEST_F(CExHangDumpReportTest, FilenameAllocationFailureReturnsTheFailedStage)
{
	const auto Result = ExHangDiagnostics::WriteDump(m_aDumpPath, [](const char *) -> std::wstring { throw std::bad_alloc(); });
	EXPECT_FALSE(Result.Written());
	EXPECT_EQ(Result.m_Stage, ExHangDiagnostics::EDumpStage::OPEN_FILE);
	EXPECT_EQ(Result.m_Error, ERROR_NOT_ENOUGH_MEMORY);
	EXPECT_FALSE(fs_is_file(m_aDumpPath));
	ASSERT_TRUE(ExHangDiagnostics::AppendDumpResult(m_aReportPath, m_aDumpPath, Result));
	EXPECT_NE(ReadReport().find("Minidump error: 8\n"), std::string::npos);
}

TEST_F(CExHangDumpReportTest, UnexpectedFilenameFailureReturnsGenericWindowsError)
{
	const auto Result = ExHangDiagnostics::WriteDump(m_aDumpPath, [](const char *) -> std::wstring { throw std::runtime_error("encoding failed"); });
	EXPECT_FALSE(Result.Written());
	EXPECT_EQ(Result.m_Stage, ExHangDiagnostics::EDumpStage::OPEN_FILE);
	EXPECT_EQ(Result.m_Error, ERROR_GEN_FAILURE);
	EXPECT_FALSE(fs_is_file(m_aDumpPath));
}

TEST_F(CExHangDumpReportTest, EncodingFailureAllowsALaterNativeOpenAttempt)
{
	EXPECT_FALSE(ExHangDiagnostics::WriteDump(m_aDumpPath, [](const char *) -> std::wstring { throw std::bad_alloc(); }).Written());
	char aMissingDump[IO_MAX_PATH_LENGTH];
	m_pStorage->GetCompletePath(IStorage::TYPE_SAVE, "missing/hang_dump.dmp", aMissingDump, sizeof(aMissingDump));
	const auto Result = ExHangDiagnostics::WriteDump(aMissingDump);
	EXPECT_EQ(Result.m_Stage, ExHangDiagnostics::EDumpStage::OPEN_FILE);
	EXPECT_EQ(Result.m_Error, ERROR_PATH_NOT_FOUND);
}

#endif
