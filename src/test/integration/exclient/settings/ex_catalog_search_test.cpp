#include <base/str.h>

#include <game/client/ExUi/ExCardRegistry.h>
#include <game/client/ExUi/ExCardSearchRegistry.h>
#include <game/client/ExUi/SettingsSearchHighlight.h>
#include <game/client/ExUi/SettingsSearchReveal.h>
#include <game/client/ExUi/cards/ExCardCatalog.h>
#include <game/client/ExUi/cards/ExCardCatalogSearch.h>
#include <game/client/components/exclient/bind_overview.h>
#include <game/localization.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

TEST(ExCatalogSearch, EveryDefaultCardResolvesDeclaredSearchTable)
{
	// 预览/输入框/信息页没有设置行；其余默认卡都必须能找到声明表，
	// 以兜住漏 include、漏 REGISTER 或 stableId 拼错。
	const char *s_apTablelessCards[] = {
		"deck:credits-friend-links",
		"deck:global-search-input",
		"deck:global-search-results",
		"deck:exclient-contributors-community",
		"deck:exclient-contributors-ddnet",
		"deck:exclient-contributors-sponsors",
		"deck:tclient-bind-wheel-preview",
		"deck:tclient-info-developers",
		"ex:info",
		"ex:laser",
		"ex:nameplate_text",
		"tclient:visual-font-cursor",
	};
	for(const ex_card_registry::SCardDefault &Card : ex_card_registry::Defaults())
	{
		if(Card.m_pNavigationStableId != nullptr)
			continue;
		const ex_card_registry::SCardSettingSearch *pSettings = nullptr;
		size_t SettingCount = 0;
		const bool Found = ex_card_catalog::FindSearchMetadata(Card.m_pStableId, &pSettings, &SettingCount);
		const bool Tableless = std::any_of(std::begin(s_apTablelessCards), std::end(s_apTablelessCards), [&Card](const char *pStableId) {
			return str_comp(Card.m_pStableId, pStableId) == 0;
		});
		if(Tableless)
		{
			EXPECT_FALSE(Found) << Card.m_pStableId;
			continue;
		}
		EXPECT_TRUE(Found) << Card.m_pStableId;
		EXPECT_GT(SettingCount, 0u) << Card.m_pStableId;
		EXPECT_NE(pSettings, nullptr) << Card.m_pStableId;
	}
}

TEST(ExCatalogSearch, DeclaredSearchTablesRegisterBeforeSearch)
{
	EXPECT_FALSE(ex_card_search::Registrations().empty());
	const ex_card_search::SRegistration *pRegistration = ex_card_search::Find("ex:lyrics");
	ASSERT_NE(pRegistration, nullptr);
	EXPECT_GT(pRegistration->m_Count, 0u);
}

TEST(ExCatalogSearch, InternalLabelsAliasesAndConfigsResolveWithoutOpeningTheirPages)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	struct SCase
	{
		const char *m_pQuery;
		const char *m_pCard;
	};
	const SCase aCases[] = {
		{"ex_dummy_distance_link", "ex:hj_assist"},
		{"ex_dummy_distance_link_style", "ex:hj_assist"},
		{"水滴", "ex:hj_assist"},
		{"inp_mousesens", "deck:controls-mouse"},
		{"Maximum cursor distance", "deck:controls-mouse"},
		{"inp_controller_tolerance", "deck:controls-controller"},
		{"player_name", "deck:tee-identity"},
		{"gfx_fsaa_samples", "deck:graphics-display"},
		{"ex_background_refresh_mode", "deck:graphics-display"},
		{"cl_refresh_rate_inactive", "deck:graphics-display"},
		{"后台帧率", "deck:graphics-display"},
		{"跟随显示器", "deck:graphics-display"},
		{"gfx_screen_refresh_rate", "deck:graphics-modes"},
		{"snd_volume", "deck:sound-volume"},
		{"Sound volume", "deck:sound-volume"},
		// 预测相关行已从「游戏玩法」搬到 DDNet 页「网络补偿」子页签的「客户端预测」卡：
		// 查询必须命中新卡，而不是继续指向搬走行的旧卡。
		{"cl_predict_events", "deck:ddnet-prediction"},
		{"Axiom dummy password", "ex:axiom_gores"},
		{"ex_axiom_auto_login", "ex:axiom_gores"},
		{"ex_auto_accept_team_invite", "ex:mini_features"},
		{"Show dummy position in movement info HUD", "deck:appearance-hud-ddrace"},
		{"ex_showhud_dummy_speed", "deck:appearance-hud-ddrace"},
		{"cl_replay_length", "deck:ddnet-demo"},
		{"预测余量", "deck:ddnet-prediction"},
		{"最大包份数", "deck:ddnet-prediction"},
		{"cl_background_entities", "deck:ddnet-background"},
		{"cl_chat_size", "deck:appearance-chat-settings"},
		{"ex_custom_font_cjk", "tclient:font"},
		{"CJK font weight:", "tclient:font"},
		{"中日韩字体字重", "tclient:font"},
		{"ex_cycle_tee_hue_dummy", "tclient:rainbow"},
		{"Vote yes", "deck:controls-miscellaneous"},
		{"Vote no", "deck:controls-miscellaneous"},
		{"+showweapontrajectory", "deck:controls-weapon"},
		{"Replay ghost sounds and effects", "tclient:ghost-tools"},
		{"ex_ghost_view_feedback", "tclient:ghost-tools"},
		{"影子回放音效", "tclient:ghost-tools"},
		{"地图点状调试路径", "ex:map_progress"},
		{"ex_player_stats_map_progress_dbg_route", "ex:map_progress"},
		// 四张曾缺索引/索引措辞过期的卡片：界面上的原文必须能直接命中。
		{"Lyrics language", "ex:lyrics"},
		{"Show lyrics in Dynamic Island", "ex:lyrics"},
		{"Enable Netease music Hook", "ex:lyrics"},
		{"Infinity symbol", "ex:timers"},
		{"Hook countdown size", "ex:timers"},
		{"ex_smtc_enable", "ex:dynamic_island"},
		{"ex_smtc_show_hud", "ex:dynamic_island"},
		{"Enable system media control", "ex:dynamic_island"},
		{"Show system media info on HUD", "ex:dynamic_island"},
		// 索引标签改写后仍按界面当前文案命中：滚动手感改成三档后，旧标签
		// （Original scroll feel / Restart smooth scrolling…）已在源码中消失。
		{"Scroll feel", "deck:graphics-interaction"},
		{"Spring damping", "deck:graphics-interaction"},
		{"End bounce", "deck:graphics-interaction"},
		// 输入光标样式行落在「界面动效」卡：配置名、英文界面文案与中文检索词都要直达该卡。
		{"ex_text_caret_style", "deck:graphics-interaction"},
		{"Text caret style", "deck:graphics-interaction"},
		{"输入光标样式", "deck:graphics-interaction"},
		// 旧标签删掉后靠卡片关键词兜底，检索意图不能丢。
		{"Config Filters", "deck:tclient-configs-actions"},
		{"Show enemy color in spectator menu", "deck:tclient-warlist"},
		// 取色入口是动作按钮文案，标签位置由别名承接。
		{"set color", "ex:pie_menu"},
	};
	for(const auto &Case : aCases)
	{
		SCOPED_TRACE(Case.m_pQuery);
		const auto Results = ex_card_registry::SearchCards(Case.m_pQuery, Model);
		const auto It = std::find_if(Results.begin(), Results.end(), [&](const auto &Result) {
			return std::string(Result.m_pStableId) == Case.m_pCard;
		});
		ASSERT_NE(It, Results.end());
		EXPECT_TRUE(ex_card_catalog::HasCardModule(It->m_pStableId));
		EXPECT_STREQ(It->m_Target.m_pStableId, Case.m_pCard);
	}
}

