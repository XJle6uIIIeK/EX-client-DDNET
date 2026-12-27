#include <game/client/components/exclient/ddnet_player_search_data.h>

#include <gtest/gtest.h>
#include <test/test.h>

#include <string_view>

TEST(ExDdnetPlayerSearchData, BuildsEncodedOfficialUrl)
{
	EXPECT_EQ(ExBuildDdnetPlayerSearchUrl("DoN"), "https://ddnet.org/players/?json2=DoN");
	EXPECT_EQ(ExBuildDdnetPlayerSearchUrl("wolf test&dummy"), "https://ddnet.org/players/?json2=wolf%20test%26dummy");
}

TEST(ExDdnetPlayerSearchData, ParsesExactPlayerAndTotalPoints)
{
	constexpr std::string_view Json = R"({"player":"DoN","points":{"rank":25673,"points":1493,"total":33865}})";
	SExDdnetPlayerSearchResult Result;
	EXPECT_EQ(ExParseDdnetPlayerSearchResponse(Json, Result), EExDdnetPlayerSearchStatus::READY);
	EXPECT_EQ(Result.m_PlayerName, "DoN");
	EXPECT_EQ(Result.m_Points, 1493);
}

TEST(ExDdnetPlayerSearchData, EmptyObjectMeansNotFound)
{
	SExDdnetPlayerSearchResult Result;
	EXPECT_EQ(ExParseDdnetPlayerSearchResponse("{}", Result), EExDdnetPlayerSearchStatus::NOT_FOUND);
	EXPECT_TRUE(Result.m_PlayerName.empty());
}

TEST(ExDdnetPlayerSearchData, RejectsMissingPointsAndInvalidJson)
{
	SExDdnetPlayerSearchResult Result;
	EXPECT_EQ(ExParseDdnetPlayerSearchResponse(R"({"player":"DoN"})", Result), EExDdnetPlayerSearchStatus::INVALID_RESPONSE);
	EXPECT_EQ(ExParseDdnetPlayerSearchResponse("not json", Result), EExDdnetPlayerSearchStatus::INVALID_RESPONSE);
}

TEST(ExDdnetPlayerSearchData, ZeroPointsLeavesSubmittedNameAvailableToFollow)
{
	SExDdnetPlayerSearchResult Result;
	Result.m_Query = "NewbieZero";
	Result.m_Status = ExParseDdnetPlayerSearchResponse(R"({"player":"NewbieZero","points":{"points":0}})", Result);
	const auto Candidate = ExDdnetPlayerFollowCandidate(Result, "NewbieZero");
	EXPECT_STREQ(Candidate.m_pName, "NewbieZero");
	ASSERT_TRUE(Candidate.m_Points.has_value());
	EXPECT_EQ(*Candidate.m_Points, 0);
}

TEST(ExDdnetPlayerSearchData, UnlistedPlayerCanStillBeFollowedBySubmittedName)
{
	SExDdnetPlayerSearchResult Result;
	Result.m_Query = "Unlisted";
	Result.m_Status = ExParseDdnetPlayerSearchResponse("{}", Result);
	const auto Candidate = ExDdnetPlayerFollowCandidate(Result, " Unlisted ");
	EXPECT_STREQ(Candidate.m_pName, "Unlisted");
	EXPECT_FALSE(Candidate.m_Points.has_value());
	EXPECT_EQ(Candidate.m_Status, EExDdnetPlayerSearchStatus::NOT_FOUND);
}

TEST(ExDdnetPlayerSearchData, PendingOrFailedLookupDoesNotRemoveLocalCandidate)
{
	for(const auto Status : {EExDdnetPlayerSearchStatus::FETCHING, EExDdnetPlayerSearchStatus::HTTP_ERROR, EExDdnetPlayerSearchStatus::INVALID_RESPONSE})
	{
		SCOPED_TRACE(static_cast<int>(Status));
		SExDdnetPlayerSearchResult Result;
		Result.m_Query = "LocalTee";
		Result.m_Status = Status;
		const auto Candidate = ExDdnetPlayerFollowCandidate(Result, "LocalTee");
		EXPECT_STREQ(Candidate.m_pName, "LocalTee");
		EXPECT_FALSE(Candidate.m_Points.has_value());
		EXPECT_EQ(Candidate.m_Status, Status);
	}
}

TEST(ExDdnetPlayerSearchData, ChangingInputHidesThePreviousCandidate)
{
	SExDdnetPlayerSearchResult Result;
	Result.m_Query = "Previous";
	Result.m_Status = EExDdnetPlayerSearchStatus::FETCHING;
	EXPECT_EQ(ExDdnetPlayerFollowCandidate(Result, "Next").m_pName, nullptr);
	EXPECT_EQ(ExDdnetPlayerFollowCandidate(Result, "").m_pName, nullptr);
	EXPECT_EQ(ExDdnetPlayerFollowCandidate({}, "Never submitted").m_pName, nullptr);
}

TEST(ExDdnetPlayerSearchData, DifferentProfileCannotChangeTheFollowNameOrPoints)
{
	SExDdnetPlayerSearchResult Result;
	Result.m_Query = "LocalTee";
	Result.m_Status = ExParseDdnetPlayerSearchResponse(R"({"player":"AnotherTee","points":{"points":42}})", Result);
	const auto Candidate = ExDdnetPlayerFollowCandidate(Result, "LocalTee");
	EXPECT_STREQ(Candidate.m_pName, "LocalTee");
	EXPECT_FALSE(Candidate.m_Points.has_value());
	EXPECT_EQ(Candidate.m_Status, EExDdnetPlayerSearchStatus::INVALID_RESPONSE);
}
