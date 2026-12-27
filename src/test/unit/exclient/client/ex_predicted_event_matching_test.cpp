#include <game/client/prediction/gameworld.h>

#include <gtest/gtest.h>

#include <limits>

namespace
{
	using CEvent = CGameWorld::CPredictedEvent;
	constexpr int MinTick = std::numeric_limits<int>::min();
	constexpr int MaxTick = std::numeric_limits<int>::max();
	CEvent Sound(int Tick) { return CEvent(NETEVENTTYPE_SOUNDWORLD, vec2(10, 20), 1, Tick, 3); }
	CEvent Hammer(int Tick) { return CEvent(NETEVENTTYPE_HAMMERHIT, vec2(10, 20), 1, Tick, 2); }
}

TEST(ExPredictedEventMatching, GeneralConfirmationDoesNotConsumeExtremeOldTick)
{
	std::vector<CEvent> Events{Sound(MinTick)};
	bool Unplayed = false;
	EXPECT_FALSE(ExCheckPredictedEventHandled(Events, Sound(MaxTick), &Unplayed));
	EXPECT_FALSE(Unplayed);
	EXPECT_FALSE(Events[0].m_Handled);
	EXPECT_FALSE(Events[0].m_ServerConfirmed);
}

TEST(ExPredictedEventMatching, GeneralConfirmationRejectsExtremeFutureTick)
{
	std::vector<CEvent> Events{Sound(MaxTick)};
	EXPECT_FALSE(ExCheckPredictedEventHandled(Events, Sound(MinTick)));
	EXPECT_FALSE(Events[0].m_Handled);
}

TEST(ExPredictedEventMatching, GeneralConfirmationKeepsSpatialPriorityBeforeRecency)
{
	auto Near = Sound(100);
	auto Recent = Sound(102);
	Recent.m_Pos.x += 80;
	std::vector<CEvent> Events{Recent, Near};
	EXPECT_TRUE(ExCheckPredictedEventHandled(Events, Sound(103)));
	EXPECT_FALSE(Events[0].m_Handled);
	EXPECT_TRUE(Events[1].m_Handled);
	EXPECT_EQ(Events[1].m_Id, -1);
	EXPECT_EQ(Events[1].m_Tick, 103);
}

TEST(ExPredictedEventMatching, GeneralConfirmationKeepsInclusiveWindowAtBothIntegerEnds)
{
	for(const int ConfirmationTick : {MinTick + 3 * SERVER_TICK_SPEED, MaxTick})
	{
		SCOPED_TRACE(ConfirmationTick);
		std::vector<CEvent> Events{Sound(ConfirmationTick - 3 * SERVER_TICK_SPEED)};
		EXPECT_TRUE(ExCheckPredictedEventHandled(Events, Sound(ConfirmationTick)));
		EXPECT_TRUE(Events[0].m_Handled);
		EXPECT_TRUE(Events[0].m_ServerConfirmed);
		Events = {Sound(ConfirmationTick - 3 * SERVER_TICK_SPEED)};
		if(ConfirmationTick < MaxTick)
			EXPECT_FALSE(ExCheckPredictedEventHandled(Events, Sound(ConfirmationTick + 1)));
	}
}

TEST(ExPredictedEventMatching, ConfirmedBarrierStillExpiresAfterOneTickNearUpperBoundary)
{
	auto Existing = Sound(MaxTick - 2);
	Existing.m_Handled = true;
	Existing.m_ServerConfirmed = true;
	std::vector<CEvent> Events{Existing};
	EXPECT_TRUE(ExCheckPredictedEventHandled(Events, Sound(MaxTick - 1)));
	EXPECT_FALSE(ExCheckPredictedEventHandled(Events, Sound(MaxTick)));
}

TEST(ExPredictedEventMatching, StrictHammerDoesNotConsumeExtremeOldTick)
{
	std::vector<CEvent> Events{Hammer(MinTick)};
	EXPECT_FALSE(ExCheckPredictedHammerHitHandled(Events, Hammer(MaxTick)));
	EXPECT_FALSE(Events[0].m_Handled);
	EXPECT_FALSE(Events[0].m_ServerConfirmed);
}