TEST(ExCatalogSearch, ControlPageCardsAreAllSearchable)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	const std::pair<const char *, const char *> aCases[] = {
		{"Mouse", "deck:controls-mouse"},
		{"Controller", "deck:controls-controller"},
		{"Key binds", "ex:key_binds"},
		{"Movement", "deck:controls-movement"},
		{"Weapon", "deck:controls-weapon"},
		{"Voting", "deck:controls-miscellaneous"},
		{"Chat", "deck:controls-chat"},
		{"Dummy", "deck:controls-dummy"},
		{"Miscellaneous", "deck:controls-miscellaneous"},
		{"Custom", "deck:controls-custom"},
		{"Bind", "ex:bind_editor"},
		{"Bind overview", "ex:bind_overview"},
	};
	for(const auto &[pQuery, pExpected] : aCases)
	{
		SCOPED_TRACE(pQuery);
		const auto Results = ex_card_registry::SearchCards(pQuery, Model);
		const auto It = std::find_if(Results.begin(), Results.end(), [pExpected](const auto &Result) {
			return std::string(Result.m_pStableId) == pExpected;
		});
		ASSERT_NE(It, Results.end());
		EXPECT_TRUE(ex_card_catalog::HasCardModule(It->m_pStableId));
	}

	const auto ChineseResults = ex_card_registry::SearchCards("控制", Model);
	for(const char *pExpected : {"deck:controls-mouse", "deck:controls-controller", "ex:key_binds", "deck:controls-movement",
		    "deck:controls-weapon", "deck:controls-chat", "deck:controls-dummy",
		    "deck:controls-miscellaneous", "deck:controls-custom", "ex:bind_editor", "ex:bind_overview"})
	{
		SCOPED_TRACE(pExpected);
		const auto It = std::find_if(ChineseResults.begin(), ChineseResults.end(), [pExpected](const auto &Result) {
			return std::string(Result.m_pStableId) == pExpected;
		});
		EXPECT_NE(It, ChineseResults.end());
	}
}

TEST(ExCatalogSearch, EveryKnownBindActionIsSearchableInItsGroupCard)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	for(const SKnownBindAction &Action : s_aKnownBindActions)
	{
		SCOPED_TRACE(Action.m_pLabel);
		ASSERT_LT((int)Action.m_Group, (int)EBindOptionGroup::NUM);
		const auto *pGroupCard = ex_card_registry::FindByStableId(s_apBindGroupCardStableIds[(int)Action.m_Group]);
		ASSERT_NE(pGroupCard, nullptr);
		const auto Target = ex_card_registry::ResolveCardNavigationTarget(*pGroupCard, Model);
		const char *pExpected = Target.m_pStableId;
		const auto Results = ex_card_registry::SearchCards(Action.m_pLabel, Model);
		const auto It = std::find_if(Results.begin(), Results.end(), [pExpected](const auto &Result) {
			return str_comp(Result.m_pStableId, pExpected) == 0;
		});
		ASSERT_NE(It, Results.end());
		const auto HasRevealKey = std::any_of(It->m_vMatchKeys.begin(), It->m_vMatchKeys.end(), [&Action](const std::string &Key) {
			return Key == Action.m_pLabel || Key == Action.m_pCommand || Key == Localize(Action.m_pLabel);
		});
		EXPECT_TRUE(HasRevealKey);
	}
}

TEST(ExCatalogSearch, SingingFindsTheMiscellaneousBindCard)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	const auto Results = ex_card_registry::SearchCards("唱歌", Model);
	const auto It = std::find_if(Results.begin(), Results.end(), [](const auto &Result) {
		return std::string(Result.m_pStableId) == "deck:controls-miscellaneous";
	});
	ASSERT_NE(It, Results.end());
	const auto HasRevealKey = std::any_of(It->m_vMatchKeys.begin(), It->m_vMatchKeys.end(), [](const std::string &Key) {
		return Key == "唱歌" || Key == "Singing" || Key == "+ex_sing";
	});
	EXPECT_TRUE(HasRevealKey);
}

