#include <game/client/ExUi/ExVoteMenu.h>

#include <gtest/gtest.h>
#include <test/support/prediction_allocation_failure.h>

TEST(ExVoteMapLibraryMenu, FailedCatalogMergeLeavesTheOutputAvailableForRetry)
{
	std::vector<ExVoteMaps::SMap> vCatalog(1);
	vCatalog.front().m_Name = "New map";
	std::vector<ExVoteMaps::SMap> vCandidate(1);
	vCandidate.front().m_Name = "Old map";
	const auto *pOldMap = &vCandidate.front();
	bool Prepared;
	bool FailedAllocation;
	{
		CPredictionAllocationFailure Failure;
		Prepared = ExTryPrepareDdnetVoteMaps(vCatalog, nullptr, vCandidate);
		FailedAllocation = Failure.Triggered();
	}
	ASSERT_TRUE(FailedAllocation);
	EXPECT_FALSE(Prepared);
	ASSERT_EQ(vCandidate.size(), 1u);
	EXPECT_EQ(&vCandidate.front(), pOldMap);
	EXPECT_EQ(vCandidate.front().m_Name, "Old map");

	ASSERT_TRUE(ExTryPrepareDdnetVoteMaps(vCatalog, nullptr, vCandidate));
	ASSERT_EQ(vCandidate.size(), 1u);
	EXPECT_EQ(vCandidate.front().m_Name, "New map");
}

TEST(ExVoteMapLibraryMenu, FailedFilterDropsItsPrefixAndRetrySortsAllRows)
{
	std::vector<ExVoteMaps::SMap> vMaps(2);
	vMaps[0].m_Name = "Beta";
	vMaps[1].m_Name = "Alpha";
	std::vector<int> vRows;
	EXPECT_FALSE(ExTryRebuildVoteMapRows(vMaps, {}, ExVoteMaps::ESort::NAME, false, 0, vRows,
		[](const ExVoteMaps::SMap &Map, const ExVoteMaps::SFilter &) {
			if(Map.m_Name == "Alpha")
				throw std::bad_alloc();
			return true;
		}));
	EXPECT_TRUE(vRows.empty());

	ASSERT_TRUE(ExTryRebuildVoteMapRows(vMaps, {}, ExVoteMaps::ESort::NAME, false, 0, vRows,
		[](const ExVoteMaps::SMap &, const ExVoteMaps::SFilter &) { return true; }));
	EXPECT_EQ(vRows, (std::vector<int>{1, 0}));
}
