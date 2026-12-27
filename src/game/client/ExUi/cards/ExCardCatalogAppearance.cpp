#include <game/client/components/ex_display.h>
#include <game/client/components/ex_display.h>
/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#include <base/log.h>
#include <base/math.h>
#include <base/perf_timer.h>
#include <base/system.h>

#include <engine/client/backend/graphics_backend_contract.h>
#include <engine/external/tinyexpr.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/shared/localization.h>
#include <engine/shared/protocol7.h>
#include <engine/storage.h>
#include <engine/textrender.h>
#include <engine/updater.h>

#include <generated/protocol.h>

#include <game/client/ExUi/ExAnimResolve.h>
#include <game/client/ExUi/ExCardRegistry.h>
#include <game/client/ExUi/ExUiPerf.h>
#include <game/client/ExUi/SecondaryPanel.h>
#include <game/client/ExUi/SettingsCard.h>
#include <game/client/ExUi/SettingsCardContentBridge.h>
#include <game/client/ExUi/SettingsContentLayout.h>
#include <game/client/ExUi/SettingsIconOptions.h>
#include <game/client/ExUi/SettingsPageLayout.h>
#include <game/client/ExUi/SettingsRowReveal.h>
#include <game/client/ExUi/UiContext.h>
#include <game/client/ExUi/UiForms.h>
#include <game/client/ExUi/UiNavigation.h>
#include <game/client/ExUi/UiSurface.h>
#include <game/client/ExUi/UiTokens.h>
#include <game/client/ExUi/cards/ExCardCatalog.h>
#include <game/client/ExUi/cards/ExCardCatalogInternal.h>
#include <game/client/ExUi/cards/ExCardCatalogTeeMetrics.h>
#include <game/client/animstate.h>
#include <game/client/components/chat.h>
#include <game/client/components/countryflags.h>
#include <game/client/components/menu_background.h>
#include <game/client/components/menus.h>
#include <game/client/components/exclient/chat_gradient.h>
#include <game/client/components/exclient/chat_message_filter.h>
#include <game/client/components/exclient/chat_scrollbar.h>
#include <game/client/components/exclient/friend_heart_icon.h>
#include <game/client/components/exclient/modes.h>
#include <game/client/components/exclient/perf_logging.h>
#include <game/client/components/exclient/ex_chat_text_layout.h>
#include <game/client/components/exclient/ex_hook_coll_geometry.h>
#include <game/client/components/exclient/settings_resource_preview.h>
#include <game/client/components/exclient/tee_color_code.h>
#include <game/client/components/exclient/tee_hue_cycle.h>
#include <game/client/components/exclient/tee_skin_apply.h>
#include <game/client/components/skins.h>
#include <game/client/components/sounds.h>
#include <game/client/gameclient.h>
#include <game/client/ex_icon.h>
#include <game/client/skin.h>
#include <game/client/ui.h>
#include <game/client/ui_listbox.h>
#include <game/client/ui_scrollregion.h>
#include <game/localization.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cinttypes>
#include <cmath>
#include <cstdint>
#include <deque>
#include <limits>
#include <memory>
#include <numeric>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

using namespace FontIcons;
using namespace std::chrono_literals;

namespace
{
	void LogPerfStage(IClient *pClient, const char *pStage, double DurationMs, bool Force = false, const char *pExtra = nullptr)
	{
		ExPerfLogStage("perf/menu", pStage, DurationMs, Force, pClient, nullptr, nullptr, pExtra);
	}

	float LayoutAppearanceChatPreview(CGameClient &GameClient, const CUIRect &Content, float Margin, bool Draw)
	{
		using ERole = EExChatGradientRole;
		const CChat &Chat = GameClient.m_Chat;
		CUi *pUi = GameClient.Ui();
		ITextRender *pTextRender = GameClient.TextRender();
		constexpr float PreviewScale = 2.0f;
		const bool Modern = g_Config.m_ClChatOld == 0;
		const bool ShowScrollbar = g_Config.m_ExChatShowScrollbar != 0;
		const bool OnRight = g_Config.m_ExChatScrollbarRight != 0;
		const float FontSize = Chat.FontSize() * PreviewScale;
		const float PaddingX = Modern ? Chat.MessagePaddingX() * PreviewScale : 0.0f;
		const float PaddingY = Modern ? Chat.MessagePaddingY() * PreviewScale : 0.0f;
		const float TeeSize = Modern ? Chat.MessageTeeSize() * PreviewScale : 0.0f;
		const float RowHeight = FontSize + PaddingY;
		const float ChatUnitsPerPixel = 300.0f / std::max(1, GameClient.Graphics()->ScreenHeight());
		const float LineSpacing = g_Config.m_ExChatLineSpacing * ChatUnitsPerPixel * PreviewScale;
		CUIRect Inner;
		Content.Margin(Margin, &Inner);
		Inner.w = std::max(0.0f, Inner.w);
		const float ScrollbarReserve = ShowScrollbar ? std::min(Inner.w, ExChatScrollbarWidth(Inner, PreviewScale) + 2.0f * ExChatScrollbarBaseMargin(OnRight, PreviewScale)) : 0.0f;
		const float MessagesX = Inner.x + (!ShowScrollbar || OnRight ? 0.0f : ScrollbarReserve);
		const float TextX = MessagesX + PaddingX / 2.0f;
		const float MessagesWidth = std::max(0.0f, std::min(g_Config.m_ClChatWidth * PreviewScale, Inner.w - ScrollbarReserve));
		const float LineWidth = std::max(1.0f, MessagesWidth - 1.5f * PaddingX);
		const float TeeAdvance = Modern ? std::min(TeeSize + CChat::MESSAGE_TEE_PADDING_RIGHT * PreviewScale, std::max(0.0f, LineWidth - FontSize)) : 0.0f;

		const ExChatMessageFilter::SSettings Filter{g_Config.m_ExChatRelatedOnly != 0, g_Config.m_ClShowChatFriends != 0, g_Config.m_ClShowChatTeamMembersOnly != 0};
		const auto ShowPlayerMessage = [&](bool Friend, bool OtherTeam, bool Mentioned = false) {
			ExChatMessageFilter::SMessage Message;
			Message.m_ClientId = 0;
			Message.m_Friend = Friend;
			Message.m_OtherTeam = OtherTeam;
			Message.m_Mentioned = Mentioned;
			return ExChatMessageFilter::ShouldShow(Filter, Message);
		};

		char aSystemText[256], aHighlightText[256];
		const char *pPlayerName = GameClient.Client()->PlayerName();
		str_format(aSystemText, sizeof(aSystemText), Localize("'%s' entered and joined the game"), pPlayerName);
		str_format(aHighlightText, sizeof(aHighlightText), Localize("Hey, how are you %s?"), pPlayerName);
		const bool HidePrefix = g_Config.m_ExChatHideSystemPrefix != 0;
		struct SChatPreviewLine
		{
			bool m_Visible;
			int m_ClientId;
			const char *m_pName;
			const char *m_pText;
			const char *m_pSkin;
			ERole m_Role;
			unsigned m_Color;
			const char *m_pCount = "";
		};
		const SChatPreviewLine aLines[] = {
			{g_Config.m_ClShowChatSystem != 0, -1, CChat::SystemMessageNamePrefix(HidePrefix), aSystemText, nullptr, ERole::SYSTEM, g_Config.m_ClMessageSystemColor},
			{ShowPlayerMessage(false, true, true), 7, Localize("Random Tee"), aHighlightText, "pinky", ERole::HIGHLIGHT, g_Config.m_ClMessageHighlightColor},
			{ShowPlayerMessage(false, false), 11, Localize("Your Teammate"), Localize("Let's speedrun this!"), "default", ERole::TEAM, g_Config.m_ClMessageTeamColor},
			{ShowPlayerMessage(true, true), 8, Localize("Friend"), Localize("Hello there"), "cammostripes", ERole::FRIEND, g_Config.m_ClMessageFriendColor},
			{ShowPlayerMessage(false, true), 9, Localize("Spammer"), Localize("Hey fools, I'm spamming here!"), "beast", ERole::NORMAL, g_Config.m_ClMessageColor, " [6]"},
			{g_Config.m_ExShowChatClient != 0, -1, CChat::ClientMessageNamePrefix(HidePrefix), Localize("Echo command executed"), nullptr, ERole::CLIENT, g_Config.m_ClMessageClientColor},
		};

		const int PreviousFlags = pTextRender->GetRenderFlags();
		const ColorRGBA PreviousColor = pTextRender->GetTextColor();
		// 测高使用相同字形尺寸和换行规则，排版不随容器的亚像素位置改变。
		pTextRender->SetRenderFlags(PreviousFlags | TEXT_RENDER_FLAG_NO_PIXEL_ALIGNMENT);
		struct SLineLayout
		{
			float m_Width;
			float m_Height;
			float m_TextTopPadding;
		};
		const auto LayoutText = [&](const SChatPreviewLine &Line, float TextY, bool Render) {
			CTextCursor Prefix;
			Prefix.SetPosition({TextX, TextY});
			Prefix.m_FontSize = FontSize;
			Prefix.m_LineWidth = LineWidth;
			Prefix.m_Flags = Render ? TEXTFLAG_RENDER : 0;
			Prefix.m_CalculateVisualBoundingBox = true;
			const bool Player = Line.m_ClientId >= 0;
			const bool Friend = Line.m_Role == ERole::FRIEND && g_Config.m_ClMessageFriend;
			const ERole Role = Line.m_Role == ERole::FRIEND && !Friend ? ERole::NORMAL : Line.m_Role;
			const auto MessageColor = color_cast<ColorRGBA>(ColorHSLA(Line.m_Role != Role ? g_Config.m_ClMessageColor : Line.m_Color));
			if(Player)
				Prefix.m_X += TeeAdvance;
			const auto EmitPrefix = [&](const char *pText, ColorRGBA Color) {
				if(pText[0] == '\0')
					return;
				if(Render)
					pTextRender->TextColor(Color);
				pTextRender->TextEx(&Prefix, pText);
			};
			if(Friend)
			{
				const EFontPreset PreviousPreset = pTextRender->GetFontPreset();
				pTextRender->SetFontPreset(EFontPreset::DEFAULT_FONT);
				EmitPrefix(EX_FRIEND_HEART_ICON_WITH_SPACE, color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ClMessageFriendHeartColor)));
				pTextRender->SetFontPreset(PreviousPreset);
			}

			ColorRGBA NameColor = Player ? ColorRGBA(0.8f, 0.8f, 0.8f, 1.0f) : MessageColor;
			if(Role == ERole::TEAM)
				NameColor = g_Config.m_ClChatTeamColors ? GameClient.GetDDTeamColor(1, 0.75f) : CalculateNameColor(ColorHSLA(g_Config.m_ClMessageTeamColor));
			if(g_Config.m_ExChatShowIds && Player)
			{
				char aClientId[16];
				GameClient.FormatClientId(Line.m_ClientId, aClientId, EClientIdFormat::NO_INDENT);
				EmitPrefix(aClientId, NameColor);
			}
			EmitPrefix(Line.m_pName, NameColor);
			EmitPrefix(Line.m_pCount, ui_token::color::NEUTRAL_WHITE.WithAlpha(0.3f));
			if(Player)
				EmitPrefix(": ", NameColor);

			CTextCursor Body = Prefix;
			Body.m_LongestLineWidth = 0.0f;
			if(Modern)
				ExChatApplyMessageIndent(Body);
			SExColorGradient Gradient{};
			if(Render)
			{
				pTextRender->TextColor(MessageColor);
				Gradient = ExChatGradientStyle(g_Config, Role, MessageColor);
			}
			const CExChatGradientPaint Paint(pTextRender, Body, Line.m_pText, Render ? &Gradient : nullptr);
			pTextRender->TextEx(&Body, Line.m_pText);

			const float Width = std::clamp(ExChatIndentedContentWidth(Prefix, Body) + 1.5f * PaddingX, 0.0f, MessagesWidth);
			const float TopPadding = Body.m_HasVisualBoundingBox ? std::max(0.0f, Body.m_StartY - Body.m_VisualTop) : 0.0f;
			const float Height = std::max(FontSize, ExChatTextBlockBottom(Body)) + PaddingY + TopPadding;
			return SLineLayout{Width, Height, TopPadding};
		};

		const CUiScopedGaussianBlur BlurScope(Draw ? pUi : nullptr);
		if(Draw)
		{
			Content.Draw(ui_token::color::PREVIEW_SURFACE, IGraphics::CORNER_ALL, ui_token::radius::BASE);
			pUi->ClipEnable(&Content);
		}
		const ColorRGBA Background = ExChatBubbleBackground(color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ClChatBackgroundColor, true)), !Modern);
		float Y = Inner.y;
		bool HasPreviousLine = false;
		for(const SChatPreviewLine &Line : aLines)
		{
			if(!Line.m_Visible)
				continue;
			if(HasPreviousLine)
				Y += LineSpacing;
			const SLineLayout Layout = LayoutText(Line, Y + PaddingY * 0.5f, false);
			if(Draw)
			{
				if(Modern)
				{
					const CUIRect Bubble{MessagesX, Y, Layout.m_Width, Layout.m_Height};
					const float Radius = ui_token::chat::BubbleRadius(ui_token::chat::BubbleIsSingleLine(Bubble.h, RowHeight), Bubble.h, RowHeight);
					if(g_Config.m_ExGaussianBlur && pUi->GaussianBlurScopeActive())
						pUi->RenderGaussianBlur(Bubble, pUi->GaussianBlurScopeAlpha(), IGraphics::CORNER_ALL, Radius);
					DrawRoundedSurface(pUi, Bubble, Background, ui_token::color::COLOR_TRANSPARENT, Radius);
					if(Line.m_pSkin != nullptr && TeeAdvance > 0.0f)
					{
						CTeeRenderInfo Info;
						Info.Apply(GameClient.m_Skins.FindUnprefixed(Line.m_pSkin));
						Info.m_Size = std::min(TeeSize, TeeAdvance);
						GameClient.RenderTools()->RenderIdleTeeAtCenter(&Info, vec2(TextX + Info.m_Size * 0.5f, Y + Layout.m_TextTopPadding + RowHeight * 0.5f), EMOTE_NORMAL, vec2(1.0f, 0.1f));
					}
				}
				LayoutText(Line, Y + PaddingY * 0.5f + Layout.m_TextTopPadding, true);
			}
			Y += Layout.m_Height;
			HasPreviousLine = true;
		}
		const float HistoryHeight = std::max(RowHeight, Y - Inner.y);
		if(Draw)
		{
			if(ShowScrollbar)
			{
				const float RailHeight = std::min(Inner.h, HistoryHeight);
				const auto Scrollbar = ExResolveChatScrollbarFrame(Inner, Inner.y, RailHeight, RailHeight * 2.0f, 1.0f, OnRight, PreviewScale);
				if(Scrollbar.m_Visible)
					ExDrawChatScrollbar(pUi, Scrollbar.m_Rail, Scrollbar.m_Thumb, false);
			}
			pUi->ClipDisable();
		}
		pTextRender->SetRenderFlags(PreviousFlags);
		pTextRender->TextColor(PreviousColor);
		return HistoryHeight + 2.0f * Margin;
	}
}

