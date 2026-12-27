#include <game/client/components/exclient/perf_diagnostics.h>
#include <game/client/components/exclient/settings_text_gap_sampler.h>

#include <gtest/gtest.h>
#include <test/test.h>

#include <limits>
#include <string>
#include <vector>

TEST(ExPerfDiagnostics, SnapshotGapReportsOnceThenRecoversAfterValidProgress)
{
	CExPerfSnapshotGap Gap;
	constexpr int64_t Ms = 1'000'000;
	for(int PollMs = 10; PollMs <= 150; PollMs += 10)
		EXPECT_FALSE(Gap.Observe(PollMs * Ms, false, true).m_Stalled);
	EXPECT_FALSE(Gap.HasProgress());

	Gap.Observe(160 * Ms, true, true);
	for(int PollMs = 170; PollMs < 280; PollMs += 10)
		EXPECT_FALSE(Gap.Observe(PollMs * Ms, false, true).m_Stalled);
	const auto Stall = Gap.Observe(280 * Ms, false, true);
	EXPECT_TRUE(Stall.m_Stalled);
	EXPECT_EQ(Stall.m_SnapshotGapNs, 120 * Ms);
	EXPECT_FALSE(Gap.Observe(290 * Ms, false, true).m_Stalled);
	EXPECT_TRUE(Gap.Stalled());
	EXPECT_TRUE(Gap.Observe(300 * Ms, true, true).m_Recovered);
	EXPECT_FALSE(Gap.Stalled());
	EXPECT_FALSE(Gap.Observe(310 * Ms, true, true).m_Recovered);
}

TEST(ExPerfDiagnostics, PollPausesAndUndrainedQueuesSuppressDeliveryAttribution)
{
	CExPerfSnapshotGap Gap;
	constexpr int64_t Ms = 1'000'000;
	Gap.Observe(10 * Ms, true, true);
	const auto Paused = Gap.Observe(150 * Ms, false, true);
	EXPECT_EQ(Paused.m_PollGapNs, 140 * Ms);
	EXPECT_FALSE(Paused.m_Stalled);
	Gap.Observe(160 * Ms, false, false);
	for(int PollMs = 170; PollMs < 280; PollMs += 10)
		EXPECT_FALSE(Gap.Observe(PollMs * Ms, false, true).m_Stalled);
	EXPECT_TRUE(Gap.Observe(280 * Ms, false, true).m_Stalled);
	Gap = {};
	EXPECT_FALSE(Gap.Stalled());
	EXPECT_FALSE(Gap.Observe(290 * Ms, false, true).m_Recovered);
}

TEST(ExPerfDiagnostics, WireMessageKeepsTheSystemBitAndMessageId)
{
	CPacker Packet;
	Packet.Reset();
	Packet.AddInt((4 << 1) | 1);
	const auto System = ExPerfWireMessage(Packet.Data(), Packet.Size());
	EXPECT_EQ(System.m_Id, 4);
	EXPECT_EQ(System.m_System, 1);

	Packet.Reset();
	Packet.AddInt(128 << 1);
	const auto Game = ExPerfWireMessage(Packet.Data(), Packet.Size());
	EXPECT_EQ(Game.m_Id, 128);
	EXPECT_EQ(Game.m_System, 0);
}

TEST(ExPerfDiagnostics, InvalidWireHeaderDoesNotInventAMessageId)
{
	const unsigned char aTruncated[] = {0x80};
	const auto Truncated = ExPerfWireMessage(aTruncated, sizeof(aTruncated));
	EXPECT_EQ(Truncated.m_Id, -1);
	EXPECT_EQ(Truncated.m_System, -1);
	EXPECT_EQ(ExPerfWireMessage(nullptr, 0).m_Id, -1);
	EXPECT_EQ(ExPerfWireMessage(aTruncated, 0).m_Id, -1);

	CPacker Packet;
	Packet.Reset();
	Packet.AddInt(-1);
	EXPECT_EQ(ExPerfWireMessage(Packet.Data(), Packet.Size()).m_Id, -1);
}

TEST(ExPerfDiagnostics, SensitiveConfigIsDetectedByAnyKeywordPart)
{
	// 名单是子串匹配：密码/密钥类配置无论前缀如何都应命中。
	const char *apSensitive[] = {
		"ex_map_upload_token",
		"ex_netease_cookie",
		"ex_llm_key_openai",
		"ex_libre_key",
		"ex_sp_dc",
		"ex_translate_api_key",
		"ex_apikey",
		"ex_authorization_header",
		"ex_client_secret",
		"ex_server_password",
	};
	for(const char *pName : apSensitive)
		EXPECT_TRUE(ExPerfSensitiveConfig(pName)) << pName;

	// 非敏感配置不得被误判（否则日志会失去诊断价值）。
	const char *apPlain[] = {
		"ex_perf_debug",
		"ex_ui_corner_curve",
		"ex_monitoring_hud_opacity",
		"cl_show_perf",
		"tc_hook_coll_alpha",
	};
	for(const char *pName : apPlain)
		EXPECT_FALSE(ExPerfSensitiveConfig(pName)) << pName;
}

