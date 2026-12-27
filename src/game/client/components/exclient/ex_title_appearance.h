#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_EX_TITLE_APPEARANCE_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_EX_TITLE_APPEARANCE_H

#include <base/color.h>
#include <base/vmath.h>

#include <algorithm>
#include <array>
#include <cmath>

inline constexpr int EX_TITLE_MAX_CODEPOINTS = 8;
inline constexpr int EX_TITLE_TEXT_SIZE = 4 * EX_TITLE_MAX_CODEPOINTS + 1;

enum class EExTitleBadgeStyle
{
	MOON,
	SUN,
	EARTH,
	MORNING_STAR,
	BLACK_HOLE,
};

enum class EExTitleBackdropShape
{
	PILL,
	AURA,
	HORIZON,
};

enum class EExTitleTextColorMode
{
	FOLLOW_GRADIENT,
	FOLLOW_SOLID,
	CLASSIC,
	CUSTOM,
};

struct SExTitleBadgeTheme
{
	const char *m_pId;
	unsigned m_Color;
	double m_Period;
	float m_DarkBias;
	float m_HueShift;
};

inline constexpr std::array<SExTitleBadgeTheme, 5> EX_TITLE_BADGE_THEMES = {{
	{"moon", 0xa879e8, 6.0, 0.00f, 0.045f},
	{"sun", 0xe5a032, 12.0, 0.01f, -0.040f},
	{"earth", 0x3fa0e8, 8.0, -0.01f, -0.050f},
	{"morning_star", 0xe8c86e, 4.0, 0.00f, 0.030f},
	{"black_hole", 0xe8722a, 6.0, -0.06f, -0.035f},
}};
inline constexpr std::array<const char *, 3> EX_TITLE_BACKDROP_IDS = {"pill", "aura", "horizon"};
inline constexpr std::array<const char *, 4> EX_TITLE_TEXT_COLOR_IDS = {"follow_gradient", "follow_solid", "classic", "custom"};

inline const SExTitleBadgeTheme &ExTitleBadgeTheme(EExTitleBadgeStyle Style)
{
	return EX_TITLE_BADGE_THEMES[static_cast<int>(Style)];
}

struct SExTitleAppearance
{
	EExTitleBadgeStyle m_Style = EExTitleBadgeStyle::MOON;
	unsigned m_Color = EX_TITLE_BADGE_THEMES[0].m_Color;
	int m_Opacity = 100;
	int m_TextStyle = 0;
	bool m_BackdropEnabled = true;
	EExTitleBackdropShape m_BackdropShape = EExTitleBackdropShape::PILL;
	bool m_ShowLogo = true;
	EExTitleTextColorMode m_TextColorMode = EExTitleTextColorMode::FOLLOW_GRADIENT;
	unsigned m_TextColor = 0xffffff;
	bool m_TextBrackets = true;
	bool m_TextShimmer = true;

	bool operator==(const SExTitleAppearance &Other) const = default;
};

inline const char *ExTitleBadgeStyleId(EExTitleBadgeStyle Style) { return ExTitleBadgeTheme(Style).m_pId; }
inline unsigned ExTitleBadgeDefaultColor(EExTitleBadgeStyle Style) { return ExTitleBadgeTheme(Style).m_Color; }

inline SExTitleAppearance ExLegacyTitleAppearance(SExTitleAppearance Appearance)
{
	if(Appearance.m_TextStyle > 0)
	{
		Appearance.m_BackdropEnabled = false;
		Appearance.m_TextColorMode = EExTitleTextColorMode::CLASSIC;
	}
	return Appearance;
}

inline bool ExTitleNeedsExtendedAppearance(const SExTitleAppearance &Appearance)
{
	const auto Legacy = ExLegacyTitleAppearance({Appearance.m_Style, Appearance.m_Color, Appearance.m_Opacity, Appearance.m_TextStyle});
	return Appearance != Legacy;
}

inline unsigned ExTitleThemeConfigColor(EExTitleBadgeStyle Style)
{
	return color_cast<ColorHSLA>(ColorRGBA(ExTitleBadgeDefaultColor(Style))).Pack(false);
}

inline unsigned ExTitleThemeConfigAfterStyleChange(EExTitleBadgeStyle Old, EExTitleBadgeStyle New, unsigned ConfigColor)
{
	return ConfigColor == ExTitleThemeConfigColor(Old) ? ExTitleThemeConfigColor(New) : ConfigColor;
}

inline unsigned ExTitleThemeRgb(EExTitleBadgeStyle Style, unsigned ConfigColor)
{
	return ConfigColor == ExTitleThemeConfigColor(Style) ? ExTitleBadgeDefaultColor(Style) :
							       color_cast<ColorRGBA>(ColorHSLA(ConfigColor)).Pack(false);
}

inline constexpr float EX_TITLE_BADGE_HEIGHT = 24.0f;
inline constexpr float EX_TITLE_BADGE_LABEL_FONT_SIZE = 16.0f;
inline constexpr float EX_TITLE_BADGE_STAGE_WIDTH = 27.5f;

