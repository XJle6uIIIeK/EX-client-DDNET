#ifndef ENGINE_NOTIFICATIONS_H
#define ENGINE_NOTIFICATIONS_H

#include "kernel.h"
#include <base/detect.h>

class INotifications : public IInterface
{
	MACRO_INTERFACE("notifications")
public:
	virtual void Init(const char *pAppname) = 0;
	void Shutdown() override = 0;
	virtual void Notify(const char *pTitle, const char *pMessage) = 0;
};

INotifications *CreateNotifications();
#if defined(CONF_FAMILY_WINDOWS)
void NotifyWithTee(const char *pTitle, const char *pMessage, const class CImageInfo &Image);
#endif

#endif // ENGINE_NOTIFICATIONS_H
