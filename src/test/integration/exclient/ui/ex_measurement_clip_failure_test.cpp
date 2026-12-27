#include <game/client/ExUi/SettingsCardMeasure.h>
#include <game/client/ExUi/SettingsMenuPrewarmScope.h>

#include <test/support/ex_real_ui_fixture.h>
#include <test/support/tracked_allocation_resource.h>

#include <new>

namespace
{
	// 内存域先构造、最后销毁，覆盖真实UI和其裁剪存储。
	class CClipMemoryOwner
	{
	protected:
		CTrackedAllocationResource m_Memory;
		~CClipMemoryOwner() { EXPECT_EQ(m_Memory.m_Live, 0); }
	};
}

class ExMeasurementClipFailure : public CClipMemoryOwner, public ex_ui_test::CRealUiFixture
{
	bool NeedsFreshTextRender() const override { return true; }
	const CUIRect m_Parent{20, 30, 240, 120};

protected:
	void FailNextAllocation() { m_Memory.m_FailAt = m_Memory.m_Allocations + 1; }
	void ExpectRect(const CUIRect &Actual, const CUIRect &Expected)
	{
		EXPECT_FLOAT_EQ(Actual.x, Expected.x);
		EXPECT_FLOAT_EQ(Actual.y, Expected.y);
		EXPECT_FLOAT_EQ(Actual.w, Expected.w);
		EXPECT_FLOAT_EQ(Actual.h, Expected.h);
	}
	// 不依赖标准库的vector增长倍率；填满当前容量后在下一次增长处拒绝。
	bool PrepareFullParentClipStorage()
	{
		m_Ui.ClipEnable(&m_Parent);
		FailNextAllocation();
		for(int Index = 0; Index < 128; ++Index)
		{
			try
			{
				m_Ui.ClipEnable(&m_Parent);
			}
			catch(const std::bad_alloc &)
			{
				m_Memory.m_FailAt = -1;
				return true;
			}
		}
		m_Memory.m_FailAt = -1;
		return false;
	}
	void TearDown() override
	{
		m_Memory.m_FailAt = -1;
		// 同时允许回归断言失败时清理真实存在的裁剪，不依据期望深度盲目pop。
		while(m_Ui.IsClipped())
			m_Ui.ClipDisable();
		CRealUiFixture::TearDown();
	}

public:
	ExMeasurementClipFailure() :
		CRealUiFixture(nullptr, &m_Memory) {}
};

TEST_F(ExMeasurementClipFailure, InitialAllocationFailureLeavesMeasurementInactiveAndCanRetry)
{
	FailNextAllocation();
	EXPECT_THROW(m_Ui.BeginRenderOnly(), std::bad_alloc);
	ASSERT_FALSE(m_Ui.MeasurementOnly());
	EXPECT_FALSE(m_Ui.RenderOnly());
	EXPECT_FALSE(m_Ui.DrawingSuppressed());
	EXPECT_FALSE(m_Ui.IsClipped());
	EXPECT_FALSE(Graphics().m_Clipped);
	EXPECT_EQ(Graphics().m_ClipChanges, 0);
	m_Memory.m_FailAt = -1;
	{
		CUiScopedMeasurement Measurement(&m_Ui);
		EXPECT_TRUE(m_Ui.MeasurementOnly());
		EXPECT_TRUE(Graphics().m_Clipped);
		EXPECT_FLOAT_EQ(Graphics().m_ClipRect.w, 0);
		EXPECT_FLOAT_EQ(Graphics().m_ClipRect.h, 0);
	}
	EXPECT_FALSE(m_Ui.MeasurementOnly());
	EXPECT_FALSE(m_Ui.IsClipped());
	EXPECT_FALSE(Graphics().m_Clipped);
}

TEST_F(ExMeasurementClipFailure, GuardConstructionFailureDoesNotRequireADestructorToRestoreDepth)
{
	FailNextAllocation();
	EXPECT_THROW({ CUiScopedMeasurement Measurement(&m_Ui); }, std::bad_alloc);
	EXPECT_FALSE(m_Ui.MeasurementOnly());
	EXPECT_FALSE(m_Ui.IsClipped());
	EXPECT_EQ(Graphics().m_ClipChanges, 0);
}

TEST_F(ExMeasurementClipFailure, NullAllocationResultLeavesMeasurementInactive)
{
	m_Memory.m_ReturnNull = true;
	FailNextAllocation();
	EXPECT_THROW(m_Ui.BeginRenderOnly(), std::bad_alloc);
	EXPECT_FALSE(m_Ui.MeasurementOnly());
	EXPECT_FALSE(m_Ui.IsClipped());
	EXPECT_FALSE(Graphics().m_Clipped);
}

