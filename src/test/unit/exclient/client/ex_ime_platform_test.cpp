// 请抬头享受阳光｜日子很好 我很我---------致咩子
#include <engine/shared/ex_ime_policy.h>

#include <game/client/ex_ime_manager.h>

#include <gtest/gtest.h>
#include <test/support/ex_ui_test_input.h>

#include <string>
#include <vector>

TEST(ExImeFocus, ClosedOwnersRejectStaleActiveInputs)
{
	for(const auto Priority : {EInputPriority::NONE, EInputPriority::UI, EInputPriority::CHAT, EInputPriority::CONSOLE})
		EXPECT_FALSE(ExImeHasLiveInputOwner(Priority, false, false, false, false, false));
	EXPECT_FALSE(ExImeHasLiveInputOwner(EInputPriority::CHAT, true, false, true, false, false));
	EXPECT_FALSE(ExImeHasLiveInputOwner(EInputPriority::CONSOLE, true, true, false, false, false));
}

TEST(ExImeFocus, OpenTextOwnersKeepTheirOwnPriority)
{
	EXPECT_TRUE(ExImeHasLiveInputOwner(EInputPriority::UI, true, false, false, false, false));
	EXPECT_TRUE(ExImeHasLiveInputOwner(EInputPriority::UI, false, false, false, true, false));
	EXPECT_TRUE(ExImeHasLiveInputOwner(EInputPriority::CHAT, false, true, false, false, false));
	EXPECT_TRUE(ExImeHasLiveInputOwner(EInputPriority::CONSOLE, false, false, true, false, false));
}

TEST(ExImeFocus, ChatPopupInputExpiresWithChatOwner)
{
	EXPECT_TRUE(ExImeHasLiveInputOwner(EInputPriority::UI, false, true, false, false, true));
	EXPECT_FALSE(ExImeHasLiveInputOwner(EInputPriority::UI, false, true, false, false, false));
	EXPECT_FALSE(ExImeHasLiveInputOwner(EInputPriority::UI, false, false, false, false, true));
}

TEST(ExImeTextInputSession, FocusStartsOnceAndStopsOnRelease)
{
	CExImeTextInputSession Session;
	ex_ui_test::CTestInput Input;
	int Field = 0;
	using EAction = CExImeTextInputSession::EAction;
	EXPECT_EQ(Session.UpdateFocus(Input, nullptr), EAction::NONE);
	EXPECT_EQ(Session.UpdateFocus(Input, &Field), EAction::START);
	EXPECT_EQ(Session.UpdateFocus(Input, &Field), EAction::NONE);
	EXPECT_EQ(Session.UpdateFocus(Input, nullptr), EAction::STOP);
	EXPECT_EQ(Session.UpdateFocus(Input, nullptr), EAction::NONE);
	EXPECT_EQ(Input.m_TextInputStarts, 1);
	EXPECT_EQ(Input.m_TextInputStops, 1);
}

TEST(ExImeTextInputSession, SwitchingFieldsRestartsAndClearsPreviousComposition)
{
	CExImeTextInputSession Session;
	ex_ui_test::CTestInput Input;
	int First = 0, Second = 0;
	using EAction = CExImeTextInputSession::EAction;
	ASSERT_EQ(Session.UpdateFocus(Input, &First), EAction::START);
	Input.m_Composing = true;
	Input.m_CandidateCount = 3;
	EXPECT_EQ(Session.UpdateFocus(Input, &Second), EAction::RESTART);
	EXPECT_FALSE(Input.HasComposition());
	EXPECT_EQ(Input.m_TextInputStops, 1);
	EXPECT_EQ(Input.m_TextInputStarts, 2);
	EXPECT_EQ(Session.UpdateFocus(Input, &Second), EAction::NONE);
	EXPECT_EQ(Input.m_TextInputStarts, 2);
}

TEST(ExImeTextInputSession, ReopeningSameFieldStartsANewSession)
{
	CExImeTextInputSession Session;
	ex_ui_test::CTestInput Input;
	int Field = 0;
	using EAction = CExImeTextInputSession::EAction;
	ASSERT_EQ(Session.UpdateFocus(Input, &Field), EAction::START);
	ASSERT_EQ(Session.UpdateFocus(Input, nullptr), EAction::STOP);
	EXPECT_EQ(Session.UpdateFocus(Input, &Field), EAction::START);
	EXPECT_EQ(Input.m_TextInputStarts, 2);
	EXPECT_EQ(Input.m_TextInputStops, 1);
}

TEST(ExImeTextInputSession, EditorOwnsInputUntilClientReturns)
{
	CExImeTextInputSession Session;
	ex_ui_test::CTestInput Input;
	int Field = 0;
	using EAction = CExImeTextInputSession::EAction;
	EXPECT_EQ(Session.UpdateFocus(Input, &Field), EAction::START);
	EXPECT_TRUE(Session.SetClientOwnership(false));
	EXPECT_FALSE(Session.ClientOwnsInput());
	EXPECT_EQ(Session.UpdateFocus(Input, &Field), EAction::NONE);
	EXPECT_EQ(Session.UpdateFocus(Input, nullptr), EAction::NONE);
	EXPECT_EQ(Input.m_TextInputStarts, 1);
	EXPECT_EQ(Input.m_TextInputStops, 0);

	EXPECT_TRUE(Session.SetClientOwnership(true));
	EXPECT_EQ(Session.UpdateFocus(Input, nullptr), EAction::NONE);
	EXPECT_EQ(Session.UpdateFocus(Input, &Field), EAction::START);
}

