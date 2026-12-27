#include <base/hash.h>
#include <base/str.h>

#include <game/client/components/exclient/update_manifest.h>
#include <game/client/components/exclient/update_request.h>
#include <game/client/components/exclient/update_survey.h>

#include <gtest/gtest.h>

#include <chrono>
#include <thread>

TEST(ExUpdateDeferredHttp, CancelBeforeProxyResolutionCompletesWithoutOpeningAConnection)
{
	std::unique_ptr<IEngineHttp> Http(CreateEngineHttp());
	ASSERT_TRUE(Http->Init(std::chrono::milliseconds(100)));
	std::shared_ptr<IHttpRequest> Request = HttpGet("https://127.0.0.1:1/cancelled-before-proxy");
	Request->Proxy("");
	Request->Abort();
	ASSERT_EQ(Request->State(), EHttpState::QUEUED);
	EXPECT_TRUE(ex_update::CompleteAbortedUpdateRequest(*Http, Request));
	const auto Deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
	while(!Request->Done() && std::chrono::steady_clock::now() < Deadline)
		std::this_thread::sleep_for(std::chrono::milliseconds(1));
	EXPECT_TRUE(Request->Done());
	EXPECT_EQ(Request->State(), EHttpState::ABORTED);
	const std::shared_ptr<IHttpRequest> Requests[] = {Request};
	EXPECT_TRUE(ex_update::CanStartDownloadBatch(false, true, Requests));
	Http->Shutdown();
}

namespace
{
	// 仅替换 HTTP 边界，正文、哈希和完成状态使用生产 IHttpRequest 实现。
	class CResponse : public IHttpRequest
	{
	public:
		explicit CResponse(const std::string &Url) : IHttpRequest(Url.c_str()) {}
		void Header(const char *) override {}
		void Abort() override
		{
			IHttpRequest::Abort();
			OnCompletionInternal(EHttpState::ABORTED);
		}
		void Progress(double Bytes) { m_Current = Bytes; }
		void UsedProxy(bool Used) { m_ResultUsedProxy = Used; }
		void Reply(int Status, const std::string &Body, std::optional<int64_t> RetryAfter = {})
		{
			m_StatusCode = Status;
			m_ResultRetryAfterSeconds = RetryAfter;
			OnData(Body.data(), Body.size());
			OnCompletionInternal(Status == 200 ? EHttpState::DONE : EHttpState::ERROR);
		}
		void Interrupted() { OnCompletionInternal(EHttpState::ERROR); }
	};

	using EState = ex_update::CUpdateRequest::EState;
	const std::string s_Api = "https://api.github.com/repos/wxj881027/QmClient/releases/latest";
	const std::string s_Asset = "https://github.com/wxj881027/QmClient/releases/download/v3.4/QmClient-windows.zip";

