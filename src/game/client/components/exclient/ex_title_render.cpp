// 请抬头享受阳光｜日子很好 我很我---------致咩子
#include "ex_title_render.h"

#include "ex_title_badge.h"
#include "exclient_utils.h"

#include <base/str.h>
#include <base/system.h>

#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <new>
#include <stdexcept>

void ExPrepareTitleTextCursor(CTextCursor &Cursor, const char *pDisplayText, const SExTitleAppearance &Appearance, bool Wave, double Time)
{
	static const std::array<const SExTitleStyle *, 5> s_apStyles = {
		ExTitleStyleById("calamity_red"), ExTitleStyleById("crystyl_crusher"), ExTitleStyleById("burnished_auric"),
		ExTitleStyleById("turquoise"), ExTitleStyleById("endogenesis")};
	const int CharCount = pDisplayText ? ExTitleShimmerUtf8CharCount(pDisplayText) : 0;
	if(CharCount == 0)
		return;

	const auto Palette = ExTitleBadgePalette(Appearance);
	ColorRGBA First = Appearance.m_BackdropEnabled ? Palette.m_TextOnBgStart : Palette.m_TextNoBgStart;
	ColorRGBA Last = Appearance.m_BackdropEnabled ? Palette.m_TextOnBgEnd : Palette.m_TextNoBgEnd;
	switch(Appearance.m_TextColorMode)
	{
	case EExTitleTextColorMode::FOLLOW_GRADIENT:
		break;
	case EExTitleTextColorMode::FOLLOW_SOLID:
		First = Last = Appearance.m_BackdropEnabled ? First : Last;
		break;
	case EExTitleTextColorMode::CLASSIC:
		if(Appearance.m_TextStyle >= 1 && Appearance.m_TextStyle <= static_cast<int>(s_apStyles.size()))
		{
			const SExTitleStyle &Style = *s_apStyles[Appearance.m_TextStyle - 1];
			First = ColorRGBA(Style.m_pColors[0]);
			Last = ColorRGBA(Style.m_pColors[Style.m_ColorCount - 1]);
		}
		break;
	case EExTitleTextColorMode::CUSTOM:
		First = Last = ColorRGBA(Appearance.m_TextColor);
		break;
	}

	// 颜色写入字形顶点，渲染时再统一乘以可见性和头衔透明度。
	const SExTitleShimmer Shimmer{Appearance.m_TextShimmer, 28.0f, 0.44f, 0.38f};
	constexpr double SHIMMER_PERIOD = 1.0 / 0.28;
	const float ShimmerTime = static_cast<float>(SHIMMER_PERIOD - std::fmod(Time, SHIMMER_PERIOD));
	const auto ColorAt = [&](int Index, float Amount) {
		const float T = static_cast<float>(Index) / CharCount;
		return ColorRGBA(mix(mix(First.r, Last.r, T), 1.0f, Amount),
			mix(mix(First.g, Last.g, T), 1.0f, Amount), mix(mix(First.b, Last.b, T), 1.0f, Amount));
	};
	const char *pNext = pDisplayText;
	for(int Index = 0; Index < CharCount; ++Index)
	{
		const char *pChar = pNext;
		str_utf8_decode(&pNext);
		const int Byte = Cursor.m_CharCount + static_cast<int>(pChar - pDisplayText);
		const float Light = ExTitleShimmerFactor(Shimmer, Index, CharCount, ShimmerTime);
		Cursor.m_vColorSplits.emplace_back(Byte, static_cast<int>(pNext - pChar), ColorAt(Index, Light), ColorAt(Index + 1, Light));
		if(Wave)
		{
			const float Offset = static_cast<float>(std::sin(pi * (Time * 1.4 + Index / 3.0)));
			Cursor.m_vCharOffsets.emplace_back(Byte, 0.0f, Offset * Cursor.m_FontSize * EX_TITLE_TEXT_WAVE_AMPLITUDE);
		}
	}
}

CUIRect ExMeasureTitleText(ITextRender &TextRender, const char *pText, float FontSize)
{
	const CUiScopedTextRenderState State(TextRender);
	TextRender.SetRenderFlags(0);
	CTextCursor Cursor;
	Cursor.m_Flags = 0;
	Cursor.m_FontSize = FontSize;
	Cursor.m_CalculateVisualBoundingBox = true;
	TextRender.TextEx(&Cursor, pText);
	return ExTitleBadgeVisualBounds(Cursor);
}