TEST(ExImeTextInputSession, RepeatedOwnershipDoesNotRestartComposition)
{
	CExImeTextInputSession Session;
	ex_ui_test::CTestInput Input;
	int Field = 0;
	using EAction = CExImeTextInputSession::EAction;
	EXPECT_EQ(Session.UpdateFocus(Input, &Field), EAction::START);
	EXPECT_FALSE(Session.SetClientOwnership(true));
	EXPECT_EQ(Session.UpdateFocus(Input, &Field), EAction::NONE);
	Session.ResetFocus();
	EXPECT_EQ(Session.UpdateFocus(Input, &Field), EAction::START);
	EXPECT_TRUE(Session.SetClientOwnership(false));
	Session.ResetFocus();
	EXPECT_FALSE(Session.SetClientOwnership(false));
	EXPECT_EQ(Session.UpdateFocus(Input, &Field), EAction::NONE);
}

TEST(ExImePlatform, SystemCandidateUiPolicyMatchesPlatform)
{
#if defined(CONF_FAMILY_WINDOWS)
	EXPECT_FALSE(ExImeShouldUseSystemCandidateUi());
	EXPECT_TRUE(ExImeShouldRenderCustomCandidateUi());
#else
	EXPECT_TRUE(ExImeShouldUseSystemCandidateUi());
	EXPECT_FALSE(ExImeShouldRenderCustomCandidateUi());
#endif
}

TEST(ExImePlatform, NativeUiOverrideDisablesBothCustomCandidateStyles)
{
	EXPECT_TRUE(ExImeShouldUseSystemCandidateUi(true));
	EXPECT_FALSE(ExImeShouldRenderCustomCandidateUi(true));
	for(const int NewIme : {0, 1})
	{
		SCOPED_TRACE(NewIme);
		EXPECT_EQ(ExImeComputeCandidateRenderAction(ExImeShouldRenderCustomCandidateUi(true), NewIme), EExImeCandidateRenderAction::VALIDATE_ONLY);
	}
}

TEST(ExImePlatform, CandidateRenderActionKeepsLifecycleValidationOnAllPlatforms)
{
	EXPECT_EQ(ExImeComputeCandidateRenderAction(false, 0), EExImeCandidateRenderAction::VALIDATE_ONLY);
	EXPECT_EQ(ExImeComputeCandidateRenderAction(false, 1), EExImeCandidateRenderAction::VALIDATE_ONLY);
	EXPECT_EQ(ExImeComputeCandidateRenderAction(true, 0), EExImeCandidateRenderAction::LEGACY);
	EXPECT_EQ(ExImeComputeCandidateRenderAction(true, 1), EExImeCandidateRenderAction::POPUP);
}

TEST(ExImePlatform, CandidateListNotifyFlagsSelectChangedList)
{
	EXPECT_TRUE(ExImeNotifyFlagsIncludeCandidateList(0, 0));
	EXPECT_FALSE(ExImeNotifyFlagsIncludeCandidateList(0, 1));
	EXPECT_TRUE(ExImeNotifyFlagsIncludeCandidateList(1u << 2, 2));
	EXPECT_FALSE(ExImeNotifyFlagsIncludeCandidateList(1u << 2, 0));
	EXPECT_TRUE(ExImeNotifyFlagsIncludeCandidateList((1u << 1) | (1u << 3), 3));
	EXPECT_FALSE(ExImeNotifyFlagsIncludeCandidateList(1u << 3, 32));
}

TEST(ExImePlatform, CandidatePageSizeFallsBackToCount)
{
	EXPECT_EQ(ExImeCandidatePageSizeOrCount(0, 9), 9u);
	EXPECT_EQ(ExImeCandidatePageSizeOrCount(5, 9), 5u);
}

TEST(ExImePlatform, CandidateOffsetCapacityClampsMalformedCount)
{
	EXPECT_EQ(ExImeCandidateOffsetCapacity(20, 12), 2u);
	EXPECT_EQ(ExImeCandidateOffsetCapacity(11, 12), 0u);
}

TEST(ExImePlatform, BoundedUtf16LengthRejectsMalformedCandidateRanges)
{
	const unsigned char aBuffer[] = {
		0x41,
		0x00,
		0x42,
		0x00,
		0x00,
		0x00,
		0x43,
		0x00,
	};

	ASSERT_TRUE(ExImeBoundedUtf16Length(aBuffer, sizeof(aBuffer), 0).has_value());
	EXPECT_EQ(*ExImeBoundedUtf16Length(aBuffer, sizeof(aBuffer), 0), 2u);
	EXPECT_FALSE(ExImeBoundedUtf16Length(aBuffer, sizeof(aBuffer), 1).has_value());
	EXPECT_FALSE(ExImeBoundedUtf16Length(aBuffer, sizeof(aBuffer), 6).has_value());
	EXPECT_FALSE(ExImeBoundedUtf16Length(aBuffer, sizeof(aBuffer), sizeof(aBuffer)).has_value());
	EXPECT_FALSE(ExImeBoundedUtf16Length(nullptr, sizeof(aBuffer), 0).has_value());
}

TEST(ExImePlatform, EmptyTextEditingKeepsCandidatesForSogouPageBoundary)
{
	EXPECT_FALSE(ExImeEmptyTextEditingShouldClearCandidates());
}

TEST(ExImePlatform, PopupVisibilityDrivenByCandidateCount)
{
	EXPECT_FALSE(ExImePopupShouldBeVisible(0));
	EXPECT_TRUE(ExImePopupShouldBeVisible(1));
	EXPECT_TRUE(ExImePopupShouldBeVisible(5));
}

TEST(ExImePlatform, CandidateOnlyCompositionRetainsKeyboardUntilCandidatesClose)
{
	CExImeCandidateState State;
	const char *apCandidates[] = {"1 候选"};
	State.UpdateFromSdl(apCandidates, 1, 0, true);
	EXPECT_TRUE(ExImeCompositionIsActive(false, static_cast<int>(State.Candidates().m_vCandidates.size())));
	State.Clear();
	EXPECT_FALSE(ExImeCompositionIsActive(false, static_cast<int>(State.Candidates().m_vCandidates.size())));
	EXPECT_TRUE(ExImeCompositionIsActive(true, 0));
}

