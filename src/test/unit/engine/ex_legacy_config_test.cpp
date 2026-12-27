#include <engine/shared/ex_legacy_config.h>

#include <gtest/gtest.h>

TEST(ExLegacyConfig, KnownAliasesIncludeExistingShowFrozenHudWithoutRenamingTencentSettings)
{
	EXPECT_STREQ(ExLegacyConfig::CanonicalName("tc_show_chat_client"), "ex_show_chat_client");
	EXPECT_STREQ(ExLegacyConfig::CanonicalName("TC_FROZEN_TEES_HUD"), "ex_frozen_tees_hud");
	EXPECT_STREQ(ExLegacyConfig::CanonicalName("ex_translate_tc_secret_id"), "ex_translate_tc_secret_id");
	EXPECT_STREQ(ExLegacyConfig::CanonicalName("tc_unknown_future_option"), "tc_unknown_future_option");
}

TEST(ExLegacyConfig, ExplicitCanonicalWriteWinsOverLegacyFilesButAllowsInteractiveAlias)
{
	ExLegacyConfig::CWritePrecedence Writes;
	EXPECT_TRUE(Writes.ShouldExecute("tc_show_chat_client", true, true));
	EXPECT_TRUE(Writes.ShouldExecute("ex_show_chat_client", true, true));
	EXPECT_FALSE(Writes.ShouldExecute("tc_show_chat_client", true, true));
	EXPECT_FALSE(Writes.ShouldExecute("TC_SHOW_CHAT_CLIENT", true, true));
	EXPECT_TRUE(Writes.ShouldExecute("tc_show_chat_client", true, false));
	EXPECT_TRUE(Writes.ShouldExecute("tc_frozen_tees_hud", true, true));
}

TEST(ExLegacyConfig, QueryDoesNotBlockOldFileAndFreshSessionDoesNotInheritPrecedence)
{
	ExLegacyConfig::CWritePrecedence Writes;
	EXPECT_TRUE(Writes.ShouldExecute("ex_show_chat_client", false, true));
	EXPECT_TRUE(Writes.ShouldExecute("tc_show_chat_client", true, true));
	EXPECT_TRUE(Writes.ShouldExecute("ex_show_chat_client", true, false));
	EXPECT_FALSE(Writes.ShouldExecute("tc_show_chat_client", true, true));
	ExLegacyConfig::CWritePrecedence FreshWrites;
	EXPECT_TRUE(FreshWrites.ShouldExecute("tc_show_chat_client", true, true));
}

TEST(ExLegacyBind, MigratesOnlyConfigCommandsAndConfigNameArguments)
{
	const char *pOld = "tc_show_chat_client 0; toggle tc_frozen_tees_hud 0 1;+toggle tc_frozen_tees_hud 1 0;+toggle_restore tc_frozen_tees_hud 1; reset tc_frozen_tees_hud";
	const char *pNew = "ex_show_chat_client 0; toggle ex_frozen_tees_hud 0 1;+toggle ex_frozen_tees_hud 1 0;+toggle_restore ex_frozen_tees_hud 1; reset ex_frozen_tees_hud";
	EXPECT_EQ(ExLegacyConfig::MigrateBindCommand(pOld), pNew);
	EXPECT_EQ(ExLegacyConfig::MigrateBindCommand(pNew), pNew);
}

TEST(ExLegacyBind, ChatTextQuotedValuesAndUnrelatedCommandsStayLiteral)
{
	const char *pCommand = R"(say "tc_frozen_tees_hud; toggle tc_show_chat_client 0 1"; echo tc_show_chat_client; ex_translate_tc_secret_id "tc_frozen_tees_hud"; tc_unknown_future_option 2)";
	EXPECT_EQ(ExLegacyConfig::MigrateBindCommand(pCommand), pCommand);
	EXPECT_EQ(ExLegacyConfig::MigrateBindCommand("tc_auto_reply_muted_message \"tc_frozen_tees_hud\""), "ex_auto_reply_muted_message \"tc_frozen_tees_hud\"");
	EXPECT_EQ(ExLegacyConfig::MigrateBindCommand("toggle \"tc_frozen_tees_hud\" 0 1 # tc_show_chat_client"), "toggle \"ex_frozen_tees_hud\" 0 1 # tc_show_chat_client");
}

TEST(ExLegacyBind, NestedBindMigratesCommandWithoutChangingEscapedChatMessage)
{
	const char *pOld = R"(bind x "toggle tc_frozen_tees_hud 0 1;say \"tc_frozen_tees_hud\"")";
	const char *pNew = R"(bind x "toggle ex_frozen_tees_hud 0 1;say \"tc_frozen_tees_hud\"")";
	EXPECT_EQ(ExLegacyConfig::MigrateBindCommand(pOld), pNew);
	EXPECT_EQ(ExLegacyConfig::MigrateBindCommand("bind x tc_show_chat_client 0"), "bind x ex_show_chat_client 0");
}

TEST(ExLegacyBind, RetiredDebugGraphAliasMapsToShowPerf)
{
	EXPECT_EQ(ExLegacyConfig::MigrateBindCommand("toggle dbg_graphs 0 1"), "toggle cl_show_perf 0 1");
	EXPECT_EQ(ExLegacyConfig::MigrateBindCommand("reset dbg_graphs"), "reset cl_show_perf");
	EXPECT_EQ(ExLegacyConfig::MigrateBindCommand("bind g toggle dbg_graphs 0 1"), "bind g toggle cl_show_perf 0 1");
	EXPECT_EQ(ExLegacyConfig::MigrateBindCommand("say \"dbg_graphs\""), "say \"dbg_graphs\"");
}

TEST(ExLegacyBind, EscapedBackslashBeforeClosingQuoteKeepsChatTextLiteral)
{
	const char *pOld = R"(echo "C:\\maps\\"; say "note; tc_frozen_tees_hud stays literal"; toggle tc_frozen_tees_hud 0 1)";
	const char *pNew = R"(echo "C:\\maps\\"; say "note; tc_frozen_tees_hud stays literal"; toggle ex_frozen_tees_hud 0 1)";
	EXPECT_EQ(ExLegacyConfig::MigrateBindCommand(pOld), pNew);
}

TEST(ExLegacyBind, IncompleteNestedQuoteIsPreservedForConsoleErrorHandling)
{
	const char *pCommand = "bind x \"toggle tc_frozen_tees_hud 0 1";
	EXPECT_EQ(ExLegacyConfig::MigrateBindCommand(pCommand), pCommand);
}
