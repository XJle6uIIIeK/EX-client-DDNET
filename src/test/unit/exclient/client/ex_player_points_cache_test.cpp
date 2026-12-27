#include <game/client/components/exclient/player_points_state.h>

#include <gtest/gtest.h>

TEST(ExPlayerPointsCache, PersistedPointsStayVisibleDuringInitialRefresh)
{
	CExPlayerPointsCache Cache;
	Cache.Load("player", 42);
	EXPECT_TRUE(Cache.ShouldQuery("player", 1000, 1000));
	Cache.BeginRequest("player");
	EXPECT_EQ(Cache.Get("player").m_Status, EPointsStatus::READY);
	EXPECT_EQ(Cache.Get("player").m_Points, 42);
	EXPECT_FALSE(Cache.ShouldQuery("player", 1001, 1000));
}

TEST(ExPlayerPointsCache, NewServerRefreshesFreshPointsWithoutHidingThem)
{
	CExPlayerPointsCache Cache;
	const auto Token = Cache.BeginRequest("player");
	ASSERT_TRUE(Cache.CompleteSuccess("player", Token, 42, 1000));
	EXPECT_FALSE(Cache.ShouldQuery("player", 1001, 1000));
	Cache.BeginServerSession();
	EXPECT_TRUE(Cache.ShouldQuery("player", 1001, 1000));
	Cache.BeginRequest("player");
	EXPECT_EQ(Cache.Get("player").m_Status, EPointsStatus::READY);
	EXPECT_EQ(Cache.Get("player").m_Points, 42);
}

TEST(ExPlayerPointsCache, FailedRefreshKeepsLastSuccessAndRetriesAfterBackoff)
{
	CExPlayerPointsCache Cache;
	Cache.Load("player", 42);
	const auto Failed = Cache.BeginRequest("player");
	ASSERT_TRUE(Cache.CompleteFailure("player", Failed, 1000));
	EXPECT_EQ(Cache.Get("player").m_Status, EPointsStatus::READY);
	EXPECT_EQ(Cache.Get("player").m_Points, 42);
	EXPECT_FALSE(Cache.ShouldQuery("player", 30999, 1000));
	EXPECT_TRUE(Cache.ShouldQuery("player", 31000, 1000));
	const auto Retry = Cache.BeginRequest("player");
	ASSERT_TRUE(Cache.CompleteSuccess("player", Retry, 53, 31000));
	EXPECT_EQ(Cache.Get("player").m_Points, 53);
	EXPECT_FALSE(Cache.ShouldQuery("player", 31001, 1000));
}

TEST(ExPlayerPointsCache, NewServerClearsPreviousFailureBackoff)
{
	CExPlayerPointsCache Cache;
	const auto Token = Cache.BeginRequest("player");
	ASSERT_TRUE(Cache.CompleteFailure("player", Token, 1000));
	EXPECT_EQ(Cache.Get("player").m_Status, EPointsStatus::FAILED);
	EXPECT_FALSE(Cache.ShouldQuery("player", 1001, 1000));
	Cache.BeginServerSession();
	EXPECT_TRUE(Cache.ShouldQuery("player", 1001, 1000));
}

TEST(ExPlayerPointsCache, PreviousServerCompletionCannotOverwriteNewRequest)
{
	CExPlayerPointsCache Cache;
	Cache.Load("player", 42);
	const auto Old = Cache.BeginRequest("player");
	Cache.BeginServerSession();
	const auto Current = Cache.BeginRequest("player");
	EXPECT_FALSE(Cache.CompleteSuccess("player", Old, 99, 1000));
	EXPECT_FALSE(Cache.CompleteFailure("player", Old, 1001));
	EXPECT_EQ(Cache.Get("player").m_Points, 42);
	EXPECT_FALSE(Cache.ShouldQuery("player", 1002, 1000));
	ASSERT_TRUE(Cache.CompleteSuccess("player", Current, 53, 1002));
	EXPECT_EQ(Cache.Get("player").m_Points, 53);
}

