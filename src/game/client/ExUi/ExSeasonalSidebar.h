#ifndef GAME_CLIENT_EXUI_EXSEASONALSIDEBAR_H
#define GAME_CLIENT_EXUI_EXSEASONALSIDEBAR_H

#include <game/client/components/exclient/ex_sidebar_holiday.h>

#include <cstdint>
#include <limits>

class CUi;
class IGraphics;
class CUIRect;

class CExSeasonalSidebar
{
	int64_t m_LastMinute = std::numeric_limits<int64_t>::min();
	EExSidebarHoliday m_Holiday = EExSidebarHoliday::NONE;

public:
	void Render(CUi *pUi, IGraphics *pGraphics, const CUIRect &Rect, double TimeSec);
};

#endif
