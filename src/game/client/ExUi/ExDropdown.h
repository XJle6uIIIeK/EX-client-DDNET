/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#ifndef GAME_CLIENT_EXUI_EXDROPDOWN_H
#define GAME_CLIENT_EXUI_EXDROPDOWN_H

#include "ExScroll.h"
#include "UiTheme.h"
#include "UiTokens.h"

#include <base/borrowed_allocator.h>

#include <game/client/ui_rect.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

struct SExDropdownVisualStyle
{
	ColorRGBA m_TriggerColor = ResolveConfiguredControlSurface();
	ColorRGBA m_PopupBackgroundColor = ResolveDropdownSurface(g_Config.m_ExUiLayerColor, g_Config.m_ExUiLayerOpacity);
	ColorRGBA m_PopupBorderColor = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ExUiCardBorderColor, true));
	ColorRGBA m_ActiveEntryColor = ResolveConfiguredAccentColor().WithAlpha(0.22f);
	bool m_TransparentEntries = true;
};

inline SExDropdownVisualStyle ExSettingsDropdownVisualStyle(const SUiTheme &Theme, const ColorRGBA &PopupBorderColor, const SUiTheme &PopupTheme = ResolveConfiguredDropdownListTheme())
{
	SExDropdownVisualStyle Style;
	Style.m_TriggerColor = ResolveConfiguredControlSurface();
	// 列表拥有独立背景；触发器使用按钮角色。
	Style.m_PopupBackgroundColor = PopupTheme.m_Surface;
	Style.m_PopupBorderColor = PopupBorderColor;
	Style.m_ActiveEntryColor = Theme.m_Selected;
	return Style;
}

struct SExDropdownGeometryConfig
{
	float m_Width = 0.0f;
	float m_Height = 0.0f;
	float m_Gap = 0.0f;
	float m_Margin = 0.0f;
	float m_RowHeight = 0.0f;
	float m_RowSpacing = 0.0f;
	float m_FixedHeight = 0.0f;
	float m_LeadingRowSpacing = 0.0f;
	bool m_PreferBelow = true;
	// 锚点对齐模式（外框包裹触发按钮+列表）：弹层宽度恒等于请求宽度、
	// 左缘恒对齐锚点，跳过水平钳制/压缩——否则几像素的水平偏移会让
	// 渲染端的锚点对齐判定失败，退回独立画边框，按钮与列表视觉断开。
	// 垂直方向（放不下时收缩/翻转到上方）不受影响。
	bool m_AlignToAnchor = false;
};

struct SExDropdownGeometryResult
{
	CUIRect m_Rect{};
	bool m_AnchorVisible = false;
	bool m_PopupVisible = false;
	bool m_PlacedBelow = true;
	bool m_Clamped = false;
};

struct SExDropdownPopupPolicy
{
	int m_ItemCount = 0;
	int m_MaxVisibleItems = EX_POPUP_LIST_MAX_VISIBLE_ITEMS;
	float m_ContentHeight = 0.0f;
	float m_PreferredHeight = 0.0f;
};

struct SExDropdownInput
{
	bool m_TogglePressed = false;
	int m_InitialIndex = -1;
	bool m_ClickOutside = false;
	bool m_KeyUp = false;
	bool m_KeyDown = false;
	bool m_KeyEnter = false;
	bool m_KeyEscape = false;
	bool m_KeepOpenWhenEmpty = false;
	int m_HoveredIndex = -1;
	bool m_MouseSelectPressed = false;
};

struct SExDropdownUpdateResult
{
	bool m_Opened = false;
	bool m_Closed = false;
	bool m_Selected = false;
	int m_SelectedIndex = -1;
};

