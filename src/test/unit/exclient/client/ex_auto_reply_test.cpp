#include <game/client/components/exclient/auto_reply.h>

#include <gtest/gtest.h>

using ex_auto_reply::CSendState;
using ex_auto_reply::EKind;

TEST(ExAutoReply, EscapesWhisperRecipientQuotesAndBackslashes)
{
	EXPECT_EQ(ex_auto_reply::Whisper("A\" B\\C", "hello"), "/w \"A\\\" B\\\\C\" hello");
}

TEST(ExAutoReply, IncomingWhispersReachBothConnectionsWithoutDuplicatingPublicChat)
{
	for(int Active = 0; Active < 2; ++Active)
	{
		SCOPED_TRACE(Active);
		EXPECT_TRUE(ex_auto_reply::ShouldHandle(Active, Active, 0, false));
		EXPECT_FALSE(ex_auto_reply::ShouldHandle(!Active, Active, 0, false));
		EXPECT_TRUE(ex_auto_reply::ShouldHandle(!Active, Active, TEAM_WHISPER_RECV, false));
		EXPECT_FALSE(ex_auto_reply::ShouldHandle(Active, Active, TEAM_WHISPER_SEND, false));
		EXPECT_FALSE(ex_auto_reply::ShouldHandle(Active, Active, TEAM_WHISPER_RECV, true));
	}
}

TEST(ExAutoReply, SuccessfulStatusReplyIsRememberedBeforeServerEcho)
{
	CSendState State;
	int Sends = 0;
	const auto Send = [&] { ++Sends; return true; };
	EXPECT_TRUE(State.TrySend(0, 1, "Alice", EKind::AWAY, "away", 0, 3, Send));
	EXPECT_FALSE(State.TrySend(0, 1, "Alice", EKind::AWAY, "away", 4, 3, Send));
	EXPECT_EQ(Sends, 1);
}

TEST(ExAutoReply, AlternatingSendersDoNotDefeatStatusDeduplication)
{
	CSendState State;
	const auto Send = [] { return true; };
	EXPECT_TRUE(State.TrySend(0, 1, "Alice", EKind::MUTED, "muted", 0, 0, Send));
	EXPECT_TRUE(State.TrySend(0, 2, "Bob", EKind::MUTED, "muted", 0, 0, Send));
	EXPECT_FALSE(State.TrySend(0, 1, "Alice", EKind::MUTED, "muted", 0, 0, Send));
}

TEST(ExAutoReply, FailedSendDoesNotConsumeCooldownOrDeduplication)
{
	CSendState State;
	EXPECT_FALSE(State.TrySend(1, 1, "Alice", EKind::AWAY, "away", 0, 3, [] { return false; }));
	EXPECT_TRUE(State.TrySend(1, 1, "Alice", EKind::AWAY, "away", 0, 3, [] { return true; }));
}

TEST(ExAutoReply, CooldownIsSharedByReplyKindsAndConnections)
{
	CSendState State;
	const auto Send = [] { return true; };
	EXPECT_TRUE(State.TrySend(0, 1, "Alice", EKind::KEYWORD, "yes", 0, 3, Send));
	EXPECT_FALSE(State.TrySend(1, 2, "Bob", EKind::AWAY, "away", 2, 3, Send));
	EXPECT_TRUE(State.TrySend(1, 2, "Bob", EKind::AWAY, "away", 3, 3, Send));
}

TEST(ExAutoReply, ReturningToWindowAllowsReplyDuringNextAwaySession)
{
	CSendState State;
	const auto Send = [] { return true; };
	State.UpdateStatus(true, true);
	EXPECT_TRUE(State.TrySend(0, 1, "Alice", EKind::AWAY, "away", 0, 0, Send));
	EXPECT_TRUE(State.TrySend(0, 2, "Bob", EKind::MUTED, "muted", 0, 0, Send));
	State.UpdateStatus(true, false);
	State.UpdateStatus(true, true);
	EXPECT_TRUE(State.TrySend(0, 1, "Alice", EKind::AWAY, "away", 1, 0, Send));
	EXPECT_FALSE(State.TrySend(0, 2, "Bob", EKind::MUTED, "muted", 1, 0, Send));
}

