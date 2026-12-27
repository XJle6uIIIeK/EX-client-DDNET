#include <engine/graphics.h>

#include <game/client/components/exclient/dummy_mini_view_layout.h>

#include <gtest/gtest.h>

#include <utility>

TEST(ExDummyMiniViewLayout, MovingDownMovesViewportAndClipDown)
{
	const CUIRect Screen{0.0f, 0.0f, 600.0f, 300.0f};
	const auto Top = ExDummyMiniViewLayout::ResolveViewport({100.0f, 20.0f, 120.0f, 80.0f}, Screen, 1800, 900);
	const auto Bottom = ExDummyMiniViewLayout::ResolveViewport({100.0f, 200.0f, 120.0f, 80.0f}, Screen, 1800, 900);
	EXPECT_TRUE(Top.IsVisible());
	EXPECT_EQ(Top.m_X, 300);
	EXPECT_EQ(Top.m_Y, 60);
	EXPECT_EQ(Top.m_W, 360);
	EXPECT_EQ(Top.m_H, 240);
	EXPECT_EQ(Bottom.m_Y, 600);
	// 视口的 Y 只在 OpenGL 后端翻转一次。
	EXPECT_EQ(graphics_viewport::OpenGLViewportY(900, Top.m_Y, Top.m_H), 600);
	EXPECT_EQ(graphics_viewport::OpenGLViewportY(900, Bottom.m_Y, Bottom.m_H), 60);
}

TEST(ExDummyMiniViewLayout, FourCornersKeepSameContentExtent)
{
	const CUIRect Screen{0.0f, 0.0f, 600.0f, 300.0f};
	for(float X : {0.0f, 480.0f})
		for(float Y : {0.0f, 220.0f})
		{
			SCOPED_TRACE(X);
			SCOPED_TRACE(Y);
			const auto Viewport = ExDummyMiniViewLayout::ResolveViewport({X, Y, 120.0f, 80.0f}, Screen, 1800, 900);
			EXPECT_EQ(Viewport.m_X, X == 0.0f ? 0 : 1440);
			EXPECT_EQ(Viewport.m_Y, Y == 0.0f ? 0 : 660);
			EXPECT_EQ(Viewport.m_W, 360);
			EXPECT_EQ(Viewport.m_H, 240);
		}
}

TEST(ExDummyMiniViewLayout, NonzeroScreenOriginAndUnequalPixelScaleAreRespected)
{
	const auto Viewport = ExDummyMiniViewLayout::ResolveViewport({30.0f, 40.0f, 50.0f, 30.0f}, {10.0f, 20.0f, 400.0f, 200.0f}, 1200, 800);
	EXPECT_EQ(Viewport.m_X, 60);
	EXPECT_EQ(Viewport.m_Y, 80);
	EXPECT_EQ(Viewport.m_W, 150);
	EXPECT_EQ(Viewport.m_H, 120);
}

TEST(ExDummyMiniViewLayout, PartialOffscreenContentUsesVisibleIntersection)
{
	const CUIRect Screen{0.0f, 0.0f, 600.0f, 300.0f};
	const auto TopLeft = ExDummyMiniViewLayout::ResolveViewport({-10.0f, -20.0f, 120.0f, 80.0f}, Screen, 1800, 900);
	EXPECT_EQ(TopLeft.m_X, 0);
	EXPECT_EQ(TopLeft.m_Y, 0);
	EXPECT_EQ(TopLeft.m_W, 330);
	EXPECT_EQ(TopLeft.m_H, 180);
	const auto TopLeftClip = TopLeft.ResolveClip(ExDummyMiniViewLayout::EBackend::OPENGL, 1800, 900);
	ASSERT_TRUE(TopLeftClip.has_value());
	EXPECT_EQ(TopLeftClip->m_X, 0);
	EXPECT_EQ(TopLeftClip->m_Y, 720);
	EXPECT_EQ(TopLeftClip->m_W, 330);
	EXPECT_EQ(TopLeftClip->m_H, 180);
	const auto BottomRight = ExDummyMiniViewLayout::ResolveViewport({590.0f, 280.0f, 120.0f, 80.0f}, Screen, 1800, 900);
	EXPECT_EQ(BottomRight.m_X, 1770);
	EXPECT_EQ(BottomRight.m_Y, 840);
	EXPECT_EQ(BottomRight.m_W, 30);
	EXPECT_EQ(BottomRight.m_H, 60);
	const auto BottomRightClip = BottomRight.ResolveClip(ExDummyMiniViewLayout::EBackend::OPENGL, 1800, 900);
	ASSERT_TRUE(BottomRightClip.has_value());
	EXPECT_EQ(BottomRightClip->m_X, 0);
	EXPECT_EQ(BottomRightClip->m_Y, 840);
	EXPECT_EQ(BottomRightClip->m_W, 30);
	EXPECT_EQ(BottomRightClip->m_H, 60);
}

