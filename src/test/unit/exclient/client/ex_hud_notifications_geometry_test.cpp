#include <game/client/components/hud_editor.h>
#include <game/client/components/exclient/hud_notifications/hud_notifications.h>

#include <gtest/gtest.h>

TEST(ExHudNotifications, HudEdgeMarginHelperOffsetsAnchoredRects)
{
	const CUIRect Rect{10.0f, 20.0f, 100.0f, 40.0f};
	const ExHudEditor::SEdgeMargin Margin = ExHudEditor::SEdgeMargin::Uniform(8.0f);

	const CUIRect LeftTop = ExHudEditor::ApplyEdgeMargin(Rect, Margin, true, false, true, false);
	EXPECT_FLOAT_EQ(LeftTop.x, 18.0f);
	EXPECT_FLOAT_EQ(LeftTop.y, 28.0f);
	EXPECT_FLOAT_EQ(LeftTop.w, Rect.w);
	EXPECT_FLOAT_EQ(LeftTop.h, Rect.h);

	const CUIRect RightBottom = ExHudEditor::ApplyEdgeMargin(Rect, Margin, false, true, false, true);
	EXPECT_FLOAT_EQ(RightBottom.x, 2.0f);
	EXPECT_FLOAT_EQ(RightBottom.y, 12.0f);
	EXPECT_FLOAT_EQ(RightBottom.w, Rect.w);
	EXPECT_FLOAT_EQ(RightBottom.h, Rect.h);
}

TEST(ExHudNotifications, ChatEdgeBaseRectPreservesLegacyDefaultAndSupportsRightEdge)
{
	const CUIRect Legacy = ExHudEditor::ChatEdgeBaseRect(600.0f, 200.0f, 0.0f, false);
	EXPECT_FLOAT_EQ(Legacy.x, 0.0f);
	EXPECT_FLOAT_EQ(Legacy.y, 50.0f);
	EXPECT_FLOAT_EQ(Legacy.w, 232.0f);
	EXPECT_FLOAT_EQ(Legacy.h, 250.0f);

	const CUIRect Right = ExHudEditor::ChatEdgeBaseRect(600.0f, 200.0f, 8.0f, true);
	EXPECT_FLOAT_EQ(Right.x, 600.0f - 232.0f - 8.0f);
	EXPECT_FLOAT_EQ(Right.y, 50.0f);
	EXPECT_FLOAT_EQ(Right.w, 232.0f);
	EXPECT_FLOAT_EQ(Right.h, 250.0f);
}

TEST(ExHudNotificationsGeometry, ResolvesHorizontalFlowFromAnchorsAndScreenSide)
{
	EXPECT_EQ(ExHudNotifications::ResolveHorizontalFlow(true, false, 240.0f, 200.0f), ExHudNotifications::EHorizontalFlow::LeftToRight);
	EXPECT_EQ(ExHudNotifications::ResolveHorizontalFlow(false, true, 120.0f, 200.0f), ExHudNotifications::EHorizontalFlow::RightToLeft);
	EXPECT_EQ(ExHudNotifications::ResolveHorizontalFlow(false, false, 120.0f, 200.0f), ExHudNotifications::EHorizontalFlow::LeftToRight);
	EXPECT_EQ(ExHudNotifications::ResolveHorizontalFlow(false, false, 280.0f, 200.0f), ExHudNotifications::EHorizontalFlow::RightToLeft);
}

TEST(ExHudNotificationsGeometry, ComputesVisibleRectFromRealContentWidth)
{
	const CUIRect BaseRect = {100.0f, 40.0f, 172.0f, 68.0f};

	const CUIRect LeftVisible = ExHudNotifications::NotificationVisibleRect(BaseRect, 96.0f, 34.0f, ExHudNotifications::EHorizontalFlow::LeftToRight);
	EXPECT_FLOAT_EQ(LeftVisible.x, 100.0f);
	EXPECT_FLOAT_EQ(LeftVisible.y, 40.0f);
	EXPECT_FLOAT_EQ(LeftVisible.w, 96.0f);
	EXPECT_FLOAT_EQ(LeftVisible.h, 34.0f);

	const CUIRect RightVisible = ExHudNotifications::NotificationVisibleRect(BaseRect, 96.0f, 34.0f, ExHudNotifications::EHorizontalFlow::RightToLeft);
	EXPECT_FLOAT_EQ(RightVisible.x, 176.0f);
	EXPECT_FLOAT_EQ(RightVisible.y, 40.0f);
	EXPECT_FLOAT_EQ(RightVisible.w, 96.0f);
	EXPECT_FLOAT_EQ(RightVisible.h, 34.0f);
}

