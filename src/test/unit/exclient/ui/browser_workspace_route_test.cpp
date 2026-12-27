#include <game/client/components/menus.h>
#include <game/client/components/exclient/browser_workspace_route.h>

#include <test/test.h>

TEST(ExBrowserWorkspaceRoute, IngameBrowserRendersStatisticsForStatisticsSubpage)
{
	EXPECT_EQ(
		ExBrowserWorkspace::ResolveIngameContent(CMenus::PAGE_STATS, CMenus::PAGE_STATS),
		ExBrowserWorkspace::EIngameContent::STATISTICS);
}

TEST(ExBrowserWorkspaceRoute, IngameBrowserKeepsServerListForBrowserPages)
{
	EXPECT_EQ(
		ExBrowserWorkspace::ResolveIngameContent(CMenus::PAGE_FAVORITE_MAPS, CMenus::PAGE_STATS),
		ExBrowserWorkspace::EIngameContent::SERVER_BROWSER);
	EXPECT_EQ(
		ExBrowserWorkspace::ResolveIngameContent(CMenus::PAGE_INTERNET, CMenus::PAGE_STATS),
		ExBrowserWorkspace::EIngameContent::SERVER_BROWSER);
}
