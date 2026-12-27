#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_EX_REALTIME_SERVICE_DATA_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_EX_REALTIME_SERVICE_DATA_H

#include "ex_json_fields.h"
#include "ex_realtime.h"
#include "exclient_utils.h"

enum class EExRealtimePlaytimeAction
{
	NONE,
	START,
	STOP,
};

// 文本借用 Message 的 payload，调用者须在 Message 释放前完成读取或复制。
struct SExRealtimeServiceDataView
{
	bool m_HasServerTime = false;
	int64_t m_ServerTime = 0;
	bool m_HasPlaytimeSeconds = false;
	int64_t m_PlaytimeSeconds = 0;
	bool m_HasSessionStart = false;
	int64_t m_SessionStart = 0;
	EExRealtimePlaytimeAction m_PlaytimeAction = EExRealtimePlaytimeAction::NONE;
	const char *m_pTitle = "";
	const char *m_pBoundName = "";
	const char *m_pStyle = "";
	bool m_TitleAuthenticated = false;
	bool m_TitleProfileAccepted = false;
	EExSponsorChatStyle m_ChatStyle = EExSponsorChatStyle::NONE;
	bool m_ChatStyleSupported = false;
	SExTitleAppearance m_Appearance;
	bool m_AppearanceSupported = false;
	bool m_ExtendedAppearanceSupported = false;
	bool m_TextStyleSupported = false;
	bool m_TitleAddressLimitReached = false;
};

inline SExRealtimeServiceDataView ReadExRealtimeServiceData(const SExRealtimeMessage &Message)
{
	SExRealtimeServiceDataView Data;
	const json_value *pPayload = Message.m_pPayload.get();
	if(!pPayload)
		return Data;
	const auto Text = [pPayload](const char *pName) {
		const json_value *pValue = ex_json::Field(pPayload, pName);
		return ex_json::Text(pValue) ? pValue->u.string.ptr : "";
	};
	if(Message.m_Event == EExRealtimeEvent::TIME || Message.m_Event == EExRealtimeEvent::PLAYTIME)
	{
		Data.m_HasServerTime = ex_json::NonNegativeInt64(ex_json::Field(pPayload, "ts"), Data.m_ServerTime) && Data.m_ServerTime > 0;
	}
	if(Message.m_Event == EExRealtimeEvent::PLAYTIME)
	{
		Data.m_HasPlaytimeSeconds = ex_json::NonNegativeInt64(ex_json::Field(pPayload, "total_seconds"), Data.m_PlaytimeSeconds);
		Data.m_HasSessionStart = ex_json::NonNegativeInt64(ex_json::Field(pPayload, "last_start_at"), Data.m_SessionStart) && Data.m_SessionStart > 0;
		const char *pAction = Text("action");
		if(str_comp(pAction, "start") == 0)
			Data.m_PlaytimeAction = EExRealtimePlaytimeAction::START;
		else if(str_comp(pAction, "stop") == 0)
			Data.m_PlaytimeAction = EExRealtimePlaytimeAction::STOP;
	}
	if(Message.m_Event == EExRealtimeEvent::TITLE_PROFILE)
	{
		const json_value *pTitle = ex_json::Field(pPayload, "title");
		const bool HasTitle = ex_json::Text(pTitle);
		Data.m_pTitle = HasTitle ? pTitle->u.string.ptr : "";
		Data.m_pBoundName = Text("bound_name");
		Data.m_pStyle = Text("style");
		const json_value *pStatus = ex_json::Field(pPayload, "status");
		Data.m_TitleAuthenticated = pStatus->type == json_integer && pStatus->u.integer == 200 && HasTitle && IsValidExTitle(Data.m_pTitle);
		Data.m_TitleProfileAccepted = Data.m_TitleAuthenticated || (pStatus->type == json_integer && pStatus->u.integer == 401);
		const json_value *pChatStyle = ex_json::Field(pPayload, "chat_style");
		Data.m_ChatStyleSupported = ex_json::Text(pChatStyle);
		Data.m_ChatStyle = ExSponsorChatStyleFromId(Data.m_ChatStyleSupported ? pChatStyle->u.string.ptr : "");
		Data.m_AppearanceSupported = ParseExTitleAppearance(ex_json::Field(pPayload, "appearance"), Data.m_Appearance, &Data.m_TextStyleSupported, &Data.m_ExtendedAppearanceSupported);
	}
	if(Message.m_Event == EExRealtimeEvent::TITLE_STATUS)
	{
		const json_value *pStatus = ex_json::Field(pPayload, "status");
		Data.m_TitleAddressLimitReached = pStatus->type == json_integer && pStatus->u.integer == 409;
	}
	return Data;
}

#endif