TEST(ExHudNotificationsGeometry, PlacesBoxesDifferentlyForLeftAndRightFlow)
{
	const CUIRect BaseRect = {100.0f, 40.0f, 172.0f, 68.0f};

	EXPECT_FLOAT_EQ(ExHudNotifications::NotificationBoxX(BaseRect, 60.0f, ExHudNotifications::EHorizontalFlow::LeftToRight, 0.0f), 100.0f);
	EXPECT_FLOAT_EQ(ExHudNotifications::NotificationBoxX(BaseRect, 60.0f, ExHudNotifications::EHorizontalFlow::RightToLeft, 0.0f), 212.0f);
	EXPECT_FLOAT_EQ(ExHudNotifications::NotificationBoxX(BaseRect, 60.0f, ExHudNotifications::EHorizontalFlow::LeftToRight, 12.0f), 88.0f);
	EXPECT_FLOAT_EQ(ExHudNotifications::NotificationBoxX(BaseRect, 60.0f, ExHudNotifications::EHorizontalFlow::RightToLeft, 12.0f), 224.0f);
}

TEST(ExHudNotificationsGeometry, ExpandsVisibleRectForSlideAnimation)
{
	const CUIRect BaseRect = {100.0f, 40.0f, 172.0f, 68.0f};

	const CUIRect LeftVisible = ExHudNotifications::NotificationVisibleRect(BaseRect, 96.0f, 34.0f, ExHudNotifications::EHorizontalFlow::LeftToRight, 32.0f);
	EXPECT_FLOAT_EQ(LeftVisible.x, 68.0f);
	EXPECT_FLOAT_EQ(LeftVisible.w, 128.0f);

	const CUIRect RightVisible = ExHudNotifications::NotificationVisibleRect(BaseRect, 96.0f, 34.0f, ExHudNotifications::EHorizontalFlow::RightToLeft, 32.0f);
	EXPECT_FLOAT_EQ(RightVisible.x, 176.0f);
	EXPECT_FLOAT_EQ(RightVisible.w, 128.0f);
}

TEST(ExHudNotificationsGeometry, EditorPreviewHeightUsesMaxVisibleStack)
{
	const CUIRect BaseRect = {100.0f, 40.0f, 172.0f, 68.0f};
	const float BoxHeight = 20.0f;
	const float Gap = 4.0f;

	const CUIRect PreviewRect = ExHudNotifications::EditorPreviewVisibleRect(
		BaseRect, 120.0f, BoxHeight, Gap, 4, ExHudNotifications::EHorizontalFlow::LeftToRight);

	EXPECT_FLOAT_EQ(PreviewRect.x, 100.0f);
	EXPECT_FLOAT_EQ(PreviewRect.w, 120.0f);
	EXPECT_FLOAT_EQ(PreviewRect.h, 92.0f);
}

TEST(ExHudNotificationsGeometry, EditorPreviewWidthStaysStableAcrossHorizontalFlows)
{
	const CUIRect BaseRect = {100.0f, 40.0f, 172.0f, 68.0f};

	const CUIRect LeftPreview = ExHudNotifications::EditorPreviewVisibleRect(
		BaseRect, 128.0f, 20.0f, 4.0f, 3, ExHudNotifications::EHorizontalFlow::LeftToRight);
	const CUIRect RightPreview = ExHudNotifications::EditorPreviewVisibleRect(
		BaseRect, 128.0f, 20.0f, 4.0f, 3, ExHudNotifications::EHorizontalFlow::RightToLeft);

	EXPECT_FLOAT_EQ(LeftPreview.w, RightPreview.w);
	EXPECT_FLOAT_EQ(LeftPreview.h, RightPreview.h);
	EXPECT_FLOAT_EQ(LeftPreview.x, 100.0f);
	EXPECT_FLOAT_EQ(RightPreview.x, 144.0f);
}