TEST(ExImePlatform, CompositionAllowsPointerFocusChangesButSuppressesKeyboardPresses)
{
	for(const int Key : {KEY_MOUSE_1, KEY_MOUSE_2, KEY_MOUSE_9, KEY_MOUSE_WHEEL_UP, KEY_MOUSE_WHEEL_RIGHT})
	{
		SCOPED_TRACE(Key);
		EXPECT_FALSE(ExImeShouldSuppressPress(Key, true));
	}
	for(const int Key : {KEY_RETURN, KEY_KP_ENTER, KEY_BACKSPACE, KEY_ESCAPE, KEY_A})
	{
		SCOPED_TRACE(Key);
		EXPECT_TRUE(ExImeShouldSuppressPress(Key, true));
		EXPECT_FALSE(ExImeShouldSuppressPress(Key, false));
	}
}

TEST(ExImePlatform, FailedCandidateReloadKeepsPreviousOnChangeNotify)
{
	EXPECT_EQ(ExImeResolveCandidateReloadAction(true, false), EExImeCandidateReloadAction::REPLACE);
	EXPECT_EQ(ExImeResolveCandidateReloadAction(true, true), EExImeCandidateReloadAction::REPLACE);
	EXPECT_EQ(ExImeResolveCandidateReloadAction(false, true), EExImeCandidateReloadAction::CLEAR);
	EXPECT_EQ(ExImeResolveCandidateReloadAction(false, false), EExImeCandidateReloadAction::KEEP_PREVIOUS);
}

TEST(ExImePlatform, StaleCandidateReloadAfterCommitIsSuppressed)
{
	EXPECT_EQ(ExImeResolveCandidateReloadAction(true, false, true), EExImeCandidateReloadAction::KEEP_PREVIOUS);
	EXPECT_EQ(ExImeResolveCandidateReloadAction(true, true, true), EExImeCandidateReloadAction::REPLACE);
	EXPECT_FALSE(ExImeShouldSuppressStaleCandidateReload(true, true));
	EXPECT_TRUE(ExImeShouldSuppressStaleCandidateReload(true, false));
	EXPECT_FALSE(ExImeShouldSuppressStaleCandidateReload(false, false));
}

TEST(ExImePlatform, KeyConsumedByCompositionProtectsExistingContent)
{
	EXPECT_TRUE(ExImeKeyConsumedByComposition(KEY_BACKSPACE));
	EXPECT_TRUE(ExImeKeyConsumedByComposition(KEY_DELETE));
	EXPECT_TRUE(ExImeKeyConsumedByComposition(KEY_LEFT));
	EXPECT_TRUE(ExImeKeyConsumedByComposition(KEY_RIGHT));
	EXPECT_TRUE(ExImeKeyConsumedByComposition(KEY_HOME));
	EXPECT_TRUE(ExImeKeyConsumedByComposition(KEY_END));
	EXPECT_TRUE(ExImeKeyConsumedByComposition(KEY_RETURN));
	EXPECT_TRUE(ExImeKeyConsumedByComposition(KEY_KP_ENTER));

	EXPECT_FALSE(ExImeKeyConsumedByComposition(KEY_SPACE));
	EXPECT_FALSE(ExImeKeyConsumedByComposition(KEY_TAB));
	EXPECT_FALSE(ExImeKeyConsumedByComposition(KEY_ESCAPE));
	EXPECT_FALSE(ExImeKeyConsumedByComposition(KEY_A));
}

TEST(ExImePlatform, EmptyTextEventDoesNotMutateBuffer)
{
	EXPECT_FALSE(ExImeTextEventShouldMutateBuffer(nullptr));
	EXPECT_FALSE(ExImeTextEventShouldMutateBuffer(""));
	EXPECT_TRUE(ExImeTextEventShouldMutateBuffer("a"));
	EXPECT_TRUE(ExImeTextEventShouldMutateBuffer("你"));
}

TEST(ExImeCandidateState, FirstSdlSnapshotDoesNotRequireNativeOpenNotify)
{
	CExImeCandidateState State;
	const char *apCandidates[] = {"1 的", "2 地"};

	ASSERT_TRUE(State.AcceptsSdlCandidates());
	State.UpdateFromSdl(apCandidates, 2, 0, true);

	const auto &Candidates = State.Candidates();
	EXPECT_EQ(Candidates.m_vCandidates, (std::vector<std::string>{"的", "地"}));
	EXPECT_EQ(Candidates.m_SelectedIndex, 0);
	EXPECT_EQ(Candidates.m_PageStart, 0);
	EXPECT_EQ(Candidates.m_PageSize, 2);
	EXPECT_EQ(Candidates.m_TotalCount, 2);
	EXPECT_TRUE(ExImePopupShouldBeVisible(Candidates.m_vCandidates.size()));
}

TEST(ExImeCandidateState, ReplacingSnapshotsCanReturnToSingleCandidate)
{
	CExImeCandidateState State;
	const char *apFirstCandidates[] = {"1 的"};
	const char *apLongerCandidates[] = {"1 大", "2 打", "3 答"};

	State.UpdateFromSdl(apFirstCandidates, 1, 0, true);
	ASSERT_EQ(State.Candidates().m_vCandidates, (std::vector<std::string>{"的"}));
	State.UpdateFromSdl(apLongerCandidates, 3, 1, true);
	ASSERT_EQ(State.Candidates().m_vCandidates, (std::vector<std::string>{"大", "打", "答"}));
	State.UpdateFromSdl(apFirstCandidates, 1, 0, true);

	EXPECT_EQ(State.Candidates().m_vCandidates, (std::vector<std::string>{"的"}));
	EXPECT_EQ(State.Candidates().m_SelectedIndex, 0);
	EXPECT_EQ(State.Candidates().m_PageSize, 1);
	EXPECT_EQ(State.Candidates().m_TotalCount, 1);
	EXPECT_TRUE(ExImePopupShouldBeVisible(State.Candidates().m_vCandidates.size()));
}

