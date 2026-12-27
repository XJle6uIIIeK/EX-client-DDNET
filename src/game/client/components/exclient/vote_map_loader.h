#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_VOTE_MAP_LOADER_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_VOTE_MAP_LOADER_H

#include "axiom_scores_data.h"
#include "vote_map_library.h"

#include <cstdint>
#include <memory>

class IEngine;
class IHttp;
class IHttpRequest;

class CExVoteMapLoader
{
	using TRequestFactory = std::unique_ptr<IHttpRequest> (*)(const char *pUrl);
	TRequestFactory m_CreateRequest;
	class CLoadJob;
	struct SRequest
	{
		std::shared_ptr<IHttpRequest> m_pHttp;
		std::shared_ptr<CLoadJob> m_pJob;
		bool m_Attempted = false;
		bool m_Error = false;
	};
	EExAxiomMode m_AxiomMode = EExAxiomMode::NONE;
	SRequest m_CatalogRequest;
	SRequest m_DetailRequest;
	std::vector<ExVoteMaps::SMap> m_vMaps;
	ExVoteMaps::SMap m_Selected;
	ExVoteMaps::SDetails m_Details;
	float m_SelectedAt = 0.0f;
	uint64_t m_Revision = 0;
	bool m_DetailsReady = false;

	static void Cancel(SRequest &Request) noexcept;
	void Start(SRequest &Request, IHttp *pHttp, const char *pUrl, int MaxBytes, const char *pApiKey = "");
	bool Poll(SRequest &Request, IEngine *pEngine, bool Catalog);

public:
	explicit CExVoteMapLoader(TRequestFactory CreateRequest = nullptr);
	~CExVoteMapLoader();
	CExVoteMapLoader(const CExVoteMapLoader &) = delete;
	CExVoteMapLoader &operator=(const CExVoteMapLoader &) = delete;
	void Suspend();
	void SetAxiomMode(EExAxiomMode Mode);
	void Update(IHttp *pHttp, IEngine *pEngine, float Now, CExAxiomRequestBudget *pBudget = nullptr, const char *pApiKey = "");
	void Refresh(IHttp *pHttp);
	void Select(const ExVoteMaps::SMap *pMap, float Now);
	void RetryDetails() { m_DetailRequest.m_Attempted = false; }
	const std::vector<ExVoteMaps::SMap> &Maps() const { return m_vMaps; }
	uint64_t Revision() const { return m_Revision; }
	bool Loading() const { return m_CatalogRequest.m_pHttp != nullptr || m_CatalogRequest.m_pJob != nullptr; }
	bool Error() const { return m_CatalogRequest.m_Error; }
	bool DetailsError() const { return m_DetailRequest.m_Error; }
	const ExVoteMaps::SDetails *Details() const { return m_DetailsReady ? &m_Details : nullptr; }
};

#endif
