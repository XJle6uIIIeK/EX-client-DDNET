#include <game/client/components/exclient/spectator_selection.h>

#include <gtest/gtest.h>

#include <limits>

TEST(ExClosestSpectator, EmptySelectionHasNoPlayer)
{
	ExSpectatorSelection::CClosest Closest(vec2(0.0f, 0.0f));
	EXPECT_EQ(Closest.SelectedId(), -1);
}

TEST(ExClosestSpectator, ChoosesNearestEuclideanPosition)
{
	ExSpectatorSelection::CClosest Closest(vec2(10.0f, 20.0f));
	Closest.Consider(3, vec2(13.0f, 24.0f));
	Closest.Consider(4, vec2(10.0f, 24.0f));
	EXPECT_EQ(Closest.SelectedId(), 4);
}

TEST(ExClosestSpectator, FractionalDistancesAreNotTruncatedToSameInteger)
{
	ExSpectatorSelection::CClosest Closest(vec2(0.0f, 0.0f));
	Closest.Consider(1, vec2(10.9f, 0.0f));
	Closest.Consider(2, vec2(10.1f, 0.0f));
	EXPECT_EQ(Closest.SelectedId(), 2);
}

TEST(ExClosestSpectator, EqualDistanceKeepsFirstCandidate)
{
	ExSpectatorSelection::CClosest Closest(vec2(0.0f, 0.0f));
	Closest.Consider(8, vec2(3.0f, 4.0f));
	Closest.Consider(2, vec2(-3.0f, -4.0f));
	EXPECT_EQ(Closest.SelectedId(), 8);
}

TEST(ExClosestSpectator, DistancesAboveIntMaximumStayOrdered)
{
	ExSpectatorSelection::CClosest Closest(vec2(0.0f, 0.0f));
	Closest.Consider(1, vec2(4000000000.0f, 0.0f));
	Closest.Consider(2, vec2(3000000000.0f, 0.0f));
	EXPECT_EQ(Closest.SelectedId(), 2);
}

TEST(ExClosestSpectator, WidensBeforeOppositeExtremeCoordinatesAreSubtracted)
{
	const float Large = std::numeric_limits<float>::max();
	ExSpectatorSelection::CClosest Closest(vec2(-Large, -Large));
	Closest.Consider(1, vec2(Large, Large));
	Closest.Consider(2, vec2(0.0f, 0.0f));
	EXPECT_EQ(Closest.SelectedId(), 2);
}

TEST(ExClosestSpectator, InvalidCandidateDoesNotPreventLaterValidSelection)
{
	ExSpectatorSelection::CClosest Closest(vec2(0.0f, 0.0f));
	Closest.Consider(1, vec2(std::numeric_limits<float>::quiet_NaN(), 0.0f));
	Closest.Consider(2, vec2(std::numeric_limits<float>::infinity(), 0.0f));
	Closest.Consider(-1, vec2(0.0f, 0.0f));
	EXPECT_EQ(Closest.SelectedId(), -1);
	Closest.Consider(3, vec2(1.0f, 0.0f));
	EXPECT_EQ(Closest.SelectedId(), 3);
}

TEST(ExClosestSpectator, InvalidOriginDoesNotSelectAnArbitraryPlayer)
{
	ExSpectatorSelection::CClosest Closest(vec2(std::numeric_limits<float>::quiet_NaN(), 0.0f));
	Closest.Consider(1, vec2(0.0f, 0.0f));
	EXPECT_EQ(Closest.SelectedId(), -1);
}

TEST(ExSpectatorRetarget, SelectedCurrentPlayerKeepsTarget)
{
	const bool aSelected[] = {true, false, true};
	EXPECT_FALSE(ExSpectatorSelection::NeedsRetarget(aSelected, 0));
	EXPECT_FALSE(ExSpectatorSelection::NeedsRetarget(aSelected, 2));
}

TEST(ExSpectatorRetarget, DeselectedCurrentPlayerRequestsNewTarget)
{
	const bool aSelected[] = {true, false, true};
	EXPECT_TRUE(ExSpectatorSelection::NeedsRetarget(aSelected, 1));
}

TEST(ExSpectatorRetarget, SentinelsAndOutOfRangeIdsRequestNewTarget)
{
	const bool aSelected[] = {true, true};
	for(int Id : {-1, -2, std::numeric_limits<int>::min(), 2, std::numeric_limits<int>::max()})
	{
		SCOPED_TRACE(Id);
		EXPECT_TRUE(ExSpectatorSelection::NeedsRetarget(aSelected, Id));
	}
}

TEST(ExSpectatorRetarget, EmptySelectionHasNoCurrentTarget)
{
	EXPECT_TRUE(ExSpectatorSelection::NeedsRetarget({}, 0));
}
