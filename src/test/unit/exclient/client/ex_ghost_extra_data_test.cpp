#include <game/client/components/exclient/ghost_extra_data.h>

#include <gtest/gtest.h>

TEST(ExGhostExtraData, LegacyDirectionsRemainReadable)
{
	EXPECT_EQ(ExDecodeGhostDirection(-1), -1);
	EXPECT_EQ(ExDecodeGhostDirection(0), 0);
	EXPECT_EQ(ExDecodeGhostDirection(1), 1);
	EXPECT_EQ(ExDecodeGhostStrongWeak(-1), -1);
	EXPECT_EQ(ExDecodeGhostStrongWeak(0), -1);
	EXPECT_EQ(ExDecodeGhostStrongWeak(1), -1);
}

TEST(ExGhostExtraData, DirectionAndStrongWeakRoundTrip)
{
	for(const int Direction : {-1, 0, 1})
	{
		for(const int StrongWeakId : {0, 7, 63})
		{
			const int Packed = ExEncodeGhostDirection(Direction, StrongWeakId);
			EXPECT_EQ(ExDecodeGhostDirection(Packed), Direction);
			EXPECT_EQ(ExDecodeGhostStrongWeak(Packed), StrongWeakId);
		}
	}
}

TEST(ExGhostExtraData, DirectionPackMasksOutOfRangeValues)
{
	const int Packed = ExEncodeGhostDirection(9, 999);
	EXPECT_EQ(ExDecodeGhostDirection(Packed), 1);
	EXPECT_EQ(ExDecodeGhostStrongWeak(Packed), 254);
}
