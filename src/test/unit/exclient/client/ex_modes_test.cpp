#include <engine/console.h>
#include <engine/kernel.h>
#include <engine/shared/config.h>
#include <engine/shared/json.h>
#include <engine/storage.h>

#include <generated/protocol.h>

#include <game/client/components/emoticon.h>
#include <game/client/components/exclient/emoticon_commands.h>
#include <game/client/components/exclient/modes.h>
#include <game/client/components/exclient/route_start_index.h>
#include <game/client/components/exclient/statistics_ring_geometry.h>

#include <gtest/gtest.h>
#include <test/test.h>

#include <cstdint>
#include <cstdlib>
#include <limits>
#include <string>
#include <vector>

TEST(ExLocalSkinSource, DdnetAndAxiomKeepTeeMenuOverride)
{
	EXPECT_FALSE(ShouldUseServerControlledLocalSkin("DDRaceNetwork", "", "", ""));
	EXPECT_FALSE(ShouldUseServerControlledLocalSkin("ddnet", "", "", ""));
	EXPECT_FALSE(ShouldUseServerControlledLocalSkin("", "DDNet", "", ""));
	EXPECT_FALSE(ShouldUseServerControlledLocalSkin("Gores", "Gores", "axiom-cn", ""));
	EXPECT_FALSE(ShouldUseServerControlledLocalSkin("Gores", "Gores", "", "Axiom"));
}

TEST(ExLocalSkinSource, OtherServersUseServerControlledSkin)
{
	EXPECT_TRUE(ShouldUseServerControlledLocalSkin("InfClass", "InfClass", "", ""));
	EXPECT_TRUE(ShouldUseServerControlledLocalSkin("MMO", "MMO", "", ""));
	EXPECT_TRUE(ShouldUseServerControlledLocalSkin("Gores", "Gores", "kog", "KoG"));
	EXPECT_TRUE(ShouldUseServerControlledLocalSkin(nullptr, nullptr, nullptr, nullptr));
}

TEST(ExServerSkinProtocol, SixupConnectionWithoutServerPartsUsesNoSkinDisposition)
{
	// 0.7 连接：服务器白名单要求使用服务器皮肤，但本地客户端尚未收到部件下发。
	EXPECT_EQ(ResolveServerSkinProtocol(true, true, false), EServerSkinProtocol::NONE);
}

TEST(ExServerSkinProtocol, SixupConnectionWithServerPartsUsesSevenParts)
{
	EXPECT_EQ(ResolveServerSkinProtocol(true, true, true), EServerSkinProtocol::SEVEN);
}

TEST(ExServerSkinProtocol, SixupConnectionIgnoringServerPartsUsesNoSkinDisposition)
{
	// 0.7 连接但服务器在白名单内（例如 axiom），不使用服务器端皮肤部件。
	EXPECT_EQ(ResolveServerSkinProtocol(true, false, true), EServerSkinProtocol::NONE);
}

TEST(ExServerSkinProtocol, SixConnectionAlwaysUsesSixPartsRegardlessOfServerWhitelist)
{
	// 回归防护：0.6 连接即使服务器不在白名单内，也只能使用六部位皮肤。
	// 此前该组合会错误地走到 0.7 皮肤路径，把 0.6 服务器渲染成 0.7 默认皮肤。
	EXPECT_EQ(ResolveServerSkinProtocol(false, true, false), EServerSkinProtocol::SIX);
	EXPECT_EQ(ResolveServerSkinProtocol(false, true, true), EServerSkinProtocol::SIX);
	EXPECT_EQ(ResolveServerSkinProtocol(false, false, false), EServerSkinProtocol::SIX);
	EXPECT_EQ(ResolveServerSkinProtocol(false, false, true), EServerSkinProtocol::SIX);
}

TEST(ExStatisticsModeDisplay, UsesAxiomCompletedMapsAndPlaytimeForAxiomGores)
{
	const SExStatisticsModeDisplay Display = ResolveExStatisticsModeDisplay(0, 1054, true, true, 347, 7200, false, -1);
	EXPECT_EQ(Display.m_Maps, 347);
	EXPECT_EQ(Display.m_PlaytimeSeconds, 7200);
}

TEST(ExStatisticsModeDisplay, ShowsAxiomGoresWhenRemoteResultExistsWithoutLocalHistory)
{
	EXPECT_TRUE(ExStatisticsShouldShowAxiomGores(false, false, true));
	EXPECT_TRUE(ExStatisticsShouldShowAxiomGores(true, false, false));
	EXPECT_TRUE(ExStatisticsShouldShowAxiomGores(false, true, false));
	EXPECT_FALSE(ExStatisticsShouldShowAxiomGores(false, false, false));
}

TEST(ExStatisticsModeDisplay, KeepsLocalValuesWhileAxiomDataIsLoading)
{
	const SExStatisticsModeDisplay Display = ResolveExStatisticsModeDisplay(3, 1054, true, false, 347, 7200, false, -1);
	EXPECT_EQ(Display.m_Maps, 3);
	EXPECT_EQ(Display.m_PlaytimeSeconds, 1054);
}

TEST(ExStatisticsModeDisplay, UsesDdnetFinishesWithoutReplacingLocalPlaytime)
{
	const SExStatisticsModeDisplay Display = ResolveExStatisticsModeDisplay(0, 701, false, false, 0, 0, true, 2154);
	EXPECT_EQ(Display.m_Maps, 2154);
	EXPECT_EQ(Display.m_PlaytimeSeconds, 701);
}

TEST(ExStatisticsModeDisplay, UsesOfficialDdnetPlaytimeWhenAvailable)
{
	// 官方 DDNet 统计给出 2848 小时生涯时长时，该行应显示官方时长而非本机记录的 701 秒。
	const SExStatisticsModeDisplay Display = ResolveExStatisticsModeDisplay(0, 701, false, false, 0, 0, true, 2154, 2848);
	EXPECT_EQ(Display.m_Maps, 2154);
	EXPECT_EQ(Display.m_PlaytimeSeconds, 2848 * 3600);
}

TEST(ExStatisticsModeDisplay, FallsBackToLocalPlaytimeWhenDdnetHoursMissing)
{
	// 官方时长缺失（-1）时不能把本地时长清零或改成 0。
	const SExStatisticsModeDisplay Display = ResolveExStatisticsModeDisplay(0, 701, false, false, 0, 0, true, 2154, -1);
	EXPECT_EQ(Display.m_PlaytimeSeconds, 701);
}

TEST(ExStatisticsModeDisplay, DoesNotApplyDdnetHoursToNonDdnetMode)
{
	// 时序数据只属于 DDNet 行，不能泄露到 Axiom/其他模式的时长上。
	const SExStatisticsModeDisplay Display = ResolveExStatisticsModeDisplay(9, 123, false, false, 0, 0, false, -1, 2848);
	EXPECT_EQ(Display.m_Maps, 9);
	EXPECT_EQ(Display.m_PlaytimeSeconds, 123);
}

namespace
{
	struct SExTestModeStats
	{
		std::string m_GameMode;
		std::string m_CommunityId;
		bool m_IsAxiom = false;
		int m_Maps = 0;
		int64_t m_Score = 0;
		int64_t m_PlaytimeSeconds = 0;
	};
} // namespace

TEST(ExStatisticsChart, FallsBackToPlaytimeWhenNoModeHasFinishedMaps)
{
	EXPECT_EQ(ExStatisticsChartWeight(0, 1054, false), 1054);
	EXPECT_EQ(ExStatisticsChartWeight(0, 701, false), 701);
	EXPECT_EQ(ExStatisticsChartWeight(347, 7200, true), 347);
}

TEST(ExStatisticsModeCollapseWithAuthority, KeepsDdStatsPlaytimeInsteadOfAddingLocalVariants)
{
	// 回归：DDStats 以 community_id="ddstats" 追加 DDraceNetwork，随后按模式折叠时
	// 不能把本地分社区累计时长叠到权威值上（实测虚增 30197 秒 / 8.4 小时）。
	// IsStatsDDraceMode 只匹配主模式，TestDDraceNetwork 不参与折叠，保持独立条目。
	std::vector<SExTestModeStats> vStats;
	vStats.push_back({"DDraceNetwork", "ddnet", false, 2, 100, 28657});
	vStats.push_back({"DDraceNetwork", "none", false, 0, 0, 1542});
	vStats.push_back({"TestDDraceNetwork", "ntcn", false, 0, 0, 298});
	vStats.push_back({"DDraceNetwork", "ddstats", false, 0, 0, 10509725});

	const auto IsDDrace = [](const SExTestModeStats &Stats) {
		return Stats.m_GameMode == "DDraceNetwork" || Stats.m_GameMode == "DDNet";
	};
	const auto IsAuthority = [](const SExTestModeStats &Stats) {
		return Stats.m_CommunityId == "ddstats";
	};

	EXPECT_TRUE(ExCollapseModeEntriesWithAuthority(vStats, IsDDrace, IsAuthority));
	ASSERT_EQ(vStats.size(), 2u);
	// 主模式行只保留 DDStats 权威值，本地分社区累计全部丢弃。
	EXPECT_EQ(vStats[0].m_GameMode, "DDraceNetwork");
	EXPECT_EQ(vStats[0].m_PlaytimeSeconds, 10509725);
	EXPECT_EQ(vStats[0].m_Maps, 0);
	EXPECT_EQ(vStats[0].m_Score, 0);
	EXPECT_EQ(vStats[0].m_CommunityId, "ddstats");
	// Test 变体不匹配主模式谓词，原样保留。
	EXPECT_EQ(vStats[1].m_GameMode, "TestDDraceNetwork");
	EXPECT_EQ(vStats[1].m_PlaytimeSeconds, 298);
}

