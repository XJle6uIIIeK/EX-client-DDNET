#ifndef GAME_CLIENT_EXUI_EXIMERENDERSTATE_H
#define GAME_CLIENT_EXUI_EXIMERENDERSTATE_H

#include <base/color.h>

// 只借用当前绘制作用域内存活的接口；恢复接口仅赋值，不申请资源。
template<typename TGraphics, typename TTextRender>
class CExImeScreenState
{
	TGraphics &m_Graphics;
	TTextRender &m_TextRender;
	unsigned m_RenderFlags;
	float m_X0, m_Y0, m_X1, m_Y1;

public:
	CExImeScreenState(TGraphics &Graphics, TTextRender &TextRender) :
		m_Graphics(Graphics), m_TextRender(TextRender), m_RenderFlags(TextRender.GetRenderFlags())
	{
		m_Graphics.GetScreen(&m_X0, &m_Y0, &m_X1, &m_Y1);
	}

	~CExImeScreenState()
	{
		m_TextRender.SetRenderFlags(m_RenderFlags);
		m_Graphics.MapScreen(m_X0, m_Y0, m_X1, m_Y1);
	}

	CExImeScreenState(const CExImeScreenState &) = delete;
	CExImeScreenState &operator=(const CExImeScreenState &) = delete;
};

// 颜色单独在文字绘制前捕获，测量/显隐提前退出不额外调用颜色 setter。
template<typename TTextRender>
class CExImeTextColorState
{
	TTextRender &m_TextRender;
	ColorRGBA m_TextColor;
	ColorRGBA m_OutlineColor;

public:
	explicit CExImeTextColorState(TTextRender &TextRender) :
		m_TextRender(TextRender), m_TextColor(TextRender.GetTextColor()), m_OutlineColor(TextRender.GetTextOutlineColor())
	{
	}

	~CExImeTextColorState()
	{
		m_TextRender.TextColor(m_TextColor);
		m_TextRender.TextOutlineColor(m_OutlineColor);
	}

	CExImeTextColorState(const CExImeTextColorState &) = delete;
	CExImeTextColorState &operator=(const CExImeTextColorState &) = delete;
};

#endif
