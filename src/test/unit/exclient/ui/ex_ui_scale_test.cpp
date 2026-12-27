#include <game/client/ui.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <string>

TEST(ExUiScale, VirtualHeightUsesClampedPercentage)
{
	EXPECT_FLOAT_EQ(ExUiVirtualScreenHeight(50), 1200.0f);
	EXPECT_FLOAT_EQ(ExUiVirtualScreenHeight(100), 600.0f);
	EXPECT_FLOAT_EQ(ExUiVirtualScreenHeight(200), 300.0f);
	EXPECT_FLOAT_EQ(ExUiVirtualScreenHeight(0), 1200.0f);
	EXPECT_FLOAT_EQ(ExUiVirtualScreenHeight(300), 300.0f);
}

TEST(ExUiScale, FormFactorUsesRuntimeShortSide)
{
	EXPECT_EQ(ExUiResolveFormFactor(false, 0, 0), EExUiFormFactor::DESKTOP);
	EXPECT_EQ(ExUiResolveFormFactor(false, 3840, 2160), EExUiFormFactor::DESKTOP);
	EXPECT_EQ(ExUiResolveFormFactor(true, 0, 0), EExUiFormFactor::PHONE);
	EXPECT_EQ(ExUiResolveFormFactor(true, 844, 390), EExUiFormFactor::PHONE);
	EXPECT_EQ(ExUiResolveFormFactor(true, 390, 844), EExUiFormFactor::PHONE);
	EXPECT_EQ(ExUiResolveFormFactor(true, 599, 900), EExUiFormFactor::PHONE);
	EXPECT_EQ(ExUiResolveFormFactor(true, 600, 900), EExUiFormFactor::TABLET);
	EXPECT_EQ(ExUiResolveFormFactor(true, 1024, 768), EExUiFormFactor::TABLET);
	// 折叠屏展开后短边跨过阈值，下一次读取就会进入平板布局。
	EXPECT_EQ(ExUiResolveFormFactor(true, 1104, 884), EExUiFormFactor::TABLET);
	// Android/鸿蒙上报物理像素，需要按显示缩放折算逻辑短边；1080p 手机不能误判为平板。
	ExUiSetFormFactor(EExUiFormFactor::PHONE);
	EXPECT_EQ(ExUiResolveFormFactorForDisplay(true, 2400, 1080, 2.625f), EExUiFormFactor::PHONE);
	EXPECT_EQ(ExUiResolveFormFactorForDisplay(true, 2560, 1600, 2.0f), EExUiFormFactor::TABLET);
	EXPECT_EQ(ExUiResolveFormFactorForDisplay(true, 896, 414, 1.0f), EExUiFormFactor::PHONE);
}

TEST(ExUiScale, FormFactorHysteresisKeepsFoldingLayoutStable)
{
	// 手机→平板要跨过 640；平板→手机要跌破 560；中间区间保持上一帧形态。
	EXPECT_EQ(ExUiApplyFormFactorHysteresis(639, EExUiFormFactor::PHONE), EExUiFormFactor::PHONE);
	EXPECT_EQ(ExUiApplyFormFactorHysteresis(640, EExUiFormFactor::PHONE), EExUiFormFactor::TABLET);
	EXPECT_EQ(ExUiApplyFormFactorHysteresis(620, EExUiFormFactor::PHONE), EExUiFormFactor::PHONE);
	EXPECT_EQ(ExUiApplyFormFactorHysteresis(620, EExUiFormFactor::TABLET), EExUiFormFactor::TABLET);
	EXPECT_EQ(ExUiApplyFormFactorHysteresis(561, EExUiFormFactor::TABLET), EExUiFormFactor::TABLET);
	EXPECT_EQ(ExUiApplyFormFactorHysteresis(560, EExUiFormFactor::TABLET), EExUiFormFactor::PHONE);
	// 折叠屏展开态典型短边（约 690dp）直接进入平板布局。
	EXPECT_EQ(ExUiApplyFormFactorHysteresis(690, EExUiFormFactor::PHONE), EExUiFormFactor::TABLET);
}

TEST(ExUiScale, CenteredPopupMarginKeepsUsableContentAtTwoHundredPercent)
{
	const CUIRect DefaultScreen = {0.0f, 0.0f, 1066.0f, 600.0f};
	const CUIRect ScaledScreen = {0.0f, 0.0f, 533.0f, 300.0f};
	const CUIRect NarrowScaledScreen = {0.0f, 0.0f, 375.0f, 300.0f};

	EXPECT_FLOAT_EQ(ExUiCenteredMargin(DefaultScreen, 150.0f, 300.0f, 180.0f), 150.0f);
	EXPECT_FLOAT_EQ(ExUiCenteredMargin(ScaledScreen, 150.0f, 300.0f, 180.0f), 60.0f);
	EXPECT_FLOAT_EQ(ExUiCenteredMargin(NarrowScaledScreen, 150.0f, 300.0f, 180.0f), 37.5f);
	EXPECT_FLOAT_EQ(ExUiCenteredMargin({0.0f, 0.0f, 200.0f, 120.0f}, 150.0f, 300.0f, 180.0f), 0.0f);
	EXPECT_FLOAT_EQ(ExUiCenteredMargin(ScaledScreen, 150.0f, 300.0f, 300.0f), 0.0f);
	EXPECT_EQ(ExUiVisibleRows(52.0f, 20.0f, 20.0f, 4, 4), 1);
	EXPECT_EQ(ExUiVisibleRows(126.0f, 20.0f, 20.0f, 8, 4), 4);
	EXPECT_EQ(ExUiVisibleRows(19.0f, 20.0f, 20.0f, 4, 4), 0);
}
