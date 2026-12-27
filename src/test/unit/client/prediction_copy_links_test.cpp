#include <game/client/prediction/copy_links.h>

#include <gtest/gtest.h>

#include <memory>

namespace
{
	// 测试节点只提供生产引用接口，关系建立、替换和解除全部调用生产实现。
	struct CNode
	{
		CNode *m_pParent = nullptr;
		CNode *m_pChild = nullptr;
		~CNode() { ExCopyLinks::Unlink(*this); }
	};
}

TEST(PredictionCopyLinks, AttachingEstablishesBothDirections)
{
	CNode Parent, Child;
	ExCopyLinks::Attach(Parent, Child);
	EXPECT_EQ(Parent.m_pChild, &Child);
	EXPECT_EQ(Child.m_pParent, &Parent);
	EXPECT_EQ(Parent.m_pParent, nullptr);
	EXPECT_EQ(Child.m_pChild, nullptr);
}

TEST(PredictionCopyLinks, ReplacingChildDetachesDisplacedCopy)
{
	CNode Parent, OldCopy, NewCopy;
	ExCopyLinks::Attach(Parent, OldCopy);
	ExCopyLinks::Attach(Parent, NewCopy);
	EXPECT_EQ(OldCopy.m_pParent, nullptr);
	EXPECT_EQ(Parent.m_pChild, &NewCopy);
	EXPECT_EQ(NewCopy.m_pParent, &Parent);
}

TEST(PredictionCopyLinks, ReparentingClearsTheOldParentsReference)
{
	CNode OldParent, NewParent, Copy;
	ExCopyLinks::Attach(OldParent, Copy);
	ExCopyLinks::Attach(NewParent, Copy);
	EXPECT_EQ(OldParent.m_pChild, nullptr);
	EXPECT_EQ(Copy.m_pParent, &NewParent);
	EXPECT_EQ(NewParent.m_pChild, &Copy);
}

TEST(PredictionCopyLinks, RepeatedAttachKeepsOneReciprocalPair)
{
	CNode Parent, Copy;
	ExCopyLinks::Attach(Parent, Copy);
	ExCopyLinks::Attach(Parent, Copy);
	EXPECT_EQ(Parent.m_pChild, &Copy);
	EXPECT_EQ(Copy.m_pParent, &Parent);
}

TEST(PredictionCopyLinks, DetachingStaleParentReferenceDoesNotClearCurrentChild)
{
	CNode Parent, Current, Stale;
	ExCopyLinks::Attach(Parent, Current);
	Stale.m_pParent = &Parent;
	ExCopyLinks::DetachParent(Stale);
	EXPECT_EQ(Stale.m_pParent, nullptr);
	EXPECT_EQ(Parent.m_pChild, &Current);
	EXPECT_EQ(Current.m_pParent, &Parent);
}

TEST(PredictionCopyLinks, DetachingStaleChildReferenceDoesNotClearCurrentParent)
{
	CNode Current, Child, Stale;
	ExCopyLinks::Attach(Current, Child);
	Stale.m_pChild = &Child;
	ExCopyLinks::DetachChild(Stale);
	EXPECT_EQ(Stale.m_pChild, nullptr);
	EXPECT_EQ(Current.m_pChild, &Child);
	EXPECT_EQ(Child.m_pParent, &Current);
}

TEST(PredictionCopyLinks, UnlinkingMiddleNodeDetachesBothNeighbors)
{
	CNode Parent, Middle, Child;
	ExCopyLinks::Attach(Parent, Middle);
	ExCopyLinks::Attach(Middle, Child);
	ExCopyLinks::Unlink(Middle);
	EXPECT_EQ(Parent.m_pChild, nullptr);
	EXPECT_EQ(Child.m_pParent, nullptr);
	EXPECT_EQ(Middle.m_pParent, nullptr);
	EXPECT_EQ(Middle.m_pChild, nullptr);
	ExCopyLinks::Unlink(Middle);
	EXPECT_EQ(Parent.m_pChild, nullptr);
	EXPECT_EQ(Child.m_pParent, nullptr);
}

TEST(PredictionCopyLinks, DestroyingDisplacedCopyKeepsReplacementConnected)
{
	CNode Parent, Replacement;
	auto OldCopy = std::make_unique<CNode>();
	ExCopyLinks::Attach(Parent, *OldCopy);
	ExCopyLinks::Attach(Parent, Replacement);
	OldCopy.reset();
	EXPECT_EQ(Parent.m_pChild, &Replacement);
	EXPECT_EQ(Replacement.m_pParent, &Parent);
}

TEST(PredictionCopyLinks, DestroyingParentClearsCurrentCopyAndLeavesDisplacedCopyDetached)
{
	CNode Displaced, Current;
	auto Parent = std::make_unique<CNode>();
	ExCopyLinks::Attach(*Parent, Displaced);
	ExCopyLinks::Attach(*Parent, Current);
	Parent.reset();
	EXPECT_EQ(Displaced.m_pParent, nullptr);
	EXPECT_EQ(Current.m_pParent, nullptr);
}

TEST(PredictionCopyLinks, DestroyingOldParentDoesNotBreakReparentedCopy)
{
	CNode NewParent, Copy;
	auto OldParent = std::make_unique<CNode>();
	ExCopyLinks::Attach(*OldParent, Copy);
	ExCopyLinks::Attach(NewParent, Copy);
	OldParent.reset();
	EXPECT_EQ(NewParent.m_pChild, &Copy);
	EXPECT_EQ(Copy.m_pParent, &NewParent);
}

TEST(PredictionCopyLinks, DestroyingChildClearsSurvivingParent)
{
	CNode Parent;
	auto Copy = std::make_unique<CNode>();
	ExCopyLinks::Attach(Parent, *Copy);
	Copy.reset();
	EXPECT_EQ(Parent.m_pChild, nullptr);
}

TEST(PredictionCopyLinks, SelfAttachDoesNotChangeAnExistingChain)
{
	CNode Parent, Middle, Child;
	ExCopyLinks::Attach(Parent, Middle);
	ExCopyLinks::Attach(Middle, Child);
	ExCopyLinks::Attach(Middle, Middle);
	EXPECT_EQ(Parent.m_pChild, &Middle);
	EXPECT_EQ(Middle.m_pParent, &Parent);
	EXPECT_EQ(Middle.m_pChild, &Child);
	EXPECT_EQ(Child.m_pParent, &Middle);
}
