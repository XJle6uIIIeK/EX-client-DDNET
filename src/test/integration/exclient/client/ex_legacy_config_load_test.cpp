#include <engine/config.h>
#include <engine/console.h>
#include <engine/kernel.h>
#include <engine/shared/config.h>
#include <engine/shared/ex_default_profile.h>
#include <engine/storage.h>

#include <gtest/gtest.h>
#include <test/test.h>

#include <cstdlib>
#include <memory>
#include <string>

namespace
{
	class CExLegacyConfigLoad : public testing::Test
	{
	protected:
		void SetUp() override
		{
			m_pStorage = m_TestInfo.CreateTestStorage();
			ASSERT_NE(m_pStorage, nullptr);
			m_pKernel.reset(IKernel::Create());
			m_pConsole = CreateConsole(CFGFLAG_CLIENT);
			m_pConfigManager.reset(CreateConfigManager());
			m_pKernel->RegisterInterface(m_pStorage.get(), false);
			m_pKernel->RegisterInterface(m_pConsole.get(), false);
			m_pKernel->RegisterInterface(m_pConfigManager.get(), false);
			m_pConsole->Init();
			m_pConfigManager->Init();
			m_pConsole->StoreCommands(false);
			g_Config.m_ClSaveSettings = 1;
		}

		void TearDown() override { g_Config = m_PreviousConfig; }

		void WriteConfig(const char *pName, const char *pContents)
		{
			IOHANDLE File = m_pStorage->OpenFile(pName, IOFLAG_WRITE, IStorage::TYPE_SAVE);
			ASSERT_NE(File, nullptr);
			EXPECT_EQ(io_write(File, pContents, str_length(pContents)), static_cast<unsigned>(str_length(pContents)));
			EXPECT_EQ(io_close(File), 0);
		}

		void LoadConfig(const char *pName)
		{
			ASSERT_TRUE(m_pConsole->ExecuteFile(pName, IConsole::CLIENT_ID_UNSPECIFIED, false, IStorage::TYPE_SAVE));
		}

		CConfig m_PreviousConfig = g_Config;
		CTestInfo m_TestInfo;
		std::unique_ptr<IStorage> m_pStorage;
		std::unique_ptr<IKernel> m_pKernel;
		std::unique_ptr<IConsole> m_pConsole;
		std::unique_ptr<IConfigManager> m_pConfigManager;
	};
}

TEST_F(CExLegacyConfigLoad, OldFileLoadsIntegerStringAndColorThenSavesOnlyNewNames)
{
	WriteConfig("legacy.cfg", "tc_show_chat_client 0\ntc_auto_reply_muted_message \"old text\"\ntc_outline_color_solid 128\n");
	LoadConfig("legacy.cfg");
	EXPECT_EQ(g_Config.m_ExShowChatClient, 0);
	EXPECT_STREQ(g_Config.m_ExAutoReplyMutedMessage, "old text");
	EXPECT_EQ(g_Config.m_ExOutlineColorSolid, 128u);
	ASSERT_TRUE(m_pConfigManager->Save());
	IOHANDLE File = m_pStorage->OpenFile(s_aConfigDomains[ConfigDomain::EXCLIENT].m_aConfigPath, IOFLAG_READ, IStorage::TYPE_SAVE);
	ASSERT_NE(File, nullptr);
	char *pText = io_read_all_str(File);
	io_close(File);
	ASSERT_NE(pText, nullptr);
	const std::string Saved = pText;
	free(pText);
	EXPECT_NE(Saved.find("ex_show_chat_client 0"), std::string::npos);
	EXPECT_NE(Saved.find("ex_auto_reply_muted_message \"old text\""), std::string::npos);
	EXPECT_EQ(Saved.find("tc_show_chat_client"), std::string::npos);
	EXPECT_EQ(Saved.find("tc_frozen_tees_hud_"), std::string::npos);
}

TEST_F(CExLegacyConfigLoad, NewKeyWinsInEitherOrderEvenWhenItExplicitlySetsTheDefault)
{
	WriteConfig("mixed.cfg", "ex_show_chat_client 1\ntc_show_chat_client 0\ntc_frozen_tees_hud 0\nex_frozen_tees_hud 1\n");
	LoadConfig("mixed.cfg");
	EXPECT_EQ(g_Config.m_ExShowChatClient, 1);
	EXPECT_EQ(g_Config.m_ExShowFrozenHud, 1);
	LoadConfig("mixed.cfg");
	EXPECT_EQ(g_Config.m_ExShowChatClient, 1);
	EXPECT_EQ(g_Config.m_ExShowFrozenHud, 1);
}