TEST(ExImeCandidateState, SdlRefreshPrefersNativePageAndMetadata)
{
	CExImeCandidateState State;
	const char *apSdlCandidates[] = {"1 旧词"};
	SExImeCandidateList NativeCandidates;
	NativeCandidates.m_vCandidates = {"第一页", "第二页"};
	NativeCandidates.m_SelectedIndex = 1;
	NativeCandidates.m_PageStart = 10;
	NativeCandidates.m_PageSize = 5;
	NativeCandidates.m_TotalCount = 23;

	State.UpdateFromSdl(apSdlCandidates, 1, 0, true, NativeCandidates);

	const auto &Candidates = State.Candidates();
	EXPECT_EQ(Candidates.m_vCandidates, NativeCandidates.m_vCandidates);
	EXPECT_EQ(Candidates.m_SelectedIndex, 1);
	EXPECT_EQ(Candidates.m_PageStart, 10);
	EXPECT_EQ(Candidates.m_PageSize, 5);
	EXPECT_EQ(Candidates.m_TotalCount, 23);
}

TEST(ExImeCandidateState, MissingNativePageFallsBackToSdlSnapshot)
{
	CExImeCandidateState State;
	SExImeCandidateList PreviousCandidates;
	PreviousCandidates.m_vCandidates = {"旧词"};
	PreviousCandidates.m_PageStart = 5;
	PreviousCandidates.m_PageSize = 5;
	PreviousCandidates.m_TotalCount = 12;
	State.UpdateFromNative(PreviousCandidates, true);
	const char *apSdlCandidates[] = {"1 新词", "2 输入"};

	State.UpdateFromSdl(apSdlCandidates, 2, 1, true, std::nullopt);

	const auto &Candidates = State.Candidates();
	EXPECT_EQ(Candidates.m_vCandidates, (std::vector<std::string>{"新词", "输入"}));
	EXPECT_EQ(Candidates.m_SelectedIndex, 1);
	EXPECT_EQ(Candidates.m_PageStart, 0);
	EXPECT_EQ(Candidates.m_PageSize, 2);
	EXPECT_EQ(Candidates.m_TotalCount, 2);
}

TEST(ExImeCandidateState, EmptyNativePageFallsBackToSdlSnapshot)
{
	CExImeCandidateState State;
	const char *apSdlCandidates[] = {"1 新词"};

	State.UpdateFromSdl(apSdlCandidates, 1, 0, true, SExImeCandidateList{});

	EXPECT_EQ(State.Candidates().m_vCandidates, (std::vector<std::string>{"新词"}));
	EXPECT_EQ(State.Candidates().m_SelectedIndex, 0);
}

TEST(ExImeCandidateState, WindowsSdlCandidatesRemoveSingleDigitSpacePrefix)
{
	CExImeCandidateState State;
	const char *apCandidates[] = {"1 中文", "9 候选", "0 末项"};

	State.UpdateFromSdl(apCandidates, 3, 2, true);

	EXPECT_EQ(State.Candidates().m_vCandidates, (std::vector<std::string>{"中文", "候选", "末项"}));
	EXPECT_EQ(State.Candidates().m_SelectedIndex, 2);
}

TEST(ExImeCandidateState, WindowsSdlCandidatesPreserveContentWithoutNumberPrefix)
{
	CExImeCandidateState State;
	const char *apCandidates[] = {"中文", "1. 中文", "10 中文", " 1 中文", "1\t中文", "１ 中文"};

	State.UpdateFromSdl(apCandidates, 6, 0, true);

	EXPECT_EQ(State.Candidates().m_vCandidates,
		(std::vector<std::string>{"中文", "1. 中文", "10 中文", " 1 中文", "1\t中文", "１ 中文"}));
}

TEST(ExImeCandidateState, NonWindowsSdlCandidatesPreserveNumberedContent)
{
	CExImeCandidateState State;
	const char *apCandidates[] = {"1 中文", "2 候选"};

	State.UpdateFromSdl(apCandidates, 2, 0, false);

	EXPECT_EQ(State.Candidates().m_vCandidates, (std::vector<std::string>{"1 中文", "2 候选"}));
}

TEST(ExImeCandidateState, InvalidSdlSelectionDoesNotSelectCandidate)
{
	CExImeCandidateState State;
	const char *apCandidates[] = {"1 中文", "2 候选"};
	for(int SelectedIndex : {-1, 2, 99})
	{
		SCOPED_TRACE(SelectedIndex);
		State.UpdateFromSdl(apCandidates, 2, SelectedIndex, true);
		EXPECT_EQ(State.Candidates().m_SelectedIndex, -1);
		EXPECT_EQ(State.Candidates().m_vCandidates.size(), 2u);
	}
}

TEST(ExImeCandidateState, EndingCompositionRejectsLateSdlAndNativeCandidates)
{
	CExImeCandidateState State;
	const char *apCandidates[] = {"1 旧词"};
	State.UpdateFromSdl(apCandidates, 1, 0, true);
	State.EndComposition();
	ASSERT_FALSE(State.AcceptsSdlCandidates());
	ASSERT_TRUE(State.Candidates().m_vCandidates.empty());
	SExImeCandidateList NativeCandidates;
	NativeCandidates.m_vCandidates = {"迟到候选"};

	State.UpdateFromSdl(apCandidates, 1, 0, true, NativeCandidates);
	EXPECT_TRUE(State.Candidates().m_vCandidates.empty());
	State.UpdateFromNative(NativeCandidates, false);
	EXPECT_TRUE(State.Candidates().m_vCandidates.empty());
	EXPECT_FALSE(State.AcceptsSdlCandidates());
}

