#include <gtest/gtest.h>
#include <ex/update/updater_arguments.h>
#include <ex/update/updater_session.h>
#include <test/test.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <future>
#include <vector>

namespace
{
	std::vector<std::wstring> RequiredArguments(const wchar_t *pParentPid)
	{
		const std::wstring Session = std::wstring(pParentPid) == L"0" ? L"42" : pParentPid;
		const std::filesystem::path Save = std::filesystem::current_path() / "ex-update-test-save";
		return {
			L"ExClient-Updater.exe",
			L"--parent-pid",
			pParentPid,
			L"--package",
			(Save / (L"ExClient-windows.zip." + Session + L".tmp")).wstring(),
			L"--package-signature",
			(Save / (L"ExClient-windows.zip.sig." + Session + L".tmp")).wstring(),
			L"--manifest",
			(Save / (L"ExClient-windows-update.json." + Session + L".tmp")).wstring(),
			L"--manifest-signature",
			(Save / (L"ExClient-windows-update.json.sig." + Session + L".tmp")).wstring(),
			L"--install",
			(std::filesystem::current_path() / "ex-update-test-install").wstring(),
		};
	}

	std::filesystem::path UpdaterPath(uint32_t SessionPid)
	{
		return std::filesystem::current_path() / "ex-update-test-save" / "exclient" / (L"ExClient-Updater-" + std::to_wstring(SessionPid) + L".exe");
	}

	std::vector<std::wstring> SetupArguments(const wchar_t *pPid)
	{
		auto Arguments = RequiredArguments(pPid);
		const auto Save = std::filesystem::current_path() / "ex-update-test-save";
		Arguments[4] = (Save / "ExClient-Setup-42.exe").wstring();
		Arguments[6] = (Save / "ExClient-Setup.exe.sig.42.tmp").wstring();
		Arguments[8] = (Save / "ExClient-windows-setup-update.json.42.tmp").wstring();
		Arguments[10] = (Save / "ExClient-windows-setup-update.json.sig.42.tmp").wstring();
		Arguments.emplace_back(L"--setup");
		return Arguments;
	}
}

TEST(ExUpdateArguments, ElevatedRelaunchAcceptsZeroParentPid)
{
	auto ArgumentsList = RequiredArguments(L"0");
	ArgumentsList.emplace_back(L"--ex-elevated");
	ExUpdate::SArguments Arguments;
	ASSERT_TRUE(ExUpdate::ParseArguments(ArgumentsList, Arguments));
	EXPECT_EQ(Arguments.m_ParentPid, 0U);
	EXPECT_TRUE(Arguments.m_Elevated);
	EXPECT_TRUE(ExUpdate::ValidateSessionPaths(Arguments, UpdaterPath(42)));
}

TEST(ExUpdateArguments, InitialLaunchRequiresNonZeroParentPid)
{
	ExUpdate::SArguments Arguments;
	EXPECT_FALSE(ExUpdate::ParseArguments(RequiredArguments(L"0"), Arguments));
	EXPECT_TRUE(ExUpdate::ParseArguments(RequiredArguments(L"42"), Arguments));
	EXPECT_EQ(Arguments.m_ParentPid, 42U);
	EXPECT_FALSE(Arguments.m_Elevated);
	EXPECT_TRUE(ExUpdate::ValidateSessionPaths(Arguments, UpdaterPath(42)));
}

TEST(ExUpdateArguments, RejectsMismatchedSessionPathsAndDuplicateOptions)
{
	ExUpdate::SArguments Arguments;
	auto ArgumentsList = RequiredArguments(L"42");
	ASSERT_TRUE(ExUpdate::ParseArguments(ArgumentsList, Arguments));
	EXPECT_FALSE(ExUpdate::ValidateSessionPaths(Arguments, UpdaterPath(41)));
	Arguments.m_ManifestSignature = (std::filesystem::current_path() / "other" / "ExClient-windows-update.json.sig.42.tmp").wstring();
	EXPECT_FALSE(ExUpdate::ValidateSessionPaths(Arguments, UpdaterPath(42)));

	ArgumentsList.emplace_back(L"--package");
	ArgumentsList.emplace_back((std::filesystem::current_path() / "ex-update-test-save" / "ExClient-windows.zip.42.tmp").wstring());
	EXPECT_FALSE(ExUpdate::ParseArguments(ArgumentsList, Arguments));
}