TEST(ExPlayerPointsCache, CancelledInitialRequestCanRestartWithoutBackoff)
{
	CExPlayerPointsCache Cache;
	const auto Old = Cache.BeginRequest("player");
	EXPECT_EQ(Cache.Get("player").m_Status, EPointsStatus::FETCHING);
	Cache.CancelPendingRequests();
	EXPECT_EQ(Cache.Get("player").m_Status, EPointsStatus::NOT_REQUESTED);
	EXPECT_TRUE(Cache.ShouldQuery("player", 1000, 1000));
	const auto Current = Cache.BeginRequest("player");
	EXPECT_FALSE(Cache.CompleteSuccess("player", Old, 99, 1001));
	EXPECT_TRUE(Cache.CompleteSuccess("player", Current, 53, 1002));
}

TEST(ExPlayerPointsCache, CompletedRequestCannotPublishTwice)
{
	CExPlayerPointsCache Cache;
	const auto Token = Cache.BeginRequest("player");
	ASSERT_TRUE(Cache.CompleteSuccess("player", Token, 42, 1000));
	EXPECT_FALSE(Cache.CompleteSuccess("player", Token, 99, 1001));
	EXPECT_FALSE(Cache.CompleteFailure("player", Token, 1001));
	EXPECT_EQ(Cache.Get("player").m_Points, 42);
}

TEST(ExPlayerPointsCache, RefreshStartsAtCacheExpiry)
{
	CExPlayerPointsCache Cache;
	const auto Token = Cache.BeginRequest("player");
	ASSERT_TRUE(Cache.CompleteSuccess("player", Token, 42, 1000));
	EXPECT_FALSE(Cache.ShouldQuery("player", 7200999, 1000));
	EXPECT_TRUE(Cache.ShouldQuery("player", 7201000, 1000));
}

TEST(ExPlayerPointsCache, BorrowedNameViewUsesItsLengthWithoutRequiringATerminator)
{
	CExPlayerPointsCache Cache;
	Cache.Load("player", 42);
	const char aName[] = {'p', 'l', 'a', 'y', 'e', 'r', 'x'};
	EXPECT_EQ(Cache.Get(std::string_view(aName, 6)).m_Points, 42);
	EXPECT_EQ(Cache.Get(std::string_view(aName, 7)).m_Status, EPointsStatus::NOT_REQUESTED);
}

TEST(ExPlayerPointsCache, BorrowedNameViewSharesFreshnessWithTheOwnedEntry)
{
	CExPlayerPointsCache Cache;
	const auto Token = Cache.BeginRequest("player");
	ASSERT_TRUE(Cache.CompleteSuccess("player", Token, 42, 1000));
	const std::string NameWithSuffix = "player/ignored";
	const std::string_view Name(NameWithSuffix.data(), 6);
	EXPECT_FALSE(Cache.ShouldQuery(Name, 1001, 1000));
	EXPECT_TRUE(Cache.ShouldQuery(Name, 7201000, 1000));
}

TEST(ExPlayerPointsCache, MissingBorrowedNameLookupDoesNotCreateAnEntryOrSuppressQuery)
{
	CExPlayerPointsCache Cache;
	const char aName[] = {'n', 'e', 'w'};
	const std::string_view Name(aName, sizeof(aName));
	EXPECT_EQ(Cache.Get(Name).m_Status, EPointsStatus::NOT_REQUESTED);
	EXPECT_TRUE(Cache.ShouldQuery(Name, 1000, 1000));
	EXPECT_EQ(Cache.Get(Name).m_Status, EPointsStatus::NOT_REQUESTED);
}

TEST(ExPlayerPointsCache, PersistedPointsDoNotPretendToContainPlaytime)
{
	CExPlayerPointsCache Cache;
	Cache.Load("player", 42);
	EXPECT_EQ(Cache.GetPlaytime("player").m_Status, EPointsStatus::NOT_REQUESTED);
	const auto Token = Cache.BeginRequest("player");
	EXPECT_EQ(Cache.Get("player").m_Status, EPointsStatus::READY);
	EXPECT_EQ(Cache.GetPlaytime("player").m_Status, EPointsStatus::FETCHING);
	ASSERT_TRUE(Cache.CompleteSuccess("player", Token, 53, 1000, 123));
	EXPECT_EQ(Cache.Get("player").m_Points, 53);
	EXPECT_EQ(Cache.GetPlaytime("player").m_Status, EPointsStatus::READY);
	EXPECT_EQ(Cache.GetPlaytime("player").m_Hours, 123);
	EXPECT_FALSE(Cache.ShouldQuery("player", 1001, 1000));
}

