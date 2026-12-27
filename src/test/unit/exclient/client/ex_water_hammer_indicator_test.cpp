#include <game/client/components/exclient/water_hammer_indicator_logic.h>

#include <gtest/gtest.h>

TEST(ExWaterHammerIndicator, OwnScopeShowsLocalTeesAndHidesTeammates)
{
	EXPECT_TRUE(ExWaterInputScopeAllows(EExWaterInputScope::OWN, true));
	EXPECT_FALSE(ExWaterInputScopeAllows(EExWaterInputScope::OWN, false));
}

TEST(ExWaterHammerIndicator, OthersScopeHidesLocalTees)
{
	EXPECT_FALSE(ExWaterInputScopeAllows(EExWaterInputScope::OTHERS, true));
	EXPECT_TRUE(ExWaterInputScopeAllows(EExWaterInputScope::OTHERS, false));
}

TEST(ExWaterHammerIndicator, AllScopeIncludesLocalAndRemoteTees)
{
	EXPECT_TRUE(ExWaterInputScopeAllows(EExWaterInputScope::ALL, true));
	EXPECT_TRUE(ExWaterInputScopeAllows(EExWaterInputScope::ALL, false));
}

TEST(ExWaterHammerIndicator, EachIconCanBeHiddenWithoutChangingHighlightColor)
{
	const SExWaterHeldState Held{true, true};
	const auto HammerOnly = Held.VisibleIcons(true, false);
	EXPECT_TRUE(HammerOnly.m_Hammer);
	EXPECT_FALSE(HammerOnly.m_Hook);
	const auto HookOnly = Held.VisibleIcons(false, true);
	EXPECT_FALSE(HookOnly.m_Hammer);
	EXPECT_TRUE(HookOnly.m_Hook);
	const auto Hidden = Held.VisibleIcons(false, false);
	EXPECT_FALSE(Hidden.m_Hammer);
	EXPECT_FALSE(Hidden.m_Hook);
	EXPECT_EQ(Held.HighlightColor(0x000000, 0x0000ff), ColorRGBA(0.0f, 0.0f, 0.0f));
}

TEST(ExWaterHammerIndicator, TimedFreezeAndHammerFireMarksPlayer)
{
	EXPECT_TRUE(ExShouldMarkWaterHammer(200, false, true, true));
}

TEST(ExWaterHammerIndicator, UnfrozenHammerFireDoesNotMarkPlayer)
{
	EXPECT_FALSE(ExShouldMarkWaterHammer(0, false, true, true));
}

TEST(ExWaterHammerIndicator, DeepFreezeAndHammerFireMarksPlayer)
{
	EXPECT_TRUE(ExShouldMarkWaterHammer(-1, false, true, true));
}

TEST(ExWaterHammerIndicator, LiveFreezeAndHammerFireMarksPlayer)
{
	EXPECT_TRUE(ExShouldMarkWaterHammer(0, true, true, true));
}

TEST(ExWaterHammerIndicator, NonHammerInputDoesNotMarkPlayer)
{
	EXPECT_FALSE(ExShouldMarkWaterHammer(200, false, false, true));
}

TEST(ExWaterHammerIndicator, ReleasedFireDoesNotMarkPlayer)
{
	EXPECT_FALSE(ExShouldMarkWaterHammer(200, false, true, false));
}

TEST(ExWaterHammerIndicator, RetainedLocalHammerFireMarksWithoutPreInput)
{
	CNetObj_PlayerInput LocalInput{};
	LocalInput.m_Fire = 1;

	EXPECT_TRUE(ExShouldMarkWaterHammer(200, false, WEAPON_HAMMER, SExWaterHammerInputState{}, &LocalInput));
}

TEST(ExWaterHammerIndicator, LocalHeldFireOverridesReleasedPreInput)
{
	const SExWaterHammerInputState PreInput{true, WEAPON_HAMMER + 1, 2};
	CNetObj_PlayerInput LocalInput{};
	LocalInput.m_Fire = 3;

	EXPECT_TRUE(ExShouldMarkWaterHammer(200, false, WEAPON_HAMMER, PreInput, &LocalInput));
}

TEST(ExWaterHammerIndicator, LocalFireReleaseClearsMarkDespiteHeldPreInput)
{
	const SExWaterHammerInputState PreInput{true, WEAPON_HAMMER + 1, 1};
	CNetObj_PlayerInput LocalInput{};
	LocalInput.m_Fire = 1;
	ASSERT_TRUE(ExShouldMarkWaterHammer(200, false, WEAPON_HAMMER, PreInput, &LocalInput));

	LocalInput.m_Fire = 2;
	EXPECT_FALSE(ExShouldMarkWaterHammer(200, false, WEAPON_HAMMER, PreInput, &LocalInput));
}