TEST(ExPerfDiagnostics, SensitiveConfigMatchingIsCaseInsensitive)
{
	EXPECT_TRUE(ExPerfSensitiveConfig("ex_upload_TOKEN"));
	EXPECT_TRUE(ExPerfSensitiveConfig("EX_Upload_Password"));
	EXPECT_TRUE(ExPerfSensitiveConfig("ex_AUTHORIZATION"));
}

TEST(ExPerfDiagnostics, ConfigOwnerSplitsExClientTClientAndDdnet)
{
	EXPECT_STREQ(ExPerfConfigOwner("ex_monitoring_hud_opacity"), "exclient");
	EXPECT_STREQ(ExPerfConfigOwner("cl_show_perf"), "ddnet");
	// 未知名字归为 ddnet，而不是留空。
	EXPECT_STREQ(ExPerfConfigOwner("ex_definitely_not_a_real_variable"), "ddnet");
}

TEST(ExPerfDiagnostics, JsonStringIsQuotedAndEscapesInnerQuotesAndBackslashes)
{
	const std::string Plain = ExPerfJsonString("abc");
	EXPECT_EQ(Plain, "\"abc\"");

	const std::string Escaped = ExPerfJsonString("he\"llo\\");
	EXPECT_EQ(Escaped.front(), '"');
	EXPECT_EQ(Escaped.back(), '"');
	// 内层引号与反斜杠都必须被转义，否则写入的 JSON 行会损坏。
	EXPECT_NE(Escaped.find("\\\""), std::string::npos);
	EXPECT_NE(Escaped.find("\\\\"), std::string::npos);
}

TEST(ExPerfDiagnostics, ConfigValueIsSplitIntoAtMost128ByteChunks)
{
	const std::string Short = "value";
	const auto vShortChunks = ExPerfConfigChunks(Short);
	ASSERT_EQ(vShortChunks.size(), 1u);
	EXPECT_EQ(vShortChunks[0], Short);

	// 300 字节 -> 128 + 128 + 44。
	const std::string Long(300, 'x');
	const auto vLongChunks = ExPerfConfigChunks(Long);
	ASSERT_EQ(vLongChunks.size(), 3u);
	EXPECT_EQ(vLongChunks[0].size(), 128u);
	EXPECT_EQ(vLongChunks[1].size(), 128u);
	EXPECT_EQ(vLongChunks[2].size(), 44u);
}

TEST(ExPerfDiagnostics, ConfigChunksNeverSplitAUtf8Character)
{
	// 每个汉字 3 字节；128 不是 3 的倍数，切分必须回退到字符边界。
	std::string Value;
	for(int i = 0; i < 60; ++i)
		Value += "测";
	const auto vChunks = ExPerfConfigChunks(Value);

	ASSERT_GT(vChunks.size(), 1u);
	std::string Rebuilt;
	for(const std::string &Chunk : vChunks)
	{
		ASSERT_FALSE(Chunk.empty());
		// 块首不得是续接字节（0b10xxxxxx），块尾也不得留下不完整序列。
		EXPECT_NE((unsigned char)Chunk.front() & 0xc0, 0x80);
		Rebuilt += Chunk;
	}
	// 分块是划分而非丢弃：拼回必须与原文一致。
	EXPECT_EQ(Rebuilt, Value);
}

TEST(ExPerfDiagnostics, EmptyConfigValueStillProducesOneChunk)
{
	// 记录当前行为：空值也会产出 1 个空块（写入端据此仍会输出一条事件）。
	const auto vChunks = ExPerfConfigChunks("");
	ASSERT_EQ(vChunks.size(), 1u);
	EXPECT_TRUE(vChunks[0].empty());
}

TEST(ExPerfDiagnostics, FrameBatchKeepsFastAndSlowFramesAndFlushesTail)
{
	CExPerfFrameBatch Batch;
	EXPECT_FALSE(Batch.Record(10, 0.5));
	EXPECT_FALSE(Batch.Record(11, 20.0));
	EXPECT_EQ(Batch.Count(), 2u);
	const std::string Payload = Batch.TakeFields();
	EXPECT_NE(Payload.find("\"frames\":[10,11]"), std::string::npos);
	EXPECT_NE(Payload.find("\"durations_ms\":[0.500,20.000]"), std::string::npos);
	EXPECT_EQ(Batch.Count(), 0u);
	EXPECT_FALSE(Batch.Record(12, -1.0));
	EXPECT_EQ(Batch.Count(), 0u);
}

