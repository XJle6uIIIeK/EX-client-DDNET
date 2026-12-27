/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#ifndef GAME_CLIENT_EXUI_EXSCROLL_H
#define GAME_CLIENT_EXUI_EXSCROLL_H

#include <game/client/ui_rect.h>

// CUi 的滚轮事件以 120 为一个标准档。使用 AddWheelImpulse 的自定义滚动面
// 必须按这个刻度报送档数，不能把“行”或“像素”直接当成原始滚轮增量。
constexpr float EX_SCROLL_WHEEL_NOTCH = 120.0f;

constexpr float ExScrollAltMultiplier()
{
	return 3.0f;
}

// 用户可调的唯一滚轮距离入口：返回相对默认步长 10 的倍率。
// 各滚动面只把这个倍率乘到自己的语义基准上，不再各自解释像素步长。
float ExWheelStepScale();

// 行型滚动面（控制台、聊天历史）的每档行数：基准行数 × 全局倍率，
// 再按可见行数和面自身的上限夹取。VisibleLines <= 0 表示几何未知，
// 此时只使用 MaxLines，保证启动/测试环境也有可用兜底。
int ExResolveWheelLineCount(int BaseLines, float StepScale, int VisibleLines, int MaxLines);

// 面板级滚动面（设置主区、wiki 弹窗、统计页等整页容器）的滚轮档位倍率：
// 这类容器行高远大于列表行，每档 = 默认 10 × StepScale × 该倍率，保持单屏节奏。
// 全站滚轮距离都由 ex_ui_scroll_step 的同一位倍率驱动，此处只定义语义倍率，
// 不含第二处用户可调项。
constexpr float ExPanelWheelStepMultiplier()
{
	return 12.0f;
}

constexpr int EX_POPUP_LIST_MAX_VISIBLE_ITEMS = 8;
// 松手甩动的速度上限（滚动偏移量/秒）：手指快速甩动时的瞬时速度可能极大，
// 不设上限会让内容直接跳过整页。
constexpr float EX_SCROLL_MAX_FLING_VELOCITY = 6000.0f;

struct SExScrollMetrics
{
	float m_ViewportSize = 0.0f;
	float m_ContentSize = 0.0f;

	float MaxOffset() const;
};

// 顶边裁剪：只要行的底边仍在视口上沿之下，就还有可见像素。
// 调用方不能用“行顶越过上沿”直接判不可见，否则滚动到端点时，
// 只露出一部分的半行会被整行丢掉，表现为滚动条已到顶却看不见第一行。
inline bool ExScrollLineVisibleInViewportTop(float LineTop, float LineBottom, float ClipTop)
{
	return LineBottom > LineTop && LineBottom > ClipTop;
}

// 滚轮手感档位。ORIGINAL 必须占 0：g_Config 在未跑配置加载时（测试环境）是零初始化，
// 零初始化应解析为最保守的原版手感；生产默认档由 ex_ui_scroll_feel 的配置默认值
// 决定（当前 SPRING），需要真实手感断言的用例必须显式设置档位。档位在设置界面的
// 展示顺序（原版 → 顺滑 → 弹簧）由卡片侧单独映射，不依赖枚举值大小。
enum class EExScrollFeel
{
	ORIGINAL = 0,
	SMOOTH = 1,
	SPRING = 2,
};

struct SExScrollConfig
{
	float m_WheelScale = 10.0f;
	bool m_NativeWheelStep = true;
	float m_NativeWheelAnimationTime = 0.0f;
	EExScrollFeel m_Feel = EExScrollFeel::ORIGINAL;
	// 弹簧档的两个参数，直接来自设置界面（ex_ui_scroll_spring_response /
	// ex_ui_scroll_spring_damping）。响应周期是弹簧的固有周期，与"固定时长动画
	// 的结束时刻"不是同一个量，所以不再从 m_NativeWheelAnimationTime 推导。
	// m_SpringResponse <= 0 表示立即吸附（动效等级 0 的瞬移语义）。
	float m_SpringResponse = 0.30f;
	float m_SpringDamping = 0.90f;
	float m_Friction = 9.0f;
	float m_OverscrollStiffness = 120.0f;
	float m_OverscrollDamping = 22.0f;
	float m_MaxOverscroll = 0.0f;
	float m_RestVelocity = 0.25f;
	float m_RestDistance = 0.25f;
};

