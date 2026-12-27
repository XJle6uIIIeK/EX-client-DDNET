// 请抬头享受阳光｜日子很好 我很我---------致咩子
#include <base/system.h>

#include <game/client/components/chat.h>
#include <game/client/components/console.h>
#include <game/client/components/exclient/axiom_auto_login.h>
#include <game/client/components/exclient/chat_command_preview.h>
#include <game/client/components/exclient/red_packet_auto_claim.h>
#include <game/client/components/tclient/fast_practice.h>
#include <game/client/components/tclient/warlist.h>

#include <gtest/gtest.h>

#include <iterator>
#include <string>

namespace
{
	int64_t TestTicks(float Seconds) { return (int64_t)(Seconds * time_freq()); }
}

TEST(ExDummySyncChatCommand, MatchesOnlySupportedCommands)
{
	EXPECT_FALSE(CChat::ShouldSyncDummyCommand(nullptr));
	EXPECT_TRUE(CChat::ShouldSyncDummyCommand("/team 2"));
	EXPECT_TRUE(CChat::ShouldSyncDummyCommand("/TEAM 2"));
	EXPECT_TRUE(CChat::ShouldSyncDummyCommand("/TeAm 63"));
	EXPECT_TRUE(CChat::ShouldSyncDummyCommand("/vote particle"));
	EXPECT_TRUE(CChat::ShouldSyncDummyCommand("/VOTE PARTICLE"));
	EXPECT_TRUE(CChat::ShouldSyncDummyCommand("/VoTe PaRtIcLe"));

	EXPECT_FALSE(CChat::ShouldSyncDummyCommand("/team"));
	EXPECT_FALSE(CChat::ShouldSyncDummyCommand("/team "));
	EXPECT_FALSE(CChat::ShouldSyncDummyCommand("/teamwork 2"));
	EXPECT_FALSE(CChat::ShouldSyncDummyCommand("/vote particles"));
	EXPECT_FALSE(CChat::ShouldSyncDummyCommand("/vote particle on"));
	EXPECT_FALSE(CChat::ShouldSyncDummyCommand("particle"));
}

TEST(ExChatSecurity, SensitiveLoginCommandsAreClassifiedCorrectly)
{
	EXPECT_TRUE(CChat::IsSensitiveChatCommand("/login secret"));
	EXPECT_TRUE(CChat::IsSensitiveChatCommand(" \t/LOGIN secret"));
	EXPECT_TRUE(CChat::IsSensitiveChatCommand("/login\tsecret"));
	EXPECT_FALSE(CChat::IsSensitiveChatCommand("/login"));
	EXPECT_FALSE(CChat::IsSensitiveChatCommand("/login "));
	EXPECT_FALSE(CChat::IsSensitiveChatCommand("/login-secret"));
	EXPECT_FALSE(CChat::IsSensitiveChatCommand("hello /login secret"));
}

TEST(ExChatEchoMerge, WindowAcceptsRepeatsInsideTheWindowOnly)
{
	const int64_t Start = TestTicks(10.0f);

	// 窗口内连续重复：合并。
	EXPECT_TRUE(CChat::EchoRepeatWithinWindow(Start, Start, 2000));
	EXPECT_TRUE(CChat::EchoRepeatWithinWindow(Start + TestTicks(1.9f), Start, 2000));
	// 正好卡在窗口边界上仍然合并。
	EXPECT_TRUE(CChat::EchoRepeatWithinWindow(Start + TestTicks(2.0f), Start, 2000));
	// 超出窗口：另一段重复，重新计数。
	EXPECT_FALSE(CChat::EchoRepeatWithinWindow(Start + TestTicks(2.01f), Start, 2000));
	// 时间倒流不能当成窗口内。
	EXPECT_FALSE(CChat::EchoRepeatWithinWindow(Start - 1, Start, 2000));
	// 窗口为 0（或负数）表示关闭合并。
	EXPECT_FALSE(CChat::EchoRepeatWithinWindow(Start, Start, 0));
	EXPECT_FALSE(CChat::EchoRepeatWithinWindow(Start, Start, -1));
	// 窗口更长时应答更久，验证窗口本身参与换算而不是写死 2 秒。
	EXPECT_TRUE(CChat::EchoRepeatWithinWindow(Start + TestTicks(5.0f), Start, 60000));
	EXPECT_FALSE(CChat::EchoRepeatWithinWindow(Start + TestTicks(5.0f), Start, 2000));
}