TEST(ExDummyMiniViewLayout, OutsideOrEmptyContentDoesNotCreateViewport)
{
	const CUIRect Screen{0.0f, 0.0f, 600.0f, 300.0f};
	for(const CUIRect Content : {CUIRect{-130.0f, 20.0f, 120.0f, 80.0f}, CUIRect{600.0f, 20.0f, 120.0f, 80.0f}, CUIRect{20.0f, 300.0f, 120.0f, 80.0f}, CUIRect{20.0f, 20.0f, 0.0f, 80.0f}})
		EXPECT_FALSE(ExDummyMiniViewLayout::ResolveViewport(Content, Screen, 1800, 900).IsVisible());
	EXPECT_FALSE(ExDummyMiniViewLayout::ResolveViewport(Screen, {}, 1800, 900).IsVisible());
	EXPECT_FALSE(ExDummyMiniViewLayout::ResolveViewport(Screen, Screen, 0, 900).IsVisible());
}

TEST(ExDummyMiniViewLayout, FractionalEdgesRoundConsistentlyAtHighDpi)
{
	const auto Viewport = ExDummyMiniViewLayout::ResolveViewport({10.2f, 20.3f, 30.5f, 40.4f}, {0.0f, 0.0f, 100.0f, 100.0f}, 250, 250);
	EXPECT_EQ(Viewport.m_X, 26);
	EXPECT_EQ(Viewport.m_Y, 51);
	EXPECT_EQ(Viewport.m_W, 76);
	EXPECT_EQ(Viewport.m_H, 101);
}

TEST(ExDummyMiniViewLayout, OpenGLClipIsRelativeToViewportRegardlessOfScreenPosition)
{
	const CUIRect Screen{0.0f, 0.0f, 600.0f, 300.0f};
	for(float X : {0.0f, 100.0f, 480.0f})
		for(float Y : {0.0f, 20.0f, 220.0f})
		{
			SCOPED_TRACE(X);
			SCOPED_TRACE(Y);
			const auto Viewport = ExDummyMiniViewLayout::ResolveViewport({X, Y, 120.0f, 80.0f}, Screen, 1800, 900);
			const auto Clip = Viewport.ResolveClip(ExDummyMiniViewLayout::EBackend::OPENGL, 1800, 900);
			ASSERT_TRUE(Clip.has_value());
			EXPECT_EQ(Clip->m_X, 0);
			EXPECT_EQ(Clip->m_Y, 660);
			EXPECT_EQ(Clip->m_W, 360);
			EXPECT_EQ(Clip->m_H, 240);
			// 转为左下原点后，裁剪的偏移必须为零；后端负责叠加一次实际视口原点。
			EXPECT_EQ(graphics_viewport::OpenGLViewportY(900, Clip->m_Y, Clip->m_H), 0);
		}
}

