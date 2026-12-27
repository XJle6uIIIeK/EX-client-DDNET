#include <game/client/components/exclient/collision_position.h>
#include <game/collision.h>

#include <gtest/gtest.h>

#include <cmath>
#include <limits>

TEST(CollisionLineDomain, AcceptsOrdinaryOffMapAndStationaryLines)
{
	EXPECT_TRUE(ExCollision::CanQueryLine(vec2(0, 0), vec2(100, -200)));
	EXPECT_TRUE(ExCollision::CanQueryLine(vec2(-100000, 100000), vec2(-99000, 101000)));
	EXPECT_TRUE(ExCollision::CanQueryLine(vec2(-2147483648.0f, 0), vec2(-2147483648.0f, 0)));
}

TEST(CollisionLineDomain, RejectsNonfiniteAndUnrepresentableEndpoints)
{
	const float Infinity = std::numeric_limits<float>::infinity();
	const float Nan = std::numeric_limits<float>::quiet_NaN();
	for(const vec2 Invalid : {vec2(Infinity, 0), vec2(0, -Infinity), vec2(Nan, 0), vec2(0, Nan), vec2(2147483648.0f, 0)})
	{
		EXPECT_FALSE(ExCollision::CanQueryLine(Invalid, vec2(0, 0)));
		EXPECT_FALSE(ExCollision::CanQueryLine(vec2(0, 0), Invalid));
	}
}

TEST(CollisionLineDomain, RejectsUnrepresentableStepCountWithValidEndpoints)
{
	const vec2 From(-1073741824.0f, 0), To(1073741824.0f, 0);
	ASSERT_TRUE(ExCollision::CanRoundPosition(From));
	ASSERT_TRUE(ExCollision::CanRoundPosition(To));
	EXPECT_FALSE(ExCollision::CanQueryLine(From, To));
}

TEST(CollisionLineDomain, AcceptsRepresentableLargeCountWithoutTraversingIt)
{
	// 此处仅调用常数时间的数值检查，不执行碰撞步进，也不证明帧预算。
	EXPECT_TRUE(ExCollision::CanQueryLine(vec2(0, 0), vec2(std::nextafter(2147483648.0f, 0.0f), 0)));
}

TEST(CollisionLineDomain, RejectsRoundedMixEndpointEvenWhenBothInputsAreValid)
{
	const vec2 From(192.0f, 0), To(std::nextafter(2147483648.0f, 0.0f), 0);
	ASSERT_TRUE(ExCollision::CanRoundPosition(From));
	ASSERT_TRUE(ExCollision::CanRoundPosition(To));
	ASSERT_FALSE(ExCollision::CanRoundPosition(mix(From, To, 1.0f)));
	EXPECT_FALSE(ExCollision::CanQueryLine(From, To));
}

TEST(CollisionLineDomain, DecodedMaximumPositionRejectsHookQueriesBeforeTraversal)
{
	const vec2 Origin(static_cast<float>(std::numeric_limits<int>::max()), 0);
	EXPECT_FALSE(ExCollision::CanQueryHookLine(Origin, Origin + vec2(80, 0)));
	EXPECT_FALSE(ExCollision::CanQueryHookLine(Origin, Origin + vec2(-380, 0)));
}

TEST(CollisionLineDomain, NormalHookFireStepCanLeaveRepresentablePositionDomain)
{
	const vec2 Start(std::nextafter(2147483648.0f, 0.0f), 0);
	ASSERT_TRUE(ExCollision::CanRoundPosition(Start));
	const vec2 End = Start + vec2(80, 0);
	EXPECT_FALSE(ExCollision::CanQueryHookLine(Start, End));
}

TEST(CollisionLineDomain, HookThroughOffsetRejectsIntegerMinimumWhileOrdinaryLineKeepsIt)
{
	const vec2 Start(-2147483648.0f, 0), End(-2147483520.0f, 0);
	ASSERT_TRUE(ExCollision::CanQueryLine(Start, End));
	EXPECT_FALSE(ExCollision::CanQueryHookLine(Start, End));
	EXPECT_FALSE(ExCollision::CanQueryHookLine(vec2(0, Start.x), vec2(0, End.x)));
}

TEST(CollisionLineDomain, HookThroughOffsetKeepsSafeOffMapAndBoundaryLines)
{
	EXPECT_TRUE(ExCollision::CanQueryHookLine(vec2(-100000, 0), vec2(-99000, 0)));
	EXPECT_TRUE(ExCollision::CanQueryHookLine(vec2(-2147483520.0f, 0), vec2(-2147483392.0f, 0)));
	EXPECT_TRUE(ExCollision::CanQueryHookLine(vec2(2147483520.0f, 0), vec2(2147483264.0f, 0)));
}

TEST(CollisionLineDomain, UnloadedLaserTraceReturnsEndpointWithoutHit)
{
	CCollision Collision;
	const vec2 From(16, 16);
	const vec2 To(80, 16);
	vec2 Hit = From;
	vec2 Before = From;

	EXPECT_EQ(Collision.IntersectNoLaser(From, To, &Hit, &Before), 0);
	EXPECT_EQ(Hit, To);
	EXPECT_EQ(Before, To);
}