TEST(ExStatisticsModeCollapseWithAuthority, CarriesAuthorityCommunityIdSoRemoteTotalStillCounts)
{
	// 回归：折叠后来源社区必须跟随权威方。顶部「游玩时间」的
	// IsRemoteDdStatsMode 只认 community_id=="ddstats"，若折叠结果保留首条
	// 的本地社区，官方 DDNet 小时缺失时这一行会被漏算。
	std::vector<SExTestModeStats> vStats;
	vStats.push_back({"DDraceNetwork", "ddnet", false, 2, 100, 28657});
	vStats.push_back({"DDraceNetwork", "ddstats", false, 0, 0, 10509725});

	EXPECT_TRUE(ExCollapseModeEntriesWithAuthority(vStats, [](const SExTestModeStats &Stats) { return Stats.m_GameMode == "DDraceNetwork"; }, [](const SExTestModeStats &Stats) { return Stats.m_CommunityId == "ddstats"; }));
	ASSERT_EQ(vStats.size(), 1u);
	EXPECT_EQ(vStats[0].m_CommunityId, "ddstats");
	EXPECT_EQ(vStats[0].m_PlaytimeSeconds, 10509725);
	EXPECT_EQ(vStats[0].m_Maps, 0);
	EXPECT_EQ(vStats[0].m_Score, 0);
}

TEST(ExStatisticsModeCollapseWithAuthority, KeepsAxiomGoresWhenLocalAxiomIdentityEntryComesFirst)
{
	// 回归：本地 Gores 条目带 Axiom 身份且排在远程条目之前时，
	// 权威值不能被本地累计值覆盖。
	std::vector<SExTestModeStats> vStats;
	vStats.push_back({"Gores", "axiom", true, 0, 0, 4593});
	vStats.push_back({"Gores", "none", false, 0, 0, 390});
	vStats.push_back({"Gores", "ddstats", false, 0, 0, 1241935});

	const auto IsGores = [](const SExTestModeStats &Stats) {
		return Stats.m_GameMode == "Gores";
	};
	const auto IsAuthority = [](const SExTestModeStats &Stats) {
		return Stats.m_CommunityId == "ddstats";
	};

	EXPECT_TRUE(ExCollapseModeEntriesWithAuthority(vStats, IsGores, IsAuthority));
	ASSERT_EQ(vStats.size(), 1u);
	EXPECT_EQ(vStats[0].m_PlaytimeSeconds, 1241935);
	EXPECT_EQ(vStats[0].m_Maps, 0);
	EXPECT_EQ(vStats[0].m_Score, 0);
}

TEST(ExStatisticsModeCollapseWithAuthority, AccumulatesLocalEntriesWhenNoAuthorityPresent)
{
	// 没有远程权威时必须沿用累加语义，否则本地统计会凭空变小。
	std::vector<SExTestModeStats> vStats;
	vStats.push_back({"DDraceNetwork", "ddnet", false, 2000, 15000, 100 * 3600});
	vStats.push_back({"DDraceNetwork", "none", false, 56, 719, 5 * 3600});

	const auto IsDDrace = [](const SExTestModeStats &Stats) {
		return Stats.m_GameMode == "DDraceNetwork";
	};

	EXPECT_TRUE(ExCollapseModeEntriesWithAuthority(vStats, IsDDrace, [](const SExTestModeStats &Stats) { return Stats.m_CommunityId == "ddstats"; }));
	ASSERT_EQ(vStats.size(), 1u);
	EXPECT_EQ(vStats[0].m_Maps, 2056);
	EXPECT_EQ(vStats[0].m_Score, 15719);
	EXPECT_EQ(vStats[0].m_PlaytimeSeconds, 105 * 3600);
}

TEST(ExStatisticsModeCollapseWithAuthority, SaturatesAccumulatedValuesAtTypeLimits)
{
	// 无权威来源时仍走饱和累加，溢出必须夹到类型上限而不是回绕成负数。
	std::vector<SExTestModeStats> vStats;
	vStats.push_back({"DDraceNetwork", "ddnet", false, std::numeric_limits<int>::max(), 0, 0});
	vStats.push_back({"DDraceNetwork", "none", false, 5, 0, 0});

	EXPECT_TRUE(ExCollapseModeEntriesWithAuthority(vStats, [](const SExTestModeStats &Stats) { return Stats.m_GameMode == "DDraceNetwork"; }, [](const SExTestModeStats &Stats) { return Stats.m_CommunityId == "ddstats"; }));
	ASSERT_EQ(vStats.size(), 1u);
	EXPECT_EQ(vStats[0].m_Maps, std::numeric_limits<int>::max());
}

TEST(ExStatisticsModeCollapseWithAuthority, AuthorityEntryFirstKeepsLaterLocalEntriesOut)
{
	// 权威条目排在第一位时，后续本地条目同样不能污染它。
	std::vector<SExTestModeStats> vStats;
	vStats.push_back({"DDraceNetwork", "ddstats", false, 0, 0, 10509725});
	vStats.push_back({"DDraceNetwork", "ddnet", false, 2, 100, 28657});
	vStats.push_back({"DDraceNetwork", "none", false, 0, 0, 1542});

	EXPECT_TRUE(ExCollapseModeEntriesWithAuthority(vStats, [](const SExTestModeStats &Stats) { return Stats.m_GameMode == "DDraceNetwork"; }, [](const SExTestModeStats &Stats) { return Stats.m_CommunityId == "ddstats"; }));
	ASSERT_EQ(vStats.size(), 1u);
	EXPECT_EQ(vStats[0].m_PlaytimeSeconds, 10509725);
	EXPECT_EQ(vStats[0].m_Maps, 0);
}

TEST(ExStatisticsModeCollapseWithAuthority, SingleEntryStaysUnchanged)
{
	// 只有一条时不应有任何变化，也不能误报发生折叠。
	std::vector<SExTestModeStats> vStats;
	vStats.push_back({"DDraceNetwork", "ddstats", false, 3, 900, 10509725});

	EXPECT_FALSE(ExCollapseModeEntriesWithAuthority(vStats, [](const SExTestModeStats &Stats) { return Stats.m_GameMode == "DDraceNetwork"; }, [](const SExTestModeStats &Stats) { return Stats.m_CommunityId == "ddstats"; }));
	ASSERT_EQ(vStats.size(), 1u);
	EXPECT_EQ(vStats[0].m_PlaytimeSeconds, 10509725);
	EXPECT_EQ(vStats[0].m_Maps, 3);
	EXPECT_EQ(vStats[0].m_Score, 900);
}

TEST(LocalSkinSource, DemoPlaybackUsesRecordedSnapshotForEitherLocalConnection)
{
	constexpr int MainClientId = 7;
	constexpr int DummyClientId = 19;

	EXPECT_EQ(ResolveLocalSkinConfigIndex(true, MainClientId, MainClientId, DummyClientId), -1);
	EXPECT_EQ(ResolveLocalSkinConfigIndex(true, DummyClientId, MainClientId, DummyClientId), -1);
}

TEST(LocalSkinSource, OnlinePlayUsesMatchingLocalConfiguration)
{
	constexpr int MainClientId = 7;
	constexpr int DummyClientId = 19;

	EXPECT_EQ(ResolveLocalSkinConfigIndex(false, MainClientId, MainClientId, DummyClientId), 0);
	EXPECT_EQ(ResolveLocalSkinConfigIndex(false, DummyClientId, MainClientId, DummyClientId), 1);
	EXPECT_EQ(ResolveLocalSkinConfigIndex(false, 23, MainClientId, DummyClientId), -1);
	EXPECT_EQ(ResolveLocalSkinConfigIndex(false, -1, -1, -1), -1);
}

TEST(ExFastInput, DisabledInputHasNoOffset)
{
	SExFastInputSettings Settings;
	Settings.m_FastAmountMs = 40;
	EXPECT_FLOAT_EQ(ExEffectiveFastInputOffsetTicks(Settings), 0.0f);
}

TEST(ExFastInput, FastAmountSetsOffsetAndPredictionTicks)
{
	SExFastInputSettings Settings;
	Settings.m_Enabled = true;
	Settings.m_FastAmountMs = 25;
	EXPECT_FLOAT_EQ(ExEffectiveFastInputOffsetTicks(Settings), 1.25f);
	EXPECT_EQ(ExFastInputPredictionTicks(ExEffectiveFastInputOffsetTicks(Settings)), 2);
	EXPECT_EQ(ExFastInputPredictionTicks(0.0f), 0);
}

TEST(ExFastInput, AppliesOffsetWithoutNegativeIntra)
{
	int Tick = 100;
	float Intra = 0.20f;
	ExApplyFastInputOffset(1.25f, Tick, Intra);
	EXPECT_EQ(Tick, 101);
	EXPECT_FLOAT_EQ(Intra, 0.45f);
}

TEST(ExFastInput, OthersRequiresEnabledInputAndToggle)
{
	EXPECT_FALSE(ExEffectiveFastInputOthers(false, true));
	EXPECT_TRUE(ExEffectiveFastInputOthers(true, true));
	EXPECT_FALSE(ExEffectiveFastInputOthers(true, false));
}

TEST(ExFastInput, MarginUsesLargestFastInputContribution)
{
	SExFastInputSettings Settings;
	Settings.m_Enabled = true;
	Settings.m_BasePredictionMarginMs = 10;
	Settings.m_FastAmountMs = 40;
	EXPECT_EQ(ExFastInputBasePredictionMarginMs(Settings), 40);
	Settings.m_Enabled = false;
	EXPECT_EQ(ExFastInputBasePredictionMarginMs(Settings), 10);
}

