#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_ISLAND_MESSAGES_ISLAND_MESSAGES_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_ISLAND_MESSAGES_ISLAND_MESSAGES_H

#include "qq_notifications.h"

#include <game/client/component.h>

class CExIslandMessages final : public CComponent
{
	ExIslandMessages::CSlot m_Slot;
	ExIslandMessages::CQqNotifications m_Qq;
	ExIslandMessages::SOptions Options() const;

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnUpdate() override;
	void OnNewSnapshot() override;
	void OnReset() override;
	void OnShutdown() override;

	static bool PrivateMode();
	static bool IsSaveCodeLine(const char *pText, bool ServerMessage);
	void Post(ExIslandMessages::EKind Kind, int Number = 0, const char *pDetail = "");
	const ExIslandMessages::SMessage &Current();
	ExIslandMessages::CQqNotifications &Qq() { return m_Qq; }
};

#endif
