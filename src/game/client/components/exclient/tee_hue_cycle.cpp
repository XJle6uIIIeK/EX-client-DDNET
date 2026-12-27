// 请抬头享受阳光｜日子很好 我很我---------致咩子
#include "tee_hue_cycle.h"

#include <generated/protocol7.h>

#include <algorithm>
#include <cmath>

namespace
{
	float ExWrapHue(float Hue)
	{
		const float Wrapped = std::fmod(Hue, 1.0f);
		return Wrapped < 0.0f ? Wrapped + 1.0f : Wrapped;
	}

	bool ExValidSixupIndex(int SixupIndex)
	{
		return SixupIndex >= 0 && SixupIndex < NUM_DUMMIES;
	}

	bool ExSixupUsesBodyOrFeetCustomColor(const CTeeRenderInfo &Info, int SixupIndex)
	{
		if(!ExValidSixupIndex(SixupIndex))
			return false;

		const CTeeRenderInfo::CSixup &Sixup = Info.m_aSixup[SixupIndex];
		return Sixup.m_aUseCustomColors[protocol7::SKINPART_BODY] || Sixup.m_aUseCustomColors[protocol7::SKINPART_FEET];
	}
} // namespace

bool ExShouldApplyLocalTeeHueCycle(const SExLocalTeeHueCycleEligibility &Eligibility)
{
	return Eligibility.m_IsLocal &&
	       (!Eligibility.m_IsDummy || Eligibility.m_DummyEnabled) &&
	       (Eligibility.m_UseCustomColors || Eligibility.m_UseCustomColors7);
}

float ExTeeHueCyclePhase(double TimeSeconds, int SpeedDegreesPerSecond)
{
	const int ClampedSpeed = std::clamp(SpeedDegreesPerSecond, 0, 360);
	if(ClampedSpeed == 0)
		return 0.0f;

	const double Cycles = TimeSeconds * ClampedSpeed / 360.0;
	const double Phase = std::fmod(Cycles, 1.0);
	return (float)(Phase < 0.0 ? Phase + 1.0 : Phase);
}

ColorRGBA ExCycleTeeHueColor(ColorRGBA Color, float Phase)
{
	ColorHSLA Hsla = color_cast<ColorHSLA>(Color);
	Hsla.h = ExWrapHue(Hsla.h + Phase);
	return color_cast<ColorRGBA>(Hsla);
}

bool ExShouldCycleTeeHue(const CTeeRenderInfo &Info, const SExTeeHueCycleConfig &Config)
{
	if(!Config.m_Enabled || !Config.m_PlayerUsesCustomColors || Config.m_TClientRainbowTees)
		return false;

	return Info.m_CustomColoredSkin || ExSixupUsesBodyOrFeetCustomColor(Info, Config.m_SixupIndex);
}

bool ExApplyTeeHueCycle(CTeeRenderInfo &Info, const SExTeeHueCycleConfig &Config)
{
	if(!ExShouldCycleTeeHue(Info, Config))
		return false;

	const float Phase = ExTeeHueCyclePhase(Config.m_TimeSeconds, Config.m_SpeedDegreesPerSecond);
	bool Applied = false;
	if(Info.m_CustomColoredSkin)
	{
		Info.m_ColorBody = ExCycleTeeHueColor(Info.m_ColorBody, Phase);
		Info.m_ColorFeet = ExCycleTeeHueColor(Info.m_ColorFeet, Phase);
		Applied = true;
	}

	if(ExValidSixupIndex(Config.m_SixupIndex))
	{
		CTeeRenderInfo::CSixup &Sixup = Info.m_aSixup[Config.m_SixupIndex];
		if(Sixup.m_aUseCustomColors[protocol7::SKINPART_BODY])
		{
			Sixup.m_aColors[protocol7::SKINPART_BODY] = ExCycleTeeHueColor(Sixup.m_aColors[protocol7::SKINPART_BODY], Phase);
			Applied = true;
		}
		if(Sixup.m_aUseCustomColors[protocol7::SKINPART_FEET])
		{
			Sixup.m_aColors[protocol7::SKINPART_FEET] = ExCycleTeeHueColor(Sixup.m_aColors[protocol7::SKINPART_FEET], Phase);
			Applied = true;
		}
	}

	return Applied;
}
