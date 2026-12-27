#include <game/client/components/exclient/ex_presence_prepare.h>
#include <game/client/components/exclient/exclient_utils.h>

#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>

TEST(ExPresencePrepare, SuccessfulPreparationPublishesCompleteResult)
{
	SExTitlePresenceParseResult Out;
	ASSERT_TRUE(TryPrepareExPresenceResult(Out, [](auto &Candidate) {
		Candidate.m_Parsed = true;
		Candidate.m_ServerTime = 1000;
		Candidate.m_vPresences.push_back({3, "Name", "Title", "gold", 10, EExSponsorChatStyle::NONE, {}});
		return true;
	}));
	EXPECT_TRUE(Out.m_Parsed);
	EXPECT_EQ(Out.m_ServerTime, 1000);
	ASSERT_EQ(Out.m_vPresences.size(), 1u);
	EXPECT_EQ(Out.m_vPresences.front().m_Title, "Title");
}

TEST(ExPresencePrepare, RejectedPartialCandidateLeavesEmptyDeveloperOutput)
{
	SExDeveloperPresenceParseResult Out{true, 500, {SExDeveloperPresence{}}};
	EXPECT_FALSE(TryPrepareExPresenceResult(Out, [](auto &Candidate) {
		Candidate.m_Parsed = true;
		Candidate.m_ServerTime = 1000;
		Candidate.m_vPresences.emplace_back();
		return false;
	}));
	EXPECT_FALSE(Out.m_Parsed);
	EXPECT_EQ(Out.m_ServerTime, 0);
	EXPECT_TRUE(Out.m_vPresences.empty());
}

TEST(ExPresencePrepare, AllocationExceptionDoesNotPublishParsedTimeOrPrefix)
{
	SExTitlePresenceParseResult Out{true, 500, {SExTitlePresence{}}};
	EXPECT_FALSE(TryPrepareExPresenceResult(Out, [](auto &Candidate) -> bool {
		Candidate.m_Parsed = true;
		Candidate.m_ServerTime = 1000;
		Candidate.m_vPresences.emplace_back();
		throw std::bad_alloc();
	}));
	EXPECT_FALSE(Out.m_Parsed);
	EXPECT_EQ(Out.m_ServerTime, 0);
	EXPECT_TRUE(Out.m_vPresences.empty());
}

TEST(ExPresencePrepare, FailedCandidateReleasesItsOwnedResource)
{
	struct SOwnedResult
	{
		std::shared_ptr<int> m_pResource;
	};
	SOwnedResult Out;
	std::weak_ptr<int> Resource;
	EXPECT_FALSE(TryPrepareExPresenceResult(Out, [&](auto &Candidate) -> bool {
		Candidate.m_pResource = std::make_shared<int>(7);
		Resource = Candidate.m_pResource;
		throw std::bad_alloc();
	}));
	EXPECT_EQ(Out.m_pResource, nullptr);
	EXPECT_TRUE(Resource.expired());
}

TEST(ExPresencePrepare, SuccessfulPreparationCanFollowAllocationFailure)
{
	SExDeveloperPresenceParseResult Out;
	ASSERT_FALSE(TryPrepareExPresenceResult(Out, [](auto &) -> bool { throw std::bad_alloc(); }));
	ASSERT_TRUE(TryPrepareExPresenceResult(Out, [](auto &Candidate) {
		Candidate.m_Parsed = true;
		Candidate.m_ServerTime = 2000;
		return true;
	}));
	EXPECT_TRUE(Out.m_Parsed);
	EXPECT_EQ(Out.m_ServerTime, 2000);
}

TEST(ExPresencePrepare, SuccessfulEmptySnapshotDiffersFromFailedPreparation)
{
	SExTitlePresenceParseResult Out;
	ASSERT_TRUE(TryPrepareExPresenceResult(Out, [](auto &Candidate) {
		Candidate.m_Parsed = true;
		Candidate.m_ServerTime = 1000;
		return true;
	}));
	EXPECT_TRUE(Out.m_Parsed);
	EXPECT_EQ(Out.m_ServerTime, 1000);
	EXPECT_TRUE(Out.m_vPresences.empty());
	ASSERT_FALSE(TryPrepareExPresenceResult(Out, [](auto &) { return false; }));
	EXPECT_FALSE(Out.m_Parsed);
	EXPECT_EQ(Out.m_ServerTime, 0);
}

TEST(ExPresencePrepare, UnexpectedLogicExceptionsAreNotHidden)
{
	SExTitlePresenceParseResult Out;
	EXPECT_THROW(TryPrepareExPresenceResult(Out, [](auto &) -> bool { throw std::logic_error("unexpected"); }), std::logic_error);
	EXPECT_FALSE(Out.m_Parsed);
}
