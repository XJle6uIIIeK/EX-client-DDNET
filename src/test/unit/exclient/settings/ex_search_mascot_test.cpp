#include <game/client/ExUi/ExSearchMascot.h>

#include <gtest/gtest.h>

#include <cmath>

TEST(ExSearchMascot, LayoutAnchorsToBottomRight)
{
	const CUIRect Viewport{0.0f, 0.0f, 1000.0f, 700.0f};
	const CUIRect Rect = ex_search_mascot::ResolveLayout(Viewport, nullptr, 1.0f);
	const float Size = ex_search_mascot::MascotSize(Viewport, 1.0f);
	EXPECT_FLOAT_EQ(Rect.w, Size);
	EXPECT_FLOAT_EQ(Rect.h, Size);
	EXPECT_FLOAT_EQ(Rect.x + Rect.w, Viewport.w - ui_token::global_search::MASCOT_MARGIN);
	EXPECT_FLOAT_EQ(Rect.y + Rect.h, Viewport.h - ui_token::global_search::MASCOT_MARGIN);
}

TEST(ExSearchMascot, LayoutStaysInsideTinyViewport)
{
	const CUIRect Viewport{12.0f, 30.0f, 96.0f, 64.0f};
	const CUIRect Rect = ex_search_mascot::ResolveLayout(Viewport, nullptr, 1.0f);
	EXPECT_GE(Rect.w, 0.0f);
	EXPECT_GE(Rect.h, 0.0f);
	EXPECT_LE(Rect.w, Viewport.w);
	EXPECT_LE(Rect.h, Viewport.h);
	EXPECT_GE(Rect.x, Viewport.x);
	EXPECT_GE(Rect.y, Viewport.y);
	EXPECT_LE(Rect.x + Rect.w, Viewport.x + Viewport.w + 0.001f);
	EXPECT_LE(Rect.y + Rect.h, Viewport.y + Viewport.h + 0.001f);
}

TEST(ExSearchMascot, LayoutAvoidsHeroSearchField)
{
	const CUIRect Viewport{0.0f, 0.0f, 1000.0f, 700.0f};
	const CUIRect Field{100.0f, 560.0f, 800.0f, 60.0f};
	const CUIRect Rect = ex_search_mascot::ResolveLayout(Viewport, &Field, 1.0f);
	EXPECT_LE(Rect.y + Rect.h, Field.y - ui_token::global_search::MASCOT_FIELD_GAP + 0.001f);
}

TEST(ExSearchMascot, DockedLayoutSitsBesideField)
{
	const CUIRect Viewport{0.0f, 0.0f, 1000.0f, 700.0f};
	const CUIRect Hero = ex_search_mascot::ResolveLayout(Viewport, nullptr, 1.0f);
	const CUIRect Field{100.0f, 660.0f, 800.0f, 32.0f};
	const CUIRect Docked = ex_search_mascot::ResolveDockedLayout(Viewport, Field, 1.0f);
	EXPECT_LT(Docked.w, Hero.w);
	EXPECT_FLOAT_EQ(Docked.w, Docked.h);
	EXPECT_FLOAT_EQ(Docked.x, Field.x + Field.w + ui_token::global_search::MASCOT_FIELD_GAP_X);
	EXPECT_FLOAT_EQ(Docked.y + Docked.h, Viewport.h - ui_token::global_search::MASCOT_DOCKED_MARGIN);
}

TEST(ExSearchMascot, DockedLayoutHidesWhenNoRoom)
{
	const CUIRect Viewport{0.0f, 0.0f, 600.0f, 400.0f};
	const CUIRect Field{100.0f, 360.0f, 470.0f, 32.0f};
	const CUIRect Docked = ex_search_mascot::ResolveDockedLayout(Viewport, Field, 1.0f);
	EXPECT_FLOAT_EQ(Docked.w, 0.0f);
	EXPECT_FLOAT_EQ(Docked.h, 0.0f);
}