TEST(ExCatalogSearch, EntityLayerOptionsResolveToTheAppearanceEntityCard)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	const std::pair<const char *, const char *> aQueries[] = {
		{"Overlay entities", "tclient:tile-outlines"},
		{"cl_overlay_entities", "tclient:tile-outlines"},
	};
	for(const auto &[pQuery, pExpected] : aQueries)
	{
		SCOPED_TRACE(pQuery);
		const auto Results = ex_card_catalog::SearchResultEntries(pQuery, Model);
		const auto It = std::find_if(Results.begin(), Results.end(), [pExpected](const auto &Result) {
			return std::string(Result.m_pStableId) == pExpected;
		});
		ASSERT_NE(It, Results.end());
		EXPECT_STREQ(It->m_pTab, "appearance-entity");
		EXPECT_TRUE(ex_card_catalog::HasCardModule(It->m_pStableId));
		EXPECT_TRUE(std::none_of(Results.begin(), Results.end(), [](const auto &Result) {
			return std::string(Result.m_pStableId) == "deck:ddnet-gameplay";
		}));
	}
}

TEST(ExCatalogSearch, TileOutlinesResolveToTheirAppearanceEntityCard)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	for(const char *pQuery : {"墙体轮廓", "Tile outlines", "可钩方块", "ex_outline", "ex_outline_width_solid"})
	{
		SCOPED_TRACE(pQuery);
		const auto Results = ex_card_catalog::SearchResultEntries(pQuery, Model);
		const auto It = std::find_if(Results.begin(), Results.end(), [](const auto &Result) {
			return std::string(Result.m_pStableId) == "tclient:tile-outlines";
		});
		ASSERT_NE(It, Results.end());
		EXPECT_STREQ(It->m_pTab, "appearance-entity");
		EXPECT_TRUE(ex_card_catalog::HasCardModule(It->m_pStableId));
	}
}

TEST(ExCatalogSearch, TileOutlinesKeepTheirTClientRendererInTheAppearanceEntityPage)
{
	using ex_card_catalog::ETClientCardFamily;
	using ex_card_catalog::TClientCardFamily;

	EXPECT_EQ(TClientCardFamily("tclient:tile-outlines"), ETClientCardFamily::MAIN);
	EXPECT_EQ(TClientCardFamily("ex:entity_overlay"), ETClientCardFamily::NONE);
	EXPECT_EQ(TClientCardFamily("deck:appearance-entity-render"), ETClientCardFamily::NONE);
	EXPECT_EQ(TClientCardFamily("tclient:input"), ETClientCardFamily::MAIN);
	EXPECT_EQ(TClientCardFamily("deck:ddnet-prediction"), ETClientCardFamily::NONE);
	EXPECT_EQ(TClientCardFamily("deck:tclient-bind-wheel-editor"), ETClientCardFamily::BIND_WHEEL);
	EXPECT_EQ(TClientCardFamily(nullptr), ETClientCardFamily::NONE);
	EXPECT_EQ(TClientCardFamily("tclient:unknown"), ETClientCardFamily::NONE);
}

TEST(ExCatalogSearch, ActionButtonTextDoesNotMatchCards)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	const auto HasSkinQueue = [&](const char *pQuery) {
		const auto Results = ex_card_registry::SearchCards(pQuery, Model);
		return std::any_of(Results.begin(), Results.end(), [](const auto &Result) {
			return std::string(Result.m_pStableId) == "deck:tee-skin-queue";
		});
	};
	EXPECT_TRUE(HasSkinQueue("皮肤队列"));
	EXPECT_TRUE(HasSkinQueue("Enable skin queue rotation"));
	EXPECT_FALSE(HasSkinQueue("将改动保存回此预设"));
	EXPECT_FALSE(HasSkinQueue("Save changes back to this preset"));
	EXPECT_FALSE(HasSkinQueue("回"));
}

TEST(ExCatalogSearch, ChineseQueryKeepsActualRowAndDropsLongHelp)
{
	struct CLocalizationCleanup
	{
		~CLocalizationCleanup() { g_Localization.Load("", nullptr, nullptr); }
	} Cleanup;
	g_Localization.Load("", nullptr, nullptr);
	g_Localization.AddString("Blank asset auto fallback", "空白资源自动回退", "");
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	const auto Results = ex_card_registry::SearchCards("回退", Model);
	const auto It = std::find_if(Results.begin(), Results.end(), [](const auto &Result) {
		return std::string(Result.m_pStableId) == "ex:mini_features";
	});
	ASSERT_NE(It, Results.end());
	EXPECT_NE(std::find(It->m_vMatchKeys.begin(), It->m_vMatchKeys.end(), "空白资源自动回退"), It->m_vMatchKeys.end());
	EXPECT_TRUE(std::none_of(It->m_vMatchKeys.begin(), It->m_vMatchKeys.end(), [](const std::string &Key) {
		return Key.find("自定义资源的贴图全透明") != std::string::npos;
	}));
}

TEST(ExCatalogSearch, PreviewHighlightsEveryResultCard)
{
	ex_settings_reveal::Clear();
	ex_settings_reveal::SetPreviews({
		{"ex:lyrics", {"Lyrics language"}},
		{"ex:mini_features", {"Blank asset auto fallback"}},
	});
	ex_settings_reveal::BeginCard("ex:mini_features", nullptr, true);
	EXPECT_TRUE(ex_settings_reveal::ShouldReveal("Blank asset auto fallback", nullptr));
	ex_settings_reveal::EndCard();
	ex_settings_reveal::BeginCard("ex:lyrics", nullptr, true);
	EXPECT_TRUE(ex_settings_reveal::ShouldReveal(nullptr, "Lyrics language"));
	ex_settings_reveal::EndCard();
	ex_settings_reveal::BeginCard("ex:other", nullptr, true);
	EXPECT_FALSE(ex_settings_reveal::ShouldReveal(nullptr, "Lyrics language"));
	ex_settings_reveal::EndCard();
	ex_settings_reveal::Clear();
}

