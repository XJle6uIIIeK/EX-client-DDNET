#include <game/client/components/exclient/browser_map_preview.h>
#include <game/client/components/exclient/browser_map_preview_loader.h>

#include <gtest/gtest.h>

#include <array>

namespace
{
	void SettleZoom(CExBrowserMapPreviewView &View)
	{
		for(int i = 0; i < 180 && View.ZoomAnimating(); ++i)
			View.AdvanceZoom(1.0f / 60.0f);
	}
}

TEST(ExBrowserMapPreviewView, StartFocusUsesReadableViewAndSurvivesViewportResize)
{
	CExBrowserMapPreviewView View;
	View.Configure({32000, 18000}, {1500, 844});
	View.FocusStart({160, 320});
	EXPECT_EQ(View.Center(), vec2(160, 320));
	EXPECT_FLOAT_EQ(View.Zoom(), 1.0f);
	View.Configure({32000, 18000}, {1600, 900});
	EXPECT_EQ(View.Center(), vec2(160, 320));
	EXPECT_LT(View.ViewSize().x, 2000);
}

TEST(ExBrowserMapPreviewStart, NeutralSpawnTakesPriorityOverEarlierStartLineAndTeamSpawn)
{
	std::array<CTile, 8> aTiles{};
	aTiles[0].m_Index = TILE_START;
	aTiles[1].m_Index = ENTITY_OFFSET + ENTITY_SPAWN_RED;
	aTiles[6].m_Index = ENTITY_OFFSET + ENTITY_SPAWN;
	ASSERT_TRUE(ExBrowserMapPreviewFindStart(aTiles, 4, 2));
	EXPECT_EQ(*ExBrowserMapPreviewFindStart(aTiles, 4, 2), vec2(80, 48));
}

TEST(ExBrowserMapPreviewStart, StartLineIsUsedWhenThereAreNoSpawnTiles)
{
	std::array<CTile, 4> aTiles{};
	aTiles[3].m_Index = TILE_START;
	EXPECT_EQ(*ExBrowserMapPreviewFindStart(aTiles, 2, 2), vec2(48, 48));
}

TEST(ExBrowserMapPreviewStart, MissingOrTruncatedTilesDoNotInventAStart)
{
	std::array<CTile, 4> aTiles{};
	EXPECT_FALSE(ExBrowserMapPreviewFindStart(aTiles, 2, 2));
	aTiles[0].m_Index = ENTITY_OFFSET + ENTITY_SPAWN;
	EXPECT_FALSE(ExBrowserMapPreviewFindStart(aTiles, 3, 2));
	EXPECT_FALSE(ExBrowserMapPreviewFindStart(aTiles, 0, 2));
}

TEST(ExBrowserMapPreviewView, OpeningFitsBothDimensionsOfWideAndTallMaps)
{
	for(const vec2 World : {vec2(32000, 640), vec2(640, 32000), vec2(640, 640)})
	{
		SCOPED_TRACE(::testing::Message() << World.x << "x" << World.y);
		CExBrowserMapPreviewView View;
		View.Configure(World, {1500, 844});
		EXPECT_GE(View.ViewSize().x + 0.01f, World.x);
		EXPECT_GE(View.ViewSize().y + 0.01f, World.y);
		EXPECT_EQ(View.Center(), World * 0.5f);
		EXPECT_FLOAT_EQ(View.ZoomFactor(), 1.0f);
	}
}

TEST(ExBrowserMapPreviewView, ZoomKeepsTheWorldPointUnderThePointer)
{
	CExBrowserMapPreviewView View;
	View.Configure({32000, 18000}, {1500, 844});
	View.ZoomAt(8, {0.5f, 0.5f});
	SettleZoom(View);
	// 避开地图边缘：中心会被 ClampCenter 限制，边界处的锚点允许轻微漂移。
	const vec2 Anchor(0.6f, 0.4f);
	const vec2 Before = View.Center() + View.ViewSize() * (Anchor - vec2(0.5f, 0.5f));
	View.ZoomAt(1, Anchor);
	for(int i = 0; i < 120 && View.ZoomAnimating(); ++i)
	{
		View.AdvanceZoom(1.0f / 60.0f);
		const vec2 During = View.Center() + View.ViewSize() * (Anchor - vec2(0.5f, 0.5f));
		EXPECT_NEAR(Before.x, During.x, 0.01f);
		EXPECT_NEAR(Before.y, During.y, 0.01f);
	}
}

TEST(ExBrowserMapPreviewView, WholeMapCanBeDraggedBeforeZooming)
{
	CExBrowserMapPreviewView View;
	View.Configure({32000, 18000}, {1500, 844});
	const vec2 Before = View.Center();
	View.BeginDrag({400, 200});
	View.DragTo({450, 220}, {800, 450});
	EXPECT_LT(View.Center().x, Before.x);
	EXPECT_LT(View.Center().y, Before.y);
	EXPECT_FLOAT_EQ(View.ZoomFactor(), 1.0f);
}

