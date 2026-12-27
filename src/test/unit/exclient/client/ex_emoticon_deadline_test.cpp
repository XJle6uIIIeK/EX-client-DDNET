#include <game/client/components/emoticon.h>

#include <gtest/gtest.h>

#include <limits>

TEST(ExEmoticonCharge, ReleaseUsesCurrentScaleAndChangingSelectionRestarts)
{
	ExEmoticon::SSelectorCharge Charge;
	EXPECT_FLOAT_EQ(ExEmoticon::ChargeScale(Charge.Update(1, 0, 1000)), 1.0f);
	EXPECT_FLOAT_EQ(ExEmoticon::ChargeScale(Charge.Update(1, 750, 1000)), 1.675f);
	EXPECT_FLOAT_EQ(ExEmoticon::ChargeScale(Charge.Update(1, 1600, 1000)), 2.35f);
	EXPECT_FLOAT_EQ(ExEmoticon::ChargeScale(Charge.Update(2, 1700, 1000)), 1.0f);
	EXPECT_FLOAT_EQ(ExEmoticon::ChargeScale(Charge.Update(-1, 1800, 1000)), 1.0f);
}

TEST(ExLocalBlinkDeadline, StartsInactive)
{
	SExLocalBlinkState Blink;
	EXPECT_FALSE(Blink.IsActive(0));
	EXPECT_FALSE(Blink.IsActive(100));
}

TEST(ExLocalBlinkDeadline, EndsAtExclusiveFourthTick)
{
	SExLocalBlinkState Blink;
	Blink.Trigger(100);
	EXPECT_TRUE(Blink.IsActive(100));
	EXPECT_TRUE(Blink.IsActive(103));
	EXPECT_FALSE(Blink.IsActive(104));
}

TEST(ExLocalBlinkDeadline, RetriggerExtendsDisplay)
{
	SExLocalBlinkState Blink;
	Blink.Trigger(100);
	Blink.Trigger(103);
	EXPECT_TRUE(Blink.IsActive(106));
	EXPECT_FALSE(Blink.IsActive(107));
}

TEST(ExLocalBlinkDeadline, ResetStopsDisplayAndAllowsNextTrigger)
{
	SExLocalBlinkState Blink;
	Blink.Trigger(100);
	Blink.Reset();
	EXPECT_FALSE(Blink.IsActive(101));
	Blink.Trigger(102);
	EXPECT_TRUE(Blink.IsActive(105));
	EXPECT_FALSE(Blink.IsActive(106));
}

TEST(ExLocalBlinkDeadline, NegativeCurrentTickNeverDisplays)
{
	SExLocalBlinkState Blink;
	Blink.Trigger(100);
	EXPECT_FALSE(Blink.IsActive(-1));
}

TEST(ExLocalBlinkDeadline, DeadlineBeyondIntMaximumKeepsDisplayActive)
{
	SExLocalBlinkState Blink;
	constexpr int LastTick = std::numeric_limits<int>::max();
	Blink.Trigger(LastTick - 2);
	EXPECT_TRUE(Blink.IsActive(LastTick - 2));
	EXPECT_TRUE(Blink.IsActive(LastTick));
}

TEST(ExLocalBlinkDeadline, TriggerAtLastIntTickCanBeReset)
{
	SExLocalBlinkState Blink;
	constexpr int LastTick = std::numeric_limits<int>::max();
	Blink.Trigger(LastTick);
	EXPECT_TRUE(Blink.IsActive(LastTick));
	Blink.Reset();
	EXPECT_FALSE(Blink.IsActive(LastTick));
}

TEST(ExSuperHeadDeadline, RetainsTwoSecondDuration)
{
	EXPECT_EQ(ExEmoticon::SuperHeadExpireTick(100, 50), int64_t{200});
}

TEST(ExSuperHeadDeadline, DeadlineBeyondIntMaximumRemainsRepresentable)
{
	constexpr int LastTick = std::numeric_limits<int>::max();
	EXPECT_EQ(ExEmoticon::SuperHeadExpireTick(LastTick, 50), int64_t{2147483747});
	EXPECT_EQ(ExEmoticon::SuperHeadExpireTick(LastTick - 99, 50), int64_t{2147483648});
}
