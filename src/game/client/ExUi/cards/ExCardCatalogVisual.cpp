#include "ExCardCatalogInternal.h"

#include <engine/shared/config.h>

#include <game/client/ExUi/SettingsPageLayout.h>
#include <game/client/components/menus.h>
#include <game/client/gameclient.h>

#include <algorithm>
#include <cmath>

// 视觉分类卡片入口（9 张，含恢复的禅模式与卡锤高亮）：皮肤卡与卡锤卡委托独立模块，其他卡在此提供测量、输入和渲染。
// 页面（栖梦「视觉」页、搜索页）只声明"这一页有这些卡"。
namespace ex_card_catalog
{
	namespace
	{
		using ex_module::EExModuleId;

	} // namespace

	bool BuildVisualCard(const SExCardBuildContext &Ctx, const EExModuleId Id, SSettingsCardDefinition &Out)
	{
		CMenus *pMenus = Ctx.m_pMenus;
		const SSettingsContentMetrics Metrics = Ctx.m_Metrics;
		const float LineHeight = Metrics.m_LineHeight;
		const float BodySize = Metrics.m_BodySize;
		const float LineSpacing = Metrics.m_LineSpacing;
		const float LabelWidth = Ctx.m_LabelWidth;
		const bool ReadOnly = Ctx.m_ReadOnly;

		const auto Add = [&](const EExModuleId ModuleId, const char *pStableId, const char *pTitle, const char *pSubtitle, const FSettingsCardRenderMeasured &Render) {
			MakeModuleCard(
				Ctx,
				ModuleId,
				pStableId,
				pTitle,
				pSubtitle,
				Render,
				Out);
			UseDeclaredModuleContent(Ctx, Out);
		};

		switch(Id)
		{
		case EExModuleId::ChatBubble:
			Add(Id, "ex:chat_bubble", "Chat Bubble", "Show chat messages above players", [pMenus, LineHeight, BodySize, LineSpacing, LabelWidth, ReadOnly](CUIRect &Content) { ex_card_catalog::ExCardRenderHook::RenderExVisualChatBubbleContent(pMenus, Content, LineHeight, BodySize, LineSpacing, LabelWidth, ReadOnly); });
			return true;
		case EExModuleId::CameraView:
			Add(Id, "ex:camera_view", "Camera & FOV", "Adjust game camera and FOV settings", [pMenus, LineHeight, BodySize, LineSpacing, LabelWidth, ReadOnly](CUIRect &Content) { ex_card_catalog::ExCardRenderHook::RenderExVisualCameraViewContent(pMenus, Content, LineHeight, BodySize, LineSpacing, LabelWidth, ReadOnly); });
			return true;
		case EExModuleId::SpectatorMode:
			Add(Id, "ex:spectator_mode", "Spectate mode", "Smooth the mouse-driven camera in live and demo free spectating", [pMenus, LineHeight, BodySize, LineSpacing, LabelWidth, ReadOnly](CUIRect &Content) { ExCardRenderHook::RenderExVisualSpectatorModeContent(pMenus, Content, LineHeight, BodySize, LineSpacing, LabelWidth, ReadOnly); });
			return true;
		case EExModuleId::SkinAppearance:
			return BuildSkinCard(Ctx, Id, Out);
		case EExModuleId::WeaponAnimation:
			Add(Id, "ex:weapon_animation", "Weapon animation", "Play a slide-in rotation animation when switching weapons", [pMenus, LineHeight, BodySize, LineSpacing, LabelWidth, ReadOnly](CUIRect &Content) { ex_card_catalog::ExCardRenderHook::RenderExVisualWeaponAnimationContent(pMenus, Content, LineHeight, BodySize, LineSpacing, LabelWidth, LineSpacing, ReadOnly); });
			return true;
		case EExModuleId::Streamer:
			Add(Id, "ex:streamer", "Streamer Mode", "Protect names and skins while streaming", [pMenus, LineHeight, LineSpacing](CUIRect &Content) { ex_card_catalog::ExCardRenderHook::RenderExVisualStreamerContent(pMenus, Content, LineHeight, LineSpacing); });
			return true;
		case EExModuleId::FocusMode:
		{
			Add(Id, "ex:focus_mode", "Zen Mode", "Hide UI for focused gameplay", [pMenus, LineHeight, BodySize, LineSpacing, LabelWidth](CUIRect &Content) { ex_card_catalog::ExCardRenderHook::RenderExVisualFocusModeContent(pMenus, Content, LineHeight, BodySize, LineSpacing, LineSpacing, LabelWidth); });
			return true;
		}
		case EExModuleId::WaterHammerHighlight:
			return ExCardRenderHook::BuildWaterHammerCard(Ctx, Id, Out);
		case EExModuleId::AppearancePreset:
			return BuildAppearancePresetCard(Ctx, Out);
		default:
			return false;
		}
	}
} // namespace ex_card_catalog
