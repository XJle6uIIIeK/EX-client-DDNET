// 请抬头享受阳光｜日子很好 我很我---------致咩子
#include <game/client/components/ex_console_log_filter.h>

#include <gtest/gtest.h>

// 控制台分类按钮是「风扇式多选」：分类只认日志行的 system 名，不靠内容关键字猜。
// 这里覆盖分类边界、整行解析与掩码匹配三块。

TEST(ExConsoleLogFilter, BindsSystemIsItsOwnCategory)
{
	EXPECT_EQ(ExClassifyConsoleLogSystem("binds"), EX_CONSOLE_LOG_CATEGORY_BINDS);
	EXPECT_EQ(ExClassifyConsoleLogSystem("binds/extra"), EX_CONSOLE_LOG_CATEGORY_BINDS);
	// 前缀相同但不同 system 不能被吞进 Binds
	EXPECT_EQ(ExClassifyConsoleLogSystem("bindsomething"), EX_CONSOLE_LOG_CATEGORY_SYSTEM);
	EXPECT_EQ(ExNormalizeConsoleLogFilterMask(EX_CONSOLE_LOG_CATEGORY_BINDS), EX_CONSOLE_LOG_CATEGORY_BINDS);
}

TEST(ExConsoleLogFilter, PlayerChatIsPlayerCategory)
{
	EXPECT_EQ(ExClassifyConsoleLogSystem("chat/all"), EX_CONSOLE_LOG_CATEGORY_PLAYER);
	EXPECT_EQ(ExClassifyConsoleLogSystem("chat/team"), EX_CONSOLE_LOG_CATEGORY_PLAYER);
	EXPECT_EQ(ExClassifyConsoleLogSystem("chat/whisper"), EX_CONSOLE_LOG_CATEGORY_PLAYER);
	// system 名大小写不敏感
	EXPECT_EQ(ExClassifyConsoleLogSystem("CHAT/TEAM"), EX_CONSOLE_LOG_CATEGORY_PLAYER);
}

TEST(ExConsoleLogFilter, CommandEchoesAreCommandCategory)
{
	// 你敲命令的服务器回复
	EXPECT_EQ(ExClassifyConsoleLogSystem("chatresp"), EX_CONSOLE_LOG_CATEGORY_COMMAND);
	// exec / echo / 报错提示
	EXPECT_EQ(ExClassifyConsoleLogSystem("console"), EX_CONSOLE_LOG_CATEGORY_COMMAND);
	// 脚本与菜单输出
	EXPECT_EQ(ExClassifyConsoleLogSystem("chat/client"), EX_CONSOLE_LOG_CATEGORY_COMMAND);
}

TEST(ExConsoleLogFilter, ServerAndEngineLogsAreSystemCategory)
{
	// 服务器播报与投票走 chat/server，与玩家说话分开
	EXPECT_EQ(ExClassifyConsoleLogSystem("chat/server"), EX_CONSOLE_LOG_CATEGORY_COMMAND);
	EXPECT_EQ(ExClassifyConsoleLogSystem("client"), EX_CONSOLE_LOG_CATEGORY_SYSTEM);
	EXPECT_EQ(ExClassifyConsoleLogSystem("client/network"), EX_CONSOLE_LOG_CATEGORY_SYSTEM);
	EXPECT_EQ(ExClassifyConsoleLogSystem("gfx/vulkan"), EX_CONSOLE_LOG_CATEGORY_SYSTEM);
	EXPECT_EQ(ExClassifyConsoleLogSystem("storage"), EX_CONSOLE_LOG_CATEGORY_SYSTEM);
	EXPECT_EQ(ExClassifyConsoleLogSystem(nullptr), EX_CONSOLE_LOG_CATEGORY_SYSTEM);
	EXPECT_EQ(ExClassifyConsoleLogSystem(""), EX_CONSOLE_LOG_CATEGORY_SYSTEM);
}