TEST(ExWaterHammerIndicator, ResettingLocalInputClearsRetainedHammerFire)
{
	CNetObj_PlayerInput LocalInput{};
	LocalInput.m_Fire = 1;
	ASSERT_TRUE(ExShouldMarkWaterHammer(200, false, WEAPON_HAMMER, SExWaterHammerInputState{}, &LocalInput));

	LocalInput = {};
	EXPECT_FALSE(ExShouldMarkWaterHammer(200, false, WEAPON_HAMMER, SExWaterHammerInputState{}, &LocalInput));
}

TEST(ExWaterHammerIndicator, LocalHeldHammerFireStillRequiresActualFreeze)
{
	CNetObj_PlayerInput LocalInput{};
	LocalInput.m_Fire = 1;

	EXPECT_FALSE(ExShouldMarkWaterHammer(0, false, WEAPON_HAMMER, SExWaterHammerInputState{}, &LocalInput));
}

TEST(ExWaterHammerIndicator, LocalNonHammerInputDoesNotUseStaleHammerRequest)
{
	const SExWaterHammerInputState PreInput{true, WEAPON_HAMMER + 1, 1};
	CNetObj_PlayerInput LocalInput{};
	LocalInput.m_WantedWeapon = WEAPON_GUN + 1;
	LocalInput.m_Fire = 1;

	EXPECT_FALSE(ExShouldMarkWaterHammer(200, false, WEAPON_GUN, PreInput, &LocalInput));
}

TEST(ExWaterHammerIndicator, LocalHammerRequestMarksBeforeRenderedWeaponChanges)
{
	CNetObj_PlayerInput LocalInput{};
	LocalInput.m_WantedWeapon = WEAPON_HAMMER + 1;
	LocalInput.m_Fire = 1;

	EXPECT_TRUE(ExShouldMarkWaterHammer(200, false, WEAPON_GUN, SExWaterHammerInputState{}, &LocalInput));
}

TEST(ExWaterHammerIndicator, RemoteHammerFireUsesReceivedPreInput)
{
	const SExWaterHammerInputState PreInput{true, 0, 1};

	EXPECT_TRUE(ExShouldMarkWaterHammer(200, false, WEAPON_HAMMER, PreInput, nullptr));
}

TEST(ExWaterHammerIndicator, RemoteHammerFireRequiresReceivedPreInput)
{
	const SExWaterHammerInputState PreInput{false, WEAPON_HAMMER + 1, 1};

	EXPECT_FALSE(ExShouldMarkWaterHammer(200, false, WEAPON_HAMMER, PreInput, nullptr));
}

TEST(ExWaterHammerIndicator, RemovingLocalInputReturnsToRemoteFireState)
{
	const SExWaterHammerInputState PreInput{true, WEAPON_HAMMER + 1, 2};
	CNetObj_PlayerInput LocalInput{};
	LocalInput.m_Fire = 1;
	ASSERT_TRUE(ExShouldMarkWaterHammer(200, false, WEAPON_HAMMER, PreInput, &LocalInput));

	EXPECT_FALSE(ExShouldMarkWaterHammer(200, false, WEAPON_HAMMER, PreInput, nullptr));
}

TEST(ExWaterHammerIndicator, AllDeathAndFreezeTilesArePenaltyTiles)
{
	EXPECT_TRUE(ExIsWaterHammerPenaltyTile(TILE_DEATH));
	EXPECT_TRUE(ExIsWaterHammerPenaltyTile(TILE_FREEZE));
	EXPECT_TRUE(ExIsWaterHammerPenaltyTile(TILE_DFREEZE));
	EXPECT_TRUE(ExIsWaterHammerPenaltyTile(TILE_LFREEZE));
	EXPECT_FALSE(ExIsWaterHammerPenaltyTile(TILE_AIR));
}

TEST(ExWaterHammerIndicator, RemoteHookRequiresActualFreeze)
{
	const SExWaterHammerInputState Input{true, 0, 0, 1};
	EXPECT_TRUE(ExShouldMarkWaterHook(200, false, Input, nullptr));
	EXPECT_TRUE(ExShouldMarkWaterHook(-1, false, Input, nullptr));
	EXPECT_TRUE(ExShouldMarkWaterHook(0, true, Input, nullptr));
	EXPECT_FALSE(ExShouldMarkWaterHook(0, false, Input, nullptr));
}