TEST(ExSearchMascot, PokesRepeatEachStageBeforeAdvancing)
{
	ex_search_mascot::SState State;
	const unsigned Bits = 8u; // (8 >> 3) % 3 == 1 → 每段 2 次
	const int aExpected[] = {EMOTE_HAPPY, EMOTE_HAPPY, EMOTE_SURPRISE, EMOTE_SURPRISE, EMOTE_BLINK, EMOTE_BLINK};
	for(const int Emote : aExpected)
		EXPECT_EQ(ex_search_mascot::NextPokeEmote(State, Bits), Emote);
	EXPECT_EQ(State.m_EmoteStage, 3);
	EXPECT_EQ(ex_search_mascot::NextPokeEmote(State, Bits), EMOTE_PAIN); // (8 >> 1) % 5 == 4
}

TEST(ExSearchMascot, StageLengthsVaryWithRandomBits)
{
	ex_search_mascot::SState ShortStage;
	EXPECT_EQ(ex_search_mascot::NextPokeEmote(ShortStage, 0u), EMOTE_HAPPY); // 1 次
	EXPECT_EQ(ex_search_mascot::NextPokeEmote(ShortStage, 0u), EMOTE_SURPRISE);
	EXPECT_EQ(ex_search_mascot::NextPokeEmote(ShortStage, 0u), EMOTE_BLINK);

	ex_search_mascot::SState LongStage;
	EXPECT_EQ(ex_search_mascot::NextPokeEmote(LongStage, 16u), EMOTE_HAPPY); // (16 >> 3) % 3 == 2 → 3 次
	EXPECT_EQ(ex_search_mascot::NextPokeEmote(LongStage, 16u), EMOTE_HAPPY);
	EXPECT_EQ(ex_search_mascot::NextPokeEmote(LongStage, 16u), EMOTE_HAPPY);
	EXPECT_EQ(ex_search_mascot::NextPokeEmote(LongStage, 16u), EMOTE_SURPRISE);
}

TEST(ExSearchMascot, IdleResetsStageAfterTwoMinutes)
{
	ex_search_mascot::SState State;
	for(int Poke = 0; Poke < 3; ++Poke)
		ex_search_mascot::NextPokeEmote(State, 0u); // 每段 1 次，直接进入随机阶段
	EXPECT_EQ(State.m_EmoteStage, 3);

	const int FramesPerSecond = 20;
	for(int Frame = 0; Frame < 119 * FramesPerSecond; ++Frame)
		ex_search_mascot::Advance(State, 0.05f, 88.0f, 0.0f, true, false, true);
	EXPECT_EQ(State.m_EmoteStage, 3);

	for(int Frame = 0; Frame < 2 * FramesPerSecond; ++Frame)
		ex_search_mascot::Advance(State, 0.05f, 88.0f, 0.0f, true, false, true);
	EXPECT_EQ(State.m_EmoteStage, 0);
	EXPECT_FLOAT_EQ(State.m_IdleTime, ex_search_mascot::POKE_RESET_SECONDS);
	EXPECT_EQ(ex_search_mascot::NextPokeEmote(State, 0u), EMOTE_HAPPY);
}

TEST(ExSearchMascot, PokeRestartsIdleTimer)
{
	ex_search_mascot::SState State;
	ex_search_mascot::Advance(State, 0.05f, 88.0f, 0.0f, true, true, true, 0u);
	EXPECT_EQ(State.m_EmoteStage, 1);
	for(int Frame = 0; Frame < 60 * 20; ++Frame)
		ex_search_mascot::Advance(State, 0.05f, 88.0f, 0.0f, true, false, true);
	EXPECT_LT(State.m_IdleTime, ex_search_mascot::POKE_RESET_SECONDS);
	ex_search_mascot::Advance(State, 0.05f, 88.0f, 0.0f, true, true, true, 0u);
	EXPECT_EQ(State.m_EmoteStage, 2);
	EXPECT_FLOAT_EQ(State.m_IdleTime, 0.0f);
}

