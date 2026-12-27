#include <game/client/components/nameplate_text_effects.h>

#include <gtest/gtest.h>

TEST(ExNameplateTextEffects, DisabledEffectsReserveNoPadding)
{
	EXPECT_FLOAT_EQ(ExNameplateTextEffectPadding(0, 4, 12), 0.0f);
}

TEST(ExNameplateTextEffects, BorderPaddingUsesItsClampedRenderedExtent)
{
	EXPECT_FLOAT_EQ(ExNameplateTextEffectPadding(EX_TEXT_EFFECT_BORDER, 0, 12), 1.0f);
	EXPECT_FLOAT_EQ(ExNameplateTextEffectPadding(EX_TEXT_EFFECT_BORDER, 1, 12), 1.0f);
	EXPECT_FLOAT_EQ(ExNameplateTextEffectPadding(EX_TEXT_EFFECT_BORDER, 8, 12), 4.0f);
}

TEST(ExNameplateTextEffects, GlowPaddingUsesItsClampedRenderedExtent)
{
	EXPECT_FLOAT_EQ(ExNameplateTextEffectPadding(EX_TEXT_EFFECT_GLOW, 4, 0), 1.0f);
	EXPECT_FLOAT_EQ(ExNameplateTextEffectPadding(EX_TEXT_EFFECT_GLOW, 4, 7), 7.0f);
	EXPECT_FLOAT_EQ(ExNameplateTextEffectPadding(EX_TEXT_EFFECT_GLOW, 4, 20), 12.0f);
}

TEST(ExNameplateTextEffects, CombinedEffectsReserveTheLargerExtent)
{
	EXPECT_FLOAT_EQ(ExNameplateTextEffectPadding(EX_TEXT_EFFECT_BORDER | EX_TEXT_EFFECT_GLOW, 3, 7), 7.0f);
	EXPECT_FLOAT_EQ(ExNameplateTextEffectPadding(EX_TEXT_EFFECT_BORDER | EX_TEXT_EFFECT_GLOW, 4, 2), 4.0f);
}