TEST(ExFastInput, AutoPredictionMarginKeepsStableBase)
{
	EXPECT_EQ(ExComputeAutoPredictionMargin(10, 0.0f, 10.0f, 10.0f, 0.0f, false), 10);
}

TEST(ExFastInput, AutoPredictionMarginAddsLatencyJitterAndConnectionProtection)
{
	EXPECT_EQ(ExComputeAutoPredictionMargin(10, 70.0f, 10.0f, 10.0f, 0.0f, false), 20);
	EXPECT_EQ(ExComputeAutoPredictionMargin(10, 0.0f, 10.0f, 10.0f, 14.0f, false), 19);
	EXPECT_EQ(ExComputeAutoPredictionMargin(10, 0.0f, 10.0f, 10.0f, 0.0f, true), 20);
}

TEST(ExFastInput, AutoPredictionMarginClampsToSupportedRange)
{
	EXPECT_EQ(ExComputeAutoPredictionMargin(0, 0.0f, 0.0f, 0.0f, 0.0f, false), 1);
	EXPECT_EQ(ExComputeAutoPredictionMargin(500, 0.0f, 0.0f, 0.0f, 0.0f, false), 300);
}

TEST(ExNameplateHookStrongWeak, ScopeFiltersExpectedPlayers)
{
	EXPECT_TRUE(ShouldShowExHookStrongWeakScope(EX_HOOK_STRONG_WEAK_SCOPE_SELF, true, false, false));
	EXPECT_FALSE(ShouldShowExHookStrongWeakScope(EX_HOOK_STRONG_WEAK_SCOPE_SELF, false, true, false));

	EXPECT_FALSE(ShouldShowExHookStrongWeakScope(EX_HOOK_STRONG_WEAK_SCOPE_OTHERS, true, false, false));
	EXPECT_TRUE(ShouldShowExHookStrongWeakScope(EX_HOOK_STRONG_WEAK_SCOPE_OTHERS, false, true, false));
	EXPECT_TRUE(ShouldShowExHookStrongWeakScope(EX_HOOK_STRONG_WEAK_SCOPE_OTHERS, false, false, true));

	EXPECT_TRUE(ShouldShowExHookStrongWeakScope(EX_HOOK_STRONG_WEAK_SCOPE_STRONG, false, true, false));
	EXPECT_FALSE(ShouldShowExHookStrongWeakScope(EX_HOOK_STRONG_WEAK_SCOPE_STRONG, false, false, true));

	EXPECT_FALSE(ShouldShowExHookStrongWeakScope(EX_HOOK_STRONG_WEAK_SCOPE_WEAK, false, true, false));
	EXPECT_TRUE(ShouldShowExHookStrongWeakScope(EX_HOOK_STRONG_WEAK_SCOPE_WEAK, false, false, true));

	EXPECT_TRUE(ShouldShowExHookStrongWeakScope(EX_HOOK_STRONG_WEAK_SCOPE_ALL, true, false, false));
	EXPECT_TRUE(ShouldShowExHookStrongWeakScope(EX_HOOK_STRONG_WEAK_SCOPE_ALL, false, true, false));
	EXPECT_FALSE(ShouldShowExHookStrongWeakScope(99, false, true, false));
}

TEST(ExPausedSpectatorFade, OnlyFadesSpectatorTeeInWater)
{
	constexpr float BaseAlpha = 0.8f;
	EXPECT_FLOAT_EQ(ResolveExPausedSpectatorAlpha(true, 40, true, true, BaseAlpha), 0.32f);
	EXPECT_FLOAT_EQ(ResolveExPausedSpectatorAlpha(true, 40, false, true, BaseAlpha), BaseAlpha);
	EXPECT_FLOAT_EQ(ResolveExPausedSpectatorAlpha(true, 40, true, false, BaseAlpha), BaseAlpha);
	EXPECT_FLOAT_EQ(ResolveExPausedSpectatorAlpha(true, 40, false, false, BaseAlpha), BaseAlpha);
}

TEST(ExPausedSpectatorFade, DisabledOrFullOpacityKeepsBaseAlpha)
{
	constexpr float BaseAlpha = 0.4f;
	EXPECT_FLOAT_EQ(ResolveExPausedSpectatorAlpha(false, 0, true, true, BaseAlpha), BaseAlpha);
	EXPECT_FLOAT_EQ(ResolveExPausedSpectatorAlpha(true, 100, true, true, BaseAlpha), BaseAlpha);
}

TEST(ExPausedSpectatorFade, ZeroOpacityHidesAndOutOfRangeValuesClamp)
{
	EXPECT_FLOAT_EQ(ResolveExPausedSpectatorAlpha(true, 0, true, true, 1.0f), 0.0f);
	EXPECT_FLOAT_EQ(ResolveExPausedSpectatorAlpha(true, -20, true, true, 1.0f), 0.0f);
	EXPECT_FLOAT_EQ(ResolveExPausedSpectatorAlpha(true, 250, true, true, 1.0f), 1.0f);
}

TEST(ExNameplateNameScope, OwnCharactersRespectCurrentAndLocalScopes)
{
	// 当前：只有当前操控角色显示自己的昵称（= 旧 cl_nameplates_own 行为）。
	EXPECT_TRUE(ShouldShowExNameplateName(EX_NAMEPLATE_SHOW_SCOPE_CURRENT, true, true));
	// 当前：分身（本机但非当前角色）不显示。
	EXPECT_FALSE(ShouldShowExNameplateName(EX_NAMEPLATE_SHOW_SCOPE_CURRENT, false, true));
	// 当前 + 本地：主号与分身都显示。
	EXPECT_TRUE(ShouldShowExNameplateName(EX_NAMEPLATE_SHOW_SCOPE_LOCAL, false, true));
	// 本地 + 他人：当前操控角色不算在内。
	EXPECT_FALSE(ShouldShowExNameplateName(EX_NAMEPLATE_SHOW_SCOPE_OTHERS_LOCAL, true, true));
	// 他人：只看别人，本机角色一律不显示。
	EXPECT_FALSE(ShouldShowExNameplateName(EX_NAMEPLATE_SHOW_SCOPE_OTHERS, true, true));
	EXPECT_FALSE(ShouldShowExNameplateName(EX_NAMEPLATE_SHOW_SCOPE_OTHERS, false, true));
}

TEST(ExNameplateNameScope, OtherPlayersRespectOthersAndAllScopes)
{
	// 他人：任何非本机玩家都显示（= 旧 cl_nameplates 行为）。
	EXPECT_TRUE(ShouldShowExNameplateName(EX_NAMEPLATE_SHOW_SCOPE_OTHERS, false, false));
	// 本地 + 他人：非本机玩家同样显示。
	EXPECT_TRUE(ShouldShowExNameplateName(EX_NAMEPLATE_SHOW_SCOPE_OTHERS_LOCAL, false, false));
	// 全体：三类玩家全显示。
	EXPECT_TRUE(ShouldShowExNameplateName(EX_NAMEPLATE_SHOW_SCOPE_ALL, false, false));
	// 只覆盖本机角色的档位不能显示别人。
	EXPECT_FALSE(ShouldShowExNameplateName(EX_NAMEPLATE_SHOW_SCOPE_CURRENT, false, false));
	EXPECT_FALSE(ShouldShowExNameplateName(EX_NAMEPLATE_SHOW_SCOPE_LOCAL, false, false));
	// 关：谁都不显示；越界档位按关闭处理。
	EXPECT_FALSE(ShouldShowExNameplateName(EX_NAMEPLATE_SHOW_SCOPE_OFF, true, true));
	EXPECT_FALSE(ShouldShowExNameplateName(EX_NAMEPLATE_SHOW_SCOPE_OFF, false, false));
	EXPECT_FALSE(ShouldShowExNameplateName(99, true, true));
	EXPECT_FALSE(ShouldShowExNameplateName(99, false, false));
}

TEST(ExNameplateShowScopeMigration, LegacyFlagPairsMapToEquivalentScope)
{
	// 旧四态各自映射到语义等价的档位，升级后玩家看到的仍是原来那批人。
	EXPECT_EQ(ExNameplateShowScopeFromLegacyFlags(true, true), EX_NAMEPLATE_SHOW_SCOPE_ALL);
	EXPECT_EQ(ExNameplateShowScopeFromLegacyFlags(false, true), EX_NAMEPLATE_SHOW_SCOPE_LOCAL);
	EXPECT_EQ(ExNameplateShowScopeFromLegacyFlags(true, false), EX_NAMEPLATE_SHOW_SCOPE_OTHERS);
	EXPECT_EQ(ExNameplateShowScopeFromLegacyFlags(false, false), EX_NAMEPLATE_SHOW_SCOPE_OFF);
}