TEST(ExSearchMascot, BubbleAnchorStaysInsideViewport)
{
	const CUIRect Viewport{0.0f, 0.0f, 1000.0f, 700.0f};
	const CUIRect Mascot{896.0f, 596.0f, 88.0f, 88.0f};
	const vec2 BubbleSize(220.0f, 44.0f);
	const float TailHeight = 11.0f;
	const vec2 Anchor = ex_search_mascot::ResolveBubbleAnchor(Viewport, Mascot, BubbleSize, TailHeight, 1.0f);
	const float Margin = ui_token::global_search::MASCOT_MARGIN;
	EXPECT_GE(Anchor.x - BubbleSize.x * 0.5f, Margin - 0.001f);
	EXPECT_LE(Anchor.x + BubbleSize.x * 0.5f, Viewport.w - Margin + 0.001f);
	EXPECT_GE(Anchor.y - BubbleSize.y - TailHeight, Margin - 0.001f);
	EXPECT_LE(Anchor.y, Mascot.y);
}

TEST(ExSearchMascot, BubbleAnchorCentersWhenBubbleIsWiderThanViewport)
{
	const CUIRect Viewport{0.0f, 0.0f, 300.0f, 240.0f};
	const CUIRect Mascot{212.0f, 136.0f, 72.0f, 72.0f};
	const vec2 Anchor = ex_search_mascot::ResolveBubbleAnchor(Viewport, Mascot, vec2(400.0f, 44.0f), 11.0f, 1.0f);
	EXPECT_FLOAT_EQ(Anchor.x, Viewport.w * 0.5f);
	EXPECT_GE(Anchor.y, 44.0f + 11.0f);
}

TEST(ExSearchMascot, MotionDisabledKeepsStaticPose)
{
	ex_search_mascot::SState State;
	for(int Frame = 0; Frame < 120; ++Frame)
		ex_search_mascot::Advance(State, 1.0f / 60.0f, 88.0f, 1.0f, true, false, false);
	EXPECT_FLOAT_EQ(State.m_Visibility, 1.0f);
	EXPECT_FLOAT_EQ(State.m_Bob, 0.0f);
	EXPECT_FLOAT_EQ(State.m_Lean, 0.0f);
	const ex_search_mascot::SPose Pose = ex_search_mascot::ResolvePose(State, 88.0f, false, false);
	ASSERT_TRUE(Pose.m_Draw);
	EXPECT_FLOAT_EQ(Pose.m_OffsetY, 0.0f);
	EXPECT_FLOAT_EQ(Pose.m_BodyScaleX, 1.0f);
	EXPECT_FLOAT_EQ(Pose.m_BodyScaleY, 1.0f);
	EXPECT_EQ(Pose.m_Emote, EMOTE_NORMAL);
}

TEST(ExSearchMascot, PokeLiftsAndSettles)
{
	ex_search_mascot::SState State;
	for(int Frame = 0; Frame < 120; ++Frame)
		ex_search_mascot::Advance(State, 1.0f / 60.0f, 88.0f, 0.0f, true, false, true);
	ex_search_mascot::Advance(State, 1.0f / 60.0f, 88.0f, 0.0f, true, true, true, 0u);
	EXPECT_LT(State.m_Bob, 0.0f);
	EXPECT_EQ(State.m_EmoteOverride, EMOTE_HAPPY);
	EXPECT_GT(State.m_EmoteTimer, 0.0f);
	EXPECT_EQ(ex_search_mascot::ResolvePose(State, 88.0f, true, false).m_Emote, EMOTE_HAPPY);
	for(int Frame = 0; Frame < 120; ++Frame)
		ex_search_mascot::Advance(State, 1.0f / 60.0f, 88.0f, 0.0f, true, false, true);
	EXPECT_NEAR(State.m_Bob, 0.0f, 1.0f);
	EXPECT_FLOAT_EQ(State.m_EmoteTimer, 0.0f);
	EXPECT_EQ(ex_search_mascot::ResolvePose(State, 88.0f, true, false).m_Emote, EMOTE_NORMAL);
}