void ExRenderTitleText(ITextRender &TextRender, const STextContainerIndex &Index, const CUIRect &Rect,
	const CUIRect &VisualBounds, const SExTitleAppearance &Appearance, float Alpha)
{
	const float Opacity = ExTitleOpacity(Appearance, Alpha);
	if(!Index.Valid() || Opacity <= 0.0f)
		return;
	const vec2 Position = ExTitleBadgeTextPosition(Rect, VisualBounds, Appearance);
	ColorRGBA Outline = ui_token::color::COLOR_TRANSPARENT;
	if(!Appearance.m_BackdropEnabled)
		Outline = ColorRGBA(0.0f, 0.0f, 0.0f, 0.5f * Opacity);
	else if(Appearance.m_BackdropShape != EExTitleBackdropShape::PILL)
		Outline = ColorRGBA(0x06080f).WithAlpha(0.62f * Opacity);
	TextRender.RenderTextContainer(Index, ui_token::color::NEUTRAL_WHITE.WithAlpha(Opacity), Outline, Position.x, Position.y);
}

void SExTitleBadgePlacement::UpdateText(ITextRender &TextRender, const char *pText, bool Wave, double Time)
{
	STextContainerLayout Layout = TextRender.GetTextContainerLayout();
	Layout.m_RenderFlags = 0;
	const int Frame = ExTitleTextFrame(m_Appearance, Wave, Time);
	if(m_TextContainerIndex.Valid() && m_LastFrame == Frame && m_LastWave == Wave && m_LastHeight == m_Rect.h &&
		m_LastLayout == Layout && m_LastAppearance == m_Appearance && m_DisplayText == pText)
		return;
	try
	{
		if(m_DisplayText != pText)
			m_DisplayText = pText;
		const CUiScopedTextRenderState State(TextRender);
		// 与聊天正文使用同一物理像素网格，避免小字号笔画落到相邻像素之间。
		TextRender.SetRenderFlags(Layout.m_RenderFlags);
		TextRender.TextColor(ui_token::color::NEUTRAL_WHITE);
		CTextCursor Cursor;
		Cursor.m_FontSize = m_Appearance.m_BackdropEnabled ? ExTitleBadgeLabelFontSize(m_Rect.h) : m_Rect.h;
		Cursor.m_CalculateVisualBoundingBox = true;
		ExPrepareTitleTextCursor(Cursor, m_DisplayText.c_str(), m_Appearance, Wave, std::max(0, Frame) / static_cast<double>(EX_TITLE_TEXT_WAVE_FPS));
		TextRender.RecreateTextContainerSoft(m_TextContainerIndex, &Cursor, m_DisplayText.c_str());
		m_TextVisualBounds = ExTitleBadgeVisualBounds(Cursor);
		m_LastFrame = Frame;
		m_LastWave = Wave;
		m_LastHeight = m_Rect.h;
		m_LastLayout = Layout;
		m_LastAppearance = m_Appearance;
	}
	catch(const std::bad_alloc &)
	{
		TextRender.ReleaseTemporaryTextContainer(m_TextContainerIndex);
	}
	catch(const std::length_error &)
	{
		TextRender.ReleaseTemporaryTextContainer(m_TextContainerIndex);
	}
}

void SExTitleBadgePlacement::DeleteText(ITextRender *pTextRender)
{
	pTextRender->DeleteTextContainer(m_TextContainerIndex);
}

SExTitleRenderStyle ExTitleResolveRenderStyle(const char *pServerStyleId)
{
	// 本地兜底 id 只在 ex_title_style_enabled 打开时才参与，语义与设置页下拉框一致。
	return ExTitleResolveRenderStyle(pServerStyleId, g_Config.m_ExTitleStyleEnabled != 0, g_Config.m_ExTitleStyle);
}