TEST(ExAxiomAutoLogin, ClassifiesOnlyExplicitLoginSuccessReplies)
{
	EXPECT_EQ(ExClassifyAxiomLoginReply("Login successful."), EExAxiomLoginReply::SUCCESS);
	EXPECT_EQ(ExClassifyAxiomLoginReply("You are logged in."), EExAxiomLoginReply::SUCCESS);
	EXPECT_EQ(ExClassifyAxiomLoginReply("登录成功"), EExAxiomLoginReply::SUCCESS);
	EXPECT_EQ(ExClassifyAxiomLoginReply("Welcome, please login with /login."), EExAxiomLoginReply::IGNORE);
	EXPECT_EQ(ExClassifyAxiomLoginReply("Authentication is required before login."), EExAxiomLoginReply::IGNORE);
	EXPECT_EQ(ExClassifyAxiomLoginReply("You must be logged in to use this command."), EExAxiomLoginReply::IGNORE);
	// 成功判定优先于失败词：避免“登录成功，但…”被当成可重试失败而反复重新登录。
	EXPECT_EQ(ExClassifyAxiomLoginReply("Login successful, but an error occurred."), EExAxiomLoginReply::SUCCESS);
	// 账号已在别处在线无法靠重试解决，按硬失败停止，不再反复触发验证。
	EXPECT_EQ(ExClassifyAxiomLoginReply("已有玩家在线"), EExAxiomLoginReply::HARD_FAILURE);
}

TEST(ExAxiomAutoLogin, ClassifiesHardFailureReasonForUserHint)
{
	// 密码错误（中英文）。
	EXPECT_EQ(ExClassifyAxiomLoginFailureReason("Incorrect password."), EExAxiomLoginFailureReason::WRONG_PASSWORD);
	EXPECT_EQ(ExClassifyAxiomLoginFailureReason("密码错误"), EExAxiomLoginFailureReason::WRONG_PASSWORD);
	// 已在游戏。
	EXPECT_EQ(ExClassifyAxiomLoginFailureReason("Player already online"), EExAxiomLoginFailureReason::ALREADY_IN_GAME);
	EXPECT_EQ(ExClassifyAxiomLoginFailureReason("已在游戏中"), EExAxiomLoginFailureReason::ALREADY_IN_GAME);
	// 凭据无效。
	EXPECT_EQ(ExClassifyAxiomLoginFailureReason("invalid token"), EExAxiomLoginFailureReason::BAD_CREDENTIAL);
	EXPECT_EQ(ExClassifyAxiomLoginFailureReason("凭证无效"), EExAxiomLoginFailureReason::BAD_CREDENTIAL);
	// 命中硬失败但无具体类别词时保持 NONE，回退笼统提示。
	EXPECT_EQ(ExClassifyAxiomLoginFailureReason("Login failed"), EExAxiomLoginFailureReason::NONE);
	EXPECT_EQ(ExClassifyAxiomLoginFailureReason(nullptr), EExAxiomLoginFailureReason::NONE);
}

TEST(ExAxiomAutoLogin, FailureKeyFallsBackToLegacyKeyForUnknownReason)
{
	// NONE 必须回退到合同测试锁定的旧 key。
	EXPECT_STREQ(ExAxiomAutoLoginFailureKey(EExAxiomLoginFailureReason::NONE), "Axiom auto login failed");
	// 其余原因各自映射到专属新 key，且互不相同、非空。
	const char *apKeys[] = {
		ExAxiomAutoLoginFailureKey(EExAxiomLoginFailureReason::WRONG_PASSWORD),
		ExAxiomAutoLoginFailureKey(EExAxiomLoginFailureReason::ALREADY_IN_GAME),
		ExAxiomAutoLoginFailureKey(EExAxiomLoginFailureReason::BAD_CREDENTIAL),
	};
	for(const char *pKey : apKeys)
	{
		ASSERT_TRUE(pKey != nullptr);
		EXPECT_NE(pKey[0], '\0');
		EXPECT_STRNE(pKey, "Axiom auto login failed");
	}
	EXPECT_STRNE(apKeys[0], apKeys[1]);
	EXPECT_STRNE(apKeys[1], apKeys[2]);
}

