#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_CHAT_BUBBLE_GEOMETRY_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_CHAT_BUBBLE_GEOMETRY_H

#include <base/vmath.h>

#include <engine/gfx/viewport.h>

#include <game/client/ExUi/ExChatBubble.h>

#include <array>
#include <cmath>
#include <limits>
#include <optional>

inline bool ExChatBubbleFinite(vec2 Value)
{
	return std::isfinite(Value.x) && std::isfinite(Value.y);
}

inline bool ExChatBubbleValidTextSize(vec2 Size)
{
	return ExChatBubbleFinite(Size) && Size.x >= 0.0f && Size.y >= 0.0f;
}

inline std::optional<vec2> ExChatBubbleProjectAnchor(const std::array<float, 4> &aWorld, const std::array<float, 4> &aInterface, vec2 WorldAnchor)
{
	if(!GraphicsViewport::IsValidScreen(aWorld) || !GraphicsViewport::IsValidScreen(aInterface) || !ExChatBubbleFinite(WorldAnchor))
		return std::nullopt;
	const float X = (WorldAnchor.x - aWorld[0]) / (aWorld[2] - aWorld[0]);
	const float Y = (WorldAnchor.y - aWorld[1]) / (aWorld[3] - aWorld[1]);
	const vec2 Result(aInterface[0] + X * (aInterface[2] - aInterface[0]), aInterface[1] + Y * (aInterface[3] - aInterface[1]));
	return ExChatBubbleFinite(Result) ? std::make_optional(Result) : std::nullopt;
}

// 先在可表示的字符域内截断，再转整数；保留原float加减0.5的舍入步骤。
inline std::optional<int> ExChatBubbleVisibleCharacters(float Animated, int Count)
{
	if(!std::isfinite(Animated) || Count < 0)
		return std::nullopt;
	const float Adjusted = Animated > 0.0f ? Animated + 0.5f : Animated - 0.5f;
	if(Adjusted <= 0.0f)
		return 0;
	if(static_cast<double>(Adjusted) >= Count)
		return Count;
	return static_cast<int>(Adjusted);
}

// 与文字引擎当前的像素比例和最小字号规则保持一致，只拒绝不可安全取整的输入。
inline bool ExChatBubbleTextSizeSafe(float FontSize, float ViewHeight, int PixelHeight)
{
	if(!std::isfinite(FontSize) || FontSize < 0.0f || !std::isfinite(ViewHeight) || ViewHeight <= 0.0f)
		return false;
	const float SafeHeight = PixelHeight > 0 ? static_cast<float>(PixelHeight) : 1.0f;
	const float Scale = ViewHeight >= 1.0f ? SafeHeight / ViewHeight : 1.0f;
	const float Pixels = FontSize * Scale;
	if(!std::isfinite(Pixels) || static_cast<double>(Pixels) >= static_cast<double>(std::numeric_limits<int>::max()) + 1.0)
		return false;
	const int Actual = std::max(1, static_cast<int>(Pixels));
	return std::isfinite(Actual / Scale);
}

struct SExChatBubbleGeometry
{
	ex_chat_bubble::SLayout m_Layout;
	vec2 m_Position;
	vec2 m_Size;
	vec2 m_ContentPosition;
	vec2 m_ContentSize;
};

inline std::optional<SExChatBubbleGeometry> ExChatBubbleGeometry(vec2 Anchor, vec2 TextSize, float Scale, float Slide, float Gap, bool UnscaledContent, float FontSize = 14.0f, ex_chat_bubble::EStyle Style = ex_chat_bubble::EStyle::COMIC)
{
	if(!ExChatBubbleFinite(Anchor) || !ExChatBubbleValidTextSize(TextSize) || !std::isfinite(Scale) || Scale <= 0.0f || !std::isfinite(Slide) || !std::isfinite(Gap) || !std::isfinite(FontSize) || FontSize < 0.0f)
		return std::nullopt;
	SExChatBubbleGeometry Result;
	Result.m_Layout = ex_chat_bubble::Layout(vec2(Anchor.x, Anchor.y - Gap + Slide), TextSize, FontSize, Scale, Style);
	Result.m_Size = Result.m_Layout.m_Size;
	Result.m_Position = Result.m_Layout.m_Position;
	Result.m_ContentSize = UnscaledContent ? TextSize : TextSize * Scale;
	Result.m_ContentPosition = UnscaledContent ? Result.m_Position + (Result.m_Size - TextSize) / 2.0f : Result.m_Layout.m_TextPosition;
	if(!ExChatBubbleFinite(Result.m_Size) || !ExChatBubbleFinite(Result.m_Position) || !ExChatBubbleFinite(Result.m_ContentSize) ||
		!ExChatBubbleFinite(Result.m_ContentPosition) || !ExChatBubbleFinite(Result.m_Position + Result.m_Size) ||
		!ExChatBubbleFinite(Result.m_ContentPosition + Result.m_ContentSize) ||
		!ExChatBubbleFinite(Result.m_Position + Result.m_Size + vec2(0.0f, Result.m_Layout.m_TailHeight)) ||
		!std::isfinite(Result.m_Layout.m_Radius) || !std::isfinite(Result.m_Layout.m_Stroke))
		return std::nullopt;
	return Result;
}

#endif