TEST(ExWaterHammerIndicator, RemoteHookReleaseClearsMark)
{
	SExWaterHammerInputState Input{true, 0, 0, 1};
	ASSERT_TRUE(ExShouldMarkWaterHook(200, false, Input, nullptr));
	Input.m_Hook = 0;
	EXPECT_FALSE(ExShouldMarkWaterHook(200, false, Input, nullptr));
}

TEST(ExWaterHammerIndicator, RemoteHookRequiresReceivedInput)
{
	const SExWaterHammerInputState Input{false, 0, 0, 1};
	EXPECT_FALSE(ExShouldMarkWaterHook(200, false, Input, nullptr));
}

TEST(ExWaterHammerIndicator, LocalHookWorksWithoutPreInputAndClearsOnRelease)
{
	CNetObj_PlayerInput Input{};
	Input.m_Hook = 1;
	ASSERT_TRUE(ExShouldMarkWaterHook(200, false, {}, &Input));
	Input.m_Hook = 0;
	EXPECT_FALSE(ExShouldMarkWaterHook(200, false, {}, &Input));
}

TEST(ExWaterHammerIndicator, LocalHookReleaseOverridesStalePreInput)
{
	const SExWaterHammerInputState PreInput{true, 0, 0, 1};
	CNetObj_PlayerInput Input{};
	EXPECT_FALSE(ExShouldMarkWaterHook(200, false, PreInput, &Input));
}

TEST(ExWaterHammerIndicator, LocalHeldHookOverridesReleasedPreInput)
{
	const SExWaterHammerInputState PreInput{true, 0, 0, 0};
	CNetObj_PlayerInput Input{};
	Input.m_Hook = 1;
	EXPECT_TRUE(ExShouldMarkWaterHook(200, false, PreInput, &Input));
	EXPECT_FALSE(ExShouldMarkWaterHook(200, false, PreInput, nullptr));
	EXPECT_FALSE(ExShouldMarkWaterHook(0, false, PreInput, &Input));
}

TEST(ExWaterHammerIndicator, HammerAndHookCanBeHeldIndependently)
{
	SExWaterHammerInputState Input{true, WEAPON_HAMMER + 1, 1, 1};
	EXPECT_TRUE(ExShouldMarkWaterHammer(200, false, WEAPON_HAMMER, Input, nullptr));
	EXPECT_TRUE(ExShouldMarkWaterHook(200, false, Input, nullptr));
	Input.m_Fire = 2;
	EXPECT_FALSE(ExShouldMarkWaterHammer(200, false, WEAPON_HAMMER, Input, nullptr));
	EXPECT_TRUE(ExShouldMarkWaterHook(200, false, Input, nullptr));
	Input.m_Fire = 3;
	Input.m_Hook = 0;
	EXPECT_TRUE(ExShouldMarkWaterHammer(200, false, WEAPON_HAMMER, Input, nullptr));
	EXPECT_FALSE(ExShouldMarkWaterHook(200, false, Input, nullptr));
}

TEST(ExWaterHeldColor, HammerUsesConfiguredPressedColor)
{
	const SExWaterHeldState Held{true, false};
	const auto Color = Held.HighlightColor(0x00ff55, 0x0000ff);

	ASSERT_TRUE(Color.has_value());
	EXPECT_NEAR(Color->r, 2.0f / 3.0f, 0.00001f);
	EXPECT_NEAR(Color->g, 0.0f, 0.00001f);
	EXPECT_NEAR(Color->b, 0.0f, 0.00001f);
	EXPECT_FLOAT_EQ(Color->a, 1.0f);
}

TEST(ExWaterHeldColor, HookUsesItsOwnConfiguredPressedColor)
{
	const SExWaterHeldState Held{false, true};
	const auto Color = Held.HighlightColor(0x0000ff, 0x55ff55);

	ASSERT_TRUE(Color.has_value());
	EXPECT_NEAR(Color->r, 0.0f, 0.00001f);
	EXPECT_NEAR(Color->g, 2.0f / 3.0f, 0.00001f);
	EXPECT_NEAR(Color->b, 0.0f, 0.00001f);
	EXPECT_FLOAT_EQ(Color->a, 1.0f);
}

TEST(ExWaterHeldColor, HoldingBothInputsPrioritizesHammerColor)
{
	const SExWaterHeldState Held{true, true};
	const auto Color = Held.HighlightColor(0x000000, 0x0000ff);

	ASSERT_TRUE(Color.has_value());
	EXPECT_EQ(*Color, ColorRGBA(0.0f, 0.0f, 0.0f));
}

