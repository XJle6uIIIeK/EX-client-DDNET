#include <engine/shared/qm_legacy_config.h>

#include <gtest/gtest.h>

TEST(QmLegacyConfig, KnownAliasesIncludeExistingShowFrozenHudWithoutRenamingTencentSettings)
{
	EXPECT_STREQ(QmLegacyConfig::CanonicalName("tc_show_chat_client"), "ex_show_chat_client");
	EXPECT_STREQ(QmLegacyConfig::CanonicalName("TC_FROZEN_TEES_HUD"), "ex_frozen_tees_hud");
	EXPECT_STREQ(QmLegacyConfig::CanonicalName("ex_translate_tc_secret_id"), "ex_translate_tc_secret_id");
	EXPECT_STREQ(QmLegacyConfig::CanonicalName("tc_unknown_future_option"), "tc_unknown_future_option");
}

TEST(QmLegacyConfig, ExplicitCanonicalWriteWinsOverLegacyFilesButAllowsInteractiveAlias)
{
	QmLegacyConfig::CWritePrecedence Writes;
	EXPECT_TRUE(Writes.ShouldExecute("tc_show_chat_client", true, true));
	EXPECT_TRUE(Writes.ShouldExecute("ex_show_chat_client", true, true));
	EXPECT_FALSE(Writes.ShouldExecute("tc_show_chat_client", true, true));
	EXPECT_FALSE(Writes.ShouldExecute("TC_SHOW_CHAT_CLIENT", true, true));
	EXPECT_TRUE(Writes.ShouldExecute("tc_show_chat_client", true, false));
	EXPECT_TRUE(Writes.ShouldExecute("tc_frozen_tees_hud", true, true));
}

TEST(QmLegacyConfig, QueryDoesNotBlockOldFileAndFreshSessionDoesNotInheritPrecedence)
{
	QmLegacyConfig::CWritePrecedence Writes;
	EXPECT_TRUE(Writes.ShouldExecute("ex_show_chat_client", false, true));
	EXPECT_TRUE(Writes.ShouldExecute("tc_show_chat_client", true, true));
	EXPECT_TRUE(Writes.ShouldExecute("ex_show_chat_client", true, false));
	EXPECT_FALSE(Writes.ShouldExecute("tc_show_chat_client", true, true));
	QmLegacyConfig::CWritePrecedence FreshWrites;
	EXPECT_TRUE(FreshWrites.ShouldExecute("tc_show_chat_client", true, true));
}

TEST(QmLegacyBind, MigratesOnlyConfigCommandsAndConfigNameArguments)
{
	const char *pOld = "tc_show_chat_client 0; toggle tc_frozen_tees_hud 0 1;+toggle tc_frozen_tees_hud 1 0;+toggle_restore tc_frozen_tees_hud 1; reset tc_frozen_tees_hud";
	const char *pNew = "ex_show_chat_client 0; toggle ex_frozen_tees_hud 0 1;+toggle ex_frozen_tees_hud 1 0;+toggle_restore ex_frozen_tees_hud 1; reset ex_frozen_tees_hud";
	EXPECT_EQ(QmLegacyConfig::MigrateBindCommand(pOld), pNew);
	EXPECT_EQ(QmLegacyConfig::MigrateBindCommand(pNew), pNew);
}

TEST(QmLegacyBind, ChatTextQuotedValuesAndUnrelatedCommandsStayLiteral)
{
	const char *pCommand = R"(say "tc_frozen_tees_hud; toggle tc_show_chat_client 0 1"; echo tc_show_chat_client; ex_translate_tc_secret_id "tc_frozen_tees_hud"; tc_unknown_future_option 2)";
	EXPECT_EQ(QmLegacyConfig::MigrateBindCommand(pCommand), pCommand);
	EXPECT_EQ(QmLegacyConfig::MigrateBindCommand("tc_auto_reply_muted_message \"tc_frozen_tees_hud\""), "ex_auto_reply_muted_message \"tc_frozen_tees_hud\"");
	EXPECT_EQ(QmLegacyConfig::MigrateBindCommand("toggle \"tc_frozen_tees_hud\" 0 1 # tc_show_chat_client"), "toggle \"ex_frozen_tees_hud\" 0 1 # tc_show_chat_client");
}

TEST(QmLegacyBind, NestedBindMigratesCommandWithoutChangingEscapedChatMessage)
{
	const char *pOld = R"(bind x "toggle tc_frozen_tees_hud 0 1;say \"tc_frozen_tees_hud\"")";
	const char *pNew = R"(bind x "toggle ex_frozen_tees_hud 0 1;say \"tc_frozen_tees_hud\"")";
	EXPECT_EQ(QmLegacyConfig::MigrateBindCommand(pOld), pNew);
	EXPECT_EQ(QmLegacyConfig::MigrateBindCommand("bind x tc_show_chat_client 0"), "bind x ex_show_chat_client 0");
}

TEST(QmLegacyBind, RetiredDebugGraphAliasMapsToShowPerf)
{
	EXPECT_EQ(QmLegacyConfig::MigrateBindCommand("toggle dbg_graphs 0 1"), "toggle cl_show_perf 0 1");
	EXPECT_EQ(QmLegacyConfig::MigrateBindCommand("reset dbg_graphs"), "reset cl_show_perf");
	EXPECT_EQ(QmLegacyConfig::MigrateBindCommand("bind g toggle dbg_graphs 0 1"), "bind g toggle cl_show_perf 0 1");
	EXPECT_EQ(QmLegacyConfig::MigrateBindCommand("say \"dbg_graphs\""), "say \"dbg_graphs\"");
}

TEST(QmLegacyBind, EscapedBackslashBeforeClosingQuoteKeepsChatTextLiteral)
{
	const char *pOld = R"(echo "C:\\maps\\"; say "note; tc_frozen_tees_hud stays literal"; toggle tc_frozen_tees_hud 0 1)";
	const char *pNew = R"(echo "C:\\maps\\"; say "note; tc_frozen_tees_hud stays literal"; toggle ex_frozen_tees_hud 0 1)";
	EXPECT_EQ(QmLegacyConfig::MigrateBindCommand(pOld), pNew);
}

TEST(QmLegacyBind, IncompleteNestedQuoteIsPreservedForConsoleErrorHandling)
{
	const char *pCommand = "bind x \"toggle tc_frozen_tees_hud 0 1";
	EXPECT_EQ(QmLegacyConfig::MigrateBindCommand(pCommand), pCommand);
}
