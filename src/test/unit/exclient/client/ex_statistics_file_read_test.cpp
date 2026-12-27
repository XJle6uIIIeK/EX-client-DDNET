#include <game/client/components/exclient/statistics_file.h>

#include <gtest/gtest.h>
#include <test/support/prediction_allocation_failure.h>

#include <cstdlib>
#include <cstring>
#include <iterator>
#include <limits>
#include <memory>
#include <new>
#include <string>
#include <string_view>

namespace
{
	using CRoot = std::unique_ptr<json_value, decltype(&json_value_free)>;
	constexpr char DOCUMENT[] = R"({"local":{"modes":[]},"remote":{}})";
	auto Reader(std::string_view Text)
	{
		return [Text](void **ppData, unsigned *pSize) {
			*ppData = std::malloc(Text.size() + 1);
			if(!*ppData)
				throw std::bad_alloc();
			if(!Text.empty())
				std::memcpy(*ppData, Text.data(), Text.size());
			static_cast<char *>(*ppData)[Text.size()] = '\0';
			*pSize = static_cast<unsigned>(Text.size());
			return IStorage::EReadFileResult::SUCCESS;
		};
	}
}

TEST(ExStatisticsDocumentRead, OnlyConfirmedMissingReturnsNotFound)
{
	const IStorage::EReadFileResult Results[] = {IStorage::EReadFileResult::NOT_FOUND, IStorage::EReadFileResult::IO_FAILURE, IStorage::EReadFileResult::UNSUPPORTED};
	for(const auto Result : Results)
	{
		SCOPED_TRACE(static_cast<int>(Result));
		json_value Dummy;
		json_value *pRoot = &Dummy;
		EXPECT_EQ(ExLoadStatisticsFile(&pRoot, [Result](void **, unsigned *) { return Result; }),
			Result == IStorage::EReadFileResult::NOT_FOUND ? EExStatisticsFileLoadResult::NOT_FOUND : EExStatisticsFileLoadResult::INVALID);
		EXPECT_EQ(pRoot, nullptr);
	}
}

TEST(ExStatisticsDocumentRead, ReaderExceptionDoesNotEscapeOrPublishRoot)
{
	json_value *pRoot = nullptr;
	EXPECT_EQ(ExLoadStatisticsFile(&pRoot, [](void **, unsigned *) -> IStorage::EReadFileResult { throw std::bad_alloc(); }), EExStatisticsFileLoadResult::INVALID);
	EXPECT_EQ(pRoot, nullptr);
}

TEST(ExStatisticsDocumentRead, ExceptionAfterBufferTransferDoesNotPublishPartialRoot)
{
	json_value *pRoot = nullptr;
	EXPECT_EQ(ExLoadStatisticsFile(&pRoot, [](void **ppData, unsigned *pSize) -> IStorage::EReadFileResult {
		Reader(DOCUMENT)(ppData, pSize);
		throw 7;
	}),
		EExStatisticsFileLoadResult::INVALID);
	EXPECT_EQ(pRoot, nullptr);
	ASSERT_EQ(ExLoadStatisticsFile(&pRoot, Reader(DOCUMENT)), EExStatisticsFileLoadResult::VALID);
	CRoot Root(pRoot, json_value_free);
	ASSERT_NE(Root, nullptr);
}

TEST(ExStatisticsDocumentRead, EmptyOrEmbeddedZeroInputIsInvalid)
{
	const std::string WithZero = std::string(DOCUMENT) + '\0' + DOCUMENT;
	const std::string_view Inputs[] = {"", WithZero};
	for(const auto Input : Inputs)
	{
		json_value *pRoot = nullptr;
		EXPECT_EQ(ExLoadStatisticsFile(&pRoot, Reader(Input)), EExStatisticsFileLoadResult::INVALID);
		EXPECT_EQ(pRoot, nullptr);
	}
}