TEST(ExBrowserMapPreviewView, LargeMapsCanZoomBeyondEightTimesToSeeIndividualTiles)
{
	CExBrowserMapPreviewView View;
	View.Configure({320000, 180000}, {1500, 844});
	for(int i = 0; i < 80; ++i)
		View.ZoomAt(1, {0.5f, 0.5f});
	SettleZoom(View);
	EXPECT_GT(View.ZoomFactor(), 64.0f);
	EXPECT_LE(View.ViewSize().x, 400.0f);
	EXPECT_GE(View.Zoom(), 0.25f);
}

TEST(ExBrowserMapPreviewView, DragMovesTheMapWithThePointerAndReverseAtBoundaryRespondsImmediately)
{
	CExBrowserMapPreviewView View;
	View.Configure({32000, 18000}, {1500, 844});
	View.ZoomAt(8, {0.5f, 0.5f});
	SettleZoom(View);
	const vec2 Before = View.Center();
	View.BeginDrag({400, 200});
	View.DragTo({450, 220}, {800, 450});
	EXPECT_LT(View.Center().x, Before.x);
	EXPECT_LT(View.Center().y, Before.y);
	View.DragTo({100000, 220}, {800, 450});
	const vec2 AtEdge = View.Center();
	View.DragTo({99999, 220}, {800, 450});
	EXPECT_GT(View.Center().x, AtEdge.x);
}

TEST(ExBrowserMapPreviewView, ZoomingBackOutRestoresTheWholeMapAndCenter)
{
	CExBrowserMapPreviewView View;
	View.Configure({32000, 18000}, {1500, 844});
	View.ZoomAt(8, {0.5f, 0.5f});
	SettleZoom(View);
	View.BeginDrag({0, 0});
	View.DragTo({400, 250}, {800, 450});
	View.ZoomAt(-32, {0.1f, 0.9f});
	SettleZoom(View);
	EXPECT_FLOAT_EQ(View.ZoomFactor(), 1.0f);
	EXPECT_EQ(View.Center(), vec2(16000, 9000));
}

TEST(ExBrowserMapPreviewView, ResizingPreservesZoomButChangingMapsResetsInteraction)
{
	CExBrowserMapPreviewView View;
	View.Configure({32000, 18000}, {1500, 844});
	View.ZoomAt(8, {0.5f, 0.5f});
	SettleZoom(View);
	const float Factor = View.ZoomFactor();
	View.Configure({32000, 18000}, {1000, 1000});
	EXPECT_FLOAT_EQ(View.ZoomFactor(), Factor);
	View.BeginDrag({0, 0});
	View.Configure({640, 640}, {1000, 1000});
	EXPECT_FALSE(View.Dragging());
	EXPECT_FLOAT_EQ(View.ZoomFactor(), 1.0f);
	EXPECT_EQ(View.Center(), vec2(320, 320));
}

TEST(ExBrowserMapPreviewView, DragAfterReleaseAndEmptyViewportLeaveCameraUnchanged)
{
	CExBrowserMapPreviewView View;
	View.Configure({32000, 18000}, {1500, 844});
	View.ZoomAt(8, {0.5f, 0.5f});
	SettleZoom(View);
	const vec2 Before = View.Center();
	View.BeginDrag({0, 0});
	View.DragTo({400, 200}, {0, 0});
	EXPECT_EQ(View.Center(), Before);
	View.EndDrag();
	View.DragTo({400, 200}, {800, 450});
	EXPECT_EQ(View.Center(), Before);
}

TEST(ExBrowserMapPreviewView, WheelZoomEasesTowardItsTargetAcrossFrames)
{
	CExBrowserMapPreviewView View;
	View.Configure({32000, 18000}, {1500, 844});
	View.ZoomAt(4, {0.5f, 0.5f});
	const float Target = View.TargetZoomFactor();
	ASSERT_GT(Target, 1.0f);
	View.AdvanceZoom(1.0f / 60.0f);
	EXPECT_GT(View.ZoomFactor(), 1.0f);
	EXPECT_LT(View.ZoomFactor(), Target);
	EXPECT_TRUE(View.ZoomAnimating());
	SettleZoom(View);
	EXPECT_FALSE(View.ZoomAnimating());
	EXPECT_FLOAT_EQ(View.ZoomFactor(), Target);
}

TEST(ExBrowserMapPreviewView, ZoomOutSettlesWhenAnchorWouldPanBeyondMapEdge)
{
	CExBrowserMapPreviewView View;
	View.Configure({32000, 18000}, {1500, 844});
	View.ZoomAt(8, {0.5f, 0.5f});
	SettleZoom(View);
	View.BeginDrag({0, 0});
	View.DragTo({10000, 0}, {800, 450});
	View.EndDrag();
	ASSERT_FLOAT_EQ(View.Center().x, 0.0f);

	View.ZoomAt(-3, {0.9f, 0.5f});
	ASSERT_GT(View.TargetZoomFactor(), 1.0f);
	SettleZoom(View);
	EXPECT_FALSE(View.ZoomAnimating());
	EXPECT_FLOAT_EQ(View.Center().x, 0.0f);
	EXPECT_FLOAT_EQ(View.ZoomFactor(), View.TargetZoomFactor());
}
