#include <gtest/gtest.h>
#include <test/support/qmclient_source_contract_test.h>

#include <array>
#include <fstream>
#include <sstream>
#include <string>

TEST(QmHudMediaIslandSource, RemovedTuningSatelliteDoesNotRemain)
{
	const std::string Source = ReadTestSourceFile("src/game/client/components/hud.cpp");
	const std::string Header = ReadTestSourceFile("src/game/client/components/hud.h");
	const std::string CountdownLogic = ReadTestSourceFile("src/game/client/components/hud_media_island_logic.h");
	const std::string Menus = ReadTestSourceFile("src/game/client/QmUi/cards/QmCardCatalogHudContent.cpp");
	const std::string Config = ReadTestSourceFile("src/engine/shared/config_variables_qmclient.h");
	const std::string IconHeader = ReadTestSourceFile("src/game/client/qm_icon.h");

	EXPECT_EQ(Source.find("TuneZoneEffect"), std::string::npos);
	EXPECT_EQ(Header.find("TuneZoneEffect"), std::string::npos);
	EXPECT_EQ(CountdownLogic.find("TUNE_ZONE"), std::string::npos);
	EXPECT_EQ(Menus.find("qmclient-dynamic-island-tune-zone-icon-legend"), std::string::npos);
	EXPECT_EQ(Config.find("QmHudIslandShowTuneZoneEffects"), std::string::npos);
	EXPECT_EQ(IconHeader.find("TUNE_GRAVITY"), std::string::npos);
}

TEST(QmHudMediaIslandSource, SpectatorsAndNotificationsKeepThePlayer)
{
	const auto Body = FunctionBody(ReadTestSourceFile("src/game/client/components/hud.cpp"), "void CHud::RenderMediaIsland(bool ShowMessage)");
	EXPECT_NE(Body.find("Label(aSpectatorBuf"), std::string::npos);
	EXPECT_NE(Body.find("ShowLyricsIslandLine = m_MediaIslandFrameCache.m_ShowLyrics"), std::string::npos);
	EXPECT_NE(Body.find("DrawIslandLyric("), std::string::npos);
	EXPECT_NE(Body.find("DrawIslandArt("), std::string::npos);
	EXPECT_NE(Body.find("RenderFrozenRoster("), std::string::npos);
	EXPECT_EQ(Body.find("HadSatellitePresentation"), std::string::npos);
	EXPECT_EQ(Body.find("RenderMediaIslandSdf("), std::string::npos);
}

TEST(QmHudMediaIslandSource, OnlyCurrentIslandUsesFrameCacheForRenderingAndAvoidance)
{
	const std::string HudSource = ReadTestSourceFile("src/game/client/components/hud.cpp");
	const std::string VisibleBody = FunctionBody(HudSource, "bool CHud::HasVisibleMediaIsland() const");
	const std::string AvoidanceBody = FunctionBody(HudSource, "float CHud::GetTopIslandAvoidanceRight() const");

	EXPECT_NE(VisibleBody.find("EnsureMediaIslandFrameCache();"), std::string::npos);
	EXPECT_NE(AvoidanceBody.find("EnsureMediaIslandFrameCache();"), std::string::npos);
	EXPECT_EQ(HudSource.find("RenderLyricsIsland("), std::string::npos);
	EXPECT_EQ(HudSource.find("RenderLegacyMediaInfo"), std::string::npos);
	EXPECT_EQ(ReadTestSourceFile("src/game/client/QmUi/cards/QmCardCatalogHudContent.cpp").find("Use original style"), std::string::npos);
	EXPECT_EQ(ReadTestSourceFile("src/engine/shared/config_variables_qmclient.h").find("qm_hud_island_use_original_style"), std::string::npos);
}

TEST(QmHudMediaIslandSource, CollapsedEventsUseRingsAndUnansweredVoteReplacesHeader)
{
	const auto Body = FunctionBody(ReadTestSourceFile("src/game/client/components/hud.cpp"), "void CHud::RenderMediaIsland(bool ShowMessage)");
	EXPECT_NE(Body.find("VoteOnly = ShowIslandVote && !ScoreboardExpanded && Vote.m_TakenChoice == 0"), std::string::npos);
	EXPECT_NE(Body.find("VoteOnly ? VoteHeight"), std::string::npos);
	EXPECT_NE(Body.find("Voting.RemainingFraction()"), std::string::npos);
	EXPECT_NE(Body.find("Input.m_ShowTime = ScoreboardExpanded"), std::string::npos);
	EXPECT_LT(Body.find("DrawVote(Bar.y)"), Body.find("DrawHeader(1.0f"));
	EXPECT_EQ(Body.find("Graphics()->DrawRect(Center.x - 4.8f"), std::string::npos);
}

