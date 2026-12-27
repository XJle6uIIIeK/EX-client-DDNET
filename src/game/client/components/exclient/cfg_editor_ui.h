#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_CFG_EDITOR_UI_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_CFG_EDITOR_UI_H

#include <engine/input.h>

class CGameClient;

namespace ex_cfg_editor_ui
{
	bool HandleInput(CGameClient &GameClient, const IInput::CEvent &Event);
}

#endif