// 下拉框触发按钮与弹层条目是同一个视觉件：圆角都按行高推导成胶囊（半角，上限卡片档）。
// 触发器以前固定取 radius::BASE(8)，而 DoButton_PopupMenu 画的条目按行高取胶囊，
// 于是展开瞬间按钮是圆角矩形、列表是胶囊，两层接缝处的圆角对不上。
// 触发器与条目都从这里取档，改口径只改一处；调用点不得再各挑一个固定半径。
inline float ExDropdownEntryRadius(const float RowHeight)
{
	return ui_token::list::RowRadius(RowHeight);
}

inline float ExDropdownFixedHeight(const bool HasMessage, const float MessageHeight, const float OuterHeight)
{
	return std::max(0.0f, OuterHeight) + (HasMessage ? std::max(0.0f, MessageHeight) : 0.0f);
}

SExDropdownGeometryResult ExComputeDropdownPopupGeometry(const CUIRect &AnchorRect, const CUIRect &ViewportRect, const SExDropdownGeometryConfig &Config);
SExDropdownPopupPolicy ExResolveDropdownPopupPolicy(int ItemCount, float EntryHeight, float EntrySpacing, bool HasMessage, float MessageHeight, float OuterHeight, int MinimumVisibleItems = 0);
bool ExDropdownPopupScrollable(const SExDropdownPopupPolicy &Policy, float PopupHeight);
bool ExDropdownPopupBlocksUnderlying(bool PopupVisible);
bool ExDropdownSourceAlive(uint64_t CurrentFrame, uint64_t LastSourceFrame, bool AnchorFullyVisible);
bool ExDropdownShouldKeepPopupAliveWhenDisabled(bool PopupOpen, bool ClosePopupWhenDisabled);
bool ExDropdownAnchorVisible(const CUIRect &AnchorRect, const CUIRect &ViewportRect);
bool ExDropdownActiveItemShouldScrollIntoView(bool ScrollRequested, bool ActiveEntry);
bool ExDropdownShouldRequestActiveScroll(bool PopupOpen, int PreviousActiveIndex, int ActiveIndex);
bool ExDropdownEntriesMatch(const std::vector<std::string> &vEntries, const char *const *pEntries, int ItemCount);
int ExResolveDropdownSelection(int CurrentSelection, int PopupSelection, const std::vector<std::string> &vPopupEntries, const char *const *pEntries, int ItemCount);

// 搜索保留原始索引，过滤后的键盘/鼠标选择不能误选原列表同一位置的字体。
class CExDropdownSearch
{
public:
	enum class EUpdateResult
	{
		UNCHANGED,
		UPDATED,
		FAILED,
	};
	CExDropdownSearch() = default;
	// 只影响源快照容器；内存域须存活到容器存储销毁，Reset 不结束借用。
	explicit CExDropdownSearch(IAllocationResource *pSourceMemory) :
		m_vSource(CBorrowedAllocator<std::string>{pSourceMemory}) {}
	bool Update(const std::vector<std::string> &vEntries, const char *pQuery);
	// 失败保留完整旧缓存，调用者不能把旧匹配套用到新来源。
	[[nodiscard]] EUpdateResult TryUpdate(const std::vector<std::string> &vEntries, const char *pQuery) noexcept;
	int SourceIndex(int VisibleIndex) const;
	const std::vector<int> &Indices() const { return m_vIndices; }
	void Reset();

private:
	std::vector<std::string, CBorrowedAllocator<std::string>> m_vSource;
	std::string m_Query;
	std::vector<int> m_vIndices;
	bool m_Initialized = false;
};

// 子弹层拥有键盘选择；父触发控件失活时不影响活动子层。
SExDropdownUpdateResult ExUpdateDropdownPopupSelection(const SExDropdownInput &Input, int ItemCount, bool Active, int &ActiveIndex);

class CExDropdownState
{
public:
	void Reset();
	bool Disable(bool PopupOpen);
	SExDropdownUpdateResult Update(const SExDropdownInput &Input, int ItemCount);

	bool IsOpen() const { return m_Open; }
	int ActiveIndex() const { return m_ActiveIndex; }

private:
	bool m_Open = false;
	int m_ActiveIndex = -1;
};

#endif