TEST(QmHudMediaIslandSource, EventsShareOneEditorTransform)
{
	const auto Body = FunctionBody(ReadTestSourceFile("src/game/client/components/hud.cpp"), "void CHud::RenderMediaIsland(bool ShowMessage)");
	EXPECT_NE(Body.find("HeaderRect{Bar.x, Bar.y, Width,"), std::string::npos);
	EXPECT_NE(Body.find("Input, DrawHeader);"), std::string::npos);
	EXPECT_EQ(Body.find("SwapHeight"), std::string::npos);
	const auto Transform = Body.find("BeginTransform(EHudEditorElement::MediaIsland");
	ASSERT_NE(Transform, std::string::npos);
	EXPECT_EQ(Body.find("BeginTransform(", Transform + 1), std::string::npos);
	for(const char *pEvent : {"QmRenderIslandMessage(", "qm_island_vote::Render(", "qm_island_swap::RenderSliceRoll(", "MediaIslandCountdownIcon(", "m_FinishSummarySurface.Render("})
	{
		ASSERT_NE(Body.find(pEvent), std::string::npos) << pEvent;
		EXPECT_GT(Body.find(pEvent), Transform);
	}
	EXPECT_NE(Body.find("m_FinishSummary.CoverTexture()"), std::string::npos);
	EXPECT_NE(Body.find("m_FinishSummaryMorph.Update("), std::string::npos);
	EXPECT_NE(Body.find("m_FinishSummaryMotion.Update("), std::string::npos);
	EXPECT_NE(Body.find("m_FinishSummary.SetExpanded("), std::string::npos);
}

TEST(QmHudMediaIslandSource, IslandRendersBeforeCheckpointAndFinishEffects)
{
	const std::string Source = ReadTestSourceFile("src/game/client/components/hud.cpp");
	const size_t OnRenderBegin = Source.find("void CHud::OnRender()");
	ASSERT_NE(OnRenderBegin, std::string::npos);
	const size_t OnRenderEnd = Source.find("void CHud::OnMessage", OnRenderBegin);
	ASSERT_NE(OnRenderEnd, std::string::npos);
	const std::string OnRenderBody = Source.substr(OnRenderBegin, OnRenderEnd - OnRenderBegin);

	const size_t IslandRender = OnRenderBody.find("RenderMediaIsland(ShowMessage);");
	const size_t EffectsRender = OnRenderBody.find("RenderDDRaceEffects();");
	ASSERT_NE(IslandRender, std::string::npos);
	ASSERT_NE(EffectsRender, std::string::npos);
	EXPECT_LT(IslandRender, EffectsRender);
}

TEST(QmHudMediaIslandSource, AvoidanceUsesRenderedBounds)
{
	const auto Body = FunctionBody(ReadTestSourceFile("src/game/client/components/hud.cpp"), "float CHud::GetTopIslandAvoidanceRight() const");
	EXPECT_NE(Body.find("m_MediaIslandLastVisibleRect.x + m_MediaIslandLastVisibleRect.w"), std::string::npos);
}

TEST(QmHudPresentationSource, MediaIslandUsesContinuousPresentationState)
{
	const std::string Source = ReadTestSourceFile("src/game/client/components/hud.cpp");
	const std::string Header = ReadTestSourceFile("src/game/client/components/hud.h");

	EXPECT_NE(Source.find("#include <game/client/QmUi/QmAnimResolve.h>"), std::string::npos);
	EXPECT_EQ(Source.find("float ResolvePresentationStateValue("), std::string::npos);

	const auto IslandBody = FunctionBody(Source, "void CHud::RenderMediaIsland(bool ShowMessage)");
	EXPECT_NE(IslandBody.find("HudMediaIslandNodeKey(\"player_open\")"), std::string::npos);
	EXPECT_NE(IslandBody.find("HudMediaIslandNodeKey(\"player_width\")"), std::string::npos);
	EXPECT_NE(IslandBody.find("DrawRoundedSurface(Graphics()"), std::string::npos);
	EXPECT_EQ(IslandBody.find("EUiAnimInterruptPolicy::QUEUE"), std::string::npos);

	// 武器栏由独立的单视口动画状态驱动，防止旧时间戳或全局动画节点重新接入 HUD。
	EXPECT_NE(Header.find("qm_hud_weapon_bar::CAnimation"), std::string::npos);
	EXPECT_EQ(Header.find("m_aHudWeaponSwitchStartTimes"), std::string::npos);
	EXPECT_EQ(Source.find("m_aHudWeaponSwitchStartTimes"), std::string::npos);
	EXPECT_EQ(Source.find("HudActiveWeaponSwitchScale"), std::string::npos);
	EXPECT_EQ(Source.find("HudWeaponPresentationNodeKey"), std::string::npos);
	EXPECT_EQ(Header.find("SHudWeaponPresentationState"), std::string::npos);
}
