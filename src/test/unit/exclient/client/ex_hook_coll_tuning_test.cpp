#include <game/client/components/exclient/ex_hook_coll_tuning.h>

#include <gtest/gtest.h>

#include <initializer_list>
#include <limits>

TEST(ExHookCollTuning, PredictedPlayerKeepsOwnTuningEvenWithoutLocalPlayer)
{
	const auto Owner = ExHookCollTuningClient(true, 3, -1);
	ASSERT_TRUE(Owner);
	EXPECT_EQ(*Owner, 3);
}

TEST(ExHookCollTuning, UnpredictedPlayerUsesValidLocalTuning)
{
	const auto Owner = ExHookCollTuningClient(false, 3, 7);
	ASSERT_TRUE(Owner);
	EXPECT_EQ(*Owner, 7);
}

TEST(ExHookCollTuning, MissingLocalPlayerRequestsConnectionFallback)
{
	EXPECT_FALSE(ExHookCollTuningClient(false, 3, -1));
}

TEST(ExHookCollTuning, OutOfRangeSelectedLocalPlayerRequestsConnectionFallback)
{
	for(const int LocalId : {std::numeric_limits<int>::min(), static_cast<int>(MAX_CLIENTS), std::numeric_limits<int>::max()})
	{
		SCOPED_TRACE(LocalId);
		EXPECT_FALSE(ExHookCollTuningClient(false, 3, LocalId));
	}
}

TEST(ExHookCollTuning, FirstAndLastPlayerAreBothValidTuningOwners)
{
	for(const int Id : {0, MAX_CLIENTS - 1})
	{
		SCOPED_TRACE(Id);
		const auto Predicted = ExHookCollTuningClient(true, Id, -1);
		const auto Local = ExHookCollTuningClient(false, 3, Id);
		ASSERT_TRUE(Predicted);
		ASSERT_TRUE(Local);
		EXPECT_EQ(*Predicted, Id);
		EXPECT_EQ(*Local, Id);
	}
}

TEST(ExHookCollTuning, InvalidPredictedOwnerDoesNotReadAnotherPlayersTuning)
{
	for(const int RenderedId : {-1, static_cast<int>(MAX_CLIENTS)})
	{
		SCOPED_TRACE(RenderedId);
		EXPECT_FALSE(ExHookCollTuningClient(true, RenderedId, 7));
	}
}

TEST(ExHookCollAlpha, LocalPlayerUsesOwnOpacity)
{
	EXPECT_EQ(ExHookCollAlphaPercent(true, 40, 90), 40);
}

TEST(ExHookCollAlpha, OtherPlayerUsesOtherOpacity)
{
	EXPECT_EQ(ExHookCollAlphaPercent(false, 40, 90), 90);
}

TEST(ExHookCollAlpha, OpacityIsClampedToConfiguredRange)
{
	EXPECT_EQ(ExHookCollAlphaPercent(true, -20, 0), 0);
	EXPECT_EQ(ExHookCollAlphaPercent(false, 100, 250), 100);
}
