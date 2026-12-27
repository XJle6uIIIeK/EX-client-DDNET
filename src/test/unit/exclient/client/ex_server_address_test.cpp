#include <game/client/components/exclient/exclient_utils.h>

#include <gtest/gtest.h>

#include <string>

TEST(ExServerAddress, NullEmptyAndWhitespaceReturnEmpty)
{
	EXPECT_TRUE(NormalizeExServerAddress(nullptr).empty());
	for(const char *pText : {"", " ", "\t\r\n\v\f"})
	{
		SCOPED_TRACE(pText);
		EXPECT_TRUE(NormalizeExServerAddress(pText).empty());
	}
}

TEST(ExServerAddress, DnsAndIpv4KeepExistingCaseAndPortCanonicalization)
{
	EXPECT_EQ(NormalizeExServerAddress("Example.COM:08303"), "example.com:8303");
	EXPECT_EQ(NormalizeExServerAddress("127.0.0.1:00080"), "127.0.0.1:80");
	EXPECT_EQ(NormalizeExServerAddress("Example.COM"), "example.com");
}

TEST(ExServerAddress, Ipv6BracketedAndBareFormsKeepExistingOutput)
{
	EXPECT_EQ(NormalizeExServerAddress("[2001:DB8::1]:08303"), "[2001:db8::1]:8303");
	EXPECT_EQ(NormalizeExServerAddress("2001:DB8::1"), "[2001:db8::1]");
	EXPECT_EQ(NormalizeExServerAddress("[::1]"), "[::1]");
}

TEST(ExServerAddress, OuterWhitespaceSchemeDotsAndSlashesKeepExistingOrder)
{
	EXPECT_EQ(NormalizeExServerAddress(" \tWS://EXAMPLE.COM.:08303///\r\n"), "example.com:8303");
	EXPECT_EQ(NormalizeExServerAddress("HTTPS://Example.COM...///"), "example.com");
}

TEST(ExServerAddress, ExistingPortBoundariesArePreserved)
{
	EXPECT_EQ(NormalizeExServerAddress("one:1"), "one:1");
	EXPECT_EQ(NormalizeExServerAddress("one:65535"), "one:65535");
	for(const char *pText : {"one:0", "one:65536", "one:not-a-port", "one:-1", "one:999999999999999999999999999999999999"})
	{
		SCOPED_TRACE(pText);
		EXPECT_TRUE(NormalizeExServerAddress(pText).empty());
	}
}

TEST(ExServerAddress, ExistingMalformedHostCasesRemainEmpty)
{
	for(const char *pText : {"[::1", ":8303", ".", "///", "ws://"})
	{
		SCOPED_TRACE(pText);
		EXPECT_TRUE(NormalizeExServerAddress(pText).empty());
	}
}

TEST(ExServerAddress, LongLeadingWhitespaceKeepsCanonicalAddress)
{
	const std::string Text = std::string(128 * 1024, ' ') + "EXAMPLE.COM:08303/";
	EXPECT_EQ(NormalizeExServerAddress(Text.c_str()), "example.com:8303");
}

TEST(ExServerAddress, LongTrailingWhitespaceAndSlashesKeepCanonicalAddress)
{
	const std::string Text = "EXAMPLE.COM:08303" + std::string(64 * 1024, '/') + std::string(64 * 1024, '\t');
	EXPECT_EQ(NormalizeExServerAddress(Text.c_str()), "example.com:8303");
}

TEST(ExServerAddress, LargeWhitespaceOnlyInputReturnsEmpty)
{
	const std::string Text(128 * 1024, ' ');
	EXPECT_TRUE(NormalizeExServerAddress(Text.c_str()).empty());
}
