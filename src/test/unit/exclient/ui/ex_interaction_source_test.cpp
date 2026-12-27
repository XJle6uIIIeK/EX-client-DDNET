#include <game/client/ExUi/ExPopupSource.h>

#include <gtest/gtest.h>

TEST(ExInteractionSource, AStillVisibleCardKeepsItsInteractionAlive)
{
	int Deck = 0;
	CExUiInteractionSource Source;
	Source.Assign(&Deck, "ex:translate", 10);
	const char aEquivalentId[] = "ex:translate";
	Source.Refresh(&Deck, aEquivalentId, 11);
	EXPECT_FALSE(Source.Expired(11, false));
	EXPECT_TRUE(Source.Expired(12, false));
}

TEST(ExInteractionSource, FilteringOutACardExpiresItsInteractionDespiteOtherCards)
{
	int Deck = 0;
	CExUiInteractionSource Source;
	Source.Assign(&Deck, "ex:translate", 10);
	Source.Refresh(&Deck, "ex:ime", 11);
	EXPECT_TRUE(Source.Expired(11, false));
}

TEST(ExInteractionSource, OpeningTheSameCardInAnotherPageDoesNotKeepTheOldPopup)
{
	int OriginalPage = 0;
	int SearchPage = 0;
	CExUiInteractionSource Source;
	Source.Assign(&OriginalPage, "ex:translate", 10);
	Source.Refresh(&SearchPage, "ex:translate", 11);
	EXPECT_TRUE(Source.Expired(11, false));
	EXPECT_FALSE(Source.Matches(&SearchPage, "ex:translate"));
}

TEST(ExInteractionSource, UpdateBeforeRenderingAllowsOnlyThePreviousUiFrame)
{
	int Deck = 0;
	CExUiInteractionSource Source;
	Source.Assign(&Deck, "ex:translate", 10);
	EXPECT_FALSE(Source.Expired(11, true));
	EXPECT_TRUE(Source.Expired(12, true));
}

TEST(ExInteractionSource, ReopeningCanAssignANewSourceWithoutKeepingTheOldOne)
{
	int Deck = 0;
	CExUiInteractionSource Source;
	Source.Assign(&Deck, "ex:translate", 10);
	Source.Assign(&Deck, "ex:ime", 11);
	Source.Refresh(&Deck, "ex:translate", 12);
	EXPECT_TRUE(Source.Matches(&Deck, "ex:ime"));
	EXPECT_TRUE(Source.Expired(12, false));
}

TEST(ExInteractionSource, InputsOutsideCardsDoNotRequireCardRefresh)
{
	CExUiInteractionSource Source;
	Source.Assign(nullptr, nullptr, 10);
	EXPECT_FALSE(Source.Expired(12, false));
	EXPECT_FALSE(Source.Matches(nullptr, "ex:translate"));
}