TEST(ExStatisticsDocumentRead, FullMemberNameRequiredForDocumentSections)
{
	constexpr char INVALID[] = R"({"local\u0000other":{},"remote":{}})";
	json_value *pRoot = nullptr;
	EXPECT_EQ(ExLoadStatisticsFile(&pRoot, Reader(INVALID)), EExStatisticsFileLoadResult::INVALID);
	EXPECT_EQ(pRoot, nullptr);
	constexpr char VALID[] = R"({"local\u0000other":false,"local":{},"remote":{}})";
	ASSERT_EQ(ExLoadStatisticsFile(&pRoot, Reader(VALID)), EExStatisticsFileLoadResult::VALID);
	CRoot Root(pRoot, json_value_free);
	EXPECT_EQ(ex_json::Field(Root.get(), "local")->type, json_object);
}

TEST(ExStatisticsDocumentRead, NullOutputDoesNotInvokeReader)
{
	bool Called = false;
	EXPECT_EQ(ExLoadStatisticsFile(nullptr, [&Called](void **, unsigned *) { Called = true; return IStorage::EReadFileResult::NOT_FOUND; }), EExStatisticsFileLoadResult::INVALID);
	EXPECT_FALSE(Called);
}

TEST(ExStatisticsDocumentRead, EveryValidationAllocationFailureCanRetryWithoutPublishingRoot)
{
	int Failures = 0;
	bool Completed = false;
	for(size_t Budget = 0; Budget < 64; ++Budget)
	{
		SCOPED_TRACE(Budget);
		json_value *pRoot = nullptr;
		EExStatisticsFileLoadResult Result;
		bool Triggered;
		{
			CPredictionAllocationFailure Fault(Budget);
			Result = ExLoadStatisticsFile(&pRoot, Reader(DOCUMENT));
			Triggered = Fault.Triggered();
		}
		CRoot Root(pRoot, json_value_free);
		if(!Triggered)
		{
			EXPECT_EQ(Result, EExStatisticsFileLoadResult::VALID);
			EXPECT_NE(Root, nullptr);
			Completed = true;
			break;
		}
		++Failures;
		EXPECT_EQ(Result, EExStatisticsFileLoadResult::INVALID);
		EXPECT_EQ(Root, nullptr);
		ASSERT_EQ(ExLoadStatisticsFile(&pRoot, Reader(DOCUMENT)), EExStatisticsFileLoadResult::VALID);
		Root.reset(pRoot);
	}
	EXPECT_GT(Failures, 0);
	EXPECT_TRUE(Completed);
}

TEST(ExStatisticsStoredInteger, CanonicalDecimalStringsRestoreFullPrecision)
{
	const char *apJson[] = {"\"0\"", "\"9007199254740993\"", "\"9223372036854775807\""};
	const int64_t Expected[] = {0, INT64_C(9007199254740993), std::numeric_limits<int64_t>::max()};
	for(size_t Index = 0; Index < std::size(apJson); ++Index)
	{
		SCOPED_TRACE(apJson[Index]);
		CRoot Root(JsonParse(apJson[Index], std::strlen(apJson[Index])), json_value_free);
		int64_t Value = -1;
		ASSERT_TRUE(ExStatisticsNonNegativeInt64(Root.get(), Value));
		EXPECT_EQ(Value, Expected[Index]);
	}
}

TEST(ExStatisticsStoredInteger, LegacyJsonNumbersKeepExistingTruncation)
{
	CRoot Integer(JsonParse("42", 2), json_value_free);
	CRoot Decimal(JsonParse("42.75", 5), json_value_free);
	int64_t Value = -1;
	ASSERT_TRUE(ExStatisticsNonNegativeInt64(Integer.get(), Value));
	EXPECT_EQ(Value, 42);
	ASSERT_TRUE(ExStatisticsNonNegativeInt64(Decimal.get(), Value));
	EXPECT_EQ(Value, 42);
}

TEST(ExStatisticsStoredInteger, InvalidDecimalStringsLeaveOutputUnchanged)
{
	const char *apJson[] = {"\"\"", "\"-1\"", "\"+1\"", "\"01\"", "\" 1\"", "\"1.0\"", "\"9223372036854775808\"", "\"18446744073709551616\"", "\"12\\u0000other\""};
	for(const char *pJson : apJson)
	{
		SCOPED_TRACE(pJson);
		CRoot Root(JsonParse(pJson, std::strlen(pJson)), json_value_free);
		int64_t Value = 99;
		EXPECT_FALSE(ExStatisticsNonNegativeInt64(Root.get(), Value));
		EXPECT_EQ(Value, 99);
	}
}

