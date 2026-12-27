#ifndef GAME_CLIENT_EXUI_CARDS_EXCARDCATALOG_H
#define GAME_CLIENT_EXUI_CARDS_EXCARDCATALOG_H

#include <game/client/ExUi/ExModuleTypes.h>
#include <game/client/ExUi/SettingsCardDeck.h>
#include <game/client/ExUi/SettingsPageLayout.h>
#include <game/client/ExUi/SettingsRowReveal.h>
#include <game/client/ExUi/UiContext.h>
#include <game/client/ui.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class CGameClient;
class CMenus;
class CScrollRegion;

// 全局卡片目录：每张设置卡片的构造入口（标题/测量/重测版本/预布局输入/内容渲染）
// 都由卡片模块文件自己提供，页面只声明"这个页面有哪些卡片"。
// 这样卡片可以在任意页面（如搜索页）以完整、可交互的形态复用，
// 而不是在页面里复制一份渲染代码或退化成跳转链接。
namespace ex_card_catalog
{
	// 栖梦侧栏分类各自拥有的卡片（stableId 清单，与 ExCardRegistry 的 Placement 表同源）。
	const std::vector<const char *> &VisualCardStableIds();
	const std::vector<const char *> &FunctionCardStableIds();
	const std::vector<const char *> &HudCardStableIds();
	const std::vector<const char *> &BindCardStableIds();
	const std::vector<const char *> &NameplateCardStableIds();
	const std::vector<const char *> &TitleCardStableIds();
	const std::vector<const char *> &TeeCardStableIds();
	const std::vector<const char *> &GeneralCardStableIds();
	const std::vector<const char *> &ControlsCardStableIds();
	uint64_t GeneralMeasureContentRevision();
	uint64_t NameplateMeasureContentRevision();
	uint64_t BlockWordsLayoutRevision();

	// 该 stableId 是否有可构造的卡片模块（用于搜索页过滤与页面自检）。
	bool HasCardModule(const char *pStableId);
	bool IsStandardCard(const char *pStableId);
	int StandardCardFamily(const char *pStableId);
	const std::vector<const char *> &CatalogPageStableIds(const char *pTab);
	// 全目录卡片的重测版本聚合（任一卡的内容高度依赖项变化即失效），页面把它折进 DefinitionsRevision。
	// 列表数量由页面提供，让异步资源加载也能触发搜索页重新测量。
	uint64_t MeasureContentRevision(size_t LanguageCount = 0, size_t ThemeCount = 0);

	enum class ETClientCardPass
	{
		MEASURE,
		RENDER,
		REVISION
	};
	struct STClientCardResult
	{
		float m_Height = 0.0f;
		uint64_t m_Revision = 0;
	};
	enum class ETClientCardFamily
	{
		NONE,
		MAIN,
		BIND_WHEEL,
		WARLIST,
		PROFILES,
		CONFIGS,
	};
	ETClientCardFamily TClientCardFamily(const char *pStableId);
	bool IsTClientCard(const char *pStableId);

	// 功能分类卡片的布局版本。编辑行与文本缓存由各自卡片模块维护，
	// 页面和搜索页使用同一份状态进行测量。
	struct SExFunctionCardLayoutState
	{
		uint64_t m_BlockWordsRevision = 1;
		uint64_t m_KeywordRulesRevision = 1;
		size_t m_KeywordRulesCount = 0;
		bool m_KeywordRulesHalfFilled = false;
		bool m_CrossServerFollowActive = false;
		uint64_t m_LyricsSourceRevision = 0;
	};

	void FillLyricsLayoutState(SExFunctionCardLayoutState &State, const CGameClient &GameClient);
	void FillKeywordReplyLayoutState(SExFunctionCardLayoutState &State);

