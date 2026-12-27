#include <game/client/components/menus.h>

#include <gtest/gtest.h>

TEST(ExAssetsEditorFilterSelection, SearchKeepsTheEditedAssetWhenItIsOutsideTheResults)
{
	EXPECT_EQ(exclient::assets_editor::FilteredMainAssetSelection({2, 5}, 0, true), -1);
}

TEST(ExAssetsEditorFilterSelection, SearchSelectsTheFirstMatchWhenThereAreNoEdits)
{
	EXPECT_EQ(exclient::assets_editor::FilteredMainAssetSelection({2, 5}, 0, false), 0);
}

TEST(ExAssetsEditorFilterSelection, CurrentAssetRemainsSelectedWhenItStillMatches)
{
	EXPECT_EQ(exclient::assets_editor::FilteredMainAssetSelection({2, 5}, 5, true), 1);
}