TEST(ExHudNotificationsGeometry, EditorPreviewDragRectDoesNotShiftAcrossHorizontalFlows)
{
	const CUIRect BaseRect = {100.0f, 40.0f, 172.0f, 68.0f};

	const CUIRect LeftPreview = ExHudNotifications::EditorPreviewDragRect(BaseRect, 128.0f, 20.0f, 4.0f, 3);
	const CUIRect RightPreview = ExHudNotifications::EditorPreviewDragRect(BaseRect, 128.0f, 20.0f, 4.0f, 3);

	EXPECT_FLOAT_EQ(LeftPreview.x, RightPreview.x);
	EXPECT_FLOAT_EQ(LeftPreview.x + LeftPreview.w * 0.5f, RightPreview.x + RightPreview.w * 0.5f);
}

TEST(ExHudNotificationsGeometry, EditorPreviewRenderKeepsNaturalWidthAnchoredToStableRightEdge)
{
	const CUIRect EditorRect = {100.0f, 40.0f, 128.0f, 92.0f};
	const CUIRect RenderBaseRect = ExHudNotifications::EditorPreviewRenderBaseRect(
		EditorRect, 172.0f, ExHudNotifications::EHorizontalFlow::RightToLeft);

	const float EditorBoxWidth = ExHudNotifications::NotificationBoxWidth(RenderBaseRect, 160.0f);
	const float BoxX = ExHudNotifications::NotificationBoxX(RenderBaseRect, EditorBoxWidth, ExHudNotifications::EHorizontalFlow::RightToLeft, 0.0f);

	EXPECT_FLOAT_EQ(EditorBoxWidth, 160.0f);
	EXPECT_FLOAT_EQ(BoxX + EditorBoxWidth, EditorRect.x + EditorRect.w);
}

TEST(ExHudNotificationsGeometry, RuntimeVisibleRectMayExpandWithoutChangingStableAnchor)
{
	const CUIRect AnchorRect = {100.0f, 40.0f, 128.0f, 92.0f};
	const CUIRect RenderBaseRect = ExHudNotifications::EditorPreviewRenderBaseRect(
		AnchorRect, 172.0f, ExHudNotifications::EHorizontalFlow::RightToLeft);
	const CUIRect RuntimeVisibleRect = ExHudNotifications::NotificationVisibleRect(
		RenderBaseRect, 96.0f, 34.0f, ExHudNotifications::EHorizontalFlow::RightToLeft, 32.0f);

	EXPECT_FLOAT_EQ(RuntimeVisibleRect.x, AnchorRect.x + AnchorRect.w - 96.0f);
	EXPECT_FLOAT_EQ(RenderBaseRect.x + RenderBaseRect.w, AnchorRect.x + AnchorRect.w);
	EXPECT_GT(RuntimeVisibleRect.w, 96.0f);
}

TEST(ExHudNotificationsGeometry, EdgeMarginInsetsOnlyAnchoredPreviewEdges)
{
	const CUIRect AnchorRect = {0.0f, 0.0f, 128.0f, 92.0f};
	const CUIRect FreeRect = {100.0f, 40.0f, 128.0f, 92.0f};
	const ExHudEditor::SEdgeMargin Margin = ExHudEditor::SEdgeMargin::Uniform(8.0f);

	const CUIRect LeftInset = ExHudEditor::ApplyEdgeMargin(AnchorRect, Margin, true, false, true, false);
	const CUIRect RightInset = ExHudEditor::ApplyEdgeMargin(AnchorRect, Margin, false, true, false, true);
	const CUIRect FreeInset = ExHudEditor::ApplyEdgeMargin(FreeRect, Margin, false, false, false, false);

	EXPECT_FLOAT_EQ(LeftInset.x, 8.0f);
	EXPECT_FLOAT_EQ(LeftInset.y, 8.0f);
	EXPECT_FLOAT_EQ(LeftInset.w, 128.0f);
	EXPECT_FLOAT_EQ(RightInset.x, -8.0f);
	EXPECT_FLOAT_EQ(RightInset.y, -8.0f);
	EXPECT_FLOAT_EQ(RightInset.w, 128.0f);
	EXPECT_FLOAT_EQ(FreeInset.x, FreeRect.x);
	EXPECT_FLOAT_EQ(FreeInset.y, FreeRect.y);
}

