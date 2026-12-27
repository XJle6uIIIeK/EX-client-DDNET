#include <game/map/ex_entity_overlay_build_plan.h>
#include <game/map/ex_entity_procedural.h>

#include <gtest/gtest.h>

#include <limits>
#include <vector>

namespace
{
	using CPlan = CExEntityOverlayBuildPlan;

	std::vector<CPlan::ECategory> ScheduledCategories(const CPlan &Plan)
	{
		std::vector<CPlan::ECategory> vCategories;
		for(auto Category = Plan.NextPresent(); Category != CPlan::NUM_CATEGORIES; Category = Plan.NextPresent(Category + 1))
			vCategories.push_back(Category);
		return vCategories;
	}
}

TEST(ExEntityOverlayBuildPlan, EmptyAndOrdinaryTilesDoNotScheduleSpecialLayers)
{
	CPlan Plan;
	EXPECT_TRUE(ScheduledCategories(Plan).empty());
	for(const int Index : {TILE_AIR, TILE_SOLID, TILE_NOHOOK, TILE_SWITCHTIMEDOPEN})
		Plan.Record(Index);
	EXPECT_TRUE(ScheduledCategories(Plan).empty());
}

TEST(ExEntityOverlayBuildPlan, LiveFreezeAliasesScheduleTheirMatchingLayers)
{
	CPlan Plan;
	Plan.Record(TILE_LFREEZE);
	Plan.Record(TILE_LUNFREEZE);
	EXPECT_EQ(ScheduledCategories(Plan), (std::vector<CPlan::ECategory>{CPlan::FREEZE, CPlan::UNFREEZE}));
}

TEST(ExEntityOverlayBuildPlan, RepeatedTilesAndAliasesBuildEachCategoryOnce)
{
	CPlan Plan;
	for(const int Index : {TILE_LFREEZE, TILE_FREEZE, TILE_FREEZE, TILE_LUNFREEZE, TILE_UNFREEZE})
		Plan.Record(Index);
	EXPECT_EQ(ScheduledCategories(Plan), (std::vector<CPlan::ECategory>{CPlan::FREEZE, CPlan::UNFREEZE}));
}

TEST(ExEntityOverlayBuildPlan, MixedTilesKeepTheExistingSpecialLayerOrder)
{
	CPlan Plan;
	for(const int Index : {TILE_DUNFREEZE, TILE_DFREEZE, TILE_UNFREEZE, TILE_FREEZE, TILE_DEATH, TILE_AIR})
		Plan.Record(Index);
	EXPECT_EQ(ScheduledCategories(Plan), (std::vector<CPlan::ECategory>{CPlan::DEATH, CPlan::FREEZE, CPlan::UNFREEZE, CPlan::DEEP_FREEZE, CPlan::DEEP_UNFREEZE}));
}

TEST(ExEntityOverlayBuildPlan, FreshPlanDoesNotRetainPreviousMapCategories)
{
	CPlan Plan;
	Plan.Record(TILE_DEATH);
	ASSERT_EQ(ScheduledCategories(Plan), (std::vector<CPlan::ECategory>{CPlan::DEATH}));
	Plan = CPlan{};
	Plan.Record(TILE_DUNFREEZE);
	EXPECT_EQ(ScheduledCategories(Plan), (std::vector<CPlan::ECategory>{CPlan::DEEP_UNFREEZE}));
}

TEST(ExEntityOverlayBuildPlan, FreezeCategoriesDoNotScheduleDeathOrOrdinaryTiles)
{
	CPlan Plan;
	for(const int Index : {TILE_DEATH, TILE_FREEZE, TILE_SWITCHTIMEDOPEN, TILE_LUNFREEZE})
		Plan.Record(Index, false);
	EXPECT_EQ(ScheduledCategories(Plan), (std::vector<CPlan::ECategory>{CPlan::FREEZE, CPlan::UNFREEZE}));
}

TEST(ExEntityOverlayBuildPlan, SurfaceEdgeCacheClipsToViewAndKeepsOwnedFillets)
{
	CExEntitySurfaceEdges Edges;
	Edges.Add(2, 0, {0});
	Edges.Add(0, 1, {0});
	Edges.Add(1, 1, {EX_ENTITY_INTERIOR_NEIGHBORS});
	Edges.Add(2, 1, {EX_ENTITY_INTERIOR_NEIGHBORS | (EX_ENTITY_CORNER_TOP_LEFT << 8)});
	Edges.Add(3, 1, {EX_ENTITY_NEIGHBOR_TOP});
	Edges.Add(2, 2, {0});
	Edges.Finish();
	std::vector<ivec2> vVisible;
	const auto Visit = [&](int X, int Y) { vVisible.emplace_back(X, Y); };
	Edges.ForEach(1, 1, 3, 2, Visit);
	EXPECT_EQ(vVisible, (std::vector<ivec2>{{2, 1}}));

	Edges.Clear();
	vVisible.clear();
	Edges.ForEach(1, 1, 3, 2, Visit);
	EXPECT_EQ(vVisible, (std::vector<ivec2>{{1, 1}, {2, 1}}));
}

TEST(ExEntityOverlayBuildPlan, ProceduralFillReplacesEverySupportedCategory)
{
	for(const int Style : {0, 1, 2})
	{
		EXPECT_EQ(ExEntityProceduralFillReplacesCategory(Style, CPlan::DEATH), Style != 0);
		EXPECT_EQ(ExEntityProceduralFillReplacesCategory(Style, CPlan::FREEZE), Style != 0);
		EXPECT_EQ(ExEntityProceduralFillReplacesCategory(Style, CPlan::UNFREEZE), Style != 0);
		EXPECT_EQ(ExEntityProceduralFillReplacesCategory(Style, CPlan::DEEP_FREEZE), Style != 0);
		EXPECT_EQ(ExEntityProceduralFillReplacesCategory(Style, CPlan::DEEP_UNFREEZE), Style != 0);
		EXPECT_EQ(ExEntityProceduralFillReplacesCategory(Style, CPlan::START), Style != 0);
		EXPECT_EQ(ExEntityProceduralFillReplacesCategory(Style, CPlan::FINISH), Style != 0);
	}
	EXPECT_TRUE(ExEntityProceduralFillReplacesCategory(99, CPlan::FREEZE));
}

