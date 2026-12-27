#include <game/client/ExUi/ExCardRegistry.h>
#include <game/client/ExUi/SettingsCardDeckLogic.h>
#include <game/client/ExUi/SettingsPageLayout.h>
#include <game/client/ExUi/cards/ExCardCatalog.h>
#include <game/client/ui.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace
{
	ex_card_order::CModel LegacyTeeModel()
	{
		ex_card_order::CModel Model;
		Model.LoadMerged(
			"deck:tee-identity|tee|left|0;"
			"deck:tee-skin-options|tee|right|0;"
			"deck:tee-skin-list|tee|full|0;"
			"deck:tee-skin-queue|tee|left|1;"
			"deck:tee-glow|tee|right|1;"
			"ex:skin_appearance|visual|left|0;",
			ex_card_registry::BuildDefaultEntries());
		return Model;
	}
}

TEST(ExTeeCards, DefaultReadingOrderStartsWithSharedEditorAndLibrary)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	std::vector<int> vActive;
	for(const char *pId : ex_card_catalog::TeeCardStableIds())
	{
		EXPECT_TRUE(ex_card_catalog::HasCardModule(pId)) << pId;
		const int Index = Model.StateIndexForStableId(pId);
		ASSERT_GE(Index, 0) << pId;
		vActive.push_back(Index);
	}
	ASSERT_EQ(vActive.size(), 7u);
	const auto Columns = BuildSettingsCardDeckColumnOrder(Model, "tee", vActive);
	std::vector<std::string> vOrder;
	ForEachSettingsCardDeckVisualOrder(Columns, [&](int Index, int) { vOrder.emplace_back(Model.Entry(Index).m_pStableId); }, 2);
	ASSERT_EQ(vOrder.size(), 7u);
	// 共享编辑器（身份预览）和皮肤库是全宽卡，永远排在最前。
	EXPECT_EQ(vOrder[0], "deck:tee-identity");
	EXPECT_EQ(vOrder[1], "deck:tee-skin-list");
	// 其余卡片由默认瀑布铺满两列：不丢卡、不重复，两列都非空。
	EXPECT_FALSE(Columns[1].empty());
	EXPECT_FALSE(Columns[2].empty());
	for(const char *pId : ex_card_catalog::TeeCardStableIds())
		EXPECT_EQ(std::count(vOrder.begin(), vOrder.end(), std::string(pId)), 1) << pId;
	const auto &Visual = ex_card_catalog::VisualCardStableIds();
	EXPECT_TRUE(std::none_of(Visual.begin(), Visual.end(), [](const char *pId) { return std::string(pId) == "ex:skin_appearance"; }));
}

TEST(ExTeeCards, SearchReturnsTheCardThatOwnsTheEditedSetting)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	for(const auto &[pQuery, pExpectedId] : {std::pair{"colors", "deck:tee-identity"}, std::pair{"eyes", "deck:tee-identity"}, std::pair{"recent", "deck:tee-skin-list"}, std::pair{"prefix", "ex:skin_appearance"}, std::pair{"fat", "ex:skin_appearance"}, std::pair{"outline", "ex:skin_appearance"}, std::pair{"ex_team_tee_glow_strength", "deck:tee-glow"}, std::pair{"ex_team_tee_glow_size", "deck:tee-glow"}, std::pair{"ex_jelly_tee", "tclient:visual-effects"}, std::pair{"ex_fake_ctf_flags", "tclient:visual-effects"}, std::pair{"ex_tiny_tees", "tclient:visual-effects"}})
	{
		SCOPED_TRACE(pQuery);
		const auto Results = ex_card_registry::SearchCards(pQuery, Model);
		const auto It = std::find_if(Results.begin(), Results.end(), [&](const auto &Result) { return std::string(Result.m_pStableId) == pExpectedId; });
		ASSERT_NE(It, Results.end());
		EXPECT_STREQ(It->m_Target.m_pTab, std::string_view(pExpectedId) == "tclient:visual-effects" ? "tee-effects" : "tee");
	}
}

TEST(ExTeeCards, PreviousDefaultLayoutMigratesAndSurvivesReload)
{
	auto Model = LegacyTeeModel();
	ASSERT_TRUE(ex_card_registry::RepairLegacyTeeLayout(Model));
	// 迁移目标就是当前默认布局（瀑布分配结果）：不再维护第二份手写列/序。
	ex_card_order::CModel DefaultModel;
	DefaultModel.SetEntries(ex_card_registry::BuildDefaultEntries());
	for(int Column = 0; Column < 3; ++Column)
		EXPECT_EQ(Model.StableIdOrder("", "tee", Column), DefaultModel.StableIdOrder("", "tee", Column)) << Column;
	EXPECT_FALSE(ex_card_registry::RepairLegacyTeeLayout(Model));
	char aSaved[32768];
	ASSERT_TRUE(Model.Serialize(aSaved, sizeof(aSaved)));
	ex_card_order::CModel Reloaded;
	ASSERT_TRUE(Reloaded.LoadMerged(aSaved, ex_card_registry::BuildDefaultEntries()));
	EXPECT_FALSE(ex_card_registry::RepairLegacyTeeLayout(Reloaded));
	for(int Column = 0; Column < 3; ++Column)
		EXPECT_EQ(Reloaded.StableIdOrder("", "tee", Column), Model.StableIdOrder("", "tee", Column));
}