TEST(ExHudEditorGeometry, ApplyEdgeMarginMatchesLegacyNotificationInsetAcrossAnchors)
{
	const CUIRect AnchorRect = {0.0f, 0.0f, 128.0f, 92.0f};
	const ExHudEditor::SEdgeMargin Margin = ExHudEditor::SEdgeMargin::Uniform(8.0f);

	const CUIRect LeftTop = ExHudEditor::ApplyEdgeMargin(AnchorRect, Margin, true, false, true, false);
	const CUIRect RightBottom = ExHudEditor::ApplyEdgeMargin(AnchorRect, Margin, false, true, false, true);

	const CUIRect LegacyLeftTop = ExHudNotifications::InsetAnchoredRect(AnchorRect, 8.0f, true, false, true, false);
	const CUIRect LegacyRightBottom = ExHudNotifications::InsetAnchoredRect(AnchorRect, 8.0f, false, true, false, true);

	EXPECT_FLOAT_EQ(LeftTop.x, LegacyLeftTop.x);
	EXPECT_FLOAT_EQ(LeftTop.y, LegacyLeftTop.y);
	EXPECT_FLOAT_EQ(LeftTop.w, LegacyLeftTop.w);
	EXPECT_FLOAT_EQ(LeftTop.h, LegacyLeftTop.h);
	EXPECT_FLOAT_EQ(RightBottom.x, LegacyRightBottom.x);
	EXPECT_FLOAT_EQ(RightBottom.y, LegacyRightBottom.y);
}

TEST(ExHudEditorGeometry, ApplyEdgeMarginHandlesNonUniformMargins)
{
	const CUIRect AnchorRect = {0.0f, 0.0f, 64.0f, 32.0f};
	const ExHudEditor::SEdgeMargin Margin{4.0f, 8.0f, 2.0f, 16.0f};

	const CUIRect LeftTop = ExHudEditor::ApplyEdgeMargin(AnchorRect, Margin, true, false, true, false);
	EXPECT_FLOAT_EQ(LeftTop.x, 4.0f);
	EXPECT_FLOAT_EQ(LeftTop.y, 2.0f);

	const CUIRect RightBottom = ExHudEditor::ApplyEdgeMargin(AnchorRect, Margin, false, true, false, true);
	EXPECT_FLOAT_EQ(RightBottom.x, -8.0f);
	EXPECT_FLOAT_EQ(RightBottom.y, -16.0f);
}

TEST(ExHudEditorGeometry, ApplyEdgeMarginZeroIsIdentity)
{
	const CUIRect AnchorRect = {12.0f, 34.0f, 56.0f, 78.0f};
	const ExHudEditor::SEdgeMargin Zero{};

	const CUIRect LeftTop = ExHudEditor::ApplyEdgeMargin(AnchorRect, Zero, true, false, true, false);
	const CUIRect RightBottom = ExHudEditor::ApplyEdgeMargin(AnchorRect, Zero, false, true, false, true);
	const CUIRect Free = ExHudEditor::ApplyEdgeMargin(AnchorRect, Zero, false, false, false, false);

	EXPECT_FLOAT_EQ(LeftTop.x, AnchorRect.x);
	EXPECT_FLOAT_EQ(LeftTop.y, AnchorRect.y);
	EXPECT_FLOAT_EQ(RightBottom.x, AnchorRect.x);
	EXPECT_FLOAT_EQ(RightBottom.y, AnchorRect.y);
	EXPECT_FLOAT_EQ(Free.x, AnchorRect.x);
	EXPECT_FLOAT_EQ(Free.y, AnchorRect.y);
}

TEST(ExHudEditorGeometry, ApplyEdgeMarginIsZeroPredicate)
{
	EXPECT_TRUE((ExHudEditor::SEdgeMargin{}).IsZero());
	EXPECT_FALSE(ExHudEditor::SEdgeMargin::Uniform(1.0f).IsZero());
	EXPECT_FALSE((ExHudEditor::SEdgeMargin{0.0f, 0.0f, 0.0f, 0.5f}).IsZero());
}

