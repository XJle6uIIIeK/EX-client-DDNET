#include <game/client/components/exclient/friend_online_tracker.h>

#include <gtest/gtest.h>
#include <test/support/friend_online_tracker_test_support.h>
TEST(ExFriendOnlineTracker, FirstSnapshotAndStableFriendsStaySilent)
{
	ex_friend_notify::COnlineTracker Tracker;
	const ex_friend_notify::CFriend Friend{"Alice\tClan", "Alice", "Map", "server"};
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Friend}, {"server"}).empty());
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Friend}, {"server"}).empty());
}
TEST(ExFriendOnlineTracker, NewFriendNotifiesOnceAfterBaseline)
{
	ex_friend_notify::COnlineTracker Tracker;
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {}, {"server"}).empty());
	const ex_friend_notify::CFriend Friend{"Alice\tClan", "Alice", "Map", "server"};
	const auto vNotifications = ExFriendTests::UpdateOnline(Tracker, {Friend, Friend}, {"server"});
	ASSERT_EQ(vNotifications.size(), 1u);
	EXPECT_EQ(vNotifications[0].m_Name, "Alice");
	EXPECT_EQ(vNotifications[0].m_Map, "Map");
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Friend}, {"server"}).empty());
}

TEST(ExFriendOnlineTracker, OneMissingSnapshotDoesNotReannounceFriend)
{
	ex_friend_notify::COnlineTracker Tracker;
	const ex_friend_notify::CFriend Friend{"Alice\tClan", "Alice", "Map", "server"};
	ExFriendTests::UpdateOnline(Tracker, {Friend}, {"server"});
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {}, {"server"}).empty());
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Friend}, {"server"}).empty());
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {}, {"server"}).empty());
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Friend}, {"server"}).empty());
}

TEST(ExFriendOnlineTracker, TwoMissingSnapshotsAllowReturnNotification)
{
	ex_friend_notify::COnlineTracker Tracker;
	const ex_friend_notify::CFriend Friend{"Alice\tClan", "Alice", "Map", "server"};
	ExFriendTests::UpdateOnline(Tracker, {Friend}, {"server"});
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {}, {"server"}).empty());
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {}, {"server"}).empty());
	const auto vNotifications = ExFriendTests::UpdateOnline(Tracker, {Friend}, {"server"});
	ASSERT_EQ(vNotifications.size(), 1u);
	EXPECT_EQ(vNotifications[0].m_Key, Friend.m_Key);
}

TEST(ExFriendOnlineTracker, MissingOrIncompleteServerDoesNotConfirmOffline)
{
	ex_friend_notify::COnlineTracker Tracker;
	const ex_friend_notify::CFriend Friend{"Alice\tClan", "Alice", "Map", "server"};
	ExFriendTests::UpdateOnline(Tracker, {Friend}, {"server", "other"});
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {}, {"other"}).empty());
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {}, {"other"}).empty());
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Friend}, {"server", "other"}).empty());
}

TEST(ExFriendOnlineTracker, UnavailableServerBreaksConsecutiveMissingEvidence)
{
	ex_friend_notify::COnlineTracker Tracker;
	const ex_friend_notify::CFriend Friend{"Alice\tClan", "Alice", "Map", "server"};
	ExFriendTests::UpdateOnline(Tracker, {Friend}, {"server"});
	ExFriendTests::UpdateOnline(Tracker, {}, {"server"});
	ExFriendTests::UpdateOnline(Tracker, {}, {"other"});
	ExFriendTests::UpdateOnline(Tracker, {}, {"server"});
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Friend}, {"server"}).empty());
}

TEST(ExFriendOnlineTracker, EmptyListsNeitherCreateBaselineNorExpireFriends)
{
	ex_friend_notify::COnlineTracker Tracker;
	const ex_friend_notify::CFriend Friend{"Alice\tClan", "Alice", "Map", "server"};
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {}, {}).empty());
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Friend}, {"server"}).empty());
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {}, {}).empty());
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {}, {}).empty());
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Friend}, {"server"}).empty());
}

TEST(ExFriendOnlineTracker, ClanChangeOnSameServerStaysSilent)
{
	ex_friend_notify::COnlineTracker Tracker;
	const ex_friend_notify::CFriend Original{"Alice\tOld", "Alice", "Map", "server"};
	const ex_friend_notify::CFriend Changed{"Alice\tNew", "Alice", "Map", "server"};
	ExFriendTests::UpdateOnline(Tracker, {Original}, {"server"});
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Changed}, {"server"}).empty());
	ExFriendTests::UpdateOnline(Tracker, {}, {"server"});
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Changed}, {"server"}).empty());
}