TEST(ExEntityOverlayBuildPlan, WallRunsClipToViewAndKeepMaterialAndBoundaryChanges)
{
	constexpr unsigned Interior = EX_ENTITY_INTERIOR_NEIGHBORS;
	constexpr unsigned Boundary = Interior & ~EX_ENTITY_NEIGHBOR_TOP;
	const int aGrid[] = {8, 8, 8, 8, 9, 9, 0, 8, 8, 8, 8, 8, 8, 8};
	const uint32_t aSurface[] = {Interior, Interior, Interior, Boundary, Interior, Interior, 0,
		Interior, Interior, Interior, Interior, Interior, Interior, Interior};
	CExEntityWallRuns Runs;
	Runs.Build(7, 2, aGrid, aSurface);
	using TSpan = std::array<int, 5>;
	std::vector<TSpan> vVisible;
	const auto Collect = [&](int Start, int Row, int End, int Category, unsigned Neighbors) {
		vVisible.push_back({Start, Row, End, Category, static_cast<int>(Neighbors)});
	};
	Runs.ForEach(1, -1, 5, 1, Collect);
	EXPECT_EQ(vVisible, (std::vector<TSpan>{{1, 0, 3, 0, Interior}, {3, 0, 4, 0, Boundary}, {4, 0, 5, 1, Interior}}));
	vVisible.clear();
	Runs.ForEach(2, 1, 6, 9, Collect);
	EXPECT_EQ(vVisible, (std::vector<TSpan>{{2, 1, 6, 0, Interior}}));
	Runs.Build(7, 1, aGrid, aSurface);
	EXPECT_FALSE(Runs.Valid());
}

TEST(ExEntityOverlayBuildPlan, ProceduralFillColorUsesSpecifiedTintAndComposedOpacity)
{
	const auto Death = ExEntityProceduralFillColor(1, CPlan::DEATH, 100, 100);
	EXPECT_NEAR(Death.r, 0xD6 / 255.0f, 0.0001f);
	EXPECT_NEAR(Death.g, 0x45 / 255.0f, 0.0001f);
	EXPECT_NEAR(Death.b, 0x45 / 255.0f, 0.0001f);
	EXPECT_NEAR(Death.a, 0.16f, 0.0001f);

	const auto Freeze = ExEntityProceduralFillColor(2, CPlan::FREEZE, 50, 40);
	EXPECT_NEAR(Freeze.r, 0x5A / 255.0f, 0.0001f);
	EXPECT_NEAR(Freeze.g, 0xA9 / 255.0f, 0.0001f);
	EXPECT_NEAR(Freeze.b, 0xE6 / 255.0f, 0.0001f);
	EXPECT_NEAR(Freeze.a, 0.22f * 0.5f * 0.4f, 0.0001f);

	EXPECT_EQ(ExEntityProceduralFillColor(1, CPlan::NUM_CATEGORIES, 100, 100).a, 0.0f);
	EXPECT_EQ(ExEntityProceduralFillColor(0, CPlan::FREEZE, 100, 100).a, 0.0f);
	EXPECT_EQ(ExEntityProceduralFillColor(1, CPlan::FREEZE, -50, 500).a, 0.0f);
	EXPECT_NEAR(ExEntityProceduralFillColor(1, CPlan::FREEZE, 500, 500).a, 0.22f, 0.0001f);
}

TEST(ExEntityOverlayBuildPlan, StartAndFinishUseTheirOwnProceduralCategories)
{
	CPlan Plan;
	Plan.Record(TILE_START);
	Plan.Record(TILE_FINISH);
	EXPECT_EQ(ScheduledCategories(Plan), (std::vector<CPlan::ECategory>{CPlan::START, CPlan::FINISH}));

	const auto Start = ExEntityProceduralFillColor(1, CPlan::START, 100, 100);
	EXPECT_NEAR(Start.r, 0x2F / 255.0f, 0.0001f);
	EXPECT_NEAR(Start.g, 0x9E / 255.0f, 0.0001f);
	EXPECT_NEAR(Start.b, 0x63 / 255.0f, 0.0001f);
	EXPECT_NEAR(Start.a, 0.20f, 0.0001f);
}

TEST(ExEntityProcedural, SolidStartAndFinishMosaicsUseTwoByTwoReferenceContrast)
{
	const ColorRGBA Base(0.4f, 0.6f, 0.8f, 0.5f);
	EXPECT_EQ(ExEntityMosaicCells(EX_ENTITY_STYLE_SOLID), 2);

	const auto StartBright = ExEntityMosaicCellColor(EX_ENTITY_STYLE_SOLID, true, Base, 0, 0);
	const auto StartMuted = ExEntityMosaicCellColor(EX_ENTITY_STYLE_SOLID, true, Base, 0, 1);
	const auto FinishMuted = ExEntityMosaicCellColor(EX_ENTITY_STYLE_SOLID, false, Base, 0, 1);
	EXPECT_NEAR(StartBright.a, Base.a, 0.0001f);
	EXPECT_NEAR(StartMuted.a, Base.a * (0.16f / 0.55f), 0.0001f);
	EXPECT_NEAR(FinishMuted.a, Base.a * (0.16f / 0.48f), 0.0001f);
}