TEST(ExHudEditorGeometry, ResolveHorizontalFlowFromVisibleRect)
{
	const float ScreenStartX = 0.0f;
	const float ScreenWidth = 400.0f;
	const CUIRect AnchoredLeft = {0.0f, 0.0f, 120.0f, 80.0f};
	const CUIRect AnchoredRight = {280.0f, 0.0f, 120.0f, 80.0f};
	const CUIRect CenterTilt = {100.0f, 0.0f, 80.0f, 60.0f};
	const CUIRect FarRightTilt = {260.0f, 0.0f, 60.0f, 60.0f};

	EXPECT_EQ(ExHudEditor::ResolveHorizontalFlow(AnchoredLeft, ScreenStartX, ScreenWidth), ExHudEditor::EHorizontalFlow::LeftToRight);
	EXPECT_EQ(ExHudEditor::ResolveHorizontalFlow(AnchoredRight, ScreenStartX, ScreenWidth), ExHudEditor::EHorizontalFlow::RightToLeft);
	EXPECT_EQ(ExHudEditor::ResolveHorizontalFlow(CenterTilt, ScreenStartX, ScreenWidth), ExHudEditor::EHorizontalFlow::LeftToRight);
	EXPECT_EQ(ExHudEditor::ResolveHorizontalFlow(FarRightTilt, ScreenStartX, ScreenWidth), ExHudEditor::EHorizontalFlow::RightToLeft);
}

TEST(ExHudNotificationsGeometry, EditorPreviewRightFlowBoxMatchesStableRightEdge)
{
	const CUIRect EditorRect = {100.0f, 40.0f, 128.0f, 92.0f};
	const float BoxWidth = ExHudNotifications::NotificationBoxWidth(EditorRect, 180.0f);
	const float BoxX = ExHudNotifications::NotificationBoxX(EditorRect, BoxWidth, ExHudNotifications::EHorizontalFlow::RightToLeft, 0.0f);

	EXPECT_FLOAT_EQ(BoxX, EditorRect.x);
	EXPECT_FLOAT_EQ(BoxX + BoxWidth, EditorRect.x + EditorRect.w);
}

TEST(ExHudEditorGeometry, KeepsUnchangedPositionWhenHudEdgeIsNearButNotCoincidentWithScreenEdge)
{
	// 邻近但未重合：位置保持不变，也不输出任何吸附参考线。
	const ExHudEditor::SSnapAxisResult NearStart = ExHudEditor::ResolveAxisSnapEx(4.0f, 40.0f, 0.0f, 300.0f, nullptr, 0);
	EXPECT_FALSE(NearStart.m_HasGuide);
	EXPECT_FLOAT_EQ(NearStart.m_Position, 4.0f);

	const ExHudEditor::SSnapAxisResult NearEnd = ExHudEditor::ResolveAxisSnapEx(257.0f, 40.0f, 0.0f, 300.0f, nullptr, 0);
	EXPECT_FALSE(NearEnd.m_HasGuide);
	EXPECT_FLOAT_EQ(NearEnd.m_Position, 257.0f);

	EXPECT_FLOAT_EQ(ExHudEditor::SnapAxisToScreenEdges(4.0f, 40.0f, 0.0f, 300.0f), 4.0f);
	EXPECT_FLOAT_EQ(ExHudEditor::SnapAxisToScreenEdges(257.0f, 40.0f, 0.0f, 300.0f), 257.0f);
}

TEST(ExHudEditorGeometry, SnapsToScreenEdgeWhenVisibleEdgeCoincides)
{
	const ExHudEditor::SSnapAxisResult Start = ExHudEditor::ResolveAxisSnapEx(0.0f, 40.0f, 0.0f, 300.0f, nullptr, 0);
	EXPECT_TRUE(Start.m_HasGuide);
	EXPECT_FLOAT_EQ(Start.m_Position, 0.0f);
	EXPECT_FLOAT_EQ(Start.m_GuidePosition, 0.0f);
	EXPECT_EQ(Start.m_GuideKind, ExHudEditor::ESnapGuideKind::ScreenStart);

	const ExHudEditor::SSnapAxisResult End = ExHudEditor::ResolveAxisSnapEx(260.0f, 40.0f, 0.0f, 300.0f, nullptr, 0);
	EXPECT_TRUE(End.m_HasGuide);
	EXPECT_FLOAT_EQ(End.m_Position, 260.0f);
	EXPECT_FLOAT_EQ(End.m_GuidePosition, 300.0f);
	EXPECT_EQ(End.m_GuideKind, ExHudEditor::ESnapGuideKind::ScreenEnd);

	EXPECT_FLOAT_EQ(ExHudEditor::SnapAxisToScreenEdges(0.0f, 40.0f, 0.0f, 300.0f), 0.0f);
	EXPECT_FLOAT_EQ(ExHudEditor::SnapAxisToScreenEdges(260.0f, 40.0f, 0.0f, 300.0f), 260.0f);
}