inline float ExNameplateTitleHeight(float NameFontSize, int ScalePercent)
{
	return std::max(0.0f, NameFontSize) * 0.8f * std::clamp(ScalePercent, 50, 200) / 100.0f;
}

inline float ExTitleBadgeLabelFontSize(float Height)
{
	return std::max(0.0f, Height) * EX_TITLE_BADGE_LABEL_FONT_SIZE / EX_TITLE_BADGE_HEIGHT;
}

inline float ExTitleBadgeLeftPad(bool ShowLogo) { return ShowLogo ? 26.5f : 10.5f; }

inline vec2 ExTitleBadgeSize(float LabelWidth, float LabelFontSize, bool ShowLogo = true)
{
	const float Scale = std::max(0.0f, LabelFontSize) / EX_TITLE_BADGE_LABEL_FONT_SIZE;
	return vec2(std::max(66.0f * Scale, LabelWidth + (ExTitleBadgeLeftPad(ShowLogo) + EX_TITLE_BADGE_STAGE_WIDTH) * Scale), EX_TITLE_BADGE_HEIGHT * Scale);
}

inline float ExTitleOpacity(const SExTitleAppearance &Appearance, float Alpha)
{
	return std::clamp(Alpha, 0.0f, 1.0f) * std::clamp(Appearance.m_Opacity, 0, 100) / 100.0f;
}

struct SExTitleBadgePalette
{
	ColorRGBA m_BgDeep;
	ColorRGBA m_BgGlow;
	ColorRGBA m_NebulaDeep;
	ColorRGBA m_Border;
	ColorRGBA m_BorderBright;
	ColorRGBA m_Accent;
	ColorRGBA m_CoreBright;
	ColorRGBA m_TextOnBgStart;
	ColorRGBA m_TextOnBgEnd;
	ColorRGBA m_TextNoBgStart;
	ColorRGBA m_TextNoBgEnd;
};

inline SExTitleBadgePalette ExTitleBadgePalette(const SExTitleAppearance &Appearance, float Alpha = 1.0f)
{
	const auto &Theme = ExTitleBadgeTheme(Appearance.m_Style);
	const ColorHSLA Tint = color_cast<ColorHSLA>(ColorRGBA(Appearance.m_Color & 0xffffff));
	const bool Achromatic = Tint.s < 0.06f;
	const float Delta = Tint.l - 0.52f;
	const float Opacity = ExTitleOpacity(Appearance, Alpha);
	const float BgS = Achromatic ? 0.03f : std::clamp(Tint.s * 0.54f, 0.14f, 0.52f);
	const float BgL = std::clamp(0.115f + Theme.m_DarkBias + Delta * 0.06f, 0.045f, 0.18f);
	const float GlowLift = Appearance.m_Style == EExTitleBadgeStyle::BLACK_HOLE ? 0.055f : 0.075f;
	const auto Shade = [&](float HueShift, float Saturation, float Lightness) {
		const float Hue = Tint.h + Theme.m_HueShift * HueShift;
		return color_cast<ColorRGBA>(ColorHSLA(Hue - std::floor(Hue), Saturation, Lightness, Opacity));
	};
	return {
		Shade(0.0f, BgS, BgL),
		Shade(1.0f, std::clamp(BgS * 1.18f, 0.04f, 0.64f), std::clamp(BgL + GlowLift, 0.08f, 0.26f)),
		Shade(0.0f, Achromatic ? 0.04f : std::clamp(Tint.s * 0.78f, 0.24f, 0.76f), std::clamp(0.16f + Theme.m_DarkBias * 0.55f + Delta * 0.05f, 0.08f, 0.23f)),
		Shade(0.0f, Achromatic ? 0.05f : std::clamp(Tint.s * 0.72f, 0.20f, 0.74f), std::clamp(0.46f + Delta * 0.14f, 0.34f, 0.62f)),
		Shade(0.5f, Achromatic ? 0.05f : std::clamp(Tint.s * 0.88f, 0.24f, 0.88f), std::clamp(0.74f + Delta * 0.10f, 0.64f, 0.88f)),
		Shade(0.0f, Achromatic ? 0.04f : std::clamp(Tint.s * 0.94f, 0.28f, 0.94f), std::clamp(0.65f + Delta * 0.12f, 0.56f, 0.80f)),
		Shade(0.35f, Achromatic ? 0.02f : std::clamp(Tint.s * 0.55f, 0.10f, 0.60f), 0.92f),
		Shade(0.0f, Achromatic ? 0.02f : std::clamp(Tint.s * 0.36f, 0.08f, 0.42f), 0.95f),
		Shade(1.0f, Achromatic ? 0.04f : std::clamp(Tint.s * 0.78f, 0.22f, 0.82f), 0.79f),
		Shade(0.0f, Achromatic ? 0.04f : std::clamp(Tint.s * 0.72f, 0.16f, 0.78f), std::clamp(0.88f + Delta * 0.06f, 0.80f, 0.95f)),
		Shade(1.0f, Achromatic ? 0.05f : std::clamp(Tint.s * 0.96f, 0.32f, 0.96f), std::clamp(0.66f + Delta * 0.10f, 0.56f, 0.78f)),
	};
}

#endif
