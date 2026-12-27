#include <gtest/gtest.h>
#include <ex/setup/setup_options.h>

TEST(ExSetupResult, FileErrorAbortIsNotReportedAsUserCancellation)
{
	EXPECT_FALSE(ExSetup::IsCancelled(5, false));
	EXPECT_TRUE(ExSetup::IsCancelled(5, true));
	EXPECT_TRUE(ExSetup::IsCancelled(2, false));
	EXPECT_FALSE(ExSetup::IsCancelled(0, true));
	EXPECT_FALSE(ExSetup::IsCancelled(4, true));
}

TEST(ExSetupResult, ConfirmedCancellationAppliesWhileInstallIsActive)
{
	EXPECT_TRUE(ExSetup::ConfirmCancellation([] { return true; }, [] { return true; }));
}

TEST(ExSetupResult, InstallCompletionDuringConfirmationKeepsTheFinalState)
{
	bool Installing = true;
	const bool Cancel = ExSetup::ConfirmCancellation([&] { return Installing; }, [&] {
		Installing = false;
		return true; });
	EXPECT_FALSE(Cancel);
}

TEST(ExSetupOptions, InteractiveInstallStartsWithNativeUi)
{
	const auto Options = ExSetup::ParseOptions({});
	EXPECT_TRUE(Options.m_UseNativeUi);
	EXPECT_TRUE(Options.m_Directory.empty());
}

TEST(ExSetupOptions, DriveRootGetsTheApplicationDirectory)
{
	EXPECT_EQ(ExSetup::NormalizeInstallDirectory(L"D:\\"), L"D:\\ExClient");
	EXPECT_EQ(ExSetup::NormalizeInstallDirectory(L"E:/"), L"E:/ExClient");
}

TEST(ExSetupOptions, ExistingInstallDirectoryIsPreserved)
{
	EXPECT_EQ(ExSetup::NormalizeInstallDirectory(L" D:\\ExClient\\ "), L"D:\\ExClient");
	EXPECT_EQ(ExSetup::NormalizeInstallDirectory(L"D:\\Games\\ExClient"), L"D:\\Games\\ExClient");
}

TEST(ExSetupOptions, EmptyDirectoryRemainsEmptyAfterTrimming)
{
	EXPECT_TRUE(ExSetup::NormalizeInstallDirectory(L" \t\r\n").empty());
}

TEST(ExSetupOptions, DirectoryOverrideRemainsEditableAndUsesLastArgument)
{
	const auto Options = ExSetup::ParseOptions({L"/DIR=C:\\old", L"/Dir=D:\\游戏 客户端", L"/NORESTART", L"/NOICONS"});
	EXPECT_TRUE(Options.m_UseNativeUi);
	EXPECT_EQ(Options.m_Directory, L"D:\\游戏 客户端");
}

TEST(ExSetupOptions, FinalDirectoryExpansionUsesTheOriginalEngine)
{
	const std::vector<std::wstring> vArguments{L"/DIR=C:\\old", L"/Dir=expand:{localappdata}\\Programs\\ExClient"};
	const auto Options = ExSetup::ParseOptions(vArguments);
	EXPECT_FALSE(Options.m_UseNativeUi);
	EXPECT_EQ(Options.m_vArguments, vArguments);
}

TEST(ExSetupOptions, FinalLiteralDirectoryRemainsEditableAfterEarlierExpansion)
{
	const auto Options = ExSetup::ParseOptions({L"/DIR=expand:{localappdata}\\ExClient", L"/DIR=D:\\游戏 客户端"});
	EXPECT_TRUE(Options.m_UseNativeUi);
	EXPECT_EQ(Options.m_Directory, L"D:\\游戏 客户端");
}

