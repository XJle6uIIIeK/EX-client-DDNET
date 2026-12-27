#ifndef GAME_CLIENT_EXUI_EXALERT_H
#define GAME_CLIENT_EXUI_EXALERT_H

#include "UiContext.h"

#include <game/client/ui.h>

// 新版 ExUI 的通知弹窗：单按钮、无确认语义。
// 需要用户决策（确认/取消）时用 ExPopconfirm 或 CUi::ShowPopupConfirm，不要复用 Alert。
struct SExAlertContext : public SPopupMenuId
{
	IUiContext m_Ctx;
	char m_aTitle[128] = "";
	char m_aMessage[512] = "";
	char m_aOk[64] = "";
	CButtonContainer m_OkButton;
	CButtonContainer m_CloseButton;
};

// 以当前界面上下文居中打开；Alert 之外的弹层保持打开。
void ExShowAlert(const IUiContext &Ctx, SExAlertContext *pContext, const char *pTitle, const char *pMessage, float Width = 430.0f, float Height = 210.0f);

#endif