TEST(ExFriendOnlineTracker, MapAndServerChangesKeepFriendOnline)
{
	ex_friend_notify::COnlineTracker Tracker;
	const ex_friend_notify::CFriend Original{"Alice\tClan", "Alice", "OldMap", "old"};
	const ex_friend_notify::CFriend Moved{"Alice\tClan", "Alice", "NewMap", "new"};
	ExFriendTests::UpdateOnline(Tracker, {Original}, {"old", "new"});
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Moved}, {"old", "new"}).empty());
	ExFriendTests::UpdateOnline(Tracker, {}, {"old"});
	ExFriendTests::UpdateOnline(Tracker, {}, {"old"});
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Moved}, {"new"}).empty());
}

TEST(ExFriendOnlineTracker, ResetSilentlyRebuildsBaseline)
{
	ex_friend_notify::COnlineTracker Tracker;
	const ex_friend_notify::CFriend Friend{"Alice\tClan", "Alice", "Map", "server"};
	ExFriendTests::UpdateOnline(Tracker, {}, {"server"});
	Tracker.Reset();
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Friend}, {"server"}).empty());
	const ex_friend_notify::CFriend NewFriend{"Bob\tClan", "Bob", "Map", "server"};
	const auto vNotifications = ExFriendTests::UpdateOnline(Tracker, {Friend, NewFriend}, {"server"});
	ASSERT_EQ(vNotifications.size(), 1u);
	EXPECT_EQ(vNotifications[0].m_Name, "Bob");
}

TEST(ExFriendOnlineTracker, FirstCompleteObservationOfMissingServerStaysSilent)
{
	ex_friend_notify::COnlineTracker Tracker;
	const ex_friend_notify::CFriend Existing{"Alice\tClan", "Alice", "Map", "first"};
	const ex_friend_notify::CFriend InitiallyMissing{"Bob\tClan", "Bob", "Map", "second"};
	ExFriendTests::UpdateOnline(Tracker, {Existing}, {"first"});
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Existing, InitiallyMissing}, {"first", "second"}).empty());
	const ex_friend_notify::CFriend NewFriend{"Carol\tClan", "Carol", "Map", "second"};
	const auto vNotifications = ExFriendTests::UpdateOnline(Tracker, {Existing, InitiallyMissing, NewFriend}, {"first", "second"});
	ASSERT_EQ(vNotifications.size(), 1u);
	EXPECT_EQ(vNotifications[0].m_Name, "Carol");
}

TEST(ExFriendOnlineTracker, IncompleteServerDoesNotCreateNotificationBaseline)
{
	ex_friend_notify::COnlineTracker Tracker;
	const ex_friend_notify::CFriend PartiallyVisible{"Alice\tClan", "Alice", "Map", "partial"};
	const ex_friend_notify::CFriend InitiallyMissing{"Bob\tClan", "Bob", "Map", "partial"};
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {PartiallyVisible}, {"other"}).empty());
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {PartiallyVisible, InitiallyMissing}, {"other", "partial"}).empty());
	const ex_friend_notify::CFriend NewFriend{"Carol\tClan", "Carol", "Map", "partial"};
	const auto vNotifications = ExFriendTests::UpdateOnline(Tracker, {PartiallyVisible, InitiallyMissing, NewFriend}, {"other", "partial"});
	ASSERT_EQ(vNotifications.size(), 1u);
	EXPECT_EQ(vNotifications[0].m_Name, "Carol");
}

TEST(ExFriendOnlineTracker, ExistingSameNameBecomingFriendByClanStaysSilent)
{
	ex_friend_notify::COnlineTracker Tracker;
	const ex_friend_notify::CFriend Unmatched{"Alice\tOther", "Alice", "Map", "server", false};
	const ex_friend_notify::CFriend Matched{"Alice\tClan", "Alice", "Map", "server"};
	ExFriendTests::UpdateOnline(Tracker, {Unmatched}, {"server"});
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Matched}, {"server"}).empty());
}

TEST(ExFriendOnlineTracker, TemporaryUnmatchedClanKeepsPresenceUntilClanReturns)
{
	ex_friend_notify::COnlineTracker Tracker;
	const ex_friend_notify::CFriend Matched{"Alice\tClan", "Alice", "Map", "server"};
	const ex_friend_notify::CFriend Unmatched{"Alice\tOther", "Alice", "Map", "server", false};
	ExFriendTests::UpdateOnline(Tracker, {Matched}, {"server"});
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Unmatched}, {"server"}).empty());
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Unmatched}, {"server"}).empty());
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Unmatched}, {"server"}).empty());
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Matched}, {"server"}).empty());
}

TEST(ExFriendOnlineTracker, NewSameNameWithUnmatchedClanDoesNotNotify)
{
	ex_friend_notify::COnlineTracker Tracker;
	const ex_friend_notify::CFriend Unmatched{"Alice\tOther", "Alice", "Map", "server", false};
	ExFriendTests::UpdateOnline(Tracker, {}, {"server"});
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Unmatched}, {"server"}).empty());
}
