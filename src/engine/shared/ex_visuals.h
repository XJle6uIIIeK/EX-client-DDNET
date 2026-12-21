#ifndef ENGINE_SHARED_EX_VISUALS_H
#define ENGINE_SHARED_EX_VISUALS_H

#include <base/color.h>

struct SExVisualSettings
{
	int m_Flying = 0;
	int m_HideLine = 0;
	int m_Lift = 28;
	int m_Drag = 52;
	int m_Follow = 40;
	int m_Gradient = 0;
	unsigned m_EndColor = 0x9fffbb;
	int m_Speed = 35;
};
inline SExVisualSettings g_ExVisuals;

struct SGroupTextGradient
{
	ColorRGBA m_Start;
	unsigned m_End;
	int m_Speed;
	bool m_Enabled;
};
inline thread_local const SGroupTextGradient *g_pGroupTextGradient = nullptr;

inline thread_local bool g_ThemeLabel = false;

struct CThemeLabelScope
{
	bool m_Previous = g_ThemeLabel;
	explicit CThemeLabelScope(bool Enabled) { g_ThemeLabel = Enabled; }
	~CThemeLabelScope() { g_ThemeLabel = m_Previous; }
};

#endif
