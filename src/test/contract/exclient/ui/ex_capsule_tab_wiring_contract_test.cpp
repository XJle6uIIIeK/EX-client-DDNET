#include <gtest/gtest.h>
#include <test/support/exclient_source_contract_test.h>

#include <string>

TEST(ExNewUiMenuBranches, RemovedExToolboxPageApiStaysRemoved)
{
	// 迁移终态无法由点击行为证明；导航选择与动画由 ExNavigationSelection 行为测试覆盖。
	const std::string Source = ReadTextFile("src/game/client/components/menus_browser.cpp");
	EXPECT_EQ(Source.find("UI_TOOLBOX_PAGE_EX"), std::string::npos);
	EXPECT_EQ(Source.find("RenderServerbrowserEx"), std::string::npos);
}
