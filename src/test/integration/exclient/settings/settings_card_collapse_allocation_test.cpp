#include <base/str.h>

#include <engine/shared/config.h>

#include <game/client/ExUi/SettingsCardCollapseState.h>

#include <gtest/gtest.h>
#include <test/support/prediction_allocation_failure.h>

#include <array>
#include <cstdlib>
#include <limits>

namespace
{
	constexpr char OLD_ID[] = "deck:existing-card-with-a-long-stable-id";
	constexpr char NEW_ID[] = "deck:new-card-with-a-long-stable-id";
	constexpr char NEW_CONFIG[] = "deck:new-card-with-a-long-stable-id;!ex:coords";

	enum class EAction
	{
		SYNC,
		IMPORT,
		INSERT,
		EXPAND,
	};

	class SettingsCardCollapsePublication : public testing::Test
	{
		std::array<char, sizeof(g_Config.m_ExSettingsCardCollapsed)> m_aPrevious{};
		std::array<char, sizeof(g_Config.m_ExSidebarCardCollapsed)> m_aLegacy{};
		int m_Migrated = 0;

	protected:
		void SetUp() override
		{
			str_copy(m_aPrevious.data(), g_Config.m_ExSettingsCardCollapsed, m_aPrevious.size());
			str_copy(m_aLegacy.data(), g_Config.m_ExSidebarCardCollapsed, m_aLegacy.size());
			m_Migrated = g_Config.m_ExSettingsCardCollapseMigrated;
		}
		void TearDown() override
		{
			str_copy(g_Config.m_ExSettingsCardCollapsed, m_aPrevious.data());
			str_copy(g_Config.m_ExSidebarCardCollapsed, m_aLegacy.data());
			g_Config.m_ExSettingsCardCollapseMigrated = 1;
			ex_card_collapse::SyncFromConfig();
			g_Config.m_ExSettingsCardCollapseMigrated = m_Migrated;
		}
		const ex_card_collapse::CState &Prepare(EAction Action)
		{
			str_copy(g_Config.m_ExSettingsCardCollapsed, OLD_ID);
			g_Config.m_ExSidebarCardCollapsed[0] = '\0';
			g_Config.m_ExSettingsCardCollapseMigrated = 1;
			const auto &State = ex_card_collapse::CurrentState();
			if(Action == EAction::SYNC)
				str_copy(g_Config.m_ExSettingsCardCollapsed, NEW_CONFIG);
			else if(Action == EAction::IMPORT)
			{
				g_Config.m_ExSettingsCardCollapsed[0] = '\0';
				str_copy(g_Config.m_ExSidebarCardCollapsed, "chat_bubble:old;translate;voice");
				g_Config.m_ExSettingsCardCollapseMigrated = 0;
			}
			return State;
		}
		bool Invoke(EAction Action)
		{
			if(Action == EAction::SYNC)
				return ex_card_collapse::CurrentState().IsCollapsed(NEW_ID, false);
			if(Action == EAction::IMPORT)
				return ex_card_collapse::CurrentState().IsCollapsed("ex:translate", false);
			return ex_card_collapse::SetCollapsed(Action == EAction::INSERT ? NEW_ID : OLD_ID, Action == EAction::INSERT);
		}
		void ExpectPublished(EAction Action)
		{
			const auto &State = ex_card_collapse::CurrentState();
			EXPECT_EQ(State.IsCollapsed(OLD_ID, false), Action == EAction::INSERT);
			if(Action == EAction::SYNC)
			{
				EXPECT_TRUE(State.IsCollapsed(NEW_ID, false));
				EXPECT_FALSE(State.IsCollapsed("ex:coords", true));
				EXPECT_STREQ(g_Config.m_ExSettingsCardCollapsed, NEW_CONFIG);
			}
			else if(Action == EAction::IMPORT)
			{
				EXPECT_STREQ(g_Config.m_ExSettingsCardCollapsed, "ex:chat_bubble;ex:translate;ex:coords");
				EXPECT_EQ(g_Config.m_ExSettingsCardCollapseMigrated, 1);
			}
			else
				EXPECT_EQ(State.IsCollapsed(NEW_ID, false), Action == EAction::INSERT);
		}
		void ExpectEveryFailureAndRetry(EAction Action)
		{
			Prepare(Action);
			size_t Allocations = 0;
			bool Ready = false;
			{
				CPredictionAllocationFailure Count(std::numeric_limits<size_t>::max());
				Ready = Invoke(Action);
				Allocations = Count.Attempts();
			}
			ASSERT_TRUE(Ready);
			ASSERT_GT(Allocations, 0u);
			ExpectPublished(Action);
			for(size_t BeforeFailure = 0; BeforeFailure < Allocations; ++BeforeFailure)
			{
				SCOPED_TRACE(BeforeFailure);
				const auto &State = Prepare(Action);
				std::array<char, sizeof(g_Config.m_ExSettingsCardCollapsed)> aConfig{};
				str_copy(aConfig.data(), g_Config.m_ExSettingsCardCollapsed, aConfig.size());
				const int Migrated = g_Config.m_ExSettingsCardCollapseMigrated;
				bool Triggered = false;
				size_t Attempts = 0;
				{
					CPredictionAllocationFailure Failure(BeforeFailure);
					Ready = Invoke(Action);
					Triggered = Failure.Triggered();
					Attempts = Failure.Attempts();
				}
				EXPECT_TRUE(Triggered);
				EXPECT_FALSE(Ready);
				EXPECT_EQ(Attempts, BeforeFailure + 1);
				EXPECT_TRUE(State.IsCollapsed(OLD_ID, false));
				EXPECT_FALSE(State.IsCollapsed(NEW_ID, false));
				EXPECT_FALSE(State.IsCollapsed("ex:translate", false));
				EXPECT_STREQ(g_Config.m_ExSettingsCardCollapsed, aConfig.data());
				EXPECT_EQ(g_Config.m_ExSettingsCardCollapseMigrated, Migrated);
				if(Action == EAction::IMPORT)
					EXPECT_STREQ(g_Config.m_ExSidebarCardCollapsed, "chat_bubble:old;translate;voice");
				ASSERT_TRUE(Invoke(Action));
				ExpectPublished(Action);
			}
		}
	};
}

