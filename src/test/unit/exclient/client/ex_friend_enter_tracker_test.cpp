#include <game/client/components/exclient/friend_enter_tracker.h>
#include <game/client/components/exclient/friend_online_tracker.h>

#include <gtest/gtest.h>
#include <test/support/friend_online_tracker_test_support.h>

#include <vector>

using namespace std::chrono_literals;

namespace
{
	constexpr ex_friend_notify::CGreetQueue::CClock::time_point JOIN_TIME{};
}

TEST(ExFriendPresenceMessage, StandardJoinFormsExtractTheCompleteName)
{
	for(const char *pSuffix : {"' entered and joined the game", "' joined the game",
		    "' entered and joined the red team", "' entered and joined the blue team",
		    "' entered and joined the spectators", "' 已进入并加入了 game", "' 已进入并加入了 spectators"})
	{
		SCOPED_TRACE(pSuffix);
		const auto Message = ex_friend_notify::ParsePresenceMessage(-1, 0, std::string("'O'Brien") + pSuffix);
		EXPECT_EQ(Message.m_Event, ex_friend_notify::EPresenceEvent::ENTER);
		EXPECT_EQ(Message.m_Name, "O'Brien");
	}
}

TEST(ExFriendPresenceMessage, PlayerChatAndOtherChannelsCannotTriggerPresence)
{
	const char *pText = "'Alice' entered and joined the game";
	EXPECT_EQ(ex_friend_notify::ParsePresenceMessage(3, 0, pText).m_Event, ex_friend_notify::EPresenceEvent::NONE);
	EXPECT_EQ(ex_friend_notify::ParsePresenceMessage(-1, 1, pText).m_Event, ex_friend_notify::EPresenceEvent::NONE);
	EXPECT_EQ(ex_friend_notify::ParsePresenceMessage(-2, 0, pText).m_Event, ex_friend_notify::EPresenceEvent::NONE);
}

TEST(ExFriendPresenceMessage, Utf8AndMaximumLengthNamesArePreserved)
{
	for(const std::string &Name : {std::string("璇梦"), std::string(MAX_NAME_LENGTH - 1, 'A')})
	{
		const auto Message = ex_friend_notify::ParsePresenceMessage(-1, 0, "'" + Name + "' entered and joined the game");
		EXPECT_EQ(Message.m_Event, ex_friend_notify::EPresenceEvent::ENTER);
		EXPECT_EQ(Message.m_Name, Name);
	}
}

TEST(ExFriendPresenceMessage, MalformedOrUnrelatedMessagesAreIgnored)
{
	for(const char *pText : {"", "Alice entered and joined the game", "'' entered and joined the game",
		    "'Alice' entered and joined the game extra", "notice: 'Alice' entered and joined the game",
		    "'Alice' joined the red team", "'Alice' joined the spectators",
		    "'Alice\nBob' entered and joined the game", "'1234567890123456' entered and joined the game"})
	{
		SCOPED_TRACE(pText);
		EXPECT_EQ(ex_friend_notify::ParsePresenceMessage(-1, 0, pText).m_Event, ex_friend_notify::EPresenceEvent::NONE);
	}
}

TEST(ExFriendPresenceMessage, LeaveMessagesWithOptionalReasonsExtractTheName)
{
	for(const char *pText : {"'Alice' has left the game", "'Alice' has left the game (Timeout)",
		    "'Alice' 离开了游戏", "'Alice' 离开了游戏（超时）"})
	{
		SCOPED_TRACE(pText);
		const auto Message = ex_friend_notify::ParsePresenceMessage(-1, 0, pText);
		EXPECT_EQ(Message.m_Event, ex_friend_notify::EPresenceEvent::LEAVE);
		EXPECT_EQ(Message.m_Name, "Alice");
	}
	EXPECT_EQ(ex_friend_notify::ParsePresenceMessage(-1, 0, "'Alice' has left the game soon").m_Event, ex_friend_notify::EPresenceEvent::NONE);
}

