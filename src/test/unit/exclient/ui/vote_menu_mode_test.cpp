#include <game/client/components/exclient/vote_menu_mode.h>

#include <gtest/gtest.h>

#include <initializer_list>

TEST(ExVoteMenuMode, UnknownServerStartsWithOriginalOptions)
{
	CExVoteMenuMode Mode;
	EXPECT_FALSE(Mode.IsOfficialDdnet());
	EXPECT_FALSE(Mode.UseMapLibrary());
}

TEST(ExVoteMenuMode, OtherCommunitiesCannotEnableMapLibrary)
{
	for(const char *pCommunity : {"", "none", "infc", "mmotee", "kog", "ddnet-custom"})
	{
		SCOPED_TRACE(pCommunity);
		CExVoteMenuMode Mode;
		Mode.UpdateCommunity(pCommunity);
		EXPECT_FALSE(Mode.IsOfficialDdnet());
		EXPECT_FALSE(Mode.UseMapLibrary());
		EXPECT_FALSE(Mode.ToggleServerOptions());
		EXPECT_FALSE(Mode.UseMapLibrary());
	}
}

TEST(ExVoteMenuMode, AxiomCanSwitchToOriginalOptionsAndBack)
{
	CExVoteMenuMode Mode;
	ASSERT_TRUE(Mode.UpdateCommunity("axiom"));
	EXPECT_TRUE(Mode.IsAxiom());
	EXPECT_FALSE(Mode.IsOfficialDdnet());
	EXPECT_TRUE(Mode.UseMapLibrary());
	ASSERT_TRUE(Mode.ToggleServerOptions());
	EXPECT_FALSE(Mode.UpdateCommunity("axiom"));
	EXPECT_FALSE(Mode.UseMapLibrary());
	ASSERT_TRUE(Mode.ToggleServerOptions());
	EXPECT_TRUE(Mode.UseMapLibrary());
	ASSERT_TRUE(Mode.UpdateCommunity("none"));
	EXPECT_FALSE(Mode.IsAxiom());
	EXPECT_FALSE(Mode.UseMapLibrary());
}

TEST(ExVoteMenuMode, OfficialCommunityEnablesMapLibraryWhenIdentityArrives)
{
	CExVoteMenuMode Mode;
	Mode.UpdateCommunity("none");
	ASSERT_TRUE(Mode.UpdateCommunity(IServerBrowser::COMMUNITY_DDNET));
	EXPECT_TRUE(Mode.IsOfficialDdnet());
	EXPECT_TRUE(Mode.UseMapLibrary());
}

TEST(ExVoteMenuMode, OfficialServerCanSwitchToOriginalOptionsAndBack)
{
	CExVoteMenuMode Mode;
	Mode.UpdateCommunity(IServerBrowser::COMMUNITY_DDNET);
	ASSERT_TRUE(Mode.ToggleServerOptions());
	EXPECT_TRUE(Mode.IsOfficialDdnet());
	EXPECT_FALSE(Mode.UseMapLibrary());
	ASSERT_TRUE(Mode.ToggleServerOptions());
	EXPECT_TRUE(Mode.UseMapLibrary());
}

TEST(ExVoteMenuMode, RepeatedCommunityUpdatePreservesManualSelection)
{
	CExVoteMenuMode Mode;
	Mode.UpdateCommunity(IServerBrowser::COMMUNITY_DDNET);
	Mode.ToggleServerOptions();
	EXPECT_FALSE(Mode.UpdateCommunity(IServerBrowser::COMMUNITY_DDNET));
	EXPECT_FALSE(Mode.UseMapLibrary());
}

TEST(ExVoteMenuMode, LosingOfficialIdentityReturnsToOriginalOptions)
{
	CExVoteMenuMode Mode;
	Mode.UpdateCommunity(IServerBrowser::COMMUNITY_DDNET);
	ASSERT_TRUE(Mode.UpdateCommunity("none"));
	EXPECT_FALSE(Mode.IsOfficialDdnet());
	EXPECT_FALSE(Mode.UseMapLibrary());
	EXPECT_FALSE(Mode.ToggleServerOptions());
}

TEST(ExVoteMenuMode, NewConnectionResetsOfficialServerOverride)
{
	CExVoteMenuMode Mode;
	Mode.UpdateCommunity(IServerBrowser::COMMUNITY_DDNET);
	Mode.ToggleServerOptions();
	Mode.Reset();
	EXPECT_FALSE(Mode.UseMapLibrary());
	EXPECT_FALSE(Mode.IsOfficialDdnet());
	Mode.UpdateCommunity(IServerBrowser::COMMUNITY_DDNET);
	EXPECT_TRUE(Mode.UseMapLibrary());
}