TEST(ExSearchMascot, EyesFollowTheCursorToEitherSide)
{
	const vec2 UpperLeft = ex_search_mascot::ResolveLookDirection(vec2(-30.0f, -40.0f));
	EXPECT_FLOAT_EQ(UpperLeft.x, -0.6f);
	EXPECT_FLOAT_EQ(UpperLeft.y, -0.8f);
	const vec2 LowerRight = ex_search_mascot::ResolveLookDirection(vec2(30.0f, 40.0f));
	EXPECT_FLOAT_EQ(LowerRight.x, 0.6f);
	EXPECT_FLOAT_EQ(LowerRight.y, 0.8f);
}

TEST(ExSearchMascot, EyesCenterWhenTheCursorIsAtTheMascot)
{
	const vec2 Look = ex_search_mascot::ResolveLookDirection(vec2(0.0f, 0.0f));
	EXPECT_EQ(Look, vec2(0.0f, 0.0f));
}

TEST(ExSearchMascot, LeanFollowsCursorAndStaysBounded)
{
	ex_search_mascot::SState State;
	for(int Frame = 0; Frame < 120; ++Frame)
		ex_search_mascot::Advance(State, 1.0f / 60.0f, 88.0f, 4.0f, true, false, true);
	EXPECT_GT(State.m_Lean, 0.9f);
	EXPECT_LE(State.m_Lean, 1.0f);
	const ex_search_mascot::SPose Pose = ex_search_mascot::ResolvePose(State, 88.0f, true, false);
	EXPECT_GT(Pose.m_BodyAngle, 0.0f);
	EXPECT_LT(Pose.m_FeetAngle, 0.0f);
}

TEST(ExSearchMascot, VisibilityFadesWhenSearching)
{
	ex_search_mascot::SState State;
	ex_search_mascot::Advance(State, 0.05f, 88.0f, 0.0f, true, false, true);
	EXPECT_NEAR(State.m_Visibility, 0.4f, 0.001f);
	for(int Frame = 0; Frame < 20; ++Frame)
		ex_search_mascot::Advance(State, 0.05f, 88.0f, 0.0f, true, false, true);
	EXPECT_FLOAT_EQ(State.m_Visibility, 1.0f);
	ex_search_mascot::Advance(State, 0.05f, 88.0f, 0.0f, false, false, true);
	EXPECT_NEAR(State.m_Visibility, 0.6f, 0.001f);
	for(int Frame = 0; Frame < 20; ++Frame)
		ex_search_mascot::Advance(State, 0.05f, 88.0f, 0.0f, false, false, true);
	EXPECT_FLOAT_EQ(State.m_Visibility, 0.0f);
	EXPECT_FALSE(ex_search_mascot::ResolvePose(State, 88.0f, true, false).m_Draw);
}

TEST(ExSearchMascot, IdlePoseStaysWithinBounds)
{
	ex_search_mascot::SState State;
	for(int Frame = 0; Frame < 600; ++Frame)
	{
		ex_search_mascot::Advance(State, 1.0f / 60.0f, 88.0f, std::sin(Frame * 0.05f), true, false, true);
		const ex_search_mascot::SPose Pose = ex_search_mascot::ResolvePose(State, 88.0f, true, false);
		ASSERT_LE(std::fabs(Pose.m_OffsetY), 88.0f * 0.6f);
		ASSERT_GT(Pose.m_BodyScaleX, 0.9f);
		ASSERT_LT(Pose.m_BodyScaleX, 1.1f);
		ASSERT_GT(Pose.m_BodyScaleY, 0.9f);
		ASSERT_LT(Pose.m_BodyScaleY, 1.1f);
	}
}