TEST(ExDummyMiniViewLayout, DetectedBackendNamesSelectClipSemantics)
{
	using ExDummyMiniViewLayout::EBackend;
	EXPECT_EQ(ExDummyMiniViewLayout::ResolveBackend("OpenGL"), EBackend::OPENGL);
	EXPECT_EQ(ExDummyMiniViewLayout::ResolveBackend("GLES"), EBackend::OPENGL);
	EXPECT_EQ(ExDummyMiniViewLayout::ResolveBackend("Vulkan"), EBackend::VULKAN);
	EXPECT_EQ(ExDummyMiniViewLayout::ResolveBackend(""), EBackend::UNKNOWN);
	EXPECT_EQ(ExDummyMiniViewLayout::ResolveBackend(nullptr), EBackend::UNKNOWN);
	EXPECT_EQ(ExDummyMiniViewLayout::ResolveBackend("Unsupported"), EBackend::UNKNOWN);
}

TEST(ExDummyMiniViewLayout, VulkanViewportLeavesScissorToPresentedExtent)
{
	for(const ExDummyMiniViewLayout::SViewport Viewport : {
		    ExDummyMiniViewLayout::SViewport{0, 0, 1, 1},
		    ExDummyMiniViewLayout::SViewport{1799, 899, 1, 1},
		    ExDummyMiniViewLayout::SViewport{300, 60, 360, 240},
		    ExDummyMiniViewLayout::SViewport{0, 0, 1800, 900}})
	{
		SCOPED_TRACE(Viewport.m_X);
		SCOPED_TRACE(Viewport.m_Y);
		SCOPED_TRACE(Viewport.m_W);
		// 不提交前端尺寸的裁剪框，让 Vulkan 使用真实 presented extent。
		EXPECT_FALSE(Viewport.ResolveClip(ExDummyMiniViewLayout::EBackend::VULKAN, 1800, 900).has_value());
	}
}

TEST(ExDummyMiniViewLayout, VulkanClipDoesNotAssumeCanvasEqualsPresentedExtent)
{
	const ExDummyMiniViewLayout::SViewport Viewport{300, 60, 360, 240};
	for(const auto &Canvas : {std::pair{1800, 900}, std::pair{3840, 2160}, std::pair{1000, 1000}})
	{
		SCOPED_TRACE(Canvas.first);
		SCOPED_TRACE(Canvas.second);
		EXPECT_FALSE(Viewport.ResolveClip(ExDummyMiniViewLayout::EBackend::VULKAN, Canvas.first, Canvas.second).has_value());
	}
}

TEST(ExDummyMiniViewLayout, UnknownBackendOrEmptyCanvasDoesNotAssumeOpenGLClip)
{
	using ExDummyMiniViewLayout::EBackend;
	const ExDummyMiniViewLayout::SViewport Viewport{300, 60, 360, 240};
	EXPECT_FALSE(Viewport.ResolveClip(EBackend::UNKNOWN, 1800, 900).has_value());
	EXPECT_FALSE(Viewport.ResolveClip(EBackend::VULKAN, 0, 900).has_value());
	EXPECT_FALSE(Viewport.ResolveClip(EBackend::OPENGL, 1800, 0).has_value());
	EXPECT_FALSE(ExDummyMiniViewLayout::SViewport{}.ResolveClip(EBackend::VULKAN, 1800, 900).has_value());
}

TEST(ExDummyMiniViewLayout, FrameLayersShareContentExtent)
{
	const ExDummyMiniViewLayout::SFrameStyle Style;
	const auto Frame = ExDummyMiniViewLayout::ResolveFrame({100.0f, 20.0f, 160.0f, 90.0f}, 8.0f, Style);
	ASSERT_TRUE(Frame.m_HasContent);
	EXPECT_FLOAT_EQ(Frame.m_Outer.x, 100.0f);
	EXPECT_FLOAT_EQ(Frame.m_Outer.w, 160.0f);
	EXPECT_FLOAT_EQ(Frame.m_Content.x, 100.0f + Style.m_BezelWidth);
	EXPECT_FLOAT_EQ(Frame.m_Content.y, 20.0f + Style.m_BezelWidth);
	EXPECT_FLOAT_EQ(Frame.m_Content.w, 160.0f - Style.m_BezelWidth * 2.0f);
	EXPECT_FLOAT_EQ(Frame.m_Content.h, 90.0f - Style.m_BezelWidth * 2.0f);
	EXPECT_FLOAT_EQ(Frame.m_ContentRadius, 8.0f - Style.m_BezelWidth);
	EXPECT_FLOAT_EQ(Frame.m_Accent.x, 100.0f + Style.m_RimWidth);
	EXPECT_FLOAT_EQ(Frame.m_AccentRadius, 8.0f - Style.m_RimWidth);
	EXPECT_FLOAT_EQ(Frame.m_Body.x, 100.0f + Style.m_RimWidth + Style.m_AccentWidth);
	EXPECT_FLOAT_EQ(Frame.m_BodyRadius, 8.0f - Style.m_RimWidth - Style.m_AccentWidth);
	// 边框环带的环带宽（SDF BorderWidth）就是内容内缩量：两者同源才不会露缝。
	EXPECT_FLOAT_EQ(Frame.m_BezelWidth, Style.m_BezelWidth);
}

