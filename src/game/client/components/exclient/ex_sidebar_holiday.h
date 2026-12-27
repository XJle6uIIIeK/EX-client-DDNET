#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_EX_SIDEBAR_HOLIDAY_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_EX_SIDEBAR_HOLIDAY_H

#include <base/vmath.h>

enum class EExSidebarHoliday
{
	NONE,
	SPRING_FESTIVAL,
	QINGMING,
	LABOUR_DAY,
	DRAGON_BOAT,
	MID_AUTUMN,
	NATIONAL_DAY,
	HALLOWEEN,
	CHRISTMAS,
};

EExSidebarHoliday ExSidebarHoliday(int Year, int Month, int Day);

struct SExSidebarHolidayParticle
{
	vec2 m_Position;
	float m_Size;
	float m_Alpha;
};

constexpr int EX_SIDEBAR_HOLIDAY_PARTICLES = 18;
SExSidebarHolidayParticle ExSidebarHolidayParticle(EExSidebarHoliday Holiday, int Index, double TimeSec);

#endif