TEST(ExCatalogSearch, MatchingLabelUsesSurfaceAwareHighlightUntilDrawingFinishes)
{
	std::unique_ptr<IEngineTextRender> pTextRender(CreateEngineTextRender());
	const ColorRGBA Original(0.2f, 0.4f, 0.6f, 0.5f);
	pTextRender->TextColor(Original);
	const ColorRGBA Outline = pTextRender->GetTextOutlineColor();
	{
		const ex_settings_highlight::CScopedLabelColor Highlight(pTextRender.get(), true);
		EXPECT_EQ(pTextRender->GetTextColor(), ui_token::color::SEARCH_MATCH_ON_DARK.WithAlpha(Original.a));
		EXPECT_EQ(pTextRender->GetTextOutlineColor(), Outline);
	}
	EXPECT_EQ(pTextRender->GetTextColor(), Original);
	{
		// 浅色卡片上改用深琥珀，避免白底浅黄字读不清。
		CUiScopedSurfaceText LightSurface(pTextRender.get(), ColorRGBA(0.96f, 0.96f, 0.96f, 1.0f));
		const ex_settings_highlight::CScopedLabelColor Highlight(pTextRender.get(), true);
		EXPECT_EQ(pTextRender->GetTextColor(), ui_token::color::SEARCH_MATCH_ON_LIGHT.WithAlpha(Original.a));
	}
	EXPECT_EQ(pTextRender->GetTextColor(), Original);
	{
		const ex_settings_highlight::CScopedLabelColor Unmatched(pTextRender.get(), false);
		EXPECT_EQ(pTextRender->GetTextColor(), Original);
	}
}

TEST(ExCatalogSearch, RevealRequestMatchesOnlyTargetRowAndExpires)
{
	ex_settings_reveal::Clear();
	ex_settings_reveal::Request("ex:lyrics", {"Lyrics language", "ex_lyrics_language"});
	ASSERT_TRUE(ex_settings_reveal::Pending());
	ex_settings_reveal::BeginCard("ex:other", nullptr, true);
	EXPECT_FALSE(ex_settings_reveal::ShouldReveal("Lyrics language", nullptr));
	ex_settings_reveal::EndCard();

	ex_settings_reveal::BeginCard("ex:lyrics", nullptr, true);
	EXPECT_TRUE(ex_settings_reveal::ShouldReveal("ex_lyrics_language", nullptr));
	EXPECT_TRUE(ex_settings_reveal::ShouldReveal(nullptr, "Lyrics language"));
	ex_settings_reveal::EndCard();
	EXPECT_FALSE(ex_settings_reveal::ShouldReveal(nullptr, "Lyrics language"));

	// 墙钟到期：不依赖目标卡是否绘制。
	ex_settings_reveal::State().m_ExpireSeconds = ex_settings_reveal::NowSeconds() - 1.0;
	EXPECT_FALSE(ex_settings_reveal::Pending());
	EXPECT_FALSE(ex_settings_reveal::ShouldReveal(nullptr, "Lyrics language"));

	ex_settings_reveal::Request("ex:lyrics", {"Lyrics language"});
	ex_settings_reveal::Clear();
	EXPECT_FALSE(ex_settings_reveal::Pending());
}

TEST(ExCatalogSearch, LongHelpEntryDoesNotBecomeRowMatch)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	const auto Results = ex_card_registry::SearchCards("fallback", Model);
	const auto It = std::find_if(Results.begin(), Results.end(), [](const auto &Result) {
		return std::string(Result.m_pStableId) == "ex:mini_features";
	});
	ASSERT_NE(It, Results.end());
	EXPECT_NE(std::find(It->m_vMatchKeys.begin(), It->m_vMatchKeys.end(), "Blank asset auto fallback"), It->m_vMatchKeys.end());
	EXPECT_TRUE(std::none_of(It->m_vMatchKeys.begin(), It->m_vMatchKeys.end(), [](const std::string &Key) {
		return Key.find("Automatically fall back") != std::string::npos;
	}));
}

TEST(ExCatalogSearch, MatchKeysCoverDisplayedMatches)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	const auto Results = ex_card_registry::SearchCards("lyrics", Model);
	const auto It = std::find_if(Results.begin(), Results.end(), [](const auto &Result) {
		return std::string(Result.m_pStableId) == "ex:lyrics";
	});
	ASSERT_NE(It, Results.end());
	ASSERT_FALSE(It->m_vMatches.empty());
	for(const std::string &Display : It->m_vMatches)
		EXPECT_NE(std::find(It->m_vMatchKeys.begin(), It->m_vMatchKeys.end(), Display), It->m_vMatchKeys.end()) << Display;
}

TEST(ExCatalogSearch, EveryQueryTokenMustMatchTheSameCard)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	const auto Multi = ex_card_registry::SearchCards("lyrics language", Model);
	EXPECT_TRUE(std::any_of(Multi.begin(), Multi.end(), [](const auto &Result) {
		return std::string(Result.m_pStableId) == "ex:lyrics";
	}));
	// 全角空格与半角空格同义。
	const auto FullWidth = ex_card_registry::SearchCards("lyrics　language", Model);
	EXPECT_TRUE(std::any_of(FullWidth.begin(), FullWidth.end(), [](const auto &Result) {
		return std::string(Result.m_pStableId) == "ex:lyrics";
	}));
	// 任一查询词没有命中时整张卡不返回。
	EXPECT_TRUE(ex_card_registry::SearchCards("lyrics zzzznotfound", Model).empty());
}

