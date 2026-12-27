#include <engine/client/glyph_lookup_cache.h>
#include <engine/client/glyph_outline.h>
#include <engine/client/ex_glyph_geometry.h>

#include <gtest/gtest.h>

#include <array>
#include <vector>

TEST(ExGlyphOutline, IntegerRadiiRetainExistingCoverage)
{
	std::array<unsigned char, 121> Input{}, Legacy{}, Continuous{};
	Input[0] = 127;
	Input[60] = 255;
	Input[120] = 200;
	for(int Radius = 0; Radius <= 4; ++Radius)
	{
		ExGrowGlyphOutline(Input.data(), Legacy.data(), 11, 11, Radius);
		ExGrowGlyphOutlineContinuous(Input.data(), Continuous.data(), 11, 11, Radius);
		EXPECT_EQ(Continuous, Legacy) << Radius;
	}
}

TEST(ExGlyphOutline, FractionalRadiusChangesCoverageGraduallyAndPreservesFill)
{
	std::array<unsigned char, 25> Input{}, Smaller{}, Larger{};
	Input[12] = 255;
	Input[0] = 120;
	ExGrowGlyphOutlineContinuous(Input.data(), Smaller.data(), 5, 5, 0.5f);
	ExGrowGlyphOutlineContinuous(Input.data(), Larger.data(), 5, 5, 0.75f);
	EXPECT_GT(Smaller[13], 0);
	EXPECT_LT(Smaller[13], Larger[13]);
	EXPECT_LT(Larger[13], 255);
	for(size_t i = 0; i < Input.size(); ++i)
	{
		EXPECT_GE(Smaller[i], Input[i]);
		EXPECT_GE(Larger[i], Smaller[i]);
	}
}

TEST(ExGlyphOutline, RadiusThresholdDoesNotDoubleWorldThickness)
{
	for(int Size : {17, 18, 48, 49, 128})
		EXPECT_NEAR(ExNameplateGlyphOutlineRadius(Size) / Size, 0.05f, 0.000001f);
	EXPECT_FLOAT_EQ(ExNameplateGlyphOutlineRadius(-100), 0.3f);
	EXPECT_FLOAT_EQ(ExNameplateGlyphOutlineRadius(1000), 6.4f);
}

TEST(ExGlyphOutline, ClippedSinglePixelAndEmptyBuffersAreSafe)
{
	unsigned char Input = 177, Output = 0;
	ExGrowGlyphOutlineContinuous(&Input, &Output, 1, 1, 6.4f);
	EXPECT_EQ(Output, Input);
	ExGrowGlyphOutlineContinuous(nullptr, nullptr, 0, 0, 0.0f);
	ExGrowGlyphOutlineContinuous(&Input, &Output, 1, 1, 0.0f);
	EXPECT_EQ(Output, Input);
}

TEST(ExGlyphGeometry, NestedContourBecomesHoleAndTriangulatesIndependently)
{
	FT_Vector aPoints[] = {
		{0, 0},
		{256, 0},
		{256, 256},
		{0, 256},
		{64, 64},
		{64, 192},
		{192, 192},
		{192, 64},
	};
	// FT_Outline 的 tags/contours 在 FreeType 2.11 之前的头文件里是 char*/short*，
	// 之后改成 unsigned char*/unsigned short*。本地与 CI 用的版本不一致，
	// 直接赋值总有一侧是非法隐式转换，按目标字段类型显式转换。
	unsigned char aTags[] = {
		FT_CURVE_TAG_ON,
		FT_CURVE_TAG_ON,
		FT_CURVE_TAG_ON,
		FT_CURVE_TAG_ON,
		FT_CURVE_TAG_ON,
		FT_CURVE_TAG_ON,
		FT_CURVE_TAG_ON,
		FT_CURVE_TAG_ON,
	};
	unsigned short aContours[] = {3, 7};
	FT_Outline Outline{};
	Outline.n_contours = 2;
	Outline.n_points = 8;
	Outline.points = aPoints;
	Outline.tags = reinterpret_cast<decltype(Outline.tags)>(aTags);
	Outline.contours = reinterpret_cast<decltype(Outline.contours)>(aContours);
	Outline.flags = FT_OUTLINE_NONE;
	FT_Glyph_Metrics Metrics{};
	Metrics.width = 256;
	Metrics.height = 256;
	Metrics.horiBearingX = 0;
	Metrics.horiBearingY = 256;
	Metrics.horiAdvance = 320;

	SExGlyphGeometry Geometry;
	ASSERT_TRUE(ExBuildGlyphGeometry(Outline, Metrics, 16, false, false, Geometry));
	ASSERT_EQ(Geometry.m_vContours.size(), 2u);
	EXPECT_EQ(Geometry.m_FillRule, EExGlyphFillRule::NON_ZERO);
	EXPECT_EQ(Geometry.m_vContours[0].m_Depth, 0);
	EXPECT_EQ(Geometry.m_vContours[1].m_Depth, 1);
	EXPECT_NE(Geometry.m_vContours[0].m_WindingSign, Geometry.m_vContours[1].m_WindingSign);
	EXPECT_GT(Geometry.m_vContours[0].m_vTriangles.size(), 0u);
	EXPECT_GT(Geometry.m_vContours[1].m_vTriangles.size(), 0u);
}