TEST(ExEntityProcedural, EnamelMosaicUsesFourQuadrantsWithCheckerDetails)
{
	const ColorRGBA Base(0.5f, 0.5f, 0.5f, 0.75f);
	EXPECT_EQ(ExEntityMosaicCells(EX_ENTITY_STYLE_ENAMEL), 4);

	const auto Light = ExEntityMosaicCellColor(EX_ENTITY_STYLE_ENAMEL, true, Base, 0, 0);
	const auto LightCheck = ExEntityMosaicCellColor(EX_ENTITY_STYLE_ENAMEL, true, Base, 0, 1);
	const auto Dark = ExEntityMosaicCellColor(EX_ENTITY_STYLE_ENAMEL, true, Base, 0, 2);
	EXPECT_NEAR(Light.a, Base.a, 0.0001f);
	EXPECT_NEAR(LightCheck.a, Base.a, 0.0001f);
	EXPECT_NE(Light.r, LightCheck.r);
	EXPECT_NE(Light.r, Dark.r);
	EXPECT_NEAR(Dark.a, Base.a, 0.0001f);
}

TEST(ExEntityProcedural, BorderPulseHasBoundedLowFrequencyBrightness)
{
	EXPECT_NEAR(ExEntityPulseBrightness(0.0f), 0.68f, 0.0001f);
	EXPECT_NEAR(ExEntityPulseBrightness(0.8f), 1.0f, 0.0001f);
	EXPECT_NEAR(ExEntityPulseBrightness(2.4f), 0.36f, 0.0001f);
	EXPECT_NEAR(ExEntityPulseBrightness(3.2f), 0.68f, 0.0001f);
	EXPECT_EQ(ExEntityPulseBrightness(std::numeric_limits<float>::infinity()), 1.0f);
}

TEST(ExEntityProcedural, BorderEffectsResolveIndependentlyForEveryRenderedTileType)
{
	const std::array<int, EX_ENTITY_EFFECT_TARGET_COUNT> aEffects = {
		EX_ENTITY_EFFECT_GLOW,
		EX_ENTITY_EFFECT_PULSE,
		EX_ENTITY_EFFECT_OFF,
		EX_ENTITY_EFFECT_GLOW,
		EX_ENTITY_EFFECT_PULSE,
		EX_ENTITY_EFFECT_OFF,
		EX_ENTITY_EFFECT_GLOW,
		EX_ENTITY_EFFECT_PULSE,
		EX_ENTITY_EFFECT_OFF,
		EX_ENTITY_EFFECT_GLOW,
		EX_ENTITY_EFFECT_PULSE,
	};
	const int aTypes[] = {
		EX_ENTITY_GRID_WALL_SOLID,
		EX_ENTITY_GRID_WALL_NOHOOK,
		CPlan::DEATH + 1,
		CPlan::FREEZE + 1,
		CPlan::DEEP_FREEZE + 1,
		CPlan::UNFREEZE + 1,
		CPlan::DEEP_UNFREEZE + 1,
		CPlan::START + 1,
		CPlan::FINISH + 1,
		EX_ENTITY_SURFACE_TELE_ENTRANCE,
		TILE_TELEOUT,
	};

	ASSERT_EQ(std::size(aTypes), std::size(aEffects));
	for(size_t Index = 0; Index < std::size(aTypes); ++Index)
	{
		EXPECT_EQ(ExEntityEffectTargetForType(aTypes[Index]), static_cast<int>(Index));
		EXPECT_EQ(ExEntityEffectForType(aTypes[Index], aEffects), aEffects[Index]);
	}
	EXPECT_EQ(ExEntityEffectForType(TILE_AIR, aEffects), EX_ENTITY_EFFECT_OFF);
}

TEST(ExEntityProcedural, RoundedCornersOnlyApplyToRegionOuterCorners)
{
	EXPECT_EQ(ExEntityRoundedCornerMask(0), EX_ENTITY_CORNER_TOP_LEFT | EX_ENTITY_CORNER_TOP_RIGHT | EX_ENTITY_CORNER_BOTTOM_RIGHT | EX_ENTITY_CORNER_BOTTOM_LEFT);
	EXPECT_EQ(ExEntityRoundedCornerMask(EX_ENTITY_NEIGHBOR_LEFT), EX_ENTITY_CORNER_TOP_RIGHT | EX_ENTITY_CORNER_BOTTOM_RIGHT);
	EXPECT_EQ(ExEntityRoundedCornerMask(EX_ENTITY_NEIGHBOR_RIGHT), EX_ENTITY_CORNER_TOP_LEFT | EX_ENTITY_CORNER_BOTTOM_LEFT);
	EXPECT_EQ(ExEntityRoundedCornerMask(EX_ENTITY_NEIGHBOR_TOP), EX_ENTITY_CORNER_BOTTOM_LEFT | EX_ENTITY_CORNER_BOTTOM_RIGHT);
	EXPECT_EQ(ExEntityRoundedCornerMask(EX_ENTITY_NEIGHBOR_BOTTOM), EX_ENTITY_CORNER_TOP_LEFT | EX_ENTITY_CORNER_TOP_RIGHT);
	EXPECT_EQ(ExEntityRoundedCornerMask(EX_ENTITY_NEIGHBOR_LEFT | EX_ENTITY_NEIGHBOR_TOP), EX_ENTITY_CORNER_BOTTOM_RIGHT);
	EXPECT_EQ(ExEntityRoundedCornerMask(EX_ENTITY_NEIGHBOR_LEFT | EX_ENTITY_NEIGHBOR_RIGHT), 0);
}