TEST(ExSetupOptions, AutomaticUpdatesPreserveAllOriginalParameters)
{
	const std::vector<std::wstring> vArguments{L"/SILENT", L"/SUPPRESSMSGBOXES", L"/NORESTART", L"/CLOSEAPPLICATIONS", L"/NORESTARTAPPLICATIONS", L"/DIR=D:\\已有 客户端"};
	const auto Options = ExSetup::ParseOptions(vArguments);
	EXPECT_FALSE(Options.m_UseNativeUi);
	EXPECT_EQ(Options.m_vArguments, vArguments);
}

TEST(ExSetupOptions, AdvancedAndUnattendedCommandsUseTheOriginalEngine)
{
	for(const auto *pArgument : {L"/VERYSILENT", L"/silent", L"/HELP", L"/?", L"/LOADINF=previous.ini", L"/SAVEINF=next.ini", L"/TASKS=desktopicon", L"/LANG=en", L"/LOG", L"/future-option"})
	{
		SCOPED_TRACE(ExSetup::Lower(pArgument));
		const auto Options = ExSetup::ParseOptions({pArgument});
		EXPECT_FALSE(Options.m_UseNativeUi);
		EXPECT_EQ(Options.m_vArguments, std::vector<std::wstring>{pArgument});
	}
}

TEST(ExSetupOptions, EditedPathAndUncheckedDesktopOverridePreviousChoices)
{
	const auto Options = ExSetup::ParseOptions({L"/DIR=C:\\old", L"/NOICONS", L"/LOG=D:\\日志 文件.log"});
	const auto Arguments = ExSetup::NativeArguments(Options, L"D:\\新的 安装", false, false, false);
	const std::vector<std::wstring> Expected{L"/NOICONS", L"/LOG=D:\\日志 文件.log", L"/VERYSILENT", L"/SUPPRESSMSGBOXES", L"/SP-", L"/NORESTART", L"/NORESTARTAPPLICATIONS", L"/DIR=D:\\新的 安装", L"/TASKS="};
	EXPECT_EQ(Arguments, Expected);
	EXPECT_EQ(Options.m_Directory, L"C:\\old");
}

TEST(ExSetupOptions, CheckedDesktopRequestsTheExistingInnoTask)
{
	const auto Arguments = ExSetup::NativeArguments({}, L"C:\\ExClient", true, false, false);
	EXPECT_EQ(Arguments.back(), L"/TASKS=desktopicon");
}

TEST(ExSetupOptions, CheckedComponentsRequestTheirInnoTasks)
{
	const auto MediaHooks = ExSetup::NativeArguments({}, L"C:\\ExClient", false, false, true);
	EXPECT_EQ(MediaHooks.back(), L"/TASKS=mediahooks");
	const auto All = ExSetup::NativeArguments({}, L"C:\\ExClient", true, true, true);
	EXPECT_EQ(All.back(), L"/TASKS=desktopicon,tools,mediahooks");
}

TEST(ExSetupArguments, KeepsTheOriginalDirectorySeparatorWhenForwardingToInno)
{
	const std::wstring Expected = LR"("/DIR=D:\游戏 客户端\" "/NORESTART")";
	EXPECT_EQ(ExSetup::CommandLine({L"/DIR=D:\\游戏 客户端\\", L"/NORESTART"}), Expected);
}

TEST(ExSetupArguments, QuotesEmptyArgument)
{
	EXPECT_EQ(ExSetup::QuoteArgument(L""), L"\"\"");
}

TEST(ExSetupArguments, EscapesEmbeddedQuotesWithoutChangingOrdinarySlashes)
{
	// 原始字符串先交给编译器解析，避免 MSVC 传统预处理器在断言宏内误读引号。
	const std::wstring Argument = LR"(a\"b)";
	const std::wstring Expected = LR"("a\\\"b")";
	EXPECT_EQ(ExSetup::QuoteArgument(Argument), Expected);
	EXPECT_EQ(ExSetup::CommandLine({L"/DIR=D:\\游戏 客户端", L"/NORESTART"}), L"\"/DIR=D:\\游戏 客户端\" \"/NORESTART\"");
}
