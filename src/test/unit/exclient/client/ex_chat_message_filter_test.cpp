#include <game/client/components/exclient/chat_message_filter.h>

#include <gtest/gtest.h>

namespace
{
	class ExChatMessageFilterTest : public ::testing::Test
	{
	protected:
		ExChatMessageFilter::SSettings m_Settings{true, true, true};
		ExChatMessageFilter::SMessage m_Message;

		ExChatMessageFilterTest()
		{
			m_Message.m_ClientId = 7;
			m_Message.m_OtherTeam = true;
		}

		bool Visible() const { return ExChatMessageFilter::ShouldShow(m_Settings, m_Message); }
	};
}

TEST_F(ExChatMessageFilterTest, MentionFromStrangerBypassesBothSocialFilters)
{
	m_Message.m_Mentioned = ExChatMessageFilter::MentionsName("Local Tee: hello", "Local Tee", true);
	EXPECT_TRUE(Visible());
}

TEST_F(ExChatMessageFilterTest, OrdinaryMessagesStayHiddenEvenFromFriendsAndTeammates)
{
	for(bool Friend : {false, true})
		for(bool OtherTeam : {false, true})
		{
			SCOPED_TRACE(::testing::Message() << Friend << "/" << OtherTeam);
			m_Message.m_Friend = Friend;
			m_Message.m_OtherTeam = OtherTeam;
			EXPECT_FALSE(Visible());
		}
}

TEST_F(ExChatMessageFilterTest, OwnPublicAndTeamMessagesRemainVisible)
{
	m_Message.m_CurrentLocal = true;
	m_Message.m_Local = true;
	for(int Team : {0, 1})
	{
		SCOPED_TRACE(Team);
		m_Message.m_Team = Team;
		EXPECT_TRUE(Visible());
	}
}

TEST_F(ExChatMessageFilterTest, OwnDummyMessagesRemainVisible)
{
	m_Message.m_Local = true;
	EXPECT_TRUE(Visible());
}

TEST_F(ExChatMessageFilterTest, IncomingWhisperFromStrangerRemainsVisible)
{
	m_Message.m_Team = TEAM_WHISPER_RECV;
	EXPECT_TRUE(Visible());
}

TEST_F(ExChatMessageFilterTest, OutgoingWhisperToStrangerRemainsVisible)
{
	// 发送私聊时消息中的玩家编号是收件人，不能依赖本地发件人标记。
	m_Message.m_Team = TEAM_WHISPER_SEND;
	EXPECT_TRUE(Visible());
}

TEST_F(ExChatMessageFilterTest, BlockedPlayerCannotBypassMuteByMentioningUs)
{
	m_Message.m_Mentioned = true;
	m_Message.m_Blocked = true;
	EXPECT_FALSE(Visible());
	m_Message.m_Blocked = false;
	EXPECT_TRUE(Visible());
}

TEST_F(ExChatMessageFilterTest, BlockedWhispersRemainHidden)
{
	m_Message.m_Blocked = true;
	for(int Team : {TEAM_WHISPER_SEND, TEAM_WHISPER_RECV})
	{
		SCOPED_TRACE(Team);
		m_Message.m_Team = Team;
		EXPECT_FALSE(Visible());
	}
}

TEST_F(ExChatMessageFilterTest, SystemAndClientMessagesKeepTheirSeparateDisplayRules)
{
	for(int ClientId : {-1, -2})
	{
		SCOPED_TRACE(ClientId);
		m_Message.m_ClientId = ClientId;
		EXPECT_TRUE(Visible());
	}
}

TEST_F(ExChatMessageFilterTest, DisablingRelatedModeRestoresFriendAndTeamRestrictions)
{
	m_Message.m_Mentioned = true;
	for(bool Enabled : {true, false, true, false})
	{
		SCOPED_TRACE(Enabled);
		m_Settings.m_RelatedOnly = Enabled;
		EXPECT_EQ(Visible(), Enabled);
		EXPECT_TRUE(m_Settings.m_FriendsOnly);
		EXPECT_TRUE(m_Settings.m_TeamOnly);
	}
}

TEST_F(ExChatMessageFilterTest, DisabledModeRequiresBothFriendAndTeamConditions)
{
	m_Settings.m_RelatedOnly = false;
	EXPECT_FALSE(Visible());
	m_Message.m_Friend = true;
	EXPECT_FALSE(Visible());
	m_Message.m_OtherTeam = false;
	EXPECT_TRUE(Visible());
	m_Message.m_Friend = false;
	EXPECT_FALSE(Visible());
}

TEST_F(ExChatMessageFilterTest, DisabledModePreservesCurrentCharacterException)
{
	m_Settings.m_RelatedOnly = false;
	m_Message.m_Local = true;
	EXPECT_FALSE(Visible());
	m_Message.m_CurrentLocal = true;
	EXPECT_TRUE(Visible());
}