TEST(ExWaterHeldColor, ReleasingHammerFallsBackToHookThenClearsHighlight)
{
	SExWaterHeldState Held{true, true};
	ASSERT_EQ(Held.HighlightColor(0x000000, 0x0000ff), ColorRGBA(0.0f, 0.0f, 0.0f));

	Held.m_Hammer = false;
	EXPECT_EQ(Held.HighlightColor(0x000000, 0x0000ff), ColorRGBA(1.0f, 1.0f, 1.0f));

	Held.m_Hook = false;
	EXPECT_FALSE(Held.HighlightColor(0x000000, 0x0000ff).has_value());
}

TEST(ExWaterHeldColor, NoHeldInputsLeaveAppearanceUnchanged)
{
	EXPECT_FALSE(SExWaterHeldState{}.HighlightColor(0x000000, 0x0000ff).has_value());
}

TEST(ExWaterHeldColor, ColorChangesApplyWhileInputRemainsHeld)
{
	const SExWaterHeldState Held{true, false};
	ASSERT_EQ(Held.HighlightColor(0x000000, 0x0000ff), ColorRGBA(0.0f, 0.0f, 0.0f));

	EXPECT_EQ(Held.HighlightColor(0x0000ff, 0x000000), ColorRGBA(1.0f, 1.0f, 1.0f));
}

TEST(ExWaterHammerIndicator, FrozenDirectionUsesReceivedLeftAndJumpInsteadOfClearedSnapshot)
{
	CNetMsg_Sv_PreInput Message{};
	Message.m_IntendedTick = 100;
	Message.m_Direction = -1;
	Message.m_Jump = 1;
	SExWaterHammerInputState Input;
	Input.Update(Message);

	const auto Direction = ExResolveWaterDirection(200, false, 0, 0, Input);
	EXPECT_TRUE(Direction.m_Left);
	EXPECT_TRUE(Direction.m_Jump);
	EXPECT_FALSE(Direction.m_Right);
}

TEST(ExWaterHammerIndicator, DeepAndLiveFreezeUseReceivedRightInput)
{
	CNetMsg_Sv_PreInput Message{};
	Message.m_Direction = 1;
	SExWaterHammerInputState Input;
	Input.Update(Message);

	const auto DeepFrozen = ExResolveWaterDirection(-1, false, 0, 0, Input);
	EXPECT_FALSE(DeepFrozen.m_Left);
	EXPECT_FALSE(DeepFrozen.m_Jump);
	EXPECT_TRUE(DeepFrozen.m_Right);

	const auto LiveFrozen = ExResolveWaterDirection(0, true, 0, 0, Input);
	EXPECT_FALSE(LiveFrozen.m_Left);
	EXPECT_FALSE(LiveFrozen.m_Jump);
	EXPECT_TRUE(LiveFrozen.m_Right);
}

TEST(ExWaterHammerIndicator, FrozenDirectionChangeReplacesPreviousArrow)
{
	CNetMsg_Sv_PreInput Message{};
	Message.m_IntendedTick = 100;
	Message.m_Direction = -1;
	Message.m_Jump = 1;
	SExWaterHammerInputState Input;
	Input.Update(Message);
	ASSERT_TRUE(ExResolveWaterDirection(200, false, 0, 0, Input).m_Left);

	Message.m_IntendedTick = 101;
	Message.m_Direction = 1;
	Input.Update(Message);
	const auto Direction = ExResolveWaterDirection(200, false, 0, 0, Input);
	EXPECT_FALSE(Direction.m_Left);
	EXPECT_TRUE(Direction.m_Jump);
	EXPECT_TRUE(Direction.m_Right);
}

TEST(ExWaterHammerIndicator, FrozenReleaseClearsArrowsDespiteHeldSnapshot)
{
	CNetMsg_Sv_PreInput Message{};
	Message.m_IntendedTick = 100;
	Message.m_Direction = -1;
	Message.m_Jump = 1;
	SExWaterHammerInputState Input;
	Input.Update(Message);
	ASSERT_TRUE(ExResolveWaterDirection(200, false, 0, 0, Input).m_Jump);

	Message.m_IntendedTick = 101;
	Message.m_Direction = 0;
	Message.m_Jump = 0;
	Input.Update(Message);
	const auto Direction = ExResolveWaterDirection(200, false, -1, 1, Input);
	EXPECT_FALSE(Direction.m_Left);
	EXPECT_FALSE(Direction.m_Jump);
	EXPECT_FALSE(Direction.m_Right);
}

TEST(ExWaterHammerIndicator, MissingPreInputFallsBackToSnapshot)
{
	const auto Direction = ExResolveWaterDirection(200, false, 1, 1, {});
	EXPECT_FALSE(Direction.m_Left);
	EXPECT_TRUE(Direction.m_Jump);
	EXPECT_TRUE(Direction.m_Right);
}

