#include <engine/friends.h>

#include <game/client/components/exclient/friend_last_seen_data.h>

#include <gtest/gtest.h>

#include <string>

namespace
{
	constexpr int64_t NOW = 1792800000;
}

TEST(ExFriendLastSeenParser, UsesLatestDateAcrossSkinAndClanRecords)
{
	const auto Date = ExParseDdStatsLastSeen(R"({"recent_player_info":[
		{"name":"Alice","clan":"Old","last_seen":"2026-10-20"},
		{"name":"Alice","clan":"New","last_seen":"2026-10-23"},
		{"name":"Alice","last_seen":"2026-10-21"}]})",
		"Alice");
	ASSERT_TRUE(Date.has_value());
	EXPECT_EQ(*Date, "2026-10-23");
}

TEST(ExFriendLastSeenParser, LatestProfileCarriesRecentSkinAndTieBreaksByPlaytime)
{
	const auto Profile = ExParseDdStatsPlayerProfile(R"({"recent_player_info":[
		{"name":"Alice","last_seen":"2026-10-20","seconds_played":900,"skin_name":"old","skin_color_body":1,"skin_color_feet":2},
		{"name":"Alice","last_seen":"2026-10-23","seconds_played":20,"skin_name":"older_same_day","skin_color_body":3,"skin_color_feet":4},
		{"name":"Alice","last_seen":"2026-10-23","seconds_played":40,"skin_name":"greyfox","skin_color_body":1179485,"skin_color_feet":16747520}]})",
		"Alice");
	ASSERT_TRUE(Profile.has_value());
	EXPECT_EQ(Profile->m_Date, "2026-10-23");
	EXPECT_EQ(Profile->m_SkinName, "greyfox");
	EXPECT_TRUE(Profile->m_CustomSkinColors);
	EXPECT_EQ(Profile->m_SkinColorBody, 1179485);
	EXPECT_EQ(Profile->m_SkinColorFeet, 16747520);
}

TEST(ExFriendLastSeenParser, NullSkinColorsKeepSkinOwnPalette)
{
	const auto Profile = ExParseDdStatsPlayerProfile(R"({"recent_player_info":[
		{"name":"Alice","last_seen":"2026-10-23","skin_name":"greyfox","skin_color_body":null,"skin_color_feet":null}]})",
		"Alice");
	ASSERT_TRUE(Profile.has_value());
	EXPECT_EQ(Profile->m_SkinName, "greyfox");
	EXPECT_FALSE(Profile->m_CustomSkinColors);
}

TEST(ExFriendLastSeenParser, EmptyHistoryHasNoDate)
{
	const auto Date = ExParseDdStatsLastSeen(R"({"recent_player_info":[]})", "Alice");
	ASSERT_TRUE(Date.has_value());
	EXPECT_TRUE(Date->empty());
}

TEST(ExFriendLastSeenParser, FinishTimestampDoesNotStandInForOnlineDate)
{
	EXPECT_FALSE(ExParseDdStatsLastSeen(R"({"recent_finishes":[{"timestamp":"2026-10-23T12:30:00"}]})", "Alice"));
}

TEST(ExFriendLastSeenParser, RejectsHtmlAndUnexpectedHistoryShape)
{
	for(const char *pBody : {"<html>Access denied</html>", "null", "[]", R"({"recent_player_info":{}})", R"({"recent_player_info":[null]})"})
	{
		SCOPED_TRACE(pBody);
		EXPECT_FALSE(ExParseDdStatsLastSeen(pBody, "Alice"));
	}
}

TEST(ExFriendLastSeenParser, RejectsAnotherPlayerAndEmbeddedNameSuffix)
{
	EXPECT_FALSE(ExParseDdStatsLastSeen(R"({"recent_player_info":[{"name":"Bob","last_seen":"2026-10-23"}]})", "Alice"));
	EXPECT_FALSE(ExParseDdStatsLastSeen(R"({"recent_player_info":[{"name":"Alice\u0000Bob","last_seen":"2026-10-23"}]})", "Alice"));
}

