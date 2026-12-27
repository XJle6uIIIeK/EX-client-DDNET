#include <game/client/components/exclient/nameplate_coordinates.h>

#include <gtest/gtest.h>

#include <array>

TEST(ExNameplateCoordinates, NormalValuesKeepTheExistingFloatRounding)
{
	struct SCase
	{
		float m_Tiles;
		int64_t m_Expected;
	};
	const std::array<SCase, 8> aCases{{{0.0f, 0}, {0.004f, 0}, {0.005f, 1}, {-0.005f, -1},
		{12.345f, 1235}, {-12.345f, -1235}, {83886.09f, 8388610}, {-83886.09f, -8388610}}};
	for(const auto &Case : aCases)
	{
		SCOPED_TRACE(Case.m_Tiles);
		const auto Result = ExNameplateCentitiles(Case.m_Tiles);
		ASSERT_TRUE(Result.has_value());
		EXPECT_EQ(*Result, Case.m_Expected);
	}
}

TEST(ExNameplateCoordinates, DisplayUsesTheExistingNormalizedFloatValue)
{
	const auto Positive = ExNameplateDisplayCoordinate(12.345f);
	const auto Negative = ExNameplateDisplayCoordinate(-12.345f);
	ASSERT_TRUE(Positive);
	ASSERT_TRUE(Negative);
	EXPECT_FLOAT_EQ(*Positive, 12.35f);
	EXPECT_FLOAT_EQ(*Negative, -12.35f);
}

TEST(ExNameplateCoordinates, CoordinatesBeyondTheOldIntRangeRemainRepresentable)
{
	const auto Positive = ExNameplateCentitiles(67108864.0f);
	const auto Negative = ExNameplateCentitiles(-67108864.0f);
	ASSERT_TRUE(Positive);
	ASSERT_TRUE(Negative);
	EXPECT_EQ(*Positive, INT64_C(6710886400));
	EXPECT_EQ(*Negative, -INT64_C(6710886400));
}

TEST(ExNameplateCoordinates, NonFiniteCoordinatesHaveNoIntegerResult)
{
	EXPECT_FALSE(ExNameplateCentitiles(std::numeric_limits<float>::quiet_NaN()));
	EXPECT_FALSE(ExNameplateCentitiles(std::numeric_limits<float>::infinity()));
	EXPECT_FALSE(ExNameplateCentitiles(-std::numeric_limits<float>::infinity()));
}

TEST(ExNameplateCoordinates, FiniteValuesOutsideInt64AreRejectedBeforeConversion)
{
	EXPECT_FALSE(ExNameplateCentitiles(std::numeric_limits<float>::max()));
	EXPECT_FALSE(ExNameplateCentitiles(-std::numeric_limits<float>::max()));
	EXPECT_FALSE(ExNameplateCentitiles(1.0e18f));
}

TEST(ExNameplateCoordinates, Int64BoundaryIsInclusiveOnlyAtItsNegativeEnd)
{
	const float BoundaryTiles = 0x1p63f / 100.0f;
	EXPECT_FALSE(ExNameplateCentitiles(BoundaryTiles));
	EXPECT_TRUE(ExNameplateCentitiles(std::nextafter(BoundaryTiles, 0.0f)));
	const auto Minimum = ExNameplateCentitiles(-BoundaryTiles);
	ASSERT_TRUE(Minimum);
	EXPECT_EQ(*Minimum, std::numeric_limits<int64_t>::min());
	EXPECT_FALSE(ExNameplateCentitiles(std::nextafter(-BoundaryTiles, -std::numeric_limits<float>::infinity())));
}

TEST(ExNameplateCoordinates, InvalidCoordinatesDoNotProduceADisplayValue)
{
	EXPECT_FALSE(ExNameplateDisplayCoordinate(std::numeric_limits<float>::quiet_NaN()));
	EXPECT_FALSE(ExNameplateDisplayCoordinate(std::numeric_limits<float>::max()));
}

TEST(ExNameplateCoordinates, DistanceCanExceedTheEntireSignedIntRange)
{
	EXPECT_EQ(ExNameplateCoordinateDistance(INT64_C(2147483647), -INT64_C(2147483648)), UINT64_C(4294967295));
	EXPECT_EQ(ExNameplateCoordinateDistance(-INT64_C(2147483648), INT64_C(2147483647)), UINT64_C(4294967295));
}

TEST(ExNameplateCoordinates, DistanceIsDefinedAcrossTheFullSignedInt64Domain)
{
	const int64_t Low = std::numeric_limits<int64_t>::min(), High = std::numeric_limits<int64_t>::max();
	EXPECT_EQ(ExNameplateCoordinateDistance(Low, High), std::numeric_limits<uint64_t>::max());
	EXPECT_EQ(ExNameplateCoordinateDistance(High, Low), std::numeric_limits<uint64_t>::max());
	EXPECT_EQ(ExNameplateCoordinateDistance(Low, 0), UINT64_C(9223372036854775808));
}

TEST(ExNameplateCoordinates, OrdinaryAlignmentDistancesRemainSymmetric)
{
	EXPECT_EQ(ExNameplateCoordinateDistance(-1, 2), 3u);
	EXPECT_EQ(ExNameplateCoordinateDistance(2, -1), 3u);
	EXPECT_EQ(ExNameplateCoordinateDistance(-1, -1), 0u);
}