TEST(ExCatalogSearch, AspectRatioAliasesFindThePresetRow)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	for(const char *pQuery : {"画面比例", "游戏画面比例", "屏幕比例", "宽高比", "画面的比例", "huamian bili", "16:9", "１６：９"})
	{
		SCOPED_TRACE(pQuery);
		const auto Results = ex_card_registry::SearchCards(pQuery, Model);
		ASSERT_FALSE(Results.empty());
		EXPECT_STREQ(Results.front().m_pStableId, "ex:camera_view");
		const auto &vKeys = Results.front().m_vMatchKeys;
		EXPECT_NE(std::find(vKeys.begin(), vKeys.end(), "Aspect ratio preset"), vKeys.end());
	}
}

TEST(ExCatalogSearch, CommonQuestionPhrasingFindsTheReferencedSetting)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	for(const char *pQuery : {"请问画面比例在哪改？", "怎么调整画面比例", "how do I change the aspect ratio?"})
	{
		SCOPED_TRACE(pQuery);
		const auto Results = ex_card_registry::SearchCards(pQuery, Model);
		const auto It = std::find_if(Results.begin(), Results.end(), [](const auto &Result) {
			return str_comp(Result.m_pStableId, "ex:camera_view") == 0;
		});
		ASSERT_NE(It, Results.end());
		EXPECT_NE(std::find(It->m_vMatchKeys.begin(), It->m_vMatchKeys.end(), "Aspect ratio preset"), It->m_vMatchKeys.end());
	}
}

TEST(ExCatalogSearch, SearchToleratesOneTypoInTheReferencedSetting)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	for(const char *pQuery : {"aspct ratio", "apsect ratio", "画面比列"})
	{
		SCOPED_TRACE(pQuery);
		const auto Results = ex_card_registry::SearchCards(pQuery, Model);
		const auto It = std::find_if(Results.begin(), Results.end(), [](const auto &Result) {
			return str_comp(Result.m_pStableId, "ex:camera_view") == 0;
		});
		ASSERT_NE(It, Results.end());
		EXPECT_NE(std::find(It->m_vMatchKeys.begin(), It->m_vMatchKeys.end(), "Aspect ratio preset"), It->m_vMatchKeys.end());
	}
}

TEST(ExCatalogSearch, ChineseSearchParticlesFindShortServerNames)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	for(const char *pQuery : {"短服务器", "短的", "短地", "短得", "短的服务器", "短地服务器", "短得服务器", "短的服务器的名称"})
	{
		SCOPED_TRACE(pQuery);
		const auto Results = ex_card_registry::SearchCards(pQuery, Model);
		const auto It = std::find_if(Results.begin(), Results.end(), [](const auto &Result) {
			return str_comp(Result.m_pStableId, "ex:mini_features") == 0;
		});
		ASSERT_NE(It, Results.end());
		EXPECT_NE(std::find(It->m_vMatchKeys.begin(), It->m_vMatchKeys.end(), "Short server names"), It->m_vMatchKeys.end());
	}
}

TEST(ExCatalogSearch, FuzzySearchKeepsUnmatchedWordsAndShortQueriesFromAddingResults)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	EXPECT_TRUE(ex_card_registry::SearchCards("aspct zzzznotfound", Model).empty());
	EXPECT_TRUE(ex_card_registry::SearchCards("voce zzzznotfound", Model).empty());
	EXPECT_TRUE(ex_card_registry::SearchCards("眹", Model).empty());
	EXPECT_TRUE(ex_card_registry::SearchCards("16:8", Model).empty());
}

TEST(ExCatalogSearch, RemovedConsoleCardDoesNotAppearInResults)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	const auto Results = ex_card_registry::SearchCards("console font", Model);
	EXPECT_FALSE(std::any_of(Results.begin(), Results.end(), [](const auto &Result) {
		return std::string(Result.m_pStableId) == "ex:console";
	}));
}

TEST(ExCatalogSearch, TitleMatchesRankAheadOfSettingText)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	const auto Results = ex_card_registry::SearchCards("Chat bubbles", Model);
	ASSERT_FALSE(Results.empty());
	EXPECT_STREQ(Results.front().m_pStableId, "ex:chat_bubble");
}

TEST(ExCatalogSearch, UnicodeCaseInsensitiveExactTitleRanksAheadOfPartialTitle)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	const auto Results = ex_card_registry::SearchCards("SKIN", Model);
	const auto Exact = std::find_if(Results.begin(), Results.end(), [](const auto &Result) {
		return str_comp(Result.m_pStableId, "deck:tee7-editor") == 0;
	});
	const auto Partial = std::find_if(Results.begin(), Results.end(), [](const auto &Result) {
		return str_comp(Result.m_pStableId, "deck:tee-skin-options") == 0;
	});
	ASSERT_NE(Exact, Results.end());
	ASSERT_NE(Partial, Results.end());
	EXPECT_LT(std::distance(Results.begin(), Exact), std::distance(Results.begin(), Partial));
}