TEST(ExPerfDiagnostics, FrameBatchAutomaticallyFlushesCapacityAndElapsedTime)
{
	CExPerfFrameBatch Batch;
	for(uint64_t Frame = 1; Frame < 64; ++Frame)
		EXPECT_FALSE(Batch.Record(Frame, 0.5));
	EXPECT_TRUE(Batch.Record(64, 0.5));
	EXPECT_EQ(Batch.Count(), 64u);
	Batch.TakeFields();
	EXPECT_TRUE(Batch.Record(65, 1000.0));
	EXPECT_EQ(Batch.Count(), 1u);
}

TEST(ExPerfDiagnostics, ReopeningStartsIndependentSessions)
{
	const uint64_t Original = ExPerfSessionId();
	ExPerfBeginSession();
	const uint64_t First = ExPerfSessionId();
	ExPerfBeginSession();
	EXPECT_GT(First, Original);
	EXPECT_GT(ExPerfSessionId(), First);
}

TEST(ExPerfDiagnostics, DetailBudgetReportsAndConsumesDroppedRecords)
{
	CExPerfDetailBudget Budget;
	for(int i = 0; i < CExPerfDetailBudget::LIMIT; ++i)
		EXPECT_TRUE(Budget.Allow(1));
	EXPECT_FALSE(Budget.Allow(1));
	EXPECT_FALSE(Budget.Allow(1));
	EXPECT_EQ(Budget.TakeDropped(), 2u);
	EXPECT_EQ(Budget.TakeDropped(), 0u);
	EXPECT_TRUE(Budget.Allow(2));
}

TEST(ExPerfDiagnostics, ConfigValueSerializationKeepsNumericTypesAndRedactsSecrets)
{
	int IntValue = 7;
	SIntConfigVariable IntVar(nullptr, "ex_test_count", SConfigVariable::VAR_INT, CFGFLAG_CLIENT, "", "", &IntValue, 3, 0, 10);
	// 配置变量构造会写入默认值，随后模拟用户修改。
	IntValue = 7;
	const auto Value = ExPerfReadConfigValue(IntVar);
	EXPECT_EQ(Value.m_Value, "7");
	EXPECT_EQ(Value.m_Type, "int");
	EXPECT_FALSE(Value.m_IsDefault);
	IntValue = 3;
	EXPECT_TRUE(ExPerfReadConfigValue(IntVar).m_IsDefault);
	unsigned ColorValue = 0;
	SColorConfigVariable ColorVar(nullptr, "ex_test_color", SConfigVariable::VAR_COLOR, CFGFLAG_CLIENT, "", "", &ColorValue, 0xffffffffu);
	EXPECT_EQ(ExPerfReadConfigValue(ColorVar).m_Value, "4294967295");
	char aString[256] = "private-value";
	char aOldString[256] = "";
	SStringConfigVariable StringVar(nullptr, "ex_test_token", SConfigVariable::VAR_STRING, CFGFLAG_CLIENT, "", "", aString, "default-secret", sizeof(aString), aOldString);
	EXPECT_TRUE(ExPerfReadConfigValue(StringVar).m_Redacted);
	EXPECT_EQ(ExPerfReadConfigValue(StringVar).m_Value, "<redacted>");
}

TEST(ExPerfDiagnostics, JsonEscapeBufferAcceptsLargestIntRepresentableLength)
{
	const size_t MaximumLength = (static_cast<size_t>(std::numeric_limits<int>::max()) - 1) / 6;
	EXPECT_LE(ExPerfJsonBufferSize(MaximumLength), static_cast<size_t>(std::numeric_limits<int>::max()));
	EXPECT_THROW(ExPerfJsonBufferSize(MaximumLength + 1), std::length_error);
}

TEST(ExPerfDiagnostics, JsonEscapeBufferRejectsSizeOverflowBeforeAllocating)
{
	EXPECT_EQ(ExPerfJsonBufferSize(0), 1u);
	EXPECT_THROW(ExPerfJsonBufferSize(std::numeric_limits<size_t>::max()), std::length_error);
}

TEST(ExSettingsTextGapSampler, AlternatingBucketsKeepOnlyTheirFirstSample)
{
	CExSettingsTextGapSampler Sampler;
	EXPECT_TRUE(Sampler.Allow(1, 10, 0, 1, 2, 3, "missing", "not_built"));
	EXPECT_TRUE(Sampler.Allow(1, 10, 0, 1, 2, 3, "missing", "key_mismatch"));
	EXPECT_FALSE(Sampler.Allow(1, 10, 0, 1, 2, 3, "missing", "not_built"));
	EXPECT_FALSE(Sampler.Allow(1, 10, 0, 1, 2, 3, "missing", "key_mismatch"));
}