TEST(ExEntityProcedural, ConcaveFilletNeedsExactlyOneEmptyCornerQuadrant)
{
	auto Grid = [](bool NW, bool NE, bool SE, bool SW) {
		return [=](int X, int Y) {
			if(X == 0 && Y == 0)
				return NW;
			if(X == 1 && Y == 0)
				return NE;
			if(X == 1 && Y == 1)
				return SE;
			if(X == 0 && Y == 1)
				return SW;
			return false;
		};
	};
	EXPECT_EQ(ExEntityConcaveEmptyQuadrant(1, 1, Grid(false, true, true, true)), EX_ENTITY_CORNER_TOP_LEFT);
	EXPECT_EQ(ExEntityConcaveEmptyQuadrant(1, 1, Grid(true, false, true, true)), EX_ENTITY_CORNER_TOP_RIGHT);
	EXPECT_EQ(ExEntityConcaveEmptyQuadrant(1, 1, Grid(true, true, false, true)), EX_ENTITY_CORNER_BOTTOM_RIGHT);
	EXPECT_EQ(ExEntityConcaveEmptyQuadrant(1, 1, Grid(true, true, true, false)), EX_ENTITY_CORNER_BOTTOM_LEFT);
	EXPECT_EQ(ExEntityConcaveEmptyQuadrant(1, 1, Grid(true, true, true, true)), 0u);
	EXPECT_EQ(ExEntityConcaveEmptyQuadrant(1, 1, Grid(false, false, true, true)), 0u);
	EXPECT_EQ(ExEntityConcaveEmptyQuadrant(1, 1, Grid(false, false, false, true)), 0u);
}

TEST(ExEntityProcedural, MotionLevelAndDeathDistanceControlBrightness)
{
	const auto Still = ExResolveEntityMotion(1, 0, CPlan::FREEZE, 1.0f, 0.0f);
	EXPECT_EQ(Still.m_Brightness, 1.0f);
	EXPECT_EQ(Still.m_ScrollX, 0.0f);

	const auto Standard = ExResolveEntityMotion(1, 1, CPlan::FREEZE, 1.0f, 0.0f);
	const auto Enhanced = ExResolveEntityMotion(1, 2, CPlan::FREEZE, 1.0f, 0.0f);
	EXPECT_GT(Enhanced.m_ScrollX, Standard.m_ScrollX);

	const auto Enamel = ExResolveEntityMotion(EX_ENTITY_STYLE_ENAMEL, 2, CPlan::FREEZE, 1.0f, 0.0f);
	EXPECT_FLOAT_EQ(Enamel.m_Brightness, Enhanced.m_Brightness);
	const auto Skin = ExResolveEntityMotion(EX_ENTITY_STYLE_SKIN, 2, CPlan::FREEZE, 1.0f, 0.0f);
	EXPECT_FLOAT_EQ(Skin.m_Brightness, 1.0f);

	const auto FarDeath = ExResolveEntityMotion(1, 1, CPlan::DEATH, 0.4f, 10.0f);
	const auto NearDeath = ExResolveEntityMotion(1, 1, CPlan::DEATH, 0.4f, 0.0f);
	EXPECT_GT(std::abs(NearDeath.m_Brightness - 1.0f), std::abs(FarDeath.m_Brightness - 1.0f));
}

TEST(ExEntityProcedural, MaterialUvKeepsWorldSpaceContinuousAcrossRepeatBoundary)
{
	SExEntityMaterial Material;
	Material.m_Period = 256.0f;
	Material.m_Phase = vec2(0.0f, 0.0f);
	const vec2 Before = ExEntityMaterialUV(vec2(255.0f, 0.0f), Material);
	const vec2 After = ExEntityMaterialUV(vec2(257.0f, 0.0f), Material);
	// 跨周期时 UV 只能随世界坐标继续前进，不能跳回 0；跳回会把四边形的
	// 一整段插值拉成斜向条纹。
	EXPECT_NEAR(After.x - Before.x, 2.0f / Material.m_Period, 1.0e-5f);
	EXPECT_EQ(After.y, Before.y);
}

TEST(ExEntityProcedural, MaterialVariantsDifferentiateFreezeAndUnfreeze)
{
	const SExEntityMotion Motion;
	const auto Freeze = ExEntityMaterialForCategory(true, CPlan::FREEZE, Motion);
	const auto Unfreeze = ExEntityMaterialForCategory(true, CPlan::UNFREEZE, Motion);
	const auto DeepFreeze = ExEntityMaterialForCategory(true, CPlan::DEEP_FREEZE, Motion);
	const auto Light = ExEntityMaterialForCategory(false, CPlan::FREEZE, Motion);

	EXPECT_TRUE(Freeze.m_Textured);
	EXPECT_FALSE(Light.m_Textured);
	EXPECT_FLOAT_EQ(Freeze.m_Scale.x, 1.0f);
	EXPECT_FLOAT_EQ(Freeze.m_Scale.y, 1.0f);
	EXPECT_GT(Unfreeze.m_Scale.y, Unfreeze.m_Scale.x);
	EXPECT_NE(DeepFreeze.m_Rotation, 0.0f);
	for(const auto &Material : {Freeze, Unfreeze, DeepFreeze})
	{
		EXPECT_GE(Material.m_Phase.x, 0.0f);
		EXPECT_LT(Material.m_Phase.x, 1.0f);
		EXPECT_GE(Material.m_Phase.y, 0.0f);
		EXPECT_LT(Material.m_Phase.y, 1.0f);
	}
}

