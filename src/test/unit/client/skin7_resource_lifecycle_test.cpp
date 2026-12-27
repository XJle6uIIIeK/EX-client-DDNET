#include <game/client/components/exclient/skin7_resource_lifecycle.h>

#include <gtest/gtest.h>

namespace
{
	using EAction = CExSkin7ResourceLifecycle::EAction;
}

TEST(Skin7ResourceLifecycle, NormalStartupAndAllSixupFalseStatesDoNotLoad)
{
	CExSkin7ResourceLifecycle Lifecycle;
	// 原回归触发点：启动进入服务器列表就调用 Refresh，随后后台完成时同步扫盘。
	for(int State = IClient::STATE_OFFLINE; State <= IClient::STATE_RESTARTING; ++State)
	{
		SCOPED_TRACE(State);
		EXPECT_FALSE(ExNeedsSkin7Resources(State, false));
		EXPECT_EQ(Lifecycle.Update(State, false), EAction::NONE);
		EXPECT_FALSE(Lifecycle.BeginRefresh(State, false));
	}
}

TEST(Skin7ResourceLifecycle, OfflineServerListDoesNotLoadEvenWithAStaleSixupFlag)
{
	CExSkin7ResourceLifecycle Lifecycle;
	// 列表包含 0.7 服务器、或连接结束时 Sixup 尚未清除，都不是资源加载授权。
	for(const int State : {IClient::STATE_OFFLINE, IClient::STATE_QUITTING, IClient::STATE_RESTARTING})
	{
		SCOPED_TRACE(State);
		EXPECT_EQ(Lifecycle.Update(State, true), EAction::NONE);
		EXPECT_FALSE(Lifecycle.BeginRefresh(State, true));
	}
}

TEST(Skin7ResourceLifecycle, ActualSixupConnectionStartsOnceAcrossLoadingAndOnlineFrames)
{
	CExSkin7ResourceLifecycle Lifecycle;
	EXPECT_EQ(Lifecycle.Update(IClient::STATE_CONNECTING, true), EAction::LOAD);
	for(const int State : {IClient::STATE_CONNECTING, IClient::STATE_LOADING, IClient::STATE_ONLINE, IClient::STATE_ONLINE})
		EXPECT_EQ(Lifecycle.Update(State, true), EAction::NONE);
}

TEST(Skin7ResourceLifecycle, LeavingDuringLoadCancelsOnceAndReentryStartsANewLoad)
{
	CExSkin7ResourceLifecycle Lifecycle;
	ASSERT_EQ(Lifecycle.Update(IClient::STATE_CONNECTING, true), EAction::LOAD);
	EXPECT_EQ(Lifecycle.Update(IClient::STATE_OFFLINE, true), EAction::CANCEL);
	EXPECT_EQ(Lifecycle.Update(IClient::STATE_OFFLINE, false), EAction::NONE);
	// 退出后迟到的完成通知不能把已取消会话变为 READY。
	EXPECT_FALSE(Lifecycle.CompleteLoad());
	EXPECT_EQ(Lifecycle.Update(IClient::STATE_CONNECTING, true), EAction::LOAD);
	EXPECT_TRUE(Lifecycle.CompleteLoad());
}

TEST(Skin7ResourceLifecycle, SwitchingToSixupFalseCancelsPendingResources)
{
	CExSkin7ResourceLifecycle Lifecycle;
	ASSERT_EQ(Lifecycle.Update(IClient::STATE_ONLINE, true), EAction::LOAD);
	EXPECT_EQ(Lifecycle.Update(IClient::STATE_CONNECTING, false), EAction::CANCEL);
	EXPECT_EQ(Lifecycle.Update(IClient::STATE_ONLINE, false), EAction::NONE);
	EXPECT_EQ(Lifecycle.Update(IClient::STATE_ONLINE, true), EAction::LOAD);
}

TEST(Skin7ResourceLifecycle, ReadyResourcesRemainCachedWithoutOfflineWorkOrRepeatedLoads)
{
	CExSkin7ResourceLifecycle Lifecycle;
	ASSERT_EQ(Lifecycle.Update(IClient::STATE_CONNECTING, true), EAction::LOAD);
	ASSERT_TRUE(Lifecycle.CompleteLoad());
	EXPECT_EQ(Lifecycle.Update(IClient::STATE_OFFLINE, false), EAction::NONE);
	EXPECT_FALSE(Lifecycle.BeginRefresh(IClient::STATE_OFFLINE, false));
	EXPECT_EQ(Lifecycle.Update(IClient::STATE_ONLINE, false), EAction::NONE);
	EXPECT_EQ(Lifecycle.Update(IClient::STATE_CONNECTING, true), EAction::NONE);
}