TEST(ExAxiomAutoLogin, HardFailureRecordsReasonAndSuccessResetsIt)
{
	const int64_t Freq = 1000;
	SExAxiomAutoLoginState State;
	State.m_Attempts = 1;
	State.m_WaitingReply = true;

	// 硬失败回执写入具体原因，供组件输出用户可读提示。
	EXPECT_EQ(ExApplyAxiomLoginReply(State, EExAxiomLoginReply::HARD_FAILURE, 1000, Freq, "Incorrect password."), EExAxiomLoginReply::HARD_FAILURE);
	EXPECT_TRUE(State.m_HardFailed);
	EXPECT_EQ(State.m_LastFailureReason, EExAxiomLoginFailureReason::WRONG_PASSWORD);

	// 不带文本时保持既有行为：硬失败但不写原因（NONE 走笼统兜底）。
	SExAxiomAutoLoginState NoTextState;
	NoTextState.m_Attempts = 1;
	NoTextState.m_WaitingReply = true;
	ExApplyAxiomLoginReply(NoTextState, EExAxiomLoginReply::HARD_FAILURE, 1000, Freq);
	EXPECT_EQ(NoTextState.m_LastFailureReason, EExAxiomLoginFailureReason::NONE);

	// 成功后清理失败原因，避免残留状态影响后续会话判断。
	SExAxiomAutoLoginState SuccessState;
	SuccessState.m_Attempts = 1;
	SuccessState.m_WaitingReply = true;
	SuccessState.m_LastFailureReason = EExAxiomLoginFailureReason::WRONG_PASSWORD;
	ExApplyAxiomLoginReply(SuccessState, EExAxiomLoginReply::SUCCESS, 1000, Freq);
	EXPECT_TRUE(SuccessState.m_Succeeded);
	EXPECT_EQ(SuccessState.m_LastFailureReason, EExAxiomLoginFailureReason::NONE);
}

TEST(ExAxiomDummyAutoLogin, BoundConnectionLogsInWithoutEnablingReconnect)
{
	SExAxiomDummyLoginState State;
	EXPECT_EQ(State.Update(false, true, true), EExAxiomDummyLoginAction::NONE);
	EXPECT_EQ(State.Update(true, true, false), EExAxiomDummyLoginAction::LOGIN);
	EXPECT_EQ(State.Update(true, true, false), EExAxiomDummyLoginAction::NONE);
	EXPECT_FALSE(State.m_ReconnectAllowed);
}

TEST(ExAxiomDummyAutoLogin, BoundReconnectLogsInAgainWithoutAutomaticConnection)
{
	SExAxiomDummyLoginState State;
	ASSERT_EQ(State.Update(true, true, false), EExAxiomDummyLoginAction::LOGIN);
	EXPECT_EQ(State.Update(false, true, true), EExAxiomDummyLoginAction::NONE);
	EXPECT_EQ(State.Update(true, true, false), EExAxiomDummyLoginAction::LOGIN);
}

TEST(ExAxiomDummyAutoLogin, HudConnectionRetainsAutomaticReconnectPolicy)
{
	SExAxiomDummyLoginState State;
	State.m_ReconnectAllowed = true;
	EXPECT_EQ(State.Update(false, true, false), EExAxiomDummyLoginAction::NONE);
	EXPECT_EQ(State.Update(false, true, true), EExAxiomDummyLoginAction::RECONNECT);
	EXPECT_EQ(State.Update(true, true, false), EExAxiomDummyLoginAction::LOGIN);
	EXPECT_EQ(State.Update(true, true, false), EExAxiomDummyLoginAction::NONE);
	EXPECT_EQ(State.Update(false, true, true), EExAxiomDummyLoginAction::RECONNECT);
	EXPECT_EQ(State.Update(true, true, false), EExAxiomDummyLoginAction::LOGIN);
}