TEST(ExNameplateShowScopeMigration, MigratedScopeKeepsTheSameVisiblePlayers)
{
	// 迁移的原意是「档位换了、可见玩家不变」。旧模型只有两类（本机 / 其他），
	// 新模型把本机拆成当前操控与分身，所以对三类玩家两两核对。
	struct SCase
	{
		bool m_ShowOthers;
		bool m_ShowOwn;
		const char *m_pName;
	};
	const SCase aCases[] = {
		{true, true, "both"},
		{true, false, "others only"},
		{false, true, "own only"},
		{false, false, "neither"},
	};
	const bool aCurrentChar[] = {true, false};
	const bool aLocalClient[] = {true, false};

	for(const SCase &Case : aCases)
	{
		const int Scope = ExNameplateShowScopeFromLegacyFlags(Case.m_ShowOthers, Case.m_ShowOwn);
		for(const bool CurrentChar : aCurrentChar)
		{
			for(const bool LocalClient : aLocalClient)
			{
				// 当前操控角色必然是本机客户端（IsCurrentChar ⟹ IsLocalClient），
				// 这一组合在生产路径不可达：新函数先判 IsCurrentChar，与旧两开关模型
				// 只在这个不可达组合上分歧，故不纳入等价性核对。
				if(CurrentChar && !LocalClient)
					continue;
				// 旧语义：本机角色（当前操控与分身都算）看 cl_nameplates_own，其他人看 cl_nameplates。
				const bool LegacyVisible = LocalClient ? Case.m_ShowOwn : Case.m_ShowOthers;
				const bool MigratedVisible = ShouldShowExNameplateName(Scope, CurrentChar, LocalClient);
				EXPECT_EQ(MigratedVisible, LegacyVisible)
					<< "case=" << Case.m_pName << " CurrentChar=" << CurrentChar << " LocalClient=" << LocalClient;
			}
		}
	}
}

TEST(ExNameplateTextEffects, PlayingScopeSupportsSelfOthersFriendsAndAll)
{
	EXPECT_TRUE(ShouldUseExNameplateTextEffects(EX_NAMEPLATE_TEXT_PLAYING_SCOPE_SELF, EX_NAMEPLATE_TEXT_SPECTATE_SCOPE_OFF, EX_NAMEPLATE_TEXT_DEMO_MODE_OFF, -1, false, false, true, false, false, 0));
	EXPECT_FALSE(ShouldUseExNameplateTextEffects(EX_NAMEPLATE_TEXT_PLAYING_SCOPE_SELF, EX_NAMEPLATE_TEXT_SPECTATE_SCOPE_OFF, EX_NAMEPLATE_TEXT_DEMO_MODE_OFF, -1, false, false, false, true, false, 1));

	EXPECT_TRUE(ShouldUseExNameplateTextEffects(EX_NAMEPLATE_TEXT_PLAYING_SCOPE_OTHERS, EX_NAMEPLATE_TEXT_SPECTATE_SCOPE_OFF, EX_NAMEPLATE_TEXT_DEMO_MODE_OFF, -1, false, false, false, false, false, 2));
	EXPECT_FALSE(ShouldUseExNameplateTextEffects(EX_NAMEPLATE_TEXT_PLAYING_SCOPE_OTHERS, EX_NAMEPLATE_TEXT_SPECTATE_SCOPE_OFF, EX_NAMEPLATE_TEXT_DEMO_MODE_OFF, -1, false, false, true, false, false, 0));

	EXPECT_TRUE(ShouldUseExNameplateTextEffects(EX_NAMEPLATE_TEXT_PLAYING_SCOPE_FRIENDS, EX_NAMEPLATE_TEXT_SPECTATE_SCOPE_OFF, EX_NAMEPLATE_TEXT_DEMO_MODE_OFF, -1, false, false, false, true, false, 3));
	EXPECT_FALSE(ShouldUseExNameplateTextEffects(EX_NAMEPLATE_TEXT_PLAYING_SCOPE_FRIENDS, EX_NAMEPLATE_TEXT_SPECTATE_SCOPE_OFF, EX_NAMEPLATE_TEXT_DEMO_MODE_OFF, -1, false, false, true, false, false, 0));

	EXPECT_TRUE(ShouldUseExNameplateTextEffects(EX_NAMEPLATE_TEXT_PLAYING_SCOPE_SELF_FRIENDS, EX_NAMEPLATE_TEXT_SPECTATE_SCOPE_OFF, EX_NAMEPLATE_TEXT_DEMO_MODE_OFF, -1, false, false, true, false, false, 0));
	EXPECT_TRUE(ShouldUseExNameplateTextEffects(EX_NAMEPLATE_TEXT_PLAYING_SCOPE_SELF_FRIENDS, EX_NAMEPLATE_TEXT_SPECTATE_SCOPE_OFF, EX_NAMEPLATE_TEXT_DEMO_MODE_OFF, -1, false, false, false, true, false, 3));
	EXPECT_FALSE(ShouldUseExNameplateTextEffects(EX_NAMEPLATE_TEXT_PLAYING_SCOPE_SELF_FRIENDS, EX_NAMEPLATE_TEXT_SPECTATE_SCOPE_OFF, EX_NAMEPLATE_TEXT_DEMO_MODE_OFF, -1, false, false, false, false, false, 4));

	EXPECT_TRUE(ShouldUseExNameplateTextEffects(EX_NAMEPLATE_TEXT_PLAYING_SCOPE_ALL, EX_NAMEPLATE_TEXT_SPECTATE_SCOPE_OFF, EX_NAMEPLATE_TEXT_DEMO_MODE_OFF, -1, false, false, false, false, false, 4));
}

TEST(ExNameplateTextEffects, SpectateScopeDoesNotUsePlayingScope)
{
	EXPECT_TRUE(ShouldUseExNameplateTextEffects(EX_NAMEPLATE_TEXT_PLAYING_SCOPE_OFF, EX_NAMEPLATE_TEXT_SPECTATE_SCOPE_TARGET, EX_NAMEPLATE_TEXT_DEMO_MODE_OFF, -1, false, true, false, false, true, 7));
	EXPECT_FALSE(ShouldUseExNameplateTextEffects(EX_NAMEPLATE_TEXT_PLAYING_SCOPE_ALL, EX_NAMEPLATE_TEXT_SPECTATE_SCOPE_OFF, EX_NAMEPLATE_TEXT_DEMO_MODE_OFF, -1, false, true, false, false, true, 7));

	EXPECT_TRUE(ShouldUseExNameplateTextEffects(EX_NAMEPLATE_TEXT_PLAYING_SCOPE_OFF, EX_NAMEPLATE_TEXT_SPECTATE_SCOPE_OTHERS, EX_NAMEPLATE_TEXT_DEMO_MODE_OFF, -1, false, true, false, false, false, 8));
	EXPECT_FALSE(ShouldUseExNameplateTextEffects(EX_NAMEPLATE_TEXT_PLAYING_SCOPE_OFF, EX_NAMEPLATE_TEXT_SPECTATE_SCOPE_OTHERS, EX_NAMEPLATE_TEXT_DEMO_MODE_OFF, -1, false, true, false, false, true, 7));

	EXPECT_TRUE(ShouldUseExNameplateTextEffects(EX_NAMEPLATE_TEXT_PLAYING_SCOPE_OFF, EX_NAMEPLATE_TEXT_SPECTATE_SCOPE_TARGET_FRIENDS, EX_NAMEPLATE_TEXT_DEMO_MODE_OFF, -1, false, true, false, true, false, 8));
	EXPECT_TRUE(ShouldUseExNameplateTextEffects(EX_NAMEPLATE_TEXT_PLAYING_SCOPE_OFF, EX_NAMEPLATE_TEXT_SPECTATE_SCOPE_TARGET_FRIENDS, EX_NAMEPLATE_TEXT_DEMO_MODE_OFF, -1, false, true, false, false, true, 7));
}

TEST(ExNameplateTextEffects, DemoModesOverridePlayingAndSpectateScopes)
{
	EXPECT_FALSE(ShouldUseExNameplateTextEffects(EX_NAMEPLATE_TEXT_PLAYING_SCOPE_ALL, EX_NAMEPLATE_TEXT_SPECTATE_SCOPE_ALL, EX_NAMEPLATE_TEXT_DEMO_MODE_OFF, 5, true, true, true, true, true, 5));

	EXPECT_TRUE(ShouldUseExNameplateTextEffects(EX_NAMEPLATE_TEXT_PLAYING_SCOPE_OFF, EX_NAMEPLATE_TEXT_SPECTATE_SCOPE_OFF, EX_NAMEPLATE_TEXT_DEMO_MODE_SMART, -1, true, true, false, false, true, 5));
	EXPECT_FALSE(ShouldUseExNameplateTextEffects(EX_NAMEPLATE_TEXT_PLAYING_SCOPE_ALL, EX_NAMEPLATE_TEXT_SPECTATE_SCOPE_ALL, EX_NAMEPLATE_TEXT_DEMO_MODE_SMART, -1, true, true, false, false, false, 6));

	EXPECT_TRUE(ShouldUseExNameplateTextEffects(EX_NAMEPLATE_TEXT_PLAYING_SCOPE_OFF, EX_NAMEPLATE_TEXT_SPECTATE_SCOPE_OFF, EX_NAMEPLATE_TEXT_DEMO_MODE_MANUAL_TARGET, 5, true, true, false, false, false, 5));
	EXPECT_FALSE(ShouldUseExNameplateTextEffects(EX_NAMEPLATE_TEXT_PLAYING_SCOPE_ALL, EX_NAMEPLATE_TEXT_SPECTATE_SCOPE_ALL, EX_NAMEPLATE_TEXT_DEMO_MODE_MANUAL_TARGET, 5, true, true, true, true, true, 6));

	EXPECT_TRUE(ShouldUseExNameplateTextEffects(EX_NAMEPLATE_TEXT_PLAYING_SCOPE_FRIENDS, EX_NAMEPLATE_TEXT_SPECTATE_SCOPE_OFF, EX_NAMEPLATE_TEXT_DEMO_MODE_MANUAL_SCOPE, -1, true, true, false, true, false, 6));
	EXPECT_FALSE(ShouldUseExNameplateTextEffects(EX_NAMEPLATE_TEXT_PLAYING_SCOPE_FRIENDS, EX_NAMEPLATE_TEXT_SPECTATE_SCOPE_ALL, EX_NAMEPLATE_TEXT_DEMO_MODE_MANUAL_SCOPE, -1, true, true, false, false, true, 5));
}