TEST(ExCatalogSearch, ResultCarriesMatchedSettingText)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	const auto LabelResults = ex_card_registry::SearchCards("Lyrics language", Model);
	const auto LabelIt = std::find_if(LabelResults.begin(), LabelResults.end(), [](const auto &Result) {
		return std::string(Result.m_pStableId) == "ex:lyrics";
	});
	ASSERT_NE(LabelIt, LabelResults.end());
	ASSERT_FALSE(LabelIt->m_vMatches.empty());
	const char *pExpectedLabel = Localize("Lyrics language");
	EXPECT_NE(std::find(LabelIt->m_vMatches.begin(), LabelIt->m_vMatches.end(), pExpectedLabel), LabelIt->m_vMatches.end());
	EXPECT_NE(std::find(LabelIt->m_vMatchKeys.begin(), LabelIt->m_vMatchKeys.end(), std::string("Lyrics language")), LabelIt->m_vMatchKeys.end());
	EXPECT_NE(std::find(LabelIt->m_vMatchKeys.begin(), LabelIt->m_vMatchKeys.end(), std::string(pExpectedLabel)), LabelIt->m_vMatchKeys.end());

	// 预计算小写预筛不能改变大小写不敏感的匹配。
	const auto UpperResults = ex_card_registry::SearchCards("LYRICS LANGUAGE", Model);
	EXPECT_NE(std::find_if(UpperResults.begin(), UpperResults.end(), [](const auto &Result) {
		return std::string(Result.m_pStableId) == "ex:lyrics";
	}),
		UpperResults.end());

	const auto ConfigResults = ex_card_registry::SearchCards("ex_lyrics_language", Model);
	const auto ConfigIt = std::find_if(ConfigResults.begin(), ConfigResults.end(), [](const auto &Result) {
		return std::string(Result.m_pStableId) == "ex:lyrics";
	});
	ASSERT_NE(ConfigIt, ConfigResults.end());
	ASSERT_FALSE(ConfigIt->m_vMatches.empty());
	EXPECT_NE(std::find(ConfigIt->m_vMatches.begin(), ConfigIt->m_vMatches.end(), "ex_lyrics_language"), ConfigIt->m_vMatches.end());
	EXPECT_NE(std::find(ConfigIt->m_vMatchKeys.begin(), ConfigIt->m_vMatchKeys.end(), std::string("ex_lyrics_language")), ConfigIt->m_vMatchKeys.end());
	EXPECT_LE(ConfigIt->m_vMatches.size(), 3u);
}

TEST(ExCatalogSearch, RevealKeysMatchLabelOrLocalizedText)
{
	const std::vector<std::string> vKeys = {"Lyrics language", "ex_lyrics_language", "歌词语言"};
	EXPECT_TRUE(ex_settings_reveal::KeyMatches(vKeys, "ex_lyrics_language", nullptr));
	EXPECT_TRUE(ex_settings_reveal::KeyMatches(vKeys, nullptr, "歌词语言"));
	EXPECT_FALSE(ex_settings_reveal::KeyMatches(vKeys, "other-config", "其他文案"));
	EXPECT_FALSE(ex_settings_reveal::KeyMatches({}, "ex_lyrics_language", nullptr));
}

TEST(ExCatalogSearch, AliasesAndCardLabelsProduceOneEditableResult)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	const auto Results = ex_card_registry::SearchCards("激光", Model);
	EXPECT_EQ(std::count_if(Results.begin(), Results.end(), [](const auto &Result) {
		return std::string(Result.m_pStableId) == "deck:appearance-laser-enhanced";
	}),
		1);
	EXPECT_TRUE(std::none_of(Results.begin(), Results.end(), [](const auto &Result) {
		return std::string(Result.m_pStableId) == "ex:laser";
	}));
}

TEST(ExCatalogSearch, LaserStyleQueriesFindTheEditableSelector)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	for(const char *pQuery : {"ex_laser_style", "激光样式", "lizi dianhu", "Pulse Surge"})
	{
		SCOPED_TRACE(pQuery);
		const auto Results = ex_card_registry::SearchCards(pQuery, Model);
		const auto It = std::find_if(Results.begin(), Results.end(), [](const auto &Result) {
			return std::string(Result.m_pStableId) == "deck:appearance-laser-enhanced";
		});
		ASSERT_NE(It, Results.end());
		EXPECT_STREQ(It->m_Target.m_pStableId, "deck:appearance-laser-enhanced");
		EXPECT_NE(std::find(It->m_vMatchKeys.begin(), It->m_vMatchKeys.end(), "ex_laser_style"), It->m_vMatchKeys.end());
	}
}

TEST(ExCatalogSearch, AliasNavigationUsesTheSavedLocationOfItsEditableCard)
{
	const auto Defaults = ex_card_registry::BuildDefaultEntries();
	ex_card_order::CModel Model;
	Model.SetEntries(Defaults);
	Model.MoveToTab("deck:appearance-laser-enhanced", "function", 2, 0);
	char aSaved[32768];
	ASSERT_TRUE(Model.Serialize(aSaved, sizeof(aSaved)));
	ex_card_order::CModel Reloaded;
	ASSERT_TRUE(Reloaded.LoadMerged(aSaved, Defaults));
	const auto *pAlias = ex_card_registry::FindByStableId("ex:laser");
	ASSERT_NE(pAlias, nullptr);
	const auto Target = ex_card_registry::ResolveCardNavigationTarget(*pAlias, Reloaded);
	EXPECT_STREQ(Target.m_pTab, "function");
	EXPECT_STREQ(Target.m_pStableId, "deck:appearance-laser-enhanced");
	const auto Results = ex_card_registry::SearchCards("激光", Reloaded);
	const auto It = std::find_if(Results.begin(), Results.end(), [](const auto &Result) {
		return std::string(Result.m_pStableId) == "deck:appearance-laser-enhanced";
	});
	ASSERT_NE(It, Results.end());
	EXPECT_STREQ(It->m_Target.m_pTab, "function");
}

TEST(ExCatalogSearch, RemovedFavoriteMapsCardHasNoSearchMetadata)
{
	const ex_card_registry::SCardSettingSearch *pSettings = nullptr;
	size_t Count = 0;
	EXPECT_FALSE(ex_card_catalog::FindSearchMetadata("ex:favorite_maps", &pSettings, &Count));
	EXPECT_EQ(ex_card_search::Find("ex:favorite_maps"), nullptr);
}

