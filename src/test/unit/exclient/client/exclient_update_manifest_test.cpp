// 请抬头享受阳光｜日子很好 我很我---------致咩子
#include <base/system.h>

#include <engine/shared/jsonwriter.h>

#include <game/client/components/exclient/update_manifest.h>

#include <gtest/gtest.h>

#include <utility>

TEST(ExClientUpdateStatus, OpeningAfterCancelledCheckDoesNotRestartIt)
{
	EXPECT_TRUE(ShouldStartExClientUpdateCheckOnOpen(false, false, false, false));
	EXPECT_FALSE(ShouldStartExClientUpdateCheckOnOpen(true, false, false, false));
	EXPECT_FALSE(ShouldStartExClientUpdateCheckOnOpen(false, true, false, false));
	EXPECT_FALSE(ShouldStartExClientUpdateCheckOnOpen(false, false, true, false));
	EXPECT_FALSE(ShouldStartExClientUpdateCheckOnOpen(false, false, false, true));
}

TEST(ExClientUpdateStatus, DownloadCompletionWaitsForVerificationAndPreparation)
{
	EXPECT_EQ(ResolveExClientUpdateStatus(false, true, false, false, false, false, false, true, true), EExClientUpdateStatus::SELECTING_SOURCE);
	EXPECT_EQ(ResolveExClientUpdateStatus(false, true, true, false, false, false, false, true, true), EExClientUpdateStatus::DOWNLOADING);
	EXPECT_EQ(ResolveExClientUpdateStatus(false, true, true, true, false, false, false, true, true), EExClientUpdateStatus::VERIFYING);
	EXPECT_EQ(ResolveExClientUpdateStatus(false, false, false, false, true, false, false, true, true), EExClientUpdateStatus::READY);
	EXPECT_EQ(ResolveExClientUpdateStatus(false, false, false, false, true, true, false, true, true), EExClientUpdateStatus::INSTALLING);
}

TEST(ExClientUpdateStatus, CheckDistinguishesAvailableReleaseFromCurrentVersion)
{
	EXPECT_EQ(ResolveExClientUpdateStatus(false, false, false, false, false, false, false, false, false), EExClientUpdateStatus::IDLE);
	EXPECT_EQ(ResolveExClientUpdateStatus(true, false, false, false, false, false, false, false, false), EExClientUpdateStatus::CHECKING);
	EXPECT_EQ(ResolveExClientUpdateStatus(false, false, false, false, false, false, false, true, true), EExClientUpdateStatus::AVAILABLE);
	EXPECT_EQ(ResolveExClientUpdateStatus(false, false, false, false, false, false, false, true, false), EExClientUpdateStatus::CURRENT);
}

TEST(ExClientUpdateStatus, FailureOverridesStaleMetadataAndRetryOverridesFailure)
{
	EXPECT_EQ(ResolveExClientUpdateStatus(false, false, false, false, false, false, true, true, true), EExClientUpdateStatus::FAILED);
	EXPECT_EQ(ResolveExClientUpdateStatus(true, false, false, false, false, false, true, true, true), EExClientUpdateStatus::CHECKING);
	EXPECT_EQ(ResolveExClientUpdateStatus(false, true, true, false, false, false, true, true, true), EExClientUpdateStatus::DOWNLOADING);
}

TEST(ExClientUpdateAction, MetadataWithoutNewVersionOnlyOffersCheck)
{
	EXPECT_EQ(ResolveExClientUpdateAction(false, false, true, false, false), EExClientUpdateAction::CHECK);
	EXPECT_EQ(ResolveExClientUpdateAction(false, false, false, false, true), EExClientUpdateAction::CHECK);
}

TEST(ExClientUpdateAction, CompatibleNewVersionOffersDownloadBeforeInstall)
{
	EXPECT_EQ(ResolveExClientUpdateAction(false, false, true, false, true), EExClientUpdateAction::DOWNLOAD);
	EXPECT_EQ(ResolveExClientUpdateAction(true, false, true, false, true), EExClientUpdateAction::CANCEL);
	EXPECT_EQ(ResolveExClientUpdateAction(false, true, true, false, true), EExClientUpdateAction::INSTALL);
}

TEST(ExClientUpdateAutoHint, DistinguishesAutoCheckFromInstallOnExit)
{
	// 两个开关独立：只开自动检查时标题栏只能说「在查版本」，不能说成会自动下载安装。
	EXPECT_EQ(ResolveExClientUpdateAutoHint(true, false, false), EExClientUpdateAutoHint::AUTO_CHECK);
	EXPECT_EQ(ResolveExClientUpdateAutoHint(false, true, false), EExClientUpdateAutoHint::INSTALL_ON_EXIT);
	EXPECT_EQ(ResolveExClientUpdateAutoHint(true, true, false), EExClientUpdateAutoHint::AUTO_CHECK_AND_INSTALL_ON_EXIT);
	EXPECT_EQ(ResolveExClientUpdateAutoHint(false, false, false), EExClientUpdateAutoHint::NONE);
	// 下载中优先于开关说明，且手动下载时也提示（与自动检查无关）。
	EXPECT_EQ(ResolveExClientUpdateAutoHint(true, true, true), EExClientUpdateAutoHint::DOWNLOADING);
	EXPECT_EQ(ResolveExClientUpdateAutoHint(false, false, true), EExClientUpdateAutoHint::DOWNLOADING);
}

TEST(ExClientUpdateAction, FailureOffersRetryAndRecoveredMetadataOffersDownload)
{
	EXPECT_EQ(ResolveExClientUpdateAction(false, false, true, true, true), EExClientUpdateAction::RETRY);
	EXPECT_EQ(ResolveExClientUpdateAction(false, false, true, false, true), EExClientUpdateAction::DOWNLOAD);
}