TEST(ExEntityOverlayBuildPlan, CheckpointStateFollowsCurrentNumber)
{
	using EState = EExEntityCheckpointState;
	EXPECT_EQ(ExEntityCheckpointState(0, 5), EState::UNKNOWN);
	EXPECT_EQ(ExEntityCheckpointState(5, 0), EState::UNKNOWN);
	EXPECT_EQ(ExEntityCheckpointState(3, 5), EState::PASSED);
	EXPECT_EQ(ExEntityCheckpointState(5, 5), EState::PASSED);
	EXPECT_EQ(ExEntityCheckpointState(6, 5), EState::NEXT);
	EXPECT_EQ(ExEntityCheckpointState(9, 5), EState::FUTURE);
}

TEST(ExEntityOverlayBuildPlan, CheckpointTintKeepsSemanticAlpha)
{
	const ColorRGBA Base(1.0f, 1.0f, 1.0f, 0.4f);
	const ColorRGBA Next = ExEntityCheckpointTint(EExEntityCheckpointState::NEXT, Base);
	const ColorRGBA Passed = ExEntityCheckpointTint(EExEntityCheckpointState::PASSED, Base, 1.0f);
	const ColorRGBA Transition = ExEntityCheckpointTint(EExEntityCheckpointState::PASSED, Base, 0.0f);
	EXPECT_FLOAT_EQ(Next.a, Base.a);
	EXPECT_LT(Passed.a, Base.a);
	EXPECT_GT(Passed.g, Passed.r);
	// 刚触发时仍是金色，400ms 内才转绿。
	EXPECT_GT(Transition.r, Transition.g);
}

TEST(ExEntityOverlayBuildPlan, MapColorMixPreservesPaletteAlphaAndSemanticBrightness)
{
	const ColorRGBA Palette(0.84f, 0.27f, 0.27f, 0.23f);
	const ColorRGBA Map(0.0f, 1.0f, 0.0f, 1.0f);
	EXPECT_EQ(ExMixEntityMapColor(Palette, Map, 0).r, Palette.r);
	const ColorRGBA Mixed = ExMixEntityMapColor(Palette, Map, 100);
	EXPECT_FLOAT_EQ(Mixed.a, Palette.a);
	EXPECT_LT(Mixed.r, 0.2f);
	EXPECT_GT(Mixed.g, 0.3f);
	EXPECT_LT(Mixed.g, 0.8f);
	// 无效地图色必须原样回退。
	const ColorRGBA Missing = ExMixEntityMapColor(Palette, ColorRGBA(0.0f, 0.0f, 0.0f, 0.0f), 100);
	EXPECT_EQ(Missing.r, Palette.r);
}

TEST(ExEntityProcedural, PackedCellBitsRoundTrip)
{
	const unsigned Packed = ExEntityPackCellBits(5, (int)CPlan::FINISH, true, true, 100);
	EXPECT_EQ(Packed & 0xFu, 5u);
	EXPECT_EQ((Packed >> 4) & 0x7u, (unsigned)CPlan::FINISH);
	EXPECT_NE(Packed & (1u << 7), 0u);
	EXPECT_NE(Packed & (1u << 8), 0u);
	EXPECT_EQ((Packed >> 9) & 0x7Fu, 100u);
}

TEST(ExEntityProcedural, WallGridTypesStayOutsideEntityCategories)
{
	// 墙体复用同一张类型网格，但类型编号必须落在实体分类之外。
	EXPECT_FALSE(ExEntityGridIsWallType(0));
	EXPECT_FALSE(ExEntityGridIsWallType((int)CPlan::FREEZE + 1));
	EXPECT_TRUE(ExEntityGridIsWallType(EX_ENTITY_GRID_WALL_SOLID));
	EXPECT_TRUE(ExEntityGridIsWallType(EX_ENTITY_GRID_WALL_NOHOOK));
	EXPECT_EQ(ExEntityWallCategory(EX_ENTITY_GRID_WALL_SOLID), 0);
	EXPECT_EQ(ExEntityWallCategory(EX_ENTITY_GRID_WALL_NOHOOK), 1);
	// 墙体色板只有两项，任意其它类型都必须落到可钩色而不是越界。
	EXPECT_EQ(ExEntityWallCategory((int)CPlan::FINISH + 1), 0);
}

TEST(ExEntityProcedural, RectangularStripsKeepTheirPerimeterInFreeformSubmission)
{
	const std::array<vec2, 4> aPerimeter = {vec2(0, 0), vec2(32, 0), vec2(32, 3), vec2(0, 3)};
	const auto aFreeform = ExEntityFreeformOrder(aPerimeter);
	EXPECT_EQ(aFreeform[0], vec2(0, 0));
	EXPECT_EQ(aFreeform[1], vec2(32, 0));
	EXPECT_EQ(aFreeform[2], vec2(0, 3));
	EXPECT_EQ(aFreeform[3], vec2(32, 3));
}

TEST(ExEntityProcedural, BatchBoundaryExcludesSharedEdges)
{
	EXPECT_EQ(ExEntityBatchBoundaryMask(EX_ENTITY_NEIGHBOR_LEFT | EX_ENTITY_NEIGHBOR_RIGHT), EX_ENTITY_NEIGHBOR_TOP | EX_ENTITY_NEIGHBOR_BOTTOM);
	EXPECT_EQ(ExEntityBatchBoundaryMask(15), 0u);
}

TEST(ExEntityProcedural, SevenSegmentDigitsCoverEverySegment)
{
	EXPECT_EQ(ExEntitySevenSegmentMask(0), 0x3Fu);
	EXPECT_EQ(ExEntitySevenSegmentMask(8), 0x7Fu);
	EXPECT_EQ(ExEntitySevenSegmentMask(-1), 0u);
	EXPECT_EQ(ExEntitySevenSegmentMask(10), 0u);
	for(int Digit = 0; Digit <= 9; ++Digit)
		EXPECT_NE(ExEntitySevenSegmentMask(Digit), 0u);
}

