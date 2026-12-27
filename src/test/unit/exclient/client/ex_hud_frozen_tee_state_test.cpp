#include <game/client/components/hud_frozen_tee_state.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <string>

TEST(ExHudFrozenTeeState, ConfirmedDeathSuppressesStaleTimedAndDeepFreeze)
{
	SHudFrozenTeeState State;
	EXPECT_TRUE(ExHudTeeIsFrozen(State, 200, false));
	EXPECT_TRUE(ExHudTeeIsFrozen(State, -1, true));

	ExHudMarkTeeDead(State, 100, 105);

	EXPECT_TRUE(State.m_DeathOverride);
	EXPECT_EQ(State.m_DeathBarrierTick, 105);
	EXPECT_FALSE(ExHudTeeIsFrozen(State, 200, false));
	EXPECT_FALSE(ExHudTeeIsFrozen(State, -1, true));
}

TEST(ExHudFrozenTeeState, BufferedPreDeathCharacterCannotRemoveDeathOverride)
{
	SHudFrozenTeeState State;
	ExHudMarkTeeDead(State, 100, 105);

	ExHudObserveTeeCharacterSnapshot(State, true, 104);
	EXPECT_TRUE(State.m_DeathOverride);
	ExHudObserveTeeCharacterSnapshot(State, true, 105);
	EXPECT_TRUE(State.m_DeathOverride);
}

TEST(ExHudFrozenTeeState, NetworkClippingDoesNotPretendTheTeeRespawned)
{
	SHudFrozenTeeState AliveState;
	ExHudObserveTeeCharacterSnapshot(AliveState, false, 200);
	EXPECT_TRUE(ExHudTeeIsFrozen(AliveState, 250, false));

	SHudFrozenTeeState DeadState;
	ExHudMarkTeeDead(DeadState, 100, 105);
	ExHudObserveTeeCharacterSnapshot(DeadState, false, 200);
	EXPECT_TRUE(DeadState.m_DeathOverride);
	EXPECT_FALSE(ExHudTeeIsFrozen(DeadState, 250, false));
}

TEST(ExHudFrozenTeeState, FreshRespawnUsesTheNewFreezeState)
{
	SHudFrozenTeeState State;
	ExHudMarkTeeDead(State, 100, 105);

	ExHudObserveTeeCharacterSnapshot(State, true, 106);

	EXPECT_FALSE(State.m_DeathOverride);
	EXPECT_EQ(State.m_DeathBarrierTick, -1);
	EXPECT_FALSE(ExHudTeeIsFrozen(State, 0, false));
	EXPECT_TRUE(ExHudTeeIsFrozen(State, 200, false));
	EXPECT_TRUE(ExHudTeeIsFrozen(State, -1, true));
}

TEST(ExHudFrozenTeeLayout, EmptyTeamHasNoEditorOrMessageBounds)
{
	const auto Layout = ExHudFrozenTeeLayout(480.0f, 300.0f, 0, 15.0f, 2, false, 0.0f);
	EXPECT_EQ(Layout.Capacity(), 0);
	EXPECT_FLOAT_EQ(Layout.m_Rect.w, 0.0f);
	EXPECT_FLOAT_EQ(Layout.m_Rect.h, 0.0f);
}

TEST(ExHudFrozenTeeLayout, VisibleRowsAndTeeCentersShareTheIslandBoundary)
{
	const auto Layout = ExHudFrozenTeeLayout(480.0f, 300.0f, 15, 15.0f, 2, false, 380.0f);
	ASSERT_EQ(Layout.Capacity(), 12);
	EXPECT_FLOAT_EQ(Layout.m_Rect.x, 384.0f);
	EXPECT_FLOAT_EQ(Layout.m_Rect.w, 90.0f);
	EXPECT_FLOAT_EQ(Layout.m_Rect.h, 33.0f);
	EXPECT_FLOAT_EQ(Layout.TeePosition(0).x, 391.5f);
	EXPECT_FLOAT_EQ(Layout.TeePosition(6).x, Layout.TeePosition(0).x);
	EXPECT_FLOAT_EQ(Layout.TeePosition(6).y - Layout.TeePosition(0).y, 15.0f);
	EXPECT_LT(Layout.TeePosition(11).y, Layout.m_Rect.h);
}

TEST(ExHudFrozenTeeLayout, ShortTeamOnlyOccupiesItsActualCells)
{
	const auto Layout = ExHudFrozenTeeLayout(480.0f, 300.0f, 2, 15.0f, 6, true, 0.0f);
	EXPECT_FLOAT_EQ(Layout.m_Rect.w, 30.0f);
	EXPECT_FLOAT_EQ(Layout.m_Rect.h, 18.0f);
}

TEST(ExHudFrozenTeeLayout, LargeEditorScaleWrapsWithinTheScreen)
{
	for(const float Width : {225.0f, 400.0f, 533.0f, 700.0f})
	{
		SCOPED_TRACE(Width);
		const auto Layout = ExHudFrozenTeeLayout(Width, 300.0f, 64, 20.0f, 6, false, 0.0f, 4.0f);
		ASSERT_GT(Layout.Capacity(), 0);
		EXPECT_LE(Layout.m_Rect.w * 4.0f, Width);
		EXPECT_LE(Layout.m_Rect.h * 4.0f, 300.0f);
		const auto Last = Layout.TeePosition(Layout.Capacity() - 1);
		EXPECT_LT(Last.x, Layout.m_Rect.x + Layout.m_Rect.w);
		EXPECT_LT(Last.y, Layout.m_Rect.h);
	}
}