SExTitleRenderStyle ExTitleResolveRenderStyle(const char *pServerStyleId, const bool LocalStyleEnabled, const char *pLocalStyleId)
{
	SExTitleRenderStyle Style;
	// 服务端分配的风格优先；未知 id 会被 ExTitleStyleById 拒绝（返回 nullptr）后回退到本地配置。
	if(pServerStyleId != nullptr && pServerStyleId[0] != '\0')
		Style.m_pStyle = ExTitleStyleById(pServerStyleId);
	if(Style.m_pStyle == nullptr && LocalStyleEnabled)
		Style.m_pStyle = ExTitleStyleById(pLocalStyleId);
	if(Style.m_pStyle == nullptr)
		return Style;

	// 配色优先级：本地配色档（单色/彩虹）压过风格自带颜色，风格只保留浮动/掠光/插值。
	// 「跟随服务器」档不覆盖，保持既有表现：服务端下发什么颜色就是什么颜色。
	Style.m_ColorOverride = g_Config.m_ExTitleColorMode == (int)EExTitleColorMode::SINGLE ||
				g_Config.m_ExTitleColorMode == (int)EExTitleColorMode::RAINBOW;

	// 服务端只下发风格 id，浮动与相位强度仍由本地配置决定。
	Style.m_Interpolation = EExTitleInterpolation::Smooth;
	Style.m_Bob.m_Mode = (EExTitleMotionMode)g_Config.m_ExTitleMotionMode;
	Style.m_Bob.m_Amplitude = (float)g_Config.m_ExTitleBobAmplitude;
	Style.m_Bob.m_WaveLength = (float)g_Config.m_ExTitleBobWavelength;
	Style.m_Bob.m_Speed = (float)g_Config.m_ExTitleBobSpeed / 100.0f;
	Style.m_Bob.m_QuantizeStep = g_Config.m_ExTitleBobPixelSnap != 0 ? 1.0f : 0.0f;
	Style.m_PhasePerPxOverride = (float)g_Config.m_ExTitlePhase / 1000.0f;
	return Style;
}

namespace
{
	float ExTitlePrefixWidth(ITextRender *pTextRender, const char *pText, int PrefixBytes, float FontSize, float LeftX, const CExTitleTextMetrics *pMetrics)
	{
		if(pMetrics != nullptr)
			return pMetrics->PrefixWidth(PrefixBytes, LeftX);
		char aPrefix[EX_TITLE_TEXT_SIZE + 2];
		if(PrefixBytes >= (int)sizeof(aPrefix))
			return LeftX;
		mem_copy(aPrefix, pText, PrefixBytes);
		aPrefix[PrefixBytes] = '\0';
		return pTextRender->TextWidth(FontSize, aPrefix);
	}

	// 向白色插值：只动 RGB，透明度由调用方保持（名牌淡入淡出依赖它）。
	ColorRGBA ExTitleLighten(const ColorRGBA &Color, const float Amount)
	{
		return ColorRGBA(
			Color.r + (1.0f - Color.r) * Amount,
			Color.g + (1.0f - Color.g) * Amount,
			Color.b + (1.0f - Color.b) * Amount,
			Color.a);
	}
}

