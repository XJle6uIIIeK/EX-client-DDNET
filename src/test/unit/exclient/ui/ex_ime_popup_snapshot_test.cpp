#include <game/client/ex_ime_manager.h>

#include <gtest/gtest.h>
#include <test/support/ex_ime_test_input.h>

#include <limits>
#include <new>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{
	class ExImePopupBuild : public ::testing::Test
	{
	protected:
		SExImeCandidateList m_Candidates{{"候选", "第二项"}, 1, 10, 5, 23};
		ex_ui_test::CTestImeInput m_Input{m_Candidates};
		const vec2 m_Anchor{320.0f, 180.0f};
	};

	SExImePopupState VisibleState(const char *pText)
	{
		SExImePopupState State;
		State.m_Visible = true;
		State.m_Composition = "composition";
		State.m_vCandidates = {pText};
		State.m_SelectedIndex = 0;
		State.m_PageIndex = 2;
		State.m_PageCount = 5;
		State.m_AnchorScreen = vec2(320.0f, 180.0f);
		State.m_LineHeightScreen = 18.0f;
		return State;
	}
}

TEST_F(ExImePopupBuild, SnapshotOwnsTextAndRetainsPageAndAnchorMetadata)
{
	m_Input.m_Composition = "ni hao";
	const auto Result = ExImeBuildPopupState(&m_Input, true, m_Anchor, 18.0f);
	ASSERT_TRUE(Result.has_value());
	m_Candidates.m_vCandidates.clear();
	m_Input.m_Composition.clear();
	EXPECT_TRUE(ExImeHasPopupContent(*Result));
	EXPECT_EQ(Result->m_Composition, "ni hao");
	EXPECT_EQ(Result->m_vCandidates, (std::vector<std::string>{"候选", "第二项"}));
	EXPECT_EQ(Result->m_SelectedIndex, 1);
	EXPECT_EQ(Result->m_PageIndex, 2);
	EXPECT_EQ(Result->m_PageCount, 5);
	EXPECT_FLOAT_EQ(Result->m_AnchorScreen.x, 320.0f);
	EXPECT_FLOAT_EQ(Result->m_AnchorScreen.y, 180.0f);
	EXPECT_FLOAT_EQ(Result->m_LineHeightScreen, 18.0f);
}

TEST_F(ExImePopupBuild, DisabledInputDoesNotReadOrCopyText)
{
	int Copies = 0;
	const auto Copy = [&](const char *pText) {
		++Copies;
		return std::string(pText);
	};
	const auto Result = ExImeBuildPopupState(&m_Input, false, m_Anchor, 18.0f, Copy);
	ASSERT_TRUE(Result.has_value());
	EXPECT_TRUE(Result->m_Disabled);
	EXPECT_FALSE(ExImeHasPopupContent(*Result));
	EXPECT_EQ(Copies, 0);
	EXPECT_EQ(m_Input.m_CandidateCountReads, 0);
	EXPECT_EQ(m_Input.m_CandidateReads, 0);
}

TEST_F(ExImePopupBuild, MissingInputBuildsADisabledStateWithoutCopying)
{
	int Copies = 0;
	const auto Result = ExImeBuildPopupState(nullptr, true, m_Anchor, 18.0f, [&](const char *pText) {
		++Copies;
		return std::string(pText);
	});
	ASSERT_TRUE(Result.has_value());
	EXPECT_TRUE(Result->m_Disabled);
	EXPECT_FALSE(ExImeHasPopupContent(*Result));
	EXPECT_EQ(Copies, 0);
}

TEST_F(ExImePopupBuild, EmptyCandidatesDoNotCopyTheComposition)
{
	m_Candidates.m_vCandidates.clear();
	m_Input.m_Composition = "composition without candidates";
	int Copies = 0;
	const auto Result = ExImeBuildPopupState(&m_Input, true, m_Anchor, 18.0f, [&](const char *pText) {
		++Copies;
		return std::string(pText);
	});
	ASSERT_TRUE(Result.has_value());
	EXPECT_FALSE(Result->m_Disabled);
	EXPECT_FALSE(Result->m_Visible);
	EXPECT_TRUE(Result->m_Composition.empty());
	EXPECT_EQ(Copies, 0);
	EXPECT_EQ(m_Input.m_CandidateReads, 0);
}

