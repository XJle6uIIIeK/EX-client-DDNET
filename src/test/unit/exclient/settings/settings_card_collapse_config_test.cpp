#include <base/str.h>

#include <engine/shared/config.h>

#include <game/client/ExUi/SettingsCardCollapseState.h>

#include <gtest/gtest.h>

#include <string>

namespace
{
	class CSettingsCardCollapseConfig : public testing::Test
	{
		std::string m_States = g_Config.m_ExSettingsCardCollapsed;
		std::string m_Legacy = g_Config.m_ExSidebarCardCollapsed;
		int m_Migrated = g_Config.m_ExSettingsCardCollapseMigrated;

	protected:
		void SetUp() override
		{
			g_Config.m_ExSettingsCardCollapsed[0] = '\0';
			g_Config.m_ExSidebarCardCollapsed[0] = '\0';
			g_Config.m_ExSettingsCardCollapseMigrated = 0;
		}

		void TearDown() override
		{
			str_copy(g_Config.m_ExSettingsCardCollapsed, m_States.c_str());
			str_copy(g_Config.m_ExSidebarCardCollapsed, m_Legacy.c_str());
			g_Config.m_ExSettingsCardCollapseMigrated = 1;
			ex_card_collapse::SyncFromConfig();
			g_Config.m_ExSettingsCardCollapseMigrated = m_Migrated;
		}
	};

	TEST_F(CSettingsCardCollapseConfig, LegacyStateIsImportedOnlyOnce)
	{
		str_copy(g_Config.m_ExSidebarCardCollapsed, "translate;coords");
		EXPECT_TRUE(ex_card_collapse::IsCollapsed("ex:translate"));
		EXPECT_TRUE(ex_card_collapse::IsCollapsed("ex:coords"));
		EXPECT_EQ(g_Config.m_ExSettingsCardCollapseMigrated, 1);
		ASSERT_TRUE(ex_card_collapse::SetCollapsed("ex:translate", false));
		g_Config.m_ExSettingsCardCollapsed[0] = '\0';
		ex_card_collapse::SyncFromConfig();
		EXPECT_FALSE(ex_card_collapse::IsCollapsed("ex:translate"));
		EXPECT_FALSE(ex_card_collapse::IsCollapsed("ex:coords"));
	}

	TEST_F(CSettingsCardCollapseConfig, ExPageAndSearchUseTheSameSavedState)
	{
		std::array<bool, ex_module::ExModuleCount> Page{};
		std::array<bool, ex_module::ExModuleCount> Search{};
		ASSERT_TRUE(ex_card_collapse::SetExModuleCollapsed(ex_module::EExModuleId::Translate, true));
		ex_card_collapse::SyncExModules(Page);
		ex_card_collapse::SyncExModules(Search);
		EXPECT_TRUE(Page[(int)ex_module::EExModuleId::Translate]);
		EXPECT_TRUE(Search[(int)ex_module::EExModuleId::Translate]);
		ASSERT_TRUE(ex_card_collapse::SetCollapsed("ex:translate", false));
		ex_card_collapse::SyncExModules(Page);
		EXPECT_FALSE(Page[(int)ex_module::EExModuleId::Translate]);
	}

	TEST_F(CSettingsCardCollapseConfig, ExternalConfigEditReplacesCachedState)
	{
		ASSERT_TRUE(ex_card_collapse::SetCollapsed("deck:controls-movement", true));
		str_copy(g_Config.m_ExSettingsCardCollapsed, "!deck:controls-movement;deck:graphics-icons");
		EXPECT_FALSE(ex_card_collapse::IsCollapsed("deck:controls-movement"));
		EXPECT_TRUE(ex_card_collapse::IsCollapsed("deck:graphics-icons"));
	}

	TEST_F(CSettingsCardCollapseConfig, FullConfigRejectsMutationWithoutLosingState)
	{
		const std::string FullId(sizeof(g_Config.m_ExSettingsCardCollapsed) - 1, 'a');
		str_copy(g_Config.m_ExSettingsCardCollapsed, FullId.c_str());
		g_Config.m_ExSettingsCardCollapseMigrated = 1;
		EXPECT_FALSE(ex_card_collapse::SetCollapsed("ex:coords", true));
		EXPECT_STREQ(g_Config.m_ExSettingsCardCollapsed, FullId.c_str());
		EXPECT_TRUE(ex_card_collapse::IsCollapsed(FullId.c_str()));
		EXPECT_FALSE(ex_card_collapse::IsCollapsed("ex:coords"));
	}
}