TEST(ExStatisticsStoredInteger, InvalidNumericTypesLeaveOutputUnchanged)
{
	const char *apJson[] = {"-1", "9223372036854775808.0", "true", "null", "{}", "[]"};
	for(const char *pJson : apJson)
	{
		SCOPED_TRACE(pJson);
		CRoot Root(JsonParse(pJson, std::strlen(pJson)), json_value_free);
		int64_t Value = 99;
		EXPECT_FALSE(ExStatisticsNonNegativeInt64(Root.get(), Value));
		EXPECT_EQ(Value, 99);
	}
}

TEST(ExStatisticsSnapshotWriter, MatchesExistingJsonFormattingAndCanBeParsed)
{
	const auto Write = [](CJsonWriter &Writer) {
		Writer.BeginObject();
		Writer.WriteAttribute("local");
		Writer.BeginObject();
		Writer.WriteAttribute("mode");
		Writer.WriteStrValue("中文\n\"quote\"");
		Writer.EndObject();
		Writer.WriteAttribute("remote");
		Writer.BeginObject();
		Writer.EndObject();
		Writer.EndObject();
	};
	CJsonStringWriter Existing;
	CExStatisticsStringWriter Bounded;
	Write(Existing);
	Write(Bounded);
	const std::string Expected = Existing.GetOutputString();
	const std::string Output = Bounded.GetOutputString();
	EXPECT_EQ(Output, Expected);
	CRoot Root(ExParseStatisticsDocument(Output.data(), Output.size()), json_value_free);
	ASSERT_NE(Root, nullptr);
}

TEST(ExStatisticsSnapshotWriter, ExactBudgetIncludesEscapingAndFinalNewline)
{
	CExStatisticsStringWriter Writer(7);
	Writer.WriteStrValue("a\nb");
	EXPECT_EQ(Writer.GetOutputString(), "\"a\\nb\"\n");
}

TEST(ExStatisticsSnapshotWriter, MissingNewlineBudgetRejectsOutput)
{
	CExStatisticsStringWriter Writer(6);
	Writer.WriteStrValue("a\nb");
	EXPECT_THROW(Writer.GetOutputString(), std::length_error);
}

TEST(ExStatisticsSnapshotWriter, EscapeGrowthStopsAndFreshWriterCanRetry)
{
	CExStatisticsStringWriter Small(8);
	EXPECT_THROW(Small.WriteStrValue("many\nlines\n"), std::length_error);
	CExStatisticsStringWriter Retry(32);
	Retry.BeginObject();
	Retry.EndObject();
	EXPECT_EQ(Retry.GetOutputString(), "{\n}\n");
}

TEST(ExStatisticsSnapshotWriter, ZeroBudgetCannotBeginDocument)
{
	CExStatisticsStringWriter Writer(0);
	EXPECT_THROW(Writer.BeginObject(), std::length_error);
}

TEST(ExStatisticsDocumentRead, DenseUnknownArrayExceedsParserBudgetAndNextReadRecovers)
{
	std::string Text = R"({"local":{},"remote":{},"unused":[)";
	// 正文约32MiB，小节点解析树超过256MiB；未知字段也必须受解析预算约束。
	for(unsigned Index = 0; Index < 16 * 1024 * 1024; ++Index)
		Text += "0,";
	Text += "0]}";
	ASSERT_LT(Text.size(), EX_STATISTICS_MAX_FILE_BYTES);
	json_value *pRoot = nullptr;
	EXPECT_EQ(ExLoadStatisticsFile(&pRoot, Reader(Text)), EExStatisticsFileLoadResult::INVALID);
	EXPECT_EQ(pRoot, nullptr);
	ASSERT_EQ(ExLoadStatisticsFile(&pRoot, Reader(DOCUMENT)), EExStatisticsFileLoadResult::VALID);
	CRoot Root(pRoot, json_value_free);
	ASSERT_NE(Root, nullptr);
}