TEST(ExUpdateArguments, RejectsMalformedOrOverflowingParentPid)
{
	for(const wchar_t *pPid : {L"-1", L"1x", L"4294967296"})
	{
		ExUpdate::SArguments Arguments;
		auto ArgumentsList = RequiredArguments(pPid);
		ArgumentsList.emplace_back(L"--ex-elevated");
		EXPECT_FALSE(ExUpdate::ParseArguments(ArgumentsList, Arguments));
	}
}

TEST(ExUpdateArguments, PermissionDetectionUsesStableMarker)
{
	EXPECT_TRUE(ExUpdate::IsPermissionError("EX_UPDATE_PERMISSION_DENIED: localized system message"));
	EXPECT_FALSE(ExUpdate::IsPermissionError("rollback failed: EX_UPDATE_PERMISSION_DENIED: localized system message"));
	EXPECT_FALSE(ExUpdate::IsPermissionError("Access is denied"));
	EXPECT_FALSE(ExUpdate::IsPermissionError("permission denied"));
}

TEST(ExUpdateArguments, NormalAndPortableSevenZipRequireMatchingSignatureAndManifestPaths)
{
	for(const auto &Stem : {L"ExClient-windows", L"ExClient-windows-portable"})
	{
		ExUpdate::SArguments Arguments;
		ASSERT_TRUE(ExUpdate::ParseArguments(RequiredArguments(L"42"), Arguments));
		const auto Directory = std::filesystem::path(Arguments.m_Package).parent_path();
		Arguments.m_Package = (Directory / (std::wstring(Stem) + L".7z.42.tmp")).wstring();
		Arguments.m_PackageSignature = (Directory / (std::wstring(Stem) + L".7z.sig.42.tmp")).wstring();
		Arguments.m_Manifest = (Directory / (std::wstring(Stem) + L"-7z-update.json.42.tmp")).wstring();
		Arguments.m_ManifestSignature = (Directory / (std::wstring(Stem) + L"-7z-update.json.sig.42.tmp")).wstring();
		EXPECT_TRUE(ExUpdate::ValidateSessionPaths(Arguments, UpdaterPath(42)));
		Arguments.m_ManifestSignature = (Directory / L"ExClient-windows-update.json.sig.42.tmp").wstring();
		EXPECT_FALSE(ExUpdate::ValidateSessionPaths(Arguments, UpdaterPath(42)));
	}
}

TEST(ExUpdateArguments, SetupSessionRequiresExplicitModeAndMatchingAttachments)
{
	auto ArgumentsList = SetupArguments(L"42");
	ExUpdate::SArguments Arguments;
	ASSERT_TRUE(ExUpdate::ParseArguments(ArgumentsList, Arguments));
	ASSERT_TRUE(Arguments.m_Setup);
	EXPECT_TRUE(ExUpdate::ValidateSessionPaths(Arguments, UpdaterPath(42)));
	Arguments.m_Setup = false;
	EXPECT_FALSE(ExUpdate::ValidateSessionPaths(Arguments, UpdaterPath(42)));
	Arguments.m_Setup = true;
	Arguments.m_Manifest = (std::filesystem::current_path() / "ex-update-test-save" / "ExClient-windows-update.json.42.tmp").wstring();
	EXPECT_FALSE(ExUpdate::ValidateSessionPaths(Arguments, UpdaterPath(42)));
	ArgumentsList.emplace_back(L"--setup");
	EXPECT_FALSE(ExUpdate::ParseArguments(ArgumentsList, Arguments));
}

TEST(ExUpdateArguments, ElevatedSetupRetainsItsOriginalSession)
{
	auto ArgumentsList = SetupArguments(L"0");
	ArgumentsList.emplace_back(L"--ex-elevated");
	ExUpdate::SArguments Arguments;
	ASSERT_TRUE(ExUpdate::ParseArguments(ArgumentsList, Arguments));
	EXPECT_TRUE(Arguments.m_Setup);
	EXPECT_TRUE(Arguments.m_Elevated);
	EXPECT_TRUE(ExUpdate::ValidateSessionPaths(Arguments, UpdaterPath(42)));
	EXPECT_FALSE(ExUpdate::ValidateSessionPaths(Arguments, UpdaterPath(43)));
}

