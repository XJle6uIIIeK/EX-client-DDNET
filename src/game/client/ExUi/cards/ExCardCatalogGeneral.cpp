#include "ExCardCatalogInternal.h"
#include "ExMediaDirectorySettings.h"
#include "ExRecordingCardLayout.h"

#include <base/str.h>
#include <base/system.h>

#include <engine/client.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <game/client/ExUi/ExCardRegistry.h>
#include <game/client/ExUi/SettingsContentLayout.h>
#include <game/client/ExUi/SettingsPageLayout.h>
#include <game/client/ExUi/SettingsRowReveal.h>
#include <game/client/ExUi/UiButtons.h>
#include <game/client/ExUi/UiForms.h>
#include <game/client/ExUi/UiTokens.h>
#include <game/client/components/menu_background.h>
#include <game/client/components/menus.h>
#include <game/client/components/exclient/mobile_spectator_controls.h>
#include <game/client/components/exclient/screenshot_clipboard.h>
#include <game/client/gameclient.h>
#include <game/localization.h>

#include <algorithm>

namespace ex_card_catalog
{
	void ExCardRenderHook::RenderScreenshotWatermarkSettings(const SExCardBuildContext &Ctx, CUIRect Content, bool ShowEnable)
	{
		CMenus *pMenus = Ctx.m_pMenus;
		const auto &Metrics = Ctx.m_Metrics;
		CSettingsContentLayoutFlow Flow(Content);
		CUIRect Row;
		SLabelProperties LabelProps;
		LabelProps.m_DisallowNewline = true;
		LabelProps.m_StopAtEnd = true;
		LabelProps.m_MinimumFontSize = 6.0f;
		const float ParentGap = ui_token::settings::RowGap(Metrics.m_LineSpacing);
		if(ShowEnable)
		{
			if(Flow.Control("screenshot-watermark", Metrics.m_LineHeight, Row) &&
				pMenus->DoSettingsButton_CheckBox(CMenus::SETTINGS_GENERAL, -1, -1, &g_Config.m_ExScreenshotWatermark, "screenshot-watermark", Localize("Automatically add a watermark to screenshots"), g_Config.m_ExScreenshotWatermark, &Row, LabelProps, true, Metrics.m_BodySize))
				g_Config.m_ExScreenshotWatermark ^= 1;
		}
		// 从属行统一走公共显隐组件：关闭父项时平滑收起，下面的内容跟着让位。
		if(const auto WatermarkRows = SettingsDependentRows::Reveal("screenshot-watermark-details", pMenus, Flow, g_Config.m_ExScreenshotWatermark != 0))
		{
			const auto DoToggle = [&](int *pOption, const char *pId, const char *pText) {
				if(Flow.Control(pId, Metrics.m_LineHeight, Row, ui_token::settings::row::SUB.m_Spacing) &&
					pMenus->DoSettingsButton_CheckBox(CMenus::SETTINGS_GENERAL, -1, -1, pOption, pId, pText, *pOption, &Row, LabelProps, true, Metrics.m_BodySize))
					*pOption ^= 1;
			};
			DoToggle(&g_Config.m_ExScreenshotWatermarkTimestamp, "screenshot-watermark-timestamp", Localize("Show timestamp on screenshots"));
			DoToggle(&g_Config.m_ExScreenshotWatermarkMap, "screenshot-watermark-map", Localize("Show map name on screenshots"));
			if(Flow.Control("watermark-text", Metrics.m_LineHeight, Row, ui_token::settings::row::SUB.m_Spacing))
			{
				CUIRect LabelRect, FieldRect;
				SplitSettingsControlRow(Row, Metrics, &LabelRect, &FieldRect);
				pMenus->Ui()->DoLabel(&LabelRect, Localize("Custom watermark text"), Metrics.m_BodySize, TEXTALIGN_ML);
				static CLineInput s_WatermarkTextInput(g_Config.m_ExScreenshotWatermarkText, sizeof(g_Config.m_ExScreenshotWatermarkText));
				ui_widget::SInputFieldOptions InputOptions;
				InputOptions.m_pPlaceholder = Localize("E.g. @yourname");
				InputOptions.m_FontSize = Metrics.m_BodySize;
				InputOptions.m_Clearable = true;
				ui_widget::InputField(Ctx.m_UiContext, &s_WatermarkTextInput, FieldRect, InputOptions);
			}
			if(Flow.Control("watermark-position", Metrics.m_LineHeight, Row, ui_token::settings::row::SUB.m_Spacing))
			{
				CUIRect LabelRect, FieldRect;
				SplitSettingsControlRow(Row, Metrics, &LabelRect, &FieldRect);
				pMenus->Ui()->DoLabel(&LabelRect, Localize("Watermark position"), Metrics.m_BodySize, TEXTALIGN_ML);
				static CUi::SDropDownState s_PositionState;
				const char *apPositions[] = {Localize("Bottom left"), Localize("Bottom right"), Localize("Top left"), Localize("Top right")};
				const int Position = std::clamp(g_Config.m_ExScreenshotWatermarkPosition, 0, 3);
				const int NewPosition = pMenus->DoSettingsDropDown(&FieldRect, Position, apPositions, std::size(apPositions), s_PositionState, {}, &g_Config.m_ExScreenshotWatermarkPosition);
				if(NewPosition >= 0 && NewPosition < 4)
					g_Config.m_ExScreenshotWatermarkPosition = NewPosition;
			}
		}
		Flow.Space(ParentGap);
	}

