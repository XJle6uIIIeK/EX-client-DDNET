#include <engine/client/ex_crash_report_marker.h>

#include <gtest/gtest.h>

#include <limits>
#include <string_view>

TEST(ExCrashReportBaseline, ReadsExistingPositiveDecimalFormat)
{
	EXPECT_EQ(ExCrashReportMarker::ParseStartedAt("1700000000\n"), 1700000000LL);
	EXPECT_EQ(ExCrashReportMarker::ParseStartedAt("1"), 1);
}

TEST(ExCrashReportBaseline, KeepsDecimalWhitespacePlusAndLeadingZeroes)
{
	EXPECT_EQ(ExCrashReportMarker::ParseStartedAt("\t +123 \r\n"), 123);
	EXPECT_EQ(ExCrashReportMarker::ParseStartedAt("\v\f+123\f\v\n"), 123);
	EXPECT_EQ(ExCrashReportMarker::ParseStartedAt("000123"), 123);
}

TEST(ExCrashReportBaseline, AcceptsTheMaximumPositiveSignedTimestamp)
{
	EXPECT_EQ(ExCrashReportMarker::ParseStartedAt("9223372036854775807\n"), std::numeric_limits<int64_t>::max());
}

TEST(ExCrashReportBaseline, RejectsNumericOverflowWithoutPublishingSaturatedTimestamp)
{
	EXPECT_FALSE(ExCrashReportMarker::ParseStartedAt("9223372036854775808"));
	EXPECT_FALSE(ExCrashReportMarker::ParseStartedAt("18446744073709551615"));
	EXPECT_FALSE(ExCrashReportMarker::ParseStartedAt("-9223372036854775809"));
}

TEST(ExCrashReportBaseline, RejectsNonpositiveTimestamps)
{
	EXPECT_FALSE(ExCrashReportMarker::ParseStartedAt("0\n"));
	EXPECT_FALSE(ExCrashReportMarker::ParseStartedAt("-1\n"));
	EXPECT_FALSE(ExCrashReportMarker::ParseStartedAt("-9223372036854775808"));
}

TEST(ExCrashReportBaseline, RejectsEmptyOrWhitespaceOnlyText)
{
	EXPECT_FALSE(ExCrashReportMarker::ParseStartedAt(""));
	EXPECT_FALSE(ExCrashReportMarker::ParseStartedAt(" \t\r\n"));
	EXPECT_FALSE(ExCrashReportMarker::ParseStartedAt("+"));
}

TEST(ExCrashReportBaseline, RequiresTheWholeTrimmedValueToBeOneDecimalInteger)
{
	for(const auto *pText : {"123suffix", "123 456", "123\n456", "0x123", "123.0", "++123"})
	{
		SCOPED_TRACE(pText);
		EXPECT_FALSE(ExCrashReportMarker::ParseStartedAt(pText));
	}
}

TEST(ExCrashReportBaseline, EmbeddedNullDoesNotHideTrailingBytes)
{
	const char aText[] = "123\0suffix";
	EXPECT_FALSE(ExCrashReportMarker::ParseStartedAt(std::string_view(aText, sizeof(aText) - 1)));
}

TEST(ExCrashReportBaseline, InvalidBytesAreNotAcceptedAsWhitespaceOrDigits)
{
	EXPECT_FALSE(ExCrashReportMarker::ParseStartedAt("\xff"
							 "123"));
	EXPECT_FALSE(ExCrashReportMarker::ParseStartedAt("\xc2\xa0"
							 "123"));
}