	// 卡片构造上下文：页面把自己的 UI 尺度、布局帧、折叠状态与持久化回调注入进来。
	// 卡片模块只依赖本结构，不依赖任何页面函数局部状态。
	struct SExCardBuildContext
	{
		CMenus *m_pMenus = nullptr;
		bool m_ReadOnly = false;
		SSettingsPageLayoutFrame m_Page{};
		SSettingsContentMetrics m_Metrics{};
		float m_LabelWidth = 0.0f;
		IUiContext m_UiContext{};
		CScrollRegion *m_pScrollRegion = nullptr;
		// 卡片内容基座（ExSettingsCardStyle）：卡片模块的渲染参数不依赖页面类型。
		float m_Padding = 14.0f;
		float m_CornerRadius = 10.0f;
		// 折叠状态按 EExModuleId 索引，页面持有（同一份状态被所有页面与搜索页共享）。
		bool *m_pCollapsed = nullptr;
		CButtonContainer *m_pCollapseButtons = nullptr;
		void (*m_pToggleCollapsed)(void *pUser, ex_module::EExModuleId Id) = nullptr;
		void *m_pToggleCollapsedUser = nullptr;
		// 卡片从折叠切回展开时通知页面让测量缓存失效（例如关键词回复需要重新同步编辑行）。
		void (*m_pOnCardExpanded)(void *pUser, ex_module::EExModuleId Id) = nullptr;
		void *m_pOnCardExpandedUser = nullptr;
		const SExFunctionCardLayoutState *m_pFunctionLayout = nullptr;
	};

	// 按 stableId 构造一张卡片 definition；未注册（无卡片模块）时返回 false。
	// 页面只做"取清单 → 逐张构造 → 交给 CSettingsCardDeck"。
	bool BuildCard(const SExCardBuildContext &Ctx, const char *pStableId, SSettingsCardDefinition &Out);
	void BuildCards(const SExCardBuildContext &Ctx, const std::vector<const char *> &vStableIds, std::vector<SSettingsCardDefinition> &vOut);
	// 卡片构建计时：只用来定位"打开某设置页卡住"是哪些卡片定义吃掉的，
	// 每张卡两次 time_get，总开关由调用方按帧控制（非调试页面不会有输出）。
	void ResetCardBuildTimings();
	void LogCardBuildTimings(const char *pPage);

	// 搜索页用的卡片目录条目：stableId + 该卡当前所在分类（导航目标），
	// 由 ExCardRegistry 的默认 Placement 表与当前布局模型共同解析。
	struct SExSearchResultEntry
	{
		const char *m_pStableId = nullptr;
		const char *m_pTab = nullptr;
		std::string m_Title;
		std::string m_Description;
	};
	std::vector<SExSearchResultEntry> SearchResultEntries(const char *pQuery, const ex_card_order::CModel &Model);
	// 搜索页卡片清单（含每张卡的当前稳定顺序与列），可直接喂给 ex_card_order::CModel::SetEntries。
	std::vector<ex_card_order::SEntry> BuildSearchModelEntries(const std::vector<SExSearchResultEntry> &vResults);

	// 三个分类各自的卡片模块实现（供 BuildCard 分派，通常不需要直接调用）。
	bool BuildVisualCard(const SExCardBuildContext &Ctx, ex_module::EExModuleId Id, SSettingsCardDefinition &Out);
	bool BuildFunctionCard(const SExCardBuildContext &Ctx, ex_module::EExModuleId Id, SSettingsCardDefinition &Out);
	bool BuildHudCard(const SExCardBuildContext &Ctx, ex_module::EExModuleId Id, SSettingsCardDefinition &Out);
	bool BuildAppearancePresetCard(const SExCardBuildContext &Ctx, SSettingsCardDefinition &Out);
	bool BuildBindCard(const SExCardBuildContext &Ctx, SSettingsCardDefinition &Out);
	bool BuildBindOverviewCard(const SExCardBuildContext &Ctx, SSettingsCardDefinition &Out);
	bool BuildSelfKillProtectionCard(const SExCardBuildContext &Ctx, SSettingsCardDefinition &Out);

