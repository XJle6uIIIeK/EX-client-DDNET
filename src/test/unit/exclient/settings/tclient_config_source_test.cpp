#include <game/client/ExUi/cards/TClientConfigSource.h>

#include <gtest/gtest.h>

TEST(TClientConfigSource, RecognizesRenamedTClientVariables)
{
	EXPECT_TRUE(IsTClientConfigVariable("ex_statusbar_scheme"));
	EXPECT_TRUE(IsTClientConfigVariable("ex_bg_draw_width"));
	EXPECT_TRUE(IsTClientConfigVariable("ex_ui_show_tclient"));
}

TEST(TClientConfigSource, DoesNotClassifyOtherExOrDDNetVariablesAsTClient)
{
	EXPECT_FALSE(IsTClientConfigVariable("ex_nonexistent_setting"));
	EXPECT_FALSE(IsTClientConfigVariable("cl_show_perf"));
	EXPECT_FALSE(IsTClientConfigVariable(""));
}
