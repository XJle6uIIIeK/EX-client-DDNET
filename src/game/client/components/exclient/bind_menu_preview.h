#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_BIND_MENU_PREVIEW_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_BIND_MENU_PREVIEW_H

#include "bind_menu_layout.h"
#include "wheel_presets.h"

#include <string>

class CGameClient;
class CUi;

namespace ex_bind_menu_preview
{
	struct SOption
	{
		const char *m_pName = "";
		const char *m_pCommand = "";
		const ex_wheel_presets::SPreset *m_pPreset = nullptr;
		bool m_LegacyScript = false;
	};

	void RenderOption(CUi *pUi, CGameClient *pGameClient, const CUIRect &Rect, ex_bind_menu::EMenu Menu,
		const SOption &Option, float UiScale, float Alpha, bool Hovered = false);
	void Render(CUi *pUi, CGameClient *pGameClient, const SLayout &Layout, ex_bind_menu::EMenu Menu,
		const SOption *pOptions, int OptionCount, int Hovered, int Scroll, float UiScale, float Alpha,
		const char *pTitle = nullptr, float ScaleReveal = -1.0f);
	std::string BuildHoverText(ex_bind_menu::EMenu Menu, const SOption &Option, const ex_wheel_presets::SPreset *pPreset);
} // namespace ex_bind_menu_preview

#endif