TEST_F(SettingsCardCollapsePublication, ConfigParsingFailureRetainsOldStateAndRetries)
{
	ExpectEveryFailureAndRetry(EAction::SYNC);
}

TEST_F(SettingsCardCollapsePublication, ExistingLegacyImportFailureRetainsConfigAndRetries)
{
	ExpectEveryFailureAndRetry(EAction::IMPORT);
}

TEST_F(SettingsCardCollapsePublication, NewCardFailureRetainsOldStateAndRetries)
{
	ExpectEveryFailureAndRetry(EAction::INSERT);
}

TEST_F(SettingsCardCollapsePublication, ExpansionFailureRetainsOldStateAndRetries)
{
	ExpectEveryFailureAndRetry(EAction::EXPAND);
}

TEST_F(SettingsCardCollapsePublication, FailedConfigSyncRejectsClickWithoutOverwritingExternalEdit)
{
	const auto &State = Prepare(EAction::SYNC);
	bool Changed = true, Triggered = false;
	{
		CPredictionAllocationFailure Failure;
		Changed = ex_card_collapse::SetCollapsed("ex:translate", true);
		Triggered = Failure.Triggered();
	}
	EXPECT_TRUE(Triggered);
	EXPECT_FALSE(Changed);
	EXPECT_STREQ(g_Config.m_ExSettingsCardCollapsed, NEW_CONFIG);
	EXPECT_TRUE(State.IsCollapsed(OLD_ID, false));
	EXPECT_FALSE(State.IsCollapsed("ex:translate", false));
	ASSERT_TRUE(ex_card_collapse::SetCollapsed("ex:translate", true));
	EXPECT_TRUE(State.IsCollapsed(NEW_ID, false));
	EXPECT_TRUE(State.IsCollapsed("ex:translate", false));
	EXPECT_FALSE(State.IsCollapsed(OLD_ID, false));
	EXPECT_FALSE(State.IsCollapsed("ex:coords", true));
}

TEST_F(SettingsCardCollapsePublication, CachedConfigAndLongIdentityCanBeReadWithoutAllocation)
{
	Prepare(EAction::INSERT);
	bool Collapsed = false, Triggered = false;
	size_t Attempts = 0;
	{
		CPredictionAllocationFailure Failure;
		Collapsed = ex_card_collapse::IsCollapsed(OLD_ID);
		Triggered = Failure.Triggered();
		Attempts = Failure.Attempts();
	}
	EXPECT_TRUE(Collapsed);
	EXPECT_FALSE(Triggered);
	EXPECT_EQ(Attempts, 0u);
}

TEST_F(SettingsCardCollapsePublication, FailedModuleSyncKeepsPageStateUntilRetry)
{
	constexpr auto TRANSLATE = static_cast<size_t>(ex_module::EExModuleId::Translate);
	constexpr auto COORDS = static_cast<size_t>(ex_module::EExModuleId::Coords);
	std::array<bool, ex_module::ExModuleCount> aPage{};
	str_copy(g_Config.m_ExSettingsCardCollapsed, "ex:coords");
	g_Config.m_ExSettingsCardCollapseMigrated = 1;
	ex_card_collapse::SyncExModules(aPage);
	ASSERT_TRUE(aPage[COORDS]);
	const auto PreviousPage = aPage;

	// 另一个页面已经载入过没有折叠项的配置。
	g_Config.m_ExSettingsCardCollapsed[0] = '\0';
	ex_card_collapse::SyncFromConfig();
	str_copy(g_Config.m_ExSettingsCardCollapsed, "ex:translate;!ex:coords");

	bool Triggered = false;
	{
		CPredictionAllocationFailure Failure;
		ex_card_collapse::SyncExModules(aPage);
		Triggered = Failure.Triggered();
	}
	ASSERT_TRUE(Triggered);
	EXPECT_EQ(aPage, PreviousPage);

	ex_card_collapse::SyncExModules(aPage);
	EXPECT_TRUE(aPage[TRANSLATE]);
	EXPECT_FALSE(aPage[COORDS]);
}

#if GTEST_HAS_DEATH_TEST
TEST(SettingsCardCollapseFirstLoadDeathTest, FailedLookupUsesDefaultWithoutAnotherAllocation)
{
	const auto PreviousStyle = GTEST_FLAG_GET(death_test_style);
	GTEST_FLAG_SET(death_test_style, "threadsafe");
	EXPECT_EXIT(
		{
			str_copy(g_Config.m_ExSettingsCardCollapsed, "!ex:translate");
			g_Config.m_ExSettingsCardCollapseMigrated = 1;
			{
				CPredictionAllocationFailure Failure;
				if(!ex_card_collapse::IsCollapsed("ex:translate", true))
					std::_Exit(1);
				if(!Failure.Triggered() || Failure.Attempts() != 1)
					std::_Exit(2);
			}
			if(ex_card_collapse::IsCollapsed("ex:translate", true))
				std::_Exit(3);
			std::_Exit(0);
		},
		::testing::ExitedWithCode(0), "");
	GTEST_FLAG_SET(death_test_style, PreviousStyle);
}
#endif
