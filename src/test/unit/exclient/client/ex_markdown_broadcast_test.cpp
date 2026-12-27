#include <game/client/components/exclient/ex_markdown_broadcast.h>

#include <gtest/gtest.h>

TEST(ExMarkdownBroadcast, UpdatesOnlyForNewerOrChangedPayloads)
{
	CExMarkdownBroadcast Broadcast;
	EXPECT_TRUE(Broadcast.Apply("first", 2));
	EXPECT_EQ(Broadcast.Revision(), 1);
	EXPECT_FALSE(Broadcast.Apply("first", 2));
	EXPECT_FALSE(Broadcast.Apply("stale", 1));
	EXPECT_TRUE(Broadcast.Apply("changed", 2));
	EXPECT_EQ(Broadcast.Revision(), 2);
	EXPECT_STREQ(Broadcast.Markdown(), "changed");
}

TEST(ExMarkdownBroadcast, RejectsOversizedPayloadWithoutDiscardingCurrentContent)
{
	CExMarkdownBroadcast Broadcast;
	ASSERT_TRUE(Broadcast.Apply("kept", 1));
	EXPECT_FALSE(Broadcast.Apply(std::string(64 * 1024 + 1, 'x'), 2));
	EXPECT_STREQ(Broadcast.Markdown(), "kept");
	EXPECT_EQ(Broadcast.Version(), 1);
}

TEST(ExMarkdownBroadcast, ReadRevisionSurvivesReloadAndSameVersionEditsBecomeUnread)
{
	CExMarkdownBroadcast Broadcast;
	ASSERT_TRUE(Broadcast.Apply("release and known issues", 3));
	EXPECT_TRUE(Broadcast.IsUnread(-1, ""));
	const std::string ReadId = Broadcast.ContentId();
	EXPECT_FALSE(Broadcast.IsUnread(3, ReadId.c_str()));
	CExMarkdownBroadcast Reloaded;
	ASSERT_TRUE(Reloaded.Apply("release and known issues", 3));
	EXPECT_FALSE(Reloaded.IsUnread(3, ReadId.c_str()));
	ASSERT_TRUE(Reloaded.Apply("release and corrected known issues", 3));
	EXPECT_TRUE(Reloaded.IsUnread(3, ReadId.c_str()));
	EXPECT_FALSE(Reloaded.IsUnread(4, ReadId.c_str()));
}

TEST(ExMarkdownBroadcast, EmptyAndRejectedUpdatesDoNotCreateUnreadNotice)
{
	CExMarkdownBroadcast Broadcast;
	EXPECT_FALSE(Broadcast.IsUnread(-1, ""));
	ASSERT_TRUE(Broadcast.Apply("notice", 2));
	const std::string ReadId = Broadcast.ContentId();
	EXPECT_FALSE(Broadcast.Apply("old notice", 1));
	EXPECT_FALSE(Broadcast.IsUnread(2, ReadId.c_str()));
	ASSERT_TRUE(Broadcast.Apply("", 3));
	EXPECT_FALSE(Broadcast.IsUnread(2, ReadId.c_str()));
}

TEST(ExNewsNotice, WaitsForIdleOfflineStartMenu)
{
	EXPECT_TRUE(ExNewsShouldAnnounce(true, true, false, true, false));
	EXPECT_TRUE(ExNewsShouldAnnounce(true, true, false, false, true));
	EXPECT_FALSE(ExNewsShouldAnnounce(true, true, false, false, false));
	EXPECT_FALSE(ExNewsShouldAnnounce(false, true, false, true, true));
	EXPECT_FALSE(ExNewsShouldAnnounce(true, false, false, true, true));
	EXPECT_FALSE(ExNewsShouldAnnounce(true, true, true, true, true));
}
