// 请抬头享受阳光｜日子很好 我很我---------致咩子
#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_TEE_HUE_CYCLE_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_TEE_HUE_CYCLE_H

#include <base/color.h>

#include <game/client/render.h>

struct SExTeeHueCycleConfig
{
	bool m_Enabled = false;
	bool m_PlayerUsesCustomColors = false;
	bool m_TClientRainbowTees = false;
	int m_SpeedDegreesPerSecond = 0;
	double m_TimeSeconds = 0.0;
	int m_SixupIndex = 0;
};

struct SExLocalTeeHueCycleEligibility
{
	bool m_IsLocal = false;
	bool m_IsDummy = false;
	bool m_DummyEnabled = false;
	bool m_UseCustomColors = false;
	bool m_UseCustomColors7 = false;
};

bool ExShouldApplyLocalTeeHueCycle(const SExLocalTeeHueCycleEligibility &Eligibility);

float ExTeeHueCyclePhase(double TimeSeconds, int SpeedDegreesPerSecond);
ColorRGBA ExCycleTeeHueColor(ColorRGBA Color, float Phase);
bool ExShouldCycleTeeHue(const CTeeRenderInfo &Info, const SExTeeHueCycleConfig &Config);
bool ExApplyTeeHueCycle(CTeeRenderInfo &Info, const SExTeeHueCycleConfig &Config);

#endif