TEST_F(CExLegacyConfigLoad, NestedOldFileCannotReplaceNewValueOrSkipFollowingCommands)
{
	WriteConfig("nested.cfg", "tc_show_chat_client 0; cl_showhud 0\n");
	WriteConfig("outer.cfg", "ex_show_chat_client 1\nexec nested.cfg\n");
	LoadConfig("outer.cfg");
	EXPECT_EQ(g_Config.m_ExShowChatClient, 1);
	EXPECT_EQ(g_Config.m_ClShowhud, 0);
	m_pConsole->ExecuteLine("tc_show_chat_client 0");
	EXPECT_EQ(g_Config.m_ExShowChatClient, 0);
}

TEST_F(CExLegacyConfigLoad, InvalidNewValueDoesNotSuppressValidLegacyValue)
{
	WriteConfig("invalid.cfg", "ex_show_chat_client invalid\ntc_show_chat_client 0\n");
	LoadConfig("invalid.cfg");
	EXPECT_EQ(g_Config.m_ExShowChatClient, 0);
}

TEST_F(CExLegacyConfigLoad, LegacyToggleResetAndCommandLookupUseCanonicalVariable)
{
	m_pConsole->ExecuteLine("tc_show_chat_client 0");
	m_pConsole->ExecuteLine("toggle tc_show_chat_client 0 1");
	EXPECT_EQ(g_Config.m_ExShowChatClient, 1);
	m_pConsole->ExecuteLine("TC_SHOW_CHAT_CLIENT 0");
	m_pConsole->ExecuteLine("reset tc_show_chat_client");
	EXPECT_EQ(g_Config.m_ExShowChatClient, DefaultConfig::ExShowChatClient);
	const auto *pInfo = m_pConsole->GetCommandInfo("tc_show_chat_client", CFGFLAG_CLIENT, false);
	ASSERT_NE(pInfo, nullptr);
	EXPECT_STREQ(pInfo->Name(), "ex_show_chat_client");
}

TEST_F(CExLegacyConfigLoad, LegacyWriteRunsCanonicalCommandChainAndMarksExplicitValue)
{
	int Changes = 0;
	m_pConsole->Chain("ex_custom_font", [](IConsole::IResult *pResult, void *pUser, IConsole::FCommandCallback pfnCallback, void *pCallbackUser) {
		pfnCallback(pResult, pCallbackUser);
		if(pResult->NumArguments() > 0)
			++*static_cast<int *>(pUser); }, &Changes);
	EXPECT_FALSE(ExConfigValueWasExplicitlySet(*m_pConfigManager, "ex_custom_font"));
	m_pConsole->ExecuteLine("ex_custom_font");
	EXPECT_FALSE(ExConfigValueWasExplicitlySet(*m_pConfigManager, "ex_custom_font"));
	m_pConsole->ExecuteLine("tc_custom_font \"chosen font\"");
	EXPECT_TRUE(ExConfigValueWasExplicitlySet(*m_pConfigManager, "ex_custom_font"));
	EXPECT_EQ(Changes, 1);
	ExInitializeDefaultProfile(g_Config, true, [this](const char *pName) { return ExConfigValueWasExplicitlySet(*m_pConfigManager, pName); });
	EXPECT_STREQ(g_Config.m_ExCustomFont, "chosen font");
}

TEST_F(CExLegacyConfigLoad, LegacyToggleRestoreKeepsNewHoldStartedDuringRelease)
{
	struct SContext
	{
		IConsole *m_pConsole;
		bool m_StartNewHold = false;
	} Context{m_pConsole.get()};
	m_pConsole->Chain("ex_frozen_tees_hud", [](IConsole::IResult *pResult, void *pUser, IConsole::FCommandCallback pfnCallback, void *pCallbackUser) {
		pfnCallback(pResult, pCallbackUser);
		auto &Context = *static_cast<SContext *>(pUser);
		if(Context.m_StartNewHold && pResult->NumArguments() > 0 && pResult->GetInteger(0) == 0)
		{
			Context.m_StartNewHold = false;
			Context.m_pConsole->ExecuteLineStroked(true, "+toggle_restore tc_frozen_tees_hud 1", IConsole::CLIENT_ID_UNSPECIFIED);
		} }, &Context);

	g_Config.m_ExShowFrozenHud = 0;
	m_pConsole->ExecuteLineStroked(true, "+toggle_restore tc_frozen_tees_hud 1", IConsole::CLIENT_ID_UNSPECIFIED);
	ASSERT_EQ(g_Config.m_ExShowFrozenHud, 1);
	Context.m_StartNewHold = true;
	m_pConsole->ExecuteLineStroked(false, "+toggle_restore tc_frozen_tees_hud 1", IConsole::CLIENT_ID_UNSPECIFIED);
	ASSERT_EQ(g_Config.m_ExShowFrozenHud, 1);
	m_pConsole->ExecuteLineStroked(false, "+toggle_restore tc_frozen_tees_hud 1", IConsole::CLIENT_ID_UNSPECIFIED);
	EXPECT_EQ(g_Config.m_ExShowFrozenHud, 0);
}