TEST(ExConsoleLogFilter, ClassifiesWholeLogLineBySystemName)
{
	const char *pBindLine = "2026-09-11 20:45:42 I binds: bound w = +weapon1";
	EXPECT_EQ(ExClassifyConsoleLogLine(pBindLine, str_length(pBindLine)), EX_CONSOLE_LOG_CATEGORY_BINDS);

	const char *pPlayerLine = "2026-09-11 20:45:42 I chat/team: hd: go left";
	EXPECT_EQ(ExClassifyConsoleLogLine(pPlayerLine, str_length(pPlayerLine)), EX_CONSOLE_LOG_CATEGORY_PLAYER);

	const char *pExecLine = "2026-09-11 20:50:40 I console: executing 'bind\\shift\\s.cfg'";
	EXPECT_EQ(ExClassifyConsoleLogLine(pExecLine, str_length(pExecLine)), EX_CONSOLE_LOG_CATEGORY_COMMAND);

	const char *pMenuLine = "2026-09-11 20:50:40 I chat/client: === 车车 菜单 ===";
	EXPECT_EQ(ExClassifyConsoleLogLine(pMenuLine, str_length(pMenuLine)), EX_CONSOLE_LOG_CATEGORY_COMMAND);

	// 内容里出现 "binds" 字样但 system 不是 binds，不应误判
	const char *pTrapLine = "2026-09-11 20:45:42 I chat/all: someone: binds are broken";
	EXPECT_EQ(ExClassifyConsoleLogLine(pTrapLine, str_length(pTrapLine)), EX_CONSOLE_LOG_CATEGORY_PLAYER);

	// 取不到 system 名时退化为系统类，而不是崩或者误判
	const char *pNoSystem = "plain message without system prefix";
	EXPECT_EQ(ExClassifyConsoleLogLine(pNoSystem, str_length(pNoSystem)), EX_CONSOLE_LOG_CATEGORY_SYSTEM);
	EXPECT_EQ(ExClassifyConsoleLogLine(nullptr, 0), EX_CONSOLE_LOG_CATEGORY_SYSTEM);
	EXPECT_EQ(ExClassifyConsoleLogLine("", 0), EX_CONSOLE_LOG_CATEGORY_SYSTEM);
}

TEST(ExConsoleLogFilter, ExtractConsoleLogSystem)
{
	char aBuf[64];
	const char *pLine = "2026-09-11 20:45:42 I binds: bound w = +weapon1";
	ASSERT_TRUE(ExExtractConsoleLogSystem(pLine, str_length(pLine), aBuf, sizeof(aBuf)));
	EXPECT_STREQ(aBuf, "binds");

	const char *pPlayerLine = "2026-09-11 20:45:42 I chat/whisper: hd: hi";
	ASSERT_TRUE(ExExtractConsoleLogSystem(pPlayerLine, str_length(pPlayerLine), aBuf, sizeof(aBuf)));
	EXPECT_STREQ(aBuf, "chat/whisper");

	// 长度截断到 system 名尚未写完时，取最后一段作不完整 system 名。
	ASSERT_TRUE(ExExtractConsoleLogSystem(pLine, 24, aBuf, sizeof(aBuf)));
	EXPECT_STREQ(aBuf, "bi");

	EXPECT_FALSE(ExExtractConsoleLogSystem("no separator here", 17, aBuf, sizeof(aBuf)));
	EXPECT_FALSE(ExExtractConsoleLogSystem(nullptr, 0, aBuf, sizeof(aBuf)));
}

TEST(ExConsoleLogFilter, FilterMaskSelectsCategories)
{
	// 只点亮 Binds：只有 binds 行通过
	EXPECT_TRUE(ExConsoleLogCategoryPassesFilter(EX_CONSOLE_LOG_CATEGORY_BINDS, EX_CONSOLE_LOG_CATEGORY_BINDS));
	EXPECT_FALSE(ExConsoleLogCategoryPassesFilter(EX_CONSOLE_LOG_CATEGORY_PLAYER, EX_CONSOLE_LOG_CATEGORY_BINDS));
	EXPECT_FALSE(ExConsoleLogCategoryPassesFilter(EX_CONSOLE_LOG_CATEGORY_COMMAND, EX_CONSOLE_LOG_CATEGORY_BINDS));
	EXPECT_FALSE(ExConsoleLogCategoryPassesFilter(EX_CONSOLE_LOG_CATEGORY_SYSTEM, EX_CONSOLE_LOG_CATEGORY_BINDS));

	// 全亮：全部通过
	for(const int Category : {EX_CONSOLE_LOG_CATEGORY_SYSTEM, EX_CONSOLE_LOG_CATEGORY_PLAYER, EX_CONSOLE_LOG_CATEGORY_COMMAND, EX_CONSOLE_LOG_CATEGORY_BINDS})
	{
		EXPECT_TRUE(ExConsoleLogCategoryPassesFilter(Category, EX_CONSOLE_LOG_CATEGORY_ALL));
	}
}