	std::string ReleaseJson()
	{
		std::string Result = R"({"tag_name":"v3.4","draft":false,"prerelease":false,"assets":[)";
		bool First = true;
		for(const char *pName : {"ExClient-windows.zip", "ExClient-windows.zip.sig", "ExClient-windows-update.json", "ExClient-windows-update.json.sig"})
		{
			if(!First)
				Result += ",";
			First = false;
			Result += std::string(R"({"name":")") + pName + R"(","browser_download_url":"https://github.com/wxj881027/QmClient/releases/download/v3.4/)" + pName + R"("})";
		}
		return Result + "]}";
	}

	bool ValidRelease(const IHttpRequest &Request)
	{
		unsigned char *pBody = nullptr;
		size_t Size = 0;
		Request.Result(&pBody, &Size);
		SExClientUpdateRelease Release;
		char aError[256];
		return ParseExClientUpdateRelease(reinterpret_cast<char *>(pBody), Size, "3.3", Release, aError, sizeof(aError));
	}

	class ExUpdateRequest : public ::testing::Test
	{
	protected:
		ex_update::CSourceRegistry m_Sources;
		ex_update::CUpdateRequest m_Request;
		std::vector<std::shared_ptr<CResponse>> m_vResponses;
		void Begin(ex_update::EResource Resource = ex_update::API, ex_update::CUpdateRequest::TValidator Validator = ValidRelease)
		{
			m_Request.Begin(m_Sources, Resource == ex_update::API ? s_Api : s_Asset, Resource, 0, [this](const std::string &Url) {
				auto pResponse = std::make_shared<CResponse>(Url);
				m_vResponses.push_back(pResponse);
				return pResponse; }, std::move(Validator));
		}
	};
}

TEST_F(ExUpdateRequest, OfficialMetadataTimeoutThenMirrorSucceeds)
{
	Begin();
	ASSERT_EQ(m_vResponses[0]->Url(), s_Api);
	EXPECT_EQ(m_Request.Poll(10), EState::RUNNING);
	ASSERT_TRUE(m_vResponses[0]->IsAbortRequested());
	EXPECT_EQ(m_Request.Poll(10.1), EState::RUNNING);
	ASSERT_EQ(m_vResponses.size(), 2U);
	EXPECT_EQ(m_vResponses[1]->Url(), "https://gh-proxy.com/" + s_Api);
	m_vResponses[1]->Reply(200, ReleaseJson());
	EXPECT_EQ(m_Request.Poll(11), EState::SUCCEEDED);
	EXPECT_EQ(m_Request.Poll(12), EState::SUCCEEDED);
	EXPECT_EQ(m_vResponses.size(), 2U);
}

TEST_F(ExUpdateRequest, HtmlMetadataIsRejectedAndNextSourceSucceeds)
{
	Begin();
	m_vResponses[0]->Reply(200, "<!DOCTYPE html><title>blocked</title>");
	EXPECT_EQ(m_Request.Poll(1), EState::RUNNING);
	ASSERT_EQ(m_vResponses.size(), 2U);
	m_vResponses[1]->Reply(200, ReleaseJson());
	EXPECT_EQ(m_Request.Poll(2), EState::SUCCEEDED);
}

TEST_F(ExUpdateRequest, MissingFieldsInAllResponsesEndsAsFailure)
{
	Begin();
	m_vResponses[0]->Reply(200, R"({"tag_name":"v3.4"})");
	EXPECT_EQ(m_Request.Poll(1), EState::RUNNING);
	m_vResponses[1]->Reply(200, R"({"tag_name":"v3.4","assets":[]})");
	EXPECT_EQ(m_Request.Poll(2), EState::FAILED);
	EXPECT_EQ(m_Request.Poll(100), EState::FAILED);
	EXPECT_EQ(m_vResponses.size(), 2U);
}

TEST_F(ExUpdateRequest, HttpErrorsExhaustCandidatesExactlyOnce)
{
	Begin();
	m_vResponses[0]->Reply(503, "unavailable");
	EXPECT_EQ(m_Request.Poll(1), EState::RUNNING);
	m_vResponses[1]->Reply(404, "missing");
	EXPECT_EQ(m_Request.Poll(2), EState::FAILED);
	EXPECT_EQ(m_Request.Poll(3), EState::FAILED);
	EXPECT_EQ(m_vResponses.size(), 2U);
}

TEST_F(ExUpdateRequest, CancelStopsRequestsAndAllFutureFallback)
{
	Begin();
	m_Request.Cancel();
	EXPECT_TRUE(m_vResponses[0]->IsAbortRequested());
	EXPECT_EQ(m_Request.Poll(100), EState::CANCELLED);
	EXPECT_EQ(m_vResponses.size(), 1U);
}

TEST_F(ExUpdateRequest, InterruptedDownloadSwitchesSourceAndVerifiesWholeFile)
{
	const std::string Good = "verified full package";
	const auto Expected = sha256(Good.data(), Good.size());
	Begin(ex_update::RELEASE, [Expected](const IHttpRequest &Request) { return Request.ResultSha256() == Expected; });
	m_vResponses[0]->Progress(5);
	m_vResponses[0]->Interrupted();
	EXPECT_EQ(m_Request.Poll(1), EState::RUNNING);
	ASSERT_EQ(m_vResponses.size(), 2U);
	m_vResponses[1]->Reply(200, Good);
	EXPECT_EQ(m_Request.Poll(2), EState::SUCCEEDED);
}

TEST_F(ExUpdateRequest, WrongHashAndHtmlPackagesNeverBecomeSuccessful)
{
	const std::string Good = "verified full package";
	const auto Expected = sha256(Good.data(), Good.size());
	Begin(ex_update::RELEASE, [Expected](const IHttpRequest &Request) { return Request.ResultSha256() == Expected; });
	m_vResponses[0]->Reply(200, "<!DOCTYPE html>");
	EXPECT_EQ(m_Request.Poll(1), EState::RUNNING);
	m_vResponses[1]->Reply(200, "corrupt package");
	EXPECT_EQ(m_Request.Poll(2), EState::RUNNING);
	ASSERT_EQ(m_vResponses.size(), 3U);
	EXPECT_EQ(m_vResponses[2]->Url(), "https://ghfast.top/" + s_Asset);
	m_vResponses[2]->Reply(200, Good);
	EXPECT_EQ(m_Request.Poll(3), EState::SUCCEEDED);
}

TEST_F(ExUpdateRequest, OfficialRateLimitFallsBackToMirrorWithoutImmediateRetry)
{
	Begin();
	m_vResponses[0]->Reply(429, "rate limit", 900);
	EXPECT_EQ(m_Request.Poll(1), EState::RUNNING);
	const auto Candidates = m_Sources.Candidates(s_Api, ex_update::API, 600);
	ASSERT_EQ(Candidates.size(), 1U);
	EXPECT_EQ(Candidates[0].m_Group, "gh-proxy");
	EXPECT_EQ(m_vResponses.size(), 2U);
}

TEST_F(ExUpdateRequest, RestartAfterCancelCreatesFreshRequestWithoutOldResultPublication)
{
	Begin();
	auto pOld = m_vResponses.front();
	m_Request.Cancel();
	Begin();
	ASSERT_EQ(m_vResponses.size(), 2U);
	pOld->Reply(200, ReleaseJson());
	EXPECT_EQ(m_Request.Poll(1), EState::RUNNING);
	m_vResponses.back()->Reply(200, ReleaseJson());
	EXPECT_EQ(m_Request.Poll(2), EState::SUCCEEDED);
}

TEST_F(ExUpdateRequest, EverySourceReturningHtmlEndsAsFailure)
{
	Begin();
	m_vResponses[0]->Reply(200, "<html>blocked</html>");
	EXPECT_EQ(m_Request.Poll(1), EState::RUNNING);
	m_vResponses[1]->Reply(200, "<html>not a release</html>");
	EXPECT_EQ(m_Request.Poll(2), EState::FAILED);
}

TEST_F(ExUpdateRequest, IncompatiblePlatformAssetsAreRejected)
{
	Begin();
	const std::string Linux = R"({"tag_name":"v3.4","draft":false,"prerelease":false,"assets":[{"name":"ExClient-ubuntu.tar.xz","browser_download_url":"https://github.com/wxj881027/QmClient/releases/download/v3.4/QmClient-ubuntu.tar.xz"}]})";
	m_vResponses[0]->Reply(200, Linux);
	EXPECT_EQ(m_Request.Poll(1), EState::RUNNING);
	m_vResponses[1]->Reply(200, Linux);
	EXPECT_EQ(m_Request.Poll(2), EState::FAILED);
}

TEST_F(ExUpdateRequest, NoDataProgressAfterPartialDownloadFallsBack)
{
	Begin(ex_update::RELEASE, [](const IHttpRequest &) { return true; });
	m_vResponses[0]->Progress(5);
	EXPECT_EQ(m_Request.Poll(1), EState::RUNNING);
	EXPECT_EQ(m_Request.Poll(20), EState::RUNNING);
	EXPECT_FALSE(m_vResponses[0]->IsAbortRequested());
	EXPECT_EQ(m_Request.Poll(21), EState::RUNNING);
	EXPECT_TRUE(m_vResponses[0]->IsAbortRequested());
	EXPECT_EQ(m_Request.Poll(21.1), EState::RUNNING);
	ASSERT_EQ(m_vResponses.size(), 2U);
	m_vResponses[1]->Reply(200, "complete");
	EXPECT_EQ(m_Request.Poll(22), EState::SUCCEEDED);
}

TEST_F(ExUpdateRequest, OfficialMetadataSuccessDoesNotRequestAMirror)
{
	Begin();
	ASSERT_EQ(m_vResponses.size(), 1U);
	EXPECT_EQ(m_vResponses.front()->Url(), s_Api);
	m_vResponses.front()->Reply(200, ReleaseJson());
	EXPECT_EQ(m_Request.Poll(1), EState::SUCCEEDED);
	EXPECT_EQ(m_vResponses.size(), 1U);
}

TEST_F(ExUpdateRequest, SurveyPrefersReachableOfficialOverFasterMirrors)
{
	ex_update::CSourceSurvey Survey;
	Survey.Begin(m_Sources.Candidates(s_Asset, ex_update::RELEASE, 0), s_Asset + ".sig", 0,
		[this](const std::string &Url) { auto Request = std::make_shared<CResponse>(Url); m_vResponses.push_back(Request); return Request; });
	ASSERT_EQ(m_vResponses.size(), 3U);
	EXPECT_EQ(m_vResponses[0]->Url(), s_Asset + ".sig");
	m_vResponses[2]->Reply(200, std::string(64, 'a'));
	EXPECT_FALSE(Survey.Poll(m_Sources, 1));
	m_vResponses[1]->Reply(200, std::string(64, 'b'));
	EXPECT_FALSE(Survey.Poll(m_Sources, 2));
	m_vResponses[0]->Reply(200, std::string(64, 'c'));
	ASSERT_TRUE(Survey.Poll(m_Sources, 3));
	const auto Candidates = Survey.Candidates();
	ASSERT_EQ(Candidates.size(), 3U);
	EXPECT_EQ(Candidates[0].m_Group, "github");
	EXPECT_EQ(Candidates[1].m_Group, "ghproxy");
	EXPECT_EQ(Candidates[2].m_Group, "gh-proxy");
	EXPECT_TRUE(m_Sources.Recent().empty());
}

TEST_F(ExUpdateRequest, UnreachableOfficialAndInvalidMirrorLeaveTheHealthyMirror)
{
	ex_update::CSourceSurvey Survey;
	Survey.Begin(m_Sources.Candidates(s_Asset, ex_update::RELEASE, 0), s_Asset + ".sig", 0,
		[this](const std::string &Url) { auto Request = std::make_shared<CResponse>(Url); m_vResponses.push_back(Request); return Request; });
	ASSERT_EQ(m_vResponses.size(), 3U);
	m_vResponses[0]->Interrupted();
	m_vResponses[1]->Reply(200, "<html>blocked</html>");
	m_vResponses[2]->Reply(200, std::string(64, 's'));
	ASSERT_TRUE(Survey.Poll(m_Sources, 1));
	const auto Candidates = Survey.Candidates();
	ASSERT_EQ(Candidates.size(), 1U);
	EXPECT_EQ(Candidates.front().m_Group, "ghproxy");
}

TEST_F(ExUpdateRequest, AllSurveyRoutesFailWithoutAnUnprobedOfficialFallback)
{
	ex_update::CSourceSurvey Survey;
	Survey.Begin(m_Sources.Candidates(s_Asset, ex_update::RELEASE, 0), s_Asset + ".sig", 0,
		[this](const std::string &Url) { auto Request = std::make_shared<CResponse>(Url); m_vResponses.push_back(Request); return Request; });
	EXPECT_FALSE(Survey.Poll(m_Sources, 10));
	for(const auto &Response : m_vResponses)
		EXPECT_TRUE(Response->IsAbortRequested());
	EXPECT_TRUE(Survey.Poll(m_Sources, 10.1));
	EXPECT_TRUE(Survey.Candidates().empty());
}

TEST_F(ExUpdateRequest, SurveyRetriesBrokenOfficialSystemProxyThroughDirectOnce)
{
	ex_update::CSourceSurvey Survey;
	int DirectCount = 0;
	Survey.Begin(m_Sources.Candidates(s_Asset, ex_update::RELEASE, 0), s_Asset + ".sig", 0, [this](const std::string &Url) { auto Response = std::make_shared<CResponse>(Url); if(Url == s_Asset + ".sig") Response->Proxy("http://127.0.0.1:7890"); m_vResponses.push_back(Response); return Response; }, [this, &DirectCount](const std::string &Url) { ++DirectCount; auto Response = std::make_shared<CResponse>(Url); Response->Proxy(""); m_vResponses.push_back(Response); return Response; });
	ASSERT_EQ(m_vResponses.size(), 3U);
	m_vResponses[0]->Interrupted();
	m_vResponses[1]->Reply(200, std::string(64, 'm'));
	m_vResponses[2]->Reply(200, std::string(64, 'm'));
	EXPECT_FALSE(Survey.Poll(m_Sources, 1));
	ASSERT_EQ(DirectCount, 1);
	ASSERT_EQ(m_vResponses.size(), 4U);
	EXPECT_EQ(m_vResponses.back()->Url(), s_Asset + ".sig");
	EXPECT_STREQ(m_vResponses.back()->ProxyUrl(), "");
	m_vResponses.back()->Reply(200, std::string(64, 'o'));
	ASSERT_TRUE(Survey.Poll(m_Sources, 2));
	EXPECT_EQ(Survey.Candidates().front().m_Group, "github");
	EXPECT_TRUE(Survey.Direct(Survey.Candidates().front()));
	EXPECT_TRUE(Survey.Poll(m_Sources, 100));
	EXPECT_EQ(DirectCount, 1);
}

TEST_F(ExUpdateRequest, SurveyOfficialRateLimitDoesNotRetryAnotherRoute)
{
	ex_update::CSourceSurvey Survey;
	int DirectCount = 0;
	Survey.Begin(m_Sources.Candidates(s_Asset, ex_update::RELEASE, 0), s_Asset + ".sig", 0, [this](const std::string &Url) { auto Response = std::make_shared<CResponse>(Url); Response->Proxy("http://127.0.0.1:7890"); m_vResponses.push_back(Response); return Response; }, [&DirectCount](const std::string &Url) { ++DirectCount; return std::make_shared<CResponse>(Url); });
	m_vResponses[0]->Reply(429, "wait", 900);
	m_vResponses[1]->Reply(200, std::string(64, 'm'));
	m_vResponses[2]->Reply(200, std::string(64, 'm'));
	ASSERT_TRUE(Survey.Poll(m_Sources, 1));
	EXPECT_EQ(DirectCount, 0);
	for(const auto &Candidate : Survey.Candidates())
		EXPECT_NE(Candidate.m_Group, "github");
	for(const auto &Candidate : m_Sources.Candidates(s_Asset, ex_update::RELEASE, 899))
		EXPECT_NE(Candidate.m_Group, "github");
	EXPECT_EQ(m_Sources.Candidates(s_Asset, ex_update::RELEASE, 901).front().m_Group, "github");
}

TEST_F(ExUpdateRequest, SurveySystemProxyResolutionDoesNotConsumeTransferBudget)
{
	ex_update::CSourceSurvey Survey;
	ex_update::CSourceRegistry Sources({});
	Survey.Begin(Sources.Candidates(s_Asset, ex_update::RELEASE, 0), s_Asset + ".sig", 0,
		[this](const std::string &Url) { auto Response = std::make_shared<CResponse>(Url); m_vResponses.push_back(Response); return Response; });
	Survey.BeginTransfer(m_vResponses.front(), 8);
	EXPECT_FALSE(Survey.Poll(Sources, 10));
	EXPECT_FALSE(m_vResponses.front()->IsAbortRequested());
	EXPECT_FALSE(Survey.Poll(Sources, 17.9));
	m_vResponses.front()->Reply(200, std::string(64, 'o'));
	EXPECT_TRUE(Survey.Poll(Sources, 18));
	ASSERT_EQ(Survey.Candidates().size(), 1U);
	EXPECT_EQ(Survey.Candidates().front().m_Group, "github");
}

TEST_F(ExUpdateRequest, CancelSurveyAbortsAllRequestsAndReturnsNoCandidate)
{
	ex_update::CSourceSurvey Survey;
	Survey.Begin(m_Sources.Candidates(s_Asset, ex_update::RELEASE, 0), s_Asset + ".sig", 0,
		[this](const std::string &Url) { auto Request = std::make_shared<CResponse>(Url); m_vResponses.push_back(Request); return Request; });
	Survey.Cancel();
	for(const auto &Request : m_vResponses)
		EXPECT_TRUE(Request->IsAbortRequested());
	EXPECT_TRUE(Survey.Poll(m_Sources, 100));
	EXPECT_TRUE(Survey.Candidates().empty());
}

TEST_F(ExUpdateRequest, RejectedBodyIsDistinguishedFromTransportFailure)
{
	Begin();
	m_vResponses[0]->Reply(503, "unavailable");
	m_Request.Poll(1);
	EXPECT_FALSE(m_Request.RejectedContent());
	m_vResponses[1]->Reply(200, "<html>wrong content</html>");
	EXPECT_EQ(m_Request.Poll(2), EState::FAILED);
	EXPECT_TRUE(m_Request.RejectedContent());
}

TEST_F(ExUpdateRequest, FullPackageAlsoTimesOutBeforeFirstByte)
{
	const std::shared_ptr<IHttpRequest> Requests[] = {
		std::make_shared<CResponse>(s_Asset), std::make_shared<CResponse>(s_Asset + ".sig")};
	ex_update::CProgressDeadline Deadlines[2];
	for(auto &Deadline : Deadlines)
		Deadline.Begin(0);
	std::static_pointer_cast<CResponse>(Requests[1])->Reply(200, std::string(64, 's'));
	ex_update::PollDownloadBatch(Requests, Deadlines, 9);
	EXPECT_FALSE(Requests[0]->IsAbortRequested());
	ex_update::PollDownloadBatch(Requests, Deadlines, 10);
	EXPECT_TRUE(Requests[0]->IsAbortRequested());
	EXPECT_FALSE(Requests[1]->IsAbortRequested());
}

TEST_F(ExUpdateRequest, FailedSignatureAbortsStillDownloadingPackage)
{
	const std::shared_ptr<IHttpRequest> Requests[] = {
		std::make_shared<CResponse>(s_Asset), std::make_shared<CResponse>(s_Asset + ".sig")};
	ex_update::CProgressDeadline Deadlines[2];
	for(auto &Deadline : Deadlines)
		Deadline.Begin(0);
	std::static_pointer_cast<CResponse>(Requests[0])->Progress(100);
	std::static_pointer_cast<CResponse>(Requests[1])->Interrupted();
	ex_update::PollDownloadBatch(Requests, Deadlines, 1);
	EXPECT_TRUE(Requests[0]->IsAbortRequested());
}

TEST_F(ExUpdateRequest, LongPackageWithContinuousProgressHasNoTotalTimeout)
{
	const std::shared_ptr<IHttpRequest> Requests[] = {std::make_shared<CResponse>(s_Asset)};
	ex_update::CProgressDeadline Deadlines[1];
	Deadlines[0].Begin(0);
	for(int Second = 1; Second <= 1000; ++Second)
	{
		std::static_pointer_cast<CResponse>(Requests[0])->Progress(Second * 1024);
		ex_update::PollDownloadBatch(Requests, Deadlines, Second);
		ASSERT_FALSE(Requests[0]->IsAbortRequested()) << Second;
	}
	ex_update::PollDownloadBatch(Requests, Deadlines, 1020);
	EXPECT_TRUE(Requests[0]->IsAbortRequested());
}

TEST_F(ExUpdateRequest, ProxyResolutionBudgetDoesNotConsumeFirstByteTransferBudget)
{
	Begin();
	m_Request.BeginTransfer(8);
	EXPECT_EQ(m_Request.Poll(10), EState::RUNNING);
	EXPECT_FALSE(m_vResponses.front()->IsAbortRequested());
	EXPECT_EQ(m_Request.Poll(17.9), EState::RUNNING);
	EXPECT_FALSE(m_vResponses.front()->IsAbortRequested());
	EXPECT_EQ(m_Request.Poll(18), EState::RUNNING);
	EXPECT_TRUE(m_vResponses.front()->IsAbortRequested());
	EXPECT_EQ(m_Request.Poll(18.1), EState::RUNNING);
	ASSERT_EQ(m_vResponses.size(), 2U);
	m_vResponses.back()->Reply(200, ReleaseJson());
	EXPECT_EQ(m_Request.Poll(19), EState::SUCCEEDED);
}

TEST_F(ExUpdateRequest, AllServicesRateLimitedFailWithoutStartingAnotherRequest)
{
	const auto Candidates = m_Sources.Candidates(s_Api, ex_update::API, 0);
	for(const auto &Source : Candidates)
		m_Sources.Failed(Source, 0, 900);
	Begin();
	EXPECT_EQ(m_Request.Poll(0), EState::FAILED);
	EXPECT_EQ(m_Request.Poll(1), EState::FAILED);
	EXPECT_TRUE(m_vResponses.empty());
}

TEST_F(ExUpdateRequest, FailedResponseKeepsItsCompletedHttpStatusForDiagnostics)
{
	CResponse Response(s_Api);
	Response.Reply(429, "rate limited", 120);
	EXPECT_EQ(Response.State(), EHttpState::ERROR);
	EXPECT_EQ(Response.CompletedStatusCode(), 429);
	EXPECT_EQ(Response.ResultRetryAfterSeconds(), 120);
}

TEST_F(ExUpdateRequest, CompletedFailedBatchCanStartNextSourceWithoutRunningReentry)
{
	const std::shared_ptr<IHttpRequest> Requests[] = {std::make_shared<CResponse>(s_Asset), std::make_shared<CResponse>(s_Asset + ".sig")};
	EXPECT_FALSE(ex_update::CanStartDownloadBatch(false, true, Requests));
	std::static_pointer_cast<CResponse>(Requests[0])->Interrupted();
	EXPECT_FALSE(ex_update::CanStartDownloadBatch(false, true, Requests));
	std::static_pointer_cast<CResponse>(Requests[1])->Interrupted();
	EXPECT_TRUE(ex_update::CanStartDownloadBatch(false, true, Requests));
	EXPECT_FALSE(ex_update::CanStartDownloadBatch(false, false, Requests));
	EXPECT_FALSE(ex_update::CanStartDownloadBatch(true, true, Requests));
}

TEST_F(ExUpdateRequest, OfficialExplicitProxyFailureRetriesDirectOnce)
{
	ex_update::CSourceRegistry Sources({});
	int DirectCount = 0;
	m_Request.Begin(Sources, s_Api, ex_update::API, 0, [this](const std::string &Url) { auto Request = std::make_shared<CResponse>(Url); Request->Proxy("http://127.0.0.1:7890"); m_vResponses.push_back(Request); return Request; }, ValidRelease, [this, &DirectCount](const std::string &Url) { ++DirectCount; auto Request = std::make_shared<CResponse>(Url); Request->Proxy(""); m_vResponses.push_back(Request); return Request; });
	m_vResponses[0]->Reply(403, "proxy route refused");
	EXPECT_EQ(m_Request.Poll(1), EState::RUNNING);
	ASSERT_EQ(DirectCount, 1);
	ASSERT_EQ(m_vResponses.size(), 2U);
	EXPECT_TRUE(m_vResponses[1]->ProxyUrl()[0] == '\0');
	m_vResponses[1]->Reply(200, ReleaseJson());
	EXPECT_EQ(m_Request.Poll(2), EState::SUCCEEDED);
	EXPECT_EQ(m_Request.Poll(3), EState::SUCCEEDED);
	EXPECT_EQ(DirectCount, 1);
}

TEST_F(ExUpdateRequest, OfficialDirectFailureEndsWithoutAThirdRoute)
{
	ex_update::CSourceRegistry Sources({});
	int Attempts = 0;
	const auto Factory = [this, &Attempts](const std::string &Url) { ++Attempts; auto Request = std::make_shared<CResponse>(Url); Request->Proxy("http://127.0.0.1:7890"); m_vResponses.push_back(Request); return Request; };
	m_Request.Begin(Sources, s_Api, ex_update::API, 0, Factory, ValidRelease, Factory);
	m_vResponses[0]->Interrupted();
	EXPECT_EQ(m_Request.Poll(1), EState::RUNNING);
	m_vResponses[1]->Interrupted();
	EXPECT_EQ(m_Request.Poll(2), EState::FAILED);
	EXPECT_EQ(m_Request.Poll(100), EState::FAILED);
	EXPECT_EQ(Attempts, 2);
}

TEST_F(ExUpdateRequest, EnvironmentProxyFailureAllowsDirectRecovery)
{
	ex_update::CSourceRegistry Sources({});
	m_Request.Begin(Sources, s_Api, ex_update::API, 0, [this](const std::string &Url) {
		auto Request = std::make_shared<CResponse>(Url);
		Request->UsedProxy(true);
		m_vResponses.push_back(Request);
		return Request; }, ValidRelease, [this](const std::string &Url) {
		auto Request = std::make_shared<CResponse>(Url);
		Request->Proxy("");
		m_vResponses.push_back(Request);
		return Request; });
	m_vResponses[0]->Interrupted();
	EXPECT_EQ(m_Request.Poll(1), EState::RUNNING);
	ASSERT_EQ(m_vResponses.size(), 2U);
	m_vResponses[1]->Reply(200, ReleaseJson());
	EXPECT_EQ(m_Request.Poll(2), EState::SUCCEEDED);
}

TEST_F(ExUpdateRequest, RateLimitOnOfficialProxyDoesNotRetryDirect)
{
	for(const int Status : {429, 503})
	{
		ex_update::CSourceRegistry Sources({});
		int DirectCount = 0;
		m_vResponses.clear();
		m_Request.Begin(Sources, s_Api, ex_update::API, 0, [this](const std::string &Url) { auto Request = std::make_shared<CResponse>(Url); Request->Proxy("http://127.0.0.1:7890"); m_vResponses.push_back(Request); return Request; }, ValidRelease, [&DirectCount](const std::string &Url) { ++DirectCount; return std::make_shared<CResponse>(Url); });
		m_vResponses[0]->Reply(Status, "wait", Status == 503 ? std::optional<int64_t>(120) : std::nullopt);
		EXPECT_EQ(m_Request.Poll(1), EState::FAILED) << Status;
		EXPECT_EQ(DirectCount, 0) << Status;
	}
}

TEST_F(ExUpdateRequest, CancelBeforeOfficialDirectFallbackPreventsRouteRetry)
{
	ex_update::CSourceRegistry Sources({});
	int DirectCount = 0;
	m_Request.Begin(Sources, s_Api, ex_update::API, 0, [this](const std::string &Url) { auto Request = std::make_shared<CResponse>(Url); Request->Proxy("http://127.0.0.1:7890"); m_vResponses.push_back(Request); return Request; }, ValidRelease, [&DirectCount](const std::string &Url) { ++DirectCount; return std::make_shared<CResponse>(Url); });
	m_vResponses[0]->Reply(403, "blocked");
	m_Request.Cancel();
	EXPECT_EQ(m_Request.Poll(1), EState::CANCELLED);
	EXPECT_EQ(DirectCount, 0);
}

TEST_F(ExUpdateRequest, PackageRouteRetryRequiresOfficialCompletedProxiedBatch)
{
	const ex_update::CSource Official{"", "github", 1000, ex_update::RELEASE};
	const ex_update::CSource Mirror{"https://ghfast.top/", "ghproxy", 40, ex_update::RELEASE};
	const std::shared_ptr<IHttpRequest> Requests[] = {std::make_shared<CResponse>(s_Asset), std::make_shared<CResponse>(s_Asset + ".sig")};
	Requests[0]->Proxy("http://127.0.0.1:7890");
	EXPECT_FALSE(ex_update::CanRetryOfficialDirect(&Official, false, Requests));
	std::static_pointer_cast<CResponse>(Requests[0])->Interrupted();
	std::static_pointer_cast<CResponse>(Requests[1])->Reply(403, "blocked");
	EXPECT_TRUE(ex_update::CanRetryOfficialDirect(&Official, false, Requests));
	EXPECT_FALSE(ex_update::CanRetryOfficialDirect(&Official, true, Requests));
	EXPECT_FALSE(ex_update::CanRetryOfficialDirect(&Mirror, false, Requests));
	EXPECT_FALSE(ex_update::CanRetryOfficialDirect(nullptr, false, Requests));
	Requests[0]->Proxy("");
	EXPECT_FALSE(ex_update::CanRetryOfficialDirect(&Official, false, Requests));
}

TEST_F(ExUpdateRequest, EqualReleaseWithoutPortablePackageCompletesInformationCheckWithoutFallback)
{
	SExClientUpdateRelease Info;
	Begin(ex_update::API, [&](const IHttpRequest &Request) {
		unsigned char *pBody = nullptr;
		size_t Size = 0;
		Request.Result(&pBody, &Size);
		char aError[256];
		return ParseExClientReleaseInfo(reinterpret_cast<const char *>(pBody), Size, "3.4", Info, aError, sizeof(aError), false, true);
	});
	m_vResponses[0]->Reply(200, ReleaseJson());
	EXPECT_EQ(m_Request.Poll(1), EState::SUCCEEDED);
	EXPECT_FALSE(Info.m_NewVersion);
	EXPECT_FALSE(Info.m_PackageAvailable);
	EXPECT_FALSE(m_Request.RejectedContent());
	EXPECT_EQ(m_Request.Poll(100), EState::SUCCEEDED);
	EXPECT_EQ(m_vResponses.size(), 1U);
}

TEST_F(ExUpdateRequest, HtmlFallsBackToNewerReleaseInformationEvenWithoutPortablePackage)
{
	SExClientUpdateRelease Info;
	Begin(ex_update::API, [&](const IHttpRequest &Request) {
		unsigned char *pBody = nullptr;
		size_t Size = 0;
		Request.Result(&pBody, &Size);
		char aError[256];
		return ParseExClientReleaseInfo(reinterpret_cast<const char *>(pBody), Size, "3.3", Info, aError, sizeof(aError), false, true);
	});
	m_vResponses[0]->Reply(200, "<html>blocked</html>");
	EXPECT_EQ(m_Request.Poll(1), EState::RUNNING);
	ASSERT_EQ(m_vResponses.size(), 2U);
	m_vResponses[1]->Reply(200, ReleaseJson());
	EXPECT_EQ(m_Request.Poll(2), EState::SUCCEEDED);
	EXPECT_TRUE(Info.m_NewVersion);
	EXPECT_FALSE(CanDownloadExClientRelease(Info, false, true));
	EXPECT_EQ(m_Request.Poll(100), EState::SUCCEEDED);
	EXPECT_EQ(m_vResponses.size(), 2U);
}

TEST_F(ExUpdateRequest, RecheckAfterPortableAssetsArePublishedEnablesDownloadWithoutChangingReleaseVersion)
{
	SExClientUpdateRelease Info;
	const auto Validate = [&](const IHttpRequest &Request) {
		unsigned char *pBody = nullptr;
		size_t Size = 0;
		Request.Result(&pBody, &Size);
		char aError[256];
		return ParseExClientReleaseInfo(reinterpret_cast<const char *>(pBody), Size, "3.3", Info, aError, sizeof(aError), false, true);
	};
	Begin(ex_update::API, Validate);
	m_vResponses.back()->Reply(200, ReleaseJson());
	ASSERT_EQ(m_Request.Poll(1), EState::SUCCEEDED);
	ASSERT_TRUE(Info.m_NewVersion);
	ASSERT_FALSE(CanDownloadExClientRelease(Info, false, true));
	std::string PortableJson = ReleaseJson();
	const std::string NormalStem = "ExClient-windows";
	for(size_t Offset = 0; (Offset = PortableJson.find(NormalStem, Offset)) != std::string::npos;)
	{
		PortableJson.insert(Offset + NormalStem.size(), "-portable");
		Offset += NormalStem.size() + std::string("-portable").size();
	}
	Begin(ex_update::API, Validate);
	ASSERT_EQ(m_vResponses.size(), 2U);
	m_vResponses.back()->Reply(200, PortableJson);
	ASSERT_EQ(m_Request.Poll(2), EState::SUCCEEDED);
	EXPECT_STREQ(Info.m_aVersion, "3.4");
	EXPECT_TRUE(Info.m_NewVersion);
	EXPECT_TRUE(Info.m_PackageAvailable);
	EXPECT_TRUE(CanDownloadExClientRelease(Info, false, true));
	EXPECT_FALSE(m_Request.RejectedContent());
}

TEST_F(ExUpdateRequest, Official429WithoutRetryAfterCoolsDownBeforeUserCanRecheck)
{
	Begin();
	ASSERT_EQ(m_vResponses[0]->Url(), s_Api);
	m_vResponses[0]->Reply(429, "rate limited");
	ASSERT_EQ(m_Request.Poll(1), EState::RUNNING);
	ASSERT_EQ(m_vResponses.size(), 2U);
	m_vResponses.back()->Reply(503, "mirror unavailable");
	EXPECT_EQ(m_Request.Poll(2), EState::FAILED);
	EXPECT_TRUE(m_Sources.Candidates(s_Api, ex_update::API, 3).empty());
	const auto Recovered = m_Sources.Candidates(s_Api, ex_update::API, 303);
	ASSERT_FALSE(Recovered.empty());
	EXPECT_EQ(Recovered.front().m_Group, "github");
}

TEST(ExUpdateRetryDelay, MissingHeaderUsesBoundedCooldownAndLongerServerDelayIsPreserved)
{
	CResponse Missing("https://api.github.com/repos/wxj881027/QmClient/releases/latest");
	EXPECT_EQ(ex_update::SourceRetryDelay(&Missing), 0);
	Missing.Reply(429, "rate limit");
	EXPECT_EQ(ex_update::SourceRetryDelay(&Missing), 300);
	CResponse Longer("https://api.github.com/repos/wxj881027/QmClient/releases/latest");
	Longer.Reply(429, "rate limit", 900);
	EXPECT_EQ(ex_update::SourceRetryDelay(&Longer), 900);
	CResponse OtherError("https://api.github.com/repos/wxj881027/QmClient/releases/latest");
	OtherError.Reply(503, "temporary failure");
	EXPECT_EQ(ex_update::SourceRetryDelay(&OtherError), 0);
}
