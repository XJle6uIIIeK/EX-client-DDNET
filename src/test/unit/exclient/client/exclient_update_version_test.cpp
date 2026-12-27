// 请抬头享受阳光｜日子很好 我很我---------致咩子
#include <game/client/components/exclient/update_version.h>

#include <gtest/gtest.h>

TEST(ExClientUpdateVersion, TreatsHigherRemoteVersionAsUpdate)
{
	EXPECT_TRUE(IsExClientRemoteVersionNewer("2.62.6", "2.62.5"));
	EXPECT_TRUE(IsExClientRemoteVersionNewer("v2.62.6", "2.62.5"));
}

TEST(ExClientUpdateVersion, DoesNotTreatEqualOrLowerRemoteVersionAsUpdate)
{
	EXPECT_FALSE(IsExClientRemoteVersionNewer("2.62.5", "2.62.5"));
	EXPECT_FALSE(IsExClientRemoteVersionNewer("2.62.4", "2.62.5"));
	EXPECT_FALSE(IsExClientRemoteVersionNewer("v2.62.4 ", " 2.62.5"));
}

TEST(ExClientUpdateVersion, SupportsCompactAndFourPartVersions)
{
	EXPECT_FALSE(IsExClientRemoteVersionNewer("3", "3.0"));
	EXPECT_TRUE(IsExClientRemoteVersionNewer("v3.1", "3"));
	EXPECT_FALSE(IsExClientRemoteVersionNewer("2.62", "2.62.0"));
	EXPECT_TRUE(IsExClientRemoteVersionNewer("2.62.5.1", "2.62.5.0"));
}

TEST(ExClientUpdateVersion, DevelopmentBuildCanUpdateToMatchingStableBaseline)
{
	EXPECT_TRUE(IsExClientRemoteVersionNewer("v3", "3", true));
	EXPECT_TRUE(IsExClientRemoteVersionNewer("3.1", "3", true));
	EXPECT_FALSE(IsExClientRemoteVersionNewer("3", "3", false));
	EXPECT_FALSE(IsExClientRemoteVersionNewer("3", "3.1", true));
}

TEST(ExClientUpdateVersion, IgnoresInvalidOrOverflowingRemoteVersions)
{
	EXPECT_FALSE(IsExClientRemoteVersionNewer("2.62-beta", "2.62.4"));
	EXPECT_FALSE(IsExClientRemoteVersionNewer("3.0.0-rc1", "2.62.4"));
	EXPECT_FALSE(IsExClientRemoteVersionNewer("3.0.", "2.62.4"));
	EXPECT_FALSE(IsExClientRemoteVersionNewer("999999999999", "2.62.4"));
	EXPECT_FALSE(IsExClientRemoteVersionNewer("3.999999999999.0", "2.62.4"));
	EXPECT_FALSE(IsExClientRemoteVersionNewer(nullptr, "2.62.4"));
}

TEST(ExClientUpdateVersion, PreviewUpdatesStayInTheirOptedInChannel)
{
	EXPECT_FALSE(IsExClientRemoteVersionNewer("3.4-preview.1", "3.3"));
	EXPECT_TRUE(IsExClientRemoteVersionNewer("3.4-preview.2", "3.4-preview.1", true));
	EXPECT_FALSE(IsExClientRemoteVersionNewer("3.4-preview.2", "3.4-preview.2", true));
	EXPECT_FALSE(IsExClientRemoteVersionNewer("3.4-preview.1", "3.4-preview.2", true));
}

TEST(ExClientUpdateVersion, FormalReleaseFollowsEveryPreviewOfTheSameVersion)
{
	EXPECT_TRUE(IsExClientRemoteVersionNewer("3.3", "3.3-preview.99", true));
	EXPECT_FALSE(IsExClientRemoteVersionNewer("3.3-preview.99", "3.3", true));
	EXPECT_FALSE(IsExClientRemoteVersionNewer("3.3", "3.4-preview.1", true));
	EXPECT_TRUE(IsExClientRemoteVersionNewer("3.10", "3.9"));
}

TEST(ExClientUpdateVersion, CandidateCanPromoteToMatchingStableButDoesNotRepeatItself)
{
	EXPECT_TRUE(IsExClientRemoteVersionNewer("3.4", "3.4", false, true, false));
	EXPECT_FALSE(IsExClientRemoteVersionNewer("3.4", "3.4", false, true, true));
	EXPECT_FALSE(IsExClientRemoteVersionNewer("3.4", "3.4", false, false, true));
	EXPECT_TRUE(IsExClientRemoteVersionNewer("3.5", "3.4", false, true, true));
	EXPECT_FALSE(IsExClientRemoteVersionNewer("3.4-preview.1", "3.4", false, true, false));
}

TEST(ExClientUpdateVersion, RejectsMalformedPreviewVersions)
{
	for(const char *pVersion : {"3-preview.1", "3.3.0-preview.1", "3.3-preview.0", "3.3-preview.01", "3.3-preview.-1", "3.3-preview.2147483648", "3.3-preview.1junk"})
	{
		SExClientVersion Version;
		EXPECT_FALSE(ParseExClientVersion(pVersion, Version)) << pVersion;
	}
}