TEST(Skin7ResourceLifecycle, ExplicitRefreshIsAllowedOnlyInsideSixupContext)
{
	CExSkin7ResourceLifecycle Lifecycle;
	ASSERT_TRUE(Lifecycle.BeginRefresh(IClient::STATE_ONLINE, true));
	ASSERT_TRUE(Lifecycle.CompleteLoad());
	ASSERT_TRUE(Lifecycle.BeginRefresh(IClient::STATE_ONLINE, true));
	EXPECT_EQ(Lifecycle.Update(IClient::STATE_OFFLINE, false), EAction::CANCEL);
}

TEST(Skin7ResourceLifecycle, SixupDemoLoadsResourcesToPreservePlaybackCompatibility)
{
	CExSkin7ResourceLifecycle Lifecycle;
	EXPECT_EQ(Lifecycle.Update(IClient::STATE_DEMOPLAYBACK, true), EAction::LOAD);
	EXPECT_EQ(Lifecycle.Update(IClient::STATE_DEMOPLAYBACK, true), EAction::NONE);
	EXPECT_EQ(Lifecycle.Update(IClient::STATE_OFFLINE, false), EAction::CANCEL);
}

TEST(Skin7ResourceLifecycle, DeferredRefreshPreservesReadyCacheUntilNewRequestIsAccepted)
{
	CExSkin7ResourceLifecycle Lifecycle;
	ASSERT_TRUE(Lifecycle.BeginRefresh(IClient::STATE_ONLINE, true));
	ASSERT_TRUE(Lifecycle.CompleteLoad());
	ASSERT_TRUE(Lifecycle.RequestRefresh(IClient::STATE_ONLINE, true));
	EXPECT_EQ(Lifecycle.Update(IClient::STATE_ONLINE, true), EAction::NONE);
	EXPECT_EQ(Lifecycle.Update(IClient::STATE_OFFLINE, false), EAction::NONE);
	EXPECT_EQ(Lifecycle.Update(IClient::STATE_CONNECTING, true), EAction::NONE);
}

TEST(Skin7ResourceLifecycle, DeferredInitialRequestStillCancelsWhenSixupContextEnds)
{
	CExSkin7ResourceLifecycle Lifecycle;
	ASSERT_TRUE(Lifecycle.RequestRefresh(IClient::STATE_LOADING, true));
	EXPECT_EQ(Lifecycle.Update(IClient::STATE_LOADING, true), EAction::NONE);
	EXPECT_EQ(Lifecycle.Update(IClient::STATE_OFFLINE, false), EAction::CANCEL);
	EXPECT_EQ(Lifecycle.Update(IClient::STATE_CONNECTING, true), EAction::LOAD);
}

TEST(Skin7ResourceLifecycle, AcceptedDeferredRefreshReplacesReadyStateWithCancellableLoad)
{
	CExSkin7ResourceLifecycle Lifecycle;
	ASSERT_TRUE(Lifecycle.BeginRefresh(IClient::STATE_ONLINE, true));
	ASSERT_TRUE(Lifecycle.CompleteLoad());
	ASSERT_TRUE(Lifecycle.RequestRefresh(IClient::STATE_ONLINE, true));
	ASSERT_TRUE(Lifecycle.BeginRefresh(IClient::STATE_ONLINE, true));
	EXPECT_EQ(Lifecycle.Update(IClient::STATE_OFFLINE, false), EAction::CANCEL);
}

TEST(Skin7ResourceLifecycle, IneligibleDeferredRequestDoesNotDiscardReadyCache)
{
	CExSkin7ResourceLifecycle Lifecycle;
	ASSERT_TRUE(Lifecycle.BeginRefresh(IClient::STATE_ONLINE, true));
	ASSERT_TRUE(Lifecycle.CompleteLoad());
	EXPECT_FALSE(Lifecycle.RequestRefresh(IClient::STATE_OFFLINE, true));
	EXPECT_FALSE(Lifecycle.RequestRefresh(IClient::STATE_ONLINE, false));
	EXPECT_EQ(Lifecycle.Update(IClient::STATE_OFFLINE, false), EAction::NONE);
}