TEST(ExDummyMiniViewLayout, FrameClampsBezelOnTinyRect)
{
	const ExDummyMiniViewLayout::SFrameStyle Style;
	const auto Frame = ExDummyMiniViewLayout::ResolveFrame({0.0f, 0.0f, 3.0f, 2.0f}, 5.0f, Style);
	EXPECT_FLOAT_EQ(Frame.m_Radius, 1.0f);
	EXPECT_FLOAT_EQ(Frame.m_BezelWidth, 1.0f);
	EXPECT_FLOAT_EQ(Frame.m_Content.w, 1.0f);
	EXPECT_FLOAT_EQ(Frame.m_Content.h, 0.0f);
	EXPECT_FALSE(Frame.m_HasContent);
	EXPECT_FLOAT_EQ(Frame.m_ContentRadius, 0.0f);
	// 包边与强调线不能超过整体边框宽度，退化时也不会画出负宽度环带。
	EXPECT_LE(Frame.m_RimWidth + Frame.m_AccentWidth, Frame.m_BezelWidth + 0.0001f);
	for(const CUIRect Outer : {CUIRect{0.0f, 0.0f, 0.0f, 40.0f}, CUIRect{0.0f, 0.0f, 40.0f, 0.0f}, CUIRect{0.0f, 0.0f, -4.0f, -4.0f}})
	{
		const auto Empty = ExDummyMiniViewLayout::ResolveFrame(Outer, 6.0f, Style);
		EXPECT_FALSE(Empty.m_HasContent);
		EXPECT_FLOAT_EQ(Empty.m_Radius, 0.0f);
		EXPECT_FLOAT_EQ(Empty.m_BezelWidth, 0.0f);
	}
}

TEST(ExDummyMiniViewLayout, FrameCornerRadiiFollowShaderOrder)
{
	const vec4 Corners = ExDummyMiniViewLayout::ResolveFrameCornerRadii(6.0f, IGraphics::CORNER_TL | IGraphics::CORNER_BR);
	EXPECT_FLOAT_EQ(Corners.x, 6.0f);
	EXPECT_FLOAT_EQ(Corners.y, 0.0f);
	EXPECT_FLOAT_EQ(Corners.z, 6.0f);
	EXPECT_FLOAT_EQ(Corners.w, 0.0f);
	const vec4 All = ExDummyMiniViewLayout::ResolveFrameCornerRadii(4.0f, IGraphics::CORNER_ALL);
	EXPECT_FLOAT_EQ(All.x, 4.0f);
	EXPECT_FLOAT_EQ(All.y, 4.0f);
	EXPECT_FLOAT_EQ(All.z, 4.0f);
	EXPECT_FLOAT_EQ(All.w, 4.0f);
	const vec4 None = ExDummyMiniViewLayout::ResolveFrameCornerRadii(4.0f, IGraphics::CORNER_NONE);
	EXPECT_FLOAT_EQ(None.x, 0.0f);
	EXPECT_FLOAT_EQ(None.y, 0.0f);
	EXPECT_FLOAT_EQ(None.z, 0.0f);
	EXPECT_FLOAT_EQ(None.w, 0.0f);
}