TEST(ExGlyphGeometry, GpuCoverageDownsampleUsesWhiteBackground)
{
	std::array<uint8_t, 16> aRgba{};
	aRgba.fill(255);
	std::array<uint8_t, 4> aFill{};
	ASSERT_TRUE(ExDownsampleGpuGlyphCoverage(aRgba.data(), 2, 2, 0, 0, 1, 1, 2, EExGlyphFillRule::EVEN_ODD, aFill.data()));
	EXPECT_EQ(aFill[0], 0);

	for(int y = 0; y < 2; ++y)
		for(int x = 0; x < 2; ++x)
			for(int Channel = 0; Channel < 3; ++Channel)
				aRgba[(y * 2 + x) * 4 + Channel] = 0;
	ASSERT_TRUE(ExDownsampleGpuGlyphCoverage(aRgba.data(), 2, 2, 0, 0, 1, 1, 2, EExGlyphFillRule::EVEN_ODD, aFill.data()));
	EXPECT_EQ(aFill[0], 255);
}

TEST(ExGlyphGeometry, GpuCoverageNonZeroUsesSignedWindingChannels)
{
	std::array<uint8_t, 16> aRgba{};
	std::array<uint8_t, 4> aFill{};
	// 4x 超采样中只有一个样本有正环绕，其余无环绕。
	aRgba[0] = 16;
	ASSERT_TRUE(ExDownsampleGpuGlyphCoverage(aRgba.data(), 2, 2, 0, 0, 1, 1, 2, EExGlyphFillRule::NON_ZERO, aFill.data()));
	EXPECT_EQ(aFill[0], 64);

	// 正负环绕相等（外轮廓 + 孔洞）应回到透明：同一采样点红绿通道相同。
	aRgba.fill(0);
	aRgba[0] = 16;
	aRgba[1] = 16;
	ASSERT_TRUE(ExDownsampleGpuGlyphCoverage(aRgba.data(), 2, 2, 0, 0, 1, 1, 2, EExGlyphFillRule::NON_ZERO, aFill.data()));
	EXPECT_EQ(aFill[0], 0);
}

TEST(ExGlyphLookupCache, NameplateAndNormalProfilesNeverCrossHit)
{
	CExGlyphLookupCache<int> Cache;
	int Face = 0, Normal = 1, Nameplate = 2;
	Cache.Store(&Face, 65, 18, &Normal);
	EXPECT_EQ(Cache.Find(&Face, 65, 18), &Normal);
	EXPECT_EQ(Cache.Find(&Face, 65, 18, 1), nullptr);
	Cache.Store(&Face, 65, 18, &Nameplate, 1);
	EXPECT_EQ(Cache.Find(&Face, 65, 18, 1), &Nameplate);
	EXPECT_EQ(Cache.Find(&Face, 65, 18), &Normal);
	Cache.Reset();
	EXPECT_EQ(Cache.Find(&Face, 65, 18, 1), nullptr);
	EXPECT_EQ(Cache.Find(&Face, 65, 18), nullptr);
}
