#ifndef GAME_CLIENT_EXUI_EXBADGEGEOMETRY_H
#define GAME_CLIENT_EXUI_EXBADGEGEOMETRY_H

#include <engine/graphics.h>

#include <array>
#include <cstddef>
#include <vector>

class CUIRect;

enum class EExBadgeGeometry
{
	DEVELOPER,
	LOGO,
	MOON_LEFT,
	MOON_MIDDLE,
	MOON_RIGHT,
	SUN_LEFT,
	SUN_MIDDLE,
	SUN_RIGHT,
	DEVELOPER_LETTERING,
	QQ,
};

struct SExBadgeGeometryQuad
{
	IGraphics::CFreeformItem m_Quad;
	unsigned m_Color;
	float m_Alpha;
};

struct SExBadgeGeometryMesh
{
	const SExBadgeGeometryQuad *m_pQuads;
	size_t m_Count;
	vec2 m_Size;
};

SExBadgeGeometryMesh ExBadgeGeometryMesh(EExBadgeGeometry Kind);

struct SExBadgeClippedQuads
{
	std::array<IGraphics::CFreeformItem, 3> m_aQuads;
	int m_Count = 0;
};

SExBadgeClippedQuads ExClipBadgeGeometry(const IGraphics::CFreeformItem &Quad, float Right);
void ExDrawBadgeCapsuleGeometry(IGraphics *pGraphics, const CUIRect &Rect, ColorRGBA Background, ColorRGBA Border);

class CExBadgeGeometry
{
	struct SRange
	{
		int m_First;
		int m_Count;
		ColorRGBA m_Color;
	};

	EExBadgeGeometry m_Kind;
	mutable int m_Container = -1;
	mutable uint32_t m_GraphicsVersion = 0;
	mutable std::vector<SRange> m_vRanges;

public:
	explicit CExBadgeGeometry(EExBadgeGeometry Kind) :
		m_Kind(Kind) {}
	CExBadgeGeometry(const CExBadgeGeometry &) = delete;
	CExBadgeGeometry &operator=(const CExBadgeGeometry &) = delete;
	void Init(IGraphics *pGraphics) const;
	void Shutdown(IGraphics *pGraphics) const;
	bool Available() const { return m_Container >= 0; }
	void Render(IGraphics *pGraphics, const CUIRect &Rect, ColorRGBA Tint, float DesignClipWidth = -1.0f) const;
};

#endif
