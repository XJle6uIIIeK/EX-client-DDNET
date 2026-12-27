#include <game/client/ExUi/ExCardRegistry.h>
#include <game/client/ExUi/ExModuleLayoutAdapter.h>
#include <game/client/ExUi/cards/ExCardCatalog.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <string>

namespace
{
	constexpr const char *SPECTATOR_CARD = "ex:spectator_mode";
}

TEST(ExSpectatorCards, VisualPageAndModuleRegistryExposeTheSameSpectatorCard)
{
	const auto &Ids = ex_card_catalog::VisualCardStableIds();
	EXPECT_TRUE(std::any_of(Ids.begin(), Ids.end(), [](const char *pId) { return std::string(pId) == SPECTATOR_CARD; }));
	ASSERT_TRUE(ex_card_catalog::HasCardModule(SPECTATOR_CARD));
	const auto *pDefault = ex_card_registry::FindByStableId(SPECTATOR_CARD);
	ASSERT_NE(pDefault, nullptr);
	EXPECT_STREQ(pDefault->m_pTitle, "Spectate mode");
	EXPECT_STREQ(pDefault->m_pDefaultTab, "visual");
	ex_module::EExModuleId Id;
	ASSERT_TRUE(ex_module::ExModuleIdFromStableId(SPECTATOR_CARD, &Id));
	EXPECT_EQ(Id, ex_module::EExModuleId::SpectatorMode);
	EXPECT_STREQ(ex_module::ExModuleStableId(Id), SPECTATOR_CARD);
}

TEST(ExSpectatorCards, FreeviewAndDemoSearchTermsNavigateToTheSpectatorSettings)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	for(const char *pQuery : {"Spectate mode", "观战模式", "freeview", "demo", "Smooth free spectator camera", "Cinematic smoothness", "ex_cinematic_camera", "ex_cinematic_camera_smoothness"})
	{
		SCOPED_TRACE(pQuery);
		const auto Results = ex_card_registry::SearchCards(pQuery, Model);
		const auto It = std::find_if(Results.begin(), Results.end(), [](const auto &Result) { return std::string(Result.m_pStableId) == SPECTATOR_CARD; });
		ASSERT_NE(It, Results.end());
		EXPECT_STREQ(It->m_Target.m_pTab, "visual");
		EXPECT_STREQ(It->m_Target.m_pStableId, SPECTATOR_CARD);
	}
	const auto Results = ex_card_registry::SearchCards("ex_cinematic_camera_smoothness", Model);
	EXPECT_FALSE(std::any_of(Results.begin(), Results.end(), [](const auto &Result) { return std::string(Result.m_pStableId) == "ex:camera_view"; }));
}

TEST(ExSpectatorCards, ExistingLayoutGainsSpectatorCardAndPersistsAfterReload)
{
	const auto Defaults = ex_card_registry::BuildDefaultEntries();
	ex_card_order::CModel Model;
	ASSERT_TRUE(Model.LoadMerged("ex:camera_view|visual|right|0;ex:weapon_animation|visual|right|1;", Defaults));
	EXPECT_GE(Model.StateIndexForStableId(SPECTATOR_CARD), 0);
	char aSerialized[32768];
	ASSERT_TRUE(Model.Serialize(aSerialized, sizeof(aSerialized)));
	ex_card_order::CModel Reloaded;
	ASSERT_TRUE(Reloaded.LoadMerged(aSerialized, Defaults));
	EXPECT_GE(Reloaded.StateIndexForStableId(SPECTATOR_CARD), 0);
	EXPECT_GE(Reloaded.StateIndexForStableId("ex:camera_view"), 0);
	EXPECT_GE(Reloaded.StateIndexForStableId("ex:weapon_animation"), 0);
}