TEST(ExFocusMode, ConfigOverrideRestoresOnlyAutoHiddenValues)
{
	SExFocusConfigOverrideState State;
	bool Changed = false;

	int Value = ApplyExFocusConfigOverride(State, true, 1, 0, Changed);
	EXPECT_TRUE(Changed);
	EXPECT_EQ(Value, 0);
	EXPECT_TRUE(State.m_WasActive);
	EXPECT_EQ(State.m_SavedValue, 1);

	Value = ApplyExFocusConfigOverride(State, false, 0, 0, Changed);
	EXPECT_TRUE(Changed);
	EXPECT_EQ(Value, 1);
	EXPECT_FALSE(State.m_WasActive);
}

TEST(ExFocusMode, ConfigOverrideKeepsUserChangesMadeWhileActive)
{
	SExFocusConfigOverrideState State;
	bool Changed = false;

	EXPECT_EQ(ApplyExFocusConfigOverride(State, true, 1, 0, Changed), 0);
	EXPECT_TRUE(Changed);

	const int UserChangedValue = 2;
	EXPECT_EQ(ApplyExFocusConfigOverride(State, false, UserChangedValue, 0, Changed), UserChangedValue);
	EXPECT_FALSE(Changed);
	EXPECT_FALSE(State.m_WasActive);
}

TEST(ExFocusMode, ConfigOverrideResetRestoresAutomaticValueAndClearsState)
{
	SExFocusConfigOverrideState State;
	bool Changed = false;
	EXPECT_EQ(ApplyExFocusConfigOverride(State, true, 1, 0, Changed), 0);

	EXPECT_EQ(ResetExConfigOverride(State, 0, 0, Changed), 1);
	EXPECT_TRUE(Changed);
	EXPECT_FALSE(State.m_WasActive);
	EXPECT_FALSE(State.m_AutoChangedValue);
}

TEST(ExFocusMode, ConfigOverrideResetKeepsUserValueButClearsState)
{
	SExFocusConfigOverrideState State;
	bool Changed = false;
	EXPECT_EQ(ApplyExFocusConfigOverride(State, true, 1, 0, Changed), 0);

	EXPECT_EQ(ResetExConfigOverride(State, 1, 0, Changed), 1);
	EXPECT_FALSE(Changed);
	EXPECT_FALSE(State.m_WasActive);
	EXPECT_FALSE(State.m_AutoChangedValue);
}

TEST(ExFocusMode, EveryChildToggleRequiresMasterSwitchAndItsOwnFlag)
{
	// 禅模式每个子开关只有在"总开关开启 且 该子开关开启"时才生效；
	// 这张矩阵同时覆盖总开关关闭 + 子开关开启这类此前容易漏掉的组合。
	struct SCase
	{
		bool SExFocusModeConfig::*m_pSetting;
		bool SExFocusModeDecisions::*m_pDecision;
	};
	const SCase aCases[] = {
		{&SExFocusModeConfig::m_HideHud, &SExFocusModeDecisions::m_HideHud},
		{&SExFocusModeConfig::m_HideMapProgress, &SExFocusModeDecisions::m_HideMapProgress},
		{&SExFocusModeConfig::m_HideScoreboard, &SExFocusModeDecisions::m_HideScoreboard},
		{&SExFocusModeConfig::m_HideNames, &SExFocusModeDecisions::m_HideNames},
		{&SExFocusModeConfig::m_HideNameplates, &SExFocusModeDecisions::m_HideNameplates},
		{&SExFocusModeConfig::m_HideInfoMessages, &SExFocusModeDecisions::m_HideInfoMessages},
		{&SExFocusModeConfig::m_HideDirectionIndicators, &SExFocusModeDecisions::m_HideDirectionIndicators},
		{&SExFocusModeConfig::m_HideGuideLines, &SExFocusModeDecisions::m_HideGuideLines},
		{&SExFocusModeConfig::m_HideKillEffects, &SExFocusModeDecisions::m_HideKillEffects},
		{&SExFocusModeConfig::m_HideExplosionEffects, &SExFocusModeDecisions::m_HideExplosionEffects},
		{&SExFocusModeConfig::m_HideFreezeEffects, &SExFocusModeDecisions::m_HideFreezeEffects},
		{&SExFocusModeConfig::m_HideHammerEffects, &SExFocusModeDecisions::m_HideHammerEffects},
		{&SExFocusModeConfig::m_HideMuzzleEffects, &SExFocusModeDecisions::m_HideMuzzleEffects},
		{&SExFocusModeConfig::m_MuteDeathSounds, &SExFocusModeDecisions::m_MuteDeathSounds},
		{&SExFocusModeConfig::m_MuteHammerSounds, &SExFocusModeDecisions::m_MuteHammerSounds},
		{&SExFocusModeConfig::m_HidePlayerMessages, &SExFocusModeDecisions::m_HidePlayerMessages},
		{&SExFocusModeConfig::m_HideSystemInfoMessages, &SExFocusModeDecisions::m_HideSystemInfoMessages},
		{&SExFocusModeConfig::m_HideSystemPromptMessages, &SExFocusModeDecisions::m_HideSystemPromptMessages},
		{&SExFocusModeConfig::m_HideEchoMessages, &SExFocusModeDecisions::m_HideEchoMessages},
	};
	for(const SCase &Case : aCases)
	{
		SExFocusModeConfig Config;
		Config.*Case.m_pSetting = true;
		EXPECT_FALSE(GetExFocusModeDecisions(Config).*Case.m_pDecision);

		Config.m_FocusActive = true;
		EXPECT_TRUE(GetExFocusModeDecisions(Config).*Case.m_pDecision);
	}

	SExFocusModeConfig Config;
	Config.m_FocusActive = true;
	const SExFocusModeDecisions Decisions = GetExFocusModeDecisions(Config);
	for(const SCase &Case : aCases)
		EXPECT_FALSE(Decisions.*Case.m_pDecision);
}

TEST(ExFocusMode, SpectatorHudStaysVisibleWhenFocusModeAutoHidesMainHud)
{
	EXPECT_TRUE(ShouldRenderFocusSpectatorHud(true, true, false, true));
	EXPECT_TRUE(ShouldRenderFocusSpectatorHud(true, true, true, true));
	EXPECT_FALSE(ShouldRenderFocusSpectatorHud(false, true, false, true));
	EXPECT_FALSE(ShouldRenderFocusSpectatorHud(true, false, false, true));
	EXPECT_FALSE(ShouldRenderFocusSpectatorHud(true, true, false, false));
}

TEST(ExFocusMode, SettingsSnapshotMapsEachSettingToItsOwnDecision)
{
	// 每个 ex_focus_mode_* 配置项都必须映射到唯一对应的决策字段。逐项单独打开，
	// 并校验其余字段保持关闭，可以暴露 HideChat 与 HideSystemMessages 之类的错位映射。
	// 跳跃特效/跳跃音效被折叠进 m_AirJump，单独在下面的用例覆盖。
	struct SCase
	{
		const char *m_pName;
		int CConfig::*m_pSetting;
		bool SExFocusModeDecisions::*m_pDecision;
	};
	const SCase aCases[] = {
		{"ex_focus_mode_hide_hud", &CConfig::m_ExFocusModeHideHud, &SExFocusModeDecisions::m_HideHud},
		{"ex_focus_mode_hide_map_progress", &CConfig::m_ExFocusModeHideMapProgress, &SExFocusModeDecisions::m_HideMapProgress},
		{"ex_focus_mode_hide_info_messages", &CConfig::m_ExFocusModeHideInfoMessages, &SExFocusModeDecisions::m_HideInfoMessages},
		{"ex_focus_mode_hide_scoreboard", &CConfig::m_ExFocusModeHideScoreboard, &SExFocusModeDecisions::m_HideScoreboard},
		{"ex_focus_mode_hide_names", &CConfig::m_ExFocusModeHideNames, &SExFocusModeDecisions::m_HideNames},
		{"ex_focus_mode_hide_nameplates", &CConfig::m_ExFocusModeHideNameplates, &SExFocusModeDecisions::m_HideNameplates},
		{"ex_focus_mode_hide_direction_indicators", &CConfig::m_ExFocusModeHideDirectionIndicators, &SExFocusModeDecisions::m_HideDirectionIndicators},
		{"ex_focus_mode_hide_guide_lines", &CConfig::m_ExFocusModeHideGuideLines, &SExFocusModeDecisions::m_HideGuideLines},
		{"ex_focus_mode_hide_kill_effects", &CConfig::m_ExFocusModeHideKillEffects, &SExFocusModeDecisions::m_HideKillEffects},
		{"ex_focus_mode_hide_explosion_effects", &CConfig::m_ExFocusModeHideExplosionEffects, &SExFocusModeDecisions::m_HideExplosionEffects},
		{"ex_focus_mode_hide_freeze_effects", &CConfig::m_ExFocusModeHideFreezeEffects, &SExFocusModeDecisions::m_HideFreezeEffects},
		{"ex_focus_mode_hide_hammer_effects", &CConfig::m_ExFocusModeHideHammerEffects, &SExFocusModeDecisions::m_HideHammerEffects},
		{"ex_focus_mode_hide_muzzle_effects", &CConfig::m_ExFocusModeHideMuzzleEffects, &SExFocusModeDecisions::m_HideMuzzleEffects},
		{"ex_focus_mode_mute_death_sounds", &CConfig::m_ExFocusModeMuteDeathSounds, &SExFocusModeDecisions::m_MuteDeathSounds},
		{"ex_focus_mode_mute_hammer_sounds", &CConfig::m_ExFocusModeMuteHammerSounds, &SExFocusModeDecisions::m_MuteHammerSounds},
		{"ex_focus_mode_hide_chat", &CConfig::m_ExFocusModeHideChat, &SExFocusModeDecisions::m_HidePlayerMessages},
		{"ex_focus_mode_hide_system_info_messages", &CConfig::m_ExFocusModeHideSystemInfoMessages, &SExFocusModeDecisions::m_HideSystemInfoMessages},
		{"ex_focus_mode_hide_system_messages", &CConfig::m_ExFocusModeHideSystemMessages, &SExFocusModeDecisions::m_HideSystemPromptMessages},
		{"ex_focus_mode_hide_echo", &CConfig::m_ExFocusModeHideEcho, &SExFocusModeDecisions::m_HideEchoMessages},
	};
	struct SConfigRestore
	{
		CConfig m_Config = g_Config;
		~SConfigRestore() { g_Config = m_Config; }
	} ConfigRestore;

	for(const SCase &Case : aCases)
		g_Config.*Case.m_pSetting = 0;
	g_Config.m_ExFocusMode = 1;

	for(const SCase &Case : aCases)
	{
		g_Config.*Case.m_pSetting = 1;
		const SExFocusModeDecisions Decisions = GetExFocusModeDecisions();
		for(const SCase &Other : aCases)
			EXPECT_EQ(Decisions.*Other.m_pDecision, &Case == &Other) << Case.m_pName << " 与 " << Other.m_pName << " 的映射错位";
		g_Config.*Case.m_pSetting = 0;
	}
}

