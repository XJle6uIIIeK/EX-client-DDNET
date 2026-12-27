#ifndef GAME_CLIENT_EXUI_CARDS_EXMEDIADIRECTORYSETTINGS_H
#define GAME_CLIENT_EXUI_CARDS_EXMEDIADIRECTORYSETTINGS_H

class CMenus;
class CSettingsContentLayoutFlow;
struct IUiContext;
struct SSettingsContentMetrics;

namespace ex_media_directory
{
	// 迁移任务可能跨帧运行；每帧进入目录设置组时先收取确认弹窗和任务结果。
	void Poll(CMenus *pMenus);
	void Render(CMenus *pMenus, CSettingsContentLayoutFlow &Flow, const SSettingsContentMetrics &Metrics, const IUiContext &Ctx);
} // namespace ex_media_directory

#endif