TEST(ExHudEditorGeometry, CoincidentScreenEdgeSnapAccountsForVisibleEdgeOffset)
{
	// 可见矩形相对锚点偏移 8 时，锚点落在 -8 才算可见边与窗口左边重合；偏移把锚点范围整体左移 8。
	const ExHudEditor::SSnapAxisResult NearMiss = ExHudEditor::ResolveAxisSnapEx(-4.0f, 40.0f, 0.0f, 300.0f, nullptr, 0, 8.0f);
	EXPECT_FALSE(NearMiss.m_HasGuide);
	EXPECT_FLOAT_EQ(NearMiss.m_Position, -4.0f);

	const ExHudEditor::SSnapAxisResult Coincident = ExHudEditor::ResolveAxisSnapEx(-8.0f, 40.0f, 0.0f, 300.0f, nullptr, 0, 8.0f);
	EXPECT_TRUE(Coincident.m_HasGuide);
	EXPECT_FLOAT_EQ(Coincident.m_Position, -8.0f);
	EXPECT_FLOAT_EQ(Coincident.m_GuidePosition, 0.0f);
	EXPECT_EQ(Coincident.m_GuideKind, ExHudEditor::ESnapGuideKind::ScreenStart);

	// 可见右边在 244+8+40=292，距窗口右边 8px：位置保持不变；锚点 252 才让可见右边落在 300。
	EXPECT_FLOAT_EQ(ExHudEditor::SnapAxisToScreenEdgesEx(244.0f, 40.0f, 0.0f, 300.0f, 8.0f), 244.0f);
	EXPECT_FLOAT_EQ(ExHudEditor::SnapAxisToScreenEdgesEx(252.0f, 40.0f, 0.0f, 300.0f, 8.0f), 252.0f);
}

TEST(ExHudEditorGeometry, SnapsToScreenCenterGuide)
{
	EXPECT_FLOAT_EQ(ExHudEditor::SnapAxisToScreenGuides(101.0f, 40.0f, 0.0f, 300.0f), 101.0f);
	EXPECT_FLOAT_EQ(ExHudEditor::SnapAxisToScreenGuides(4.0f, 40.0f, 0.0f, 300.0f), 4.0f);
	EXPECT_FLOAT_EQ(ExHudEditor::SnapAxisToScreenGuides(257.0f, 40.0f, 0.0f, 300.0f), 257.0f);
	EXPECT_FLOAT_EQ(ExHudEditor::SnapAxisToScreenGuides(127.0f, 40.0f, 0.0f, 300.0f), 130.0f);
	EXPECT_FLOAT_EQ(ExHudEditor::SnapAxisToScreenGuides(0.0f, 40.0f, 0.0f, 300.0f), 0.0f);
	EXPECT_FLOAT_EQ(ExHudEditor::SnapAxisToScreenGuides(260.0f, 40.0f, 0.0f, 300.0f), 260.0f);
}

TEST(ExHudEditorGeometry, VisibleOffsetsSurviveSavingAndCoordinateScaling)
{
	const float Saved = round_to_int(ExHudEditor::StoreAxisAnchor(402.0f, 100.0f, 20.0f, 1000.0f, 8.0f) * 1000.0f) / 1000.0f;
	const float UiAnchor = ExHudEditor::RestoreAxisAnchor(Saved, 100.0f, 20.0f, 1000.0f, 8.0f);
	EXPECT_NEAR(UiAnchor + 8.0f, 410.0f, 0.001f);
	const float RenderAnchor = ExHudEditor::RestoreAxisAnchor(Saved, 50.0f, 10.0f, 500.0f, 4.0f);
	EXPECT_NEAR(RenderAnchor + 4.0f, 205.0f, 0.001f);
	const float SavedAgain = ExHudEditor::StoreAxisAnchor(UiAnchor, 100.0f, 20.0f, 1000.0f, 8.0f);
	EXPECT_FLOAT_EQ(SavedAgain, Saved);
}