TEST(ExFocusMode, JumpEffectsAndJumpSoundAreDecidedIndependently)
{
	SExFocusModeConfig Config;
	Config.m_FocusActive = true;
	Config.m_SoundEnabled = true;
	Config.m_MuteJumpSounds = true;
	SExFocusModeDecisions Decisions = GetExFocusModeDecisions(Config);
	EXPECT_TRUE(Decisions.m_AirJump.m_SpawnParticles);
	EXPECT_FALSE(Decisions.m_AirJump.m_PlaySound);

	Config.m_MuteJumpSounds = false;
	Config.m_HideJumpEffects = true;
	Decisions = GetExFocusModeDecisions(Config);
	EXPECT_FALSE(Decisions.m_AirJump.m_SpawnParticles);
	EXPECT_TRUE(Decisions.m_AirJump.m_PlaySound);

	Config.m_FocusActive = false;
	Decisions = GetExFocusModeDecisions(Config);
	EXPECT_TRUE(Decisions.m_AirJump.m_SpawnParticles);
	EXPECT_TRUE(Decisions.m_AirJump.m_PlaySound);
}

TEST(ExFocusMode, SoundEnabledGatesOnlyAudibleDecisions)
{
	// 关闭游戏音效时不能播放禅模式本来就该静音的声音，但静音判定本身仍然成立。
	SExFocusModeConfig Config;
	Config.m_FocusActive = true;
	Config.m_MuteJumpSounds = true;
	Config.m_MuteDeathSounds = true;
	Config.m_MuteHammerSounds = true;
	Config.m_SoundEnabled = false;

	SExFocusModeDecisions Decisions = GetExFocusModeDecisions(Config);
	EXPECT_FALSE(Decisions.m_AirJump.m_PlaySound);
	EXPECT_FALSE(Decisions.m_PlayDeathOrSpawnSound);
	EXPECT_TRUE(Decisions.m_MuteDeathSounds);
	EXPECT_TRUE(Decisions.m_MuteHammerSounds);
	EXPECT_TRUE(Decisions.m_AirJump.m_SpawnParticles);

	Config.m_MuteJumpSounds = false;
	Config.m_MuteDeathSounds = false;
	Config.m_SoundEnabled = true;
	Decisions = GetExFocusModeDecisions(Config);
	EXPECT_TRUE(Decisions.m_AirJump.m_PlaySound);
	EXPECT_TRUE(Decisions.m_PlayDeathOrSpawnSound);
}

TEST(ExFocusMode, ForceVisibleClientLinesRemainVisibleWhenChatIsHidden)
{
	EXPECT_TRUE(ShouldRenderFocusFilteredChatLine(true, true, true, true, -2, true, false));
	EXPECT_FALSE(ShouldRenderAnyFocusFilteredChat(true, true, true, true, false));
	EXPECT_TRUE(ShouldRenderAnyFocusFilteredChat(true, true, true, true, true));
}

TEST(ExFocusMode, ChatFiltersSeparatePlayerSystemAndEchoMessages)
{
	EXPECT_FALSE(ShouldRenderFocusFilteredChatLine(true, false, false, false, 3, false, false));
	EXPECT_TRUE(ShouldRenderFocusFilteredChatLine(true, false, false, false, -1, false, true));
	EXPECT_TRUE(ShouldRenderFocusFilteredChatLine(true, false, false, false, -1, false, false));
	EXPECT_TRUE(ShouldRenderFocusFilteredChatLine(true, false, false, false, -2, false, false));

	EXPECT_FALSE(ShouldRenderFocusFilteredChatLine(false, true, false, false, -1, false, true));
	EXPECT_TRUE(ShouldRenderFocusFilteredChatLine(false, true, false, false, -1, false, false));
	EXPECT_TRUE(ShouldRenderFocusFilteredChatLine(false, true, false, false, 3, false, false));
	EXPECT_TRUE(ShouldRenderFocusFilteredChatLine(false, true, false, false, -2, false, false));

	EXPECT_FALSE(ShouldRenderFocusFilteredChatLine(false, false, true, false, -1, false, false));
	EXPECT_TRUE(ShouldRenderFocusFilteredChatLine(false, false, true, false, -1, false, true));
	EXPECT_TRUE(ShouldRenderFocusFilteredChatLine(false, false, true, false, 3, false, false));
	EXPECT_TRUE(ShouldRenderFocusFilteredChatLine(false, false, true, false, -2, false, false));

	EXPECT_FALSE(ShouldRenderFocusFilteredChatLine(false, false, false, true, -2, false, false));
	EXPECT_TRUE(ShouldRenderFocusFilteredChatLine(false, false, false, true, 3, false, false));
	EXPECT_TRUE(ShouldRenderFocusFilteredChatLine(false, false, false, true, -1, false, false));
}

TEST(ExFocusMode, UnknownChatLinesFollowSystemMessageVisibility)
{
	EXPECT_FALSE(ShouldRenderFocusFilteredChatLine(false, false, true, false, -3, false, false));
	EXPECT_TRUE(ShouldRenderFocusFilteredChatLine(true, true, false, true, -3, false, false));
}

TEST(ExFocusMode, ChatAreaRendersWhenAnyMessageClassIsVisible)
{
	EXPECT_TRUE(ShouldRenderAnyFocusFilteredChat(false, true, true, true, false));
	EXPECT_TRUE(ShouldRenderAnyFocusFilteredChat(true, false, true, true, false));
	EXPECT_TRUE(ShouldRenderAnyFocusFilteredChat(true, true, false, true, false));
	EXPECT_TRUE(ShouldRenderAnyFocusFilteredChat(true, true, true, false, false));
}

TEST(ExFocusMode, ConfigSnapshotKeepsExplicitVisualChildrenIndependent)
{
	SExFocusModeConfig Config;
	Config.m_FocusActive = true;

	const SExFocusModeDecisions Decisions = GetExFocusModeDecisions(Config);
	EXPECT_TRUE(Decisions.m_AirJump.m_SpawnParticles);
	EXPECT_TRUE(Decisions.m_AirJump.m_PlaySound);
	EXPECT_FALSE(Decisions.m_HideKillEffects);
	EXPECT_FALSE(Decisions.m_HideExplosionEffects);
	EXPECT_FALSE(Decisions.m_HideFreezeEffects);
	EXPECT_FALSE(Decisions.m_HideHammerEffects);
	EXPECT_FALSE(Decisions.m_HideMuzzleEffects);

	Config.m_HideMuzzleEffects = true;
	EXPECT_TRUE(GetExFocusModeDecisions(Config).m_HideMuzzleEffects);
}

TEST(ExFocusMode, AllEffectsSuppressedWhileRecordingVideo)
{
	// "禅模式的一切效果都不进视频"：录制期间决策按总开关关闭处理，实时画面不受影响。
	SExFocusModeConfig Config;
	Config.m_FocusActive = true;
	Config.m_HideHud = true;
	Config.m_HideNameplates = true;
	Config.m_HidePlayerMessages = true;
	Config.m_MuteHammerSounds = true;
	Config.m_HideMuzzleEffects = true;

	EXPECT_TRUE(GetExFocusModeDecisions(Config).m_HideHud);

	Config.m_VideoRecording = true;
	const SExFocusModeDecisions Decisions = GetExFocusModeDecisions(Config);
	EXPECT_FALSE(Decisions.m_FocusActive);
	EXPECT_FALSE(Decisions.m_HideHud);
	EXPECT_FALSE(Decisions.m_HideNameplates);
	EXPECT_FALSE(Decisions.m_HidePlayerMessages);
	EXPECT_FALSE(Decisions.m_MuteHammerSounds);
	EXPECT_FALSE(Decisions.m_HideMuzzleEffects);
	EXPECT_TRUE(Decisions.m_AirJump.m_SpawnParticles);
	EXPECT_TRUE(Decisions.m_AirJump.m_PlaySound);

	Config.m_VideoRecording = false;
	const SExFocusModeDecisions AfterRecording = GetExFocusModeDecisions(Config);
	EXPECT_TRUE(AfterRecording.m_FocusActive);
	EXPECT_TRUE(AfterRecording.m_HideHud);
	EXPECT_TRUE(AfterRecording.m_HideNameplates);
	EXPECT_TRUE(AfterRecording.m_HidePlayerMessages);
	EXPECT_TRUE(AfterRecording.m_MuteHammerSounds);
	EXPECT_TRUE(AfterRecording.m_HideMuzzleEffects);
}

