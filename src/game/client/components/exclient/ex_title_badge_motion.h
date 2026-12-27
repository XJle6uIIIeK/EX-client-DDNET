#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_EX_TITLE_BADGE_MOTION_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_EX_TITLE_BADGE_MOTION_H

#include "ex_title_appearance.h"

#include <cstdint>

class IGraphics;
class CUIRect;

inline constexpr double EX_TITLE_SWEEP_CYCLE_SEC = 240.0;
inline constexpr double EX_TITLE_SWEEP_DURATION_SEC = 0.78;

struct SExTitleSweepSchedule
{
	std::array<double, 94> m_aStarts{};
	size_t m_Count = 0;
};

SExTitleSweepSchedule ExTitleSweepSchedule(uint32_t Seed);
double ExTitleSweepProgress(double TimeSec, uint32_t Seed);
void ExDrawTitleBadgeSurface(IGraphics *pGraphics, const CUIRect &Rect, const SExTitleAppearance &Appearance, float Alpha, double TimeSec);
void ExDrawTitleBadgeSweep(IGraphics *pGraphics, const CUIRect &Rect, const SExTitleAppearance &Appearance, float Alpha, double TimeSec, uint32_t Seed);

#endif
