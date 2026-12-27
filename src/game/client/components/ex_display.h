#pragma once

#include <cstring>
#include <string>

namespace ExDisplay
{
	inline int ClassicVote = 0;
	inline int Wifi = 0;
	inline int PlayerBelow = 0;
	inline int Effect = 0, EffectOthers = 0, EffectRate = 75;
	inline unsigned aEffectColors[3] = {255, 0x92ffb0, 0xcaffb0};
	inline int StatusBar = 0, Height = 8, Labels = 1, Seconds = 0, Clock12 = 0;
	inline unsigned Background = 3221225472u, Foreground = 4278190335u;
	// TClient scheme letters, grouped left, middle and right as in "ac pf r".
	inline constexpr char Fields[] = "acvpdfzlr";
	inline constexpr const char *Names[] = {"Angle", "Position", "Velocity", "Ping", "Prediction", "FPS", "Zoom", "Local time", "Race time", "Space"};
	inline constexpr int MaxItems = 128;
	inline std::string Scheme = "ac_pf_r";

	inline void ApplyScheme(const char *pText)
	{
		std::string Result;
		for(; *pText && Result.size() < MaxItems; ++pText)
		{
			if(*pText == ' ' || *pText == '_')
				Result += '_';
			else if(std::strchr(Fields, *pText))
				Result += *pText;
		}
		Scheme = Result;
	}
}
