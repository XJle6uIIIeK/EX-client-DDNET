#include <game/client/components/exclient/cursor_rotation.h>

#include <gtest/gtest.h>

#include <cmath>

TEST(ExCursorRotation, ZeroSpeedKeepsCursorStatic)
{
	EXPECT_FLOAT_EQ(ExCursorRotationRadians(0, 0.0f), 0.0f);
	EXPECT_FLOAT_EQ(ExCursorRotationRadians(0, 1234.5f), 0.0f);
}

TEST(ExCursorRotation, AngleFollowsSpeedInDegreesPerSecond)
{
	EXPECT_FLOAT_EQ(ExCursorRotationRadians(90, 1.0f), pi / 2.0f);
	EXPECT_FLOAT_EQ(ExCursorRotationRadians(180, 0.5f), pi / 2.0f);
	EXPECT_NEAR(ExCursorRotationRadians(45, 8.0f), 0.0f, 1e-5f);
}

TEST(ExCursorRotation, AngleWrapsPerTurnInsteadOfGrowing)
{
	// 90 度/秒转满四圈回到 0，不会把角度累加到 4π 之外的量级。
	EXPECT_NEAR(ExCursorRotationRadians(90, 4.0f), 0.0f, 1e-5f);
	EXPECT_NEAR(ExCursorRotationRadians(90, 4.25f), pi / 8.0f, 1e-5f);
	// 长时间运行（1 小时）仍然只落在 0..2π 内。
	const float Angle = ExCursorRotationRadians(720, 3600.0f);
	EXPECT_GE(Angle, 0.0f);
	EXPECT_LT(Angle, pi * 2.0f);
}

TEST(ExCursorRotation, NegativeSpeedRotatesBackwards)
{
	const float Reverse = ExCursorRotationRadians(-90, 1.0f);
	EXPECT_FLOAT_EQ(Reverse, -pi / 2.0f);
	const float Wrapped = ExCursorRotationRadians(-45, 8.0f);
	EXPECT_NEAR(Wrapped, 0.0f, 1e-5f);
}