TEST(ExFriendLastSeenParser, ValidatesCalendarDatesIncludingLeapYears)
{
	struct SCase
	{
		const char *m_pDate;
		bool m_Valid;
	};
	const SCase aCases[] = {
		{"2024-02-29", true},
		{"2000-02-29", true},
		{"2026-02-29", false},
		{"2100-02-29", false},
		{"2026-04-31", false},
		{"2026-00-01", false},
		{"2026-12-00", false},
		{"2026-1-23", false},
		{"2026-10-23T12:30:00", false},
	};
	for(const SCase &Case : aCases)
	{
		SCOPED_TRACE(Case.m_pDate);
		const std::string Body = std::string(R"({"recent_player_info":[{"name":"Alice","last_seen":")") + Case.m_pDate + R"("}]})";
		EXPECT_EQ(ExParseDdStatsLastSeen(Body, "Alice").has_value(), Case.m_Valid);
	}
}

TEST(ExFriendLastSeenCache, RepeatedVisibleLookupsShareOneRequestAndCacheForADay)
{
	CExFriendLastSeenCache Cache;
	const auto *pEntry = Cache.Get("Alice", NOW);
	ASSERT_NE(pEntry, nullptr);
	EXPECT_EQ(Cache.Get("Alice", NOW), pEntry);
	const auto Request = Cache.NextRequest(NOW);
	ASSERT_TRUE(Request);
	EXPECT_FALSE(Cache.NextRequest(NOW + 3));
	Cache.Get("Alice", NOW + 3);
	Cache.Complete(Request->m_Id, "2026-10-23", NOW + 3);
	EXPECT_EQ(pEntry->m_Date, "2026-10-23");
	EXPECT_EQ(pEntry->m_Status, EExFriendLastSeenStatus::READY);
	Cache.Get("Alice", NOW + CExFriendLastSeenCache::CACHE_SECONDS + 2);
	EXPECT_FALSE(Cache.NextRequest(NOW + CExFriendLastSeenCache::CACHE_SECONDS + 2));
	Cache.Get("Alice", NOW + CExFriendLastSeenCache::CACHE_SECONDS + 3);
	EXPECT_TRUE(Cache.NextRequest(NOW + CExFriendLastSeenCache::CACHE_SECONDS + 3));
}

TEST(ExFriendLastSeenCache, MissingHistoryIsAlsoCachedForADay)
{
	CExFriendLastSeenCache Cache;
	Cache.Get("Alice", NOW);
	const auto Request = Cache.NextRequest(NOW);
	ASSERT_TRUE(Request);
	Cache.Complete(Request->m_Id, std::string{}, NOW);
	EXPECT_EQ(Cache.Find("Alice")->m_Status, EExFriendLastSeenStatus::NO_DATA);
	Cache.Get("Alice", NOW + 300);
	EXPECT_FALSE(Cache.NextRequest(NOW + 300));
}

TEST(ExFriendLastSeenCache, ProfileSkinSurvivesPersistenceAndOldCachesStillLoad)
{
	CExFriendLastSeenCache Cache;
	Cache.Get("Alice", NOW);
	const auto Request = Cache.NextRequest(NOW);
	ASSERT_TRUE(Request);
	SExDdStatsPlayerProfile Profile;
	Profile.m_Date = "2026-10-23";
	Profile.m_SkinName = "greyfox";
	Profile.m_CustomSkinColors = true;
	Profile.m_SkinColorBody = 1179485;
	Profile.m_SkinColorFeet = 16747520;
	Cache.CompleteProfile(Request->m_Id, Profile, NOW);

	CExFriendLastSeenCache Loaded;
	ASSERT_TRUE(Loaded.Load(Cache.Serialize(), NOW));
	ASSERT_NE(Loaded.Find("Alice"), nullptr);
	EXPECT_EQ(Loaded.Find("Alice")->m_Date, "2026-10-23");
	EXPECT_EQ(Loaded.Find("Alice")->m_SkinName, "greyfox");
	EXPECT_TRUE(Loaded.Find("Alice")->m_CustomSkinColors);
	EXPECT_EQ(Loaded.Find("Alice")->m_SkinColorBody, 1179485);
	EXPECT_EQ(Loaded.Find("Alice")->m_SkinColorFeet, 16747520);

	CExFriendLastSeenCache Legacy;
	ASSERT_TRUE(Legacy.Load(R"({"version":1,"players":[{"name":"Alice","date":"2026-10-20","checked_at":"100"}]})", NOW));
	ASSERT_NE(Legacy.Find("Alice"), nullptr);
	EXPECT_EQ(Legacy.Find("Alice")->m_Date, "2026-10-20");
	EXPECT_TRUE(Legacy.Find("Alice")->m_SkinName.empty());

	const std::string FreshLegacy = R"({"version":1,"players":[{"name":"Alice","date":"2026-10-20","checked_at":")" + std::to_string(NOW - 10) + R"("}]})";
	CExFriendLastSeenCache FreshLegacyCache;
	ASSERT_TRUE(FreshLegacyCache.Load(FreshLegacy, NOW));
	ASSERT_NE(FreshLegacyCache.Get("Alice", NOW), nullptr);
	EXPECT_TRUE(FreshLegacyCache.NextRequest(NOW));
}

TEST(ExFriendLastSeenCache, FailedRefreshPreservesDateAndWaitsBeforeRetrying)
{
	CExFriendLastSeenCache Cache;
	Cache.Get("Alice", NOW);
	auto Request = Cache.NextRequest(NOW);
	ASSERT_TRUE(Request);
	Cache.Complete(Request->m_Id, "2026-10-23", NOW);
	const int64_t Expired = NOW + CExFriendLastSeenCache::CACHE_SECONDS;
	Cache.Get("Alice", Expired);
	Request = Cache.NextRequest(Expired);
	ASSERT_TRUE(Request);
	Cache.Complete(Request->m_Id, std::nullopt, Expired);
	EXPECT_EQ(Cache.Find("Alice")->m_Date, "2026-10-23");
	Cache.Get("Alice", Expired + CExFriendLastSeenCache::RETRY_SECONDS - 1);
	EXPECT_FALSE(Cache.NextRequest(Expired + CExFriendLastSeenCache::RETRY_SECONDS - 1));
	Cache.Get("Alice", Expired + CExFriendLastSeenCache::RETRY_SECONDS);
	EXPECT_TRUE(Cache.NextRequest(Expired + CExFriendLastSeenCache::RETRY_SECONDS));
}

TEST(ExFriendLastSeenCache, FailureWithoutHistoryIsUnavailableRatherThanNoData)
{
	CExFriendLastSeenCache Cache;
	Cache.Get("Alice", NOW);
	const auto Request = Cache.NextRequest(NOW);
	ASSERT_TRUE(Request);
	Cache.Complete(Request->m_Id, std::nullopt, NOW);
	EXPECT_EQ(Cache.Find("Alice")->m_Status, EExFriendLastSeenStatus::ERROR);
	EXPECT_EQ(Cache.Find("Alice")->m_CheckedAt, 0);
}

TEST(ExFriendLastSeenCache, SerialRequestsRespectMinimumSpacing)
{
	CExFriendLastSeenCache Cache;
	Cache.Get("Alice", NOW);
	Cache.Get("Bob", NOW);
	const auto Request = Cache.NextRequest(NOW);
	ASSERT_TRUE(Request);
	Cache.Complete(Request->m_Id, "2026-10-23", NOW);
	EXPECT_FALSE(Cache.NextRequest(NOW + 1));
	const auto Next = Cache.NextRequest(NOW + 2);
	ASSERT_TRUE(Next);
	EXPECT_EQ(Next->m_Name, "Bob");
}

TEST(ExFriendLastSeenCache, RetryAfterPausesRequestsForOtherFriends)
{
	CExFriendLastSeenCache Cache;
	Cache.Get("Alice", NOW);
	const auto Request = Cache.NextRequest(NOW);
	ASSERT_TRUE(Request);
	Cache.Complete(Request->m_Id, std::nullopt, NOW, 300);
	Cache.Get("Bob", NOW + 299);
	EXPECT_FALSE(Cache.NextRequest(NOW + 299));
	Cache.Get("Bob", NOW + 300);
	EXPECT_TRUE(Cache.NextRequest(NOW + 300));
}

TEST(ExFriendLastSeenCache, ScrolledAwayEntriesWaitUntilVisibleAgain)
{
	CExFriendLastSeenCache Cache;
	Cache.Get("Alice", NOW);
	EXPECT_FALSE(Cache.NextRequest(NOW + 3));
	Cache.Get("Alice", NOW + 10);
	EXPECT_TRUE(Cache.NextRequest(NOW + 10));
}

TEST(ExFriendLastSeenCache, CancelledRequestCannotOverwriteNewRequestAfterReenable)
{
	CExFriendLastSeenCache Cache;
	Cache.Get("Alice", NOW);
	const auto Old = Cache.NextRequest(NOW);
	ASSERT_TRUE(Old);
	Cache.CancelRequests();
	Cache.Get("Alice", NOW + 2);
	const auto Current = Cache.NextRequest(NOW + 2);
	ASSERT_TRUE(Current);
	Cache.Complete(Old->m_Id, "2026-10-20", NOW + 2);
	EXPECT_TRUE(Cache.IsCurrent(Current->m_Id));
	EXPECT_TRUE(Cache.Find("Alice")->m_Date.empty());
	Cache.Complete(Current->m_Id, "2026-10-23", NOW + 2);
	EXPECT_EQ(Cache.Find("Alice")->m_Date, "2026-10-23");
}

TEST(ExFriendLastSeenCache, RemovingFriendDiscardsActiveAndQueuedRequests)
{
	CExFriendLastSeenCache Cache;
	Cache.Get("Alice", NOW);
	Cache.Get("Bob", NOW);
	const auto Request = Cache.NextRequest(NOW);
	ASSERT_TRUE(Request);
	Cache.RetainNames({});
	Cache.Complete(Request->m_Id, "2026-10-23", NOW);
	EXPECT_EQ(Cache.Find("Alice"), nullptr);
	EXPECT_EQ(Cache.Find("Bob"), nullptr);
	EXPECT_FALSE(Cache.NextRequest(NOW + 2));
}

TEST(ExFriendLastSeenCache, PersistenceRestoresUnicodeNamesDatesAndNoDataWithoutRequests)
{
	CExFriendLastSeenCache Cache;
	int64_t Now = NOW;
	for(const char *pName : {"好友\\\"", "Bob"})
	{
		Cache.Get(pName, Now);
		const auto Request = Cache.NextRequest(Now);
		ASSERT_TRUE(Request);
		Cache.Complete(Request->m_Id, std::string(pName) == "Bob" ? "" : "2026-10-23", Now);
		Now += 2;
	}
	CExFriendLastSeenCache Loaded;
	ASSERT_TRUE(Loaded.Load(Cache.Serialize(), Now));
	EXPECT_EQ(Loaded.Get("好友\\\"", Now)->m_Date, "2026-10-23");
	EXPECT_EQ(Loaded.Get("Bob", Now)->m_Status, EExFriendLastSeenStatus::NO_DATA);
	EXPECT_FALSE(Loaded.NextRequest(Now));
	EXPECT_FALSE(Loaded.Dirty());
}

TEST(ExFriendLastSeenCache, InvalidCacheDoesNotReplaceExistingHistory)
{
	CExFriendLastSeenCache Cache;
	Cache.Get("Alice", NOW);
	const auto Request = Cache.NextRequest(NOW);
	ASSERT_TRUE(Request);
	Cache.Complete(Request->m_Id, "2026-10-23", NOW);
	for(const char *pBody : {"<html>error</html>", R"({"version":"1","players":[]})", R"({"version":1,"players":[{"name":"Bob","date":"2026-02-30","checked_at":"100"}]})", R"({"version":1,"players":[{"name":"Bob","date":"2026-10-23","checked_at":"9999999999"}]})"})
	{
		SCOPED_TRACE(pBody);
		EXPECT_FALSE(Cache.Load(pBody, NOW));
		EXPECT_EQ(Cache.Find("Alice")->m_Date, "2026-10-23");
	}
}

TEST(ExFriendLastSeenParser, EmbeddedNullMemberNamesCannotSupplyRequiredFields)
{
	for(const char *pBody : {
		    R"({"recent_player_info\u0000ignored":[]})",
		    R"({"recent_player_info":[{"name\u0000ignored":"Alice","last_seen":"2026-10-23"}]})",
		    R"({"recent_player_info":[{"name":"Alice","last_seen\u0000ignored":"2026-10-23"}]})"})
	{
		SCOPED_TRACE(pBody);
		EXPECT_FALSE(ExParseDdStatsLastSeen(pBody, "Alice"));
	}
}

TEST(ExFriendLastSeenParser, ExactMemberNamesRemainUsableBesideUnknownNullPrefixedFields)
{
	const auto Date = ExParseDdStatsLastSeen(R"({"recent_player_info\u0000ignored":{},"recent_player_info":[{"name\u0000ignored":"Bob","name":"Alice","last_seen":"2026-10-23"}]})", "Alice");
	ASSERT_TRUE(Date);
	EXPECT_EQ(*Date, "2026-10-23");
}

TEST(ExFriendLastSeenParser, DenseUnknownJsonCannotExceedNativeParseMemoryBudget)
{
	std::string Body = R"({"recent_player_info":[{"name":"Alice","last_seen":"2026-10-23"}],"unknown":[)";
	Body.reserve(3 * 1024 * 1024);
	for(size_t Index = 0; Index < 1500000; ++Index)
		Body += "0,";
	Body += "0]}";
	ASSERT_LT(Body.size(), 8u * 1024 * 1024);
	EXPECT_FALSE(ExParseDdStatsLastSeen(Body, "Alice"));
}

TEST(ExFriendLastSeenCache, EmbeddedNullMemberAndValueFieldsDoNotReplaceOldHistory)
{
	CExFriendLastSeenCache Cache;
	ASSERT_TRUE(Cache.Load(R"({"version":1,"players":[{"name":"Alice","date":"2026-10-23","checked_at":"100"}]})", NOW));
	const auto *pOld = Cache.Find("Alice");
	for(const char *pBody : {
		    R"({"version\u0000x":1,"players":[]})",
		    R"({"version":1,"players\u0000x":[]})",
		    R"({"version":1,"players":[{"name\u0000x":"Bob","date":"","checked_at":"100"}]})",
		    R"({"version":1,"players":[{"name":"Bob","date\u0000x":"","checked_at":"100"}]})",
		    R"({"version":1,"players":[{"name":"Bob","date":"","checked_at\u0000x":"100"}]})",
		    R"({"version":1,"players":[{"name":"Bob\u0000x","date":"","checked_at":"100"}]})",
		    R"({"version":1,"players":[{"name":"Bob","date":"2026-10-23\u0000","checked_at":"100"}]})",
		    R"({"version":1,"players":[{"name":"Bob","date":"","checked_at":"100\u0000"}]})"})
	{
		SCOPED_TRACE(pBody);
		EXPECT_FALSE(Cache.Load(pBody, NOW));
		EXPECT_EQ(Cache.Find("Alice"), pOld);
		EXPECT_EQ(pOld->m_Date, "2026-10-23");
		EXPECT_EQ(Cache.Find("Bob"), nullptr);
	}
}

TEST(ExFriendLastSeenCache, OversizedDateDoesNotReplaceOldHistory)
{
	CExFriendLastSeenCache Cache;
	ASSERT_TRUE(Cache.Load(R"({"version":1,"players":[{"name":"Alice","date":"2026-10-23","checked_at":"100"}]})", NOW));
	const auto *pOld = Cache.Find("Alice");
	const std::string Body = R"({"version":1,"players":[{"name":"Bob","date":")" + std::string(512 * 1024, 'x') + R"(","checked_at":"100"}]})";
	EXPECT_FALSE(Cache.Load(Body, NOW));
	EXPECT_EQ(Cache.Find("Alice"), pOld);
	EXPECT_EQ(pOld->m_Date, "2026-10-23");
}

TEST(ExFriendLastSeenCache, MaximumValidPlayerCountFitsTheJsonMemoryBudget)
{
	std::string Body = R"({"version":1,"players":[)";
	for(int Index = 0; Index < IFriends::MAX_FRIENDS; ++Index)
	{
		if(Index != 0)
			Body += ',';
		Body += R"({"name":"P)" + std::to_string(Index) + R"(","date":"2026-10-23","checked_at":"100"})";
	}
	Body += "]}";
	CExFriendLastSeenCache Cache;
	ASSERT_TRUE(Cache.Load(Body, NOW));
	for(int Index = 0; Index < IFriends::MAX_FRIENDS; ++Index)
	{
		const auto Name = "P" + std::to_string(Index);
		const auto *pEntry = Cache.Find(Name.c_str());
		ASSERT_NE(pEntry, nullptr) << Index;
		EXPECT_EQ(pEntry->m_Date, "2026-10-23");
	}
	EXPECT_FALSE(Cache.Dirty());
}
