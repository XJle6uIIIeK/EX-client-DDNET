#include "notifications.h"

#include <base/detect.h>
#include <base/log.h>

#if defined(CONF_FAMILY_WINDOWS)
#include <engine/image.h>
#include <SDL3/SDL.h>
#include <windows.h>
#include <shellapi.h>
#include <string>

namespace
{
	NOTIFYICONDATAW s_Icon{};

	template<size_t N>
	void CopyNotificationString(wchar_t (&aOut)[N], const char *pUtf8)
	{
		const int Length = MultiByteToWideChar(CP_UTF8, 0, pUtf8, -1, nullptr, 0);
		std::wstring Wide(Length, L' ');
		MultiByteToWideChar(CP_UTF8, 0, pUtf8, -1, Wide.data(), Length);
		Wide.copy(aOut, N - 1);
		aOut[N - 1] = 0;
		if(IS_HIGH_SURROGATE(aOut[N - 2]))
			aOut[N - 2] = 0;
	}
}

static void ShowWindowsNotification(const char *pTitle, const char *pMessage, HICON Tee)
{
	int Count = 0;
	SDL_Window **ppWindows = SDL_GetWindows(&Count);
	const auto Window = Count > 0 ? static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(ppWindows[0]), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr)) : nullptr;
	SDL_free(ppWindows);
	if(!Window)
		return;
	if(s_Icon.hWnd && s_Icon.hWnd != Window)
		Shell_NotifyIconW(NIM_DELETE, &s_Icon);
	s_Icon = {};
	s_Icon.cbSize = sizeof(s_Icon);
	s_Icon.hWnd = Window;
	s_Icon.uID = 1;
	s_Icon.uFlags = NIF_INFO | NIF_ICON | NIF_TIP;
	s_Icon.hIcon = reinterpret_cast<HICON>(GetClassLongPtrW(Window, GCLP_HICON));
	if(!s_Icon.hIcon)
		s_Icon.hIcon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
	s_Icon.dwInfoFlags = NIIF_INFO;
#ifdef NIIF_RESPECT_QUIET_TIME
	s_Icon.dwInfoFlags |= NIIF_RESPECT_QUIET_TIME;
#endif
	if(Tee)
	{
		s_Icon.dwInfoFlags = NIIF_USER;
		s_Icon.hIcon = Tee;
	}
	CopyNotificationString(s_Icon.szTip, "EXclient");
	CopyNotificationString(s_Icon.szInfoTitle, pTitle);
	CopyNotificationString(s_Icon.szInfo, pMessage);
	if(Shell_NotifyIconW(NIM_MODIFY, &s_Icon) || Shell_NotifyIconW(NIM_ADD, &s_Icon))
		log_info("notifications", "Windows accepted notification (%s)", Tee ? "tee" : "application");
	else
		log_warn("notifications", "Windows rejected notification");
}

void NotifyWithTee(const char *pTitle, const char *pMessage, const CImageInfo &Image)
{
	constexpr int Size = 48;
	if(Image.m_Width < 8 || Image.m_Height < 4 || Image.m_Width != Image.m_Height * 2 || Image.m_Format != CImageInfo::FORMAT_RGBA)
		return ShowWindowsNotification(pTitle, pMessage, nullptr);

	// Standard 0.6 atlas (8x4). Compose the outline, body and both eyes.
	DWORD aPixels[Size * Size]{};
	const auto Layer = [&](int Col, int Row, int Cells, int X, int Y, int Width, bool Flip) {
		for(int y = 0; y < Width; ++y)
			for(int x = 0; x < Width; ++x)
			{
				const auto C = Image.PixelColor((Col * Width + (Flip ? Width - 1 - x : x) * Cells) * Image.m_Width / (8 * Width),
					(Row * Width + y * Cells) * Image.m_Height / (4 * Width));
				if(C.a > 0.4f)
					aPixels[(Y + y) * Size + X + x] = 0xff000000u | (DWORD(C.r * 255) << 16) | (DWORD(C.g * 255) << 8) | DWORD(C.b * 255);
			}
	};
	Layer(3, 0, 3, 0, 0, Size, false);
	Layer(0, 0, 3, 0, 0, Size, false);
	Layer(2, 3, 1, 17, 13, 12, false);
	Layer(2, 3, 1, 28, 13, 12, true);
	BYTE aMask[Size * Size / 8]{};
	for(int i = 0; i < Size * Size; ++i)
		if(!aPixels[i])
			aMask[i / 8] |= 0x80 >> (i % 8);
	HICON Icon = CreateIcon(GetModuleHandleW(nullptr), Size, Size, 1, 32, aMask, reinterpret_cast<const BYTE *>(aPixels));
	ShowWindowsNotification(pTitle, pMessage, Icon);
	if(Icon)
		DestroyIcon(Icon);
}
#elif defined(CONF_PLATFORM_MACOS)
// Code is in src/macos/notification.mm.
void NotificationsNotifyMacOsInternal(const char *pTitle, const char *pMessage);
#elif defined(CONF_FAMILY_UNIX) && !defined(CONF_PLATFORM_ANDROID) && !defined(CONF_PLATFORM_HAIKU) && !defined(CONF_PLATFORM_EMSCRIPTEN) && !defined(CONF_PLATFORM_IOS) && !defined(CONF_PLATFORM_HARMONYOS)
#include <libnotify/notify.h>
#define NOTIFICATIONS_USE_LIBNOTIFY
#endif

void CNotifications::Init(const char *pAppname)
{
#if defined(NOTIFICATIONS_USE_LIBNOTIFY)
	notify_init(pAppname);
#endif
}

void CNotifications::Shutdown()
{
#if defined(NOTIFICATIONS_USE_LIBNOTIFY)
	notify_uninit();
#elif defined(CONF_FAMILY_WINDOWS)
	if(s_Icon.hWnd)
		Shell_NotifyIconW(NIM_DELETE, &s_Icon);
	s_Icon = {};
#endif
}

void CNotifications::Notify(const char *pTitle, const char *pMessage)
{
#if defined(CONF_PLATFORM_MACOS)
	NotificationsNotifyMacOsInternal(pTitle, pMessage);
#elif defined(CONF_FAMILY_WINDOWS)
	ShowWindowsNotification(pTitle, pMessage, nullptr);
#elif defined(NOTIFICATIONS_USE_LIBNOTIFY)
	// 官方 13102：正文按纯文本转义，玩家名里的尖括号等标记不会被 libnotify 当富文本解析
	gchar *pEscaped = g_markup_escape_text(pMessage, -1);
	NotifyNotification *pNotif = notify_notification_new(pTitle, pEscaped, "ddnet");
	if(pNotif)
	{
		notify_notification_show(pNotif, NULL);
		g_object_unref(G_OBJECT(pNotif));
	}
	g_free(pEscaped);
#endif
}

INotifications *CreateNotifications()
{
	return new CNotifications();
}