TEST_F(ExChatMessageFilterTest, DisabledModeDoesNotExemptNonFriendWhispers)
{
	m_Settings.m_RelatedOnly = false;
	m_Message.m_Team = TEAM_WHISPER_RECV;
	EXPECT_FALSE(Visible());
	m_Settings.m_FriendsOnly = false;
	m_Settings.m_TeamOnly = false;
	EXPECT_TRUE(Visible());
}

TEST(ExChatMentions, ExistingNameAndAddressSyntaxRemainRecognized)
{
	for(const char *pText : {"Tee", "Tee: hello", "Hello tee!", "Hi Tee.", "Hey Tee, join us", "Tee?", "Tee welcome"})
	{
		SCOPED_TRACE(pText);
		EXPECT_TRUE(ExChatMessageFilter::MentionsName(pText, "Tee"));
	}
}

TEST(ExChatMentions, RelatedModeRecognizesExplicitAtSyntax)
{
	for(const char *pText : {"@Tee", "Hi @Tee!", "@Tee: hello"})
	{
		SCOPED_TRACE(pText);
		EXPECT_FALSE(ExChatMessageFilter::MentionsName(pText, "Tee"));
		EXPECT_TRUE(ExChatMessageFilter::MentionsName(pText, "Tee", true));
	}
}

TEST(ExChatMentions, PartialNamesAndEmbeddedAtSignsDoNotCount)
{
	for(const char *pText : {"Teeworlds", "OtherTee", "@Teeworlds", "other@Tee", "@@Tee", "ordinary chat", ""})
	{
		SCOPED_TRACE(pText);
		EXPECT_FALSE(ExChatMessageFilter::MentionsName(pText, "Tee", true));
	}
}

TEST(ExChatMentions, LaterCompleteOccurrenceStillCounts)
{
	EXPECT_TRUE(ExChatMessageFilter::MentionsName("OtherTee, hello Tee!", "Tee"));
	EXPECT_TRUE(ExChatMessageFilter::MentionsName("Teeworlds @Tee: hello", "Tee", true));
}

TEST(ExChatMentions, NamesWithSpacesAndNonAsciiCharactersAreSupported)
{
	EXPECT_TRUE(ExChatMessageFilter::MentionsName("Local Tee: hello", "Local Tee"));
	EXPECT_TRUE(ExChatMessageFilter::MentionsName("@奇门: 你好", "奇门", true));
	EXPECT_TRUE(ExChatMessageFilter::MentionsName("Привет ТИ!", "ти"));
	EXPECT_FALSE(ExChatMessageFilter::MentionsName("@奇门甲: 你好", "奇门", true));
}

TEST(ExChatMentions, EmptyLocalNameNeverMatches)
{
	EXPECT_FALSE(ExChatMessageFilter::MentionsName("hello", ""));
	EXPECT_FALSE(ExChatMessageFilter::MentionsName("@ hello", "", true));
}

TEST(ExChatMentions, CaseMappingToShorterUtf8TextUsesTheActualEnd)
{
	EXPECT_TRUE(ExChatMessageFilter::MentionsName("K:", "K"));
	EXPECT_TRUE(ExChatMessageFilter::MentionsName("@k!", "K", true));
}

TEST(ExChatMentions, CaseMappingToLongerUtf8TextUsesTheActualEnd)
{
	EXPECT_TRUE(ExChatMessageFilter::MentionsName("K:", "K"));
	EXPECT_TRUE(ExChatMessageFilter::MentionsName("@K!", "k", true));
}

TEST(ExChatMentions, ShorterEncodedMatchCannotSkipAWordContinuation)
{
	EXPECT_FALSE(ExChatMessageFilter::MentionsName("Kxx", "K"));
	EXPECT_FALSE(ExChatMessageFilter::MentionsName("@Kxx", "K", true));
}

TEST(ExChatMentions, LongerEncodedMatchStillRequiresAFollowingBoundary)
{
	EXPECT_FALSE(ExChatMessageFilter::MentionsName("Kword", "K"));
	EXPECT_TRUE(ExChatMessageFilter::MentionsName("K, hello", "K"));
}

TEST(ExChatMentions, BytesAfterTheStringTerminatorCannotAffectMentionDetection)
{
	const char aLine[] = {'K', '\0', 'x', 'x'};
	EXPECT_TRUE(ExChatMessageFilter::MentionsName(aLine, "K"));
}

TEST(ExChatMentions, LaterOccurrenceUpdatesTheCaseFoldedEnd)
{
	EXPECT_TRUE(ExChatMessageFilter::MentionsName("Kword @K!", "k", true));
	EXPECT_TRUE(ExChatMessageFilter::MentionsName("Kword @K!", "K", true));
}