TEST(ExEntityProcedural, ArcSegmentsScaleWithPixelRadiusAndRejectInvalidInputs)
{
	EXPECT_EQ(ExEntityArcSegments(std::numeric_limits<float>::quiet_NaN()), 1);
	EXPECT_EQ(ExEntityArcSegments(-1.0f), 1);
	EXPECT_EQ(ExEntityArcSegments(0.0f), 1);
	EXPECT_EQ(ExEntityArcSegments(std::numeric_limits<float>::infinity()), 16);
	EXPECT_EQ(ExEntityArcSegments(2.0f), 4);

	int Previous = 0;
	for(const float Radius : {0.25f, 1.0f, 4.0f, 16.0f, 64.0f, 1000000.0f})
	{
		const int Segments = ExEntityArcSegments(Radius);
		EXPECT_GE(Segments, Previous);
		EXPECT_GE(Segments, 1);
		EXPECT_LE(Segments, 16);
		EXPECT_EQ(16 % Segments, 0);
		Previous = Segments;
	}
}
TEST(ExEntityOverlayBuildPlan, RoundedMaterialSeamPreservesTheSharedOutsideContour)
{
	const int Freeze = CExEntityOverlayBuildPlan::FREEZE + 1;
	const int Unfreeze = CExEntityOverlayBuildPlan::UNFREEZE + 1;
	constexpr int Wall = EX_ENTITY_GRID_WALL_SOLID;
	const auto CheckEnclosed = [&](int Material, int Surround) {
		std::array<unsigned, 9> aTopology;
		ExBuildEntitySurfaceTopology(3, 3, aTopology, [&](int X, int Y) {
			return X == 1 && Y == 1 ? Material : Surround;
		});
		return SExEntityCellTopology{aTopology[4]};
	};
	for(const auto Topology : {CheckEnclosed(Wall, Freeze), CheckEnclosed(Unfreeze, Freeze)})
	{
		EXPECT_EQ(Topology.Neighbors(), EX_ENTITY_INTERIOR_NEIGHBORS);
		EXPECT_EQ(Topology.OwnedFillets(), 0u);
		for(int Corner = 0; Corner < 4; ++Corner)
			EXPECT_EQ(Topology.SeamMaterial(Corner), Freeze);
	}
}

TEST(ExEntityOverlayBuildPlan, MaterialTransitionAlongStraightOutsideEdgeHasNoSeam)
{
	const int Freeze = CExEntityOverlayBuildPlan::FREEZE + 1;
	constexpr int Wall = EX_ENTITY_GRID_WALL_SOLID;
	for(const auto Outside : {ivec2(0, -1), ivec2(1, 0), ivec2(0, 1), ivec2(-1, 0)})
	{
		const ivec2 Interface(-Outside.y, Outside.x);
		std::array<unsigned, 25> aTopology;
		ExBuildEntitySurfaceTopology(5, 5, aTopology, [&](int X, int Y) {
			if((X - 2) * Outside.x + (Y - 2) * Outside.y > 0)
				return 0;
			return (X - 2) * Interface.x + (Y - 2) * Interface.y > 0 ? Freeze : Wall;
		});
		const SExEntityCellTopology WallTopology{aTopology[12]};
		const SExEntityCellTopology FreezeTopology{aTopology[12 + Interface.y * 5 + Interface.x]};
		for(const auto Topology : {WallTopology, FreezeTopology})
		{
			EXPECT_EQ(Topology.MaterialSeams(), 0u) << Outside.x << ", " << Outside.y;
			EXPECT_EQ(ExEntityRoundedCornerMask(Topology.Neighbors()), 0u);
		}
	}
}

TEST(ExEntityOverlayBuildPlan, ThreeMaterialJunctionDoesNotRoundOneSideOfTheSharedEdge)
{
	const int Unfreeze = CExEntityOverlayBuildPlan::UNFREEZE + 1;
	constexpr int Solid = EX_ENTITY_GRID_WALL_SOLID;
	constexpr int NoHook = EX_ENTITY_GRID_WALL_NOHOOK;
	const int aaMaterials[2][2] = {{Solid, Solid}, {NoHook, Unfreeze}};
	std::array<unsigned, 4> aTopology;
	ExBuildEntitySurfaceTopology(2, 2, aTopology, [&](int X, int Y) { return aaMaterials[Y][X]; });
	const SExEntityCellTopology Wall{aTopology[2]};
	const SExEntityCellTopology Other{aTopology[3]};
	EXPECT_EQ(Wall.SeamMaterial(1), 0);
	EXPECT_EQ(Other.SeamMaterial(0), 0);
	EXPECT_EQ(ExEntityRoundedCornerMask(Wall.Neighbors()) & EX_ENTITY_CORNER_TOP_RIGHT, 0u);
	EXPECT_EQ(ExEntityRoundedCornerMask(Other.Neighbors()) & EX_ENTITY_CORNER_TOP_LEFT, 0u);
	EXPECT_NE(ExEntityRoundedCornerMask(Other.Neighbors()) & EX_ENTITY_CORNER_BOTTOM_RIGHT, 0u);
}

TEST(ExEntityOverlayBuildPlan, SharedGridVertexAssignsOneFilletForEveryEmptyQuadrant)
{
	constexpr int s_aCorners[] = {2, 3, 1, 0};
	for(int Empty = 0; Empty < 4; ++Empty)
	{
		std::array<unsigned, 4> aTopology;
		ExBuildEntitySurfaceTopology(2, 2, aTopology, [&](int X, int Y) {
			return Y * 2 + X == Empty ? 0 : EX_ENTITY_GRID_WALL_SOLID;
		});
		for(int Cell = 0; Cell < 4; ++Cell)
		{
			const SExEntityCellTopology Topology{aTopology[Cell]};
			const unsigned Corner = 1u << s_aCorners[Cell];
			EXPECT_EQ(Topology.ConcaveCorners(), Cell == Empty ? 0u : Corner);
			EXPECT_EQ(Topology.OwnedFillets(), Cell == 3 - Empty ? Corner : 0u);
		}
	}
}