struct SExScrollContainerInput
{
	float m_WheelDelta = 0.0f;
	float m_MouseX = 0.0f;
	float m_MouseY = 0.0f;
	bool m_Hovered = false;
	bool m_MouseValid = false;
	bool m_MouseDown = false;
	bool m_MousePressed = false;
	bool m_ThumbHovered = false;
	bool m_TrackHovered = false;
	bool m_ModifierPressed = false;
	bool m_AltPressed = false;
	bool m_ContentDragAllowed = false;
	bool m_ContentDragBlocked = false;
};

enum class EExScrollAxis
{
	VERTICAL,
	HORIZONTAL,
};

struct SExScrollContainerStyle
{
	EExScrollAxis m_Axis = EExScrollAxis::VERTICAL;
	float m_ScrollbarWidth = 10.0f;
	float m_ScrollbarMargin = 2.0f;
	float m_MinThumbHeight = 24.0f;
	// 1.0 = 线性“视口 / 内容”比例；目录型网格用小于 1 的指数压缩超大内容高度，
	// 避免几千项的长目录全部坍缩到最小滑块，玩家看不出 1k 与 7k 的规模差异。
	float m_ThumbSizeExponent = 1.0f;
	float m_ContentDragThreshold = 6.0f;
	bool m_ReserveScrollbarSpace = false;
};

enum class EExScrollSize
{
	SMALL,
	MEDIUM,
	LARGE,
};

enum class EExScrollProfile
{
	SETTINGS_OUTER,
	SETTINGS_PAGE,
	SETTINGS_INNER,
	SETTINGS_GRID,
	MENU_LIST,
	POPUP_LIST,
	GRID,
	FILTER_GRID,
};

enum class EExScrollRailVisibility
{
	AUTO,
	HIDDEN,
};

struct SExScrollRequest
{
	EExScrollProfile m_Profile = EExScrollProfile::MENU_LIST;
	EExScrollAxis m_Axis = EExScrollAxis::VERTICAL;
	float m_RowExtent = 0.0f;
	int m_RowsPerStep = 0;
};

struct SExResolvedScrollPolicy
{
	SExScrollContainerStyle m_Style;
	SExScrollConfig m_Config;
	EExScrollRailVisibility m_RailVisibility = EExScrollRailVisibility::AUTO;
	float m_AltMultiplier = ExScrollAltMultiplier();
	int m_MaxVisibleItems = 0;
	bool m_ContentDragAllowed = true;
	bool m_ScrollbarAlwaysReserved = false;
};

SExScrollContainerStyle ExScrollContainerStyleForSize(EExScrollSize Size, float UiScale = 1.0f);
// 滑块长度的唯一入口：CExScrollController 与 CScrollRegion 都走这里，避免实机滚动条
// 和预览/测试使用两套逐渐分叉的夹取规则。
float ExResolveScrollThumbSize(float ViewportSize, float ContentSize, float TrackSize, float MinThumbSize, float SizeExponent = 1.0f);
SExScrollConfig ExNativeWheelScrollConfig(float UiScale, float SmoothScrollTimeSec);
SExScrollConfig ExSettingsScrollConfig(float UiScale, float SmoothScrollTimeSec);
SExResolvedScrollPolicy ExResolveScrollPolicy(const SExScrollRequest &Request, float UiScale = 1.0f, float SmoothScrollTimeSec = 0.0f);

struct SExScrollContentDragState
{
	bool m_Active = false;
	bool m_Candidate = false;
	float m_PressMousePos = 0.0f;
	float m_PressOffset = 0.0f;
	float m_LastMousePos = 0.0f;
};

class CExScrollState
{
public:
	void Reset();
	void ResetForNonScrollableContent(bool PreserveThumbDrag);
	void SetOffset(float Offset, const SExScrollMetrics &Metrics, const SExScrollConfig &Config = SExScrollConfig(), bool AllowOverscroll = false);
	void ScrollTo(float TargetOffset, const SExScrollMetrics &Metrics, const SExScrollConfig &Config = SExScrollConfig());
	void RequestScrollTo(float TargetOffset);
	void AddWheelImpulse(float WheelDelta, const SExScrollMetrics &Metrics, const SExScrollConfig &Config = SExScrollConfig());
	// 触控甩动：把松手瞬间的速度交给同一套摩擦/回弹积分，产生惯性滑动。
	void Fling(float Velocity, const SExScrollMetrics &Metrics);
	void Advance(float Dt, const SExScrollMetrics &Metrics, const SExScrollConfig &Config = SExScrollConfig(), bool PauseNativeWheelAnimation = false);
	void BeginThumbDrag(float GrabOffset);
	void EndThumbDrag();

