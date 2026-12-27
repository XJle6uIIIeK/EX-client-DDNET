#ifndef GAME_CLIENT_EXUI_EXIMEAPPEARANCE_H
#define GAME_CLIENT_EXUI_EXIMEAPPEARANCE_H

#include "ExColorGradient.h"
#include "ExTheme.h"

#include <engine/shared/config.h>

struct SExImeAppearance
{
	SExColorGradient m_Background;
	float m_BackgroundOpacity = 1.0f;
	SExColorGradient m_Text;
	SExColorGradient m_SelectedText;
	SExColorGradient m_Selection;
	ex_theme::SImeTheme m_Theme;
};

inline SExImeAppearance ExImeAppearance(const CConfig &Config)
{
	SExImeAppearance Result;
	Result.m_Theme = ex_theme::ImeTheme(true);
	Result.m_BackgroundOpacity = std::clamp(Config.m_ExImeOpacity, 0, 100) / 100.0f;
	Result.m_Background = SExColorGradient::FromConfig(Config.m_ExImeBgGradient,
		color_cast<ColorRGBA>(ColorHSLA(Config.m_ExImeBgColor)).WithAlpha(Result.m_BackgroundOpacity),
		Config.m_ExImeBgGradientType, Config.m_ExImeBgGradientAngle, Config.m_ExImeBgGradientCenterX, Config.m_ExImeBgGradientCenterY, Config.m_ExImeBgGradientRange, Config.m_ExImeBgGradientReverse != 0);
	Result.m_Text = SExColorGradient::FromConfig(Config.m_ExImeTextGradient, color_cast<ColorRGBA>(ColorHSLA(Config.m_ExImeTextColor, true)),
		Config.m_ExImeTextGradientType, Config.m_ExImeTextGradientAngle, Config.m_ExImeTextGradientCenterX, Config.m_ExImeTextGradientCenterY, Config.m_ExImeTextGradientRange, Config.m_ExImeTextGradientReverse != 0);
	Result.m_SelectedText = SExColorGradient::FromConfig(Config.m_ExImeSelectedTextGradient, color_cast<ColorRGBA>(ColorHSLA(Config.m_ExImeSelectedTextColor, true)),
		Config.m_ExImeSelectedTextGradientType, Config.m_ExImeSelectedTextGradientAngle, Config.m_ExImeSelectedTextGradientCenterX, Config.m_ExImeSelectedTextGradientCenterY, Config.m_ExImeSelectedTextGradientRange, Config.m_ExImeSelectedTextGradientReverse != 0);
	Result.m_Selection = SExColorGradient::FromConfig(Config.m_ExImeSelectedGradient, color_cast<ColorRGBA>(ColorHSLA(Config.m_ExImeSelectedColor, true)),
		Config.m_ExImeSelectedGradientType, Config.m_ExImeSelectedGradientAngle, Config.m_ExImeSelectedGradientCenterX, Config.m_ExImeSelectedGradientCenterY, Config.m_ExImeSelectedGradientRange, Config.m_ExImeSelectedGradientReverse != 0);
	Result.m_Theme.m_Text = Result.m_Text.m_aColors[0];
	Result.m_Theme.m_TextMuted = Result.m_Theme.m_Text;
	Result.m_Theme.m_TextMuted.a *= 0.62f;
	Result.m_Theme.m_TextSelected = Result.m_SelectedText.m_aColors[0];
	Result.m_Theme.m_SelectedBg = Result.m_Selection.m_aColors[0];
	const float Scale = std::clamp(Config.m_ExImeFontSize, 75, 200) / 100.0f;
	Result.m_Theme.m_FontCandidate *= Scale;
	Result.m_Theme.m_FontComposition *= Scale;
	return Result;
}

inline float ExImeAppearanceCardHeight(float LineHeight, float ButtonHeight, float Spacing)
{
	return 19.0f * std::max(LineHeight, ButtonHeight) + 16.0f * Spacing;
}

#endif