bool ExTitleRenderFillCursor(ITextRender *pTextRender, CTextCursor &Cursor, const char *pText, const float FontSize, const SExTitleRenderStyle &Style, const float TimeSec, const float Alpha, const SExTitleShimmer &Shimmer, const CExTitleTextMetrics *pMetrics, const ColorRGBA &Color, const ColorRGBA &ColorEnd)
{
	if(pTextRender == nullptr || pText == nullptr || pText[0] == '\0' || Style.m_pStyle == nullptr)
		return false;

	const SExTitleStyle &SourceStyle = *Style.m_pStyle;
	// 相位系数可被调用方覆盖：多数风格自带值为 0（整行同步变色），
	// 只有提高该值才能让短头衔也看出从左向右扫过的光带。
	SExTitleStyle TitleStyle = SourceStyle;
	TitleStyle.m_PhasePerPx = ExTitleStyleEffectivePhasePerPx(SourceStyle, Style.m_PhasePerPxOverride);
	const bool UseBob = Style.m_Bob.m_Amplitude != 0.0f && Style.m_Bob.m_WaveLength > 0.0f;

	// 掠光按字符总数分配相位，因此这里按 UTF-8 字符计数（ByteIndex 仍按字节，与引擎语义一致）。
	const int CharCount = ExTitleShimmerUtf8CharCount(pText);

	// 色段与偏移都使用字节偏移作为字符序号，与引擎的 m_CharCount 语义（按字节累加）一致。
	const int BaseIndex = Cursor.m_CharCount;
	const char *pCurrent = pText;
	float PixelX = 0.0f;
	int CharIndex = 0;

	while(*pCurrent != '\0')
	{
		const char *pNext = pCurrent;
		if(str_utf8_decode(&pNext) <= 0)
			break;

		// 当前字符的左边缘等于它的前缀宽度，右边缘等于含入当前字符后的宽度。
		// 这与 Calamity 的 pos.X = MeasureString(已绘制前缀).X 语义一致，也保留了字形间距。
		const float LeftX = PixelX;
		const float RightX = ExTitlePrefixWidth(pTextRender, pText, (int)(pNext - pText), FontSize, LeftX, pMetrics);

		ColorRGBA LeftColor;
		ColorRGBA RightColor;
		if(Style.m_ColorOverride)
		{
			// 本地配色档优先：不采样风格颜色，直接用调用方给的颜色（单色为同一个色，彩虹为逐字符色）。
			LeftColor = Color.WithAlpha(Alpha);
			RightColor = ColorEnd.WithAlpha(Alpha);
		}
		else
		{
			LeftColor = ExTitleStyleSampleWithInterpolation(TitleStyle, TimeSec, LeftX, Style.m_Interpolation).WithAlpha(Alpha);
			RightColor = ExTitleStyleSampleWithInterpolation(TitleStyle, TimeSec, RightX, Style.m_Interpolation).WithAlpha(Alpha);
		}

		if(Shimmer.m_Enabled)
		{
			const float Factor = ExTitleShimmerFactor(Shimmer, CharIndex, CharCount, TimeSec);
			if(Factor > 0.0f)
			{
				// 只提亮 RGB，逐字符透明度（名牌淡入淡出）保持不变。
				LeftColor = ExTitleLighten(LeftColor, Factor);
				RightColor = ExTitleLighten(RightColor, Factor);
			}
		}

		const int ByteIndex = (int)(pCurrent - pText);
		Cursor.m_vColorSplits.emplace_back(BaseIndex + ByteIndex, (int)(pNext - pCurrent), LeftColor, RightColor);

		if(UseBob)
			Cursor.m_vCharOffsets.emplace_back(BaseIndex + ByteIndex, 0.0f, ExTitleStyleBobOffset(Style.m_Bob, TimeSec, LeftX), ExTitleStyleBobScale(Style.m_Bob, TimeSec, LeftX));

		PixelX = RightX;
		pCurrent = pNext;
		++CharIndex;
	}

	// 静态单色且不浮动时内容不随时间变化，调用方无需逐帧重建；
	// 掠光逐帧改变顶点色，必须逐帧重建。
	// 颜色被本地配色档接管时也不能按静态处理：彩虹档逐字符颜色依赖本函数生成的色段。
	return UseBob || Shimmer.m_Enabled || Style.m_ColorOverride || TitleStyle.m_Mode != EExTitleStyleMode::Static;
}

void ExTitleRenderFillMotionOffsets(ITextRender *pTextRender, CTextCursor &Cursor, const char *pText, const float FontSize, const SExTitleRenderStyle &Style, const float TimeSec, const SExTitleShimmer &Shimmer, const CExTitleTextMetrics *pMetrics)
{
	if(pTextRender == nullptr || pText == nullptr || pText[0] == '\0' || Style.m_pStyle == nullptr)
		return;
	if(Style.m_Bob.m_Amplitude == 0.0f || Style.m_Bob.m_WaveLength <= 0.0f)
		return;

	// 相位与 ExTitleRenderFillCursor 一致（按字符左边缘的累计像素宽度），
	// 否则同一风格在「颜色被本地配色档接管」与「用风格颜色」两种情况下波纹位置会不一致。
	const int BaseIndex = Cursor.m_CharCount;
	const char *pCurrent = pText;
	float PixelX = 0.0f;
	while(*pCurrent != '\0')
	{
		const char *pNext = pCurrent;
		if(str_utf8_decode(&pNext) <= 0)
			break;

		const float LeftX = PixelX;
		const float RightX = ExTitlePrefixWidth(pTextRender, pText, (int)(pNext - pText), FontSize, LeftX, pMetrics);

		Cursor.m_vCharOffsets.emplace_back(BaseIndex + (int)(pCurrent - pText), 0.0f, ExTitleStyleBobOffset(Style.m_Bob, TimeSec, LeftX), ExTitleStyleBobScale(Style.m_Bob, TimeSec, LeftX));
		PixelX = RightX;
		pCurrent = pNext;
	}
}