TEST(ExCatalogSearch, RemovedTranslateUiCardHasNoSearchMetadata)
{
	for(const char *pStableId : {"ex:translate_ui"})
	{
		SCOPED_TRACE(pStableId);
		const ex_card_registry::SCardSettingSearch *pSettings = nullptr;
		size_t Count = 0;
		EXPECT_FALSE(ex_card_catalog::FindSearchMetadata(pStableId, &pSettings, &Count));
		EXPECT_EQ(ex_card_search::Find(pStableId), nullptr);
		ex_card_order::CModel Model;
		Model.SetEntries(ex_card_registry::BuildDefaultEntries());
		EXPECT_TRUE(ex_card_registry::SearchCards(pStableId, Model).empty());
	}
}

namespace
{
	void ExpectSearchRow(const ex_card_order::CModel &Model, const char *pQuery, const char *pCard, const char *pKey)
	{
		SCOPED_TRACE(pQuery);
		const auto Results = ex_card_registry::SearchCards(pQuery, Model);
		const auto It = std::find_if(Results.begin(), Results.end(), [&](const auto &Result) {
			return str_comp(Result.m_pStableId, pCard) == 0;
		});
		ASSERT_NE(It, Results.end());
		EXPECT_STREQ(It->m_Target.m_pStableId, pCard);
		EXPECT_TRUE(ex_settings_reveal::KeyMatches(It->m_vMatchKeys, pKey, nullptr));
	}
}

TEST(ExCatalogSearch, LyricsUseTheirOwnControlsAndNavigationTarget)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	ExpectSearchRow(Model, "ex_lyrics_enable", "ex:lyrics", "Enable lyrics");
	ExpectSearchRow(Model, "自动识别 正在播放", "ex:lyrics", "Enable lyrics");
	ExpectSearchRow(Model, "Enable Netease music Hook", "ex:lyrics", "Enable lyrics");
	const auto Results = ex_card_registry::SearchCards("歌词", Model);
	const auto It = std::find_if(Results.begin(), Results.end(), [](const auto &Result) {
		return std::string(Result.m_pStableId) == "ex:lyrics";
	});
	ASSERT_NE(It, Results.end());
	EXPECT_TRUE(ex_card_catalog::HasCardModule(It->m_pStableId));
	EXPECT_STREQ(It->m_Target.m_pStableId, "ex:lyrics");
}

TEST(ExCatalogSearch, ChineseAbbreviationsKeepTheMatchingRows)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	ExpectSearchRow(Model, "深冻轮廓", "tclient:tile-outlines", "Deep freeze");
	ExpectSearchRow(Model, "cl_overlay_entities", "tclient:tile-outlines", "Overlay entities");
	ExpectSearchRow(Model, "聊天背景", "deck:appearance-chat-settings", "Chat background color");
	ExpectSearchRow(Model, "显示聊天框滚动条", "deck:appearance-chat-settings", "Show chat scrollbar");
	ExpectSearchRow(Model, "滚动条位置", "deck:appearance-chat-settings", "Scrollbar position");
}

TEST(ExCatalogSearch, NameplateDistanceAndCommandFindTheAlwaysVisibleSwitch)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	for(const char *pQuery : {"始终显示铭牌", "准星距离", "cl_nameplates_always"})
		ExpectSearchRow(Model, pQuery, "deck:appearance-name-plate-settings", "cl_nameplates_always");
}

TEST(ExCatalogSearch, PinyinUsesLocalizedLabelsAndAliases)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	ExpectSearchRow(Model, "sd", "tclient:tile-outlines", "Deep freeze");
	ExpectSearchRow(Model, "shendong", "tclient:tile-outlines", "Deep freeze");
	ExpectSearchRow(Model, "qtlk", "tclient:tile-outlines", "Tile outlines");

	struct CUnloadLanguage
	{
		~CUnloadLanguage() { g_Localization.Load("", nullptr, nullptr); }
	} Unload;
	g_Localization.Load("", nullptr, nullptr);
	g_Localization.AddString("Lyrics language", "紫鹊", "");
	ExpectSearchRow(Model, "zique", "ex:lyrics", "紫鹊");
	ExpectSearchRow(Model, "zq", "ex:lyrics", "Lyrics language");
	g_Localization.AddString("Lyrics language", "白鹤", "");
	ExpectSearchRow(Model, "baihe", "ex:lyrics", "白鹤");
	const auto Old = ex_card_registry::SearchCards("zique", Model);
	EXPECT_TRUE(std::none_of(Old.begin(), Old.end(), [](const auto &Card) {
		return str_comp(Card.m_pStableId, "ex:lyrics") == 0 && ex_settings_reveal::KeyMatches(Card.m_vMatchKeys, "Lyrics language", nullptr);
	}));
}

TEST(ExCatalogSearch, MisspellingsAndTranspositionsKeepTheReferencedRow)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	ExpectSearchRow(Model, "outlne", "tclient:tile-outlines", "Tile outlines");
	ExpectSearchRow(Model, "scoreborad", "deck:controls-miscellaneous", "Scoreboard");
	ExpectSearchRow(Model, "frezee", "tclient:tile-outlines", "Freeze");
	ExpectSearchRow(Model, "帧虑", "deck:graphics-display", "Render frame rate limit");
	ExpectSearchRow(Model, "tile outlne", "tclient:tile-outlines", "Tile outlines");
	ExpectSearchRow(Model, "hdu", "deck:appearance-hud-ddrace", "HUD rainbow colors");
}

TEST(ExCatalogSearch, SynonymsResolveToSettingsWithDifferentLabels)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	ExpectSearchRow(Model, "fps", "deck:graphics-display", "Render frame rate limit");
	ExpectSearchRow(Model, "显示 FPS", "deck:graphics-display", "cl_show_perf");
	ExpectSearchRow(Model, "假人", "deck:controls-dummy", "Dummy Control");
	ExpectSearchRow(Model, "勾子", "ex:bind_editor", "Hook");
}

