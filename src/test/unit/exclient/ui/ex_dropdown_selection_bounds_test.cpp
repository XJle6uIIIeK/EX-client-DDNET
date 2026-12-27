#include <game/client/ExUi/ExDropdown.h>

#include <gtest/gtest.h>

#include <limits>

TEST(ExDropdownSelectionBounds, UpAtIndexOneWithMaximumCountSelectsZero)
{
	SExDropdownInput Input;
	Input.m_KeyUp = true;
	int ActiveIndex = 1;
	const auto Result = ExUpdateDropdownPopupSelection(Input, std::numeric_limits<int>::max(), true, ActiveIndex);
	EXPECT_EQ(ActiveIndex, 0);
	EXPECT_FALSE(Result.m_Closed);
	EXPECT_FALSE(Result.m_Selected);
}

TEST(ExDropdownSelectionBounds, UpNearTheEndOfMaximumCountStaysInRange)
{
	SExDropdownInput Input;
	Input.m_KeyUp = true;
	int ActiveIndex = std::numeric_limits<int>::max() - 2;
	ExUpdateDropdownPopupSelection(Input, std::numeric_limits<int>::max(), true, ActiveIndex);
	EXPECT_EQ(ActiveIndex, std::numeric_limits<int>::max() - 3);
}

TEST(ExDropdownSelectionBounds, UpAtZeroWrapsToTheLastItemOfMaximumCount)
{
	SExDropdownInput Input;
	Input.m_KeyUp = true;
	int ActiveIndex = 0;
	ExUpdateDropdownPopupSelection(Input, std::numeric_limits<int>::max(), true, ActiveIndex);
	EXPECT_EQ(ActiveIndex, std::numeric_limits<int>::max() - 1);
}

TEST(ExDropdownSelectionBounds, DownAtTheLastItemOfMaximumCountWrapsToZero)
{
	SExDropdownInput Input;
	Input.m_KeyDown = true;
	int ActiveIndex = std::numeric_limits<int>::max() - 1;
	ExUpdateDropdownPopupSelection(Input, std::numeric_limits<int>::max(), true, ActiveIndex);
	EXPECT_EQ(ActiveIndex, 0);
}

TEST(ExDropdownSelectionBounds, BothDirectionKeysKeepTheExistingUpThenDownOrder)
{
	SExDropdownInput Input;
	Input.m_KeyUp = Input.m_KeyDown = true;
	int ActiveIndex = std::numeric_limits<int>::max() - 2;
	ExUpdateDropdownPopupSelection(Input, std::numeric_limits<int>::max(), true, ActiveIndex);
	EXPECT_EQ(ActiveIndex, std::numeric_limits<int>::max() - 2);
}

TEST(ExDropdownSelectionBounds, SingleItemNavigationRemainsAtZero)
{
	SExDropdownInput Input;
	Input.m_KeyUp = Input.m_KeyDown = true;
	int ActiveIndex = 0;
	ExUpdateDropdownPopupSelection(Input, 1, true, ActiveIndex);
	EXPECT_EQ(ActiveIndex, 0);
}

TEST(ExDropdownSelectionBounds, EnterUsesActiveItemWhenMouseIndexIsOutOfRange)
{
	SExDropdownInput Input;
	Input.m_KeyEnter = true;
	Input.m_MouseSelectPressed = true;
	Input.m_HoveredIndex = 3;
	int ActiveIndex = 1;
	const auto Result = ExUpdateDropdownPopupSelection(Input, 3, true, ActiveIndex);
	EXPECT_TRUE(Result.m_Selected);
	EXPECT_EQ(Result.m_SelectedIndex, 1);
	EXPECT_TRUE(Result.m_Closed);
}