TEST(ExImeCandidateState, ResumingCompositionAcceptsSdlWithoutNativeOpenNotify)
{
	CExImeCandidateState State;
	State.EndComposition();
	State.ResumeComposition();
	ASSERT_TRUE(State.AcceptsSdlCandidates());
	const char *apCandidates[] = {"1 新词"};

	State.UpdateFromSdl(apCandidates, 1, 0, true);

	EXPECT_EQ(State.Candidates().m_vCandidates, (std::vector<std::string>{"新词"}));
}

TEST(ExImeCandidateState, ActiveNativeCompositionResumesSdlCandidatesAfterCommit)
{
	CExImeCandidateState State;
	const char *apSdlCandidates[] = {"1 上次候选"};
	State.UpdateFromSdl(apSdlCandidates, 1, 0, true);
	State.EndComposition();
	SExImeCandidateList NativeCandidates;
	NativeCandidates.m_vCandidates = {"当前候选", "下一候选"};
	NativeCandidates.m_SelectedIndex = 1;
	NativeCandidates.m_PageStart = 5;
	NativeCandidates.m_PageSize = 5;
	NativeCandidates.m_TotalCount = 12;

	// 未收到新的打开通知或非空 TEXTEDITING，仅由 IMM 确认当前仍在组合输入。
	State.UpdateFromSdl(apSdlCandidates, 1, 0, true, NativeCandidates, true);

	EXPECT_TRUE(State.AcceptsSdlCandidates());
	EXPECT_EQ(State.Candidates().m_vCandidates, NativeCandidates.m_vCandidates);
	EXPECT_EQ(State.Candidates().m_SelectedIndex, 1);
	EXPECT_EQ(State.Candidates().m_PageStart, 5);
	EXPECT_TRUE(ExImePopupShouldBeVisible(State.Candidates().m_vCandidates.size()));
}

TEST(ExImeCandidateState, ActiveNativeCompositionResumesChangeWithoutOpenNotify)
{
	CExImeCandidateState State;
	State.EndComposition();
	SExImeCandidateList NativeCandidates;
	NativeCandidates.m_vCandidates = {"新的组合"};
	NativeCandidates.m_SelectedIndex = 0;

	State.UpdateFromNative(NativeCandidates, false, true);

	EXPECT_TRUE(State.AcceptsSdlCandidates());
	EXPECT_EQ(State.Candidates().m_vCandidates, NativeCandidates.m_vCandidates);
}

TEST(ExImeCandidateState, ActiveCompositionAllowsSdlFallbackWhenNativeListIsUnavailable)
{
	CExImeCandidateState State;
	State.EndComposition();
	State.UpdateFromNative(std::nullopt, false, true);
	const char *apCandidates[] = {"1 当前候选"};

	State.UpdateFromSdl(apCandidates, 1, 0, true);

	EXPECT_EQ(State.Candidates().m_vCandidates, (std::vector<std::string>{"当前候选"}));
}

TEST(ExImeCandidateState, ConsecutiveCommitsRecoverWithoutRestartingTextInput)
{
	CExImeCandidateState State;
	for(const char *pCandidate : {"第一词", "第二词", "第三词"})
	{
		SCOPED_TRACE(pCandidate);
		State.EndComposition();
		const char *apLateCandidates[] = {"1 上次候选"};
		State.UpdateFromSdl(apLateCandidates, 1, 0, true);
		ASSERT_TRUE(State.Candidates().m_vCandidates.empty());
		const char *apCurrentCandidates[] = {pCandidate};

		State.UpdateFromSdl(apCurrentCandidates, 1, 0, true, std::nullopt, true);

		EXPECT_EQ(State.Candidates().m_vCandidates, (std::vector<std::string>{pCandidate}));
	}
}

TEST(ExImeCandidateState, EmptySdlSnapshotCannotResumeEndedComposition)
{
	CExImeCandidateState State;
	State.EndComposition();
	SExImeCandidateList NativeCandidates;
	NativeCandidates.m_vCandidates = {"残留候选"};

	State.UpdateFromSdl(nullptr, 0, -1, true, NativeCandidates, true);

	EXPECT_FALSE(State.AcceptsSdlCandidates());
	EXPECT_TRUE(State.Candidates().m_vCandidates.empty());
}

TEST(ExImeCandidateState, NativeOpenAcceptsCandidatesAfterCompositionEnded)
{
	CExImeCandidateState State;
	State.EndComposition();
	SExImeCandidateList NativeCandidates;
	NativeCandidates.m_vCandidates = {"新词"};
	NativeCandidates.m_SelectedIndex = 0;

	State.UpdateFromNative(NativeCandidates, true);

	EXPECT_TRUE(State.AcceptsSdlCandidates());
	EXPECT_EQ(State.Candidates().m_vCandidates, NativeCandidates.m_vCandidates);
	EXPECT_EQ(State.Candidates().m_SelectedIndex, 0);
}

TEST(ExImeCandidateState, FailedNativeChangeKeepsPreviousPage)
{
	CExImeCandidateState State;
	SExImeCandidateList NativeCandidates;
	NativeCandidates.m_vCandidates = {"候选"};
	NativeCandidates.m_SelectedIndex = 0;
	NativeCandidates.m_PageStart = 5;
	NativeCandidates.m_PageSize = 5;
	NativeCandidates.m_TotalCount = 13;
	State.UpdateFromNative(NativeCandidates, true);

	State.UpdateFromNative(std::nullopt, false);

	const auto &Candidates = State.Candidates();
	EXPECT_EQ(Candidates.m_vCandidates, NativeCandidates.m_vCandidates);
	EXPECT_EQ(Candidates.m_SelectedIndex, 0);
	EXPECT_EQ(Candidates.m_PageStart, 5);
	EXPECT_EQ(Candidates.m_PageSize, 5);
	EXPECT_EQ(Candidates.m_TotalCount, 13);
}