TEST(ExAxiomDummyAutoLogin, ManualDisconnectAndNewServerClearReconnectIntent)
{
	SExAxiomDummyLoginState State;
	State.m_ReconnectAllowed = true;
	ASSERT_EQ(State.Update(true, true, false), EExAxiomDummyLoginAction::LOGIN);
	State = {};
	EXPECT_EQ(State.Update(false, true, true), EExAxiomDummyLoginAction::NONE);
	EXPECT_EQ(State.Update(true, true, false), EExAxiomDummyLoginAction::LOGIN);
}

TEST(ExAxiomDummyAutoLogin, MissingPasswordSkipsLoginAndReconnectUntilProvided)
{
	SExAxiomDummyLoginState State;
	State.m_ReconnectAllowed = true;
	EXPECT_EQ(State.Update(false, false, true), EExAxiomDummyLoginAction::NONE);
	EXPECT_EQ(State.Update(true, false, false), EExAxiomDummyLoginAction::NONE);
	EXPECT_EQ(State.Update(true, true, false), EExAxiomDummyLoginAction::LOGIN);
	EXPECT_EQ(State.Update(true, false, false), EExAxiomDummyLoginAction::NONE);
	EXPECT_EQ(State.Update(true, true, false), EExAxiomDummyLoginAction::LOGIN);
}

TEST(ExAxiomAutoLogin, SlowRetryStopsAfterTotalAttemptCap)
{
	// 慢速重试不再无限进行：总尝试次数到达上限后按硬失败停止。
	SExAxiomAutoLoginState State;
	State.m_Attempts = EXCLIENT_AXIOM_AUTO_LOGIN_TOTAL_MAX_ATTEMPTS;
	State.m_WaitingReply = true;
	ExScheduleAxiomAutoLoginRetry(State, 1000, 1000);
	EXPECT_TRUE(State.m_HardFailed);
	EXPECT_FALSE(State.m_WaitingReply);
	EXPECT_FALSE(ExUpdateAxiomAutoLoginState(State, 999999, 1000));
}

TEST(ExChatCommandPreview, BuildsWhisperPreviewFromTypedArguments)
{
	char aPreview[256];
	const ExChatCommandPreview::SCommandInfo *pNoCommand = nullptr;

	ASSERT_TRUE(ExChatCommandPreview::Build("/w Alice hello there", pNoCommand, aPreview, sizeof(aPreview)));
	EXPECT_STREQ(aPreview, "Whisper to Alice: hello there");

	ASSERT_TRUE(ExChatCommandPreview::Build("/whisper Alice", pNoCommand, aPreview, sizeof(aPreview)));
	EXPECT_STREQ(aPreview, "Whisper to Alice");

	ASSERT_TRUE(ExChatCommandPreview::Build("/w", pNoCommand, aPreview, sizeof(aPreview)));
	EXPECT_STREQ(aPreview, "Whisper: /w player message");
}

TEST(ExChatCommandPreview, KeepsQuotesAndBackslashesInWhisperBodies)
{
	char aPreview[256];

	ASSERT_TRUE(ExChatCommandPreview::Build(R"(/w "Alice West" "Take \route")", nullptr, aPreview, sizeof(aPreview)));
	EXPECT_STREQ(aPreview, R"(Whisper to Alice West: "Take \route")");

	ASSERT_TRUE(ExChatCommandPreview::Build(R"(/c "Take \route")", nullptr, aPreview, sizeof(aPreview)));
	EXPECT_STREQ(aPreview, R"(Reply to the last whisper target: "Take \route")");
}

TEST(ExChatCommandPreview, UsesServerCommandHelpTextWithParameterFormat)
{
	char aPreview[256];
	const ExChatCommandPreview::SCommandInfo Command = {"timeout", "<player> <seconds>", "Set the timeout of a player"};

	ASSERT_TRUE(ExChatCommandPreview::Build("/timeout Nameless 60", &Command, aPreview, sizeof(aPreview)));
	EXPECT_STREQ(aPreview, "Set the timeout of a player (/timeout <player> <seconds>)");
}

