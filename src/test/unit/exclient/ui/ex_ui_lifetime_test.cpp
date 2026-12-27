#include <game/client/ExUi/ExUiLifetime.h>

#include <gtest/gtest.h>

#include <memory>
#include <new>

TEST(ExUiLifetime, EmptyReferenceIsNotAlive)
{
	const CExUiLifetime::CWeakRef Reference;
	EXPECT_FALSE(Reference.IsAlive());
}

TEST(ExUiLifetime, PendingReferenceExpiresWhenOwnerIsDestroyed)
{
	CExUiLifetime::CWeakRef Request;
	{
		CExUiLifetime Element;
		Request = Element.WeakRef();
		ASSERT_TRUE(Request.IsAlive());
	}
	EXPECT_FALSE(Request.IsAlive());
}

TEST(ExUiLifetime, CopiedRequestsDoNotKeepOwnerAlive)
{
	auto pElement = std::make_unique<CExUiLifetime>();
	const auto FirstRequest = pElement->WeakRef();
	const auto SecondRequest = FirstRequest;
	const auto RepeatedRequest = pElement->WeakRef();
	ASSERT_TRUE(SecondRequest.IsAlive());
	ASSERT_TRUE(RepeatedRequest.IsAlive());
	pElement.reset();
	EXPECT_FALSE(FirstRequest.IsAlive());
	EXPECT_FALSE(SecondRequest.IsAlive());
	EXPECT_FALSE(RepeatedRequest.IsAlive());
}

TEST(ExUiLifetime, ReusingOwnerAddressDoesNotReviveExpiredRequests)
{
	alignas(CExUiLifetime) unsigned char aStorage[sizeof(CExUiLifetime)];
	CExUiLifetime *pFirstElement = new(aStorage) CExUiLifetime();
	const auto OldRequest = pFirstElement->WeakRef();
	pFirstElement->~CExUiLifetime();
	ASSERT_FALSE(OldRequest.IsAlive());

	CExUiLifetime *pNewElement = new(aStorage) CExUiLifetime();
	const auto NewRequest = pNewElement->WeakRef();
	EXPECT_FALSE(OldRequest.IsAlive());
	EXPECT_TRUE(NewRequest.IsAlive());
	pNewElement->~CExUiLifetime();
	EXPECT_FALSE(NewRequest.IsAlive());
}