TEST(ExImeCandidateState, FailedNativeOpenClearsPreviousPageAndAllowsSdlFallback)
{
	CExImeCandidateState State;
	const char *apOldCandidates[] = {"1 旧词"};
	State.UpdateFromSdl(apOldCandidates, 1, 0, true);

	State.UpdateFromNative(std::nullopt, true);

	ASSERT_TRUE(State.Candidates().m_vCandidates.empty());
	ASSERT_TRUE(State.AcceptsSdlCandidates());
	const char *apNewCandidates[] = {"1 新词"};
	State.UpdateFromSdl(apNewCandidates, 1, 0, true);
	EXPECT_EQ(State.Candidates().m_vCandidates, (std::vector<std::string>{"新词"}));
}

TEST(ExImeCandidateState, EmptySdlSnapshotClearsCandidatesAndAllowsReopening)
{
	CExImeCandidateState State;
	const char *apCandidates[] = {"1 候选"};
	State.UpdateFromSdl(apCandidates, 1, 0, true);
	SExImeCandidateList NativeCandidates;
	NativeCandidates.m_vCandidates = {"旧候选"};

	State.UpdateFromSdl(nullptr, 0, -1, true, NativeCandidates);

	ASSERT_TRUE(State.Candidates().m_vCandidates.empty());
	EXPECT_EQ(State.Candidates().m_SelectedIndex, -1);
	EXPECT_EQ(State.Candidates().m_PageStart, 0);
	EXPECT_EQ(State.Candidates().m_PageSize, 0);
	EXPECT_EQ(State.Candidates().m_TotalCount, 0);
	ASSERT_TRUE(State.AcceptsSdlCandidates());
	State.UpdateFromSdl(apCandidates, 1, 0, true);
	EXPECT_EQ(State.Candidates().m_vCandidates, (std::vector<std::string>{"候选"}));
}

TEST(ExImeCandidateState, ClearingPageDoesNotResumeEndedComposition)
{
	CExImeCandidateState State;
	State.EndComposition();

	State.Clear();
	State.UpdateFromSdl(nullptr, 0, -1, true);

	EXPECT_FALSE(State.AcceptsSdlCandidates());
	const char *apCandidates[] = {"1 旧词"};
	State.UpdateFromSdl(apCandidates, 1, 0, true);
	EXPECT_TRUE(State.Candidates().m_vCandidates.empty());
}

TEST(ExImeTsfCandidateState, BeginOwnsDisplayBeforeFirstSnapshot)
{
	CExImeCandidateState State;
	const char *apOldCandidates[] = {"1 旧词"};
	State.UpdateFromSdl(apOldCandidates, 1, 0, true);

	State.BeginTsfCandidates(1);

	EXPECT_TRUE(State.Candidates().m_vCandidates.empty());
	EXPECT_FALSE(State.AcceptsSdlCandidates());
	State.ResumeComposition();
	EXPECT_FALSE(State.AcceptsSdlCandidates());
	State.UpdateFromSdl(apOldCandidates, 1, 0, true);
	EXPECT_TRUE(State.Candidates().m_vCandidates.empty());
}

TEST(ExImeTsfCandidateState, CancellingOnlyElementRestoresPreviousSnapshotWithoutEndingComposition)
{
	CExImeCandidateState State;
	const char *apCandidates[] = {"1 当前候选"};
	State.UpdateFromSdl(apCandidates, 1, 0, true);
	State.BeginTsfCandidates(1);
	ASSERT_EQ(State.TsfElementCount(), 1u);
	ASSERT_TRUE(State.HasTsfCandidates());

	State.CancelTsfCandidates(1);

	EXPECT_EQ(State.TsfElementCount(), 0u);
	EXPECT_FALSE(State.HasTsfCandidates());
	EXPECT_TRUE(State.AcceptsSdlCandidates());
	EXPECT_EQ(State.Candidates().m_vCandidates, (std::vector<std::string>{"当前候选"}));
}

TEST(ExImeTsfCandidateState, CancellingOneElementPreservesOtherTsfSnapshots)
{
	CExImeCandidateState State;
	State.BeginTsfCandidates(1);
	State.UpdateTsfCandidates(1, SExImeCandidateList{{"当前组合"}});
	State.BeginTsfCandidates(2);

	State.CancelTsfCandidates(2);

	EXPECT_EQ(State.TsfElementCount(), 1u);
	EXPECT_FALSE(State.AcceptsSdlCandidates());
	EXPECT_EQ(State.Candidates().m_vCandidates, (std::vector<std::string>{"当前组合"}));
}

TEST(ExImeTsfCandidateState, CancellingElementPreservesExistingStaleReloadSuppression)
{
	CExImeCandidateState State;
	State.EndComposition();
	State.BeginTsfCandidates(1);

	State.CancelTsfCandidates(1);

	EXPECT_FALSE(State.HasTsfCandidates());
	EXPECT_FALSE(State.AcceptsSdlCandidates());
}

TEST(ExImeTsfCandidateState, SnapshotPreservesSelectionAndUnevenPageWithoutImm)
{
	CExImeCandidateState State;
	SExImeCandidateList Candidates;
	Candidates.m_vCandidates = {"最后一页", "末项"};
	Candidates.m_SelectedIndex = 1;
	Candidates.m_PageStart = 10;
	Candidates.m_PageSize = 2;
	Candidates.m_TotalCount = 12;
	Candidates.m_PageIndex = 2;
	Candidates.m_PageCount = 3;
	State.BeginTsfCandidates(1);

	State.UpdateTsfCandidates(1, Candidates);

	const auto &Snapshot = State.Candidates();
	EXPECT_EQ(Snapshot.m_vCandidates, Candidates.m_vCandidates);
	EXPECT_EQ(Snapshot.m_SelectedIndex, 1);
	EXPECT_EQ(Snapshot.m_PageStart, 10);
	EXPECT_EQ(Snapshot.m_PageSize, 2);
	EXPECT_EQ(Snapshot.m_TotalCount, 12);
	EXPECT_EQ(Snapshot.m_PageIndex, 2);
	EXPECT_EQ(Snapshot.m_PageCount, 3);
	EXPECT_TRUE(ExImePopupShouldBeVisible(Snapshot.m_vCandidates.size()));
}

