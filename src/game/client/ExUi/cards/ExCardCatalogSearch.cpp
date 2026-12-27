#include "ExCardCatalogSearch.h"

#include "ExCardCatalog.h"

#include <base/detect.h>

#include <game/client/ExUi/ExCardSearchRegistry.h>
#include <game/client/components/exclient/bind_overview.h>
#include <game/client/components/exclient/search_answers.h>
#include <game/localization.h>

#include <array>
#include <atomic>
#include <iterator>

namespace
{
	bool IsValidRegistration(const ex_card_search::SRegistration &Registration) noexcept
	{
		return Registration.m_pStableId != nullptr && Registration.m_pStableId[0] != '\0' &&
		       Registration.m_pEntries != nullptr && Registration.m_Count != 0;
	}

	struct SStaticSearchRegistration
	{
		inline static constinit SStaticSearchRegistration *s_pFirst = nullptr;
		inline static constinit SStaticSearchRegistration *s_pLast = nullptr;

		const ex_card_search::SRegistration m_Entry;
		SStaticSearchRegistration *m_pNext = nullptr;

		explicit SStaticSearchRegistration(ex_card_search::SRegistration Entry) noexcept :
			m_Entry(Entry)
		{
			if(!IsValidRegistration(m_Entry))
				return;
			if(s_pLast != nullptr)
				s_pLast->m_pNext = this;
			else
				s_pFirst = this;
			s_pLast = this;
		}
	};

	constinit std::atomic<const std::vector<ex_card_search::SRegistration> *> s_pMutableRegistrations{nullptr};
}

