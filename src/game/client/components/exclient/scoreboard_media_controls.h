#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_SCOREBOARD_MEDIA_CONTROLS_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_SCOREBOARD_MEDIA_CONTROLS_H

#include <game/client/ExUi/UiTokens.h>
#include <game/client/ui.h>

class CSystemMediaControls;
class CTooltips;

inline constexpr float ExScoreboardMediaRailWidth = 28.0f;
inline constexpr float ExScoreboardMediaRailHeight = 220.0f;
// 媒体条挂在计分板面板外侧：面板与条、条与屏幕之间各留一档常规间距。
inline constexpr float ExScoreboardMediaRailGap = ui_token::spacing::SM;
inline constexpr float ExScoreboardMediaRailScreenMargin = ui_token::spacing::SM;

// 面板让位宽度按「面板到媒体条 + 媒体条 + 媒体条到屏幕」整段计算，面板保持居中。
inline float ExScoreboardMediaReserveWidth()
{
	return ExScoreboardMediaRailGap + ExScoreboardMediaRailWidth + ExScoreboardMediaRailScreenMargin;
}

inline float ExScoreboardMediaMaxWidth(float ScreenWidth, bool HasMedia)
{
	return std::max(0.0f, ScreenWidth - (HasMedia ? 2.0f * ExScoreboardMediaReserveWidth() : 10.0f));
}

// Panel 是计分板面板矩形，不是已经内缩过的内容区：媒体条要落在面板右缘之外。
inline CUIRect ExScoreboardMediaRail(const CUIRect &Panel, const CUIRect &Screen)
{
	const float Top = std::clamp(Panel.y + std::max(0.0f, (Panel.h - ExScoreboardMediaRailHeight) * 0.5f), Screen.y + 5.0f,
		std::max(Screen.y + 5.0f, Screen.y + Screen.h - (ExScoreboardMediaRailHeight + 5.0f)));
	return {Panel.x + Panel.w + ExScoreboardMediaRailGap, Top, ExScoreboardMediaRailWidth, ExScoreboardMediaRailHeight};
}

inline float ExScoreboardMediaVolumeAt(float MouseY, const CUIRect &Track)
{
	return Track.h > 0.0f ? std::clamp(1.0f - (MouseY - Track.y) / Track.h, 0.0f, 1.0f) : 0.0f;
}

class CExScoreboardMediaControls
{
	CButtonContainer m_aButtons[3];
	char m_VolumeId = 0;
	uint64_t m_Generation = 0;
	float m_LocalVolume = 0.0f;
	int64_t m_LastRequest = 0;

public:
	void Cancel(CUi &Ui);
	// Panel 传计分板面板矩形；内容区已按面板圆角内缩，不能当作媒体条锚点。
	void Render(CUi &Ui, ITextRender &TextRender, CTooltips &Tooltips, CSystemMediaControls &Media, const CUIRect &Panel, bool Interactive, float Alpha, ColorRGBA Background);
};

#endif