TEST(ExImeTsfCandidateState, NativeOpenAndChangeCannotOverwriteActiveSnapshot)
{
	CExImeCandidateState State;
	SExImeCandidateList Candidates;
	Candidates.m_vCandidates = {"TSF 候选"};
	State.BeginTsfCandidates(1);
	State.UpdateTsfCandidates(1, Candidates);
	SExImeCandidateList OldCandidates;
	OldCandidates.m_vCandidates = {"旧 IMM 候选"};

	for(bool IsOpenNotify : {false, true})
	{
		SCOPED_TRACE(IsOpenNotify);
		State.UpdateFromNative(OldCandidates, IsOpenNotify, true);
		EXPECT_EQ(State.Candidates().m_vCandidates, Candidates.m_vCandidates);
		State.UpdateFromNative(std::nullopt, IsOpenNotify, true);
		EXPECT_EQ(State.Candidates().m_vCandidates, Candidates.m_vCandidates);
		State.UpdateFromNative(SExImeCandidateList{}, IsOpenNotify, true);
		EXPECT_EQ(State.Candidates().m_vCandidates, Candidates.m_vCandidates);
	}
}

TEST(ExImeTsfCandidateState, SdlEmptyAndLateSnapshotsCannotOverwriteActiveSnapshot)
{
	CExImeCandidateState State;
	SExImeCandidateList Candidates;
	Candidates.m_vCandidates = {"TSF 候选"};
	State.BeginTsfCandidates(1);
	State.UpdateTsfCandidates(1, Candidates);
	const char *apOldCandidates[] = {"1 旧 SDL 候选"};
	SExImeCandidateList OldCandidates;
	OldCandidates.m_vCandidates = {"旧 IMM 候选"};

	State.UpdateFromSdl(nullptr, 0, -1, true);
	EXPECT_EQ(State.Candidates().m_vCandidates, Candidates.m_vCandidates);
	State.UpdateFromSdl(apOldCandidates, 1, 0, true, OldCandidates, true);
	EXPECT_EQ(State.Candidates().m_vCandidates, Candidates.m_vCandidates);
	EXPECT_FALSE(State.AcceptsSdlCandidates());
}

TEST(ExImeTsfCandidateState, QueuedCleanupKeepsNewSnapshotUntilItsOwnEnd)
{
	CExImeCandidateState State;
	SExImeCandidateList Candidates;
	Candidates.m_vCandidates = {"下一轮组合"};
	State.BeginTsfCandidates(2);
	State.UpdateTsfCandidates(2, Candidates);

	State.Clear();
	EXPECT_EQ(State.Candidates().m_vCandidates, Candidates.m_vCandidates);
	State.EndComposition();
	EXPECT_EQ(State.Candidates().m_vCandidates, Candidates.m_vCandidates);
	State.EndTsfCandidates(2);
	EXPECT_TRUE(State.Candidates().m_vCandidates.empty());
}

TEST(ExImeTsfCandidateState, SystemFallbackOwnsEmptyDisplayUntilElementEnds)
{
	CExImeCandidateState State;
	SExImeCandidateList Candidates;
	Candidates.m_vCandidates = {"客户端候选"};
	State.BeginTsfCandidates(1);
	State.UpdateTsfCandidates(1, Candidates);

	State.UpdateTsfCandidates(1, std::nullopt);

	EXPECT_TRUE(State.Candidates().m_vCandidates.empty());
	EXPECT_EQ(State.Candidates().m_SelectedIndex, -1);
	EXPECT_EQ(State.Candidates().m_PageIndex, -1);
	EXPECT_EQ(State.Candidates().m_PageCount, 0);
	State.UpdateFromNative(Candidates, true, true);
	const char *apCandidates[] = {"1 系统窗口也有此词"};
	State.UpdateFromSdl(apCandidates, 1, 0, true, Candidates, true);
	EXPECT_TRUE(State.Candidates().m_vCandidates.empty());
	EXPECT_FALSE(State.AcceptsSdlCandidates());
	State.EndTsfCandidates(1);
	State.UpdateFromNative(Candidates, true);
	EXPECT_EQ(State.Candidates().m_vCandidates, Candidates.m_vCandidates);
}

TEST(ExImeTsfCandidateState, OldElementUpdatesAndEndDoNotClearNewElement)
{
	CExImeCandidateState State;
	SExImeCandidateList FirstCandidates;
	FirstCandidates.m_vCandidates = {"旧元素"};
	State.BeginTsfCandidates(1);
	State.UpdateTsfCandidates(1, FirstCandidates);
	SExImeCandidateList SecondCandidates;
	SecondCandidates.m_vCandidates = {"新元素"};
	State.BeginTsfCandidates(2);
	State.UpdateTsfCandidates(2, SecondCandidates);

	State.UpdateTsfCandidates(1, std::nullopt);
	EXPECT_EQ(State.Candidates().m_vCandidates, SecondCandidates.m_vCandidates);
	State.EndTsfCandidates(1);
	EXPECT_EQ(State.Candidates().m_vCandidates, SecondCandidates.m_vCandidates);
	State.EndTsfCandidates(1);
	EXPECT_EQ(State.Candidates().m_vCandidates, SecondCandidates.m_vCandidates);
	EXPECT_FALSE(State.AcceptsSdlCandidates());
}