	// 卡片模块调用菜单内容渲染/输入助手的受控入口（CMenus 只对本结构开放友元）。
	// 卡片模块是独立文件，不能直接触达 CMenus 的私有内容函数；
	// 这里显式列出“卡片可以调用哪些渲染/输入助手”，避免把整类成员公开出去。
	struct ExCardRenderHook
	{
		static bool Personalization(CMenus *pMenus, CUIRect &Content, const char *pStableId, const SSettingsContentMetrics &Metrics, bool ReadOnly = false, bool DrawDivider = true, const char *pLabel = nullptr);
		// 同上，另给出内容显隐进度：返回值在收起过渡播完前仍为 true，调用方据此
		// 继续声明内容，配合 CSettingsContentRevealScope 做高度+淡入过渡。
		static bool PersonalizationReveal(CMenus *pMenus, CUIRect &Content, const char *pStableId, const SSettingsContentMetrics &Metrics, float *pRevealOut, bool ReadOnly = false, bool DrawDivider = true, const char *pLabel = nullptr);
		static STClientCardResult RunTClientCard(const SExCardBuildContext &Ctx, const char *pStableId, CUIRect &Content, ETClientCardPass Pass);
		static uint64_t PrepareTClientCards(const SExCardBuildContext &Ctx, const std::vector<const char *> &vIds);
		static bool BuildTClientCard(const SExCardBuildContext &Ctx, const char *pStableId, SSettingsCardDefinition &Out);
		static uint64_t PrepareStandardCardFamily(const SExCardBuildContext &Ctx, int Family, std::vector<SSettingsCardDefinition> *pCards);
		static uint64_t PrepareStandardCards(const SExCardBuildContext &Ctx, const std::vector<const char *> &vStableIds);
		static bool BuildStandardCard(const SExCardBuildContext &Ctx, const char *pStableId, SSettingsCardDefinition &Out);
		static uint64_t PrepareControlsCards(CMenus *pMenus, float ContentWidth, bool ReadOnly, CScrollRegion *pScrollRegion);
		static bool BuildControlsCard(const SExCardBuildContext &Ctx, const char *pStableId, SSettingsCardDefinition &Out);
		static void RenderScreenshotWatermarkSettings(const SExCardBuildContext &Ctx, CUIRect Content, bool ShowEnable = true);
		static bool BuildGeneralCard(const SExCardBuildContext &Ctx, const char *pStableId, SSettingsCardDefinition &Out);
		static bool BuildConfigFilesCard(const SExCardBuildContext &Ctx, SSettingsCardDefinition &Out);
		static bool BuildNameplateCard(const SExCardBuildContext &Ctx, const char *pStableId, SSettingsCardDefinition &Out);
		static bool BuildWaterHammerCard(const SExCardBuildContext &Ctx, ex_module::EExModuleId Id, SSettingsCardDefinition &Out);
		static bool BuildTitleCard(const SExCardBuildContext &Ctx, const char *pStableId, SSettingsCardDefinition &Out);
		// 聊天框里「一条消息」的样子：消息底色 + 发言人名字 + 内容。
		static void RenderExSponsorChatMessagePreview(CMenus *pMenus, const CUIRect &Rect, const char *pTitle, int Style, double TimeSeconds);
		static bool BuildTeeCard(const SExCardBuildContext &Ctx, const char *pStableId, SSettingsCardDefinition &Out);
		static bool RenderExFunctionCheckbox(CMenus *pMenus, const void *pId, const char *pTextId, const char *pText, int *pValue, CUIRect *pRect, bool PrewarmOnly);
		static bool RenderExFunctionCheckboxRow(CMenus *pMenus, CUIRect &Content, float LineHeight, float LineSpacing, const void *pId, const char *pTextId, const char *pText, int *pValue, bool PrewarmOnly, const char *pTooltip = nullptr);
		static bool RenderExVisualCheckbox(CMenus *pMenus, CUIRect &Content, float LineHeight, float LineSpacing, const void *pId, const char *pTextId, const char *pText, int *pValue, const char *pTooltip = nullptr);
		static void RenderExVisualStreamerContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float LineSpacing);
		static void RenderExVisualWeaponAnimationContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, float ContentGap, bool PrewarmOnly);
		static void RenderExVisualChatBubbleContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly);
		static void RenderExVisualSpectatorModeContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly);
		static void RenderExVisualCameraViewContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly);
		static void RenderExVisualSkinAppearanceContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly);
		static void RenderExVisualSkinTransitionContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly);
		static void RenderExFunctionGoresActorContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float LineSpacing, bool PrewarmOnly);
		static void RenderExFunctionGoresContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly);
		static void RenderExFunctionAxiomGoresContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly);
		static void RenderExFunctionEmoticonsContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth);
		static void RenderExSelfKillProtectionContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly);
		// 本地差异：远程的这两个入口已把 BodySize/LabelWidth 从参数表里去掉，本地既有的
		// CMenus::RenderExFunctionMiniFeaturesContent 仍需要
		// 它们来排版，故桥接按**本地签名**保留并透传这两个参数（以本地实现为准，不改本地行为）。
		static void RenderExFunctionMiniFeaturesContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly);
		static void RenderExAppearancePresetContent(CMenus *pMenus, CUIRect &Content, const SSettingsContentMetrics &Metrics, bool PrewarmOnly);
		static void RenderExConsoleContent(CMenus *pMenus, CUIRect &Content, const SSettingsContentMetrics &Metrics, bool PrewarmOnly);
		static void RenderExFunctionImeContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly);
		static void RenderExFunctionBetterScoreboardContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly);
		static void RenderExFunctionFriendNotifyContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly);
		static void RenderExFunctionBlockWordsContent(CMenus *pMenus, CUIRect &Content, float UiScale, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly);
		static void RenderExFunctionTranslateContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly);
		static void RenderExFunctionKeywordReplyContent(CMenus *pMenus, CUIRect &Content, float UiScale, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly);
		static void RenderExFunctionPieMenuContent(CMenus *pMenus, CUIRect &Content, float UiScale, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, float ButtonHeight, float CardPadding, float CardCornerRadius, bool PrewarmOnly);
		static void RenderExPeerSettings(CMenus *pMenus, CUIRect &Content, bool Voice, bool ReadOnly);
		static void RenderExFunctionHJAssistContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly);
		static void RenderExHudDummyMiniViewContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool Expanded, bool PrewarmOnly);
		static void RenderExHudCoordsContent(CMenus *pMenus, CUIRect &Content, const SSettingsContentMetrics &Metrics, float LabelWidth, bool PrewarmOnly);
		static void RenderExHudPlayerStatsContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly);
		static void RenderExHudInputOverlayContent(CMenus *pMenus, CUIRect &Content, const SSettingsContentMetrics &Metrics, float LabelWidth, bool PrewarmOnly);
		static void RenderExHudNotificationsBasicContent(CMenus *pMenus, CUIRect &Content, const SSettingsContentMetrics &Metrics, float LabelWidth, bool PrewarmOnly);
		static void RenderExHudNotificationsAdvancedContent(CMenus *pMenus, CUIRect &Content, const SSettingsContentMetrics &Metrics, float LabelWidth, bool PrewarmOnly);
		static void RenderExHudDynamicIslandContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float LineSpacing);
		static void RenderExHudTimersContent(CMenus *pMenus, CUIRect &Content);
		static void RenderExHudLyricsContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float LineSpacing, bool PrewarmOnly);
		static bool HandleExHudCheckboxInput(CMenus *pMenus, CUIRect &Content, float LineHeight, float LineSpacing, const void *pId, int *pValue);
		static bool ToggleExHudCountdownLocation(CMenus *pMenus, CUIRect &Content, float LineHeight, float LineSpacing, const void *pId, int *pValue);
		// 本地专属卡片的渲染入口（远程目录不含这两张：禅模式 / 单机分割）。
		// 这两张卡在本地是既有能力，吸收远程目录时必须一并模块化，否则切换 BuildCards 后会从 UI 消失。
		static void RenderExVisualFocusModeContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float ColumnGap, float LabelWidth);
		static void RenderExFunctionSoloSplitContent(CMenus *pMenus, CUIRect &Content, float LineHeight, float BodySize, float LineSpacing, float LabelWidth, bool PrewarmOnly);
		// CComponent 的保护成员（菜单本身是组件）：卡片模块经桥接取用，不直接调用。
		static bool DoButtonLogic(CMenus *pMenus, const void *pId, int Checked, const CUIRect *pRect, int Flags = 0);
		// 设置页统一文案渲染（streamed 托管，卡片目录与分类页标签同源）。
		static void DoSettingsLabel(CMenus *pMenus, const char *pTextId, const char *pText, const CUIRect *pRect, float Size, int Align);
		static ITextRender *TextRenderer(CMenus *pMenus);
		static bool GameConsoleActive(CMenus *pMenus);
		static void RenderExBindEditorContent(CMenus *pMenus, CUIRect &Content, bool ReadOnly);
		static void RenderExBindOverviewContent(CMenus *pMenus, CUIRect &Content, bool ReadOnly);
	};
} // namespace ex_card_catalog

#endif // GAME_CLIENT_EXUI_CARDS_EXCARDCATALOG_H
