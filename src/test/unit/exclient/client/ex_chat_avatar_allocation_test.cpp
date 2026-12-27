#include <game/client/components/exclient/ex_chat_avatar.h>

#include <gtest/gtest.h>
#include <test/support/prediction_allocation_failure.h>

#include <memory>

TEST(ExChatAvatarAllocation, FailedSnapshotLeavesExportAvatarUnsetAndAllowsRetry)
{
	CTeeRenderInfo Info;
	const auto pSkin = std::make_shared<ExChatAvatar::SSource>();
	Info.m_OriginalRenderSkin.m_ExChatAvatar = pSkin;

	std::shared_ptr<const ExChatAvatar::SSnapshot> pSnapshot;
	bool FailedAllocation;
	{
		CPredictionAllocationFailure Fault;
		pSnapshot = ExChatAvatar::Capture(Info);
		FailedAllocation = Fault.Triggered();
	}
	EXPECT_TRUE(FailedAllocation);
	EXPECT_EQ(pSnapshot, nullptr);

	pSnapshot = ExChatAvatar::Capture(Info);
	ASSERT_NE(pSnapshot, nullptr);
	EXPECT_EQ(pSnapshot->m_apParts[protocol7::SKINPART_BODY], pSkin);
}