TEST(ExFriendGreetQueue, DuplicateJoinDoesNotPostponeTheOneSecondDeadline)
{
	ex_friend_notify::CGreetQueue Queue;
	Queue.Add("Friend", JOIN_TIME);
	Queue.Add("Friend", JOIN_TIME + 500ms);
	EXPECT_FALSE(Queue.TrySend(JOIN_TIME + 999ms, [](const std::string &) { ADD_FAILURE(); return true; }));
	EXPECT_TRUE(Queue.TrySend(JOIN_TIME + 1s, [](const std::string &Names) {
		EXPECT_EQ(Names, "Friend");
		return true;
	}));
	EXPECT_FALSE(Queue.TrySend(JOIN_TIME + 2s, [](const std::string &) { ADD_FAILURE(); return true; }));
}

TEST(ExFriendGreetQueue, RetryBatchesOnlyFriendsWhoseOwnDelayHasElapsed)
{
	ex_friend_notify::CGreetQueue Queue;
	Queue.Add("Alice", JOIN_TIME);
	Queue.Add("Bob", JOIN_TIME + 200ms);
	EXPECT_FALSE(Queue.TrySend(JOIN_TIME + 1s, [](const std::string &Names) {
		EXPECT_EQ(Names, "Alice");
		return false;
	}));
	Queue.Add("Carol", JOIN_TIME + 1100ms);
	EXPECT_TRUE(Queue.TrySend(JOIN_TIME + 1200ms, [](const std::string &Names) {
		EXPECT_EQ(Names, "Alice Bob");
		return true;
	}));
	EXPECT_TRUE(Queue.TrySend(JOIN_TIME + 2100ms, [](const std::string &Names) {
		EXPECT_EQ(Names, "Carol");
		return true;
	}));
}

TEST(ExFriendGreetQueue, FriendLeavingBeforeSendIsDiscarded)
{
	ex_friend_notify::CGreetQueue Queue;
	Queue.Add("Alice", JOIN_TIME);
	Queue.Remove("Alice");
	EXPECT_FALSE(Queue.TrySend(JOIN_TIME + 1s, [](const std::string &) { ADD_FAILURE(); return true; }));
}

TEST(ExFriendGreetQueue, DisablingOrChangingConnectionCancelsPendingGreeting)
{
	ex_friend_notify::CGreetQueue Queue;
	Queue.Add("Alice", JOIN_TIME);
	Queue.Reset();
	EXPECT_FALSE(Queue.TrySend(JOIN_TIME + 1s, [](const std::string &) { ADD_FAILURE(); return true; }));
}

TEST(ExFriendOnlineScan, InitialAndNewlyCompletedServersAreSilentUntilTheirNextSnapshot)
{
	ex_friend_notify::COnlineTracker Tracker;
	const ex_friend_notify::CFriend Existing{"Alice\tClan", "Alice", "First", "server-1"};
	const ex_friend_notify::CFriend Delayed{"Bob\tClan", "Bob", "Second", "server-2"};
	const ex_friend_notify::CFriend NewFriend{"Carol\tClan", "Carol", "Second", "server-2"};
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Existing}, {"server-1"}).empty());
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Existing, Delayed}, {"server-1", "server-2"}).empty());
	const auto vNotifications = ExFriendTests::UpdateOnline(Tracker, {Existing, Delayed, NewFriend}, {"server-1", "server-2"});
	ASSERT_EQ(vNotifications.size(), 1u);
	EXPECT_EQ(vNotifications[0].m_Name, "Carol");
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Existing, Delayed, NewFriend}, {"server-1", "server-2"}).empty());
	Tracker.Reset();
	EXPECT_TRUE(ExFriendTests::UpdateOnline(Tracker, {Existing, Delayed, NewFriend}, {"server-1", "server-2"}).empty());
}