	float Offset() const { return m_Offset; }
	float Velocity() const { return m_Velocity; }
	bool Animating() const { return m_AnimTime > 0.0f || m_SpringSettling; }
	bool ThumbDragActive() const { return m_ThumbDragActive; }
	float ThumbDragGrabOffset() const { return m_ThumbDragGrabOffset; }
	SExScrollContentDragState &ContentDragState() { return m_ContentDragState; }
	const SExScrollContentDragState &ContentDragState() const { return m_ContentDragState; }

private:
	float m_Offset = 0.0f;
	float m_Velocity = 0.0f;
	float m_LastMaxOffset = 0.0f;
	float m_AnimTime = 0.0f;
	float m_AnimTimeMax = 0.0f;
	float m_AnimStartOffset = 0.0f;
	float m_AnimStartVelocity = 0.0f;
	float m_AnimTargetOffset = 0.0f;
	// 弹簧手感专用：m_AnimTargetOffset 在 SPRING 档是弹簧目标，settling 表示仍在
	// 收敛。与 m_AnimTime 分开，因为弹簧没有固定结束时刻，靠位移/速度阈值吸附。
	bool m_SpringSettling = false;
	// 滚轮把内容顶在橡皮筋区时的保持计时。桌面端没有"松手"事件，滚轮是离散输入，
	// 只能在停止滚动一小段时间后回收目标、让弹簧把内容拉回边界。
	float m_BounceHoldTimer = 0.0f;
	bool m_HasPendingScrollTarget = false;
	float m_PendingScrollTarget = 0.0f;
	bool m_ThumbDragActive = false;
	float m_ThumbDragGrabOffset = 0.0f;
	SExScrollContentDragState m_ContentDragState;
};

struct SExScrollContainerFrame
{
	CUIRect m_ClipRect{};
	CUIRect m_ContentRect{};
	CUIRect m_ScrollbarTrackRect{};
	CUIRect m_ScrollbarThumbRect{};
	float m_Offset = 0.0f;
	bool m_Scrollable = false;
	bool m_ScrollbarVisible = false;
};

class CExScrollController
{
public:
	void ScrollByWheel(CExScrollState &State, float WheelDelta, float ViewportHeight, float ContentHeight, const SExScrollConfig &Config = SExScrollConfig()) const;
	SExScrollContainerFrame PreviewFrame(const CExScrollState &State, const CUIRect &ViewRect, float ContentHeight, const SExScrollContainerStyle &Style = SExScrollContainerStyle()) const;
	SExScrollContainerFrame Update(CExScrollState &State, const CUIRect &ViewRect, float ContentHeight, float Dt, const SExScrollConfig &Config = SExScrollConfig()) const;
	SExScrollContainerFrame Update(CExScrollState &State, const CUIRect &ViewRect, float ContentHeight, float Dt, const SExScrollContainerInput &Input, const SExScrollContainerStyle &Style = SExScrollContainerStyle(), const SExScrollConfig &Config = SExScrollConfig()) const;
	SExScrollContainerFrame Update(CExScrollState &State, const CUIRect &ViewRect, float ContentHeight, float Dt, const SExScrollContainerInput &Input, const SExScrollRequest &Request, float UiScale, float SmoothScrollTimeSec) const;

	bool ScrollbarDragActive(const CExScrollState &State) const { return State.ThumbDragActive(); }
	bool ContentDragActive(const CExScrollState &State) const { return State.ContentDragState().m_Active; }

private:
	SExScrollContainerFrame UpdateInternal(CExScrollState &State, const CUIRect &ViewRect, float ContentHeight, float Dt, const SExScrollContainerInput &Input, const SExScrollContainerStyle &Style, const SExScrollConfig &Config, bool RenderRail) const;
};

using CExScrollContainer = CExScrollController;

#endif
