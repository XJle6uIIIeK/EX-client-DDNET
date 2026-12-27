#ifndef TEST_SUPPORT_FRIEND_ONLINE_TRACKER_TEST_SUPPORT_H
#define TEST_SUPPORT_FRIEND_ONLINE_TRACKER_TEST_SUPPORT_H

#include <game/client/components/exclient/friend_online_tracker.h>

#include <gtest/gtest.h>

#include <new>
#include <utility>

namespace ExFriendTests
{
	struct CFailingFriendCopy
	{
		int m_FailAt;
		mutable int m_Calls = 0;
		ex_friend_notify::CFriend operator()(const ex_friend_notify::CFriend &Friend) const
		{
			if(++m_Calls == m_FailAt)
				throw std::bad_alloc();
			return Friend;
		}
	};

	inline std::vector<ex_friend_notify::CFriend> UpdateOnline(ex_friend_notify::COnlineTracker &Tracker,
		const std::vector<ex_friend_notify::CFriend> &vFriends, const std::unordered_set<std::string> &AvailableServers)
	{
		auto Notifications = Tracker.Update(vFriends, AvailableServers);
		EXPECT_TRUE(Notifications.has_value());
		return Notifications ? std::move(*Notifications) : std::vector<ex_friend_notify::CFriend>{};
	}
}

#endif