TEST_F(ExImePopupBuild, EmptyCompositionStillShowsTheCandidatePage)
{
	m_Input.m_Composition.clear();
	m_Candidates.m_SelectedIndex = -1;
	const auto Result = ExImeBuildPopupState(&m_Input, true, m_Anchor, 18.0f);
	ASSERT_TRUE(Result.has_value());
	EXPECT_TRUE(ExImeHasPopupContent(*Result));
	EXPECT_EQ(Result->m_SelectedIndex, 0);
	EXPECT_EQ(Result->m_vCandidates, m_Candidates.m_vCandidates);
}

TEST_F(ExImePopupBuild, PageKeepsCandidatesBeyondTheDrawingViewport)
{
	m_Candidates.m_vCandidates.clear();
	for(int i = 0; i < 20; ++i)
		m_Candidates.m_vCandidates.push_back("candidate " + std::to_string(i));
	m_Candidates.m_SelectedIndex = 19;
	const auto Result = ExImeBuildPopupState(&m_Input, true, m_Anchor, 18.0f);
	ASSERT_TRUE(Result.has_value());
	EXPECT_EQ(Result->m_vCandidates, m_Candidates.m_vCandidates);
	EXPECT_EQ(Result->m_SelectedIndex, 19);
	EXPECT_EQ(m_Input.m_CandidateReads, 20);
}

TEST_F(ExImePopupBuild, UnevenPagesUseTheInputPageIndexAndCount)
{
	m_Candidates.m_PageStart = 10;
	m_Candidates.m_PageSize = 2;
	m_Candidates.m_TotalCount = 12;
	m_Candidates.m_PageIndex = 2;
	m_Candidates.m_PageCount = 3;
	const auto Result = ExImeBuildPopupState(&m_Input, true, m_Anchor, 18.0f);
	ASSERT_TRUE(Result.has_value());
	EXPECT_EQ(Result->m_PageCount, 3);
	EXPECT_EQ(Result->m_PageIndex, 2);
	EXPECT_EQ(Result->m_vCandidates, m_Candidates.m_vCandidates);
}

TEST_F(ExImePopupBuild, ExplicitPageIndexIsClampedToThePublishedPageCount)
{
	m_Candidates.m_PageIndex = std::numeric_limits<int>::max();
	m_Candidates.m_PageCount = 3;
	const auto Result = ExImeBuildPopupState(&m_Input, true, m_Anchor, 18.0f);
	ASSERT_TRUE(Result.has_value());
	EXPECT_EQ(Result->m_PageCount, 3);
	EXPECT_EQ(Result->m_PageIndex, 2);
}

TEST_F(ExImePopupBuild, ExplicitSinglePageHasNoPageLabel)
{
	m_Candidates.m_PageIndex = 0;
	m_Candidates.m_PageCount = 1;
	const auto Result = ExImeBuildPopupState(&m_Input, true, m_Anchor, 18.0f);
	ASSERT_TRUE(Result.has_value());
	EXPECT_EQ(Result->m_PageCount, 0);
	EXPECT_EQ(Result->m_PageIndex, -1);
	EXPECT_TRUE(ExImeHasPopupContent(*Result));
}

TEST_F(ExImePopupBuild, LargePageMetadataDoesNotOverflowThePageCount)
{
	constexpr int Max = std::numeric_limits<int>::max();
	m_Candidates.m_vCandidates = {"last candidate"};
	m_Candidates.m_TotalCount = Max;
	m_Candidates.m_PageStart = Max - 1;
	for(const auto &Counts : {std::pair{Max - 1, 2}, std::pair{1, Max}})
	{
		SCOPED_TRACE(Counts.first);
		m_Candidates.m_PageSize = Counts.first;
		const auto Result = ExImeBuildPopupState(&m_Input, true, m_Anchor, 18.0f);
		ASSERT_TRUE(Result.has_value());
		EXPECT_EQ(Result->m_PageCount, Counts.second);
		EXPECT_EQ(Result->m_PageIndex, Counts.second - 1);
	}
}

TEST_F(ExImePopupBuild, MetadataWithoutMultiplePagesHasNoPageLabel)
{
	for(const auto &Counts : {std::pair{0, 9}, std::pair{-1, 9}, std::pair{5, 5}, std::pair{5, 3}, std::pair{5, 0}})
	{
		SCOPED_TRACE(::testing::Message() << Counts.first << ":" << Counts.second);
		m_Candidates.m_PageSize = Counts.first;
		m_Candidates.m_TotalCount = Counts.second;
		const auto Result = ExImeBuildPopupState(&m_Input, true, m_Anchor, 18.0f);
		ASSERT_TRUE(Result.has_value());
		EXPECT_EQ(Result->m_PageCount, 0);
		EXPECT_EQ(Result->m_PageIndex, -1);
	}
}