TEST(ExConsoleLogFilter, EmptyMaskExcludesEveryCategory)
{
	// 四类全部排除是合法状态：日志为空，但顶栏按钮仍然可以恢复。
	EXPECT_EQ(ExNormalizeConsoleLogFilterMask(0), 0);
	EXPECT_EQ(ExNormalizeConsoleLogFilterMask(EX_CONSOLE_LOG_CATEGORY_PLAYER | EX_CONSOLE_LOG_CATEGORY_SYSTEM),
		EX_CONSOLE_LOG_CATEGORY_PLAYER | EX_CONSOLE_LOG_CATEGORY_SYSTEM);
	for(const int Category : {EX_CONSOLE_LOG_CATEGORY_SYSTEM, EX_CONSOLE_LOG_CATEGORY_PLAYER, EX_CONSOLE_LOG_CATEGORY_COMMAND, EX_CONSOLE_LOG_CATEGORY_BINDS})
	{
		EXPECT_FALSE(ExConsoleLogCategoryPassesFilter(Category, 0));
		EXPECT_FALSE(ExConsoleLogFilterButtonActive(0, Category));
	}
	EXPECT_FALSE(ExConsoleLogFilterButtonActive(0, EX_CONSOLE_LOG_CATEGORY_ALL));

	// 非法位被清掉
	EXPECT_EQ(ExNormalizeConsoleLogFilterMask(0x7F), EX_CONSOLE_LOG_CATEGORY_ALL);
	EXPECT_EQ(ExNormalizeConsoleLogFilterMask(1 << 20), 0);
	EXPECT_EQ(ExNormalizeConsoleLogFilterMask(EX_CONSOLE_LOG_CATEGORY_PLAYER | (1 << 20)), EX_CONSOLE_LOG_CATEGORY_PLAYER);
}

TEST(ExConsoleLogFilter, AllButtonIsSelectedOnlyWhenEveryCategoryIsEnabled)
{
	EXPECT_FALSE(ExConsoleLogFilterButtonActive(EX_CONSOLE_LOG_CATEGORY_PLAYER, EX_CONSOLE_LOG_CATEGORY_ALL));
	EXPECT_TRUE(ExConsoleLogFilterButtonActive(EX_CONSOLE_LOG_CATEGORY_ALL, EX_CONSOLE_LOG_CATEGORY_ALL));
	EXPECT_TRUE(ExConsoleLogFilterButtonActive(EX_CONSOLE_LOG_CATEGORY_PLAYER, EX_CONSOLE_LOG_CATEGORY_PLAYER));
	EXPECT_TRUE(ExConsoleLogFilterButtonActive(
		EX_CONSOLE_LOG_CATEGORY_PLAYER | EX_CONSOLE_LOG_CATEGORY_SYSTEM, EX_CONSOLE_LOG_CATEGORY_PLAYER));
	EXPECT_FALSE(ExConsoleLogFilterButtonActive(EX_CONSOLE_LOG_CATEGORY_SYSTEM, EX_CONSOLE_LOG_CATEGORY_PLAYER));
}

TEST(ExConsoleLogFilter, TogglingCategoryExcludesAndRestoresOnlyThatCategory)
{
	const int ExcludedPlayer = ExToggleConsoleLogFilterCategory(EX_CONSOLE_LOG_CATEGORY_ALL, EX_CONSOLE_LOG_CATEGORY_PLAYER);
	EXPECT_EQ(ExcludedPlayer, EX_CONSOLE_LOG_CATEGORY_SYSTEM | EX_CONSOLE_LOG_CATEGORY_COMMAND | EX_CONSOLE_LOG_CATEGORY_BINDS);
	EXPECT_FALSE(ExConsoleLogCategoryPassesFilter(EX_CONSOLE_LOG_CATEGORY_PLAYER, ExcludedPlayer));
	for(const int Category : {EX_CONSOLE_LOG_CATEGORY_SYSTEM, EX_CONSOLE_LOG_CATEGORY_COMMAND, EX_CONSOLE_LOG_CATEGORY_BINDS})
	{
		EXPECT_TRUE(ExConsoleLogCategoryPassesFilter(Category, ExcludedPlayer));
		EXPECT_TRUE(ExConsoleLogFilterButtonActive(ExcludedPlayer, Category));
	}
	EXPECT_FALSE(ExConsoleLogFilterButtonActive(ExcludedPlayer, EX_CONSOLE_LOG_CATEGORY_PLAYER));
	EXPECT_FALSE(ExConsoleLogFilterButtonActive(ExcludedPlayer, EX_CONSOLE_LOG_CATEGORY_ALL));

	EXPECT_EQ(ExToggleConsoleLogFilterCategory(ExcludedPlayer, EX_CONSOLE_LOG_CATEGORY_PLAYER), EX_CONSOLE_LOG_CATEGORY_ALL);
}