TEST(ExSettingsTextGapSampler, NewCoverageFrameAllowsAnotherSample)
{
	CExSettingsTextGapSampler Sampler;
	EXPECT_TRUE(Sampler.Allow(1, 10, 0, 1, 2, 3, "missing", "not_built"));
	EXPECT_TRUE(Sampler.Allow(1, 11, 0, 1, 2, 3, "missing", "not_built"));
	EXPECT_FALSE(Sampler.Allow(1, 11, 0, 1, 2, 3, "missing", "not_built"));
}

TEST(ExSettingsTextGapSampler, ReopenedSessionAllowsTheSameCoverageFrame)
{
	CExSettingsTextGapSampler Sampler;
	EXPECT_TRUE(Sampler.Allow(1, 10, 0, 1, 2, 3, "missing", "not_built"));
	EXPECT_TRUE(Sampler.Allow(2, 10, 0, 1, 2, 3, "missing", "not_built"));
	EXPECT_FALSE(Sampler.Allow(2, 10, 0, 1, 2, 3, "missing", "not_built"));
}

TEST(ExSettingsTextGapSampler, ScopeAndPageCoordinatesHaveIndependentSamples)
{
	CExSettingsTextGapSampler Sampler;
	EXPECT_TRUE(Sampler.Allow(1, 10, 0, 1, 2, 3, "missing", "not_built"));
	EXPECT_TRUE(Sampler.Allow(1, 10, 1, 1, 2, 3, "missing", "not_built"));
	EXPECT_TRUE(Sampler.Allow(1, 10, 0, 2, 2, 3, "missing", "not_built"));
	EXPECT_TRUE(Sampler.Allow(1, 10, 0, 1, 3, 3, "missing", "not_built"));
	EXPECT_TRUE(Sampler.Allow(1, 10, 0, 1, 2, 4, "missing", "not_built"));
	EXPECT_FALSE(Sampler.Allow(1, 10, 0, 1, 2, 3, "missing", "not_built"));
}

TEST(ExSettingsTextGapSampler, CopiesClassificationNamesInsteadOfBorrowingBuffers)
{
	CExSettingsTextGapSampler Sampler;
	char aReason[] = "missing";
	char aPlanStatus[] = "not_built";
	EXPECT_TRUE(Sampler.Allow(1, 10, 0, 1, 2, 3, aReason, aPlanStatus));
	aReason[0] = 'x';
	aPlanStatus[0] = 'x';
	EXPECT_FALSE(Sampler.Allow(1, 10, 0, 1, 2, 3, "missing", "not_built"));
	EXPECT_TRUE(Sampler.Allow(1, 10, 0, 1, 2, 3, aReason, aPlanStatus));
	EXPECT_TRUE(Sampler.Allow(1, 10, 0, 1, 2, 3, "style", "not_built"));
}

TEST(ExSettingsTextGapSampler, FullCapacitySuppressesNewBucketsUntilTheNextFrame)
{
	CExSettingsTextGapSampler Sampler;
	for(size_t Page = 0; Page < CExSettingsTextGapSampler::MAX_BUCKETS; ++Page)
		EXPECT_TRUE(Sampler.Allow(1, 10, 0, (int)Page, 2, 3, "missing", "not_built")) << Page;
	EXPECT_FALSE(Sampler.Allow(1, 10, 0, 1000, 2, 3, "missing", "not_built"));
	EXPECT_FALSE(Sampler.Allow(1, 10, 0, 0, 2, 3, "missing", "not_built"));
	EXPECT_TRUE(Sampler.Allow(1, 11, 0, 1000, 2, 3, "missing", "not_built"));
}

TEST(ExSettingsTextGapSampler, MissingNamesShareTheUnknownClassification)
{
	CExSettingsTextGapSampler Sampler;
	EXPECT_TRUE(Sampler.Allow(1, 10, 0, 1, 2, 3, nullptr, nullptr));
	EXPECT_FALSE(Sampler.Allow(1, 10, 0, 1, 2, 3, "unknown", "unknown"));
}

TEST(ExSettingsTextGapSampler, OversizedClassificationIsDroppedWithoutConsumingCapacity)
{
	CExSettingsTextGapSampler Sampler;
	const std::string LongName(32, 'a');
	EXPECT_FALSE(Sampler.Allow(1, 10, 0, 1, 2, 3, LongName.c_str(), "not_built"));
	EXPECT_FALSE(Sampler.Allow(1, 10, 0, 1, 2, 3, "missing", LongName.c_str()));
	for(size_t Page = 0; Page < CExSettingsTextGapSampler::MAX_BUCKETS; ++Page)
		EXPECT_TRUE(Sampler.Allow(1, 10, 0, (int)Page, 2, 3, "missing", "not_built")) << Page;
}