TEST(ExImeTsfCandidateState, EndingLatestElementRestoresPreviousActiveSnapshot)
{
	CExImeCandidateState State;
	SExImeCandidateList FirstCandidates;
	FirstCandidates.m_vCandidates = {"第一元素"};
	State.BeginTsfCandidates(1);
	State.UpdateTsfCandidates(1, FirstCandidates);
	State.BeginTsfCandidates(2);
	ASSERT_TRUE(State.Candidates().m_vCandidates.empty());
	FirstCandidates.m_vCandidates = {"第一元素已更新"};
	State.UpdateTsfCandidates(1, FirstCandidates);
	ASSERT_TRUE(State.Candidates().m_vCandidates.empty());

	State.EndTsfCandidates(2);

	EXPECT_EQ(State.Candidates().m_vCandidates, FirstCandidates.m_vCandidates);
	EXPECT_FALSE(State.AcceptsSdlCandidates());
}

TEST(ExImeTsfCandidateState, DuplicateBeginPreservesSnapshotAndElementOrder)
{
	CExImeCandidateState State;
	SExImeCandidateList FirstCandidates;
	FirstCandidates.m_vCandidates = {"第一元素"};
	State.BeginTsfCandidates(1);
	State.UpdateTsfCandidates(1, FirstCandidates);
	SExImeCandidateList SecondCandidates;
	SecondCandidates.m_vCandidates = {"第二元素"};
	State.BeginTsfCandidates(2);
	State.UpdateTsfCandidates(2, SecondCandidates);

	State.BeginTsfCandidates(1);
	State.BeginTsfCandidates(2);
	EXPECT_EQ(State.Candidates().m_vCandidates, SecondCandidates.m_vCandidates);
	State.EndTsfCandidates(2);
	EXPECT_EQ(State.Candidates().m_vCandidates, FirstCandidates.m_vCandidates);
	State.EndTsfCandidates(1);
	EXPECT_TRUE(State.Candidates().m_vCandidates.empty());
}

TEST(ExImeTsfCandidateState, UnknownUpdateAndEndLeaveActiveSnapshotUntouched)
{
	CExImeCandidateState State;
	SExImeCandidateList Candidates;
	Candidates.m_vCandidates = {"当前元素"};
	State.UpdateTsfCandidates(99, Candidates);
	State.EndTsfCandidates(99);
	EXPECT_TRUE(State.Candidates().m_vCandidates.empty());
	EXPECT_TRUE(State.AcceptsSdlCandidates());
	State.BeginTsfCandidates(1);
	State.UpdateTsfCandidates(1, Candidates);

	State.UpdateTsfCandidates(99, std::nullopt);
	State.EndTsfCandidates(99);

	EXPECT_EQ(State.Candidates().m_vCandidates, Candidates.m_vCandidates);
	EXPECT_FALSE(State.AcceptsSdlCandidates());
}

TEST(ExImeTsfCandidateState, LastEndDiscardsOldImmCacheAndRejectsLateSnapshots)
{
	CExImeCandidateState State;
	SExImeCandidateList OldCandidates;
	OldCandidates.m_vCandidates = {"旧 IMM 缓存"};
	State.UpdateFromNative(OldCandidates, true);
	State.BeginTsfCandidates(1);
	State.UpdateTsfCandidates(1, OldCandidates);

	State.EndTsfCandidates(1);

	EXPECT_TRUE(State.Candidates().m_vCandidates.empty());
	EXPECT_FALSE(State.AcceptsSdlCandidates());
	State.UpdateTsfCandidates(1, OldCandidates);
	State.UpdateFromNative(OldCandidates, false);
	const char *apOldCandidates[] = {"1 迟到候选"};
	State.UpdateFromSdl(apOldCandidates, 1, 0, true);
	EXPECT_TRUE(State.Candidates().m_vCandidates.empty());
}

TEST(ExImeTsfCandidateState, ReopeningSameElementStartsEmptyAndAcceptsNewSnapshot)
{
	CExImeCandidateState State;
	SExImeCandidateList Candidates;
	Candidates.m_vCandidates = {"旧组合"};
	State.BeginTsfCandidates(1);
	State.UpdateTsfCandidates(1, Candidates);
	State.EndTsfCandidates(1);

	State.BeginTsfCandidates(1);

	ASSERT_TRUE(State.Candidates().m_vCandidates.empty());
	Candidates.m_vCandidates = {"新组合"};
	State.UpdateTsfCandidates(1, Candidates);
	EXPECT_EQ(State.Candidates().m_vCandidates, Candidates.m_vCandidates);
}

TEST(ExImeTsfCandidateState, ResetDropsAllElementsAndBlocksTheirLateCallbacks)
{
	CExImeCandidateState State;
	SExImeCandidateList Candidates;
	Candidates.m_vCandidates = {"旧候选"};
	Candidates.m_PageIndex = 2;
	Candidates.m_PageCount = 3;
	State.UpdateFromNative(Candidates, true);
	State.BeginTsfCandidates(1);
	State.UpdateTsfCandidates(1, Candidates);
	State.BeginTsfCandidates(2);
	State.UpdateTsfCandidates(2, Candidates);

	State.ResetTsfCandidates();
	State.ResetTsfCandidates();
	State.UpdateTsfCandidates(1, Candidates);
	State.EndTsfCandidates(2);

	EXPECT_TRUE(State.Candidates().m_vCandidates.empty());
	EXPECT_FALSE(State.AcceptsSdlCandidates());
	State.ResumeComposition();
	const char *apNewCandidates[] = {"1 新 SDL 候选"};
	State.UpdateFromSdl(apNewCandidates, 1, 0, true);
	EXPECT_EQ(State.Candidates().m_vCandidates, (std::vector<std::string>{"新 SDL 候选"}));
	EXPECT_EQ(State.Candidates().m_PageIndex, -1);
	EXPECT_EQ(State.Candidates().m_PageCount, 0);
}