// 编译进本聚合器的注册项自带存储，启动时只链接记录。
#undef EX_CARD_SEARCH_REGISTER
#define EX_CARD_SEARCH_REGISTER(stable_id, symbol) \
	SStaticSearchRegistration s_ExSearchRegistrar_##symbol \
	{ \
		{ \
			stable_id, std::data(s_aExSearch_##symbol), std::size(s_aExSearch_##symbol) \
		} \
	}

// 各卡片源文件旁的声明式搜索表，由本聚合器统一编译与注册。
#include "ExCardSearch/ExCardCatalogAppearance.inc"
#include "ExCardSearch/ExCardCatalogAppearancePreset.inc"
#include "ExCardSearch/ExCardCatalogControls.inc"
#include "ExCardSearch/ExCardCatalogDDNet.inc"
#include "ExCardSearch/ExCardCatalogFallback.inc"
#include "ExCardSearch/ExCardCatalogFastPractice.inc"
#include "ExCardSearch/ExCardCatalogFunction.inc"
#include "ExCardSearch/ExCardCatalogGeneral.inc"
#include "ExCardSearch/ExCardCatalogGraphics.inc"
#include "ExCardSearch/ExCardCatalogHud.inc"
#include "ExCardSearch/ExCardCatalogNameplate.inc"
#include "ExCardSearch/ExCardCatalogSkin.inc"
#include "ExCardSearch/ExCardCatalogSound.inc"
#include "ExCardSearch/ExCardCatalogTClient.inc"
#include "ExCardSearch/ExCardCatalogTClientBindWheel.inc"
#include "ExCardSearch/ExCardCatalogTClientConfigs.inc"
#include "ExCardSearch/ExCardCatalogTClientMain.inc"
#include "ExCardSearch/ExCardCatalogTClientProfiles.inc"
#include "ExCardSearch/ExCardCatalogTClientWarList.inc"
#include "ExCardSearch/ExCardCatalogTee.inc"
#include "ExCardSearch/ExCardCatalogVisual.inc"
#include "ExCardSearch/ExCardCatalogWaterHammer.inc"
#undef EX_CARD_SEARCH_REGISTER

#include <base/str.h>

#include <engine/shared/localization.h>

#include <algorithm>

namespace ex_card_search
{
	std::vector<SRegistration> &Registrations()
	{
		// 显式访问可写列表时才复制内置条目，完整构建后再供 Find 使用。
		static std::vector<SRegistration> s_vRegistrations = [] {
			std::vector<SRegistration> vEntries;
			for(const auto *pRegistration = SStaticSearchRegistration::s_pFirst; pRegistration != nullptr; pRegistration = pRegistration->m_pNext)
				vEntries.push_back(pRegistration->m_Entry);
			return vEntries;
		}();
		s_pMutableRegistrations.store(&s_vRegistrations, std::memory_order_release);
		return s_vRegistrations;
	}

	void Register(const char *pStableId, const ex_card_registry::SCardSettingSearch *pEntries, size_t Count)
	{
		const SRegistration Entry{pStableId, pEntries, Count};
		if(IsValidRegistration(Entry))
			Registrations().push_back(Entry);
	}

	const SRegistration *Find(const char *pStableId)
	{
		if(pStableId == nullptr)
			return nullptr;
		if(const auto *pRegistrations = s_pMutableRegistrations.load(std::memory_order_acquire))
		{
			for(const SRegistration &Registration : *pRegistrations)
			{
				if(str_comp(Registration.m_pStableId, pStableId) == 0)
					return &Registration;
			}
			return nullptr;
		}
		for(const auto *pRegistration = SStaticSearchRegistration::s_pFirst; pRegistration != nullptr; pRegistration = pRegistration->m_pNext)
		{
			if(str_comp(pRegistration->m_Entry.m_pStableId, pStableId) == 0)
				return &pRegistration->m_Entry;
		}
		return nullptr;
	}
}

namespace ex_card_catalog
{
	void AddAnswerCards(const ex_search_answers::SResult &Answers, const ex_card_order::CModel &Model, std::vector<ex_card_registry::SCardSearchResult> &vCards)
	{
		if(Answers.m_pAnswer == nullptr)
			return;
		std::vector<ex_card_registry::SCardSearchResult> vRelated;
		for(const char *pId : Answers.m_pAnswer->m_vRelatedCards)
		{
			const auto *pDefault = ex_card_registry::FindByStableId(pId);
			if(pDefault == nullptr)
				continue;
			const auto Target = ex_card_registry::ResolveCardNavigationTarget(*pDefault, Model);
			const auto Existing = std::find_if(vCards.begin(), vCards.end(), [&](const auto &Card) { return str_comp(Card.m_pStableId, Target.m_pStableId) == 0; });
			if(Existing != vCards.end())
			{
				vRelated.push_back(std::move(*Existing));
				vCards.erase(Existing);
			}
			else
			{
				ex_card_registry::SCardSearchResult Card;
				Card.m_pStableId = Target.m_pStableId;
				Card.m_Target = Target;
				Card.m_Title = Localize(pDefault->m_pTitle);
				Card.m_Description = ex_card_registry::ResolveLocalizedDescription(pId);
				vRelated.push_back(std::move(Card));
			}
		}
		vCards.insert(vCards.begin(), std::make_move_iterator(vRelated.begin()), std::make_move_iterator(vRelated.end()));
	}

	bool FindSearchMetadata(const char *pStableId, const ex_card_registry::SCardSettingSearch **ppSettings, size_t *pCount)
	{
		const ex_card_search::SRegistration *pRegistration = ex_card_search::Find(pStableId);
		if(pRegistration == nullptr)
			return false;
		*ppSettings = pRegistration->m_pEntries;
		*pCount = pRegistration->m_Count;
		return true;
	}
	std::vector<SExSearchResultEntry> SearchResultEntries(const char *pQuery, const ex_card_order::CModel &Model)
	{
		std::vector<SExSearchResultEntry> vEntries;
		std::vector<ex_card_registry::SCardSearchResult> vMatches;
		if(pQuery != nullptr && pQuery[0] != '\0')
			vMatches = ex_card_registry::SearchCards(pQuery, Model);
		else
		{
			vMatches.reserve(ex_card_registry::Defaults().size());
			for(const ex_card_registry::SCardDefault &Default : ex_card_registry::Defaults())
			{
				ex_card_registry::SCardSearchResult Match;
				Match.m_pStableId = Default.m_pStableId;
				Match.m_Title = Default.m_pTitle != nullptr ? Localize(Default.m_pTitle) : "";
				Match.m_Description = Default.m_pDescription != nullptr ? Localize(Default.m_pDescription) : "";
				Match.m_Target = ex_card_registry::ResolveCardNavigationTarget(Default, Model);
				vMatches.push_back(std::move(Match));
			}
		}
		vEntries.reserve(vMatches.size());
		for(ex_card_registry::SCardSearchResult &Match : vMatches)
		{
			if(!HasCardModule(Match.m_pStableId))
				continue;
			const char *pTab = Match.m_Target.m_pTab;
			if(pTab != nullptr && str_comp(pTab, "global-search") == 0)
				continue;
			SExSearchResultEntry Entry;
			Entry.m_pStableId = Match.m_pStableId;
			Entry.m_pTab = pTab;
			Entry.m_Title = std::move(Match.m_Title);
			Entry.m_Description = std::move(Match.m_Description);
			vEntries.push_back(std::move(Entry));
		}
		return vEntries;
	}

	std::vector<ex_card_order::SEntry> BuildSearchModelEntries(const std::vector<SExSearchResultEntry> &vResults)
	{
		std::vector<ex_card_order::SEntry> vEntries;
		vEntries.reserve(vResults.size());
		for(size_t Index = 0; Index < vResults.size(); ++Index)
			vEntries.push_back({vResults[Index].m_pStableId, "global-search", 0, (int)Index});
		return vEntries;
	}
} // namespace ex_card_catalog
