#include <game/client/components/exclient/ex_json_fields.h>

#include <gtest/gtest.h>

#include <string>

namespace
{
	json_value String(std::string &Text)
	{
		json_value Value;
		Value.type = json_string;
		Value.u.string.ptr = Text.data();
		Value.u.string.length = static_cast<unsigned>(Text.size());
		return Value;
	}
}

TEST(ExJsonTextEquals, CompleteAsciiUnicodeAndEmptyStringsCanMatch)
{
	for(std::string Text : {"one:8303", "中文😀", ""})
	{
		SCOPED_TRACE(Text);
		const auto Value = String(Text);
		EXPECT_TRUE(ex_json::TextEquals(&Value, Text.c_str()));
	}
}

TEST(ExJsonTextEquals, NullSuffixCannotMatchPrefix)
{
	std::string Text("one\0extra", 9);
	const auto Value = String(Text);
	EXPECT_FALSE(ex_json::TextEquals(&Value, "one"));
	EXPECT_FALSE(ex_json::TextEquals(&Value, Text.c_str()));
}

TEST(ExJsonTextEquals, DifferentLengthCaseAndWhitespaceDoNotMatch)
{
	std::string Text = "one:8303";
	const auto Value = String(Text);
	for(const char *pExpected : {"one", "one:8303/", "ONE:8303", " one:8303", "one:8303 "})
	{
		SCOPED_TRACE(pExpected);
		EXPECT_FALSE(ex_json::TextEquals(&Value, pExpected));
	}
}

TEST(ExJsonTextEquals, InvalidUtf8CannotMatchEvenIdenticalBytes)
{
	for(std::string Text : {"\x80", "\xe4\xbd", "\xc0\xaf", "\xed\xa0\x80"})
	{
		SCOPED_TRACE(::testing::PrintToString(Text));
		const auto Value = String(Text);
		EXPECT_FALSE(ex_json::TextEquals(&Value, Text.c_str()));
	}
}

TEST(ExJsonTextEquals, MissingWrongTypeOrNullStorageDoesNotMatch)
{
	EXPECT_FALSE(ex_json::TextEquals(nullptr, ""));
	json_value Value;
	Value.type = json_integer;
	EXPECT_FALSE(ex_json::TextEquals(&Value, ""));
	Value.type = json_string;
	EXPECT_FALSE(ex_json::TextEquals(&Value, ""));
}

TEST(ExJsonTextEquals, NullExpectedStringDoesNotMatch)
{
	std::string Text;
	const auto Value = String(Text);
	EXPECT_FALSE(ex_json::TextEquals(&Value, nullptr));
}
