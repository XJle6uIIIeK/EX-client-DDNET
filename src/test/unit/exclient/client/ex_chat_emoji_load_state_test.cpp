#include <game/client/components/exclient/chat_emoji.h>

#include <gtest/gtest.h>
#include <test/support/prediction_allocation_failure.h>

namespace
{
	std::shared_ptr<CExChatEmojiLoadJob> EmptyJob()
	{
		return std::make_shared<CExChatEmojiLoadJob>([](CImageInfo &) {});
	}
}

TEST(ExChatEmojiLoadState, InvalidEnumsDoNotEnterTheQueue)
{
	CExChatEmojiLoadState State;
	EXPECT_FALSE(State.Request(EExChatEmoji::NONE));
	EXPECT_FALSE(State.Request(EExChatEmoji::COUNT));
	EXPECT_FALSE(State.Request(static_cast<EExChatEmoji>(-1)));
	EXPECT_EQ(State.PendingCount(), 0u);
}

TEST(ExChatEmojiLoadState, DuplicateRequestsKeepASingleQueueEntry)
{
	CExChatEmojiLoadState State;
	EXPECT_TRUE(State.Request(EExChatEmoji::LOVE));
	EXPECT_FALSE(State.Request(EExChatEmoji::LOVE));
	EXPECT_EQ(State.PendingCount(), 1u);
}

TEST(ExChatEmojiLoadState, EveryKnownEmojiCanBeQueuedWithoutAllocating)
{
	bool Triggered = false;
	size_t Requested = 0, Pending = 0;
	{
		CPredictionAllocationFailure Fault;
		CExChatEmojiLoadState State;
		for(size_t Index = 1; Index <= EX_CHAT_EMOJI_COUNT; ++Index)
			Requested += State.Request(static_cast<EExChatEmoji>(Index));
		Pending = State.PendingCount();
		Triggered = Fault.Triggered();
	}
	EXPECT_FALSE(Triggered);
	EXPECT_EQ(Requested, EX_CHAT_EMOJI_COUNT);
	EXPECT_EQ(Pending, EX_CHAT_EMOJI_COUNT);
}

TEST(ExChatEmojiLoadState, FactoryAllocationFailureKeepsTheFrontForRetry)
{
	CExChatEmojiLoadState State;
	State.Request(EExChatEmoji::LOVE);
	State.Request(EExChatEmoji::NO);
	EXPECT_FALSE(State.TryStart([](EExChatEmoji) -> std::shared_ptr<CExChatEmojiLoadJob> { throw std::bad_alloc(); }, [](const auto &) { return true; }));
	EXPECT_EQ(State.PendingCount(), 2u);
	EXPECT_FALSE(State.Job());
	EExChatEmoji Created = EExChatEmoji::NONE;
	ASSERT_TRUE(State.TryStart([&](EExChatEmoji Emoji) {
		Created = Emoji;
		return EmptyJob(); }, [](const auto &) { return true; }));
	EXPECT_EQ(Created, EExChatEmoji::LOVE);
	EXPECT_EQ(State.PendingCount(), 1u);
}

TEST(ExChatEmojiLoadState, NullCandidateDoesNotAdvanceOrSubmitTheRequest)
{
	CExChatEmojiLoadState State;
	State.Request(EExChatEmoji::LOVE);
	bool Submitted = false;
	EXPECT_FALSE(State.TryStart([](EExChatEmoji) { return std::shared_ptr<CExChatEmojiLoadJob>(); }, [&](const auto &) {
		Submitted = true;
		return true; }));
	EXPECT_FALSE(Submitted);
	EXPECT_EQ(State.PendingCount(), 1u);
	EXPECT_EQ(State.Loading(), EExChatEmoji::NONE);
}

TEST(ExChatEmojiLoadState, RejectedAdmissionDoesNotPublishACurrentJob)
{
	CExChatEmojiLoadState State;
	State.Request(EExChatEmoji::LOVE);
	auto pJob = EmptyJob();
	EXPECT_FALSE(State.TryStart([&](EExChatEmoji) { return pJob; }, [](const auto &) { return false; }));
	EXPECT_FALSE(State.Job());
	EXPECT_EQ(State.PendingCount(), 1u);
	ASSERT_TRUE(State.TryStart([&](EExChatEmoji) { return pJob; }, [](const auto &) { return true; }));
	EXPECT_EQ(State.Job(), pJob);
}

TEST(ExChatEmojiLoadState, AdmissionExceptionPreservesThePendingRequest)
{
	CExChatEmojiLoadState State;
	State.Request(EExChatEmoji::LOVE);
	auto pJob = EmptyJob();
	EXPECT_FALSE(State.TryStart([&](EExChatEmoji) { return pJob; }, [](const auto &) -> bool { throw std::length_error("admission"); }));
	EXPECT_FALSE(State.Job());
	EXPECT_EQ(State.PendingCount(), 1u);
}

TEST(ExChatEmojiLoadState, PublicationFollowsSuccessfulAdmission)
{
	CExChatEmojiLoadState State;
	State.Request(EExChatEmoji::LOVE);
	bool UnpublishedDuringAdmission = false;
	ASSERT_TRUE(State.TryStart([](EExChatEmoji) { return EmptyJob(); }, [&](const auto &) {
		UnpublishedDuringAdmission = !State.Job() && State.Loading() == EExChatEmoji::NONE && State.PendingCount() == 1;
		return true; }));
	EXPECT_TRUE(UnpublishedDuringAdmission);
	EXPECT_EQ(State.Loading(), EExChatEmoji::LOVE);
	EXPECT_EQ(State.PendingCount(), 0u);
}

TEST(ExChatEmojiLoadState, AnActiveJobPreventsAnotherCreation)
{
	CExChatEmojiLoadState State;
	State.Request(EExChatEmoji::LOVE);
	State.Request(EExChatEmoji::NO);
	ASSERT_TRUE(State.TryStart([](EExChatEmoji) { return EmptyJob(); }, [](const auto &) { return true; }));
	bool Created = false;
	EXPECT_FALSE(State.TryStart([&](EExChatEmoji) {
		Created = true;
		return EmptyJob(); }, [](const auto &) { return true; }));
	EXPECT_FALSE(Created);
	EXPECT_EQ(State.PendingCount(), 1u);
}

TEST(ExChatEmojiLoadState, ClearAllowsTheSameEmojiToBeRequestedAgain)
{
	CExChatEmojiLoadState State;
	State.Request(EExChatEmoji::LOVE);
	ASSERT_TRUE(State.TryStart([](EExChatEmoji) { return EmptyJob(); }, [](const auto &) { return true; }));
	State.Clear();
	EXPECT_FALSE(State.Job());
	EXPECT_EQ(State.Loading(), EExChatEmoji::NONE);
	EXPECT_TRUE(State.Request(EExChatEmoji::LOVE));
}

TEST(ExChatEmojiLoadState, PreparedJobAdmissionAndClearDoNotAllocate)
{
	auto pJob = EmptyJob();
	bool Started = false, Triggered = false;
	{
		CPredictionAllocationFailure Fault;
		CExChatEmojiLoadState State;
		State.Request(EExChatEmoji::LOVE);
		Started = State.TryStart([&](EExChatEmoji) { return pJob; }, [](const auto &) { return true; });
		State.Clear();
		Triggered = Fault.Triggered();
	}
	EXPECT_TRUE(Started);
	EXPECT_FALSE(Triggered);
}