TEST(ExHudEditorGeometry, SavedEdgesStayAtVisibleScreenEdgesAfterScaling)
{
	for(float Scale : {0.75f, 1.0f, 1.5f, 3.0f})
	{
		SCOPED_TRACE(Scale);
		const float Width = 40.0f * Scale;
		const float Offset = 8.0f * Scale;
		const float Left = ExHudEditor::RestoreAxisAnchor(0.0f, Width, 20.0f, 300.0f, Offset);
		const float Right = ExHudEditor::RestoreAxisAnchor(1.0f, Width, 20.0f, 300.0f, Offset);
		EXPECT_FLOAT_EQ(Left + Offset, 20.0f);
		EXPECT_FLOAT_EQ(Right + Offset + Width, 320.0f);
		EXPECT_FLOAT_EQ(ExHudEditor::StoreAxisAnchor(Left, Width, 20.0f, 300.0f, Offset), 0.0f);
		EXPECT_FLOAT_EQ(ExHudEditor::StoreAxisAnchor(Right, Width, 20.0f, 300.0f, Offset), 1.0f);
	}
}

TEST(ExHudEditorGeometry, ReferenceGuidesAlignVisibleContentWithOffset)
{
	const ExHudEditor::SAxisReference aReferences[] = {{40.0f, 60.0f}};
	EXPECT_FLOAT_EQ(ExHudEditor::ResolveAxisSnapEx(36.0f, 30.0f, 0.0f, 300.0f, aReferences, 1, 8.0f).m_Position, 32.0f);
	EXPECT_FLOAT_EQ(ExHudEditor::ResolveAxisSnapEx(49.0f, 30.0f, 0.0f, 300.0f, aReferences, 1, 8.0f).m_Position, 47.0f);
	EXPECT_FLOAT_EQ(ExHudEditor::ResolveAxisSnapEx(60.0f, 30.0f, 0.0f, 300.0f, aReferences, 1, 8.0f).m_Position, 62.0f);
	EXPECT_FLOAT_EQ(ExHudEditor::ResolveAxisSnapEx(52.0f, 30.0f, 0.0f, 300.0f, aReferences, 1, -8.0f).m_Position, 48.0f);
	EXPECT_FLOAT_EQ(ExHudEditor::ResolveAxisSnapEx(119.0f, 40.0f, 0.0f, 300.0f, nullptr, 0, 8.0f).m_Position, 122.0f);
}

TEST(ExHudEditorGeometry, NearbyReferencesCannotPullContentAwayFromScreenEdge)
{
	const ExHudEditor::SAxisReference aReferences[] = {{4.0f, 44.0f}, {254.0f, 44.0f}};
	const auto Left = ExHudEditor::ResolveAxisSnapEx(-8.0f, 40.0f, 0.0f, 300.0f, aReferences, 2, 8.0f);
	const auto Right = ExHudEditor::ResolveAxisSnapEx(252.0f, 40.0f, 0.0f, 300.0f, aReferences, 2, 8.0f);
	EXPECT_FLOAT_EQ(Left.m_Position, -8.0f);
	EXPECT_EQ(Left.m_GuideKind, ExHudEditor::ESnapGuideKind::ScreenStart);
	EXPECT_FLOAT_EQ(Right.m_Position, 252.0f);
	EXPECT_EQ(Right.m_GuideKind, ExHudEditor::ESnapGuideKind::ScreenEnd);
}

TEST(ExHudEditorGeometry, SnapsToOtherModuleAlignmentGuides)
{
	const ExHudEditor::SAxisReference aReferences[] = {
		{40.0f, 60.0f},
	};

	EXPECT_FLOAT_EQ(ExHudEditor::SnapAxisToGuides(44.0f, 30.0f, 0.0f, 300.0f, aReferences, 1), 40.0f);
	EXPECT_FLOAT_EQ(ExHudEditor::SnapAxisToGuides(57.0f, 30.0f, 0.0f, 300.0f, aReferences, 1), 55.0f);
	EXPECT_FLOAT_EQ(ExHudEditor::SnapAxisToGuides(68.0f, 30.0f, 0.0f, 300.0f, aReferences, 1), 70.0f);
	EXPECT_FLOAT_EQ(ExHudEditor::SnapAxisToGuides(120.0f, 30.0f, 0.0f, 300.0f, aReferences, 1), 120.0f);
}