TEST_F(ExMeasurementClipFailure, UnknownAllocatorExceptionLeavesMeasurementInactive)
{
	m_Memory.m_ThrowUnknown = true;
	FailNextAllocation();
	EXPECT_THROW(m_Ui.BeginRenderOnly(), int);
	EXPECT_FALSE(m_Ui.MeasurementOnly());
	EXPECT_FALSE(m_Ui.IsClipped());
	EXPECT_FALSE(Graphics().m_Clipped);
}

TEST_F(ExMeasurementClipFailure, FailedGrowthRetainsParentLogicalAndDeviceClipThenRetries)
{
	ASSERT_TRUE(PrepareFullParentClipStorage());
	const CUIRect Parent = *m_Ui.ClipArea();
	const CUIRect DeviceParent = Graphics().m_ClipRect;
	const int Changes = Graphics().m_ClipChanges;
	FailNextAllocation();
	EXPECT_THROW(m_Ui.BeginRenderOnly(), std::bad_alloc);
	ASSERT_FALSE(m_Ui.MeasurementOnly());
	ASSERT_TRUE(m_Ui.IsClipped());
	ExpectRect(*m_Ui.ClipArea(), Parent);
	ExpectRect(Graphics().m_ClipRect, DeviceParent);
	EXPECT_EQ(Graphics().m_ClipChanges, Changes);
	m_Memory.m_FailAt = -1;
	{
		CUiScopedMeasurement Measurement(&m_Ui);
		EXPECT_TRUE(m_Ui.MeasurementOnly());
		EXPECT_FLOAT_EQ(Graphics().m_ClipRect.w, 0);
		EXPECT_FLOAT_EQ(Graphics().m_ClipRect.h, 0);
	}
	EXPECT_FALSE(m_Ui.MeasurementOnly());
	ExpectRect(*m_Ui.ClipArea(), Parent);
	ExpectRect(Graphics().m_ClipRect, DeviceParent);
}

TEST_F(ExMeasurementClipFailure, FailurePreservesBackgroundModeWithoutPublishingMeasurement)
{
	ASSERT_TRUE(PrepareFullParentClipStorage());
	const CUIRect Parent = *m_Ui.ClipArea();
	m_Ui.BeginBackgroundRender();
	FailNextAllocation();
	EXPECT_THROW(m_Ui.BeginRenderOnly(), std::bad_alloc);
	EXPECT_FALSE(m_Ui.MeasurementOnly());
	EXPECT_TRUE(m_Ui.BackgroundRender());
	EXPECT_TRUE(m_Ui.RenderOnly());
	EXPECT_FALSE(m_Ui.DrawingSuppressed());
	ExpectRect(*m_Ui.ClipArea(), Parent);
	m_Ui.EndBackgroundRender();
	EXPECT_FALSE(m_Ui.RenderOnly());
}

TEST_F(ExMeasurementClipFailure, NestedMeasurementDoesNotAllocateOrReplaceTheOuterZeroClip)
{
	{
		CUiScopedMeasurement Outer(&m_Ui);
		const CUIRect Clip = *m_Ui.ClipArea();
		const int Allocations = m_Memory.m_Allocations;
		const int Changes = Graphics().m_ClipChanges;
		FailNextAllocation();
		{
			CUiScopedMeasurement Inner(&m_Ui);
			EXPECT_TRUE(m_Ui.MeasurementOnly());
			EXPECT_EQ(m_Memory.m_Allocations, Allocations);
			ExpectRect(*m_Ui.ClipArea(), Clip);
		}
		EXPECT_TRUE(m_Ui.MeasurementOnly());
		EXPECT_EQ(Graphics().m_ClipChanges, Changes);
		ExpectRect(*m_Ui.ClipArea(), Clip);
	}
	EXPECT_FALSE(m_Ui.MeasurementOnly());
	EXPECT_FALSE(m_Ui.IsClipped());
	EXPECT_FALSE(Graphics().m_Clipped);
}

TEST_F(ExMeasurementClipFailure, MeasuredContentExceptionRestoresParentAndBackgroundMode)
{
	ASSERT_TRUE(PrepareFullParentClipStorage());
	const CUIRect Parent = *m_Ui.ClipArea();
	const CUIRect DeviceParent = Graphics().m_ClipRect;
	m_Ui.BeginBackgroundRender();
	EXPECT_THROW(MeasureSettingsCardContent(&m_Ui, [](CUIRect &) { throw std::bad_alloc(); }, 240), std::bad_alloc);
	EXPECT_FALSE(m_Ui.MeasurementOnly());
	EXPECT_TRUE(m_Ui.BackgroundRender());
	ExpectRect(*m_Ui.ClipArea(), Parent);
	ExpectRect(Graphics().m_ClipRect, DeviceParent);
	m_Ui.EndBackgroundRender();
	EXPECT_FALSE(m_Ui.RenderOnly());
}