TEST(ExEntityOverlayBuildPlan, WaterWallJunctionAssignsCurvesToTheCorrectMaterial)
{
	constexpr int aCorners[] = {2, 3, 1, 0};
	const int Water = CExEntityOverlayBuildPlan::FREEZE + 1;
	for(int Empty = 0; Empty < 4; ++Empty)
	{
		for(int WaterCell = 0; WaterCell < 4; ++WaterCell)
		{
			if(WaterCell == Empty)
				continue;
			for(const bool WaterVisible : {true, false})
			{
				SCOPED_TRACE(Empty);
				SCOPED_TRACE(WaterCell);
				SCOPED_TRACE(WaterVisible);
				std::array<unsigned, 4> aTopology;
				ExBuildEntitySurfaceTopology(2, 2, aTopology, [&](int X, int Y) -> int {
					const int Cell = Y * 2 + X;
					if(Cell == Empty)
						return 0;
					if(Cell == WaterCell)
						return WaterVisible ? Water : 0;
					return EX_ENTITY_GRID_WALL_NOHOOK;
				});
				for(int Cell = 0; Cell < 4; ++Cell)
				{
					const SExEntityCellTopology Topology{aTopology[Cell]};
					const unsigned Corner = 1u << aCorners[Cell];
					const bool DiagonalWalls = WaterCell == 3 - Empty;
					const bool OwnsFillet = WaterVisible && Cell == 3 - Empty;
					EXPECT_EQ(Topology.ConcaveCorners() & Corner, WaterVisible && Cell != Empty ? Corner : 0u);
					EXPECT_EQ(Topology.OwnedFillets() & Corner, OwnsFillet ? Corner : 0u);
					EXPECT_EQ(Topology.CellSeams() & (15u << (4 * aCorners[Cell])), 0u);
					const int FilletMaterial = DiagonalWalls ? static_cast<int>(EX_ENTITY_GRID_WALL_NOHOOK) : Water;
					EXPECT_EQ(Topology.SeamMaterial(aCorners[Cell]), OwnsFillet ? FilletMaterial : 0);
					if(Cell != Empty && (WaterVisible || Cell != WaterCell))
					{
						const bool ExposedWallCorner = !WaterVisible && WaterCell == 3 - Empty;
						EXPECT_EQ(ExEntityRoundedCornerMask(Topology.Neighbors()) & Corner, ExposedWallCorner ? Corner : 0u);
					}
				}
			}
		}
	}
}

TEST(ExEntityOverlayBuildPlan, SurfaceVertexSolverAssignsDiagonalWallFilletToTheWaterCell)
{
	const int Water = CExEntityOverlayBuildPlan::FREEZE + 1;
	const auto Vertex = ExResolveEntitySurfaceVertex({0, EX_ENTITY_GRID_WALL_SOLID, Water, EX_ENTITY_GRID_WALL_NOHOOK});
	EXPECT_EQ(Vertex.m_aOwnedFillets[2], EX_ENTITY_CORNER_TOP_LEFT);
	EXPECT_EQ(Vertex.m_aaSeamMaterials[2][0], EX_ENTITY_GRID_WALL_NOHOOK);
	EXPECT_EQ(Vertex.m_aOwnedFillets[1], 0u);
	EXPECT_EQ(Vertex.m_aOwnedFillets[3], 0u);
}

TEST(ExEntityOverlayBuildPlan, VisibleTeleEntranceKeepsSharedWallCornersSquare)
{
	constexpr int aCorners[] = {2, 3, 1, 0};
	for(int Wall = 0; Wall < 4; ++Wall)
	{
		for(const int Adjacent : {Wall ^ 1, Wall ^ 2})
		{
			for(const bool TeleVisible : {false, true})
			{
				SCOPED_TRACE(Wall);
				SCOPED_TRACE(Adjacent);
				SCOPED_TRACE(TeleVisible);
				const auto Material = [&](int X, int Y) -> int {
					if(X < 0 || Y < 0 || X >= 2 || Y >= 2)
						return 0;
					const int Index = Y * 2 + X;
					if(Index == Wall)
						return EX_ENTITY_GRID_WALL_NOHOOK;
					return Index == Adjacent && ExEntityVisibleTeleEntrance(TILE_TELEINEVIL, TeleVisible, false) ? EX_ENTITY_SURFACE_TELE_ENTRANCE : 0;
				};
				std::array<unsigned, 4> aTopology;
				ExBuildEntitySurfaceTopology(2, 2, aTopology, Material);
				const SExEntityCellTopology WallTopology{aTopology[Wall]};
				const unsigned WallCorner = 1u << aCorners[Wall];
				EXPECT_EQ(ExEntityRoundedCornerMask(WallTopology.Neighbors()) & WallCorner, TeleVisible ? 0u : WallCorner);
				const unsigned TeleNeighbors = ExEntityCardinalNeighbors(Adjacent % 2, Adjacent / 2, Material);
				EXPECT_EQ(ExEntityRoundedCornerMask(TeleNeighbors) & (1u << aCorners[Adjacent]), 0u);
			}
		}
	}
}

TEST(ExEntityOverlayBuildPlan, TeleExitDoesNotOccupyAFullSurfaceTile)
{
	EXPECT_FALSE(ExEntityVisibleTeleEntrance(TILE_TELEOUT, true, true));
	EXPECT_FALSE(ExEntityVisibleTeleEntrance(TILE_TELECHECKOUT, true, true));
	EXPECT_FALSE(ExEntityVisibleTeleEntrance(TILE_TELECHECKIN, true, false));
	EXPECT_TRUE(ExEntityVisibleTeleEntrance(TILE_TELECHECKIN, false, true));
}

