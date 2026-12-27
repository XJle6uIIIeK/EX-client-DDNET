#include <game/client/ExUi/ExTextSwap.h>

#include <gtest/gtest.h>

TEST(ExTextSwap, FirstCallSnapsToCurrentText)
{
	ex_text_swap::SState State;
	EXPECT_FALSE(State.Update(1, "first"));
	EXPECT_EQ(State.m_CurrentText, "first");
	EXPECT_FALSE(State.m_Animating);
	EXPECT_TRUE(State.m_PreviousText.empty());
}

TEST(ExTextSwap, ContentChangeKeepsPreviousTextForCrossfade)
{
	ex_text_swap::SState State;
	State.Update(1, "gay");
	EXPECT_TRUE(State.Update(2, "DYL"));
	EXPECT_EQ(State.m_PreviousText, "gay");
	EXPECT_EQ(State.m_CurrentText, "DYL");
	EXPECT_TRUE(State.m_Animating);
	EXPECT_TRUE(State.m_PendingRestart);
}

TEST(ExTextSwap, SameContentEditsInPlaceWithoutTransition)
{
	ex_text_swap::SState State;
	State.Update(7, "abc");
	State.m_Animating = false;
	EXPECT_FALSE(State.Update(7, "abcd"));
	EXPECT_EQ(State.m_CurrentText, "abcd");
	EXPECT_FALSE(State.m_Animating);
	EXPECT_TRUE(State.m_PreviousText.empty());
}

TEST(ExTextSwap, SwitchingToIdenticalTextDoesNotAnimate)
{
	ex_text_swap::SState State;
	State.Update(1, "same");
	EXPECT_FALSE(State.Update(2, "same"));
	EXPECT_FALSE(State.m_Animating);
	EXPECT_TRUE(State.m_PreviousText.empty());
}

TEST(ExTextSwap, ResetClearsEverything)
{
	ex_text_swap::SState State;
	State.Update(1, "old");
	State.Update(2, "new");
	State.Reset();
	EXPECT_FALSE(State.m_Initialized);
	EXPECT_FALSE(State.m_Animating);
	EXPECT_EQ(State.m_ContentId, 0u);
	EXPECT_TRUE(State.m_CurrentText.empty());
	EXPECT_TRUE(State.m_PreviousText.empty());
}

TEST(ExTextSwap, SlideOffsetsMoveInOppositeDirections)
{
	ex_text_swap::SBinding Binding;
	Binding.m_Active = true;
	Binding.m_Progress = 0.5f;
	EXPECT_LT(ex_text_swap::FromOffsetY(Binding), 0.0f);
	EXPECT_GT(ex_text_swap::ToOffsetY(Binding), 0.0f);

	Binding.m_Progress = 0.0f;
	EXPECT_FLOAT_EQ(ex_text_swap::FromOffsetY(Binding), 0.0f);
	EXPECT_FLOAT_EQ(ex_text_swap::ToOffsetY(Binding), ex_text_swap::SlideDistance());

	Binding.m_Progress = 1.0f;
	EXPECT_FLOAT_EQ(ex_text_swap::FromOffsetY(Binding), -ex_text_swap::SlideDistance());
	EXPECT_FLOAT_EQ(ex_text_swap::ToOffsetY(Binding), 0.0f);
}
