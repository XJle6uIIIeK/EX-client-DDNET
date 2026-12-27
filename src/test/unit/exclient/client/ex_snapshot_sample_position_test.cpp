#include <game/client/components/exclient/collision_position.h>

#include <gtest/gtest.h>

#include <limits>

TEST(ExSnapshotSamplePosition, NormalGroundProbeKeepsTheIntegerOffset)
{
	const auto Position = ExCollision::OffsetSnapshotPosition(ivec2(100, 200), ivec2(0, 16));
	ASSERT_TRUE(Position);
	EXPECT_EQ(*Position, vec2(100, 216));
}

TEST(ExSnapshotSamplePosition, WideAdditionPreservesIntegerQuantizationBeforeFloatConversion)
{
	const auto Position = ExCollision::OffsetSnapshotPosition(ivec2(-100, 536870929), ivec2(0, 16));
	ASSERT_TRUE(Position);
	EXPECT_EQ(*Position, vec2(-100, 536870976.0f));
}

TEST(ExSnapshotSamplePosition, PositiveIntegerOverflowDoesNotProduceASample)
{
	const int Max = std::numeric_limits<int>::max();
	EXPECT_FALSE(ExCollision::OffsetSnapshotPosition(ivec2(0, Max), ivec2(0, 16)));
	EXPECT_FALSE(ExCollision::OffsetSnapshotPosition(ivec2(Max, 0), ivec2(1, 0)));
}

TEST(ExSnapshotSamplePosition, NegativeIntegerOverflowDoesNotProduceASample)
{
	const int Min = std::numeric_limits<int>::min();
	EXPECT_FALSE(ExCollision::OffsetSnapshotPosition(ivec2(0, Min), ivec2(0, -1)));
	EXPECT_FALSE(ExCollision::OffsetSnapshotPosition(ivec2(Min, 0), ivec2(-1, 0)));
}

TEST(ExSnapshotSamplePosition, IntegerValuesThatRoundUpToTheUnsafeFloatUpperBoundAreRejected)
{
	const int Max = std::numeric_limits<int>::max();
	EXPECT_FALSE(ExCollision::OffsetSnapshotPosition(ivec2(Max, 0), ivec2(0, 0)));
	EXPECT_FALSE(ExCollision::OffsetSnapshotPosition(ivec2(0, Max - 16), ivec2(0, 16)));
}

TEST(ExSnapshotSamplePosition, RepresentableFloatBoundariesRemainAvailable)
{
	const auto Upper = ExCollision::OffsetSnapshotPosition(ivec2(0, 2147483520), ivec2(0, 16));
	ASSERT_TRUE(Upper);
	EXPECT_EQ(*Upper, vec2(0, 2147483520.0f));
	const auto Lower = ExCollision::OffsetSnapshotPosition(ivec2(std::numeric_limits<int>::min(), 0), ivec2(0, 16));
	ASSERT_TRUE(Lower);
	EXPECT_EQ(*Lower, vec2(static_cast<float>(std::numeric_limits<int>::min()), 16));
}