namespace
{
	void WriteRelease(CJsonWriter &Writer, const char *pTag, bool Prerelease, bool Draft = false, bool Complete = true)
	{
		Writer.BeginObject();
		Writer.WriteAttribute("tag_name");
		Writer.WriteStrValue(pTag);
		Writer.WriteAttribute("draft");
		Writer.WriteBoolValue(Draft);
		Writer.WriteAttribute("prerelease");
		Writer.WriteBoolValue(Prerelease);
		Writer.WriteAttribute("assets");
		Writer.BeginArray();
		for(const char *pName : {"ExClient-windows.zip", "ExClient-windows.zip.sig", "ExClient-windows-update.json", "ExClient-windows-update.json.sig"})
		{
			if(!Complete)
				break;
			Writer.BeginObject();
			Writer.WriteAttribute("name");
			Writer.WriteStrValue(pName);
			Writer.WriteAttribute("browser_download_url");
			const std::string Url = std::string("https://github.com/wxj881027/QmClient/releases/download/") + pTag + "/" + pName;
			Writer.WriteStrValue(Url.c_str());
			Writer.EndObject();
		}
		Writer.EndArray();
		Writer.EndObject();
	}
}

TEST(ExClientUpdateManifest, AcceptsSignedManifestShapeForNewerStableVersion)
{
	const char *pJson = R"({"schema":1,"version":"2.80.0","package":{"name":"ExClient-windows.zip","size":123,"sha256":"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"},"files":[]})";
	SExClientUpdateManifest Manifest;
	char aError[256];
	ASSERT_TRUE(ParseExClientUpdateManifest(pJson, str_length(pJson), "2.79.21", Manifest, aError, sizeof(aError))) << aError;
	EXPECT_STREQ(Manifest.m_aVersion, "2.80.0");
	EXPECT_EQ(Manifest.m_PackageSize, 123);
}

TEST(ExClientUpdateManifest, RejectsUnexpectedAssetOrInvalidHash)
{
	for(const char *pJson : {
		    R"({"schema":1,"version":"2.80.0","package":{"name":"other.zip","size":123,"sha256":"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"},"files":[]})",
		    R"({"schema":1,"version":"2.80.0","package":{"name":"ExClient-windows.zip","size":123,"sha256":"not-a-hash"},"files":[]})"})
	{
		SExClientUpdateManifest Manifest;
		char aError[256];
		EXPECT_FALSE(ParseExClientUpdateManifest(pJson, str_length(pJson), "2.79.21", Manifest, aError, sizeof(aError)));
	}
}

TEST(ExClientUpdateManifest, RejectsEqualOlderPrereleaseAndOversizedPackages)
{
	for(const char *pVersion : {"2.79.21", "2.79.20", "2.80.0-rc1"})
	{
		char aJson[512];
		str_format(aJson, sizeof(aJson), R"({"schema":1,"version":"%s","package":{"name":"ExClient-windows.zip","size":123,"sha256":"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"},"files":[]})", pVersion);
		SExClientUpdateManifest Manifest;
		char aError[256];
		EXPECT_FALSE(ParseExClientUpdateManifest(aJson, str_length(aJson), "2.79.21", Manifest, aError, sizeof(aError)));
	}

	const char *pOversized = R"({"schema":1,"version":"2.80.0","package":{"name":"ExClient-windows.zip","size":5368709121,"sha256":"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"},"files":[]})";
	SExClientUpdateManifest Manifest;
	char aError[256];
	EXPECT_FALSE(ParseExClientUpdateManifest(pOversized, str_length(pOversized), "2.79.21", Manifest, aError, sizeof(aError)));
}

TEST(ExClientUpdateManifest, DevelopmentBuildCanInstallMatchingFormalVersion)
{
	const char *pJson = R"({"schema":1,"version":"3","package":{"name":"ExClient-windows.zip","size":123,"sha256":"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"},"files":[]})";
	SExClientUpdateManifest Manifest;
	char aError[256];
	ASSERT_TRUE(ParseExClientUpdateManifest(pJson, str_length(pJson), "3", Manifest, aError, sizeof(aError), true)) << aError;
	EXPECT_STREQ(Manifest.m_aVersion, "3");
}

TEST(ExClientUpdateManifest, CandidateCanInstallMatchingStableManifest)
{
	const char *pJson = R"({"schema":1,"version":"3.4","package":{"name":"ExClient-windows.zip","size":123,"sha256":"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"},"files":[]})";
	SExClientUpdateManifest Manifest;
	char aError[256];
	EXPECT_FALSE(ParseExClientUpdateManifest(pJson, str_length(pJson), "3.4", Manifest, aError, sizeof(aError)));
	ASSERT_TRUE(ParseExClientUpdateManifest(pJson, str_length(pJson), "3.4", Manifest, aError, sizeof(aError), false, false, false, false, false, true)) << aError;
	EXPECT_STREQ(Manifest.m_aVersion, "3.4");
}

TEST(ExClientUpdateRelease, AcceptsStableReleaseWithExactlyRequiredAssets)
{
	const char *pJson = R"({"tag_name":"v2.80.0","draft":false,"prerelease":false,"assets":[{"name":"ExClient-windows.zip","browser_download_url":"https://github.com/wxj881027/QmClient/releases/download/v2.80.0/QmClient-windows.zip"},{"name":"ExClient-windows.zip.sig","browser_download_url":"https://github.com/wxj881027/QmClient/releases/download/v2.80.0/QmClient-windows.zip.sig"},{"name":"ExClient-windows-update.json","browser_download_url":"https://github.com/wxj881027/QmClient/releases/download/v2.80.0/QmClient-windows-update.json"},{"name":"ExClient-windows-update.json.sig","browser_download_url":"https://github.com/wxj881027/QmClient/releases/download/v2.80.0/QmClient-windows-update.json.sig"}]})";
	SExClientUpdateRelease Release;
	char aError[256];
	ASSERT_TRUE(ParseExClientUpdateRelease(pJson, str_length(pJson), "2.79.21", Release, aError, sizeof(aError))) << aError;
	EXPECT_STREQ(Release.m_aVersion, "2.80.0");
	EXPECT_TRUE(str_endswith(Release.m_aManifestSignatureUrl, "ExClient-windows-update.json.sig"));
}

