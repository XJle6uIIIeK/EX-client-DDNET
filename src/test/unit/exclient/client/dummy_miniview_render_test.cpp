#include <game/client/components/exclient/dummy_miniview_render.h>

#include <gtest/gtest.h>

TEST(ExDummyMiniViewTargetSize, FirstViewAllocatesEnoughCapacity)
{
	const auto Size = ResolveExDummyMiniViewTargetSize(420, 235, 0, 0, 1920, 1080);
	EXPECT_EQ(Size.m_W, 448);
	EXPECT_EQ(Size.m_H, 256);
}

TEST(ExDummyMiniViewTargetSize, ResizeWithinCapacityReusesTarget)
{
	const auto Size = ResolveExDummyMiniViewTargetSize(440, 250, 448, 256, 1920, 1080);
	EXPECT_EQ(Size.m_W, 448);
	EXPECT_EQ(Size.m_H, 256);
}

TEST(ExDummyMiniViewTargetSize, ShrinkingKeepsExistingCapacity)
{
	const auto Size = ResolveExDummyMiniViewTargetSize(210, 118, 448, 256, 1920, 1080);
	EXPECT_EQ(Size.m_W, 448);
	EXPECT_EQ(Size.m_H, 256);
}

TEST(ExDummyMiniViewTargetSize, GrowingOneAxisPreservesOtherAxisCapacity)
{
	const auto Size = ResolveExDummyMiniViewTargetSize(450, 120, 448, 256, 1920, 1080);
	EXPECT_EQ(Size.m_W, 512);
	EXPECT_EQ(Size.m_H, 256);
}

TEST(ExDummyMiniViewTargetSize, FirstAllocationIsLimitedToScreen)
{
	const auto Size = ResolveExDummyMiniViewTargetSize(900, 600, 0, 0, 850, 570);
	EXPECT_EQ(Size.m_W, 850);
	EXPECT_EQ(Size.m_H, 570);
}

TEST(ExDummyMiniViewTargetSize, SmallerScreenDoesNotForceTargetDestruction)
{
	const auto Size = ResolveExDummyMiniViewTargetSize(300, 200, 448, 256, 320, 240);
	EXPECT_EQ(Size.m_W, 448);
	EXPECT_EQ(Size.m_H, 256);
}

TEST(ExDummyMiniViewTargetSize, MinimizedOrEmptyViewDoesNotAllocate)
{
	EXPECT_EQ(ResolveExDummyMiniViewTargetSize(420, 235, 0, 0, 1920, 0).m_W, 0);
	EXPECT_EQ(ResolveExDummyMiniViewTargetSize(0, 235, 0, 0, 1920, 1080).m_W, 0);
}
