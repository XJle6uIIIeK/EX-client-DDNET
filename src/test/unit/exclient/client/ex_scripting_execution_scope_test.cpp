#include <game/client/components/exclient/scripting/execution_scope.h>

#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <future>
#include <optional>
#include <stdexcept>

namespace
{
	using CScopes = std::array<std::optional<CExScriptExecutionScope>, CExScriptExecutionScope::MAX_DEPTH>;

	bool EnterAll(CScopes &aScopes)
	{
		for(auto &Scope : aScopes)
		{
			Scope.emplace();
			if(!Scope->Entered())
				return false;
		}
		return true;
	}
}

TEST(ExScriptingExecutionScope, AcceptsLastAvailableLevelAndRejectsTheNext)
{
	CScopes aScopes;
	ASSERT_TRUE(EnterAll(aScopes));
	EXPECT_FALSE(CExScriptExecutionScope::CanEnter());
	CExScriptExecutionScope Rejected;
	EXPECT_FALSE(Rejected.Entered());
}

TEST(ExScriptingExecutionScope, DestroyingRejectedScopeDoesNotReleaseAnActiveLevel)
{
	CScopes aScopes;
	ASSERT_TRUE(EnterAll(aScopes));
	{
		CExScriptExecutionScope Rejected;
		ASSERT_FALSE(Rejected.Entered());
	}
	EXPECT_FALSE(CExScriptExecutionScope::CanEnter());
}

TEST(ExScriptingExecutionScope, LeavingOneLevelAllowsExactlyOneReplacement)
{
	CScopes aScopes;
	ASSERT_TRUE(EnterAll(aScopes));
	aScopes.back().reset();
	EXPECT_TRUE(CExScriptExecutionScope::CanEnter());
	CExScriptExecutionScope Replacement;
	ASSERT_TRUE(Replacement.Entered());
	EXPECT_FALSE(CExScriptExecutionScope::CanEnter());
}

TEST(ExScriptingExecutionScope, ExceptionUnwindRestoresTheEntireBudget)
{
	const auto FailAtLimit = [] {
		CScopes aScopes;
		EXPECT_TRUE(EnterAll(aScopes));
		throw std::runtime_error("script failed");
	};
	EXPECT_THROW(FailAtLimit(), std::runtime_error);
	CScopes aNextCommand;
	EXPECT_TRUE(EnterAll(aNextCommand));
}

TEST(ExScriptingExecutionScope, SequentialCommandsDoNotAccumulateLevels)
{
	for(int Command = 0; Command < 3; ++Command)
	{
		CScopes aScopes;
		ASSERT_TRUE(EnterAll(aScopes)) << Command;
		EXPECT_FALSE(CExScriptExecutionScope::CanEnter());
	}
	EXPECT_TRUE(CExScriptExecutionScope::CanEnter());
}

TEST(ExScriptingExecutionScope, IndependentThreadsHaveIndependentBudgets)
{
	CScopes aScopes;
	ASSERT_TRUE(EnterAll(aScopes));
	auto OtherThread = std::async(std::launch::async, [] {
		CScopes aOtherScopes;
		return EnterAll(aOtherScopes) && !CExScriptExecutionScope::CanEnter();
	});
	ASSERT_EQ(OtherThread.wait_for(std::chrono::seconds(5)), std::future_status::ready);
	EXPECT_TRUE(OtherThread.get());
	EXPECT_FALSE(CExScriptExecutionScope::CanEnter());
}