TEST(ExFocusMode, ConfigSnapshotSeparatesNameTextFromWholeNameplate)
{
	SExFocusModeConfig Config;
	Config.m_FocusActive = true;
	Config.m_HideNames = true;

	SExFocusModeDecisions Decisions = GetExFocusModeDecisions(Config);
	EXPECT_TRUE(Decisions.m_HideNames);
	EXPECT_FALSE(Decisions.m_HideNameplates);

	Config.m_HideNames = false;
	Config.m_HideNameplates = true;
	Decisions = GetExFocusModeDecisions(Config);
	EXPECT_FALSE(Decisions.m_HideNames);
	EXPECT_TRUE(Decisions.m_HideNameplates);
}

TEST(ExFocusMode, ConfigSnapshotSeparatesChatMessageClasses)
{
	SExFocusModeConfig Config;
	Config.m_FocusActive = true;
	Config.m_HidePlayerMessages = true;
	Config.m_HideSystemInfoMessages = false;
	Config.m_HideSystemPromptMessages = true;
	Config.m_HideEchoMessages = true;
	Config.m_HideHud = true;
	Config.m_HideScoreboard = true;
	Config.m_HideNames = true;
	Config.m_HideNameplates = true;

	const SExFocusModeDecisions Decisions = GetExFocusModeDecisions(Config);
	EXPECT_TRUE(Decisions.m_HideHud);
	EXPECT_TRUE(Decisions.m_HideScoreboard);
	EXPECT_TRUE(Decisions.m_HideNames);
	EXPECT_TRUE(Decisions.m_HideNameplates);
	EXPECT_FALSE(ShouldRenderFocusFilteredChatLine(Decisions.m_HidePlayerMessages, Decisions.m_HideSystemInfoMessages, Decisions.m_HideSystemPromptMessages, Decisions.m_HideEchoMessages, 0, false, false));
	EXPECT_TRUE(ShouldRenderFocusFilteredChatLine(Decisions.m_HidePlayerMessages, Decisions.m_HideSystemInfoMessages, Decisions.m_HideSystemPromptMessages, Decisions.m_HideEchoMessages, -1, false, true));
	EXPECT_FALSE(ShouldRenderFocusFilteredChatLine(Decisions.m_HidePlayerMessages, Decisions.m_HideSystemInfoMessages, Decisions.m_HideSystemPromptMessages, Decisions.m_HideEchoMessages, -1, false, false));
	EXPECT_FALSE(ShouldRenderFocusFilteredChatLine(Decisions.m_HidePlayerMessages, Decisions.m_HideSystemInfoMessages, Decisions.m_HideSystemPromptMessages, Decisions.m_HideEchoMessages, -2, false, false));
}

namespace
{
	class CExEmoteCommandsTest : public ::testing::Test
	{
	protected:
		struct SRequest
		{
			int m_Emoticon;
			bool m_ForceLaunch;
		};
		struct SReceiver
		{
			std::vector<SRequest> m_vRequests;

			void Emote(int Emoticon, bool ForceLaunch = false)
			{
				m_vRequests.push_back({Emoticon, ForceLaunch});
			}
		} m_Receiver;
		std::unique_ptr<IConsole> m_pConsole = CreateConsole(CFGFLAG_CLIENT);

		void SetUp() override
		{
			ExEmoticon::RegisterCommands(m_pConsole.get(), &m_Receiver);
		}
	};
}

TEST_F(CExEmoteCommandsTest, ExEmoteRegistersWithEmoteIntegerSyntaxForClientOnly)
{
	const auto *pEmote = m_pConsole->GetCommandInfo("emote", CFGFLAG_CLIENT, false);
	const auto *pShotEmote = m_pConsole->GetCommandInfo("ex_emote", CFGFLAG_CLIENT, false);
	ASSERT_NE(pEmote, nullptr);
	ASSERT_NE(pShotEmote, nullptr);
	EXPECT_STREQ(pShotEmote->Params(), pEmote->Params());
	EXPECT_STREQ(pShotEmote->Params(), "i[emote-id]");
	EXPECT_EQ(pShotEmote->Flags(), CFGFLAG_CLIENT);
	EXPECT_EQ(m_pConsole->GetCommandInfo("ex_emote", CFGFLAG_CHAT, false), nullptr);
}

TEST_F(CExEmoteCommandsTest, ExEmoteDispatchesValidIdsWithForceLaunch)
{
	for(int Emoticon = 0; Emoticon < NUM_EMOTICONS; ++Emoticon)
	{
		SCOPED_TRACE(Emoticon);
		m_Receiver.m_vRequests.clear();
		const std::string Command = "ex_emote " + std::to_string(Emoticon);
		m_pConsole->ExecuteLine(Command.c_str());
		ASSERT_EQ(m_Receiver.m_vRequests.size(), 1u);
		EXPECT_EQ(m_Receiver.m_vRequests[0].m_Emoticon, Emoticon);
		EXPECT_TRUE(m_Receiver.m_vRequests[0].m_ForceLaunch);
	}
}

TEST_F(CExEmoteCommandsTest, BothCommandsShareParsingAndShotForceDoesNotPersist)
{
	struct SCase
	{
		const char *m_pArguments;
		bool m_Dispatched;
		int m_Emoticon;
	};
	const SCase aCases[] = {
		{"", false, 0},
		{"invalid", false, 0},
		{"2147483647", false, 0},
		{"-1", true, -1},
		{"+7", true, 7},
		{"\"7\"", true, 7},
		{"7 extra", true, 7},
	};
	for(const SCase &Case : aCases)
	{
		SCOPED_TRACE(Case.m_pArguments);
		for(const char *pName : {"emote", "ex_emote"})
		{
			SCOPED_TRACE(pName);
			m_Receiver.m_vRequests.clear();
			const std::string Command = std::string(pName) + " " + Case.m_pArguments;
			EXPECT_EQ(m_pConsole->LineIsValid(Command.c_str()), Case.m_Dispatched);
			m_pConsole->ExecuteLine(Command.c_str());
			ASSERT_EQ(m_Receiver.m_vRequests.size(), Case.m_Dispatched ? 1u : 0u);
			if(Case.m_Dispatched)
			{
				EXPECT_EQ(m_Receiver.m_vRequests[0].m_Emoticon, Case.m_Emoticon);
				EXPECT_EQ(m_Receiver.m_vRequests[0].m_ForceLaunch, std::string(pName) == "ex_emote");
			}
		}
	}
	m_Receiver.m_vRequests.clear();
	m_pConsole->ExecuteLine("ex_emote 2; emote 3");
	ASSERT_EQ(m_Receiver.m_vRequests.size(), 2u);
	EXPECT_EQ(m_Receiver.m_vRequests[0].m_Emoticon, 2);
	EXPECT_TRUE(m_Receiver.m_vRequests[0].m_ForceLaunch);
	EXPECT_EQ(m_Receiver.m_vRequests[1].m_Emoticon, 3);
	EXPECT_FALSE(m_Receiver.m_vRequests[1].m_ForceLaunch);
}

TEST(ExEmoticonEffect, EffectKindResolvesFromLaunchAndSuperFlags)
{
	struct SCase
	{
		bool m_Launch;
		bool m_Super;
		ExEmoticon::EEffect m_Expected;
	};
	const SCase aCases[] = {
		{false, false, ExEmoticon::EEffect::NONE},
		{false, true, ExEmoticon::EEffect::SUPER_HEAD},
		{true, false, ExEmoticon::EEffect::PROJECTILE},
		{true, true, ExEmoticon::EEffect::SUPER_PROJECTILE},
	};
	for(const SCase &Case : aCases)
	{
		EXPECT_EQ(ExEmoticon::ResolveEffect(4, Case.m_Launch, Case.m_Super), Case.m_Expected);
		// 本机侧走 ConsumeEffect：一次性取出 pending 的 Super 标记，并保留 ForceLaunch 强制发射。
		bool SuperPending = Case.m_Super;
		EXPECT_EQ(ExEmoticon::ConsumeEffect(4, Case.m_Launch, SuperPending), Case.m_Expected);
		EXPECT_FALSE(SuperPending) << "Super 标记必须被消费掉，否则下一次表情会意外变成超大表情";
		// 远端侧在开关全开时应得到同一种效果。
		EXPECT_EQ(ExEmoticon::ResolveRemoteEffect(4, Case.m_Launch, Case.m_Super, true, false, true, true), Case.m_Expected);
	}
}