TEST(ExCatalogSearch, ConfigTyposUseTheSameKeyWithAndWithoutPrefix)
{
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	for(const char *pQuery : {"ex_lyrcs_langauge", "lyrcs_langauge"})
		ExpectSearchRow(Model, pQuery, "ex:lyrics", "ex_lyrics_language");
	for(const char *pQuery : {"cl_chat_backgruond_color", "chat_backgruond_color"})
		ExpectSearchRow(Model, pQuery, "deck:appearance-chat-settings", "cl_chat_background_color");
}

TEST(ExCatalogSearch, ExactResultsPrecedeFuzzyResultsInTheSameQuery)
{
	struct CUnloadLanguage
	{
		~CUnloadLanguage() { g_Localization.Load("", nullptr, nullptr); }
	} Unload;
	g_Localization.Load("", nullptr, nullptr);
	g_Localization.AddString("Lyrics language", "outlne", "");
	ex_card_order::CModel Model;
	Model.SetEntries(ex_card_registry::BuildDefaultEntries());
	const auto Results = ex_card_registry::SearchCards("outlne", Model);
	ASSERT_FALSE(Results.empty());
	EXPECT_STREQ(Results.front().m_pStableId, "ex:lyrics");
	EXPECT_TRUE(std::any_of(Results.begin() + 1, Results.end(), [](const auto &Card) {
		return str_comp(Card.m_pStableId, "tclient:tile-outlines") == 0;
	}));
	for(const char *pNoise : {"qzjxv", "桦鹭渺", "ex_zxq_vjq", "scoreborad zzzznotfound"})
		EXPECT_TRUE(ex_card_registry::SearchCards(pNoise, Model).empty()) << pNoise;
}

TEST(ExCatalogSearch, LocateResultsReachTheReorganizedDecks)
{
	ex_card_order::CModel Model;
	ASSERT_TRUE(Model.LoadMerged(
		"ex:weapon_animation|visual|left|0;ex:gores|function|right|0;ex:chat_bubble|hud|left|0;"
		"ex:better_scoreboard|function|left|0;deck:tclient-configs-actions|tclient-configs|full|0;",
		ex_card_registry::BuildDefaultEntries()));
	ASSERT_TRUE(ex_card_registry::RepairMisplacedCardTabs(Model));

	struct SCase
	{
		const char *m_pQuery;
		const char *m_pStableId;
		const char *m_pTab;
	};
	const SCase aCases[] = {
		{"ex_weapon_switch_anim", "ex:weapon_animation", "tee-effects"},
		{"ex_gores", "ex:gores", "ex-gameplay"},
		{"ex_scoreboard_scroll", "ex:better_scoreboard", "hud"},
		{"ex_ui_compact_list", "deck:tclient-configs-actions", "controls-configs"},
		{"ex_cursor_rotation", "deck:controls-mouse", "controls"},
		{"ex_hook_countdown_warning_color", "ex:timers", "hud"},
		{"ex_switch_countdown_mode", "ex:timers", "hud"},
		{"ex_ui_scale", "deck:graphics-theme", "graphics-visual"},
		{"ex_emoticon_shadow", "ex:emoticons", "visual"},
		{"ex_cycle_tee_hue_speed", "tclient:rainbow", "tee-effects"},
		{"cl_prediction_margin", "deck:ddnet-prediction", "ddnet-prediction"},
		{"ex_steam_auto_launch", "deck:general-client", "general"},
		{"cl_run_on_join", "deck:ddnet-miscellaneous", "ddnet"},
		{"ex_execute_on_join_delay", "deck:ddnet-miscellaneous", "ddnet"},
		{"ex_nameplate_ping_circle", "deck:appearance-name-plate-settings", "appearance-name-plate"},
		{"ex_text_caret_style", "deck:graphics-interaction", "graphics-visual"},
		{"ex_auto_reply_muted_message", "ex:qiafen", "ex-gameplay"},
		{"ex_cursor_in_spec_alpha", "deck:appearance-hud-main", "appearance-hud"},
		{"ex_mini_vote_hud", "deck:appearance-hud-main", "appearance-hud"},
		{"ex_show_center_width", "tclient:hud", "appearance-hud"},
	};
	for(const auto &Case : aCases)
	{
		SCOPED_TRACE(Case.m_pStableId);
		const auto vResults = ex_card_registry::SearchCards(Case.m_pQuery, Model);
		const auto It = std::find_if(vResults.begin(), vResults.end(), [&](const auto &Result) {
			return str_comp(Result.m_pStableId, Case.m_pStableId) == 0;
		});
		ASSERT_NE(It, vResults.end());
		EXPECT_STREQ(It->m_Target.m_pTab, Case.m_pTab);
		EXPECT_STREQ(It->m_Target.m_pStableId, Case.m_pStableId);
		const auto &vCards = ex_card_catalog::CatalogPageStableIds(It->m_Target.m_pTab);
		EXPECT_TRUE(std::any_of(vCards.begin(), vCards.end(), [&](const char *pId) { return str_comp(pId, It->m_Target.m_pStableId) == 0; }));
		EXPECT_TRUE(ex_settings_reveal::KeyMatches(It->m_vMatchKeys, Case.m_pQuery, nullptr));
	}
}

TEST(ExCatalogSearch, OldFontCursorAliasFindsTheFontOnGraphicsBeforeLayoutLoads)
{
	const ex_card_order::CModel Empty;
	const auto *pAlias = ex_card_registry::FindByStableId("tclient:visual-font-cursor");
	ASSERT_NE(pAlias, nullptr);
	const auto Target = ex_card_registry::ResolveCardNavigationTarget(*pAlias, Empty);
	EXPECT_STREQ(Target.m_pTab, "graphics-visual");
	EXPECT_STREQ(Target.m_pStableId, "tclient:font");
	EXPECT_FALSE(ex_card_catalog::HasCardModule(pAlias->m_pStableId));
}