TEST(ExPlayerPointsCache, MissingActivityDoesNotFailAvailablePoints)
{
	CExPlayerPointsCache Cache;
	const auto Token = Cache.BeginRequest("player");
	ASSERT_TRUE(Cache.CompleteSuccess("player", Token, 42, 1000, -1));
	EXPECT_EQ(Cache.Get("player").m_Status, EPointsStatus::READY);
	EXPECT_EQ(Cache.Get("player").m_Points, 42);
	EXPECT_EQ(Cache.GetPlaytime("player").m_Status, EPointsStatus::FAILED);
}

TEST(ExPlayerPointsCache, ZeroPlaytimeIsAvailable)
{
	CExPlayerPointsCache Cache;
	const auto Token = Cache.BeginRequest("player");
	ASSERT_TRUE(Cache.CompleteSuccess("player", Token, 0, 1000, 0));
	EXPECT_EQ(Cache.GetPlaytime("player").m_Status, EPointsStatus::READY);
	EXPECT_EQ(Cache.GetPlaytime("player").m_Hours, 0);
}

TEST(ExPlayerPointsCache, FailedRefreshKeepsPlaytimeUntilAReplacementArrives)
{
	CExPlayerPointsCache Cache;
	const auto First = Cache.BeginRequest("player");
	ASSERT_TRUE(Cache.CompleteSuccess("player", First, 42, 1000, 123));
	Cache.BeginServerSession();
	const auto Refresh = Cache.BeginRequest("player");
	EXPECT_EQ(Cache.GetPlaytime("player").m_Status, EPointsStatus::READY);
	ASSERT_TRUE(Cache.CompleteFailure("player", Refresh, 2000));
	EXPECT_EQ(Cache.GetPlaytime("player").m_Status, EPointsStatus::READY);
	EXPECT_EQ(Cache.GetPlaytime("player").m_Hours, 123);
	EXPECT_FALSE(Cache.ShouldQuery("player", 31999, 1000));
	EXPECT_TRUE(Cache.ShouldQuery("player", 32000, 1000));
	const auto Retry = Cache.BeginRequest("player");
	ASSERT_TRUE(Cache.CompleteSuccess("player", Retry, 53, 32000, 130));
	EXPECT_EQ(Cache.GetPlaytime("player").m_Hours, 130);
}

TEST(ExPlayerPointsCache, PreviousServerCannotOverwritePlaytime)
{
	CExPlayerPointsCache Cache;
	const auto Previous = Cache.BeginRequest("player");
	Cache.BeginServerSession();
	const auto Current = Cache.BeginRequest("player");
	EXPECT_FALSE(Cache.CompleteSuccess("player", Previous, 42, 1000, 999));
	EXPECT_FALSE(Cache.CompleteFailure("player", Previous, 1001));
	EXPECT_EQ(Cache.GetPlaytime("player").m_Status, EPointsStatus::FETCHING);
	ASSERT_TRUE(Cache.CompleteSuccess("player", Current, 53, 1002, 123));
	EXPECT_FALSE(Cache.CompleteSuccess("player", Current, 53, 1003, 999));
	EXPECT_EQ(Cache.GetPlaytime("player").m_Hours, 123);
}

TEST(ExPlayerPointsCache, CancelledPlaytimeRequestCanRestart)
{
	CExPlayerPointsCache Cache;
	const auto Cancelled = Cache.BeginRequest("player");
	Cache.CancelPendingRequests();
	EXPECT_EQ(Cache.GetPlaytime("player").m_Status, EPointsStatus::NOT_REQUESTED);
	const auto Retry = Cache.BeginRequest("player");
	EXPECT_FALSE(Cache.CompleteSuccess("player", Cancelled, 42, 1000, 999));
	ASSERT_TRUE(Cache.CompleteSuccess("player", Retry, 53, 1001, 123));
	EXPECT_EQ(Cache.GetPlaytime("player").m_Hours, 123);
}