TEST_F(ExMeasurementClipFailure, TextPlanMeasurementExitsBeforeRestoringCollectionContext)
{
	bool Collecting = false, PendingActive = true;
	int Pending = 9, Page = 3;
	std::vector<int> vOriginal, vTemporary;
	std::vector<int> *pCollection = &vOriginal;
	{
		const CSettingsTextPlanValueRestore PageRestore(Page);
		const CSettingsTextPlanCollectionScope CollectionScope(Collecting, pCollection, PendingActive, Pending, vTemporary);
		Page = 19;
		RunSettingsTextPlanMeasurement(&m_Ui, [&] {
			EXPECT_TRUE(m_Ui.MeasurementOnly());
			EXPECT_TRUE(Collecting);
			EXPECT_EQ(pCollection, &vTemporary);
			Pending = 23;
		});
		EXPECT_FALSE(m_Ui.MeasurementOnly());
		EXPECT_TRUE(Collecting);
	}
	EXPECT_EQ(Page, 3);
	EXPECT_FALSE(Collecting);
	EXPECT_EQ(pCollection, &vOriginal);
	EXPECT_TRUE(PendingActive);
	EXPECT_EQ(Pending, 9);
}

TEST_F(ExMeasurementClipFailure, TextPlanRenderExceptionRestoresMeasurementCollectionAndParentClip)
{
	ASSERT_TRUE(PrepareFullParentClipStorage());
	const CUIRect Parent = *m_Ui.ClipArea();
	const CUIRect DeviceParent = Graphics().m_ClipRect;
	bool Collecting = false, PendingActive = true;
	int Pending = 9;
	std::vector<int> vOriginal, vTemporary;
	std::vector<int> *pCollection = &vOriginal;
	EXPECT_THROW({
		const CSettingsTextPlanCollectionScope CollectionScope(Collecting, pCollection, PendingActive, Pending, vTemporary);
		RunSettingsTextPlanMeasurement(&m_Ui, [&] {
			Pending = 23;
			throw 7;
		}); }, int);
	EXPECT_FALSE(m_Ui.MeasurementOnly());
	ExpectRect(*m_Ui.ClipArea(), Parent);
	ExpectRect(Graphics().m_ClipRect, DeviceParent);
	EXPECT_FALSE(Collecting);
	EXPECT_EQ(pCollection, &vOriginal);
	EXPECT_EQ(Pending, 9);
}

TEST_F(ExMeasurementClipFailure, TextPlanClipPreparationFailureRestoresCollectionWithoutRendering)
{
	bool Collecting = false, PendingActive = true, Rendered = false;
	int Pending = 9;
	std::vector<int> vOriginal, vTemporary;
	std::vector<int> *pCollection = &vOriginal;
	FailNextAllocation();
	EXPECT_THROW({
		const CSettingsTextPlanCollectionScope CollectionScope(Collecting, pCollection, PendingActive, Pending, vTemporary);
		RunSettingsTextPlanMeasurement(&m_Ui, [&] { Rendered = true; }); }, std::bad_alloc);
	EXPECT_FALSE(Rendered);
	EXPECT_FALSE(m_Ui.MeasurementOnly());
	EXPECT_FALSE(m_Ui.IsClipped());
	EXPECT_FALSE(Collecting);
	EXPECT_EQ(pCollection, &vOriginal);
	EXPECT_TRUE(PendingActive);
}

TEST_F(ExMeasurementClipFailure, TextPlanExitFailureDuringRenderExceptionStillUnwindsCollectionContext)
{
	bool Collecting = false, PendingActive = true;
	int Pending = 9;
	std::vector<int> vOriginal, vTemporary;
	std::vector<int> *pCollection = &vOriginal;
	EXPECT_THROW({
		const CSettingsTextPlanCollectionScope CollectionScope(Collecting, pCollection, PendingActive, Pending, vTemporary);
		RunSettingsTextPlanMeasurement(&m_Ui, [&] {
			Pending = 23;
			Graphics().m_FailClipDisable = true;
			throw 7;
		}); }, std::bad_alloc);
	EXPECT_FALSE(Collecting);
	EXPECT_EQ(pCollection, &vOriginal);
	EXPECT_TRUE(PendingActive);
	EXPECT_EQ(Pending, 9);
	EXPECT_FALSE(m_Ui.MeasurementOnly());
	// 设备提交失败的画面恢复仍由原图形路径负责，此处仅保证上下文可以展开。
}