TEST(ExChatCommandPreview, FallsBackToUsageWhenServerHelpTextIsMissing)
{
	char aPreview[256];

	const ExChatCommandPreview::SCommandInfo CommandWithParams = {"teleport", "<x> <y>", ""};
	ASSERT_TRUE(ExChatCommandPreview::Build("/teleport", &CommandWithParams, aPreview, sizeof(aPreview)));
	EXPECT_STREQ(aPreview, "Usage: /teleport <x> <y>");

	const ExChatCommandPreview::SCommandInfo CommandWithoutParams = {"pause", "", ""};
	EXPECT_FALSE(ExChatCommandPreview::Build("/pause", &CommandWithoutParams, aPreview, sizeof(aPreview)));
	EXPECT_STREQ(aPreview, "");
}

TEST(ExChatCommandPreview, IgnoresInputThatIsNotASlashCommand)
{
	char aPreview[256];
	const ExChatCommandPreview::SCommandInfo *pNoCommand = nullptr;

	EXPECT_FALSE(ExChatCommandPreview::Build("hello everyone", pNoCommand, aPreview, sizeof(aPreview)));
	EXPECT_FALSE(ExChatCommandPreview::Build("/", pNoCommand, aPreview, sizeof(aPreview)));
	EXPECT_FALSE(ExChatCommandPreview::Build(nullptr, pNoCommand, aPreview, sizeof(aPreview)));
}

TEST(ExChatCommandPreview, UnquotesWholeQuotedArgument)
{
	char aPreview[256];
	const ExChatCommandPreview::SCommandInfo *pNoCommand = nullptr;

	ASSERT_TRUE(ExChatCommandPreview::Build("/save \"My Save\"", pNoCommand, aPreview, sizeof(aPreview)));
	EXPECT_STREQ(aPreview, "Save the team as My Save");

	ASSERT_TRUE(ExChatCommandPreview::Build("/lock 0", pNoCommand, aPreview, sizeof(aPreview)));
	EXPECT_STREQ(aPreview, "Unlock the team");
}

TEST(ExChatCommandPreview, OnlyUnescapesQuotesAndBackslashesInAQuotedArgument)
{
	char aPreview[256];

	// 旧版 MSVC 在宏参数里会把 raw string 的 \" 误当转义并提前结束字面量，先落到变量再比较。
	const char *pCommand = R"(/save "Route\West \"checkpoint\" \\ team")";
	ASSERT_TRUE(ExChatCommandPreview::Build(pCommand, nullptr, aPreview, sizeof(aPreview)));
	EXPECT_STREQ(aPreview, R"(Save the team as Route\West "checkpoint" \ team)");
}

TEST(ExChatCommandPreview, KeepsLongQuotedArgumentsWithinTheRestBuffer)
{
	const std::string Argument = std::string(140, 'a') + " tail";
	const std::string Input = "\"" + Argument + "\"";
	char aRest[ExChatCommandPreview::REST_LENGTH];

	ExChatCommandPreview::CopyRest(Input.c_str(), aRest, sizeof(aRest));
	EXPECT_STREQ(aRest, Argument.c_str());
}

TEST(ExChatCommandPreview, DistinguishesLockToggleFromExplicitUnlock)
{
	char aPreview[256];

	ASSERT_TRUE(ExChatCommandPreview::Build("/lock", nullptr, aPreview, sizeof(aPreview)));
	EXPECT_TRUE(str_startswith(aPreview, "Toggle team lock"));

	ASSERT_TRUE(ExChatCommandPreview::Build("/lock 00", nullptr, aPreview, sizeof(aPreview)));
	EXPECT_STREQ(aPreview, "Unlock the team");
}