TEST(ExConsoleLogFilter, MultipleCategoryTogglesKeepEarlierExclusions)
{
	const int ExcludedPlayer = ExToggleConsoleLogFilterCategory(EX_CONSOLE_LOG_CATEGORY_ALL, EX_CONSOLE_LOG_CATEGORY_PLAYER);
	const int ExcludedPlayerAndBinds = ExToggleConsoleLogFilterCategory(ExcludedPlayer, EX_CONSOLE_LOG_CATEGORY_BINDS);
	EXPECT_EQ(ExcludedPlayerAndBinds, EX_CONSOLE_LOG_CATEGORY_SYSTEM | EX_CONSOLE_LOG_CATEGORY_COMMAND);
	EXPECT_FALSE(ExConsoleLogCategoryPassesFilter(EX_CONSOLE_LOG_CATEGORY_PLAYER, ExcludedPlayerAndBinds));
	EXPECT_FALSE(ExConsoleLogCategoryPassesFilter(EX_CONSOLE_LOG_CATEGORY_BINDS, ExcludedPlayerAndBinds));
	EXPECT_TRUE(ExConsoleLogCategoryPassesFilter(EX_CONSOLE_LOG_CATEGORY_SYSTEM, ExcludedPlayerAndBinds));
	EXPECT_TRUE(ExConsoleLogCategoryPassesFilter(EX_CONSOLE_LOG_CATEGORY_COMMAND, ExcludedPlayerAndBinds));
	EXPECT_FALSE(ExConsoleLogFilterButtonActive(ExcludedPlayerAndBinds, EX_CONSOLE_LOG_CATEGORY_ALL));
}

TEST(ExConsoleLogFilter, AllButtonRestoresEveryExcludedCategory)
{
	const int ExcludedPlayerAndBinds = ExToggleConsoleLogFilterCategory(
		ExToggleConsoleLogFilterCategory(EX_CONSOLE_LOG_CATEGORY_ALL, EX_CONSOLE_LOG_CATEGORY_PLAYER),
		EX_CONSOLE_LOG_CATEGORY_BINDS);
	const int Restored = ExToggleConsoleLogFilterCategory(ExcludedPlayerAndBinds, EX_CONSOLE_LOG_CATEGORY_ALL);
	EXPECT_EQ(Restored, EX_CONSOLE_LOG_CATEGORY_ALL);
	EXPECT_EQ(ExToggleConsoleLogFilterCategory(Restored, EX_CONSOLE_LOG_CATEGORY_ALL), EX_CONSOLE_LOG_CATEGORY_ALL);
	EXPECT_TRUE(ExConsoleLogFilterButtonActive(Restored, EX_CONSOLE_LOG_CATEGORY_ALL));
}

TEST(ExConsoleLogFilter, TurningOffLastCategoryKeepsEmptyStateRecoverable)
{
	int Mask = EX_CONSOLE_LOG_CATEGORY_ALL;
	for(const int Category : {EX_CONSOLE_LOG_CATEGORY_PLAYER, EX_CONSOLE_LOG_CATEGORY_SYSTEM, EX_CONSOLE_LOG_CATEGORY_COMMAND, EX_CONSOLE_LOG_CATEGORY_BINDS})
		Mask = ExToggleConsoleLogFilterCategory(Mask, Category);
	EXPECT_EQ(Mask, 0);

	// 空状态下任一分类按钮或「全部」都可恢复。
	EXPECT_EQ(ExToggleConsoleLogFilterCategory(Mask, EX_CONSOLE_LOG_CATEGORY_PLAYER), EX_CONSOLE_LOG_CATEGORY_PLAYER);
	EXPECT_EQ(ExToggleConsoleLogFilterCategory(Mask, EX_CONSOLE_LOG_CATEGORY_ALL), EX_CONSOLE_LOG_CATEGORY_ALL);
}