TEST(ExWaterHammerIndicator, ThawReturnsToSnapshotDirectionAndJumpBits)
{
	CNetMsg_Sv_PreInput Message{};
	Message.m_Direction = -1;
	Message.m_Jump = 1;
	SExWaterHammerInputState Input;
	Input.Update(Message);
	ASSERT_TRUE(ExResolveWaterDirection(200, false, 0, 0, Input).m_Left);

	const auto Direction = ExResolveWaterDirection(0, false, 1, 2, Input);
	EXPECT_FALSE(Direction.m_Left);
	EXPECT_FALSE(Direction.m_Jump);
	EXPECT_TRUE(Direction.m_Right);
	EXPECT_TRUE(ExResolveWaterDirection(0, false, 1, 3, Input).m_Jump);
}

TEST(ExWaterHammerIndicator, DelayedPreInputCannotRestoreReleasedKeys)
{
	CNetMsg_Sv_PreInput Message{};
	Message.m_IntendedTick = 101;
	SExWaterHammerInputState Input;
	Input.Update(Message);

	Message.m_IntendedTick = 100;
	Message.m_Direction = -1;
	Message.m_Jump = 1;
	Input.Update(Message);
	const auto Direction = ExResolveWaterDirection(200, false, 0, 0, Input);
	EXPECT_FALSE(Direction.m_Left);
	EXPECT_FALSE(Direction.m_Jump);
	EXPECT_FALSE(Direction.m_Right);
}

TEST(ExWaterHammerIndicator, SameTickReleaseUpdatesHeldKeys)
{
	CNetMsg_Sv_PreInput Message{};
	Message.m_IntendedTick = 100;
	Message.m_Direction = -1;
	Message.m_Jump = 1;
	SExWaterHammerInputState Input;
	Input.Update(Message);

	Message.m_Direction = 0;
	Message.m_Jump = 0;
	Input.Update(Message);
	const auto Direction = ExResolveWaterDirection(200, false, -1, 1, Input);
	EXPECT_FALSE(Direction.m_Left);
	EXPECT_FALSE(Direction.m_Jump);
	EXPECT_FALSE(Direction.m_Right);
}

TEST(ExWaterHammerIndicator, ResetDiscardsHeldKeysAndAcceptsNewSessionTick)
{
	CNetMsg_Sv_PreInput Message{};
	Message.m_IntendedTick = 100;
	Message.m_Direction = -1;
	Message.m_Jump = 1;
	SExWaterHammerInputState Input;
	Input.Update(Message);

	Input = {};
	const auto ResetDirection = ExResolveWaterDirection(200, false, 0, 0, Input);
	EXPECT_FALSE(ResetDirection.m_Left);
	EXPECT_FALSE(ResetDirection.m_Jump);
	EXPECT_FALSE(ResetDirection.m_Right);

	Message.m_IntendedTick = 1;
	Message.m_Direction = 1;
	Message.m_Jump = 0;
	Input.Update(Message);
	EXPECT_TRUE(ExResolveWaterDirection(200, false, 0, 0, Input).m_Right);
}

TEST(ExWaterHammerIndicator, PreInputUpdateRetainsHammerAndHookState)
{
	CNetMsg_Sv_PreInput Message{};
	Message.m_WantedWeapon = WEAPON_HAMMER + 1;
	Message.m_Fire = 1;
	Message.m_Hook = 1;
	SExWaterHammerInputState Input;
	Input.Update(Message);
	EXPECT_TRUE(ExShouldMarkWaterHammer(200, false, WEAPON_GUN, Input, nullptr));
	EXPECT_TRUE(ExShouldMarkWaterHook(200, false, Input, nullptr));

	Message.m_Fire = 2;
	Message.m_Hook = 0;
	Input.Update(Message);
	EXPECT_FALSE(ExShouldMarkWaterHammer(200, false, WEAPON_GUN, Input, nullptr));
	EXPECT_FALSE(ExShouldMarkWaterHook(200, false, Input, nullptr));
}

TEST(ExWaterHammerIndicator, InvalidPreInputTickDoesNotReplaceSnapshotFallback)
{
	CNetMsg_Sv_PreInput Message{};
	Message.m_IntendedTick = -1;
	Message.m_Direction = -1;
	Message.m_Jump = 1;
	SExWaterHammerInputState Input;
	Input.Update(Message);
	const auto Direction = ExResolveWaterDirection(200, false, 1, 0, Input);
	EXPECT_FALSE(Direction.m_Left);
	EXPECT_FALSE(Direction.m_Jump);
	EXPECT_TRUE(Direction.m_Right);
}