TEST(ExTeeCards, CustomCardPlacementSurvivesTheAppearanceCardMove)
{
	auto Model = LegacyTeeModel();
	Model.Move("deck:tee-identity", 2, 1);
	const auto FullBefore = Model.StableIdOrder("deck:", "tee", 0);
	const auto LeftBefore = Model.StableIdOrder("deck:", "tee", 1);
	const auto RightBefore = Model.StableIdOrder("deck:", "tee", 2);
	ASSERT_TRUE(ex_card_registry::RepairLegacyTeeLayout(Model));
	EXPECT_EQ(Model.StableIdOrder("deck:", "tee", 0), FullBefore);
	EXPECT_EQ(Model.StableIdOrder("deck:", "tee", 1), LeftBefore);
	EXPECT_EQ(Model.StableIdOrder("deck:", "tee", 2), RightBefore);
	const int Appearance = Model.FindByStableId("ex:skin_appearance");
	ASSERT_GE(Appearance, 0);
	EXPECT_STREQ(Model.Entry(Appearance).m_pDefaultTab, "tee");
	EXPECT_FALSE(ex_card_registry::RepairLegacyTeeLayout(Model));
}

TEST(ExTeeCards, ExistingCustomizationWithinTeeIsNotMovedAgain)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	Model.Move("ex:skin_appearance", 0, 0);
	const auto FullBefore = Model.StableIdOrder("", "tee", 0);
	EXPECT_FALSE(ex_card_registry::RepairLegacyTeeLayout(Model));
	EXPECT_EQ(Model.StableIdOrder("", "tee", 0), FullBefore);
}

TEST(ExTeeCards, EmoteWheelConsumesTheEventBeforePageScrolling)
{
	CScrollWheelOwnership Ownership;
	char Page = 0;
	char Slider = 0;
	const CUIRect Track{20.0f, 30.0f, 600.0f, 44.0f};
	for(const float RawDelta : {120.0f, -120.0f})
	{
		SCOPED_TRACE(RawDelta);
		Ownership.BeginFrame(RawDelta > 0.0f ? 1 : 2, RawDelta, false);
		ExRegisterWheelOwnerCandidate(Ownership, {&Page, EUiWheelOwnerPriority::PAGE, {0.0f, 0.0f, 800.0f, 600.0f}, true}, Track.Center(), true);
		ExRegisterWheelOwnerCandidate(Ownership, {&Slider, EUiWheelOwnerPriority::COMPOSITE_CONTROL, Track, true}, Track.Center(), true);
		float WheelDelta = 0.0f;
		ASSERT_TRUE(ExTryConsumeWheel(Ownership, &Slider, &WheelDelta));
		const int Current = RawDelta > 0.0f ? 0 : NUM_EMOTES - 1;
		EXPECT_EQ(StepTeeEmoteSlider(Current, WheelDelta > 0.0f ? -1 : 1), RawDelta > 0.0f ? NUM_EMOTES - 1 : 0);
		EXPECT_FALSE(ExTryConsumeWheel(Ownership, &Page, &WheelDelta));
		EXPECT_FALSE(ExTryConsumeWheel(Ownership, &Slider, &WheelDelta));
	}
}

TEST(ExTeeCards, WheelOutsideEmoteTrackRemainsAvailableToThePage)
{
	CScrollWheelOwnership Ownership;
	char Page = 0;
	char Slider = 0;
	const CUIRect Track{20.0f, 30.0f, 600.0f, 44.0f};
	const vec2 Pointer(Track.x + 10.0f, Track.y + Track.h + 10.0f);
	Ownership.BeginFrame(1, -120.0f, false);
	ExRegisterWheelOwnerCandidate(Ownership, {&Page, EUiWheelOwnerPriority::PAGE, {0.0f, 0.0f, 800.0f, 600.0f}, true}, Pointer, true);
	ExRegisterWheelOwnerCandidate(Ownership, {&Slider, EUiWheelOwnerPriority::COMPOSITE_CONTROL, Track, true}, Pointer, true);
	float WheelDelta = 0.0f;
	EXPECT_FALSE(ExTryConsumeWheel(Ownership, &Slider, &WheelDelta));
	ASSERT_TRUE(ExTryConsumeWheel(Ownership, &Page, &WheelDelta));
	EXPECT_FLOAT_EQ(WheelDelta, -120.0f);
}
