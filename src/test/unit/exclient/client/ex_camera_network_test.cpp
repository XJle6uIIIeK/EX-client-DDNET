#include <game/client/components/exclient/camera_network.h>

#include <gtest/gtest.h>

#include <cmath>
#include <limits>

TEST(ExCameraNetworkEncoding, FinitePositiveDimensionsKeepTruncation)
{
	EXPECT_EQ(ExCameraEffects::EncodeNonNegativeInt(0.5f), 0);
	EXPECT_EQ(ExCameraEffects::EncodeNonNegativeInt(1050.75f), 1050);
	EXPECT_EQ(ExCameraEffects::EncodeNonNegativeInt(1500.0f), 1500);
}

TEST(ExCameraNetworkEncoding, LargestRepresentableDimensionBelowIntMaximumRemainsExact)
{
	EXPECT_EQ(ExCameraEffects::EncodeNonNegativeInt(2147483520.0f), 2147483520);
}

TEST(ExCameraNetworkEncoding, DimensionsAtOrAboveIntegerLimitUseTheFieldMaximum)
{
	for(float Value : {2147483648.0f, std::numeric_limits<float>::max(), std::numeric_limits<float>::infinity()})
		EXPECT_EQ(ExCameraEffects::EncodeNonNegativeInt(Value), std::numeric_limits<int>::max());
}

TEST(ExCameraNetworkEncoding, NonPositiveAndNanDimensionsUseZero)
{
	for(float Value : {0.0f, -0.0f, -1.0f, -std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
		EXPECT_EQ(ExCameraEffects::EncodeNonNegativeInt(Value), 0);
}

TEST(ExCameraNetworkEncoding, CameraMessageUsesExistingZoomUnitsAndPreservesOptions)
{
	const auto Message = ExCameraNetwork::CameraInfo(1.2349f, 300, 60);
	EXPECT_EQ(Message.m_Zoom, 1234);
	EXPECT_EQ(Message.m_Deadzone, 300);
	EXPECT_EQ(Message.m_FollowFactor, 60);
}

TEST(ExCameraNetworkEncoding, UnboundedCameraMessageSaturatesOnlyItsZoomField)
{
	const auto Message = ExCameraNetwork::CameraInfo(std::numeric_limits<float>::max(), 3000, 200);
	EXPECT_EQ(Message.m_Zoom, std::numeric_limits<int>::max());
	EXPECT_EQ(Message.m_Deadzone, 3000);
	EXPECT_EQ(Message.m_FollowFactor, 200);
}

TEST(ExCameraNetworkEncoding, IntegerOptionsDoNotRoundThroughFloatStorage)
{
	const auto Message = ExCameraNetwork::CameraInfo(1.0f, std::numeric_limits<int>::max(), 16777217);
	EXPECT_EQ(Message.m_Deadzone, std::numeric_limits<int>::max());
	EXPECT_EQ(Message.m_FollowFactor, 16777217);
}

TEST(ExCameraNetworkEncoding, InvalidCameraZoomDoesNotPoisonOtherFields)
{
	const auto Message = ExCameraNetwork::CameraInfo(std::numeric_limits<float>::quiet_NaN(), 1300, 20);
	EXPECT_EQ(Message.m_Zoom, 0);
	EXPECT_EQ(Message.m_Deadzone, 1300);
	EXPECT_EQ(Message.m_FollowFactor, 20);
}

TEST(ExCameraNetworkEncoding, ShowDistanceMessageKeepsNormalAxesIndependent)
{
	const auto Message = ExCameraNetwork::ShowDistance(1875.0f, 937.5f);
	EXPECT_EQ(Message.m_X, 1875);
	EXPECT_EQ(Message.m_Y, 937);
}

TEST(ExCameraNetworkEncoding, OverflowedShowDistanceUsesRepresentableMaxima)
{
	const auto Message = ExCameraNetwork::ShowDistance(std::numeric_limits<float>::infinity(), std::numeric_limits<float>::max());
	EXPECT_EQ(Message.m_X, std::numeric_limits<int>::max());
	EXPECT_EQ(Message.m_Y, std::numeric_limits<int>::max());
}

TEST(ExCameraNetworkEncoding, InvalidShowDistanceAxisDoesNotDiscardAValidAxis)
{
	const auto First = ExCameraNetwork::ShowDistance(std::numeric_limits<float>::quiet_NaN(), 640.75f);
	EXPECT_EQ(First.m_X, 0);
	EXPECT_EQ(First.m_Y, 640);
	const auto Second = ExCameraNetwork::ShowDistance(800.25f, -std::numeric_limits<float>::infinity());
	EXPECT_EQ(Second.m_X, 800);
	EXPECT_EQ(Second.m_Y, 0);
}