TEST(ExPredictedEventMatching, StrictHammerKeepsInclusiveWindowAndOneTickConfirmationBarrier)
{
	std::vector<CEvent> Events{Hammer(MaxTick - SERVER_TICK_SPEED)};
	bool Unplayed = false;
	EXPECT_TRUE(ExCheckPredictedHammerHitHandled(Events, Hammer(MaxTick), &Unplayed));
	EXPECT_TRUE(Unplayed);
	EXPECT_TRUE(Events[0].m_Handled);
	EXPECT_EQ(Events[0].m_Tick, MaxTick);
	Events = {Hammer(MinTick)};
	EXPECT_FALSE(ExCheckPredictedHammerHitHandled(Events, Hammer(MinTick + SERVER_TICK_SPEED + 1)));
	Events = {Hammer(MaxTick - 2)};
	Events[0].m_ServerConfirmed = true;
	EXPECT_FALSE(ExCheckPredictedHammerHitHandled(Events, Hammer(MaxTick)));
}

TEST(ExPredictedEventMatching, LooseHammerRejectsExtremeOldTickAndAcceptsRecentCandidate)
{
	std::vector<CEvent> Events{Hammer(MinTick), Hammer(MaxTick - 1)};
	EXPECT_TRUE(ExCheckPredictedHammerHitHandledLoose(Events, 1, vec2(10, 20), MaxTick));
	EXPECT_FALSE(Events[0].m_ServerConfirmed);
	EXPECT_TRUE(Events[1].m_ServerConfirmed);
	Events = {Hammer(MaxTick)};
	EXPECT_FALSE(ExCheckPredictedHammerHitHandledLoose(Events, 1, vec2(10, 20), MinTick));
}

TEST(ExPredictedEventMatching, GeneralCreationDoesNotReuseExtremeOldConfirmation)
{
	auto Existing = Sound(MinTick);
	Existing.m_Handled = true;
	Existing.m_ServerConfirmed = true;
	EXPECT_FALSE(ExPredictedEventMatchesForCreation(Existing, Sound(MaxTick)));
	EXPECT_FALSE(ExPredictedEventMatchesForCreation(Sound(MaxTick), Sound(MinTick)));
}

TEST(ExPredictedEventMatching, GeneralCreationKeepsCorrectedSoundIdentityAndShortBarrier)
{
	auto Existing = Sound(MaxTick - 1);
	auto Corrected = Existing;
	Corrected.m_Pos = vec2(1000, 2000);
	EXPECT_TRUE(ExPredictedEventMatchesForCreation(Existing, Corrected));
	Existing.m_Id = -1;
	Existing.m_ServerConfirmed = true;
	EXPECT_TRUE(ExPredictedEventMatchesForCreation(Existing, Sound(MaxTick)));
	EXPECT_FALSE(ExPredictedEventMatchesForCreation(Existing, Sound(MaxTick - 2)));
}

TEST(ExPredictedEventMatching, HammerCreationKeepsAttackerTargetTickIdentityAcrossPositionCorrection)
{
	auto Existing = Hammer(100);
	auto Corrected = Existing;
	Corrected.m_Pos = vec2(500, 600);
	EXPECT_TRUE(ExPredictedHammerHitMatchesForCreation(Existing, Corrected));
	Corrected.m_ExtraInfo = 3;
	EXPECT_FALSE(ExPredictedHammerHitMatchesForCreation(Existing, Corrected));
	Corrected = Existing;
	Corrected.m_Id = 2;
	EXPECT_FALSE(ExPredictedHammerHitMatchesForCreation(Existing, Corrected));
}

TEST(ExPredictedEventMatching, HammerCreationHandledBarrierRemainsOneTickAndPositionBound)
{
	auto Existing = Hammer(MaxTick - 2);
	EXPECT_FALSE(ExPredictedHammerHitMatchesForCreation(Existing, Hammer(MaxTick - 1)));
	Existing.m_Handled = true;
	EXPECT_TRUE(ExPredictedHammerHitMatchesForCreation(Existing, Hammer(MaxTick - 1)));
	EXPECT_FALSE(ExPredictedHammerHitMatchesForCreation(Existing, Hammer(MaxTick)));
	auto Moved = Hammer(MaxTick - 1);
	Moved.m_Pos.x += 1;
	EXPECT_FALSE(ExPredictedHammerHitMatchesForCreation(Existing, Moved));
}

TEST(ExPredictedEventMatching, HammerCreationRejectsExtremeTickAndInvalidPositionWithoutChangingEvents)
{
	auto Existing = Hammer(MinTick);
	Existing.m_Handled = true;
	EXPECT_FALSE(ExPredictedHammerHitMatchesForCreation(Existing, Hammer(MaxTick)));
	auto Invalid = Existing;
	Invalid.m_Pos.x = std::numeric_limits<float>::infinity();
	EXPECT_FALSE(ExPredictedHammerHitMatchesForCreation(Existing, Invalid));
	EXPECT_EQ(Existing.m_Tick, MinTick);
	EXPECT_FALSE(Existing.m_ServerConfirmed);
}