#if defined(_WIN32)
TEST(ExUpdateInstallLock, AliasContendsForTheSameDirectoryUntilRelease)
{
	using EResult = ExUpdate::CInstallLock::EResult;
	CTestInfo Info;
	const auto Directory = std::filesystem::absolute(Info.StoragePath());
	ASSERT_TRUE(std::filesystem::create_directories(Directory));
	Info.m_HasCreatedStoragePath = true;

	ExUpdate::CInstallLock First(Directory);
	ASSERT_EQ(First.Result(), EResult::ACQUIRED);
	auto Contender = std::async(std::launch::async, [Directory] {
		const ExUpdate::CInstallLock Second(Directory / L".");
		return Second.Result();
	});
	const auto Status = Contender.wait_for(std::chrono::seconds(5));
	First.Release();
	ASSERT_EQ(Status, std::future_status::ready);
	EXPECT_EQ(Contender.get(), EResult::BUSY);

	const ExUpdate::CInstallLock Next(Directory);
	EXPECT_EQ(Next.Result(), EResult::ACQUIRED);
}

TEST(ExUpdateInstallLock, DifferentInstallDirectoriesCanBeUpdatedIndependently)
{
	using EResult = ExUpdate::CInstallLock::EResult;
	CTestInfo Info;
	const auto Directory = std::filesystem::absolute(Info.StoragePath());
	ASSERT_TRUE(std::filesystem::create_directories(Directory / "first"));
	Info.m_HasCreatedStoragePath = true;
	ASSERT_TRUE(std::filesystem::create_directories(Directory / "second"));

	ExUpdate::CInstallLock First(Directory / "first");
	ASSERT_EQ(First.Result(), EResult::ACQUIRED);
	auto Other = std::async(std::launch::async, [Directory] {
		const ExUpdate::CInstallLock Second(Directory / "second");
		return Second.Result();
	});
	const auto Status = Other.wait_for(std::chrono::seconds(5));
	First.Release();
	ASSERT_EQ(Status, std::future_status::ready);
	EXPECT_EQ(Other.get(), EResult::ACQUIRED);
}
#endif

TEST(ExUpdateSetupSession, RejectingSignatureCleansFilesWithoutStartingInstaller)
{
	bool Started = false;
	bool Cleaned = false;
	const auto Result = ExUpdate::RunSetupSession([] { return false; }, [&] {
		Started = true;
		return ExUpdate::ESetupResult::SUCCEEDED; }, [&] { Cleaned = true; });
	EXPECT_EQ(Result, ExUpdate::ESetupResult::FAILED);
	EXPECT_FALSE(Started);
	EXPECT_TRUE(Cleaned);
}

TEST(ExUpdateSetupSession, CompletedInstallerCleansOnlyAfterExit)
{
	bool Verified = false;
	bool Exited = false;
	bool Cleaned = false;
	const auto Result = ExUpdate::RunSetupSession([&] {
		Verified = true;
		return true; }, [&] {
		EXPECT_TRUE(Verified);
		EXPECT_FALSE(Cleaned);
		Exited = true;
		return ExUpdate::ESetupResult::SUCCEEDED; }, [&] {
		EXPECT_TRUE(Exited);
		Cleaned = true; });
	EXPECT_EQ(Result, ExUpdate::ESetupResult::SUCCEEDED);
	EXPECT_TRUE(Cleaned);
}

TEST(ExUpdateSetupSession, FailedOrCancelledInstallerStillCleansFiles)
{
	bool Cleaned = false;
	const auto Result = ExUpdate::RunSetupSession([] { return true; }, [] { return ExUpdate::ESetupResult::FAILED; }, [&] { Cleaned = true; });
	EXPECT_EQ(Result, ExUpdate::ESetupResult::FAILED);
	EXPECT_TRUE(Cleaned);
}

TEST(ExUpdateSetupSession, UnknownProcessExitRetainsRunningInstallerFiles)
{
	bool Cleaned = false;
	const auto Result = ExUpdate::RunSetupSession([] { return true; }, [] { return ExUpdate::ESetupResult::STILL_RUNNING; }, [&] { Cleaned = true; });
	EXPECT_EQ(Result, ExUpdate::ESetupResult::STILL_RUNNING);
	EXPECT_FALSE(Cleaned);
}

