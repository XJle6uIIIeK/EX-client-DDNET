#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_MENUS_EXCLIENT_INTERNAL_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_MENUS_EXCLIENT_INTERNAL_H

#include <game/client/ExUi/cards/ExCardCatalog.h>

namespace ex_settings_menu
{
	// 原页和搜索页从卡片模块取得相同的编辑状态与布局版本。
	inline ex_card_catalog::SExFunctionCardLayoutState ResolveFunctionCardLayoutState(bool CrossServerFollowActive)
	{
		ex_card_catalog::SExFunctionCardLayoutState State;
		State.m_BlockWordsRevision = ex_card_catalog::BlockWordsLayoutRevision();
		ex_card_catalog::FillKeywordReplyLayoutState(State);
		State.m_CrossServerFollowActive = CrossServerFollowActive;
		return State;
	}

}

#endif
