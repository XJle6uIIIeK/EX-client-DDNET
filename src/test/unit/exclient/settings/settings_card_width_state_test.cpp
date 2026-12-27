#include <base/str.h>

#include <engine/shared/config.h>

#include <game/client/ExUi/SettingsCardWidthState.h>

#include <gtest/gtest.h>

#include <string>

TEST(SettingsCardWidthState, ExplicitWidthsSurviveReloadAndDefaultChanges)
{
	ex_card_width::CState State;
	ASSERT_TRUE(State.SetFullWidth("deck:left", true));
	ASSERT_TRUE(State.SetFullWidth("deck:full", false));
	char aSerialized[64];
	ASSERT_TRUE(State.Serialize(aSerialized, sizeof(aSerialized)));
	EXPECT_STREQ(aSerialized, "!deck:full;deck:left");

	ex_card_width::CState Reloaded;
	ASSERT_TRUE(Reloaded.Load(aSerialized));
	EXPECT_TRUE(Reloaded.IsFullWidth("deck:left", false));
	EXPECT_FALSE(Reloaded.IsFullWidth("deck:full", true));
	EXPECT_FALSE(Reloaded.SetFullWidth("deck:left", true));
	EXPECT_FALSE(Reloaded.SetFullWidth("deck:full", false));
}

TEST(SettingsCardWidthState, MissingOverrideUsesCardDefaultAndReloadReplacesOverrides)
{
	ex_card_width::CState State;
	EXPECT_TRUE(State.IsFullWidth("deck:full", true));
	EXPECT_FALSE(State.IsFullWidth("deck:left", false));
	ASSERT_TRUE(State.SetFullWidth("deck:left", true));
	ASSERT_TRUE(State.Load("!deck:full"));
	EXPECT_FALSE(State.IsFullWidth("deck:left", false));
	EXPECT_FALSE(State.IsFullWidth("deck:full", true));
}

TEST(SettingsCardWidthState, InvalidIdsDoNotChangeStoredWidths)
{
	ex_card_width::CState State;
	ASSERT_TRUE(State.Load("deck:left"));
	const char *apInvalidIds[] = {nullptr, "", "!deck:right", "deck:right;deck:left", "deck:right\n"};
	for(const char *pId : apInvalidIds)
		EXPECT_FALSE(State.SetFullWidth(pId, false));
	char aSerialized[32];
	ASSERT_TRUE(State.Serialize(aSerialized, sizeof(aSerialized)));
	EXPECT_STREQ(aSerialized, "deck:left");
}

namespace
{
	class CSettingsCardWidthConfig : public testing::Test
	{
		std::string m_PreviousWidths = g_Config.m_ExSettingsCardWidths;

	protected:
		void SetUp() override
		{
			g_Config.m_ExSettingsCardWidths[0] = '\0';
			ex_card_width::SyncFromConfig();
		}

		void TearDown() override
		{
			str_copy(g_Config.m_ExSettingsCardWidths, m_PreviousWidths.c_str());
			ex_card_width::SyncFromConfig();
		}
	};
}

TEST_F(CSettingsCardWidthConfig, ReadersShareSavedWidthWithoutChangingOrderOrCollapse)
{
	const std::string Order = g_Config.m_ExGlobalCardOrder;
	const std::string Collapsed = g_Config.m_ExSettingsCardCollapsed;
	ASSERT_TRUE(ex_card_width::SetFullWidth("ex:translate", true));
	EXPECT_TRUE(ex_card_width::CurrentState().IsFullWidth("ex:translate", false));
	EXPECT_TRUE(ex_card_width::IsFullWidth("ex:translate"));
	EXPECT_STREQ(g_Config.m_ExSettingsCardWidths, "ex:translate");
	ASSERT_TRUE(ex_card_width::SetFullWidth("ex:translate", false));
	EXPECT_FALSE(ex_card_width::IsFullWidth("ex:translate", true));
	EXPECT_STREQ(g_Config.m_ExSettingsCardWidths, "!ex:translate");
	EXPECT_STREQ(g_Config.m_ExGlobalCardOrder, Order.c_str());
	EXPECT_STREQ(g_Config.m_ExSettingsCardCollapsed, Collapsed.c_str());
}

TEST_F(CSettingsCardWidthConfig, ExternalConfigEditReplacesCachedWidths)
{
	ASSERT_TRUE(ex_card_width::SetFullWidth("deck:left", true));
	str_copy(g_Config.m_ExSettingsCardWidths, "!deck:left;deck:right");
	EXPECT_FALSE(ex_card_width::IsFullWidth("deck:left", true));
	EXPECT_TRUE(ex_card_width::IsFullWidth("deck:right", false));
	g_Config.m_ExSettingsCardWidths[0] = '\0';
	EXPECT_FALSE(ex_card_width::IsFullWidth("deck:right", false));
}

TEST_F(CSettingsCardWidthConfig, FullConfigRejectsMutationWithoutChangingSavedOrCachedWidths)
{
	const std::string FullId(sizeof(g_Config.m_ExSettingsCardWidths) - 1, 'a');
	str_copy(g_Config.m_ExSettingsCardWidths, FullId.c_str());
	ASSERT_TRUE(ex_card_width::IsFullWidth(FullId.c_str()));
	EXPECT_FALSE(ex_card_width::SetFullWidth("deck:right", true));
	EXPECT_FALSE(ex_card_width::IsFullWidth("deck:right"));
	EXPECT_TRUE(ex_card_width::IsFullWidth(FullId.c_str()));
	EXPECT_STREQ(g_Config.m_ExSettingsCardWidths, FullId.c_str());
	// 同一个 ID 从全宽改为半宽也会多占一个字符，不能发布未保存的状态。
	EXPECT_FALSE(ex_card_width::SetFullWidth(FullId.c_str(), false));
	EXPECT_TRUE(ex_card_width::IsFullWidth(FullId.c_str()));
	EXPECT_STREQ(g_Config.m_ExSettingsCardWidths, FullId.c_str());
}
