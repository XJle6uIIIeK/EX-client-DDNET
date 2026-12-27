#include <game/client/components/exclient/map_download_index.h>

#include <gtest/gtest.h>

#include <string>
#include <vector>

TEST(ExMapDownloadIndexSelection, KeepsTheExactMapWhenAnotherMapHasTheSamePrefix)
{
	const std::vector<std::string> vHrefs = {
		"Map_50c7e9ad.map",
		"Map_Extended_50c7e9ad_bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb.map",
	};

	EXPECT_EQ(ExSelectMapDownloadHref(vHrefs, "Map_"), "Map_50c7e9ad.map");
}

TEST(ExMapDownloadIndexSelection, MissingExactMapDoesNotReturnAnotherMap)
{
	const std::vector<std::string> vHrefs = {"Map_Extended_50c7e9ad.map"};

	EXPECT_TRUE(ExSelectMapDownloadHref(vHrefs, "Map_").empty());
}

TEST(ExMapDownloadIndexSelection, PrefersTheLongestSupportedHashSuffix)
{
	const std::string Name = "Map%20One_";
	const std::string Sha = "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb";
	const std::vector<std::string> vHrefs = {Name + "50c7e9ad.map", Name + "50c7e9ad_" + Sha + ".map", Name + Sha + ".map"};

	EXPECT_EQ(ExSelectMapDownloadHref(vHrefs, Name), Name + "50c7e9ad_" + Sha + ".map");
}
