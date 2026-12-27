#include <game/client/components/nameplate_text_effects.h>

#include <gtest/gtest.h>

TEST(ExNameplateEffectLod, FullDrawsCountsGlowAndBorderPasses)
{
	// 无特效：不产生任何额外绘制。
	EXPECT_EQ(ExNameplateEffectFullDraws(0, 1, 4), 0);
	// 只有辉光：每圈 4 个方向。
	EXPECT_EQ(ExNameplateEffectFullDraws(EX_TEXT_EFFECT_GLOW, 1, 4), 4 * 4);
	// 描边范围 1 不额外画圈（本体自带描边），只有范围 >1 才计入。
	EXPECT_EQ(ExNameplateEffectFullDraws(EX_TEXT_EFFECT_BORDER, 1, 0), 0);
	EXPECT_EQ(ExNameplateEffectFullDraws(EX_TEXT_EFFECT_BORDER, 3, 0), 8 * 3);
	// 辉光与描边叠加，并各自受圈数上限约束。
	EXPECT_EQ(
		ExNameplateEffectFullDraws(EX_TEXT_EFFECT_GLOW | EX_TEXT_EFFECT_BORDER, 4, 12),
		EX_NAMEPLATE_EFFECT_GLOW_DRAWS_PER_PASS * EX_NAMEPLATE_EFFECT_GLOW_MAX_PASSES +
			EX_NAMEPLATE_EFFECT_BORDER_DRAWS_PER_PASS * EX_NAMEPLATE_EFFECT_BORDER_MAX_PASSES);
}

TEST(ExNameplateEffectLod, SmoothCountIgnoresJitterAndFollowsRealChanges)
{
	constexpr int DeadZone = EX_NAMEPLATE_EFFECT_LOD_DEAD_ZONE_NAMEPLATES;
	constexpr int StepUp = EX_NAMEPLATE_EFFECT_LOD_STEP_UP_NAMEPLATES;
	constexpr int StepDown = EX_NAMEPLATE_EFFECT_LOD_STEP_DOWN_NAMEPLATES;

	// 死区内不动：屏幕上个别玩家进出不应改变档位。
	EXPECT_EQ(ExNameplateEffectLodSmoothCount(20, 22, DeadZone, StepUp, StepDown), 20);
	EXPECT_EQ(ExNameplateEffectLodSmoothCount(20, 18, DeadZone, StepUp, StepDown), 20);
	// 上升按步长快速跟随。
	EXPECT_EQ(ExNameplateEffectLodSmoothCount(10, 40, DeadZone, StepUp, StepDown), 10 + StepUp);
	// 下降按步长缓慢跟随，避免特效闪烁。
	EXPECT_EQ(ExNameplateEffectLodSmoothCount(40, 10, DeadZone, StepUp, StepDown), 40 - StepDown);
	// 目标值在步长范围内时直接到达。
	EXPECT_EQ(ExNameplateEffectLodSmoothCount(10, 13, DeadZone, StepUp, StepDown), 13);
}

TEST(ExNameplateEffectLod, IdealDrawsKeepsFullQualityUntilThreshold)
{
	constexpr int FullDraws = 48;
	constexpr int Threshold = 20;

	// 未超过阈值：一个绘制都不少。
	EXPECT_EQ(ExNameplateEffectLodIdealDraws(Threshold, FullDraws, Threshold), FullDraws);
	EXPECT_EQ(ExNameplateEffectLodIdealDraws(1, FullDraws, Threshold), FullDraws);
	// 超过阈值：按人数比例均摊。
	EXPECT_EQ(ExNameplateEffectLodIdealDraws(2 * Threshold, FullDraws, Threshold), FullDraws / 2);
	EXPECT_EQ(ExNameplateEffectLodIdealDraws(3 * Threshold, FullDraws, Threshold), FullDraws / 3);
	// 均摊预算不足一次绘制时返回零。
	EXPECT_EQ(ExNameplateEffectLodIdealDraws(21, 4, 4), 0);
	// 无效输入退回满档，不做除零或负预算。
	EXPECT_EQ(ExNameplateEffectLodIdealDraws(100, 0, Threshold), 0);
	EXPECT_EQ(ExNameplateEffectLodIdealDraws(100, FullDraws, 0), FullDraws);
}

TEST(ExNameplateEffectLod, IdealDrawsDoesNotRoundUpToAnExtraGlowPass)
{
	constexpr int GlowRange = 4;
	const int FullDraws = ExNameplateEffectFullDraws(EX_TEXT_EFFECT_GLOW, 1, GlowRange);
	const int DrawBudget = ExNameplateEffectLodIdealDraws(21, FullDraws, 20);
	const SExNameplateEffectPasses Passes = ExNameplateEffectResolvePasses(DrawBudget, 0, GlowRange);
	EXPECT_EQ(Passes.m_GlowPasses, 3);
}

TEST(ExNameplateEffectLod, ResolvePassesTrimsOuterLayersAndKeepsBody)
{
	// 负预算表示满档，所有圈数保留。
	const SExNameplateEffectPasses Full = ExNameplateEffectResolvePasses(EX_TEXT_EFFECT_DRAWS_UNLIMITED, 4, 6);
	EXPECT_EQ(Full.m_BorderPasses, 4);
	EXPECT_EQ(Full.m_GlowPasses, 6);

	// 预算只够描边：辉光被全部砍掉。
	const SExNameplateEffectPasses BorderOnly = ExNameplateEffectResolvePasses(16, 4, 6);
	EXPECT_EQ(BorderOnly.m_BorderPasses, 2);
	EXPECT_EQ(BorderOnly.m_GlowPasses, 0);

	// 预算连一圈描边都不够：先削外层辉光，再从描边余量里取辉光。
	const SExNameplateEffectPasses GlowFirst = ExNameplateEffectResolvePasses(8, 4, 6);
	EXPECT_EQ(GlowFirst.m_BorderPasses, 1);
	EXPECT_EQ(GlowFirst.m_GlowPasses, 0);

	// 零预算时只剩本体，不产生额外绘制。
	const SExNameplateEffectPasses BodyOnly = ExNameplateEffectResolvePasses(0, 4, 6);
	EXPECT_EQ(BodyOnly.m_BorderPasses, 0);
	EXPECT_EQ(BodyOnly.m_GlowPasses, 0);
}