TEST(ExChatCommandPreview, TruncatesCommandNamesAtUtf8CharacterBoundaries)
{
	char aName[4];

	ASSERT_TRUE(ExChatCommandPreview::ReadCommandName("/ab\xe4\xb8\xad", aName, sizeof(aName)));
	EXPECT_STREQ(aName, "ab");
}

TEST(ExChatCommandPreview, ReadsCommandNameForServerCommandLookup)
{
	char aName[ExChatCommandPreview::TOKEN_LENGTH];

	ASSERT_TRUE(ExChatCommandPreview::ReadCommandName("/pause", aName, sizeof(aName)));
	EXPECT_STREQ(aName, "pause");

	ASSERT_TRUE(ExChatCommandPreview::ReadCommandName("/say \"hi there\"", aName, sizeof(aName)));
	EXPECT_STREQ(aName, "say");

	EXPECT_FALSE(ExChatCommandPreview::ReadCommandName("/pause", aName, 0));
	EXPECT_FALSE(ExChatCommandPreview::ReadCommandName("pause", aName, sizeof(aName)));
	EXPECT_FALSE(ExChatCommandPreview::ReadCommandName("/", aName, sizeof(aName)));
	EXPECT_FALSE(ExChatCommandPreview::ReadCommandName(nullptr, aName, sizeof(aName)));
}

TEST(ExChatSecurity, SensitiveLoginBypassesTheOrdinaryHistoryAndTranslationEntry)
{
	int SensitiveSends = 0;
	int OrdinaryEntries = 0;
	const auto SendSensitive = [&] {
		++SensitiveSends;
		return true;
	};
	const auto SendOrdinary = [&] {
		++OrdinaryEntries;
		return CChat::EChatSendResult::QUEUED;
	};
	for(const char *pLine : {"/login secret", " \t/LOGIN secret", "/login\tsecret"})
	{
		SCOPED_TRACE(pLine);
		EXPECT_EQ(CChat::DispatchChatMessage(pLine, SendSensitive, SendOrdinary), CChat::EChatSendResult::SENT);
	}
	EXPECT_EQ(SensitiveSends, 3);
	EXPECT_EQ(OrdinaryEntries, 0);
	const auto RejectOrdinary = [&] {
		++OrdinaryEntries;
		return CChat::EChatSendResult::REJECTED;
	};
	EXPECT_EQ(CChat::DispatchChatMessage("ordinary", SendSensitive, RejectOrdinary), CChat::EChatSendResult::REJECTED);
	EXPECT_EQ(OrdinaryEntries, 1);
	EXPECT_EQ(SensitiveSends, 3);
}

TEST(ExChatSecurity, EmptyInputDoesNotEnterEitherSendingPath)
{
	int Calls = 0;
	const auto SendSensitive = [&] {
		++Calls;
		return true;
	};
	const auto SendOrdinary = [&] {
		++Calls;
		return CChat::EChatSendResult::QUEUED;
	};
	for(const char *pLine : {static_cast<const char *>(nullptr), ""})
		EXPECT_EQ(CChat::DispatchChatMessage(pLine, SendSensitive, SendOrdinary), CChat::EChatSendResult::REJECTED);
	EXPECT_EQ(Calls, 0);
}

TEST(ExChatSecurity, FailedSensitiveSendIsRejectedWithoutEnteringQueueOrHistory)
{
	int Attempts = 0;
	int OrdinaryEntries = 0;
	bool Available = false;
	const auto SendSensitive = [&] {
		++Attempts;
		return Available;
	};
	const auto SendOrdinary = [&] {
		++OrdinaryEntries;
		return CChat::EChatSendResult::QUEUED;
	};
	EXPECT_EQ(CChat::DispatchChatMessage("/login secret", SendSensitive, SendOrdinary), CChat::EChatSendResult::REJECTED);
	EXPECT_EQ(Attempts, 1);
	EXPECT_EQ(OrdinaryEntries, 0);

	Available = true;
	EXPECT_EQ(CChat::DispatchChatMessage("/login secret", SendSensitive, SendOrdinary), CChat::EChatSendResult::SENT);
	EXPECT_EQ(Attempts, 2);
	EXPECT_EQ(OrdinaryEntries, 0);
}