TEST(ExAutoReply, RecipientIdentityAndConnectionArePartOfDeduplication)
{
	CSendState State;
	const auto Send = [] { return true; };
	EXPECT_TRUE(State.TrySend(0, 1, "Alice", EKind::MUTED, "muted", 0, 0, Send));
	EXPECT_TRUE(State.TrySend(0, 1, "Bob", EKind::MUTED, "muted", 0, 0, Send));
	EXPECT_TRUE(State.TrySend(1, 1, "Bob", EKind::MUTED, "muted", 0, 0, Send));
}

TEST(ExAutoReply, ResetAllowsFirstReplyInNewServerSession)
{
	CSendState State;
	const auto Send = [] { return true; };
	EXPECT_TRUE(State.TrySend(0, 1, "Alice", EKind::MUTED, "muted", 100, 3, Send));
	State.ResetSession();
	EXPECT_TRUE(State.TrySend(0, 1, "Alice", EKind::MUTED, "muted", 0, 3, Send));
}

TEST(ExAutoReply, AllKeywordRulesShareFiveMinutesEvenWithZeroConfiguredCooldown)
{
	CSendState State;
	int Sends = 0;
	const auto Send = [&] { ++Sends; return true; };
	EXPECT_TRUE(State.TrySend(0, 1, "Alice", EKind::KEYWORD, "yes", 0, 0, Send));
	EXPECT_FALSE(State.TrySend(1, 2, "Bob", EKind::KEYWORD, "ok", 300 * time_freq() - 1, 0, Send));
	EXPECT_FALSE(State.TrySend(1, 2, "Bob", EKind::KEYWORD_RENAME, "ok", 300 * time_freq() - 1, 0, Send));
	EXPECT_TRUE(State.TrySend(1, 2, "Bob", EKind::KEYWORD_RENAME, "ok", 300 * time_freq(), 0, Send));
	EXPECT_EQ(Sends, 2);
}

TEST(ExAutoReply, RenameRulesShareTenMinutesWithoutExtendingNormalCooldown)
{
	CSendState State;
	const auto Send = [] { return true; };
	EXPECT_TRUE(State.TrySend(1, 1, "Alice", EKind::KEYWORD_RENAME, "first", 0, 0, Send));
	EXPECT_FALSE(State.TrySend(0, 2, "Bob", EKind::KEYWORD_RENAME, "second", 300 * time_freq(), 0, Send));
	EXPECT_TRUE(State.TrySend(0, 2, "Bob", EKind::KEYWORD, "normal", 300 * time_freq(), 0, Send));
	EXPECT_FALSE(State.TrySend(0, 2, "Bob", EKind::KEYWORD_RENAME, "second", 600 * time_freq() - 1, 0, Send));
	EXPECT_TRUE(State.TrySend(0, 2, "Bob", EKind::KEYWORD_RENAME, "second", 600 * time_freq(), 0, Send));
}

TEST(ExAutoReply, FailedRenameReplyStartsNeitherCooldown)
{
	CSendState State;
	EXPECT_FALSE(State.TrySend(1, 1, "Alice", EKind::KEYWORD_RENAME, "hi", 0, 0, [] { return false; }));
	EXPECT_TRUE(State.TrySend(0, 1, "Alice", EKind::KEYWORD_RENAME, "hi", 1, 0, [] { return true; }));
}

TEST(ExAutoReply, ServerChangeDoesNotRestartKeywordCooldown)
{
	CSendState State;
	const auto Send = [] { return true; };
	ASSERT_TRUE(State.TrySend(0, 1, "Alice", EKind::KEYWORD_RENAME, "hi", 0, 0, Send));
	State.ResetSession();
	EXPECT_FALSE(State.TrySend(0, 2, "Bob", EKind::KEYWORD, "hi", 1, 0, Send));
	EXPECT_FALSE(State.TrySend(0, 2, "Bob", EKind::KEYWORD_RENAME, "hi", 300 * time_freq(), 0, Send));
}
