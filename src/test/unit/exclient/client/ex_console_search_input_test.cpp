#include <game/client/components/exclient/console_search_input.h>

#include <gtest/gtest.h>

TEST(ExConsoleSearchInput, LeavingSearchRestoresUnexecutedCommand)
{
	CExConsoleSearchInput Input;
	EXPECT_TRUE(Input.Begin("echo 中文草稿"));
	EXPECT_TRUE(Input.IsSearching());
	const auto Draft = Input.End();
	ASSERT_TRUE(Draft.has_value());
	EXPECT_EQ(*Draft, "echo 中文草稿");
	EXPECT_FALSE(Input.IsSearching());
}

TEST(ExConsoleSearchInput, ReenteringSearchDoesNotReplaceOriginalCommand)
{
	CExConsoleSearchInput Input;
	EXPECT_TRUE(Input.Begin("echo draft"));
	EXPECT_FALSE(Input.Begin("query"));
	const auto Draft = Input.End();
	ASSERT_TRUE(Draft.has_value());
	EXPECT_EQ(*Draft, "echo draft");
}

TEST(ExConsoleSearchInput, RepeatedLeaveDoesNotRequestAnotherInputReplacement)
{
	CExConsoleSearchInput Input;
	Input.Begin("echo draft");
	ASSERT_TRUE(Input.End().has_value());
	EXPECT_FALSE(Input.End().has_value());
}

TEST(ExConsoleSearchInput, NewSearchSessionRestoresTheNewCommandDraft)
{
	CExConsoleSearchInput Input;
	Input.Begin("echo first");
	Input.End();
	Input.Begin("echo second");
	const auto Draft = Input.End();
	ASSERT_TRUE(Draft.has_value());
	EXPECT_EQ(*Draft, "echo second");
}

TEST(ExConsoleSearchInput, EmptyCommandStillEntersSearchAndRestoresEmptyInput)
{
	CExConsoleSearchInput Input;
	Input.Begin("");
	EXPECT_TRUE(Input.IsSearching());
	const auto Draft = Input.End();
	ASSERT_TRUE(Draft.has_value());
	EXPECT_TRUE(Draft->empty());
}