uint64_t CMenus::BuildAppearanceSettingsCards(const ex_card_catalog::SExCardBuildContext &Ctx, std::vector<SSettingsCardDefinition> *pCards, int AppearanceTab)
{
	const SSettingsPageLayoutFrame AppearancePage = Ctx.m_Page;
	const CUIRect MainView = AppearancePage.m_ContentViewport;
	CUIRect Button{};
	const SSettingsContentMetrics AppearanceMetrics = Ctx.m_Metrics;
	const float AppearanceUiScale = AppearanceMetrics.m_UiScale;
	const float AppearanceBodySize = AppearanceMetrics.m_BodySize;

	const float LineSize = AppearanceMetrics.m_LineHeight;
	const float ColorPickerRowHeight = AppearanceMetrics.m_ButtonHeight + AppearanceMetrics.m_LineSpacing;
	const float HeadlineFontSize = AppearanceMetrics.m_HeadlineSize;
	const float HeadlineHeight = AppearanceMetrics.m_LineHeight + AppearanceMetrics.m_LineSpacing * 2.0f;
	const float RowSpacing = AppearanceMetrics.m_LineSpacing;

	CUIRect ContentView = MainView;
	// 标题行也是普通行：行距由它自己声明，行后不再补 Space。
	// 与 §9.1 的 DoSettingsSectionHeading 同档：字号取 Metrics.m_HeadlineSize、段前距取
	// SectionGap。这里保留局部 lambda 是因为外观卡还要走 SettingsTextElement +
	// DoSettingsLabelStreamed 的文本复用与搜索高亮，包一层 helper 要多传整套页面上下文；
	// 与 helper 的差别只剩标题颜色（这里沿用设置页默认文本色，helper 固定次要色）。
	auto DoAppearanceHeading = [this, AppearanceTab](CUIRect &View, const char *pTextId, const char *pText, float FontSize, float LineHeight, float SpacingBefore) {
		CSettingsContentLayoutFlow Flow(View);
		CUIRect Heading;
		if(!Flow.Control(pTextId, LineHeight, Heading, SpacingBefore))
			return;
		CUIElement &HeadingElement = SettingsTextElement(SETTINGS_APPEARANCE, AppearanceTab, pTextId);
		DoSettingsLabelStreamed(HeadingElement, &Heading, pText, FontSize, TEXTALIGN_ML);
	};
	const IUiContext AppearanceCardCtx = Ctx.m_UiContext;
	const auto DoAppearanceNumericField = [this, AppearanceCardCtx, AppearanceBodySize](int Tab, const char *pTextId, const void *pId, int *pOption, const CUIRect &Rect, const char *pLabel, int Min, int Max, const IScrollbarScale *pScale = &CUi::ms_LinearScrollbarScale, unsigned Flags = 0u, const char *pSuffix = "", const char *pMaxText = nullptr) {
		ui_widget::SNumericFieldOptions Options;
		Options.m_pLabel = pLabel;
		Options.m_pSuffix = pSuffix;
		Options.m_pScale = pScale;
		Options.m_Flags = Flags;
		Options.m_pMaxText = pMaxText;
		Options.m_FontSize = AppearanceBodySize;
		Options.m_LabelAlign = TEXTALIGN_ML;
		Options.m_CommitPolicy = (Flags & CUi::SCROLLBAR_OPTION_DELAYUPDATE) != 0 ? ui_widget::EInputCommitPolicy::ON_RELEASE_OR_SUBMIT : ui_widget::EInputCommitPolicy::LIVE;
		if(PrepareSettingsNumericFieldLabel(SETTINGS_APPEARANCE, Tab, -1, pTextId, Rect, pLabel, Flags, Options))
			return false;
		return ui_widget::NumericField(AppearanceCardCtx, GetSettingsNumericFieldState(pId), pId, pOption, Min, Max, Rect, Options);
	};
	const char *const aAppearanceIds[] = {
		"deck:appearance-hud-main", "deck:appearance-hud-ddrace", "deck:appearance-scoreboard", "deck:appearance-chat-settings", "deck:appearance-chat-messages", "deck:appearance-chat-preview", "deck:appearance-name-plate-settings", "deck:appearance-name-plate-preview", "deck:appearance-hook-collision-main", "deck:appearance-hook-collision-preview", "deck:appearance-info-messages", "deck:appearance-laser-enhanced", "deck:appearance-laser-colors", "deck:appearance-laser-preview"};
	std::array<const ex_card_registry::SCardDefault *, std::size(aAppearanceIds)> aAppearanceDefaults{};
	for(size_t i = 0; i < std::size(aAppearanceIds); ++i)
	{
		aAppearanceDefaults[i] = ex_card_registry::FindByStableId(aAppearanceIds[i]);
		dbg_assert(aAppearanceDefaults[i] != nullptr, "appearance settings card must be registered");
		if(aAppearanceDefaults[i] == nullptr)
			return 0;
	}
	const auto CardSpec = [aAppearanceDefaults](size_t Index) { return SSettingsCardSpec{aAppearanceDefaults[Index]->m_pStableId, Localize(aAppearanceDefaults[Index]->m_pTitle), ex_card_registry::ResolveLocalizedDescription(*aAppearanceDefaults[Index])}; };
	const bool RenderOnly = Ctx.m_ReadOnly;
	const auto ResolveNamePlatePreviewMeasureRevision = [this]() {
		const int aInputs[] = {
			g_Config.m_ExNameplatePingCircle,
			ExDisplay::Wifi,
			g_Config.m_ClNamePlatesClan,
			g_Config.m_ClNamePlatesFriendMark,
			g_Config.m_ClNamePlatesIds,
			g_Config.m_ClNamePlatesIdsSeparateLine,
			g_Config.m_ClNamePlatesStrong,
			g_Config.m_Debug,
			g_Config.m_ClNamePlatesSize,
			g_Config.m_ExShowNameplateTitle,
			g_Config.m_ExNameplateTitleScale,
			g_Config.m_ExTitleTextWave,
			g_Config.m_ClNamePlatesClanSize,
			g_Config.m_ClNamePlatesIdsSize,
			g_Config.m_ClNamePlatesCoordsSize,
			g_Config.m_ClDirectionSize,
			g_Config.m_ClNamePlatesStrongSize,
			g_Config.m_ExNameplateCoords,
			g_Config.m_ExNameplateCoordsOwn,
			g_Config.m_ExNameplateCoordX,
			g_Config.m_ExNameplateCoordY,
			g_Config.m_ClShowDirection,
			g_Config.m_ExNameplateHookStrongWeakScope,
			g_Config.m_ExNameplateFreeMove,
			g_Config.m_ExNameplateFreeMoveX,
			g_Config.m_ExNameplateFreeMoveY,
			g_Config.m_ClDummy,
			g_Config.m_ClNamePlatesOffset,
			g_Config.m_ExNameplateNameOffsetX,
			g_Config.m_ExNameplateNameOffsetY,
			g_Config.m_ExNameplateClanOffsetX,
			g_Config.m_ExNameplateClanOffsetY,
			g_Config.m_ExNameplateHookOffsetX,
			g_Config.m_ExNameplateHookOffsetY,
			g_Config.m_ExNameplateCoordsOffsetX,
			g_Config.m_ExNameplateCoordsOffsetY,
			g_Config.m_ExNameplateKeysLeftOffsetX,
			g_Config.m_ExNameplateKeysLeftOffsetY,
			g_Config.m_ExNameplateKeysUpOffsetX,
			g_Config.m_ExNameplateKeysUpOffsetY,
			g_Config.m_ExNameplateKeysRightOffsetX,
			g_Config.m_ExNameplateKeysRightOffsetY,
			g_Config.m_ExNameplateOffsetsLinked,
			g_Config.m_ExNameplateDummyNameOffsetX,
			g_Config.m_ExNameplateDummyNameOffsetY,
			g_Config.m_ExNameplateDummyClanOffsetX,
			g_Config.m_ExNameplateDummyClanOffsetY,
			g_Config.m_ExNameplateDummyHookOffsetX,
			g_Config.m_ExNameplateDummyHookOffsetY,
			g_Config.m_ExNameplateDummyCoordsOffsetX,
			g_Config.m_ExNameplateDummyCoordsOffsetY,
			g_Config.m_ExNameplateDummyKeysLeftOffsetX,
			g_Config.m_ExNameplateDummyKeysLeftOffsetY,
			g_Config.m_ExNameplateDummyKeysUpOffsetX,
			g_Config.m_ExNameplateDummyKeysUpOffsetY,
			g_Config.m_ExNameplateDummyKeysRightOffsetX,
			g_Config.m_ExNameplateDummyKeysRightOffsetY,
			g_Config.m_ExNameplateDummyWaterHammerOffsetX,
			g_Config.m_ExNameplateDummyWaterHammerOffsetY,
			g_Config.m_ExNameplateDummyWaterHookOffsetX,
			g_Config.m_ExNameplateDummyWaterHookOffsetY,
			g_Config.m_ExNameplateWaterHammerOffsetX,
			g_Config.m_ExNameplateWaterHammerOffsetY,
			g_Config.m_ExNameplateWaterHookOffsetX,
			g_Config.m_ExNameplateWaterHookOffsetY,
			g_Config.m_ClNamePlatesTeamcolors,
			g_Config.m_ExNameplateTextEffects,
			g_Config.m_ExNameplateTextBorderRange,
			g_Config.m_ExNameplateTextGlowRange,
		};
		uint64_t Revision = 1469598103934665603ull;
		for(const int Input : aInputs)
			Revision = (Revision ^ static_cast<uint64_t>(static_cast<uint32_t>(Input))) * 1099511628211ull;
		Revision = (Revision ^ str_quickhash(g_Config.m_ExCustomFont)) * 1099511628211ull;
		Revision = (Revision ^ str_quickhash(g_Config.m_ExCustomFontCjk)) * 1099511628211ull;
		Revision = (Revision ^ str_quickhash(g_Config.m_ExCustomFontIcons)) * 1099511628211ull;
		Revision = (Revision ^ str_quickhash(Client()->PlayerName())) * 1099511628211ull;
		Revision = (Revision ^ str_quickhash(Client()->DummyName())) * 1099511628211ull;
		Revision = (Revision ^ str_quickhash(g_Config.m_PlayerClan)) * 1099511628211ull;
		Revision = (Revision ^ str_quickhash(g_Config.m_ClDummyClan)) * 1099511628211ull;
		return Revision;
	};
	const uint64_t NamePlatePreviewMeasureRevision = AppearanceTab == APPEARANCE_TAB_NAME_PLATE ? ResolveNamePlatePreviewMeasureRevision() : 0;
	const auto BuildDefinitions = [=, this](std::vector<SSettingsCardDefinition> &vCards) {
		vCards.reserve(std::size(aAppearanceIds));
		const auto DeclareDefinition = [&Ctx](SSettingsCardDefinition &Definition) {
			const auto Render = Definition.m_Render;
			Definition.m_RenderMeasured = [Render](CUIRect &Rect) { Render(Rect); };
			ex_card_catalog::UseDeclaredModuleContent(Ctx, Definition);
		};
		// 行距由行自己声明（声明阶段记到上一行末尾），行后不再补 Space：卡底不会多留一档。
		const auto DeclaredCheckbox = [this](int Page, int Tab, const void *pId, const char *pTextId, const char *pText, int *pValue, CUIRect *pView, float Height, float Spacing, float FontSize) {
			CSettingsContentLayoutFlow Flow(*pView);
			CUIRect Row;
			return Flow.Control(pTextId, Height, Row, Spacing) && DoSettingsButton_CheckBoxAutoVMarginAndSet(Page, Tab, pId, pTextId, pText, pValue, &Row, Height, 0.0f, FontSize);
		};
		const auto AddCard = [&vCards, &CardSpec, &DeclareDefinition](size_t Index, float ContentHeight, FSettingsCardRender Render) {
			const SSettingsCardSpec Spec = CardSpec(Index);
			SSettingsCardDefinition Definition;
			Definition.m_Spec = Spec;
			if(Index == 9 || Index == 13)
			{
				const std::string Id = std::string(Spec.m_pStableId) + ":preview";
				Definition.m_Render = [Render = std::move(Render), Id, ContentHeight](CUIRect Rect) {
					CSettingsContentLayoutFlow Flow(Rect);
					CUIRect Block;
					if(Flow.Control(Id.c_str(), ContentHeight, Block))
						Render(Block);
				};
			}
			else
				Definition.m_Render = std::move(Render);
			DeclareDefinition(Definition);
			vCards.push_back(std::move(Definition));
		};
		const auto AddMeasuredCard = [&vCards, &CardSpec, &Ctx](size_t Index, FSettingsCardMeasure Measure, FSettingsCardRender Render) {
			SSettingsCardDefinition Definition;
			Definition.m_Spec = CardSpec(Index);
			Definition.m_Render = std::move(Render);
			ex_settings_content::UseDeclaredBlockContent(Definition, Ctx.m_UiContext.m_pUi, ex_card_catalog::ExCardRenderHook::TextRenderer(Ctx.m_pMenus), std::move(Measure));
			vCards.push_back(std::move(Definition));
		};

		if(AppearanceTab == APPEARANCE_TAB_HUD)
		{
			CPerfTimer HudShellTimer;
			LogPerfStage(Client(), "appearance_hud_text_cache", HudShellTimer.ElapsedMs(), false, "page=appearance tab=hud section=text_cache");
			LogPerfStage(Client(), "appearance_hud_tab_shell", HudShellTimer.ElapsedMs(), false, "page=appearance tab=hud");
			AddCard(0, 0.0f, [=, this](CUIRect ContentRect) mutable {
				CUIRect LeftView = ContentRect;
				CSettingsContentLayoutFlow Flow(LeftView);
				CPerfTimer HudCoreTimer;
				DeclaredCheckbox(SETTINGS_APPEARANCE, APPEARANCE_TAB_HUD, &g_Config.m_ClShowhud, "appearance-show-ingame-hud", Localize("Show ingame HUD"), &g_Config.m_ClShowhud, &LeftView, LineSize, RowSpacing, AppearanceBodySize);
				// 主 HUD 卡逐行声明：本地时间秒是“始终显示本地时间”的从属行，
				// 必须紧跟父行插入，不能再塞进 DDRace HUD 卡或整组之后。
				const auto ToggleRow = [&](const char *pTextId, const char *pText, int *pValue, bool Dependent = false) {
					CUIRect Row;
					if(Flow.Control(pTextId, LineSize, Row, Dependent ? ui_token::settings::SubRowGap(RowSpacing) : ui_token::settings::RowGap(RowSpacing)))
						DoSettingsButton_CheckBoxAutoVMarginAndSet(SETTINGS_APPEARANCE, APPEARANCE_TAB_HUD, pValue, pTextId, pText, pValue, &Row, LineSize, 0.0f, AppearanceBodySize);
				};
				ToggleRow("appearance-show-health-shields-ammo", Localize("Show health, shields and ammo"), &g_Config.m_ClShowhudHealthAmmo);
				ToggleRow("appearance-show-score", Localize("Show score"), &g_Config.m_ClShowhudScore);
				ToggleRow("appearance-show-local-time-always", Localize("Show local time always"), &g_Config.m_ClShowLocalTimeAlways);
				if(const auto SecondsScope = SettingsDependentRows::Reveal("local-time-seconds", this, Flow, g_Config.m_ClShowLocalTimeAlways != 0))
				{
					ToggleRow("appearance-show-local-time-seconds", Localize("Show seconds in local time"), &g_Config.m_ExShowLocalTimeSeconds, true);
				}
				ToggleRow("appearance-show-spectator-cursor", Localize("Show spectator cursor"), &g_Config.m_ClSpecCursor);
				ToggleRow("tclient-render-cursor-spec", Localize("Show the cursor while free spectating"), &g_Config.m_ExRenderCursorSpec);
				if(const auto CursorRows = SettingsDependentRows::Reveal("free-view-cursor", this, Flow, g_Config.m_ExRenderCursorSpec))
				{
					CUIRect Row;
					if(Flow.Control("tclient-freeview-cursor-opacity", LineSize, Row, ui_token::settings::SubRowGap(RowSpacing)))
						DoAppearanceNumericField(APPEARANCE_TAB_HUD, "tclient-freeview-cursor-opacity", &g_Config.m_ExRenderCursorSpecAlpha, &g_Config.m_ExRenderCursorSpecAlpha, Row, Localize("Freeview cursor opacity"), 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
				}
				ToggleRow("appearance-show-votes-after-voting", Localize("Show votes window after voting"), &g_Config.m_ClShowVotesAfterVoting);
				ToggleRow("tclient-mini-vote-hud", Localize("Show compact vote HUD"), &g_Config.m_ExMiniVoteHud);
				LogPerfStage(Client(), "appearance_hud_core_section", HudCoreTimer.ElapsedMs(), false, "page=appearance tab=hud section=core");
			});
			AddCard(1, 0.0f, [=, this](CUIRect ContentRect) mutable {
				CUIRect RightView = ContentRect;
				CSettingsContentLayoutFlow Flow(RightView);
				CPerfTimer HudDdraceTimer;
				const auto CheckboxRow = [&](const void *pId, const char *pTextId, const char *pText, int *pValue, bool Dependent = false) {
					CUIRect Row;
					const float Gap = Dependent ? ui_token::settings::SubRowGap(RowSpacing) : ui_token::settings::RowGap(RowSpacing);
					if(Flow.Control(pTextId, LineSize, Row, Gap))
						DoSettingsButton_CheckBoxAutoVMarginAndSet(SETTINGS_APPEARANCE, APPEARANCE_TAB_HUD, pId, pTextId, pText, pValue, &Row, LineSize, 0.0f, AppearanceBodySize);
				};
				CheckboxRow(&g_Config.m_ClShowIds, "appearance-show-client-ids", Localize("Show client IDs"), &g_Config.m_ClShowIds);
				CheckboxRow(&g_Config.m_ClShowhudDDRace, "appearance-show-ddrace-hud", Localize("Show DDRace HUD"), &g_Config.m_ClShowhudDDRace);
				// DDRace HUD 的子项：开关打开才出现，显隐走布局过渡。
				if(const auto SubRowsScope = SettingsDependentRows::Reveal("ddrace-sub", this, Flow, g_Config.m_ClShowhudDDRace != 0))
				{
					CheckboxRow(&g_Config.m_ClHudRainbowColors, "appearance-hud-rainbow-colors", Localize("HUD rainbow colors"), &g_Config.m_ClHudRainbowColors, true);
					CheckboxRow(&g_Config.m_ClShowhudJumpsIndicator, "appearance-show-jumps-indicator", Localize("Show jumps indicator"), &g_Config.m_ClShowhudJumpsIndicator, true);
				}
				CheckboxRow(&g_Config.m_ClShowhudSpectatorCount, "appearance-show-spectator-count", Localize("Show number of spectators"), &g_Config.m_ClShowhudSpectatorCount);
				CheckboxRow(&ExDisplay::PlayerBelow, "appearance-player-below", Localize("Show player directly below"), &ExDisplay::PlayerBelow);
				CheckboxRow(&g_Config.m_ClShowhudDummyActions, "appearance-show-dummy-actions", Localize("Show dummy actions"), &g_Config.m_ClShowhudDummyActions);
				CheckboxRow(&g_Config.m_ClShowhudPlayerPosition, "appearance-show-player-position", Localize("Show player position"), &g_Config.m_ClShowhudPlayerPosition);
				if(const auto DummyPositionScope = SettingsDependentRows::Reveal("dummy-position", this, Flow, g_Config.m_ClShowhudPlayerPosition != 0))
				{
					CheckboxRow(&g_Config.m_ExShowhudDummyPosition, "appearance-show-dummy-position", Localize("Show dummy coordinates"), &g_Config.m_ExShowhudDummyPosition, true);
				}
				CheckboxRow(&g_Config.m_ClShowhudPlayerSpeed, "appearance-show-player-speed", Localize("Show player speed"), &g_Config.m_ClShowhudPlayerSpeed);
				if(const auto DummySpeedScope = SettingsDependentRows::Reveal("dummy-speed", this, Flow, g_Config.m_ClShowhudPlayerSpeed != 0))
				{
					CheckboxRow(&g_Config.m_ExShowhudDummySpeed, "appearance-show-dummy-speed", Localize("Show dummy velocity in movement info HUD"), &g_Config.m_ExShowhudDummySpeed, true);
				}
				CheckboxRow(&g_Config.m_ClShowhudPlayerAngle, "appearance-show-player-target-angle", Localize("Show player target angle"), &g_Config.m_ClShowhudPlayerAngle);
				if(const auto DummyAngleScope = SettingsDependentRows::Reveal("dummy-angle", this, Flow, g_Config.m_ClShowhudPlayerAngle != 0))
				{
					CheckboxRow(&g_Config.m_ExShowhudDummyAngle, "appearance-show-dummy-target-angle", Localize("Show dummy hook angle"), &g_Config.m_ExShowhudDummyAngle, true);
				}
				LogPerfStage(Client(), "appearance_hud_ddrace_section", HudDdraceTimer.ElapsedMs(), false, "page=appearance tab=hud section=ddrace");
			});
			// 计分板颜色组独立成卡：原先塞在 HUD 卡的「个性调整」折叠区里，行 id 保持不变，
			// 设置搜索、文本缓存和既有测试都不需要改 key。
			AddCard(2, 0.0f, [=, this](CUIRect ContentRect) mutable {
				CUIRect ColorView = ContentRect;
				CSettingsContentLayoutFlow Flow(ColorView);
				static CButtonContainer s_AuthedColor, s_SameClanColor, s_FriendsListFriendColor, s_FriendsListClanColor;
				{
					CUIRect ColorRow;
					if(Flow.Control("appearance-color-ClAuthedPlayerColor", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						DoLine_ColorPicker(&s_AuthedColor, AppearanceMetrics, &ColorRow, Localize("Authed name color in scoreboard"), &g_Config.m_ClAuthedPlayerColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClAuthedPlayerColor)), false);
				}
				{
					CUIRect ColorRow;
					if(Flow.Control("appearance-color-ClSameClanColor", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						DoLine_ColorPicker(&s_SameClanColor, AppearanceMetrics, &ColorRow, Localize("Same clan color in scoreboard"), &g_Config.m_ClSameClanColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClSameClanColor)), false);
				}
				{
					CUIRect ColorRow;
					if(Flow.Control("appearance-color-ClFriendsListFriendColor", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						DoLine_ColorPicker(&s_FriendsListFriendColor, AppearanceMetrics, &ColorRow, Localize("Friend color in friends list"), &g_Config.m_ClFriendsListFriendColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClFriendsListFriendColor)), false);
				}
				{
					CUIRect ColorRow;
					if(Flow.Control("appearance-color-ClFriendsListClanColor", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						DoLine_ColorPicker(&s_FriendsListClanColor, AppearanceMetrics, &ColorRow, Localize("Clan color in friends list"), &g_Config.m_ClFriendsListClanColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClFriendsListClanColor)), false);
				}
			});
			// 消息样式原本是独立子页签，现归入 HUD 页；卡内行与 stable id 保持不变。
			AddCard(10, 0.0f, [=, this](CUIRect ContentRect) mutable {
				CUIRect LeftView = ContentRect;
				CSettingsContentLayoutFlow Flow(LeftView);

				if(Flow.Control("appearance-show-kill-messages", LineSize, Button, RowSpacing))
				{
					if(DoSettingsButton_CheckBox(SETTINGS_APPEARANCE, APPEARANCE_TAB_HUD, &g_Config.m_ClShowKillMessages, "appearance-show-kill-messages", Localize("Show kill messages"), g_Config.m_ClShowKillMessages, &Button))
					{
						g_Config.m_ClShowKillMessages ^= 1;
					}
				}

				if(Flow.Control("appearance-show-finish-messages", LineSize, Button, RowSpacing))
				{
					if(DoSettingsButton_CheckBox(SETTINGS_APPEARANCE, APPEARANCE_TAB_HUD, &g_Config.m_ClShowFinishMessages, "appearance-show-finish-messages", Localize("Show finish messages"), g_Config.m_ClShowFinishMessages, &Button))
					{
						g_Config.m_ClShowFinishMessages ^= 1;
					}
				}

				static CButtonContainer s_KillMessageNormalColorId, s_KillMessageHighlightColorId;
				{
					CUIRect ColorRow;
					if(Flow.Control("appearance-color-ClKillMessageNormalColor", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						DoLine_ColorPicker(&s_KillMessageNormalColorId, AppearanceMetrics, &ColorRow, Localize("Normal Color"), &g_Config.m_ClKillMessageNormalColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClKillMessageNormalColor)), false);
				}
				{
					CUIRect ColorRow;
					if(Flow.Control("appearance-color-ClKillMessageHighlightColor", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						DoLine_ColorPicker(&s_KillMessageHighlightColorId, AppearanceMetrics, &ColorRow, Localize("Highlight Color"), &g_Config.m_ClKillMessageHighlightColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClKillMessageHighlightColor)), false);
				}
			});
		}
		else if(AppearanceTab == APPEARANCE_TAB_CHAT)
		{
			CChat *pChat = &GameClient()->m_Chat;
			static int s_AppearanceAlwaysShowChat = 0;
			// ***** Chat ***** //
			SSettingsCardDefinition ChatSettingsDefinition;
			ChatSettingsDefinition.m_Spec = CardSpec(3);
			ChatSettingsDefinition.m_Render = [=, this](CUIRect ContentRect) mutable {
				CUIRect LeftView = ContentRect;
				CSettingsContentLayoutFlow Flow(LeftView);

				// General chat settings
				if(Flow.Control("appearance-show-chat", LineSize, Button, RowSpacing))
				{
					if(DoSettingsButton_CheckBox(SETTINGS_APPEARANCE, APPEARANCE_TAB_CHAT, &g_Config.m_ClShowChat, "appearance-show-chat", Localize("Show chat"), g_Config.m_ClShowChat, &Button))
					{
						g_Config.m_ClShowChat = g_Config.m_ClShowChat ? 0 : 1;
					}
				}

				if(const auto AppearanceAlwaysShowChatRevealScope = SettingsDependentRows::Reveal("appearance-always-show-chat", this, Flow, g_Config.m_ClShowChat))
				{
					if(Flow.Control("appearance-always-show-chat", LineSize, Button, RowSpacing))
					{
						Ui()->DoConfigTooltip(&s_AppearanceAlwaysShowChat, &Button, &g_Config.m_ClShowChat);
						if(DoSettingsButton_CheckBox(SETTINGS_APPEARANCE, APPEARANCE_TAB_CHAT, &s_AppearanceAlwaysShowChat, "appearance-always-show-chat", Localize("Always show chat"), g_Config.m_ClShowChat == 2, &Button))
							g_Config.m_ClShowChat = g_Config.m_ClShowChat != 2 ? 2 : 1;
					}
				}
				DoSettingsToggleGroup(SETTINGS_APPEARANCE, APPEARANCE_TAB_CHAT, APPEARANCE_TAB_CHAT, LeftView,
					{
						{&g_Config.m_ClChatTeamColors, "appearance-chat-team-colors", Localize("Show names in chat in team colors")},
						{&g_Config.m_ExChatShowIds, "appearance-chat-show-ids", Localize("Show client IDs in chat")},
						{&g_Config.m_ClShowChatFriends, "appearance-chat-friends-only", Localize("Show only chat messages from friends")},
						{&g_Config.m_ClShowChatTeamMembersOnly, "appearance-chat-team-members-only", Localize("Show only chat messages from team members")},
						{&g_Config.m_ExChatRelatedOnly, "appearance-chat-related-only", Localize("Only show messages related to me")},
					},
					AppearanceMetrics, !RenderOnly);
				DoSettingsToggleGroup(SETTINGS_APPEARANCE, APPEARANCE_TAB_CHAT, APPEARANCE_TAB_CHAT, LeftView,
					{
						{&g_Config.m_ExChatSaveDraft, "appearance-chat-save-draft", Localize("Save unsent chat draft")},
						{&g_Config.m_ExChatLogAutoSave, "appearance-chat-log-auto-save", Localize("Auto save chat log")},
					},
					AppearanceMetrics, !RenderOnly);
				if(const auto AppearanceChatLogKeepDaysRevealScope = SettingsDependentRows::Reveal("appearance-chat-log-keep-days", this, Flow, g_Config.m_ExChatLogAutoSave))
				{
					if(Flow.Control("appearance-chat-log-keep-days", LineSize, Button, RowSpacing))
					{
						DoAppearanceNumericField(APPEARANCE_TAB_CHAT, "appearance-chat-log-keep-days", &g_Config.m_ExChatLogKeepDays, &g_Config.m_ExChatLogKeepDays, Button, Localize("Chat log retention days"), 0, 3650, &CUi::ms_LinearScrollbarScale, 0, "", Localize("Days"));
					}
				}

				float SectionReveal = 0.0f;
				if(!ex_card_catalog::ExCardRenderHook::PersonalizationReveal(this, LeftView, "deck:appearance-chat-settings", AppearanceMetrics, &SectionReveal, RenderOnly))
					return;
				const CSettingsContentRevealScope SectionRevealScope(Ui(), Flow, SectionReveal);

				if(DeclaredCheckbox(SETTINGS_APPEARANCE, APPEARANCE_TAB_CHAT, &g_Config.m_ClChatOld, "appearance-use-old-chat-style", Localize("Use old chat style"), &g_Config.m_ClChatOld, &LeftView, LineSize, RowSpacing, AppearanceBodySize))
					GameClient()->m_Chat.RebuildChat();

				// Profanity censor checkbox intentionally stays disabled here.

				if(Flow.Control("appearance-chat-font-size", LineSize, Button, RowSpacing))
				{
					if(DoAppearanceNumericField(APPEARANCE_TAB_CHAT, "appearance-chat-font-size", &g_Config.m_ClChatFontSize, &g_Config.m_ClChatFontSize, Button, Localize("Chat font size"), 10, 100))
					{
						pChat->EnsureCoherentWidth();
						pChat->RebuildChat();
					}
				}

				if(Flow.Control("appearance-chat-width", LineSize, Button, RowSpacing))
				{
					if(DoAppearanceNumericField(APPEARANCE_TAB_CHAT, "appearance-chat-width", &g_Config.m_ClChatWidth, &g_Config.m_ClChatWidth, Button, Localize("Chat width"), 140, 400))
					{
						pChat->EnsureCoherentFontSize();
						pChat->RebuildChat();
					}
				}

				if(Flow.Control("appearance-chat-line-spacing", LineSize, Button, RowSpacing))
				{
					// 行间隔不改变每行内容高度，无需重建布局缓存。
					DoAppearanceNumericField(APPEARANCE_TAB_CHAT, "appearance-chat-line-spacing", &g_Config.m_ExChatLineSpacing, &g_Config.m_ExChatLineSpacing, Button, Localize("Chat line spacing"), 0, 32, &CUi::ms_LinearScrollbarScale, 0, " px");
				}

				static CButtonContainer s_BackgroundColor;
				{
					CUIRect ColorRow;
					if(Flow.Control("appearance-color-ClChatBackgroundColor", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						DoLine_ColorPicker(&s_BackgroundColor, AppearanceMetrics, &ColorRow, Localize("Chat background color"), &g_Config.m_ClChatBackgroundColor, color_cast<ColorRGBA>(ColorHSLA(DefaultConfig::ClChatBackgroundColor, true)), false, nullptr, true);
				}

				if(Flow.Control("appearance-chat-scrollbar", LineSize, Button, ui_token::settings::RowGap(RowSpacing)))
				{
					if(DoSettingsButton_CheckBox(SETTINGS_APPEARANCE, APPEARANCE_TAB_CHAT, &g_Config.m_ExChatShowScrollbar, "appearance-chat-scrollbar", Localize("Show chat scrollbar"), g_Config.m_ExChatShowScrollbar, &Button))
					{
						g_Config.m_ExChatShowScrollbar ^= 1;
					}
				}
				if(const auto ChatScrollbarRows = SettingsDependentRows::Reveal("appearance-chat-scrollbar-position", this, Flow, g_Config.m_ExChatShowScrollbar != 0))
				{
					if(Flow.Control("appearance-chat-scrollbar-position", LineSize, Button, ui_token::settings::SubRowGap(RowSpacing)))
					{
						CUIRect LabelColumn, ControlColumn;
						// 两段选择占满整条控制列，并强制胶囊：窄宽也不退化成下拉框。
						SplitSettingsControlRow(Button, AppearanceMetrics, &LabelColumn, &ControlColumn);
						DoSettingsMenuLabel(SETTINGS_APPEARANCE, APPEARANCE_TAB_CHAT, APPEARANCE_TAB_CHAT, "appearance-chat-scrollbar-position", &LabelColumn, Localize("Scrollbar position"), AppearanceBodySize, TEXTALIGN_ML, {}, (int)LabelColumn.w);
						static CButtonContainer s_aChatScrollbarPositionButtons[2];
						const char *apPositions[] = {Localize("Left side"), Localize("Right side")};
						const int CurrentPosition = g_Config.m_ExChatScrollbarRight != 0 ? 1 : 0;
						const int SelectedPosition = DoSegmentedChoice(s_aChatScrollbarPositionButtons, apPositions, 2, CurrentPosition, ControlColumn, ui_token::radius::PILL, nullptr, AppearanceBodySize, &g_Config.m_ExChatScrollbarRight, nullptr, false);
						if(Flow.Input() && !RenderOnly && !Ui()->RenderOnly() && SelectedPosition >= 0 && SelectedPosition != CurrentPosition)
							g_Config.m_ExChatScrollbarRight = SelectedPosition;
					}
				}
			};
			DeclareDefinition(ChatSettingsDefinition);
			vCards.push_back(std::move(ChatSettingsDefinition));
			AddCard(4, 0.0f, [=, this](CUIRect ContentRect) mutable {
				char aBuf[128];
				CUIRect RightView = ContentRect;
				CSettingsContentLayoutFlow Flow(RightView);
				bool VisibilityChanged = DeclaredCheckbox(SETTINGS_APPEARANCE, APPEARANCE_TAB_CHAT, &g_Config.m_ClShowChatSystem, "appearance-chat-show-system", Localize("System message"), &g_Config.m_ClShowChatSystem, &RightView, LineSize, RowSpacing, AppearanceBodySize);
				VisibilityChanged |= DeclaredCheckbox(SETTINGS_APPEARANCE, APPEARANCE_TAB_CHAT, &g_Config.m_ClMessageFriend, "appearance-chat-show-friend", Localize("Friend message"), &g_Config.m_ClMessageFriend, &RightView, LineSize, RowSpacing, AppearanceBodySize);
				str_format(aBuf, sizeof(aBuf), "%s (echo)", Localize("Client message"));
				VisibilityChanged |= DeclaredCheckbox(SETTINGS_APPEARANCE, APPEARANCE_TAB_CHAT, &g_Config.m_ExShowChatClient, "appearance-chat-show-client", aBuf, &g_Config.m_ExShowChatClient, &RightView, LineSize, RowSpacing, AppearanceBodySize);
				if(VisibilityChanged)
				{
					pChat->RebuildChat();
				}
				if(DeclaredCheckbox(SETTINGS_APPEARANCE, APPEARANCE_TAB_CHAT, &g_Config.m_ExChatHideSystemPrefix, "appearance-chat-hide-system-prefix", Localize("Hide system message prefix"), &g_Config.m_ExChatHideSystemPrefix, &RightView, LineSize, RowSpacing, AppearanceBodySize))
				{
					pChat->RebuildChat();
				}

				float SectionReveal = 0.0f;
				if(!ex_card_catalog::ExCardRenderHook::PersonalizationReveal(this, RightView, "deck:appearance-chat-messages", AppearanceMetrics, &SectionReveal, RenderOnly))
					return;
				const CSettingsContentRevealScope SectionRevealScope(Ui(), Flow, SectionReveal);
				// 下面的消息颜色行来自已改成「行自己声明行距」的外部 helper；它们和上面这一行之间的间距
				// 由「个性调整」折叠行自己预留（取较大者），所以这里不再额外补。

				// ***** Messages ***** //
				// Message Colors and extra settings
				static CButtonContainer s_SystemMessageReset, s_SystemMessageAdd, s_SystemMessageRemove;
				static unsigned s_aSystemMessageColorValues[CMessageGradient::MAX_COLORS];
				DoMessageGradientLine(&RightView, APPEARANCE_TAB_CHAT, "appearance-chat-system-message", Localize("System message"), &g_Config.m_ClMessageSystemColor, g_Config.m_ClMessageSystemGradient, sizeof(g_Config.m_ClMessageSystemGradient), color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClMessageSystemColor)), &s_SystemMessageReset, &s_SystemMessageAdd, &s_SystemMessageRemove, s_aSystemMessageColorValues, EExChatGradientRole::SYSTEM, LineSize, RowSpacing, AppearanceBodySize, AppearanceMetrics.m_ButtonHeight);
				static CButtonContainer s_HighlightedMessageReset, s_HighlightedMessageAdd, s_HighlightedMessageRemove;
				static unsigned s_aHighlightedMessageColorValues[CMessageGradient::MAX_COLORS];
				DoMessageGradientLine(&RightView, APPEARANCE_TAB_CHAT, "appearance-chat-highlighted-message", Localize("Highlighted message"), &g_Config.m_ClMessageHighlightColor, g_Config.m_ClMessageHighlightGradient, sizeof(g_Config.m_ClMessageHighlightGradient), color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClMessageHighlightColor)), &s_HighlightedMessageReset, &s_HighlightedMessageAdd, &s_HighlightedMessageRemove, s_aHighlightedMessageColorValues, EExChatGradientRole::HIGHLIGHT, LineSize, RowSpacing, AppearanceBodySize, AppearanceMetrics.m_ButtonHeight);

				static CButtonContainer s_TeamMessageReset, s_TeamMessageAdd, s_TeamMessageRemove;
				static unsigned s_aTeamMessageColorValues[CMessageGradient::MAX_COLORS];
				DoMessageGradientLine(&RightView, APPEARANCE_TAB_CHAT, "appearance-chat-team-message", Localize("Team message"), &g_Config.m_ClMessageTeamColor, g_Config.m_ClMessageTeamGradient, sizeof(g_Config.m_ClMessageTeamGradient), color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClMessageTeamColor)), &s_TeamMessageReset, &s_TeamMessageAdd, &s_TeamMessageRemove, s_aTeamMessageColorValues, EExChatGradientRole::TEAM, LineSize, RowSpacing, AppearanceBodySize, AppearanceMetrics.m_ButtonHeight);

				static CButtonContainer s_FriendMessageReset, s_FriendMessageAdd, s_FriendMessageRemove;
				static unsigned s_aFriendMessageColorValues[CMessageGradient::MAX_COLORS];
				DoMessageGradientLine(&RightView, APPEARANCE_TAB_CHAT, "appearance-chat-friend-message", Localize("Friend message"), &g_Config.m_ClMessageFriendColor, g_Config.m_ClMessageFriendGradient, sizeof(g_Config.m_ClMessageFriendGradient), color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClMessageFriendColor)), &s_FriendMessageReset, &s_FriendMessageAdd, &s_FriendMessageRemove, s_aFriendMessageColorValues, EExChatGradientRole::FRIEND, LineSize, RowSpacing, AppearanceBodySize, AppearanceMetrics.m_ButtonHeight);
				static CButtonContainer s_FriendMessageHeartReset;
				if(const auto FriendHeartRows = SettingsDependentRows::Reveal("appearance-chat-friend-heart", this, Flow, g_Config.m_ClMessageFriend != 0))
				{
					CUIRect ColorRow;
					// 好友爱心属于「好友消息」的颜色细节：紧跟在父行下面，走从属行缩进。
					if(Flow.Control("appearance-color-ClMessageFriendHeartColor", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::SubRowGap(RowSpacing)))
						DoLine_ColorPicker(&s_FriendMessageHeartReset, AppearanceMetrics, &ColorRow, Localize("Friend heart"), &g_Config.m_ClMessageFriendHeartColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClMessageFriendHeartColor)), false);
				}

				static CButtonContainer s_NormalMessageReset, s_NormalMessageAdd, s_NormalMessageRemove;
				static unsigned s_aNormalMessageColorValues[CMessageGradient::MAX_COLORS];
				DoMessageGradientLine(&RightView, APPEARANCE_TAB_CHAT, "appearance-chat-normal-message", Localize("Normal message"), &g_Config.m_ClMessageColor, g_Config.m_ClMessageGradient, sizeof(g_Config.m_ClMessageGradient), color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClMessageColor)), &s_NormalMessageReset, &s_NormalMessageAdd, &s_NormalMessageRemove, s_aNormalMessageColorValues, EExChatGradientRole::NORMAL, LineSize, RowSpacing, AppearanceBodySize, AppearanceMetrics.m_ButtonHeight);

				str_format(aBuf, sizeof(aBuf), "%s (echo)", Localize("Client message"));
				static CButtonContainer s_ClientMessageReset, s_ClientMessageAdd, s_ClientMessageRemove;
				static unsigned s_aClientMessageColorValues[CMessageGradient::MAX_COLORS];
				// TClient
				DoMessageGradientLine(&RightView, APPEARANCE_TAB_CHAT, "appearance-chat-client-message", aBuf, &g_Config.m_ClMessageClientColor, g_Config.m_ClMessageClientGradient, sizeof(g_Config.m_ClMessageClientGradient), color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClMessageClientColor)), &s_ClientMessageReset, &s_ClientMessageAdd, &s_ClientMessageRemove, s_aClientMessageColorValues, EExChatGradientRole::CLIENT, LineSize, RowSpacing, AppearanceBodySize, AppearanceMetrics.m_ButtonHeight);

				RenderExChatGradientSettings(RightView, AppearanceMetrics);
			});
			AddMeasuredCard(5, [this, RowSpacing](float Width) { return LayoutAppearanceChatPreview(*GameClient(), CUIRect{0.0f, 0.0f, Width, 0.0f}, RowSpacing, false); }, [this, RowSpacing](CUIRect ContentRect) {
				if(!Ui()->DrawingSuppressed())
					LayoutAppearanceChatPreview(*GameClient(), ContentRect, RowSpacing, true); });
		}
		else if(AppearanceTab == APPEARANCE_TAB_NAME_PLATE)
		{
			ex_card_catalog::SExCardBuildContext CardBuild;
			CardBuild.m_pMenus = this;
			CardBuild.m_ReadOnly = RenderOnly;
			CardBuild.m_Page = Ctx.m_Page;
			CardBuild.m_Metrics = AppearanceMetrics;
			CardBuild.m_UiContext = AppearanceCardCtx;
			ex_card_catalog::BuildCards(CardBuild, ex_card_catalog::NameplateCardStableIds(), vCards);
			const float NamePlatePreviewMinAreaHeight = std::clamp(190.0f * AppearanceUiScale, 160.0f, 210.0f);
			const float NamePlatePreviewControlsHeight = ResolveSettingsRowsHeight(4, LineSize, RowSpacing) + RowSpacing + AppearanceMetrics.m_ButtonHeight;
			const auto ResolveNamePlatePreviewCardHeight = [this, NamePlatePreviewMinAreaHeight, NamePlatePreviewControlsHeight, RowSpacing](float) {
				return std::max(NamePlatePreviewMinAreaHeight, GameClient()->m_NamePlates.MeasurePreviewAreaHeight()) + RowSpacing + NamePlatePreviewControlsHeight;
			};

			AddMeasuredCard(7, ResolveNamePlatePreviewCardHeight, [=, this](CUIRect ContentRect) mutable {
				CUIRect RightView = ContentRect;
				CUIRect PreviewArea, Controls;
				RightView.HSplitBottom(NamePlatePreviewControlsHeight, &PreviewArea, &Controls);
				PreviewArea.HSplitBottom(RowSpacing, &PreviewArea, nullptr);
				PreviewArea.Draw(ui_token::color::SURFACE_OVERLAY, IGraphics::CORNER_ALL, ui_token::radius::CARD);
				const auto NextPreviewControl = [&](CUIRect &Row) {
					ConsumeSettingsMeasuredRow(Controls, LineSize, &Row);
					if(Controls.h > 0.0f)
						Controls.HSplitTop(RowSpacing, nullptr, &Controls);
				};

				NextPreviewControl(Button);
				if(DoSettingsButton_CheckBox(SETTINGS_APPEARANCE, APPEARANCE_TAB_NAME_PLATE, &m_DummyNamePlatePreview, g_Config.m_ClDummy ? "appearance-preview-player-nameplate" : "appearance-preview-dummy-nameplate", g_Config.m_ClDummy ? Localize("Preview player nameplate") : Localize("Preview dummy nameplate"), m_DummyNamePlatePreview, &Button))
					m_DummyNamePlatePreview = !m_DummyNamePlatePreview;

				NextPreviewControl(Button);
				const bool NameplateFreeMoveEnabled = g_Config.m_ExNameplateFreeMove != 0 || g_Config.m_ExNameplateFreeMoveX != 0 || g_Config.m_ExNameplateFreeMoveY != 0;
				if(DoSettingsButton_CheckBox(SETTINGS_APPEARANCE, APPEARANCE_TAB_NAME_PLATE, &g_Config.m_ExNameplateFreeMove, "appearance-nameplate-free-move", Localize("Free move"), NameplateFreeMoveEnabled, &Button))
				{
					const int NewValue = NameplateFreeMoveEnabled ? 0 : 1;
					g_Config.m_ExNameplateFreeMove = NewValue;
					g_Config.m_ExNameplateFreeMoveX = 0;
					g_Config.m_ExNameplateFreeMoveY = 0;
				}

				NextPreviewControl(Button);
				if(DoSettingsButton_CheckBox(SETTINGS_APPEARANCE, APPEARANCE_TAB_NAME_PLATE, &g_Config.m_ExNameplateMultiSelect, "appearance-nameplate-multi-select", Localize("Multi-select move"), g_Config.m_ExNameplateMultiSelect, &Button))
					g_Config.m_ExNameplateMultiSelect = g_Config.m_ExNameplateMultiSelect ? 0 : 1;

				NextPreviewControl(Button);
				if(DoSettingsButton_CheckBox(SETTINGS_APPEARANCE, APPEARANCE_TAB_NAME_PLATE, &g_Config.m_ExNameplateOffsetsLinked, "appearance-nameplate-offsets-linked", Localize("Share layout with dummy"), g_Config.m_ExNameplateOffsetsLinked, &Button))
					g_Config.m_ExNameplateOffsetsLinked = g_Config.m_ExNameplateOffsetsLinked ? 0 : 1;

				Controls.HSplitTop(AppearanceMetrics.m_ButtonHeight, &Button, &Controls);
				if(Controls.h > 0.0f)
					Controls.HSplitTop(RowSpacing, nullptr, &Controls);
				static CButtonContainer s_NameplateResetLayoutButton;
				if(DoSettingsButton_Menu(SETTINGS_APPEARANCE, APPEARANCE_TAB_NAME_PLATE, APPEARANCE_TAB_NAME_PLATE, &s_NameplateResetLayoutButton, "appearance-nameplate-reset-layout", Localize("Reset layout"), 0, &Button))
				{
					g_Config.m_ExNameplateKeysLeftOffsetX = CConfig::ms_ExNameplateKeysLeftOffsetX;
					g_Config.m_ExNameplateKeysLeftOffsetY = CConfig::ms_ExNameplateKeysLeftOffsetY;
					g_Config.m_ExNameplateKeysUpOffsetX = CConfig::ms_ExNameplateKeysUpOffsetX;
					g_Config.m_ExNameplateKeysUpOffsetY = CConfig::ms_ExNameplateKeysUpOffsetY;
					g_Config.m_ExNameplateKeysRightOffsetX = CConfig::ms_ExNameplateKeysRightOffsetX;
					g_Config.m_ExNameplateKeysRightOffsetY = CConfig::ms_ExNameplateKeysRightOffsetY;
					g_Config.m_ExNameplateDummyNameOffsetX = CConfig::ms_ExNameplateDummyNameOffsetX;
					g_Config.m_ExNameplateDummyNameOffsetY = CConfig::ms_ExNameplateDummyNameOffsetY;
					g_Config.m_ExNameplateDummyTitleOffsetX = CConfig::ms_ExNameplateDummyTitleOffsetX;
					g_Config.m_ExNameplateDummyTitleOffsetY = CConfig::ms_ExNameplateDummyTitleOffsetY;
					g_Config.m_ExNameplateDummyClanOffsetX = CConfig::ms_ExNameplateDummyClanOffsetX;
					g_Config.m_ExNameplateDummyClanOffsetY = CConfig::ms_ExNameplateDummyClanOffsetY;
					g_Config.m_ExNameplateDummyHookOffsetX = CConfig::ms_ExNameplateDummyHookOffsetX;
					g_Config.m_ExNameplateDummyHookOffsetY = CConfig::ms_ExNameplateDummyHookOffsetY;
					g_Config.m_ExNameplateDummyCoordsOffsetX = CConfig::ms_ExNameplateDummyCoordsOffsetX;
					g_Config.m_ExNameplateDummyCoordsOffsetY = CConfig::ms_ExNameplateDummyCoordsOffsetY;
					g_Config.m_ExNameplateDummyKeysLeftOffsetX = CConfig::ms_ExNameplateDummyKeysLeftOffsetX;
					g_Config.m_ExNameplateDummyKeysLeftOffsetY = CConfig::ms_ExNameplateDummyKeysLeftOffsetY;
					g_Config.m_ExNameplateDummyKeysUpOffsetX = CConfig::ms_ExNameplateDummyKeysUpOffsetX;
					g_Config.m_ExNameplateDummyKeysUpOffsetY = CConfig::ms_ExNameplateDummyKeysUpOffsetY;
					g_Config.m_ExNameplateDummyKeysRightOffsetX = CConfig::ms_ExNameplateDummyKeysRightOffsetX;
					g_Config.m_ExNameplateDummyKeysRightOffsetY = CConfig::ms_ExNameplateDummyKeysRightOffsetY;
					g_Config.m_ExNameplateDummyWaterHammerOffsetX = CConfig::ms_ExNameplateDummyWaterHammerOffsetX;
					g_Config.m_ExNameplateDummyWaterHammerOffsetY = CConfig::ms_ExNameplateDummyWaterHammerOffsetY;
					g_Config.m_ExNameplateDummyWaterHookOffsetX = CConfig::ms_ExNameplateDummyWaterHookOffsetX;
					g_Config.m_ExNameplateDummyWaterHookOffsetY = CConfig::ms_ExNameplateDummyWaterHookOffsetY;
					g_Config.m_ExNameplateWaterHammerOffsetX = CConfig::ms_ExNameplateWaterHammerOffsetX;
					g_Config.m_ExNameplateWaterHammerOffsetY = CConfig::ms_ExNameplateWaterHammerOffsetY;
					g_Config.m_ExNameplateWaterHookOffsetX = CConfig::ms_ExNameplateWaterHookOffsetX;
					g_Config.m_ExNameplateWaterHookOffsetY = CConfig::ms_ExNameplateWaterHookOffsetY;
					g_Config.m_ExNameplateCoordsOffsetX = CConfig::ms_ExNameplateCoordsOffsetX;
					g_Config.m_ExNameplateCoordsOffsetY = CConfig::ms_ExNameplateCoordsOffsetY;
					g_Config.m_ExNameplateHookOffsetX = CConfig::ms_ExNameplateHookOffsetX;
					g_Config.m_ExNameplateHookOffsetY = CConfig::ms_ExNameplateHookOffsetY;
					g_Config.m_ExNameplateClanOffsetX = CConfig::ms_ExNameplateClanOffsetX;
					g_Config.m_ExNameplateClanOffsetY = CConfig::ms_ExNameplateClanOffsetY;
					g_Config.m_ExNameplateNameOffsetX = CConfig::ms_ExNameplateNameOffsetX;
					g_Config.m_ExNameplateNameOffsetY = CConfig::ms_ExNameplateNameOffsetY;
					g_Config.m_ExNameplateTitleOffsetX = CConfig::ms_ExNameplateTitleOffsetX;
					g_Config.m_ExNameplateTitleOffsetY = CConfig::ms_ExNameplateTitleOffsetY;
				}
				int Dummy = g_Config.m_ClDummy != (m_DummyNamePlatePreview ? 1 : 0);
				GameClient()->m_NamePlates.RenderNamePlatePreview(PreviewArea, Dummy); });
		}
		else if(AppearanceTab == APPEARANCE_TAB_HOOK_COLLISION)
		{
			static int s_AppearanceAlwaysShowHookCollOwn = 0;
			static int s_AppearanceAlwaysShowHookCollOther = 0;
			const float HookCollisionRightMinCardHeight =
				(50.0f + 4.0f * RowSpacing) * 5.0f + LineSize;
			AddCard(8, 0.0f, [=, this](CUIRect ContentRect) mutable {
				CUIRect LeftView = ContentRect;
				CSettingsContentLayoutFlow Flow(LeftView);

				// General hookline settings
				if(Flow.Control("appearance-show-own-hook-collision", LineSize, Button, RowSpacing))
				{
					if(DoSettingsButton_CheckBox(SETTINGS_APPEARANCE, APPEARANCE_TAB_HOOK_COLLISION, &g_Config.m_ClShowHookCollOwn, "appearance-show-own-hook-collision", Localize("Show own player's hook collision line"), g_Config.m_ClShowHookCollOwn, &Button))
					{
						g_Config.m_ClShowHookCollOwn = g_Config.m_ClShowHookCollOwn ? 0 : 1;
					}
				}

				if(const auto AppearanceHookCollOwnRevealScope = SettingsDependentRows::Reveal("appearance-hook-coll-own", this, Flow, g_Config.m_ClShowHookCollOwn))
				{
					if(Flow.Control("appearance-always-show-own-hook-collision", LineSize, Button, RowSpacing))
					{
						Ui()->DoConfigTooltip(&s_AppearanceAlwaysShowHookCollOwn, &Button, &g_Config.m_ClShowHookCollOwn);
						if(DoSettingsButton_CheckBox(SETTINGS_APPEARANCE, APPEARANCE_TAB_HOOK_COLLISION, &s_AppearanceAlwaysShowHookCollOwn, "appearance-always-show-own-hook-collision", Localize("Always show own player's hook collision line"), g_Config.m_ClShowHookCollOwn == 2, &Button))
							g_Config.m_ClShowHookCollOwn = g_Config.m_ClShowHookCollOwn != 2 ? 2 : 1;
					}

					if(Flow.Control("appearance-hook-collision-own-width", LineSize, Button, RowSpacing))
					{
						DoAppearanceNumericField(APPEARANCE_TAB_HOOK_COLLISION, "appearance-hook-collision-own-width", &g_Config.m_ClHookCollSize, &g_Config.m_ClHookCollSize, Button, Localize("Hook collision line width"), 0, 20, &CUi::ms_LinearScrollbarScale);
					}

					if(Flow.Control("appearance-hook-collision-own-opacity", LineSize, Button, RowSpacing))
					{
						DoAppearanceNumericField(APPEARANCE_TAB_HOOK_COLLISION, "appearance-hook-collision-own-opacity", &g_Config.m_ClHookCollAlpha, &g_Config.m_ClHookCollAlpha, Button, Localize("Hook collision line opacity"), 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
					}
				}

				if(Flow.Control("appearance-show-other-hook-collision", LineSize, Button, RowSpacing))
				{
					if(DoSettingsButton_CheckBox(SETTINGS_APPEARANCE, APPEARANCE_TAB_HOOK_COLLISION, &g_Config.m_ClShowHookCollOther, "appearance-show-other-hook-collision", Localize("Show other players' hook collision lines"), g_Config.m_ClShowHookCollOther, &Button))
					{
						g_Config.m_ClShowHookCollOther = g_Config.m_ClShowHookCollOther >= 1 ? 0 : 1;
					}
				}

				if(const auto AppearanceHookCollOtherRevealScope = SettingsDependentRows::Reveal("appearance-hook-coll-other", this, Flow, g_Config.m_ClShowHookCollOther))
				{
					if(Flow.Control("appearance-always-show-other-hook-collision", LineSize, Button, RowSpacing))
					{
						Ui()->DoConfigTooltip(&s_AppearanceAlwaysShowHookCollOther, &Button, &g_Config.m_ClShowHookCollOther);
						if(DoSettingsButton_CheckBox(SETTINGS_APPEARANCE, APPEARANCE_TAB_HOOK_COLLISION, &s_AppearanceAlwaysShowHookCollOther, "appearance-always-show-other-hook-collision", Localize("Always show other players' hook collision lines"), g_Config.m_ClShowHookCollOther == 2, &Button))
							g_Config.m_ClShowHookCollOther = g_Config.m_ClShowHookCollOther != 2 ? 2 : 1;
					}

					if(Flow.Control("appearance-hook-collision-other-width", LineSize, Button, RowSpacing))
					{
						DoAppearanceNumericField(APPEARANCE_TAB_HOOK_COLLISION, "appearance-hook-collision-other-width", &g_Config.m_ClHookCollSizeOther, &g_Config.m_ClHookCollSizeOther, Button, Localize("Hook collision line width"), 0, 20, &CUi::ms_LinearScrollbarScale);
					}

					if(Flow.Control("appearance-hook-collision-other-opacity", LineSize, Button, RowSpacing))
					{
						DoAppearanceNumericField(APPEARANCE_TAB_HOOK_COLLISION, "appearance-hook-collision-other-opacity", &g_Config.m_ClHookCollAlphaOther, &g_Config.m_ClHookCollAlphaOther, Button, Localize("Hook collision line opacity"), 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
					}
				}
				// 旧版单段线：把分段提示线并回一条，恢复原版 DDNet 的观感。
				if(Flow.Control("appearance-revert-hook-line", LineSize, Button, RowSpacing))
				{
					if(DoSettingsButton_CheckBox(SETTINGS_APPEARANCE, APPEARANCE_TAB_HOOK_COLLISION, &g_Config.m_ExRevertHookLine, "appearance-revert-hook-line", Localize("Old single-segment hook collision line"), g_Config.m_ExRevertHookLine, &Button))
						g_Config.m_ExRevertHookLine ^= 1;
				}

				static CButtonContainer s_HookCollNoCollResetId, s_HookCollHookableCollResetId, s_HookCollTeeCollResetId, s_HookCollTipColorResetId, s_HookCollPressedNoCollResetId, s_HookCollPressedHookableResetId, s_HookCollPressedTeeResetId, s_HookCollPressedTipResetId;
				static int s_HookCollToolTip;

				// 分区标题走 §9.1 全局入口（字号/段前距/颜色统一由 DoSettingsSectionHeading 定档）；
				// 与上方主 Flow 分开构造是为了让标题行后的 LeftView 游标与既有 tooltip 矩形口径不变。
				{
					CSettingsContentLayoutFlow HeadingFlow(LeftView);
					DoSettingsSectionHeading(Ui(), HeadingFlow, "appearance-hook-collision-colors-title", Localize("Colors of the hook collision line, in case of a possible collision with:"), AppearanceMetrics);
				}

				Ui()->RegisterPassiveHotItem(&s_HookCollToolTip, &LeftView);
				GameClient()->m_Tooltips.DoToolTip(&s_HookCollToolTip, &LeftView, Localize("Your movements are not taken into account when calculating the line colors"));
				{
					CUIRect ColorRow;
					if(Flow.Control("appearance-color-ClHookCollColorNoColl", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						DoLine_ColorPicker(&s_HookCollNoCollResetId, AppearanceMetrics, &ColorRow, Localize("Nothing hookable"), &g_Config.m_ClHookCollColorNoColl, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClHookCollColorNoColl)), false);
				}
				{
					CUIRect ColorRow;
					if(Flow.Control("appearance-color-ClHookCollColorHookableColl", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						DoLine_ColorPicker(&s_HookCollHookableCollResetId, AppearanceMetrics, &ColorRow, Localize("Something hookable"), &g_Config.m_ClHookCollColorHookableColl, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClHookCollColorHookableColl)), false);
				}
				{
					CUIRect ColorRow;
					if(Flow.Control("appearance-color-ClHookCollColorTeeColl", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						DoLine_ColorPicker(&s_HookCollTeeCollResetId, AppearanceMetrics, &ColorRow, Localize("A Tee"), &g_Config.m_ClHookCollColorTeeColl, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClHookCollColorTeeColl)), false);
				}
				{
					CUIRect ColorRow;
					if(Flow.Control("appearance-color-ClHookCollTipColor", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						DoLine_ColorPicker(&s_HookCollTipColorResetId, AppearanceMetrics, &ColorRow, Localize("Hook line tip"), &g_Config.m_ClHookCollTipColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClHookCollTipColor, true)), false, nullptr, true);
				}
				{
					// 自定义按下后颜色开关：关闭时按下态沿用自动反色
					if(Flow.Control("appearance-hook-coll-pressed-custom", LineSize, Button, RowSpacing))
					{
						if(DoSettingsButton_CheckBox(SETTINGS_APPEARANCE, APPEARANCE_TAB_HOOK_COLLISION, &g_Config.m_ExHookCollPressedCustom, "appearance-hook-coll-pressed-custom", Localize("Custom pressed hook line colors"), g_Config.m_ExHookCollPressedCustom, &Button))
						{
							g_Config.m_ExHookCollPressedCustom = g_Config.m_ExHookCollPressedCustom ? 0 : 1;
						}
					}
				}
				// 按下后四行取色器仅在"自定义按下后颜色"开启时渲染；关闭时不占用布局，
				// 高度过渡由设置卡片外壳按测量变化自动承载。
				if(const auto PressedHookColorsRows = SettingsDependentRows::Reveal("pressed-hook-colors", this, Flow, g_Config.m_ExHookCollPressedCustom != 0))
				{
					{
						// 按下后颜色（未瞄准可钩物体）：开关开启时始终生效，默认为原色的高亮变体
						CUIRect ColorRow;
						if(Flow.Control("appearance-color-ExHookCollPressedNoColl", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						{
							DoLine_ColorPicker(&s_HookCollPressedNoCollResetId, AppearanceMetrics, &ColorRow, Localize("Pressed: Nothing hookable"), &g_Config.m_ExHookCollPressedNoColl, color_cast<ColorRGBA>(ColorHSLA(DefaultConfig::ExHookCollPressedNoColl, true)), false, nullptr, true);
							static int s_HookCollPressedToolTip;
							Ui()->RegisterPassiveHotItem(&s_HookCollPressedToolTip, &ColorRow);
							GameClient()->m_Tooltips.DoToolTip(&s_HookCollPressedToolTip, &ColorRow, Localize("Pressed hook line color; always used when custom pressed colors are enabled"));
						}
					}
					{
						// 按下后颜色（可钩物体）
						CUIRect ColorRow;
						if(Flow.Control("appearance-color-ExHookCollPressedHookable", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						{
							DoLine_ColorPicker(&s_HookCollPressedHookableResetId, AppearanceMetrics, &ColorRow, Localize("Pressed: Something hookable"), &g_Config.m_ExHookCollPressedHookable, color_cast<ColorRGBA>(ColorHSLA(DefaultConfig::ExHookCollPressedHookable, true)), false, nullptr, true);
							static int s_HookCollPressedToolTip;
							Ui()->RegisterPassiveHotItem(&s_HookCollPressedToolTip, &ColorRow);
							GameClient()->m_Tooltips.DoToolTip(&s_HookCollPressedToolTip, &ColorRow, Localize("Pressed hook line color; always used when custom pressed colors are enabled"));
						}
					}
					{
						// 按下后颜色（其他玩家）
						CUIRect ColorRow;
						if(Flow.Control("appearance-color-ExHookCollPressedTee", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						{
							DoLine_ColorPicker(&s_HookCollPressedTeeResetId, AppearanceMetrics, &ColorRow, Localize("Pressed: A Tee"), &g_Config.m_ExHookCollPressedTee, color_cast<ColorRGBA>(ColorHSLA(DefaultConfig::ExHookCollPressedTee, true)), false, nullptr, true);
							static int s_HookCollPressedToolTip;
							Ui()->RegisterPassiveHotItem(&s_HookCollPressedToolTip, &ColorRow);
							GameClient()->m_Tooltips.DoToolTip(&s_HookCollPressedToolTip, &ColorRow, Localize("Pressed hook line color; always used when custom pressed colors are enabled"));
						}
					}
					{
						// 按下后颜色（辅助线提示）
						CUIRect ColorRow;
						if(Flow.Control("appearance-color-ExHookCollPressedTip", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						{
							DoLine_ColorPicker(&s_HookCollPressedTipResetId, AppearanceMetrics, &ColorRow, Localize("Pressed: Hook line tip"), &g_Config.m_ExHookCollPressedTip, color_cast<ColorRGBA>(ColorHSLA(DefaultConfig::ExHookCollPressedTip, true)), false, nullptr, true);
							static int s_HookCollPressedToolTip;
							Ui()->RegisterPassiveHotItem(&s_HookCollPressedToolTip, &ColorRow);
							GameClient()->m_Tooltips.DoToolTip(&s_HookCollPressedToolTip, &ColorRow, Localize("Pressed hook line color; always used when custom pressed colors are enabled"));
						}
					}
				}
			});
			AddCard(9, HookCollisionRightMinCardHeight, [=, this](CUIRect ContentRect) mutable {
				CUIRect RightView = ContentRect;
				CUIRect aRows[5];
				for(CUIRect &Row : aRows)
				{
					RightView.HSplitTop(50.0f, &Row, &RightView);
					RightView.HSplitTop(4 * RowSpacing, nullptr, &RightView);
				}

				static bool s_HookCollPressed = false;
				RightView.HSplitTop(LineSize, &Button, &RightView);
				if(DoSettingsButton_CheckBox(SETTINGS_APPEARANCE, APPEARANCE_TAB_HOOK_COLLISION, &s_HookCollPressed, "appearance-preview-hook-collisions-pressed", Localize("Preview 'Hook collisions' being pressed"), s_HookCollPressed, &Button))
					s_HookCollPressed = !s_HookCollPressed;
				if(Ui()->DrawingSuppressed())
					return;

				// ***** Hook collisions preview ***** //
				// PressedColor/PressedTipColor：对应分类的"按下后"配置色（开关开启时始终生效），
				// 与 players.cpp 按下态渲染逻辑保持一致
				auto DoHookCollision = [this](const vec2 &Pos, const float &Length, const int &Size, const ColorRGBA &Color, const ColorRGBA &TipColor, const bool &Invert, unsigned PressedColor = 0, unsigned PressedTipColor = 0, int AlphaPercent = 100) {
					ColorRGBA ColorModified = Color;
					ColorRGBA TipColorModified = TipColor;
					if(Invert)
					{
						// 与 players.cpp 按下态渲染一致：开关开启时取对应分类"按下后"颜色（始终生效），开关关闭沿用自动反色
						if(g_Config.m_ExHookCollPressedCustom)
							ColorModified = color_cast<ColorRGBA>(ColorHSLA(PressedColor, true));
						else
							ColorModified = ExInvertHookCollColor(ColorModified);
						// 提示段：与 players.cpp 一致，原提示色可见时才套用按下态颜色
						if(g_Config.m_ExHookCollPressedCustom && TipColor.a > 0.0f)
						{
							TipColorModified = color_cast<ColorRGBA>(ColorHSLA(PressedTipColor, true));
						}
					}
					ColorModified = ColorModified.WithMultipliedAlpha((float)AlphaPercent / 100);
					TipColorModified = TipColorModified.WithMultipliedAlpha((float)AlphaPercent / 100);
					const bool DrawTip = TipColor.a > 0.0f && !g_Config.m_ExRevertHookLine;
					Graphics()->TextureClear();
					if(Size > 0)
					{
						Graphics()->QuadsBegin();
						Graphics()->SetColor(ColorModified);
						float LineWidth = 0.5f + (float)(Size - 1) * 0.25f;
						IGraphics::CQuadItem QuadItem(Pos.x, Pos.y - LineWidth, Length, LineWidth * 2.f);
						Graphics()->QuadsDrawTL(&QuadItem, 1);
						if(DrawTip)
						{
							Graphics()->SetColor(TipColorModified);
							IGraphics::CQuadItem TipQuadItem(Pos.x + Length, Pos.y - LineWidth, 15.f, LineWidth * 2.f);
							Graphics()->QuadsDrawTL(&TipQuadItem, 1);
						}
						Graphics()->QuadsEnd();
					}
					else
					{
						Graphics()->LinesBegin();
						Graphics()->SetColor(ColorModified);
						IGraphics::CLineItem LineItem(Pos.x, Pos.y, Pos.x + Length, Pos.y);
						Graphics()->LinesDraw(&LineItem, 1);
						if(DrawTip)
						{
							Graphics()->SetColor(TipColorModified);
							IGraphics::CLineItem TipLineItem(Pos.x + Length, Pos.y, Pos.x + Length + 15.f, Pos.y);
							Graphics()->LinesDraw(&TipLineItem, 1);
						}
						Graphics()->LinesEnd();
					}
				};

				CTeeRenderInfo OwnSkinInfo;
				OwnSkinInfo.Apply(GameClient()->m_Skins.FindUnprefixed(g_Config.m_ClPlayerSkin));
				OwnSkinInfo.ApplyColors(g_Config.m_ClPlayerUseCustomColor, g_Config.m_ClPlayerColorBody, g_Config.m_ClPlayerColorFeet);
				OwnSkinInfo.m_Size = 50.0f;

				CTeeRenderInfo DummySkinInfo;
				DummySkinInfo.Apply(GameClient()->m_Skins.FindUnprefixed(g_Config.m_ClDummySkin));
				DummySkinInfo.ApplyColors(g_Config.m_ClDummyUseCustomColor, g_Config.m_ClDummyColorBody, g_Config.m_ClDummyColorFeet);
				DummySkinInfo.m_Size = 50.0f;

				vec2 TeeRenderPos, DummyRenderPos;

				const float LineLength = 150.f;
				const float LeftMargin = 30.f;

				const int TileScale = 32.0f;

				// 预览 tile 取图：优先预览专用小图（避免菜单会话加载完整 entities），
				// 完整 entities 已在显存时沿用原路径；空白/缺失/解码中则跳过绘制。
				const auto DrawHookPreviewTile = [&](int TileIndex, const CUIRect &Rect) {
					IGraphics::CTextureHandle TileTexture;
					const auto Source = GameClient()->m_MapImages.GetHookPreviewTileSource(TileIndex, TileTexture);
					if(Source == CMapImages::EHookPreviewTileSource::SMALL_TEXTURE)
					{
						Graphics()->TextureClear();
						Graphics()->TextureSet(TileTexture);
						Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
						Graphics()->QuadsBegin();
						Graphics()->QuadsSetSubset(0.0f, 0.0f, 1.0f, 1.0f);
						IGraphics::CQuadItem QuadItem(Rect.x, Rect.y, TileScale, TileScale);
						Graphics()->QuadsDrawTL(&QuadItem, 1);
						Graphics()->QuadsEnd();
					}
					else if(Source == CMapImages::EHookPreviewTileSource::FULL_ENTITIES_LOADED)
					{
						Graphics()->TextureClear();
						Graphics()->TextureSet(GameClient()->m_MapImages.GetEntities(MAP_IMAGE_ENTITY_LAYER_TYPE_ALL_EXCEPT_SWITCH));
						Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
						RenderMap()->RenderTile(Rect.x, Rect.y, TileIndex, TileScale, ui_token::color::NEUTRAL_WHITE);
					}
				};

				for(CUIRect &Preview : aRows)
				{
					Preview.Draw(ui_token::color::SURFACE_OVERLAY, IGraphics::CORNER_ALL, ui_token::radius::CARD);
					Preview.Margin(RowSpacing, &Preview);
				}

				// ***** Unhookable Tile Preview *****
				CUIRect PreviewNoColl = aRows[0];
				TeeRenderPos = vec2(PreviewNoColl.x + LeftMargin, PreviewNoColl.y + PreviewNoColl.h / 2.0f);
				if(g_Config.m_ClShowHookCollOwn != 0)
					DoHookCollision(TeeRenderPos, PreviewNoColl.w - LineLength, g_Config.m_ClHookCollSize, color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ClHookCollColorNoColl)), ui_token::color::COLOR_TRANSPARENT, s_HookCollPressed, g_Config.m_ExHookCollPressedNoColl, 0, g_Config.m_ClHookCollAlpha);
				RenderTools()->RenderTee(CAnimState::GetIdle(), &OwnSkinInfo, 0, vec2(1.0f, 0.0f), TeeRenderPos);

				CUIRect NoHookTileRect;
				PreviewNoColl.VSplitRight(LineLength, &PreviewNoColl, &NoHookTileRect);
				NoHookTileRect.VSplitLeft(50.0f, &NoHookTileRect, nullptr);
				NoHookTileRect.Margin(10.0f, &NoHookTileRect);

				// Render unhookable tile
				DrawHookPreviewTile(TILE_NOHOOK, NoHookTileRect);

				// ***** Hookable Tile Preview *****
				CUIRect PreviewColl = aRows[1];
				TeeRenderPos = vec2(PreviewColl.x + LeftMargin, PreviewColl.y + PreviewColl.h / 2.0f);
				if(g_Config.m_ClShowHookCollOwn != 0)
					DoHookCollision(TeeRenderPos, PreviewColl.w - LineLength, g_Config.m_ClHookCollSize, color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ClHookCollColorHookableColl)), ui_token::color::COLOR_TRANSPARENT, s_HookCollPressed, g_Config.m_ExHookCollPressedHookable, 0, g_Config.m_ClHookCollAlpha);
				RenderTools()->RenderTee(CAnimState::GetIdle(), &OwnSkinInfo, 0, vec2(1.0f, 0.0f), TeeRenderPos);

				CUIRect HookTileRect;
				PreviewColl.VSplitRight(LineLength, &PreviewColl, &HookTileRect);
				HookTileRect.VSplitLeft(50.0f, &HookTileRect, nullptr);
				HookTileRect.Margin(10.0f, &HookTileRect);

				// Render hookable tile
				DrawHookPreviewTile(TILE_SOLID, HookTileRect);

				// ***** Hook Dummy Preview *****
				PreviewColl = aRows[2];
				TeeRenderPos = vec2(PreviewColl.x + LeftMargin, PreviewColl.y + PreviewColl.h / 2.0f);
				DummyRenderPos = vec2(PreviewColl.x + PreviewColl.w - LineLength - 5.f + LeftMargin, PreviewColl.y + PreviewColl.h / 2.0f);
				if(g_Config.m_ClShowHookCollOwn != 0)
					DoHookCollision(TeeRenderPos, PreviewColl.w - LineLength - 15.f, g_Config.m_ClHookCollSize, color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ClHookCollColorTeeColl)), ui_token::color::COLOR_TRANSPARENT, s_HookCollPressed, g_Config.m_ExHookCollPressedTee, 0, g_Config.m_ClHookCollAlpha);
				RenderTools()->RenderTee(CAnimState::GetIdle(), &DummySkinInfo, 0, vec2(1.0f, 0.0f), DummyRenderPos);
				RenderTools()->RenderTee(CAnimState::GetIdle(), &OwnSkinInfo, 0, vec2(1.0f, 0.0f), TeeRenderPos);

				// ***** Hook Dummy Reverse Preview *****
				PreviewColl = aRows[3];
				TeeRenderPos = vec2(PreviewColl.x + LeftMargin, PreviewColl.y + PreviewColl.h / 2.0f);
				DummyRenderPos = vec2(PreviewColl.x + PreviewColl.w - LineLength - 5.f + LeftMargin, PreviewColl.y + PreviewColl.h / 2.0f);
				if(g_Config.m_ClShowHookCollOther != 0)
					DoHookCollision(TeeRenderPos, PreviewColl.w - LineLength - 15.f, g_Config.m_ClHookCollSizeOther, color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ClHookCollColorTeeColl)), ui_token::color::COLOR_TRANSPARENT, s_HookCollPressed, g_Config.m_ExHookCollPressedTee, 0, g_Config.m_ClHookCollAlphaOther);
				RenderTools()->RenderTee(CAnimState::GetIdle(), &OwnSkinInfo, 0, vec2(1.0f, 0.0f), DummyRenderPos);
				RenderTools()->RenderTee(CAnimState::GetIdle(), &DummySkinInfo, 0, vec2(1.0f, 0.0f), TeeRenderPos);

				// ***** Hook tip preview *****
				PreviewColl = aRows[4];
				TeeRenderPos = vec2(PreviewColl.x + LeftMargin, PreviewColl.y + PreviewColl.h / 2.0f);
				if(g_Config.m_ClShowHookCollOwn != 0)
					DoHookCollision(TeeRenderPos, PreviewColl.w - LineLength - 15.f, g_Config.m_ClHookCollSize, color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ClHookCollColorNoColl)), color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ClHookCollTipColor, true)), s_HookCollPressed, g_Config.m_ExHookCollPressedNoColl, g_Config.m_ExHookCollPressedTip, g_Config.m_ClHookCollAlpha);
				RenderTools()->RenderTee(CAnimState::GetIdle(), &OwnSkinInfo, 0, vec2(1.0f, 0.0f), TeeRenderPos);
			});
		}
		else if(AppearanceTab == APPEARANCE_TAB_LASER)
		{
			const float LaserPreviewHeight = std::clamp(56.0f * AppearanceUiScale, 40.0f, 56.0f);
			const float LaserPreviewMinCardHeight = (LaserPreviewHeight + 2.0f * RowSpacing) * 5.0f;
			AddCard(11, 0.0f, [=, this](CUIRect ContentRect) mutable {
				CUIRect EnhancedCardContent = ContentRect;
				CSettingsContentLayoutFlow Flow(EnhancedCardContent);

				DeclaredCheckbox(SETTINGS_APPEARANCE, APPEARANCE_TAB_LASER, &g_Config.m_ExLaserEnhanced, "appearance-laser-effect-enhancement", Localize("Laser effect enhancement"), &g_Config.m_ExLaserEnhanced, &EnhancedCardContent, LineSize, RowSpacing, AppearanceBodySize);
				float SectionReveal = 0.0f;
				if(!ex_card_catalog::ExCardRenderHook::PersonalizationReveal(this, EnhancedCardContent, "deck:appearance-laser-enhanced", AppearanceMetrics, &SectionReveal, RenderOnly))
					return;
				const CSettingsContentRevealScope SectionRevealScope(Ui(), Flow, SectionReveal);
				if(const auto StyleReveal = SettingsDependentRows::Reveal("appearance-laser-style-options", this, Flow, g_Config.m_ExLaserEnhanced != 0))
				{
					CUIRect Row;
					if(Flow.Control("appearance-laser-style", LineSize, Row, RowSpacing))
					{
						CUIRect Label, Control;
						SplitSettingsControlRow(Row, AppearanceMetrics, &Label, &Control);
						CUIElement &LabelElement = SettingsTextElement(SETTINGS_APPEARANCE, APPEARANCE_TAB_LASER, "appearance-laser-style");
						SLabelProperties LabelProps;
						LabelProps.m_MaxWidth = Label.w;
						LabelProps.m_EllipsisAtEnd = true;
						DoSettingsLabelStreamed(LabelElement, &Label, Localize("Laser style"), AppearanceBodySize, TEXTALIGN_ML, LabelProps);

						static CUi::SDropDownState s_StyleDropdown;
						static CScrollRegion s_StyleScrollRegion;
						s_StyleDropdown.m_SelectionPopupContext.m_pScrollRegion = &s_StyleScrollRegion;
						const char *apStyles[] = {
							Localize("Optical glow"),
							Localize("Pulse Surge"),
							Localize("Plasma Arc"),
							Localize("Prism"),
						};
						const int Style = std::clamp(g_Config.m_ExLaserStyle, 0, (int)std::size(apStyles) - 1);
						const int Selected = DoSettingsDropDown(&Control, Style, apStyles, (int)std::size(apStyles), s_StyleDropdown, {}, &g_Config.m_ExLaserStyle, nullptr, &Row);
						if(Flow.Input() && !RenderOnly && !Ui()->RenderOnly() && g_Config.m_ExLaserEnhanced && Selected != Style)
							g_Config.m_ExLaserStyle = Selected;
					}
				}
				if(Flow.Control("appearance-laser-glow-intensity", LineSize, Button, RowSpacing))
				{
					DoAppearanceNumericField(APPEARANCE_TAB_LASER, "appearance-laser-glow-intensity", &g_Config.m_ExLaserGlowIntensity, &g_Config.m_ExLaserGlowIntensity, Button, Localize("Glow intensity"), 0, 80, &CUi::ms_LinearScrollbarScale, 0, "%");
				}
				if(Flow.Control("appearance-laser-size", LineSize, Button, RowSpacing))
				{
					DoAppearanceNumericField(APPEARANCE_TAB_LASER, "appearance-laser-size", &g_Config.m_ExLaserSize, &g_Config.m_ExLaserSize, Button, Localize("Laser size"), 50, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
				}
				if(Flow.Control("appearance-laser-opacity", LineSize, Button, RowSpacing))
				{
					DoAppearanceNumericField(APPEARANCE_TAB_LASER, "appearance-laser-opacity", &g_Config.m_ExLaserAlpha, &g_Config.m_ExLaserAlpha, Button, Localize("Opacity"), 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
				}
				DeclaredCheckbox(SETTINGS_APPEARANCE, APPEARANCE_TAB_LASER, &g_Config.m_ExLaserRoundCaps, "appearance-laser-rounded-caps", Localize("Rounded caps"), &g_Config.m_ExLaserRoundCaps, &EnhancedCardContent, LineSize, RowSpacing, AppearanceBodySize);
				if(const auto AppearanceLaserPulseRevealScope = SettingsDependentRows::Reveal("appearance-laser-pulse", this, Flow, g_Config.m_ExLaserEnhanced))
				{
					if(Flow.Control("appearance-laser-pulse-speed", LineSize, Button, RowSpacing))
					{
						DoAppearanceNumericField(APPEARANCE_TAB_LASER, "appearance-laser-pulse-speed", &g_Config.m_ExLaserPulseSpeed, &g_Config.m_ExLaserPulseSpeed, Button, Localize("Pulse speed"), 10, 300);
					}
					if(Flow.Control("appearance-laser-pulse-amplitude", LineSize, Button, RowSpacing))
					{
						DoAppearanceNumericField(APPEARANCE_TAB_LASER, "appearance-laser-pulse-amplitude", &g_Config.m_ExLaserPulseAmplitude, &g_Config.m_ExLaserPulseAmplitude, Button, Localize("Pulse amplitude"), 0, 100, &CUi::ms_LinearScrollbarScale, 0, "%");
					}
				}
			});
			AddCard(12, 0.0f, [=, this](CUIRect ContentRect) mutable {
				CUIRect ColorCardContent = ContentRect;
				CSettingsContentLayoutFlow Flow(ColorCardContent);
				// ***** Weapons ***** //
				float SectionReveal = 0.0f;
				if(!ex_card_catalog::ExCardRenderHook::PersonalizationReveal(this, ColorCardContent, "deck:appearance-laser-colors", AppearanceMetrics, &SectionReveal, RenderOnly))
					return;
				const CSettingsContentRevealScope SectionRevealScope(Ui(), Flow, SectionReveal);

				DoAppearanceHeading(ColorCardContent, "appearance-weapons-title", Localize("Weapons"), HeadlineFontSize, HeadlineHeight, RowSpacing);

				// General weapon laser settings
				static CButtonContainer s_LaserRifleOutResetId, s_LaserRifleInResetId, s_LaserShotgunOutResetId, s_LaserShotgunInResetId;

				{
					CUIRect ColorRow;
					if(Flow.Control("appearance-color-ClLaserRifleOutlineColor", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						DoLine_ColorPicker(&s_LaserRifleOutResetId, AppearanceMetrics, &ColorRow, Localize("Rifle Laser Outline Color"), &g_Config.m_ClLaserRifleOutlineColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClLaserRifleOutlineColor)), false);
				}
				{
					CUIRect ColorRow;
					if(Flow.Control("appearance-color-ClLaserRifleInnerColor", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						DoLine_ColorPicker(&s_LaserRifleInResetId, AppearanceMetrics, &ColorRow, Localize("Rifle Laser Inner Color"), &g_Config.m_ClLaserRifleInnerColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClLaserRifleInnerColor)), false);
				}
				{
					CUIRect ColorRow;
					if(Flow.Control("appearance-color-ClLaserShotgunOutlineColor", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						DoLine_ColorPicker(&s_LaserShotgunOutResetId, AppearanceMetrics, &ColorRow, Localize("Shotgun Laser Outline Color"), &g_Config.m_ClLaserShotgunOutlineColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClLaserShotgunOutlineColor)), false);
				}
				{
					CUIRect ColorRow;
					if(Flow.Control("appearance-color-ClLaserShotgunInnerColor", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						DoLine_ColorPicker(&s_LaserShotgunInResetId, AppearanceMetrics, &ColorRow, Localize("Shotgun Laser Inner Color"), &g_Config.m_ClLaserShotgunInnerColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClLaserShotgunInnerColor)), false);
				}

				// ***** Entities ***** //
				Flow.Space(AppearanceMetrics.m_SectionGap);
				// 上面已有分区行距，标题行不再自己声明，避免叠成两档。
				DoAppearanceHeading(ColorCardContent, "appearance-entities-title", Localize("Entities"), HeadlineFontSize, HeadlineHeight, 0.0f);

				// General entity laser settings
				static CButtonContainer s_LaserDoorOutResetId, s_LaserDoorInResetId, s_LaserFreezeOutResetId, s_LaserFreezeInResetId, s_LaserDraggerOutResetId, s_LaserDraggerInResetId;

				{
					CUIRect ColorRow;
					if(Flow.Control("appearance-color-ClLaserDoorOutlineColor", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						DoLine_ColorPicker(&s_LaserDoorOutResetId, AppearanceMetrics, &ColorRow, Localize("Door Laser Outline Color"), &g_Config.m_ClLaserDoorOutlineColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClLaserDoorOutlineColor)), false);
				}
				{
					CUIRect ColorRow;
					if(Flow.Control("appearance-color-ClLaserDoorInnerColor", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						DoLine_ColorPicker(&s_LaserDoorInResetId, AppearanceMetrics, &ColorRow, Localize("Door Laser Inner Color"), &g_Config.m_ClLaserDoorInnerColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClLaserDoorInnerColor)), false);
				}
				{
					CUIRect ColorRow;
					if(Flow.Control("appearance-color-ClLaserFreezeOutlineColor", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						DoLine_ColorPicker(&s_LaserFreezeOutResetId, AppearanceMetrics, &ColorRow, Localize("Freeze Laser Outline Color"), &g_Config.m_ClLaserFreezeOutlineColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClLaserFreezeOutlineColor)), false);
				}
				{
					CUIRect ColorRow;
					if(Flow.Control("appearance-color-ClLaserFreezeInnerColor", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						DoLine_ColorPicker(&s_LaserFreezeInResetId, AppearanceMetrics, &ColorRow, Localize("Freeze Laser Inner Color"), &g_Config.m_ClLaserFreezeInnerColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClLaserFreezeInnerColor)), false);
				}
				{
					CUIRect ColorRow;
					if(Flow.Control("appearance-color-ClLaserDraggerOutlineColor", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						DoLine_ColorPicker(&s_LaserDraggerOutResetId, AppearanceMetrics, &ColorRow, Localize("Dragger Outline Color"), &g_Config.m_ClLaserDraggerOutlineColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClLaserDraggerOutlineColor)), false);
				}
				{
					CUIRect ColorRow;
					if(Flow.Control("appearance-color-ClLaserDraggerInnerColor", AppearanceMetrics.m_ButtonHeight, ColorRow, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
						DoLine_ColorPicker(&s_LaserDraggerInResetId, AppearanceMetrics, &ColorRow, Localize("Dragger Inner Color"), &g_Config.m_ClLaserDraggerInnerColor, color_cast<ColorRGBA>(ColorHSLA(CConfig::ms_ClLaserDraggerInnerColor)), false);
				}

				static CButtonContainer s_AllToRifleResetId, s_AllToDefaultResetId;

				// 卡尾动作区：配色列表之后、整卡级「全部设为…」按钮之前，比分区再重一档。
				// 间距由按钮行自己声明（A 型），不要再额外补一格 Space。
				if(Flow.Control("appearance-laser-set-all-to-rifle", AppearanceMetrics.m_ButtonHeight, Button, ui_token::settings::ActionGap(AppearanceMetrics.m_LineSpacing)))
				{
					if(DoSettingsButton_Menu(SETTINGS_APPEARANCE, APPEARANCE_TAB_LASER, APPEARANCE_TAB_LASER, &s_AllToRifleResetId, "appearance-laser-set-all-to-rifle", Localize("Set all to Rifle"), 0, &Button))
					{
						g_Config.m_ClLaserShotgunOutlineColor = g_Config.m_ClLaserRifleOutlineColor;
						g_Config.m_ClLaserShotgunInnerColor = g_Config.m_ClLaserRifleInnerColor;
						g_Config.m_ClLaserDoorOutlineColor = g_Config.m_ClLaserRifleOutlineColor;
						g_Config.m_ClLaserDoorInnerColor = g_Config.m_ClLaserRifleInnerColor;
						g_Config.m_ClLaserFreezeOutlineColor = g_Config.m_ClLaserRifleOutlineColor;
						g_Config.m_ClLaserFreezeInnerColor = g_Config.m_ClLaserRifleInnerColor;
						g_Config.m_ClLaserDraggerOutlineColor = g_Config.m_ClLaserRifleOutlineColor;
						g_Config.m_ClLaserDraggerInnerColor = g_Config.m_ClLaserRifleInnerColor;
					}
				}

				// 重置直接取各配置项的出厂值（CConfig::ms_*），不再手抄一份十进制颜色。
				// 两个操作按钮是相邻两行，取行间档（行自己声明，不再先 Space 再让行声明一份）。
				if(Flow.Control("appearance-laser-reset-defaults", AppearanceMetrics.m_ButtonHeight, Button, ui_token::settings::RowGap(AppearanceMetrics.m_LineSpacing)))
				{
					if(DoSettingsButton_Menu(SETTINGS_APPEARANCE, APPEARANCE_TAB_LASER, APPEARANCE_TAB_LASER, &s_AllToDefaultResetId, "appearance-laser-reset-defaults", Localize("Reset to defaults"), 0, &Button))
					{
						g_Config.m_ClLaserRifleOutlineColor = CConfig::ms_ClLaserRifleOutlineColor;
						g_Config.m_ClLaserRifleInnerColor = CConfig::ms_ClLaserRifleInnerColor;
						g_Config.m_ClLaserShotgunOutlineColor = CConfig::ms_ClLaserShotgunOutlineColor;
						g_Config.m_ClLaserShotgunInnerColor = CConfig::ms_ClLaserShotgunInnerColor;
						g_Config.m_ClLaserDoorOutlineColor = CConfig::ms_ClLaserDoorOutlineColor;
						g_Config.m_ClLaserDoorInnerColor = CConfig::ms_ClLaserDoorInnerColor;
						g_Config.m_ClLaserFreezeOutlineColor = CConfig::ms_ClLaserFreezeOutlineColor;
						g_Config.m_ClLaserFreezeInnerColor = CConfig::ms_ClLaserFreezeInnerColor;
						g_Config.m_ClLaserDraggerOutlineColor = CConfig::ms_ClLaserDraggerOutlineColor;
						g_Config.m_ClLaserDraggerInnerColor = CConfig::ms_ClLaserDraggerInnerColor;
					}
				}
			});
			AddCard(13, LaserPreviewMinCardHeight, [=, this](CUIRect ContentRect) mutable {
				CUIRect PreviewCardContent = ContentRect;
				const ColorHSLA LaserRifleOutlineColor = ColorHSLA(g_Config.m_ClLaserRifleOutlineColor);
				const ColorHSLA LaserRifleInnerColor = ColorHSLA(g_Config.m_ClLaserRifleInnerColor);
				const ColorHSLA LaserShotgunOutlineColor = ColorHSLA(g_Config.m_ClLaserShotgunOutlineColor);
				const ColorHSLA LaserShotgunInnerColor = ColorHSLA(g_Config.m_ClLaserShotgunInnerColor);
				const ColorHSLA LaserDoorOutlineColor = ColorHSLA(g_Config.m_ClLaserDoorOutlineColor);
				const ColorHSLA LaserDoorInnerColor = ColorHSLA(g_Config.m_ClLaserDoorInnerColor);
				const ColorHSLA LaserFreezeOutlineColor = ColorHSLA(g_Config.m_ClLaserFreezeOutlineColor);
				const ColorHSLA LaserFreezeInnerColor = ColorHSLA(g_Config.m_ClLaserFreezeInnerColor);
				const ColorHSLA LaserDraggerOutlineColor = ColorHSLA(g_Config.m_ClLaserDraggerOutlineColor);
				const ColorHSLA LaserDraggerInnerColor = ColorHSLA(g_Config.m_ClLaserDraggerInnerColor);
				// ***** Laser Preview ***** //

				CUIRect LaserPreviewRect;
				PreviewCardContent.HSplitTop(LaserPreviewHeight, &LaserPreviewRect, &PreviewCardContent);
				PreviewCardContent.HSplitTop(2 * RowSpacing, nullptr, &PreviewCardContent);
				LaserPreviewRect.Draw(ColorRGBA(0.0f, 0.0f, 0.0f, 0.3f), IGraphics::CORNER_ALL, ui_token::radius::BASE);
				DoLaserPreview(&LaserPreviewRect, LaserRifleOutlineColor, LaserRifleInnerColor, LASERTYPE_RIFLE);

				PreviewCardContent.HSplitTop(LaserPreviewHeight, &LaserPreviewRect, &PreviewCardContent);
				PreviewCardContent.HSplitTop(2 * RowSpacing, nullptr, &PreviewCardContent);
				LaserPreviewRect.Draw(ColorRGBA(0.0f, 0.0f, 0.0f, 0.3f), IGraphics::CORNER_ALL, ui_token::radius::BASE);
				DoLaserPreview(&LaserPreviewRect, LaserShotgunOutlineColor, LaserShotgunInnerColor, LASERTYPE_SHOTGUN);

				PreviewCardContent.HSplitTop(LaserPreviewHeight, &LaserPreviewRect, &PreviewCardContent);
				PreviewCardContent.HSplitTop(2 * RowSpacing, nullptr, &PreviewCardContent);
				LaserPreviewRect.Draw(ColorRGBA(0.0f, 0.0f, 0.0f, 0.3f), IGraphics::CORNER_ALL, ui_token::radius::BASE);
				DoLaserPreview(&LaserPreviewRect, LaserDoorOutlineColor, LaserDoorInnerColor, LASERTYPE_DOOR);

				PreviewCardContent.HSplitTop(LaserPreviewHeight, &LaserPreviewRect, &PreviewCardContent);
				PreviewCardContent.HSplitTop(2 * RowSpacing, nullptr, &PreviewCardContent);
				LaserPreviewRect.Draw(ColorRGBA(0.0f, 0.0f, 0.0f, 0.3f), IGraphics::CORNER_ALL, ui_token::radius::BASE);
				DoLaserPreview(&LaserPreviewRect, LaserFreezeOutlineColor, LaserFreezeInnerColor, LASERTYPE_FREEZE);

				PreviewCardContent.HSplitTop(LaserPreviewHeight, &LaserPreviewRect, &PreviewCardContent);
				PreviewCardContent.HSplitTop(2 * RowSpacing, nullptr, &PreviewCardContent);
				LaserPreviewRect.Draw(ColorRGBA(0.0f, 0.0f, 0.0f, 0.3f), IGraphics::CORNER_ALL, ui_token::radius::BASE);
				DoLaserPreview(&LaserPreviewRect, LaserDraggerOutlineColor, LaserDraggerInnerColor, LASERTYPE_DRAGGER);
			});
		}
	};
	uint64_t AppearanceLayoutRevision = static_cast<uint64_t>(AppearanceTab & 0xff);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ NamePlatePreviewMeasureRevision;
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ExNameplateEffectAutoLod != 0);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(RenderOnly ? 1 : 0);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ClShowhudDDRace != 0);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ExRenderCursorSpec != 0);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ClShowFreezeBars != 0);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ClShowChat != 0);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ExChatLogAutoSave != 0);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ClChatOld != 0);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ClShowChatSystem != 0);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ClShowChatFriends != 0);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ExChatRelatedOnly != 0);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ClShowChatTeamMembersOnly != 0);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ExShowChatClient != 0);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ExChatLineSpacing);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ExChatShowIds);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ClMessageFriend);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ExChatHideSystemPrefix);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ExChatShowScrollbar);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ExChatScrollbarRight);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ClChatTeamColors);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ExChatSponsorBadges);
	if(AppearanceTab == APPEARANCE_TAB_CHAT)
		AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(Graphics()->ScreenHeight());
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(std::clamp(g_Config.m_ClChatFontSize, 0, 255));
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(std::clamp(g_Config.m_ClChatWidth, 0, 1023));
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(str_quickhash(Client()->PlayerName()));
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ ex_card_catalog::NameplateMeasureContentRevision();
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ClShowHookCollOwn != 0);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ClShowHookCollOther != 0);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ExRevertHookLine != 0);
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ExHookCollPressedCustom != 0);
	// 增强开关改变激光样式与脉冲行的可见高度。
	AppearanceLayoutRevision = AppearanceLayoutRevision * 1099511628211ULL ^ static_cast<uint64_t>(g_Config.m_ExLaserEnhanced != 0);
	if(pCards != nullptr)
	{
		BuildDefinitions(*pCards);
	}
	return AppearanceLayoutRevision;
}