TEST(ExUpdateSetupSession, FailedLaunchRemovesDownloadedFilesAndPreservesUnrelatedFile)
{
	CTestInfo Info;
	const auto Directory = std::filesystem::absolute(Info.StoragePath());
	ASSERT_TRUE(std::filesystem::create_directories(Directory));
	Info.m_HasCreatedStoragePath = true;
	ExUpdate::SArguments Arguments;
	Arguments.m_Package = (Directory / "ExClient-Setup-42.exe").wstring();
	Arguments.m_PackageSignature = (Directory / "package.sig.tmp").wstring();
	Arguments.m_Manifest = (Directory / "manifest.tmp").wstring();
	Arguments.m_ManifestSignature = (Directory / "manifest.sig.tmp").wstring();
	for(const auto *pPath : {&Arguments.m_Package, &Arguments.m_PackageSignature, &Arguments.m_Manifest, &Arguments.m_ManifestSignature})
	{
		std::ofstream File{std::filesystem::path(*pPath)};
		File << "download";
		ASSERT_TRUE(File.good());
	}
	const auto Unrelated = Directory / "player.cfg";
	std::ofstream{Unrelated} << "player data";
	const auto Result = ExUpdate::RunSetupSession([] { return true; }, [] { return ExUpdate::ESetupResult::FAILED; }, [&] { EXPECT_TRUE(ExUpdate::CleanupDownloadedFiles(Arguments)); });
	EXPECT_EQ(Result, ExUpdate::ESetupResult::FAILED);
	for(const auto *pPath : {&Arguments.m_Package, &Arguments.m_PackageSignature, &Arguments.m_Manifest, &Arguments.m_ManifestSignature})
		EXPECT_FALSE(std::filesystem::exists(std::filesystem::path(*pPath)));
	EXPECT_TRUE(std::filesystem::exists(Unrelated));
	EXPECT_TRUE(ExUpdate::CleanupDownloadedFiles(Arguments));
}

TEST(ExUpdateSetupSession, CleanupPreservesEmptyDirectoryAtAttachmentPath)
{
	CTestInfo Info;
	const auto Directory = std::filesystem::absolute(Info.StoragePath());
	const auto AttachmentDirectory = Directory / "ExClient-Setup-42.exe";
	ASSERT_TRUE(std::filesystem::create_directories(AttachmentDirectory));
	Info.m_HasCreatedStoragePath = true;
	const auto Manifest = Directory / "ExClient-windows-setup-update.json.42.tmp";
	{
		std::ofstream File{Manifest};
		File << "manifest";
		ASSERT_TRUE(File.good());
	}

	ExUpdate::SArguments Arguments;
	Arguments.m_Package = AttachmentDirectory.wstring();
	Arguments.m_Manifest = Manifest.wstring();
	EXPECT_FALSE(ExUpdate::CleanupDownloadedFiles(Arguments));
	EXPECT_TRUE(std::filesystem::is_directory(AttachmentDirectory));
	EXPECT_FALSE(std::filesystem::exists(Manifest));
}

TEST(ExUpdateSetupSession, CleanupFailurePreservesSuccessfulInstallResult)
{
	CTestInfo Info;
	const auto Directory = std::filesystem::absolute(Info.StoragePath());
	ASSERT_TRUE(std::filesystem::create_directories(Directory / "locked-package"));
	Info.m_HasCreatedStoragePath = true;
	std::ofstream{Directory / "locked-package" / "child"} << "cannot remove nonempty directory";
	std::ofstream{Directory / "manifest.tmp"} << "manifest";
	ExUpdate::SArguments Arguments;
	Arguments.m_Package = (Directory / "locked-package").wstring();
	Arguments.m_Manifest = (Directory / "manifest.tmp").wstring();
	const auto Result = ExUpdate::RunSetupSession([] { return true; }, [] { return ExUpdate::ESetupResult::SUCCEEDED; }, [&] { EXPECT_FALSE(ExUpdate::CleanupDownloadedFiles(Arguments)); });
	EXPECT_EQ(Result, ExUpdate::ESetupResult::SUCCEEDED);
	EXPECT_TRUE(std::filesystem::exists(Directory / "locked-package" / "child"));
	EXPECT_FALSE(std::filesystem::exists(Directory / "manifest.tmp"));
}