TEST(ExHudEditorGeometry, ReportsVisibleSnapGuidePosition)
{
	const ExHudEditor::SAxisReference aReferences[] = {
		{40.0f, 60.0f},
	};

	const ExHudEditor::SSnapAxisResult ScreenCenter = ExHudEditor::ResolveAxisSnapEx(127.0f, 40.0f, 0.0f, 300.0f, nullptr, 0);
	EXPECT_TRUE(ScreenCenter.m_HasGuide);
	EXPECT_FLOAT_EQ(ScreenCenter.m_Position, 130.0f);
	EXPECT_FLOAT_EQ(ScreenCenter.m_GuidePosition, 150.0f);
	EXPECT_EQ(ScreenCenter.m_GuideKind, ExHudEditor::ESnapGuideKind::ScreenCenter);

	const ExHudEditor::SSnapAxisResult ReferenceEnd = ExHudEditor::ResolveAxisSnapEx(68.0f, 30.0f, 0.0f, 300.0f, aReferences, 1);
	EXPECT_TRUE(ReferenceEnd.m_HasGuide);
	EXPECT_FLOAT_EQ(ReferenceEnd.m_Position, 70.0f);
	EXPECT_FLOAT_EQ(ReferenceEnd.m_GuidePosition, 100.0f);
	EXPECT_EQ(ReferenceEnd.m_GuideKind, ExHudEditor::ESnapGuideKind::ReferenceEnd);

	const ExHudEditor::SSnapAxisResult Free = ExHudEditor::ResolveAxisSnapEx(120.0f, 30.0f, 0.0f, 300.0f, aReferences, 1);
	EXPECT_FALSE(Free.m_HasGuide);
	EXPECT_FLOAT_EQ(Free.m_Position, 120.0f);
}

TEST(ExHudEditorGeometry, KeepsAlignmentGuideSnapIndependentOfScreenEdgeCoincidence)
{
	const ExHudEditor::SAxisReference aReferences[] = {
		{40.0f, 60.0f},
	};

	// 屏幕边只认重合：左边离窗口 36px 时屏幕边不吸附，而 4px 外的参考线把左边吸到 40。
	const ExHudEditor::SSnapAxisResult NearEdge = ExHudEditor::ResolveAxisSnapEx(36.0f, 30.0f, 0.0f, 300.0f, aReferences, 1);
	EXPECT_TRUE(NearEdge.m_HasGuide);
	EXPECT_FLOAT_EQ(NearEdge.m_Position, 40.0f);
	EXPECT_EQ(NearEdge.m_GuideKind, ExHudEditor::ESnapGuideKind::ReferenceStart);

	const ExHudEditor::SSnapAxisResult ReferenceStart = ExHudEditor::ResolveAxisSnapEx(44.0f, 30.0f, 0.0f, 300.0f, aReferences, 1);
	EXPECT_TRUE(ReferenceStart.m_HasGuide);
	EXPECT_FLOAT_EQ(ReferenceStart.m_Position, 40.0f);
	EXPECT_EQ(ReferenceStart.m_GuideKind, ExHudEditor::ESnapGuideKind::ReferenceStart);
}

TEST(ExHudEditorGeometry, HudNotificationsUsesStableLayoutToken)
{
	const char *pToken = ExHudEditor::ElementToken(EHudEditorElement::HudNotifications);

	EXPECT_STREQ(pToken, "hud_notifications");
	EXPECT_EQ(ExHudEditor::ElementFromToken(pToken), static_cast<int>(EHudEditorElement::HudNotifications));
	EXPECT_EQ(ExHudEditor::ElementFromToken(""), -1);
}

TEST(ExHudNotificationsGeometry, EditorPreviewCanAnchorToScreenEdges)
{
	const CUIRect LeftBaseRect = {8.0f, 40.0f, 172.0f, 68.0f};
	const CUIRect RightBaseRect = {120.0f, 40.0f, 172.0f, 68.0f};

	const CUIRect LeftPreview = ExHudNotifications::EditorPreviewVisibleRect(
		LeftBaseRect, 128.0f, 20.0f, 4.0f, 3, ExHudNotifications::EHorizontalFlow::LeftToRight);
	const CUIRect RightPreview = ExHudNotifications::EditorPreviewVisibleRect(
		RightBaseRect, 128.0f, 20.0f, 4.0f, 3, ExHudNotifications::EHorizontalFlow::RightToLeft);

	EXPECT_FLOAT_EQ(LeftPreview.x, 8.0f);
	EXPECT_FLOAT_EQ(RightPreview.x + RightPreview.w, 292.0f);
}
