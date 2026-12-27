#include <game/client/components/exclient/practice_cursor.h>

#include <gtest/gtest.h>

TEST(ExPracticeCursor, UnitZoomPreservesTheCursorTarget)
{
	const vec2 Target(1120.0f, 440.0f);
	EXPECT_EQ(ExPracticeCursorWorldPosition(Target, vec2(1000.0f, 500.0f), 1.0f, false), Target);
}

TEST(ExPracticeCursor, ZoomingOutReachesTheWorldPointUnderTheCursor)
{
	// 地图缩小一半后，准心距屏幕中心 (120, -60) 对应世界偏移 (240, -120)。
	EXPECT_EQ(ExPracticeCursorWorldPosition(vec2(1120.0f, 440.0f), vec2(1000.0f, 500.0f), 2.0f, false),
		vec2(1240.0f, 380.0f));
}

TEST(ExPracticeCursor, ZoomingInReachesTheWorldPointUnderTheCursor)
{
	EXPECT_EQ(ExPracticeCursorWorldPosition(vec2(1120.0f, 440.0f), vec2(1000.0f, 500.0f), 0.5f, false),
		vec2(1060.0f, 470.0f));
}

TEST(ExPracticeCursor, OffsetCameraUsesItsRenderedCenter)
{
	// 动态镜头或漂移让镜头偏离角色时，换算仍以实际渲染中心为基准。
	EXPECT_EQ(ExPracticeCursorWorldPosition(vec2(1120.0f, 440.0f), vec2(1070.0f, 530.0f), 2.0f, false),
		vec2(1170.0f, 350.0f));
}

TEST(ExPracticeCursor, CenteredCursorStaysAtTheCameraCenterWhileZoomChanges)
{
	const vec2 Center(1000.0f, 500.0f);
	for(const float Zoom : {0.5f, 1.0f, 2.0f})
	{
		SCOPED_TRACE(Zoom);
		EXPECT_EQ(ExPracticeCursorWorldPosition(Center, Center, Zoom, false), Center);
	}
}

TEST(ExPracticeCursor, FreeviewUsesTheVisibleCenterBeforeCameraSmoothingReachesTheTarget)
{
	const vec2 Center(1000.0f, 500.0f);
	const vec2 MouseTarget(1400.0f, 800.0f);
	for(const float Zoom : {0.5f, 1.0f, 2.0f})
	{
		SCOPED_TRACE(Zoom);
		EXPECT_EQ(ExPracticeCursorWorldPosition(MouseTarget, Center, Zoom, true), Center);
	}
}

TEST(ExPracticeCursor, SpaceFollowsTheViewMode)
{
	EXPECT_EQ(ExPracticeCursorSpaceFor(false, false), EExPracticeCursorSpace::PLAYER);
	EXPECT_EQ(ExPracticeCursorSpaceFor(false, true), EExPracticeCursorSpace::PLAYER);
	EXPECT_EQ(ExPracticeCursorSpaceFor(true, true), EExPracticeCursorSpace::FOLLOW);
	EXPECT_EQ(ExPracticeCursorSpaceFor(true, false), EExPracticeCursorSpace::FREEVIEW);
}

TEST(ExPracticeCursor, FollowSpaceUsesTheSpectatedWorldPosition)
{
	// 跟踪旁观时 m_aTargetPos 以被跟随玩家的世界坐标为基准，镜头是否被动态
	// 镜头或漂移推开都不影响落点。
	const vec2 Target(1120.0f, 440.0f);
	const vec2 SpecPosition(1000.0f, 500.0f);
	const vec2 CameraCenter(1070.0f, 530.0f);
	EXPECT_EQ(ExPracticeCursorWorldPosition(Target, CameraCenter, SpecPosition, 2.0f, EExPracticeCursorSpace::FOLLOW),
		vec2(1240.0f, 380.0f));
}

TEST(ExPracticeCursor, FollowSpaceIgnoresCameraOffsetAtUnitZoom)
{
	const vec2 Target(1120.0f, 440.0f);
	const vec2 SpecPosition(1000.0f, 500.0f);
	EXPECT_EQ(ExPracticeCursorWorldPosition(Target, vec2(1400.0f, 900.0f), SpecPosition, 1.0f, EExPracticeCursorSpace::FOLLOW),
		Target);
}

TEST(ExPracticeCursor, HookIsReleasedOnlyForNonParticipantTargets)
{
	EXPECT_FALSE(ExPracticeHookShouldRelease(-1, 3, 7));
	EXPECT_FALSE(ExPracticeHookShouldRelease(3, 3, 7));
	EXPECT_FALSE(ExPracticeHookShouldRelease(7, 3, 7));
	EXPECT_TRUE(ExPracticeHookShouldRelease(5, 3, 7));
	// 没有分身时 B 为 -1，任何玩家目标都应释放。
	EXPECT_TRUE(ExPracticeHookShouldRelease(5, 3, -1));
	EXPECT_FALSE(ExPracticeHookShouldRelease(3, 3, -1));
}
