#include <game/client/components/exclient/axiom_auto_login.h>

#include <gtest/gtest.h>

TEST(ExAxiomLoginReply, ExplicitCredentialFailuresNeedNoLoginOrPasswordPrefix)
{
	for(const char *pText : {
		    "incorrect token", "token incorrect", "invalid token", "token invalid", "wrong token", "token wrong",
		    "incorrect credential", "credential incorrect", "invalid credential", "credential invalid", "wrong credential", "credential wrong",
		    "凭证无效", "凭证错误", "憑證無效", "憑證錯誤", "令牌无效", "令牌错误", "令牌無效", "令牌錯誤",
		    "token 无效", "token 無效", "无效 token", "無效 token", "INVALID TOKEN"})
	{
		SCOPED_TRACE(pText);
		EXPECT_EQ(ExClassifyAxiomLoginReply(pText), EExAxiomLoginReply::HARD_FAILURE);
		EXPECT_EQ(ExClassifyAxiomLoginFailureReason(pText), EExAxiomLoginFailureReason::BAD_CREDENTIAL);
	}
}

TEST(ExAxiomLoginReply, ExplicitAlreadyOnlineFailureNeedsNoOtherLoginWords)
{
	EXPECT_EQ(ExClassifyAxiomLoginReply("Player already online."), EExAxiomLoginReply::HARD_FAILURE);
	EXPECT_EQ(ExClassifyAxiomLoginFailureReason("Player already online."), EExAxiomLoginFailureReason::ALREADY_IN_GAME);
}

TEST(ExAxiomLoginReply, InvalidCredentialReplyStopsTheWaitingAttemptAndLaterRetries)
{
	SExAxiomAutoLoginState State;
	ExMarkAxiomAutoLoginAttempt(State, 1000, 1000);
	const char *pReply = "Invalid token.";
	const auto Reply = ExClassifyAxiomLoginReply(pReply);
	EXPECT_EQ(ExApplyAxiomLoginReply(State, Reply, 1001, 1000, pReply), EExAxiomLoginReply::HARD_FAILURE);
	EXPECT_TRUE(State.m_HardFailed);
	EXPECT_FALSE(State.m_WaitingReply);
	EXPECT_FALSE(State.m_SlowRetryMode);
	EXPECT_EQ(State.m_LastFailureReason, EExAxiomLoginFailureReason::BAD_CREDENTIAL);
	EXPECT_EQ(State.m_NextTryTick, 0);
	EXPECT_FALSE(ExUpdateAxiomAutoLoginState(State, 1000000, 1000));
	EXPECT_EQ(State.m_Attempts, 1);
}

TEST(ExAxiomLoginReply, ExplicitSuccessStillTakesPriorityOverCredentialFailureWords)
{
	EXPECT_EQ(ExClassifyAxiomLoginReply("Login successful, previous token invalid."), EExAxiomLoginReply::SUCCESS);
	EXPECT_EQ(ExClassifyAxiomLoginReply("登录成功，之前令牌无效"), EExAxiomLoginReply::SUCCESS);
}

TEST(ExAxiomLoginReply, UnrecognizedTokenOrCredentialErrorsRemainUnrelated)
{
	for(const char *pText : {"Token expired.", "Token parsing failed.", "Credential database error.", "Your token balance changed."})
	{
		SCOPED_TRACE(pText);
		EXPECT_EQ(ExClassifyAxiomLoginReply(pText), EExAxiomLoginReply::IGNORE);
	}
}

TEST(ExAxiomLoginReply, LateCredentialFailureStopsAnAlreadyScheduledRetry)
{
	SExAxiomAutoLoginState State;
	ExMarkAxiomAutoLoginAttempt(State, 1000, 1000);
	ExScheduleAxiomAutoLoginRetry(State, 1001, 1000);
	ASSERT_FALSE(State.m_WaitingReply);
	ASSERT_GT(State.m_NextTryTick, 1001);
	const char *pReply = "令牌無效";
	EXPECT_EQ(ExApplyAxiomLoginReply(State, ExClassifyAxiomLoginReply(pReply), 1002, 1000, pReply), EExAxiomLoginReply::HARD_FAILURE);
	EXPECT_FALSE(ExUpdateAxiomAutoLoginState(State, 1000000, 1000));
	EXPECT_EQ(State.m_LastFailureReason, EExAxiomLoginFailureReason::BAD_CREDENTIAL);
}
