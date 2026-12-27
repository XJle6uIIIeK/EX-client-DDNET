#include <game/client/components/exclient/map_tags.h>

#include <gtest/gtest.h>

#include <set>
#include <string>

namespace
{
	std::string Snapshot(const char *pTags, bool Eligible = true)
	{
		return std::string("{\"ok\":true,\"community\":\"ddnet\",\"map\":\"Lighthouse\",\"player\":\"Alice\",\"eligibility_error\":\"\",\"eligible\":") + (Eligible ? "true" : "false") + ",\"tags\":[" + pTags + "]}";
	}
}

TEST(ExMapTags, CountsUnicodeCharactersInsteadOfUtf8Bytes)
{
	EXPECT_TRUE(ExMapTags::ValidTag("一二三四五六七八九十"));
	EXPECT_FALSE(ExMapTags::ValidTag("一二三四五六七八九十一"));
	EXPECT_TRUE(ExMapTags::ValidTag("Gores"));
	EXPECT_FALSE(ExMapTags::ValidTag(""));
	EXPECT_FALSE(ExMapTags::ValidTag("bad\ntext"));
	EXPECT_FALSE(ExMapTags::ValidTag("\xff"));
}

TEST(ExMapTags, ReadsApprovedCapsuleCountAndOwnSupport)
{
	const auto Json = Snapshot("{\"id\":\"id-1\",\"text\":\"这是好图\",\"color\":3,\"count\":99,\"voted\":true}");
	ExMapTags::SSnapshot Parsed;
	ASSERT_TRUE(ExMapTags::ParseSnapshot(Json.data(), Json.size(), Parsed));
	ASSERT_EQ(Parsed.m_vTags.size(), 1u);
	EXPECT_EQ(Parsed.m_vTags[0].m_Text, "这是好图");
	EXPECT_EQ(Parsed.m_vTags[0].m_Count, 99);
	EXPECT_TRUE(Parsed.m_vTags[0].m_Voted);
	EXPECT_TRUE(Parsed.m_Eligible);
	EXPECT_EQ(Parsed.m_Map, "Lighthouse");
}

TEST(ExMapTags, RejectsDuplicateColorsWithoutReplacingPublishedSnapshot)
{
	const auto Json = Snapshot("{\"id\":\"a\",\"text\":\"Hook\",\"color\":1,\"count\":1,\"voted\":false},{\"id\":\"b\",\"text\":\"fly\",\"color\":1,\"count\":2,\"voted\":false}");
	ExMapTags::SSnapshot Parsed;
	Parsed.m_Map = "previous";
	EXPECT_FALSE(ExMapTags::ParseSnapshot(Json.data(), Json.size(), Parsed));
	EXPECT_EQ(Parsed.m_Map, "previous");
}

TEST(ExMapTags, RejectsNegativeCountsAndOversizedLabels)
{
	for(const char *pTag : {"{\"id\":\"a\",\"text\":\"Hook\",\"color\":0,\"count\":-1,\"voted\":false}", "{\"id\":\"a\",\"text\":\"abcdefghijk\",\"color\":0,\"count\":1,\"voted\":false}"})
	{
		const auto Json = Snapshot(pTag);
		ExMapTags::SSnapshot Parsed;
		EXPECT_FALSE(ExMapTags::ParseSnapshot(Json.data(), Json.size(), Parsed));
	}
}

TEST(ExMapTags, SpectatorsWithoutCompletionCanReadEmptyTags)
{
	const auto Json = Snapshot("", false);
	ExMapTags::SSnapshot Parsed;
	ASSERT_TRUE(ExMapTags::ParseSnapshot(Json.data(), Json.size(), Parsed));
	EXPECT_FALSE(Parsed.m_Eligible);
	EXPECT_TRUE(Parsed.m_vTags.empty());
}

TEST(ExMapTags, EveryStoredColorHasDistinctStableHue)
{
	std::set<float> Hues;
	for(int Color = 0; Color < ExMapTags::MAX_TAGS; ++Color)
	{
		const float Hue = ExMapTags::ColorHue(Color);
		EXPECT_GE(Hue, 0.0f);
		EXPECT_LT(Hue, 1.0f);
		EXPECT_TRUE(Hues.insert(Hue).second);
		EXPECT_EQ(Hue, ExMapTags::ColorHue(Color));
	}
}
