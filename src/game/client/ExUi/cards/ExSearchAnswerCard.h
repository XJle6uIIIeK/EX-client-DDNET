#ifndef GAME_CLIENT_EXUI_CARDS_EXSEARCHANSWERCARD_H
#define GAME_CLIENT_EXUI_CARDS_EXSEARCHANSWERCARD_H

#include <functional>
#include <memory>

class CUi;
class ITextRender;
class IInput;
class IStorage;
class IClient;
class CTooltips;
struct SSettingsCardDefinition;
struct SSettingsContentMetrics;
struct IUiContext;
namespace ex_search_answers
{
	struct SResult;
}
namespace ex_wiki_docs
{
	struct SDdnetWikiMatch;
}

namespace ex_card_catalog
{
	struct SSearchAnswerCardState;
	std::shared_ptr<SSearchAnswerCardState> CreateSearchAnswerCardState();

	struct SSearchAnswerContext
	{
		CUi *m_pUi;
		ITextRender *m_pTextRender;
		IInput *m_pInput;
		IStorage *m_pStorage;
		IClient *m_pClient;
		CTooltips *m_pTooltips = nullptr;
	};

	inline constexpr const char *SEARCH_ANSWER_CARD_ID = "deck:global-search-answers";
	void BuildSearchAnswerCard(const SSearchAnswerContext &Ctx, const ex_search_answers::SResult &Result, bool ReadOnly, const SSettingsContentMetrics &Metrics, const std::function<void(const char *)> &SelectQuestion, SSettingsCardDefinition &Out, const std::shared_ptr<SSearchAnswerCardState> &State = {});
	void BuildDdnetWikiSearchCard(const IUiContext &Ctx, const ex_wiki_docs::SDdnetWikiMatch &Match, bool PreferChinese, bool ReadOnly, const SSettingsContentMetrics &Metrics, SSettingsCardDefinition &Out);
}

#endif