TEST(ExClientUpdateRelease, AcceptsMajorOnlyFormalReleaseForDevelopmentBuild)
{
	const char *pJson = R"({"tag_name":"v3","draft":false,"prerelease":false,"assets":[{"name":"ExClient-windows.zip","browser_download_url":"https://github.com/wxj881027/QmClient/releases/download/v3/QmClient-windows.zip"},{"name":"ExClient-windows.zip.sig","browser_download_url":"https://github.com/wxj881027/QmClient/releases/download/v3/QmClient-windows.zip.sig"},{"name":"ExClient-windows-update.json","browser_download_url":"https://github.com/wxj881027/QmClient/releases/download/v3/QmClient-windows-update.json"},{"name":"ExClient-windows-update.json.sig","browser_download_url":"https://github.com/wxj881027/QmClient/releases/download/v3/QmClient-windows-update.json.sig"}]})";
	SExClientUpdateRelease Release;
	char aError[256];
	ASSERT_TRUE(ParseExClientUpdateRelease(pJson, str_length(pJson), "3", Release, aError, sizeof(aError), true)) << aError;
	EXPECT_STREQ(Release.m_aVersion, "3");
}

TEST(ExClientUpdateRelease, RejectsPrereleaseMissingAssetAndForeignDownloadUrl)
{
	for(const char *pJson : {
		    R"({"tag_name":"v2.80.0","draft":false,"prerelease":true,"assets":[]})",
		    R"({"tag_name":"v2.80.0","draft":false,"prerelease":false,"assets":[]})",
		    R"({"tag_name":"v2.80.0","draft":false,"prerelease":false,"assets":[{"name":"ExClient-windows.zip","browser_download_url":"https://example.com/QmClient-windows.zip"},{"name":"ExClient-windows.zip.sig","browser_download_url":"https://github.com/wxj881027/QmClient/releases/download/v2.80.0/QmClient-windows.zip.sig"},{"name":"ExClient-windows-update.json","browser_download_url":"https://github.com/wxj881027/QmClient/releases/download/v2.80.0/QmClient-windows-update.json"},{"name":"ExClient-windows-update.json.sig","browser_download_url":"https://github.com/wxj881027/QmClient/releases/download/v2.80.0/QmClient-windows-update.json.sig"}]})"})
	{
		SExClientUpdateRelease Release;
		char aError[256];
		EXPECT_FALSE(ParseExClientUpdateRelease(pJson, str_length(pJson), "2.79.21", Release, aError, sizeof(aError)));
	}
}

TEST(ExClientUpdateRelease, PreviewChannelIgnoresDraftIncompleteAndOlderNightly)
{
	CJsonStringWriter Writer;
	Writer.BeginArray();
	WriteRelease(Writer, "v3.4", true);
	WriteRelease(Writer, "v3.3", false);
	WriteRelease(Writer, "v3.4-preview.99", true);
	WriteRelease(Writer, "v3.5", true, false, false);
	WriteRelease(Writer, "v3.4", false);
	WriteRelease(Writer, "v3.6-preview.100", true, true);
	Writer.EndArray();
	const std::string Json = Writer.GetOutputString();
	SExClientUpdateRelease Release;
	char aError[256];
	ASSERT_TRUE(ParseExClientUpdateRelease(Json.c_str(), Json.size(), "3.3-preview.1", Release, aError, sizeof(aError), true)) << aError;
	EXPECT_STREQ(Release.m_aVersion, "3.4");
	EXPECT_FALSE(Release.m_Candidate);
	ASSERT_TRUE(ParseExClientUpdateRelease(Json.c_str(), Json.size(), "3.2", Release, aError, sizeof(aError), true)) << aError;
	EXPECT_STREQ(Release.m_aVersion, "3.4");
	EXPECT_FALSE(Release.m_Candidate);
}

TEST(ExClientUpdateRelease, PreviewChannelPrefersNewestNightlyAndFallsBackToLatestStable)
{
	CJsonStringWriter Writer;
	Writer.BeginArray();
	WriteRelease(Writer, "v3.3", false);
	WriteRelease(Writer, "v3.4", true);
	WriteRelease(Writer, "v3.5-preview.99", true);
	Writer.EndArray();
	const std::string Json = Writer.GetOutputString();
	SExClientUpdateRelease Release;
	char aError[256];
	ASSERT_TRUE(ParseExClientUpdateRelease(Json.c_str(), Json.size(), "3.2-preview.1", Release, aError, sizeof(aError), true)) << aError;
	EXPECT_STREQ(Release.m_aVersion, "3.5-preview.99");
	EXPECT_FALSE(Release.m_Candidate);
	EXPECT_TRUE(Release.m_NewVersion);

	// 列表里没有 nightly/候选时，预览通道回落到最新正式版。
	CJsonStringWriter StableWriter;
	StableWriter.BeginArray();
	WriteRelease(StableWriter, "v3.3", false);
	StableWriter.EndArray();
	const std::string StableJson = StableWriter.GetOutputString();
	ASSERT_TRUE(ParseExClientReleaseInfo(StableJson.c_str(), StableJson.size(), "3.3", Release, aError, sizeof(aError), false)) << aError;
	EXPECT_STREQ(Release.m_aVersion, "3.3");
	EXPECT_FALSE(Release.m_Candidate);
	EXPECT_FALSE(Release.m_NewVersion);
}

TEST(ExClientUpdateRelease, CandidateDoesNotRepeatButCanPromoteToMatchingStable)
{
	CJsonStringWriter Writer;
	Writer.BeginArray();
	WriteRelease(Writer, "v3.4", true);
	Writer.EndArray();
	const std::string CandidateJson = Writer.GetOutputString();
	SExClientUpdateRelease Release;
	char aError[256];
	ASSERT_TRUE(ParseExClientReleaseInfo(CandidateJson.c_str(), CandidateJson.size(), "3.4", Release, aError, sizeof(aError), false, false, false, true)) << aError;
	EXPECT_STREQ(Release.m_aVersion, "3.4");
	EXPECT_TRUE(Release.m_Candidate);
	EXPECT_FALSE(Release.m_NewVersion);

	// 同一个 Tag 晋级为正式版后，候选客户端应当再收一次同版本更新。
	CJsonStringWriter PromotedWriter;
	PromotedWriter.BeginArray();
	WriteRelease(PromotedWriter, "v3.4", true);
	WriteRelease(PromotedWriter, "v3.4", false);
	PromotedWriter.EndArray();
	const std::string PromotedJson = PromotedWriter.GetOutputString();
	ASSERT_TRUE(ParseExClientUpdateRelease(PromotedJson.c_str(), PromotedJson.size(), "3.4", Release, aError, sizeof(aError), false, false, false, true)) << aError;
	EXPECT_STREQ(Release.m_aVersion, "3.4");
	EXPECT_FALSE(Release.m_Candidate);
	EXPECT_TRUE(Release.m_NewVersion);
}

TEST(ExClientUpdateRelease, MatchingFormalReleaseTakesPriorityOverItsPreviewBuilds)
{
	CJsonStringWriter Writer;
	Writer.BeginArray();
	WriteRelease(Writer, "v3.3", false);
	WriteRelease(Writer, "v3.3-preview.10", true);
	Writer.EndArray();
	const std::string Json = Writer.GetOutputString();
	SExClientUpdateRelease Release;
	char aError[256];
	ASSERT_TRUE(ParseExClientUpdateRelease(Json.c_str(), Json.size(), "3.3-preview.1", Release, aError, sizeof(aError), true)) << aError;
	EXPECT_STREQ(Release.m_aVersion, "3.3");
}

TEST(ExClientUpdateRelease, RejectsNightlyWithoutPrereleaseMetadata)
{
	CJsonStringWriter Writer;
	WriteRelease(Writer, "v3.3-preview.1", false);
	const std::string Json = Writer.GetOutputString();
	SExClientUpdateRelease Release;
	char aError[256];
	EXPECT_FALSE(ParseExClientUpdateRelease(Json.c_str(), Json.size(), "3.2-preview.1", Release, aError, sizeof(aError), true));
}

TEST(ExClientUpdateRelease, CandidateRequiresPreviewChannelOrCandidateIdentity)
{
	CJsonStringWriter Writer;
	WriteRelease(Writer, "v3.4", true);
	const std::string Json = Writer.GetOutputString();
	SExClientUpdateRelease Release;
	char aError[256];
	EXPECT_FALSE(ParseExClientUpdateRelease(Json.c_str(), Json.size(), "3.3", Release, aError, sizeof(aError), false));
	ASSERT_TRUE(ParseExClientUpdateRelease(Json.c_str(), Json.size(), "3.3", Release, aError, sizeof(aError), true)) << aError;
	EXPECT_TRUE(Release.m_Candidate);
	ASSERT_TRUE(ParseExClientUpdateRelease(Json.c_str(), Json.size(), "3.3", Release, aError, sizeof(aError), false, false, false, true)) << aError;
	EXPECT_TRUE(Release.m_Candidate);
}

TEST(ExClientUpdateManifest, PreviewManifestRequiresAnOptedInClientAndNewerBatch)
{
	const char *pJson = R"({"schema":1,"version":"3.4-preview.2","package":{"name":"ExClient-windows.zip","size":123,"sha256":"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"},"files":[]})";
	SExClientUpdateManifest Manifest;
	char aError[256];
	EXPECT_FALSE(ParseExClientUpdateManifest(pJson, str_length(pJson), "3.3", Manifest, aError, sizeof(aError)));
	ASSERT_TRUE(ParseExClientUpdateManifest(pJson, str_length(pJson), "3.4-preview.1", Manifest, aError, sizeof(aError), true)) << aError;
	EXPECT_STREQ(Manifest.m_aVersion, "3.4-preview.2");
	EXPECT_FALSE(ParseExClientUpdateManifest(pJson, str_length(pJson), "3.4-preview.2", Manifest, aError, sizeof(aError), true));
}

TEST(ExClientUpdateManifest, SetupSelectionRequiresInstalledMarkerAndCompleteAssets)
{
	SExClientUpdateRelease Release;
	EXPECT_FALSE(UseExClientSetupUpdate(true, Release));
	str_copy(Release.m_aSetupUrl, "setup");
	str_copy(Release.m_aSetupSignatureUrl, "signature");
	str_copy(Release.m_aSetupManifestUrl, "manifest");
	EXPECT_FALSE(UseExClientSetupUpdate(true, Release));
	str_copy(Release.m_aSetupManifestSignatureUrl, "manifest-signature");
	EXPECT_TRUE(UseExClientSetupUpdate(true, Release));
	EXPECT_FALSE(UseExClientSetupUpdate(false, Release));
}

TEST(ExClientUpdateManifest, SetupManifestCannotBeUsedAsZipAndMustBeNewer)
{
	const std::string Json = R"({"schema":1,"version":"3.4","package":{"name":"ExClient-Setup.exe","size":10,"sha256":")" + std::string(64, 'a') + R"("},"files":[]})";
	SExClientUpdateManifest Manifest;
	char aError[256];
	EXPECT_TRUE(ParseExClientUpdateManifest(Json.c_str(), Json.size(), "3.3", Manifest, aError, sizeof(aError), false, true));
	EXPECT_EQ(Manifest.m_PackageSize, 10u);
	EXPECT_FALSE(ParseExClientUpdateManifest(Json.c_str(), Json.size(), "3.3", Manifest, aError, sizeof(aError)));
	EXPECT_FALSE(ParseExClientUpdateManifest(Json.c_str(), Json.size(), "3.4", Manifest, aError, sizeof(aError), false, true));
}

TEST(ExClientUpdateManifest, ReleaseFindsSetupAssetsAlongsideLegacyZip)
{
	CJsonStringWriter Writer;
	WriteRelease(Writer, "v3.4", false);
	std::string Json = Writer.GetOutputString();
	const size_t ArrayEnd = Json.rfind(']');
	ASSERT_NE(ArrayEnd, std::string::npos);
	std::string Assets;
	for(const char *pName : {"ExClient-Setup.exe", "ExClient-Setup.exe.sig", "ExClient-windows-setup-update.json", "ExClient-windows-setup-update.json.sig"})
		Assets += std::string(",{\"name\":\"") + pName + "\",\"browser_download_url\":\"https://github.com/wxj881027/QmClient/releases/download/v3.4/" + pName + "\"}";
	Json.insert(ArrayEnd, Assets);
	SExClientUpdateRelease Release;
	char aError[256];
	ASSERT_TRUE(ParseExClientUpdateRelease(Json.c_str(), Json.size(), "3.3", Release, aError, sizeof(aError)));
	EXPECT_TRUE(Release.HasSetup());
	EXPECT_NE(str_find(Release.m_aPackageUrl, "ExClient-windows.zip"), nullptr);
	EXPECT_NE(str_find(Release.m_aSetupUrl, "ExClient-Setup.exe"), nullptr);
}

TEST(ExClientUpdateManifest, PortableManifestCannotCrossNormalPackageBoundary)
{
	const char *pJson = R"({"schema":1,"version":"2.80.0","package":{"name":"ExClient-windows-portable.zip","size":123,"sha256":"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"},"files":[]})";
	SExClientUpdateManifest Manifest;
	char aError[256];
	EXPECT_TRUE(ParseExClientUpdateManifest(pJson, str_length(pJson), "2.79.21", Manifest, aError, sizeof(aError), false, false, true));
	EXPECT_FALSE(ParseExClientUpdateManifest(pJson, str_length(pJson), "2.79.21", Manifest, aError, sizeof(aError)));
}

TEST(ExClientUpdateManifest, PortableReleaseRequiresPortableAssetsAndNeverUsesSetup)
{
	CJsonStringWriter Writer;
	WriteRelease(Writer, "v2.80.0", false);
	std::string Json = Writer.GetOutputString();
	SExClientUpdateRelease Release;
	char aError[256];
	EXPECT_FALSE(ParseExClientUpdateRelease(Json.c_str(), Json.size(), "2.79.21", Release, aError, sizeof(aError), false, true));
	size_t Offset = 0;
	while((Offset = Json.find("ExClient-windows", Offset)) != std::string::npos)
	{
		Json.insert(Offset + 16, "-portable");
		Offset += 25;
	}
	ASSERT_TRUE(ParseExClientUpdateRelease(Json.c_str(), Json.size(), "2.79.21", Release, aError, sizeof(aError), false, true)) << aError;
	EXPECT_NE(std::string(Release.m_aPackageUrl).find("ExClient-windows-portable.zip"), std::string::npos);
	str_copy(Release.m_aSetupUrl, "setup");
	str_copy(Release.m_aSetupSignatureUrl, "signature");
	str_copy(Release.m_aSetupManifestUrl, "manifest");
	str_copy(Release.m_aSetupManifestSignatureUrl, "signature");
	EXPECT_FALSE(UseExClientSetupUpdate(true, Release, true));
}

TEST(ExClientUpdateManifest, SignedSevenZipIsPreferredAndPortableUsesSeparateManifest)
{
	for(bool Portable : {false, true})
	{
		CJsonStringWriter Writer;
		WriteRelease(Writer, "v3.4", false);
		std::string Json = Writer.GetOutputString();
		const std::string Stem = Portable ? "ExClient-windows-portable" : "ExClient-windows";
		if(Portable)
		{
			size_t Offset = 0;
			while((Offset = Json.find("ExClient-windows", Offset)) != std::string::npos)
			{
				Json.insert(Offset + 16, "-portable");
				Offset += 25;
			}
		}
		std::string Assets;
		for(const auto &Suffix : {".7z", ".7z.sig", "-7z-update.json", "-7z-update.json.sig"})
			Assets += ",{\"name\":\"" + Stem + Suffix + "\",\"browser_download_url\":\"https://github.com/wxj881027/QmClient/releases/download/v3.4/" + Stem + Suffix + "\"}";
		Json.insert(Json.rfind(']'), Assets);
		SExClientUpdateRelease Release;
		char aError[256];
		ASSERT_TRUE(ParseExClientUpdateRelease(Json.c_str(), Json.size(), "3.3", Release, aError, sizeof(aError), false, Portable)) << aError;
		EXPECT_TRUE(Release.m_SevenZip);
		EXPECT_NE(std::string(Release.m_aPackageUrl).find(Stem + ".7z"), std::string::npos);
		EXPECT_NE(std::string(Release.m_aManifestUrl).find(Stem + "-7z-update.json"), std::string::npos);
	}
}

TEST(ExClientUpdateManifest, IncompleteSevenZipFallsBackToCompleteZipUntilAllAssetsArePublished)
{
	for(bool Portable : {false, true})
	{
		CJsonStringWriter Writer;
		WriteRelease(Writer, "v3.4", false);
		std::string Json = Writer.GetOutputString();
		const std::string Stem = Portable ? "ExClient-windows-portable" : "ExClient-windows";
		if(Portable)
		{
			size_t Offset = 0;
			while((Offset = Json.find("ExClient-windows", Offset)) != std::string::npos)
			{
				Json.insert(Offset + 16, "-portable");
				Offset += 25;
			}
		}
		int Published = 0;
		for(const char *pSuffix : {".7z", ".7z.sig", "-7z-update.json", "-7z-update.json.sig"})
		{
			const std::string Asset = ",{\"name\":\"" + Stem + pSuffix + "\",\"browser_download_url\":\"https://github.com/wxj881027/QmClient/releases/download/v3.4/" + Stem + pSuffix + "\"}";
			Json.insert(Json.rfind(']'), Asset);
			SExClientUpdateRelease Release;
			char aError[256];
			SCOPED_TRACE(Stem + pSuffix);
			ASSERT_TRUE(ParseExClientReleaseInfo(Json.c_str(), Json.size(), "3.3", Release, aError, sizeof(aError), false, Portable)) << aError;
			EXPECT_TRUE(Release.m_PackageAvailable);
			EXPECT_EQ(Release.m_SevenZip, ++Published == 4);
			EXPECT_EQ(std::string(Release.m_aPackageUrl), "https://github.com/wxj881027/QmClient/releases/download/v3.4/" + Stem + (Published == 4 ? ".7z" : ".zip"));
			EXPECT_TRUE(ParseExClientUpdateRelease(Json.c_str(), Json.size(), "3.3", Release, aError, sizeof(aError), false, Portable)) << aError;
		}
	}
}

TEST(ExClientUpdateManifest, SevenZipManifestCannotCrossPortableOrSetupBoundary)
{
	const std::string Json = R"({"schema":1,"version":"3.4","package":{"name":"ExClient-windows-portable.7z","size":10,"sha256":")" + std::string(64, 'a') + R"("},"files":[]})";
	SExClientUpdateManifest Manifest;
	char aError[256];
	EXPECT_TRUE(ParseExClientUpdateManifest(Json.c_str(), Json.size(), "3.3", Manifest, aError, sizeof(aError), false, false, true, true));
	EXPECT_FALSE(ParseExClientUpdateManifest(Json.c_str(), Json.size(), "3.3", Manifest, aError, sizeof(aError), false, false, false, true));
	EXPECT_FALSE(ParseExClientUpdateManifest(Json.c_str(), Json.size(), "3.3", Manifest, aError, sizeof(aError), false, true, true, true));
}

TEST(ExClientUpdateManifest, EmptyOrMalformedPreviewListIsFailureNotLatest)
{
	for(const char *pJson : {"[]", "[{}]", R"([{"tag_name":"v3.5-preview.1","draft":false,"prerelease":true,"assets":[]}])"})
	{
		SExClientUpdateRelease Release;
		char aError[256];
		EXPECT_FALSE(ParseExClientUpdateRelease(pJson, str_length(pJson), "3.4-preview.1", Release, aError, sizeof(aError), true));
		EXPECT_STREQ(aError, "Invalid GitHub release metadata");
	}
}

TEST(ExClientUpdateManifest, OlderIncompleteReleaseIsFailureNotLatest)
{
	const char *pJson = R"({"tag_name":"v3.3","draft":false,"prerelease":false,"assets":[]})";
	SExClientUpdateRelease Release;
	char aError[256];
	EXPECT_FALSE(ParseExClientUpdateRelease(pJson, str_length(pJson), "3.4", Release, aError, sizeof(aError)));
	EXPECT_STRNE(aError, "GitHub release version is not newer");
}

TEST(ExClientUpdateManifest, LargeDuplicateSevenZipAssetListIsRejected)
{
	std::string Json = R"({"tag_name":"v3.4","draft":false,"prerelease":false,"assets":[)";
	const std::string Asset = R"({"name":"ExClient-windows.7z","browser_download_url":"https://github.com/wxj881027/QmClient/releases/download/v3.4/QmClient-windows.7z"},)";
	for(int Index = 0; Index < 5000; ++Index)
		Json += Asset;
	Json += R"({"name":"ExClient-windows.7z.sig","browser_download_url":"https://github.com/wxj881027/QmClient/releases/download/v3.4/QmClient-windows.7z.sig"}]})";
	SExClientUpdateRelease Release;
	char aError[256];
	EXPECT_FALSE(ParseExClientUpdateRelease(Json.c_str(), Json.size(), "3.3", Release, aError, sizeof(aError)));
	EXPECT_STRNE(aError, "GitHub release version is not newer");
}

TEST(ExClientUpdateRelease, EqualAndOlderNormalOnlyReleaseDoesNotRequirePortableDownloadAssets)
{
	CJsonStringWriter Writer;
	WriteRelease(Writer, "v3.3", false);
	const std::string Json = Writer.GetOutputString();
	for(const char *pCurrentVersion : {"3.3", "3.4"})
	{
		SCOPED_TRACE(pCurrentVersion);
		SExClientUpdateRelease Release;
		char aError[256];
		EXPECT_FALSE(ParseExClientUpdateRelease(Json.c_str(), Json.size(), pCurrentVersion, Release, aError, sizeof(aError), false, true));
		EXPECT_STREQ(aError, "GitHub release version is not newer");
		EXPECT_STREQ(Release.m_aPackageUrl, "");
	}
}

TEST(ExClientUpdateRelease, NewerNormalOnlyReleaseStillRejectsPortableUpdate)
{
	CJsonStringWriter Writer;
	WriteRelease(Writer, "v3.4", false);
	const std::string Json = Writer.GetOutputString();
	SExClientUpdateRelease Release;
	char aError[256];
	EXPECT_FALSE(ParseExClientUpdateRelease(Json.c_str(), Json.size(), "3.3", Release, aError, sizeof(aError), false, true));
	EXPECT_STREQ(aError, "GitHub release is missing a required update asset");
}

TEST(ExClientUpdateRelease, OlderMalformedMetadataCannotBecomeNoUpdate)
{
	for(const char *pJson : {
		    R"({"tag_name":"v3.3","draft":false,"assets":[]})",
		    R"({"tag_name":"v3.3","draft":false,"prerelease":false,"assets":[{"name":"ExClient-windows.zip"}]})",
		    R"({"tag_name":"v3.3","draft":false,"prerelease":false,"assets":[{"name":"ExClient-windows.zip","browser_download_url":"https://example.com/file"}]})"})
	{
		SCOPED_TRACE(pJson);
		SExClientUpdateRelease Release;
		char aError[256];
		EXPECT_FALSE(ParseExClientUpdateRelease(pJson, str_length(pJson), "3.4", Release, aError, sizeof(aError), false, true));
		EXPECT_STRNE(aError, "GitHub release version is not newer");
	}
}

TEST(ExClientUpdateRelease, PreviewListRecognizesEqualNormalOnlyReleaseForPortableClient)
{
	CJsonStringWriter Writer;
	Writer.BeginArray();
	WriteRelease(Writer, "v3.3", false);
	Writer.EndArray();
	const std::string Json = Writer.GetOutputString();
	SExClientUpdateRelease Release;
	char aError[256];
	EXPECT_FALSE(ParseExClientUpdateRelease(Json.c_str(), Json.size(), "3.3", Release, aError, sizeof(aError), false, true));
	EXPECT_STREQ(aError, "GitHub release version is not newer");
}

TEST(ExClientReleaseInfo, EqualNormalReleaseRetainsNotesAndReportsPortablePackageUnavailable)
{
	const char *pJson = R"({"tag_name":"v3.3","draft":false,"prerelease":false,"body":"## Changes\nFixed update checks","assets":[{"name":"ExClient-windows.zip","browser_download_url":"https://github.com/wxj881027/QmClient/releases/download/v3.3/QmClient-windows.zip"}]})";
	SExClientUpdateRelease Release;
	char aError[256];
	ASSERT_TRUE(ParseExClientReleaseInfo(pJson, str_length(pJson), "3.3", Release, aError, sizeof(aError), false, true)) << aError;
	EXPECT_STREQ(Release.m_aVersion, "3.3");
	EXPECT_EQ(Release.m_Notes, "## Changes\nFixed update checks");
	EXPECT_FALSE(Release.m_NewVersion);
	EXPECT_FALSE(Release.m_PackageAvailable);
	EXPECT_FALSE(CanDownloadExClientRelease(Release, false, true));
}

TEST(ExClientReleaseInfo, NewerReleaseWithoutMatchingPackageIsInformationSuccessAndCannotDownload)
{
	CJsonStringWriter Writer;
	WriteRelease(Writer, "v3.4", false);
	const std::string Json = Writer.GetOutputString();
	SExClientUpdateRelease Release;
	char aError[256];
	ASSERT_TRUE(ParseExClientReleaseInfo(Json.c_str(), Json.size(), "3.3", Release, aError, sizeof(aError), false, true)) << aError;
	EXPECT_TRUE(Release.m_NewVersion);
	EXPECT_FALSE(Release.m_PackageAvailable);
	EXPECT_FALSE(CanDownloadExClientRelease(Release, true, true));
	EXPECT_STREQ(aError, "");
	EXPECT_STREQ(Release.m_aPackageUrl, "");
}

TEST(ExClientReleaseInfo, NewerEmptyAssetReleaseStillExposesVersionAndNotes)
{
	const char *pJson = R"({"tag_name":"v3.4","draft":false,"prerelease":false,"body":"Packages will follow","assets":[]})";
	SExClientUpdateRelease Release;
	char aError[256];
	ASSERT_TRUE(ParseExClientReleaseInfo(pJson, str_length(pJson), "3.3", Release, aError, sizeof(aError))) << aError;
	EXPECT_TRUE(Release.m_NewVersion);
	EXPECT_EQ(Release.m_Notes, "Packages will follow");
	EXPECT_FALSE(CanDownloadExClientRelease(Release, false, false));
}

TEST(ExClientReleaseInfo, CompleteSignedReleaseCanDownloadOnlyWhenNewer)
{
	CJsonStringWriter Writer;
	WriteRelease(Writer, "v3.4", false);
	const std::string Json = Writer.GetOutputString();
	SExClientUpdateRelease Release;
	char aError[256];
	ASSERT_TRUE(ParseExClientReleaseInfo(Json.c_str(), Json.size(), "3.3", Release, aError, sizeof(aError))) << aError;
	EXPECT_TRUE(Release.m_PackageAvailable);
	EXPECT_TRUE(CanDownloadExClientRelease(Release, false, false));
	ASSERT_TRUE(ParseExClientReleaseInfo(Json.c_str(), Json.size(), "3.4", Release, aError, sizeof(aError))) << aError;
	EXPECT_TRUE(Release.m_PackageAvailable);
	EXPECT_FALSE(CanDownloadExClientRelease(Release, false, false));
}

TEST(ExClientReleaseInfo, MissingSignatureCannotAuthorizeDownload)
{
	const char *pJson = R"({"tag_name":"v3.4","draft":false,"prerelease":false,"assets":[{"name":"ExClient-windows.zip","browser_download_url":"https://github.com/wxj881027/QmClient/releases/download/v3.4/QmClient-windows.zip"}]})";
	SExClientUpdateRelease Release;
	char aError[256];
	ASSERT_TRUE(ParseExClientReleaseInfo(pJson, str_length(pJson), "3.3", Release, aError, sizeof(aError))) << aError;
	EXPECT_FALSE(Release.m_PackageAvailable);
	EXPECT_FALSE(CanDownloadExClientRelease(Release, false, false));
}

TEST(ExClientReleaseInfo, MalformedMetadataNotesAndForeignAssetsRemainFailures)
{
	for(const char *pJson : {
		    "<html>gateway error</html>",
		    R"({"tag_name":"v3.3","draft":false,"assets":[]})",
		    R"({"tag_name":"v3.3","draft":false,"prerelease":false,"body":{},"assets":[]})",
		    R"({"tag_name":"v3.3","draft":false,"prerelease":false,"assets":[{"name":"ExClient-windows.zip"}]})",
		    R"({"tag_name":"v3.3","draft":false,"prerelease":false,"assets":[{"name":"ExClient-windows.zip","browser_download_url":"https://example.com/file"}]})"})
	{
		SCOPED_TRACE(pJson);
		SExClientUpdateRelease Release;
		char aError[256];
		EXPECT_FALSE(ParseExClientReleaseInfo(pJson, str_length(pJson), "3.4", Release, aError, sizeof(aError), false, true));
	}
}

TEST(ExClientReleaseInfo, PreviewListKeepsNewestCandidateEvenWhenItsPackageIsNotPublished)
{
	CJsonStringWriter Writer;
	Writer.BeginArray();
	WriteRelease(Writer, "v3.4", true);
	WriteRelease(Writer, "v3.5", true, false, false);
	Writer.EndArray();
	const std::string Json = Writer.GetOutputString();
	SExClientUpdateRelease Release;
	char aError[256];
	ASSERT_TRUE(ParseExClientReleaseInfo(Json.c_str(), Json.size(), "3.3-preview.1", Release, aError, sizeof(aError), true)) << aError;
	EXPECT_STREQ(Release.m_aVersion, "3.5");
	EXPECT_TRUE(Release.m_Candidate);
	EXPECT_TRUE(Release.m_NewVersion);
	EXPECT_FALSE(Release.m_PackageAvailable);
}

TEST(ExClientReleaseInfo, CompleteSetupWithoutArchiveRequiresExistingNormalSetupInstallation)
{
	const char *pJson = R"({"tag_name":"v3.4","draft":false,"prerelease":false,"assets":[{"name":"ExClient-Setup.exe","browser_download_url":"https://github.com/wxj881027/QmClient/releases/download/v3.4/QmClient-Setup.exe"},{"name":"ExClient-Setup.exe.sig","browser_download_url":"https://github.com/wxj881027/QmClient/releases/download/v3.4/QmClient-Setup.exe.sig"},{"name":"ExClient-windows-setup-update.json","browser_download_url":"https://github.com/wxj881027/QmClient/releases/download/v3.4/QmClient-windows-setup-update.json"},{"name":"ExClient-windows-setup-update.json.sig","browser_download_url":"https://github.com/wxj881027/QmClient/releases/download/v3.4/QmClient-windows-setup-update.json.sig"}]})";
	SExClientUpdateRelease Release;
	char aError[256];
	ASSERT_TRUE(ParseExClientReleaseInfo(pJson, str_length(pJson), "3.3", Release, aError, sizeof(aError))) << aError;
	EXPECT_FALSE(Release.m_PackageAvailable);
	EXPECT_TRUE(CanDownloadExClientRelease(Release, true, false));
	EXPECT_FALSE(CanDownloadExClientRelease(Release, false, false));
	EXPECT_FALSE(CanDownloadExClientRelease(Release, true, true));
}

TEST(ExClientReleaseInfo, OptionalNotesAcceptMissingNullAndStringsInInformationAndInstallParsers)
{
	struct SCase
	{
		const char *m_pField;
		const char *m_pNotes;
	};
	for(const auto &Case : {SCase{"", ""}, SCase{",\"body\":null", ""}, SCase{",\"body\":\"\"", ""}, SCase{",\"body\":\"Release notes\"", "Release notes"}})
	{
		SCOPED_TRACE(Case.m_pField);
		CJsonStringWriter Writer;
		WriteRelease(Writer, "v3.4", false);
		std::string Json = Writer.GetOutputString();
		Json.insert(Json.rfind('}'), Case.m_pField);
		SExClientUpdateRelease Release;
		char aError[256];
		ASSERT_TRUE(ParseExClientReleaseInfo(Json.c_str(), Json.size(), "3.3", Release, aError, sizeof(aError))) << aError;
		EXPECT_EQ(Release.m_Notes, Case.m_pNotes);
		ASSERT_TRUE(ParseExClientUpdateRelease(Json.c_str(), Json.size(), "3.3", Release, aError, sizeof(aError))) << aError;
		EXPECT_EQ(Release.m_Notes, Case.m_pNotes);
	}
}

TEST(ExClientReleaseInfo, OptionalNotesRejectNonStringValuesInInformationAndInstallParsers)
{
	for(const char *pField : {",\"body\":{}", ",\"body\":[]", ",\"body\":42", ",\"body\":true"})
	{
		SCOPED_TRACE(pField);
		CJsonStringWriter Writer;
		WriteRelease(Writer, "v3.4", false);
		std::string Json = Writer.GetOutputString();
		Json.insert(Json.rfind('}'), pField);
		SExClientUpdateRelease Release;
		char aError[256];
		EXPECT_FALSE(ParseExClientReleaseInfo(Json.c_str(), Json.size(), "3.3", Release, aError, sizeof(aError)));
		EXPECT_FALSE(ParseExClientUpdateRelease(Json.c_str(), Json.size(), "3.3", Release, aError, sizeof(aError)));
	}
}

TEST(ExClientReleaseInfo, Arm64ReleaseUsesArchSuffixedSetupAssets)
{
	// ARM64 只发布安装器通道，附件名带架构后缀；x64 客户端不应把这些附件当成自己的包。
	const char *pJson =
		"{\"tag_name\":\"v3.4-preview.200\",\"draft\":false,\"prerelease\":true,\"body\":\"\",\"assets\":["
		"{\"name\":\"ExClient-Setup-arm64.exe\",\"browser_download_url\":\"https://github.com/wxj881027/QmClient/releases/download/v3.4-preview.200/QmClient-Setup-arm64.exe\"},"
		"{\"name\":\"ExClient-Setup-arm64.exe.sig\",\"browser_download_url\":\"https://github.com/wxj881027/QmClient/releases/download/v3.4-preview.200/QmClient-Setup-arm64.exe.sig\"},"
		"{\"name\":\"ExClient-windows-setup-arm64-update.json\",\"browser_download_url\":\"https://github.com/wxj881027/QmClient/releases/download/v3.4-preview.200/QmClient-windows-setup-arm64-update.json\"},"
		"{\"name\":\"ExClient-windows-setup-arm64-update.json.sig\",\"browser_download_url\":\"https://github.com/wxj881027/QmClient/releases/download/v3.4-preview.200/QmClient-windows-setup-arm64-update.json.sig\"}"
		"]}";
	SExClientUpdateRelease Release;
	char aError[256];
	ASSERT_TRUE(ParseExClientReleaseInfo(pJson, str_length(pJson), "3.4-preview.100", Release, aError, sizeof(aError), true, false, true)) << aError;
	EXPECT_TRUE(Release.HasSetup());
	// ARM64 没有 7z/ZIP 附件，可用性只由 Setup 通道决定。
	EXPECT_FALSE(Release.m_PackageAvailable);
	EXPECT_TRUE(CanDownloadExClientRelease(Release, false, false, true));
	EXPECT_FALSE(CanDownloadExClientRelease(Release, false, false, false));
}