TEST(ExEmoticonSelector, HoldingSameEmoteChargesAndReleaseResolvesEffect)
{
	ExEmoticon::SSelectorCharge Charge;
	constexpr int64_t Frequency = 1000;
	EXPECT_FLOAT_EQ(Charge.Update(4, 100, Frequency), 0.0f);
	const float Partial = Charge.Update(4, 850, Frequency);
	EXPECT_GT(Partial, 0.0f);
	EXPECT_LT(Partial, 1.0f);
	bool SuperPending = Partial >= 1.0f;
	EXPECT_EQ(ExEmoticon::ConsumeEffect(4, false, SuperPending), ExEmoticon::EEffect::NONE);
	EXPECT_EQ(ExEmoticon::ConsumeEffect(4, true, SuperPending), ExEmoticon::EEffect::PROJECTILE);
	EXPECT_FLOAT_EQ(Charge.Update(4, 1600, Frequency), 1.0f);

	for(const bool LaunchMode : {false, true})
	{
		SuperPending = Charge.Update(4, 1600, Frequency) >= 1.0f;
		EXPECT_EQ(ExEmoticon::ConsumeEffect(4, LaunchMode, SuperPending),
			LaunchMode ? ExEmoticon::EEffect::SUPER_PROJECTILE : ExEmoticon::EEffect::SUPER_HEAD);
		EXPECT_FALSE(SuperPending);
	}
}

TEST(ExEmoticonSelector, SwitchingOrLeavingEmoteRestartsCharge)
{
	ExEmoticon::SSelectorCharge Charge;
	constexpr int64_t Frequency = 1000;
	Charge.Update(4, 100, Frequency);
	EXPECT_FLOAT_EQ(Charge.Update(4, 1600, Frequency), 1.0f);
	EXPECT_FLOAT_EQ(Charge.Update(5, 1600, Frequency), 0.0f);
	EXPECT_FLOAT_EQ(Charge.Update(-1, 3100, Frequency), 0.0f);
	EXPECT_FLOAT_EQ(Charge.Update(5, 3100, Frequency), 0.0f);
	Charge.Reset();
	EXPECT_FLOAT_EQ(Charge.Update(5, 4600, Frequency), 0.0f);
}

TEST(ExEmoticonEffect, ForceLaunchOverridesLaunchMode)
{
	// 出界表情一律 INVALID（不发送、不消耗任何效果）。
	bool SuperPending = false;
	EXPECT_EQ(ExEmoticon::ConsumeEffect(-1, false, SuperPending), ExEmoticon::EEffect::INVALID);
	EXPECT_EQ(ExEmoticon::ConsumeEffect(NUM_EMOTICONS, false, SuperPending), ExEmoticon::EEffect::INVALID);
	EXPECT_EQ(ExEmoticon::ResolveEffect(-1, true, true), ExEmoticon::EEffect::INVALID);
	// ForceLaunch 让普通表情也走发射；配合 pending 的 Super 就变成超大发射。
	SuperPending = false;
	EXPECT_EQ(ExEmoticon::ConsumeEffect(4, false, SuperPending, true), ExEmoticon::EEffect::PROJECTILE);
	SuperPending = true;
	EXPECT_EQ(ExEmoticon::ConsumeEffect(4, false, SuperPending, true), ExEmoticon::EEffect::SUPER_PROJECTILE);
	// 大表情不因 ForceLaunch 变成发射：这是本轮新增的 SUPER_HEAD 语义。
	SuperPending = true;
	EXPECT_EQ(ExEmoticon::ConsumeEffect(4, false, SuperPending, false), ExEmoticon::EEffect::SUPER_HEAD);
}

TEST(ExEmoticonEffect, GlobalAndPerPlayerMuteSuppressAllRemoteEffects)
{
	for(const bool Launch : {false, true})
	{
		for(const bool Super : {false, true})
		{
			// cl_showemotes 关闭，或该玩家在忽略名单里：任何远端效果都不产生。
			EXPECT_EQ(ExEmoticon::ResolveRemoteEffect(4, Launch, Super, false, false, true, true), ExEmoticon::EEffect::NONE);
			EXPECT_EQ(ExEmoticon::ResolveRemoteEffect(4, Launch, Super, true, true, true, true), ExEmoticon::EEffect::NONE);
		}
	}
}

TEST(ExEmoticonEffect, RemoteVisibilityFiltersHeadAndProjectileIndependently)
{
	// 两个开关各管一种效果，互不牵连：关掉大表情不该连带关掉发射表情，反之亦然。
	for(const bool ShowSuper : {false, true})
	{
		for(const bool ShowLaunch : {false, true})
		{
			EXPECT_EQ(ExEmoticon::ResolveRemoteEffect(4, false, true, true, false, ShowSuper, ShowLaunch), ShowSuper ? ExEmoticon::EEffect::SUPER_HEAD : ExEmoticon::EEffect::NONE);
			EXPECT_EQ(ExEmoticon::ResolveRemoteEffect(4, true, false, true, false, ShowSuper, ShowLaunch), ShowLaunch ? ExEmoticon::EEffect::PROJECTILE : ExEmoticon::EEffect::NONE);
			EXPECT_EQ(ExEmoticon::ResolveRemoteEffect(4, true, true, true, false, ShowSuper, ShowLaunch), ShowLaunch ? ExEmoticon::EEffect::SUPER_PROJECTILE : ExEmoticon::EEffect::NONE);
			// 普通表情（没有特殊效果）不受这两个开关影响。
			EXPECT_EQ(ExEmoticon::ResolveRemoteEffect(4, false, false, true, false, ShowSuper, ShowLaunch), ExEmoticon::EEffect::NONE);
		}
	}
}

TEST(ExEmoticonEffect, DefaultsShowBothOtherPlayerEffects)
{
	EXPECT_EQ(DefaultConfig::ExShowOtherSuperEmotes, 1);
	EXPECT_EQ(DefaultConfig::ExShowOtherLaunchEmotes, 1);
}

TEST(ExRouteStartIndex, FindsClosestCurrentReachableGameOrFrontStart)
{
	CExRouteStartIndex Starts;
	int aGame[] = {TILE_AIR, TILE_START, TILE_AIR, TILE_START};
	int aFront[] = {TILE_AIR, TILE_AIR, TILE_START, TILE_START};
	EXPECT_FALSE(Starts.AddTile(0, TILE_AIR, TILE_AIR));
	for(int Index = 1; Index < 4; ++Index)
		EXPECT_TRUE(Starts.AddTile(Index, aGame[Index], aFront[Index]));
	const auto PositionOf = [](int Index) { return vec2(Index * 32.0f, 0.0f); };
	const auto Eligible = [&](int Index) { return Index != 2 && (aGame[Index] == TILE_START || aFront[Index] == TILE_START); };
	EXPECT_EQ(Starts.FindClosest(vec2(66.0f, 0.0f), -1, Eligible, PositionOf), 3);
	EXPECT_EQ(Starts.FindClosest(vec2(32.0f, 0.0f), -1, Eligible, PositionOf), 1);
	aGame[1] = TILE_AIR;
	EXPECT_EQ(Starts.FindClosest(vec2(32.0f, 0.0f), -1, Eligible, PositionOf), 3);
	EXPECT_EQ(Starts.FindClosest(vec2(0.0f, 0.0f), 99, [](int) { return false; }, PositionOf), 99);
	Starts.Reset();
	EXPECT_EQ(Starts.FindClosest(vec2(32.0f, 0.0f), -1, Eligible, PositionOf), -1);
}

TEST(ExRouteStartIndex, ChecksOnlyStartsAndKeepsFirstOnEqualDistance)
{
	CExRouteStartIndex Starts;
	for(int Index = 0; Index < 1024; ++Index)
		Starts.AddTile(Index, Index == 7 ? TILE_START : TILE_AIR, Index == 7 || Index == 19 ? TILE_START : TILE_AIR);
	int Checks = 0;
	const auto Eligible = [&](int) { ++Checks; return true; };
	const auto PositionOf = [](int Index) { return vec2(Index == 7 ? -10.0f : 10.0f, 0.0f); };
	EXPECT_EQ(Starts.FindClosest(vec2(0.0f, 0.0f), -1, Eligible, PositionOf), 7);
	EXPECT_EQ(Checks, 2);
}

TEST(ExStatisticsRingGeometry, TrianglesCoverSectorWithoutCrossingForEveryQuadrant)
{
	for(int Segment = 0; Segment < 128; ++Segment)
	{
		SCOPED_TRACE(Segment);
		const float A0 = 2.0f * pi * Segment / 128;
		const float A1 = 2.0f * pi * (Segment + 1) / 128;
		const auto Quad = ExStatisticsRingSegment(vec2(3, 7), 82, 39, A0, A1);
		const vec2 P0(Quad.m_X0, Quad.m_Y0), P1(Quad.m_X1, Quad.m_Y1);
		const vec2 P2(Quad.m_X2, Quad.m_Y2), P3(Quad.m_X3, Quad.m_Y3);
		const auto Area = [](vec2 A, vec2 B, vec2 C) {
			return (B.x - A.x) * (C.y - A.y) - (B.y - A.y) * (C.x - A.x);
		};
		// 与真实渲染器的两个三角形一致；旧交叉顶点会产生相反朝向并漏出半个扇区。
		EXPECT_GT(Area(P0, P1, P3), 0.0f);
		EXPECT_GT(Area(P0, P3, P2), 0.0f);
		EXPECT_NEAR(length(P2 - vec2(3, 7)), 39, 0.001f);
		EXPECT_NEAR(length(P3 - vec2(3, 7)), 39, 0.001f);
		const auto Next = ExStatisticsRingSegment(vec2(3, 7), 82, 39, A1, A1 + (A1 - A0));
		EXPECT_FLOAT_EQ(Quad.m_X1, Next.m_X0);
		EXPECT_FLOAT_EQ(Quad.m_Y3, Next.m_Y2);
	}
}