TEST_F(ExImePopupBuild, CompositionCopyExceptionsReturnNoSnapshot)
{
	for(int Kind : {0, 1, 2})
	{
		SCOPED_TRACE(Kind);
		std::optional<SExImePopupState> Result;
		EXPECT_NO_THROW(Result = ExImeBuildPopupState(&m_Input, true, m_Anchor, 18.0f, [Kind](const char *) -> std::string {
			switch(Kind)
			{
			case 0: throw std::bad_alloc();
			case 1: throw std::length_error("IME presentation copy");
			default: throw 7;
			}
		}));
		EXPECT_FALSE(Result.has_value());
	}
	EXPECT_EQ(m_Input.m_CandidateReads, 0);
}

TEST_F(ExImePopupBuild, CandidateCopyFailureDoesNotPublishThePreparedPrefix)
{
	int Copies = 0;
	std::optional<SExImePopupState> Result;
	EXPECT_NO_THROW(Result = ExImeBuildPopupState(&m_Input, true, m_Anchor, 18.0f, [&](const char *pText) {
		if(++Copies == 3)
			throw std::bad_alloc();
		return std::string(pText);
	}));
	EXPECT_FALSE(Result.has_value());
	EXPECT_EQ(Copies, 3);
	EXPECT_EQ(m_Input.m_CandidateReads, 2);
	EXPECT_EQ(m_Candidates.m_vCandidates, (std::vector<std::string>{"候选", "第二项"}));
}

TEST(ExImePopupSnapshot, VisibleUpdateOwnsAndReplacesTheCompletePayload)
{
	CExImePopupSnapshot Snapshot;
	std::optional<SExImePopupState> State = VisibleState("first");
	EXPECT_EQ(Snapshot.Update(std::move(State)), CExImePopupSnapshot::EUpdateResult::VISIBLE);
	State->m_vCandidates = {"changed source"};
	State->m_Composition.clear();
	EXPECT_EQ(Snapshot.State().m_vCandidates, (std::vector<std::string>{"first"}));
	EXPECT_EQ(Snapshot.State().m_Composition, "composition");
	State = VisibleState("replacement");
	State->m_PageIndex = 4;
	EXPECT_EQ(Snapshot.Update(std::move(State)), CExImePopupSnapshot::EUpdateResult::VISIBLE);
	EXPECT_EQ(Snapshot.State().m_vCandidates, (std::vector<std::string>{"replacement"}));
	EXPECT_EQ(Snapshot.State().m_PageIndex, 4);
}

TEST(ExImePopupSnapshot, ClosingOrDisablingKeepsTheOwnedPageForFadeOut)
{
	for(bool Disabled : {false, true})
	{
		SCOPED_TRACE(Disabled);
		CExImePopupSnapshot Snapshot;
		ASSERT_EQ(Snapshot.Update(VisibleState("last page")), CExImePopupSnapshot::EUpdateResult::VISIBLE);
		std::optional<SExImePopupState> Hidden{SExImePopupState{}};
		Hidden->m_Disabled = Disabled;
		EXPECT_EQ(Snapshot.Update(std::move(Hidden)), CExImePopupSnapshot::EUpdateResult::HIDDEN);
		EXPECT_EQ(Snapshot.State().m_vCandidates, (std::vector<std::string>{"last page"}));
		EXPECT_EQ(Snapshot.State().m_PageIndex, 2);
		EXPECT_EQ(Snapshot.State().m_PageCount, 5);
		EXPECT_FLOAT_EQ(Snapshot.State().m_AnchorScreen.x, 320.0f);
	}
}

TEST(ExImePopupSnapshot, ResetDiscardsThePreviousCandidateAndComposition)
{
	CExImePopupSnapshot Snapshot;
	ASSERT_EQ(Snapshot.Update(VisibleState("old candidate")), CExImePopupSnapshot::EUpdateResult::VISIBLE);
	Snapshot.Reset();
	EXPECT_FALSE(ExImeHasPopupContent(Snapshot.State()));
	EXPECT_TRUE(Snapshot.State().m_Composition.empty());
	EXPECT_TRUE(Snapshot.State().m_vCandidates.empty());
	EXPECT_EQ(Snapshot.State().m_SelectedIndex, -1);
	EXPECT_EQ(Snapshot.State().m_PageIndex, -1);
	EXPECT_EQ(Snapshot.State().m_PageCount, 0);
	EXPECT_FLOAT_EQ(Snapshot.State().m_LineHeightScreen, 0.0f);
}