TEST(ExEntityOverlayBuildPlan, DiagonalContactLeavesBothOutsideCornersRound)
{
	for(int Diagonal = 0; Diagonal < 2; ++Diagonal)
	{
		std::array<unsigned, 4> aTopology;
		ExBuildEntitySurfaceTopology(2, 2, aTopology, [&](int X, int Y) {
			return (X ^ Y) == Diagonal ? EX_ENTITY_GRID_WALL_NOHOOK : 0;
		});
		for(const unsigned Bits : aTopology)
			EXPECT_EQ(Bits, 0u);
	}
}

TEST(ExEntityOverlayBuildPlan, MapEdgeModeControlsOutermostSurfaceContour)
{
	std::array<unsigned, 1> aFiniteTopology;
	std::array<unsigned, 1> aExtendedTopology;
	const auto Sample = [=](int X, int Y) {
		EXPECT_EQ(X, 0);
		EXPECT_EQ(Y, 0);
		return EX_ENTITY_GRID_WALL_SOLID;
	};

	ExBuildEntitySurfaceTopology(1, 1, aFiniteTopology, Sample, false);
	ExBuildEntitySurfaceTopology(1, 1, aExtendedTopology, Sample, true);

	const SExEntityCellTopology Finite{aFiniteTopology[0]};
	const SExEntityCellTopology Extended{aExtendedTopology[0]};
	EXPECT_EQ(Finite.Neighbors(), 0u);
	EXPECT_EQ(Extended.Neighbors(), EX_ENTITY_INTERIOR_NEIGHBORS);
	EXPECT_EQ(Extended.OwnedFillets(), 0u);
	EXPECT_EQ(Extended.MaterialSeams(), 0u);
}

TEST(ExEntityOverlayBuildPlan, MapEdgeExtensionCoversVisibleOutsideStripsAndCorners)
{
	constexpr int Width = 2;
	constexpr int Height = 2;
	const int aaMaterials[Height][Width] = {
		{EX_ENTITY_GRID_WALL_SOLID, EX_ENTITY_GRID_WALL_NOHOOK},
		{EX_ENTITY_GRID_WALL_NOHOOK, EX_ENTITY_GRID_WALL_SOLID},
	};
	std::vector<SExEntityMapEdgeExtension> vExtensions;
	ExForEachEntityMapEdgeExtension(Width, Height, -1, -1, 3, 3, [&](int X, int Y) {
		EXPECT_GE(X, 0);
		EXPECT_LT(X, Width);
		EXPECT_GE(Y, 0);
		EXPECT_LT(Y, Height);
		return aaMaterials[Y][X]; }, [&](const SExEntityMapEdgeExtension &Extension) { vExtensions.push_back(Extension); });

	ASSERT_EQ(vExtensions.size(), 12u);
	const auto Covers = [&](int X, int Y, int ExpectedMaterial) {
		const auto Count = std::count_if(vExtensions.begin(), vExtensions.end(), [&](const SExEntityMapEdgeExtension &Extension) {
			return X >= Extension.m_X && X < Extension.m_X + Extension.m_Width &&
			       Y >= Extension.m_Y && Y < Extension.m_Y + Extension.m_Height;
		});
		ASSERT_EQ(Count, 1) << X << ", " << Y;
		const auto Extension = std::find_if(vExtensions.begin(), vExtensions.end(), [&](const SExEntityMapEdgeExtension &Candidate) {
			return X >= Candidate.m_X && X < Candidate.m_X + Candidate.m_Width &&
			       Y >= Candidate.m_Y && Y < Candidate.m_Y + Candidate.m_Height;
		});
		EXPECT_EQ(Extension->m_Material, ExpectedMaterial) << X << ", " << Y;
	};
	for(int X = -1; X < 3; ++X)
	{
		Covers(X, -1, X <= 0 ? EX_ENTITY_GRID_WALL_SOLID : EX_ENTITY_GRID_WALL_NOHOOK);
		Covers(X, 2, X <= 0 ? EX_ENTITY_GRID_WALL_NOHOOK : EX_ENTITY_GRID_WALL_SOLID);
	}
	for(int Y = 0; Y < Height; ++Y)
	{
		Covers(-1, Y, Y == 0 ? EX_ENTITY_GRID_WALL_SOLID : EX_ENTITY_GRID_WALL_NOHOOK);
		Covers(2, Y, Y == 0 ? EX_ENTITY_GRID_WALL_NOHOOK : EX_ENTITY_GRID_WALL_SOLID);
	}
}

TEST(ExEntityOverlayBuildPlan, MapEdgeExtensionHandlesViewportEntirelyOutsideMap)
{
	std::vector<SExEntityMapEdgeExtension> vExtensions;
	ExForEachEntityMapEdgeExtension(2, 2, -3, -2, 0, -1, [](int X, int Y) {
		EXPECT_EQ(X, 0);
		EXPECT_EQ(Y, 0);
		return EX_ENTITY_GRID_WALL_SOLID; }, [&](const SExEntityMapEdgeExtension &Extension) { vExtensions.push_back(Extension); });

	ASSERT_EQ(vExtensions.size(), 1u);
	EXPECT_EQ(vExtensions[0].m_X, -3);
	EXPECT_EQ(vExtensions[0].m_Y, -2);
	EXPECT_EQ(vExtensions[0].m_Width, 3);
	EXPECT_EQ(vExtensions[0].m_Height, 1);
	EXPECT_EQ(vExtensions[0].m_Material, EX_ENTITY_GRID_WALL_SOLID);
}