	bool ExCardRenderHook::BuildGeneralCard(const SExCardBuildContext &Ctx, const char *pStableId, SSettingsCardDefinition &Out)
	{
		if(Ctx.m_pMenus == nullptr || pStableId == nullptr)
			return false;
		const auto *pDefault = ex_card_registry::FindByStableId(pStableId);
		if(pDefault == nullptr)
			return false;
		CMenus *pMenus = Ctx.m_pMenus;
		const IUiContext GeneralCardCtx = Ctx.m_UiContext;
		const SSettingsContentMetrics GeneralMetrics = Ctx.m_Metrics;
		const float BodySize = GeneralMetrics.m_BodySize;
		const SSettingsListCardGeometry GeneralLanguageGeometry = ResolveSettingsGeneralLanguageListGeometry((int)g_Localization.Languages().size(), GeneralMetrics);
		const SSettingsListCardGeometry GeneralThemeGeometry = ResolveSettingsGeneralThemeListGeometry((int)pMenus->GameClient()->m_MenuBackground.GetThemes().size(), GeneralMetrics);
		const float GeneralLanguageListHeight = GeneralLanguageGeometry.m_ContentHeight;
		const float GeneralThemeListHeight = GeneralThemeGeometry.m_ContentHeight;
		const auto DoNumericField = [pMenus, GeneralCardCtx, BodySize](const char *pTextId, const void *pId, int *pOption, const CUIRect &Rect, const char *pLabel, int Min, int Max, unsigned Flags, const char *pSuffix = "") {
			ui_widget::SNumericFieldOptions Options;
			Options.m_pLabel = pLabel;
			Options.m_pSuffix = pSuffix;
			Options.m_pScale = &CUi::ms_LinearScrollbarScale;
			Options.m_Flags = Flags;
			Options.m_FontSize = BodySize;
			Options.m_LabelAlign = TEXTALIGN_ML;
			Options.m_CommitPolicy = (Flags & CUi::SCROLLBAR_OPTION_DELAYUPDATE) != 0 ? ui_widget::EInputCommitPolicy::ON_RELEASE_OR_SUBMIT : ui_widget::EInputCommitPolicy::LIVE;
			if(pMenus->PrepareSettingsNumericFieldLabel(CMenus::SETTINGS_GENERAL, -1, -1, pTextId, Rect, pLabel, Flags, Options))
				return false;
			return ui_widget::NumericField(GeneralCardCtx, pMenus->GetSettingsNumericFieldState(pId), pId, pOption, Min, Max, Rect, Options);
		};

		Out = {};
		Out.m_Spec = {pDefault->m_pStableId, Localize(pDefault->m_pTitle), ex_card_registry::ResolveLocalizedDescription(*pDefault)};
		const auto UseDeclared = [&] {
			const auto Render = Out.m_Render;
			Out.m_RenderMeasured = [Render](CUIRect &Content) { Render(Content); };
			UseDeclaredModuleContent(Ctx, Out);
		};
		if(str_comp(pStableId, "deck:general-game") == 0)
		{
			Out.m_Render = [pMenus, GeneralMetrics](CUIRect Content) {
				CSettingsContentLayoutFlow Flow(Content);
				CUIRect Button;
				if(Flow.Control("general-dynamic-camera", GeneralMetrics.m_LineHeight, Button))
				{
					const bool IsDyncam = g_Config.m_ClDyncam || g_Config.m_ClMouseFollowfactor > 0;
					if(pMenus->DoSettingsButton_CheckBox(CMenus::SETTINGS_GENERAL, -1, &g_Config.m_ClDyncam, "general-dynamic-camera", Localize("Dynamic Camera"), IsDyncam, &Button))
					{
						g_Config.m_ClDyncam = IsDyncam ? 0 : 1;
						if(IsDyncam)
							g_Config.m_ClMouseFollowfactor = 0;
					}
				}
				if(const auto SmoothDynamicCameraRevealScope = SettingsDependentRows::Reveal("smooth-dynamic-camera", pMenus, Flow, g_Config.m_ClDyncam || g_Config.m_ClMouseFollowfactor > 0))
				{
					if(Flow.Control("general-smooth-dynamic-camera", GeneralMetrics.m_LineHeight, Button, ui_token::settings::RowGap(GeneralMetrics.m_LineSpacing)) && pMenus->DoSettingsButton_CheckBox(CMenus::SETTINGS_GENERAL, -1, &g_Config.m_ClDyncamSmoothness, "general-smooth-dynamic-camera", Localize("Smooth Dynamic Camera"), g_Config.m_ClDyncamSmoothness, &Button))
					{
						if(g_Config.m_ClDyncamSmoothness)
							g_Config.m_ClDyncamSmoothness = 0;
						else
						{
							g_Config.m_ClDyncamSmoothness = 50;
							g_Config.m_ClDyncamStabilizing = 50;
						}
					}
				}
				if(Flow.Control("general-switch-weapon-pickup", GeneralMetrics.m_LineHeight, Button, ui_token::settings::RowGap(GeneralMetrics.m_LineSpacing)) && pMenus->DoSettingsButton_CheckBox(CMenus::SETTINGS_GENERAL, -1, &g_Config.m_ClAutoswitchWeapons, "general-switch-weapon-pickup", Localize("Switch weapon on pickup"), g_Config.m_ClAutoswitchWeapons, &Button))
					g_Config.m_ClAutoswitchWeapons ^= 1;
				if(Flow.Control("general-switch-weapon-out-of-ammo", GeneralMetrics.m_LineHeight, Button, ui_token::settings::RowGap(GeneralMetrics.m_LineSpacing)) && pMenus->DoSettingsButton_CheckBox(CMenus::SETTINGS_GENERAL, -1, &g_Config.m_ClAutoswitchWeaponsOutOfAmmo, "general-switch-weapon-out-of-ammo", Localize("Switch weapon when out of ammo"), g_Config.m_ClAutoswitchWeaponsOutOfAmmo, &Button))
					g_Config.m_ClAutoswitchWeaponsOutOfAmmo ^= 1;
			};
			UseDeclared();
			return true;
		}
		if(str_comp(pStableId, "deck:general-language") == 0)
		{
			Out.m_Render = [pMenus, GeneralMetrics, GeneralLanguageListHeight](CUIRect Content) {
				CSettingsContentLayoutFlow Flow(Content);
				CUIRect List;
				if(Flow.Control("general-language-list", GeneralLanguageListHeight, List))
				{
					pMenus->PrepareLanguagePageCache(List.w, false, &GeneralMetrics);
					pMenus->RenderLanguageSelection(List, &GeneralMetrics);
				}
			};

			UseDeclared();
			return true;
		}
		if(str_comp(pStableId, "deck:general-client") == 0)
		{
			Out.m_Render = [pMenus, GeneralMetrics, GeneralThemeListHeight](CUIRect Content) {
				CSettingsContentLayoutFlow Flow(Content);
				CUIRect Button;
				if(Flow.Control("general-skip-main-menu", GeneralMetrics.m_LineHeight, Button))
				{
					if(pMenus->DoSettingsButton_CheckBox(CMenus::SETTINGS_GENERAL, -1, &g_Config.m_ClSkipStartMenu, "general-skip-main-menu", Localize("Skip the main menu"), g_Config.m_ClSkipStartMenu, &Button))
						g_Config.m_ClSkipStartMenu ^= 1;
				}
				CUIRect ThemeList;
				if(Flow.Control("general-theme-list", GeneralThemeListHeight, ThemeList, ui_token::settings::SectionGap(GeneralMetrics.m_LineSpacing)))
					pMenus->RenderThemeSelection(ThemeList, &GeneralMetrics);
				pMenus->RenderExSteamSettings(Flow, GeneralMetrics);
			};

			UseDeclared();
			return true;
		}
		if(str_comp(pStableId, "deck:general-recording") == 0)
		{
			Out.m_Render = [pMenus, DoNumericField, GeneralMetrics, GeneralCardCtx](CUIRect Content) {
				CSettingsContentLayoutFlow Flow(Content);
				CUIRect Button;
				// 迁移任务跨帧运行；轮询放在折叠判定之前，收起区块也能收取结果。
				// 测量/后台绘制只回放布局，不能在这里消费“使用此文件夹”请求，
				// 否则确认弹窗会在 RenderOnly 帧被丢弃，表现为路径和文件都没变化。
				if(!pMenus->Ui()->RenderOnly())
					ex_media_directory::Poll(pMenus);
				const float RowGap = ui_token::settings::RowGap(GeneralMetrics.m_LineSpacing);
				const auto DrawToggle = [&](int *pEnabled, const char *pId, const char *pText, const CUIRect &Row) {
					if(pMenus->DoSettingsButton_CheckBox(CMenus::SETTINGS_GENERAL, -1, -1, pEnabled, pId, pText, *pEnabled, &Row))
						*pEnabled ^= 1;
				};
				const auto DoToggle = [&](int *pEnabled, const char *pId, const char *pText, float LeadingGap) {
					if(Flow.Control(pId, GeneralMetrics.m_LineHeight, Button, LeadingGap))
						DrawToggle(pEnabled, pId, pText, Button);
				};
				ex_recording_card::RenderRetentionRows(Flow, GeneralMetrics, g_Config, DrawToggle, [&](int *pMax, const char *pId, const char *pText, const CUIRect &Row) { DoNumericField(pId, pMax, pMax, Row, pText, 1, 1000, CUi::SCROLLBAR_OPTION_INFINITE); }, [&](const char *pId, bool Enabled) { return SettingsDependentRows::Reveal(pId, pMenus, Flow, Enabled); }, [&] {
						if(const auto AutoDemoRows = SettingsDependentRows::Reveal("auto-demo", pMenus, Flow, g_Config.m_ClAutoDemoRecord != 0))
						{
							if(Flow.Control("general-auto-demo-on-connect", GeneralMetrics.m_LineHeight, Button, ui_token::settings::row::SUB.m_Spacing) &&
								pMenus->DoSettingsButton_CheckBox(CMenus::SETTINGS_GENERAL, -1, -1, &g_Config.m_ClAutoDemoOnConnect, "general-auto-demo-on-connect", Localize("Start recording only on connect"), g_Config.m_ClAutoDemoOnConnect, &Button))
								g_Config.m_ClAutoDemoOnConnect ^= 1;
						}
						DoToggle(&g_Config.m_ClAutoRaceRecord, "general-auto-race-record", Localize("Save the best demo of each race"), RowGap); });
				if(ex_screenshot_clipboard::Supported())
				{
					DoToggle(&g_Config.m_ExScreenshotClipboard, "general-screenshot-clipboard", Localize("Automatically copy manual screenshots to clipboard"), RowGap);
				}
				DoToggle(&g_Config.m_ExScreenshotWatermark, "screenshot-watermark", Localize("Automatically add a watermark to screenshots"), RowGap);
				Flow.Space(RowGap);
				// 姿势截图的像素预算只影响「渲染 .poses」那一次抓帧，属于出图参数，
				// 已放到合影渲染弹窗（输出格式 / 分辨率倍数 / 锐化 同一组），这里不再常驻一行。
				if(ex_mobile_spectator::PlatformSupported())
				{
					CUIRect MediaRow;
					if(Flow.Control("general-mobile-media", GeneralMetrics.m_ButtonHeight, MediaRow))
					{
						CUIRect Demos, Videos;
						MediaRow.VSplitMid(&Demos, &Videos, GeneralMetrics.m_LineSpacing);
						static CButtonContainer s_Demos, s_Videos;
						if(pMenus->DoSettingsButton_Menu(CMenus::SETTINGS_GENERAL, -1, -1, &s_Demos, "general-mobile-demos", Localize("Demos directory"), 0, &Demos, GeneralMetrics))
							pMenus->GameClient()->m_ExMobileSpectator.ShowMediaFiles(false);
						if(pMenus->DoSettingsButton_Menu(CMenus::SETTINGS_GENERAL, -1, -1, &s_Videos, "general-mobile-videos", Localize("Videos directory"), 0, &Videos, GeneralMetrics))
							pMenus->GameClient()->m_ExMobileSpectator.ShowMediaFiles(true);
					}
					Flow.Space(GeneralMetrics.m_SectionGap);
				}
				ex_recording_card::RenderPersonalization(pMenus->Ui(), Flow, [&](float *pReveal) { return PersonalizationReveal(pMenus, Content, "deck:general-recording", GeneralMetrics, pReveal); }, [&] {
						ex_media_directory::Render(pMenus, Flow, GeneralMetrics, GeneralCardCtx);
						if(ex_mobile_spectator::PlatformSupported())
						{
							CUIRect MediaRow;
							if(Flow.Control("general-mobile-media", GeneralMetrics.m_ButtonHeight, MediaRow))
							{
								// 手机上的文件位置交给系统文件管理器；导出的文件统一在「下载/ExClient」。
								static CButtonContainer s_Downloads;
								if(pMenus->DoSettingsButton_Menu(CMenus::SETTINGS_GENERAL, -1, -1, &s_Downloads, "general-mobile-downloads", Localize("Open downloads folder"), 0, &MediaRow, GeneralMetrics))
									pMenus->GameClient()->m_ExMobileSpectator.ShowMediaFiles(false);
							}
							Flow.Space(GeneralMetrics.m_SectionGap);
						}
						SExCardBuildContext WatermarkCtx;
						WatermarkCtx.m_pMenus = pMenus;
						WatermarkCtx.m_UiContext = GeneralCardCtx;
						WatermarkCtx.m_Metrics = GeneralMetrics;
						RenderScreenshotWatermarkSettings(WatermarkCtx, Content, false); });
			};

			UseDeclared();
			return true;
		}
		if(str_comp(pStableId, "deck:tclient-info-files") == 0)
		{
			return BuildConfigFilesCard(Ctx, Out);
		}
		return false;
	}
} // namespace ex_card_catalog
