#include <game/client/components/exclient/music_lyrics/ex_spotify_progress.h>

#include <gtest/gtest.h>

#include <cmath>
#include <limits>

namespace
{
	constexpr int64_t Maximum = std::numeric_limits<int64_t>::max();
}

TEST(ExSpotifyProgress, ValidRateAdvancesFromTheObservedPosition)
{
	EXPECT_EQ(ExSpotify::ExtrapolatePositionMs(2000, 1000, 2500, 1000, 1.5), 4250);
}

TEST(ExSpotifyProgress, SubmillisecondElapsedTimeKeepsTheExistingTruncation)
{
	EXPECT_EQ(ExSpotify::ExtrapolatePositionMs(2000, 1000, 1001, 3000, 1.0), 2000);
}

TEST(ExSpotifyProgress, MissingAndFutureObservationsDoNotExtrapolate)
{
	EXPECT_EQ(ExSpotify::ExtrapolatePositionMs(2000, 0, 1000, 1000, 1.0), 2000);
	EXPECT_EQ(ExSpotify::ExtrapolatePositionMs(2000, -1, 1000, 1000, 1.0), 2000);
	EXPECT_EQ(ExSpotify::ExtrapolatePositionMs(2000, 2500, 1000, 1000, 1.0), 2000);
	EXPECT_EQ(ExSpotify::ExtrapolatePositionMs(2000, 1000, 1000, 1000, 1.0), 2000);
	EXPECT_EQ(ExSpotify::ExtrapolatePositionMs(2000, 1, std::numeric_limits<int64_t>::min(), 1000, 1.0), 2000);
}

TEST(ExSpotifyProgress, NonpositiveFrequencyKeepsTheObservedPosition)
{
	EXPECT_EQ(ExSpotify::ExtrapolatePositionMs(2000, 1000, 2000, 0, 1.0), 2000);
	EXPECT_EQ(ExSpotify::ExtrapolatePositionMs(2000, 1000, 2000, -1, 1.0), 2000);
}

TEST(ExSpotifyProgress, InvalidRatesUseNormalSpeed)
{
	const double aRates[] = {0.0, -1.0, std::numeric_limits<double>::quiet_NaN(),
		std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity()};
	for(const double Rate : aRates)
	{
		SCOPED_TRACE(Rate);
		EXPECT_EQ(ExSpotify::ExtrapolatePositionMs(2000, 1000, 2000, 1000, Rate), 3000);
	}
}

TEST(ExSpotifyProgress, MaximumFiniteExternalRateSaturatesWithoutIntegerConversion)
{
	EXPECT_EQ(ExSpotify::ExtrapolatePositionMs(2000, 1000, 2000, 1000, std::numeric_limits<double>::max()), Maximum);
}

TEST(ExSpotifyProgress, RoundedSignedUpperBoundSaturatesBeforeConversion)
{
	EXPECT_EQ(ExSpotify::ExtrapolatePositionMs(0, 1000, 1001, 1000, std::ldexp(1.0, 63)), Maximum);
}

TEST(ExSpotifyProgress, LargestDoubleBelowTheSignedUpperBoundIsKept)
{
	const double Rate = std::nextafter(std::ldexp(1.0, 63), 0.0);
	EXPECT_EQ(ExSpotify::ExtrapolatePositionMs(0, 1000, 1001, 1000, Rate), Maximum - 1023);
}

TEST(ExSpotifyProgress, PositionAdditionSaturatesInsteadOfWrapping)
{
	EXPECT_EQ(ExSpotify::ExtrapolatePositionMs(Maximum - 10, 1000, 1020, 1000, 1.0), Maximum);
}

TEST(ExSpotifyProgress, ExactFinalRepresentablePositionIsKept)
{
	EXPECT_EQ(ExSpotify::ExtrapolatePositionMs(Maximum - 10, 1000, 1010, 1000, 1.0), Maximum);
}

TEST(ExSpotifyProgress, PlaybackStartedBeforeClient)
{
	// The song started 30 seconds before the client observed its first snapshot.
	const int64_t Base = ExSpotify::AdvancePositionMs(0, 30000, 1000, 1.0);
	EXPECT_EQ(Base, 30000);
	EXPECT_EQ(ExSpotify::ExtrapolatePositionMs(Base, 5000, 6500, 1000, 1.0), 31500);
	EXPECT_EQ(ExSpotify::AdvancePositionMs(8000, 4000, 1000, 1.5), 14000);
	EXPECT_EQ(ExSpotify::AdvancePositionMs(8000, 0, 1000, 1.5), 8000);
}
