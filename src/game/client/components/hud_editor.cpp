/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#include "hud_editor.h"
#include "ex_display.h"
#include <game/client/QmUi/UiTheme.h>

#include <base/math.h>
#include <base/system.h>

#include <engine/graphics.h>
#include <engine/keys.h>
#include <engine/shared/config.h>

#include <game/client/QmUi/UiSurface.h>
#include <game/client/components/controls.h>
#include <game/client/components/qmclient/mobile_touch_rules.h>
#include <game/client/components/qmclient/snap_guides.h>
#include <game/client/gameclient.h>
#include <game/localization.h>
#include <game/client/lineinput.h>

#include <algorithm>
#include <cmath>

namespace
{
	constexpr float EPSILON = QmHudEditor::EPSILON;
	constexpr float HUD_EDITOR_EDGE_COINCIDENCE_DISTANCE = QmHudEditor::EDGE_COINCIDENCE_DISTANCE;

	float Clamp01(float Value)
	{
		return std::clamp(Value, 0.0f, 1.0f);
	}

}

CHudEditor::CHudEditor()
{
	ResetRuntimeState();
}

void CHudEditor::ResetRuntimeState()
{
	CancelUndoCapture();
	m_DraggingElement = -1;
	m_SelectedElement = m_ContextElement = m_ResizeCorner = -1;
	m_DragGrabOffset = vec2(0.0f, 0.0f);
	m_VisibleFrame.BeginFrame();
	m_InteractionFrameSkipped = false;
	// 手机缩放状态一并复位：否则中途退出编辑器会带着上次的起始距离，
	// 下次进来第一帧就把元素缩放改成一个随机值并落盘。
	m_MobileSelectedElement = -1;
	m_MobileScaling = false;
	m_MobileScaleStartPercent = 100.0f;
	m_MobileScaleStartDistance = 1.0f;
	m_aVisibleBounds = {};
}

void CHudEditor::OnReset()
{
	SetActive(false);
	ResetRuntimeState();
	m_LayoutHistory.Clear();
}

void CHudEditor::OnRelease()
{
	ResetRuntimeState();
	m_LayoutHistory.Clear();
}

void CHudEditor::OnStateChange(int NewState, int OldState)
{
	if((OldState == IClient::STATE_ONLINE || OldState == IClient::STATE_DEMOPLAYBACK) &&
		NewState != IClient::STATE_ONLINE && NewState != IClient::STATE_DEMOPLAYBACK)
	{
		SetActive(false);
	}
}

void CHudEditor::BeginRenderFrame()
{
	for(QmHudEditor::CVisibleBounds &Bounds : m_aVisibleBounds)
		Bounds.BeginRenderFrame();
	m_VisibleFrame.BeginFrame();
}

bool CHudEditor::OnCursorMove(float x, float y, IInput::ECursorType CursorType)
{
	if(!m_Active)
		return false;

	Ui()->ConvertMouseMove(&x, &y, CursorType);
	Ui()->OnCursorMove(x, y);
	return true;
}

static CLineInputBuffered<96> s_ElementSearch;

static void CloseElementSearch(CUi *pUi)
{
	if(s_ElementSearch.IsActive())
		s_ElementSearch.Deactivate();
	if(pUi->ActiveItem() == &s_ElementSearch)
		pUi->SetActiveItem(nullptr);
	s_ElementSearch.Clear();
}

void CHudEditor::SearchElements(const char *pQuery)
{
	if(!m_Active || m_DraggingElement >= 0 || m_ContextSlider >= 0)
		return;
	m_ContextElement = -1;
	m_ShowElementList = true;
	if(pQuery)
		s_ElementSearch.Set(pQuery);
	Ui()->SetActiveItem(&s_ElementSearch);
}

bool CHudEditor::OnInput(const IInput::CEvent &Event)
{
	if(!m_Active)
		return false;

	if((Event.m_Flags & IInput::FLAG_PRESS) && Event.m_Key == KEY_F && Input()->ModifierIsPressed())
	{
		SearchElements(nullptr);
		return true;
	}
	if((Event.m_Flags & IInput::FLAG_PRESS) != 0 && !s_ElementSearch.IsActive() && Input()->ModifierIsPressed() && !Input()->AltIsPressed())
	{
		if(Event.m_Key == KEY_Z)
		{
			if(Input()->ShiftIsPressed())
				Redo();
			else
				Undo();
			return true;
		}
		if(Event.m_Key == KEY_Y)
		{
			Redo();
			return true;
		}
	}

	if((Event.m_Flags & IInput::FLAG_PRESS) != 0 && Event.m_Key == KEY_ESCAPE)
	{
		if(m_ContextElement >= 0 || m_ShowElementList)
		{
			m_ContextElement = -1;
			m_ShowElementList = false;
			CloseElementSearch(Ui());
			m_ContextSlider = -1;
			CommitUndoCapture();
		}
		else
			SetActive(false);
		return true;
	}

	Ui()->OnInput(Event);
	return true;
}

void CHudEditor::SetActive(bool Active)
{
	if(m_Active == Active)
		return;

	if(Active)
	{
		// 撤销历史只属于本次编辑会话，避免重进编辑器后误撤回上次的布局。
		m_LayoutHistory.Clear();
		CancelUndoCapture();
	}

	m_Active = Active;
	CloseElementSearch(Ui());
	m_ShowElementList = false;
	m_ContextSlider = -1;
	m_InteractionUiActive = false;
	Ui()->SetHotItem(nullptr);
	Ui()->SetActiveItem(nullptr);
	if(!m_Active)
	{
		// 中途退出时先记录进行中的拖动/缩放，再复位运行时状态。
		CommitUndoCapture();
		ResetRuntimeState();
		if(m_DirtyLayout)
			SaveLayoutConfig();
	}
}

void CHudEditor::UpdateVisibleRect(EHudEditorElement Element, const CUIRect &RenderedRect)
{
	const int VisibleIndex = FindVisibleElementIndex(Element);
	if(VisibleIndex < 0)
		return;
	if(RenderedRect.w <= 0.0f || RenderedRect.h <= 0.0f)
	{
		// 没有内容时撤销本帧的可交互区域，避免留下预估空框。
		m_VisibleFrame.RemoveAt(VisibleIndex);
		m_aVisibleBounds[static_cast<int>(Element)] = {};
		return;
	}

	float ScreenX0 = 0.0f;
	float ScreenY0 = 0.0f;
	float ScreenX1 = 0.0f;
	float ScreenY1 = 0.0f;
	Graphics()->GetScreen(&ScreenX0, &ScreenY0, &ScreenX1, &ScreenY1);
	const float ScreenW = std::max(EPSILON, ScreenX1 - ScreenX0);
	const float ScreenH = std::max(EPSILON, ScreenY1 - ScreenY0);

	const CUIRect *pUiScreen = Ui()->Screen();
	if(pUiScreen == nullptr || pUiScreen->w <= 0.0f || pUiScreen->h <= 0.0f)
		return;

	SVisibleElement &Visible = m_VisibleFrame.Elements()[VisibleIndex];
	Visible.m_Rect = {
		pUiScreen->x + (RenderedRect.x - ScreenX0) * pUiScreen->w / ScreenW,
		pUiScreen->y + (RenderedRect.y - ScreenY0) * pUiScreen->h / ScreenH,
		RenderedRect.w * pUiScreen->w / ScreenW,
		RenderedRect.h * pUiScreen->h / ScreenH};

	const SElementState &State = this->State(Element);
	const float Scale = State.Scale(Visible.m_Scalable);
	if(Visible.m_HorizontalPlacement == QmHudEditor::EHorizontalPlacement::VisibleBounds)
	{
		Visible.m_BaseWidth = Visible.m_Rect.w / Scale;
		Visible.m_StateOffsetX = (Visible.m_Rect.x - Visible.m_TargetUiRect.x) / Scale;
	}
	Visible.m_BaseHeight = Visible.m_Rect.h / Scale;
	// 命中、拖动与下一帧恢复共同使用实际内容边界。
	Visible.m_StateOffsetY = (Visible.m_Rect.y - Visible.m_TargetUiRect.y) / Scale;
	m_aVisibleBounds[static_cast<int>(Element)].Observe(Visible.m_TransformRect, Visible.m_DeclaredVisibleRect, Visible.m_TargetUiRect, Visible.m_Rect);
}

const char *CHudEditor::ElementToken(EHudEditorElement Element)
{
	return QmHudEditor::ElementToken(Element);
}

int CHudEditor::ElementFromToken(const char *pToken)
{
	return QmHudEditor::ElementFromToken(pToken);
}

void CHudEditor::ParseLayoutConfig(const char *pConfig)
{
	for(SElementState &State : m_aElementStates)
		State = SElementState{};

	if(pConfig == nullptr || pConfig[0] == '\0')
		return;

	char aBuffer[sizeof(g_Config.m_QmHudEditorLayout)];
	str_copy(aBuffer, pConfig, sizeof(aBuffer));

	char *pEntry = aBuffer;
	while(pEntry != nullptr && pEntry[0] != '\0')
	{
		char *pNextEntry = const_cast<char *>(str_find(pEntry, ";"));
		if(pNextEntry != nullptr)
		{
			*pNextEntry = '\0';
			++pNextEntry;
		}

		char *pColon = const_cast<char *>(str_find(pEntry, ":"));
		if(pColon != nullptr)
		{
			*pColon = '\0';
			const int ElementIndex = ElementFromToken(pEntry);
			if(ElementIndex >= 0)
			{
				int aValues[6] = {};
				int ValueCount = 0;
				char *pValue = pColon + 1;
				while(pValue != nullptr && pValue[0] != '\0' && ValueCount < 6)
				{
					char *pNextValue = const_cast<char *>(str_find(pValue, ","));
					if(pNextValue != nullptr)
					{
						*pNextValue = '\0';
						++pNextValue;
					}
					aValues[ValueCount++] = str_toint(pValue);
					pValue = pNextValue;
				}

				if(ValueCount >= 3)
				{
					SElementState &State = m_aElementStates[ElementIndex];
					State.m_HasCustom = ValueCount < 6 || aValues[5] != 0;
					State.m_Opacity = ValueCount >= 4 ? std::clamp(aValues[3], 0, 100) : 100;
					State.m_Enabled = ValueCount < 5 || aValues[4] != 0;
					State.m_PosXPermille = std::clamp(aValues[0], -2 * POSITION_SCALE, POSITION_SCALE);
					State.m_PosYPermille = std::clamp(aValues[1], -2 * POSITION_SCALE, POSITION_SCALE);
					State.m_ScalePercent = std::clamp(aValues[2], MIN_SCALE_PERCENT, MAX_SCALE_PERCENT);
				}
			}
		}

		pEntry = pNextEntry;
	}
}

void CHudEditor::SyncLayoutConfig()
{
	if(m_LayoutLoaded && str_comp(m_aLayoutCache, g_Config.m_QmHudEditorLayout) == 0)
		return;

	// 控制台或设置外部改写布局后，旧快照会覆盖新值，直接丢弃本会话历史。
	if(m_LayoutLoaded)
	{
		m_LayoutHistory.Clear();
		CancelUndoCapture();
	}

	ParseLayoutConfig(g_Config.m_QmHudEditorLayout);
	str_copy(m_aLayoutCache, g_Config.m_QmHudEditorLayout, sizeof(m_aLayoutCache));
	m_LayoutLoaded = true;
}

void CHudEditor::SaveLayoutConfig()
{
	char aSerialized[sizeof(g_Config.m_QmHudEditorLayout)] = {};
	bool First = true;
	for(int i = 0; i < ELEMENT_COUNT; ++i)
	{
		const SElementState &State = m_aElementStates[i];
		if(!State.m_HasCustom && State.m_ScalePercent == 100 && State.m_Enabled && State.m_Opacity == 100)
			continue;

		char aEntry[96];
		str_format(aEntry, sizeof(aEntry), "%s%s:%d,%d,%d,%d,%d,%d",
			First ? "" : ";",
			ElementToken(static_cast<EHudEditorElement>(i)),
			State.m_PosXPermille,
			State.m_PosYPermille,
			State.m_ScalePercent, State.m_Opacity, (int)State.m_Enabled, (int)State.m_HasCustom);
		str_append(aSerialized, aEntry, sizeof(aSerialized));
		First = false;
	}

	str_copy(g_Config.m_QmHudEditorLayout, aSerialized, sizeof(g_Config.m_QmHudEditorLayout));
	str_copy(m_aLayoutCache, g_Config.m_QmHudEditorLayout, sizeof(m_aLayoutCache));
	ConfigManager()->Save();
	m_DirtyLayout = false;
}

void CHudEditor::ResetLayoutConfig()
{
	ParseLayoutConfig("");

	g_Config.m_QmHudEditorLayout[0] = '\0';
	m_aLayoutCache[0] = '\0';
	m_LayoutLoaded = true;
	m_DirtyLayout = false;
	m_DraggingElement = -1;
	m_DragGrabOffset = vec2(0.0f, 0.0f);
	ConfigManager()->Save();
}

CHudEditor::SLayoutSnapshot CHudEditor::CaptureLayoutSnapshot()
{
	SyncLayoutConfig();

	SLayoutSnapshot Snapshot;
	Snapshot.m_aElementStates = m_aElementStates;
	return Snapshot;
}

void CHudEditor::ApplyLayoutSnapshot(const SLayoutSnapshot &Snapshot)
{
	m_aElementStates = Snapshot.m_aElementStates;
	m_DirtyLayout = true;
	// 先写回配置再统一保存，布局与跳跃提示文本作为同一个历史步骤落盘。
	SaveLayoutConfig();

	m_DraggingElement = -1;
	m_DragGrabOffset = vec2(0.0f, 0.0f);
	m_MobileScaling = false;
	m_UndoCaptureActive = false;
}

void CHudEditor::BeginUndoCapture()
{
	if(m_UndoCaptureActive)
		return;
	m_UndoCapture = CaptureLayoutSnapshot();
	m_UndoCaptureActive = true;
}

void CHudEditor::CommitUndoCapture()
{
	if(!m_UndoCaptureActive)
		return;

	const SLayoutSnapshot Before = m_UndoCapture;
	m_UndoCaptureActive = false;
	m_LayoutHistory.Record(Before, CaptureLayoutSnapshot());
}

void CHudEditor::CancelUndoCapture()
{
	m_UndoCaptureActive = false;
}

void CHudEditor::Undo()
{
	// 拖动中按撤销：先结束当前手势，再撤回它。
	CommitUndoCapture();

	SLayoutSnapshot Restored;
	if(!m_LayoutHistory.Undo(CaptureLayoutSnapshot(), Restored))
		return;
	ApplyLayoutSnapshot(Restored);
}

void CHudEditor::Redo()
{
	CommitUndoCapture();

	SLayoutSnapshot Restored;
	if(!m_LayoutHistory.Redo(CaptureLayoutSnapshot(), Restored))
		return;
	ApplyLayoutSnapshot(Restored);
}

CHudEditor::SElementState &CHudEditor::EnsureState(EHudEditorElement Element)
{
	SyncLayoutConfig();
	return m_aElementStates[static_cast<int>(Element)];
}

const CHudEditor::SElementState &CHudEditor::State(EHudEditorElement Element) const
{
	return m_aElementStates[static_cast<int>(Element)];
}

void CHudEditor::ClampStateToScreen(SElementState &State, float BaseWidth, float BaseHeight, float StateOffsetX, float StateOffsetY) const
{
	const CUIRect *pScreen = Ui()->Screen();
	if(pScreen == nullptr || pScreen->w <= 0.0f || pScreen->h <= 0.0f)
		return;

	const float Scale = QmHudEditor::ResolveScale(State.m_ScalePercent);
	const float Width = BaseWidth * Scale;
	const float Height = BaseHeight * Scale;
	const bool AnchorRight = State.m_PosXPermille >= POSITION_SCALE;
	const bool AnchorBottom = State.m_PosYPermille >= POSITION_SCALE;
	const float XNorm = QmHudEditor::ClampStoredAxisPosition(State.m_PosXPermille / (float)POSITION_SCALE);
	const float YNorm = QmHudEditor::ClampStoredAxisPosition(State.m_PosYPermille / (float)POSITION_SCALE);
	const float OffsetX = StateOffsetX * Scale;
	const float OffsetY = StateOffsetY * Scale;
	const float X = QmHudEditor::RestoreAxisAnchor(XNorm, Width, pScreen->x, pScreen->w, OffsetX);
	const float Y = QmHudEditor::RestoreAxisAnchor(YNorm, Height, pScreen->y, pScreen->h, OffsetY);

	State.m_PosXPermille = AnchorRight ? POSITION_SCALE : round_to_int(QmHudEditor::StoreAxisAnchor(X, Width, pScreen->x, pScreen->w, OffsetX) * POSITION_SCALE);
	State.m_PosYPermille = AnchorBottom ? POSITION_SCALE : round_to_int(QmHudEditor::StoreAxisAnchor(Y, Height, pScreen->y, pScreen->h, OffsetY) * POSITION_SCALE);
}

CHudEditor::STransformScope CHudEditor::BeginTransform(EHudEditorElement Element, const CUIRect &DefaultRect, bool Scalable, bool ApplyMapScreen)
{
	return BeginTransform(Element, DefaultRect, DefaultRect, QmHudEditor::SEdgeMargin{}, Scalable, ApplyMapScreen);
}

CHudEditor::STransformScope CHudEditor::BeginTransform(EHudEditorElement Element, const CUIRect &TransformRect, const CUIRect &VisibleRect, bool Scalable, bool ApplyMapScreen)
{
	return BeginTransform(Element, TransformRect, VisibleRect, QmHudEditor::SEdgeMargin{}, Scalable, ApplyMapScreen);
}

bool CHudEditor::ComputeTransformPlacement(EHudEditorElement Element, const CUIRect &TransformRect, const CUIRect &VisibleRect, bool Scalable, STransformScope &Scope, SVisibleElement *pVisible, const QmHudEditor::SEdgeMargin &EdgeMargin, QmHudEditor::EHorizontalPlacement HorizontalPlacement, float MinimumAnchorY)
{
	const CUIRect EffectiveVisibleRect = m_aVisibleBounds[static_cast<int>(Element)].Resolve(TransformRect, VisibleRect);
	if(TransformRect.w <= 0.0f || TransformRect.h <= 0.0f || EffectiveVisibleRect.w <= 0.0f || EffectiveVisibleRect.h <= 0.0f)
		return false;

	SyncLayoutConfig();

	float ScreenX0 = 0.0f;
	float ScreenY0 = 0.0f;
	float ScreenX1 = 0.0f;
	float ScreenY1 = 0.0f;
	Graphics()->GetScreen(&ScreenX0, &ScreenY0, &ScreenX1, &ScreenY1);
	const float ScreenW = std::max(EPSILON, ScreenX1 - ScreenX0);
	const float ScreenH = std::max(EPSILON, ScreenY1 - ScreenY0);

	const CUIRect *pUiScreen = Ui()->Screen();
	if(pUiScreen == nullptr || pUiScreen->w <= 0.0f || pUiScreen->h <= 0.0f)
		return false;

	const float SafeLeft = std::max(0.0f, EdgeMargin.m_Left);
	const float SafeRight = std::max(0.0f, EdgeMargin.m_Right);
	const float SafeTop = std::max(0.0f, EdgeMargin.m_Top);
	const float SafeBottom = std::max(0.0f, EdgeMargin.m_Bottom);
	const float EffScreenY0 = ScreenY0 + SafeTop;
	const float EffScreenH = std::max(EPSILON, ScreenH - SafeTop - SafeBottom);

	const float DefaultNormY = Clamp01((TransformRect.y - ScreenY0) / ScreenH);
	const float BaseUiHeight = EffectiveVisibleRect.h * pUiScreen->h / ScreenH;
	const float TransformToVisibleOffsetX = EffectiveVisibleRect.x - TransformRect.x;
	const float TransformToVisibleOffsetY = EffectiveVisibleRect.y - TransformRect.y;

	const SElementState &SavedState = State(Element);
	const float Scale = QmHudEditor::ResolveScale(SavedState.m_ScalePercent, Scalable);
	const float NormY = SavedState.m_HasCustom ? QmHudEditor::ClampStoredAxisPosition(SavedState.m_PosYPermille / (float)POSITION_SCALE) : DefaultNormY;

	const float TransformWidth = TransformRect.w * Scale;
	const float TransformHeight = TransformRect.h * Scale;
	const float VisibleWidth = EffectiveVisibleRect.w * Scale;
	const float VisibleHeight = EffectiveVisibleRect.h * Scale;
	const float VisibleOffsetX = TransformToVisibleOffsetX * Scale;
	const float VisibleOffsetY = TransformToVisibleOffsetY * Scale;
	// 默认布局保留设计留白；手动布局按真实可见屏幕边恢复，避免每次重进又被内推。
	const auto Horizontal = QmHudEditor::ResolveHorizontalPlacement(HorizontalPlacement, SavedState.m_HasCustom,
		SavedState.m_PosXPermille / (float)POSITION_SCALE, TransformRect.x, VisibleWidth, VisibleOffsetX, ScreenX0, ScreenW, SafeLeft, SafeRight);
	const float AnchorX = Horizontal.m_Position;
	float AnchorY = SavedState.m_HasCustom ?
				QmHudEditor::RestoreAxisAnchor(NormY, VisibleHeight, ScreenY0, ScreenH, VisibleOffsetY) :
				QmHudEditor::SnapAxisToScreenEdgesEx(ScreenY0 + NormY * ScreenH, VisibleHeight, EffScreenY0, EffScreenH, VisibleOffsetY);

	// 跟随宿主的附岛（如分离歌词岛）以宿主当前底边为纵向下限：
	// 旧布局保存的屏幕绝对位置在宿主变高后会落进宿主内部，必须抬回下限。
	AnchorY = QmHudEditor::ClampAnchorYBelowMinimum(AnchorY, MinimumAnchorY, VisibleHeight, ScreenY0, ScreenH, VisibleOffsetY);

	Scope.m_TargetRect = {AnchorX, AnchorY, TransformWidth, TransformHeight};
	Scope.m_VisibleRect = {AnchorX + VisibleOffsetX, AnchorY + VisibleOffsetY, VisibleWidth, VisibleHeight};
	Scope.m_ScreenX0 = ScreenX0;
	Scope.m_ScreenY0 = ScreenY0;
	Scope.m_ScreenX1 = ScreenX1;
	Scope.m_ScreenY1 = ScreenY1;
	// 贴边判定只认重合：HUD 可见边与窗口边真正重合时才算贴边。
	// 邻近但未重合的元素保持普通圆角、不输出贴边锚定，也不施加贴边边距。
	Scope.m_AnchoredLeft = std::fabs(Scope.m_VisibleRect.x - ScreenX0) <= HUD_EDITOR_EDGE_COINCIDENCE_DISTANCE;
	Scope.m_AnchoredRight = std::fabs(Scope.m_VisibleRect.x + Scope.m_VisibleRect.w - ScreenX1) <= HUD_EDITOR_EDGE_COINCIDENCE_DISTANCE;
	Scope.m_AnchoredTop = std::fabs(Scope.m_VisibleRect.y - ScreenY0) <= HUD_EDITOR_EDGE_COINCIDENCE_DISTANCE;
	Scope.m_AnchoredBottom = std::fabs(Scope.m_VisibleRect.y + Scope.m_VisibleRect.h - ScreenY1) <= HUD_EDITOR_EDGE_COINCIDENCE_DISTANCE;
	// 可见边已经贴到窗口边时，该方向不再额外缩进边距：仍按原配置缩进会把元素推出屏幕。
	// m_Anchored* 已按同一套重合判定得出，调用方的 ApplyEdgeMargin 因此自动退化为恒等变换。
	Scope.m_EdgeMargin = {
		Scope.m_AnchoredLeft ? 0.0f : SafeLeft,
		Scope.m_AnchoredRight ? 0.0f : SafeRight,
		Scope.m_AnchoredTop ? 0.0f : SafeTop,
		Scope.m_AnchoredBottom ? 0.0f : SafeBottom};
	if(Scope.m_AnchoredLeft)
		Scope.m_Corners &= ~IGraphics::CORNER_L;
	if(Scope.m_AnchoredRight)
		Scope.m_Corners &= ~IGraphics::CORNER_R;
	if(Scope.m_AnchoredTop)
		Scope.m_Corners &= ~IGraphics::CORNER_T;
	if(Scope.m_AnchoredBottom)
		Scope.m_Corners &= ~IGraphics::CORNER_B;

	if(pVisible != nullptr)
	{
		pVisible->m_Element = Element;
		pVisible->m_TransformRect = TransformRect;
		pVisible->m_DeclaredVisibleRect = VisibleRect;
		pVisible->m_TargetUiRect = {
			pUiScreen->x + (AnchorX - ScreenX0) * pUiScreen->w / ScreenW,
			pUiScreen->y + (AnchorY - ScreenY0) * pUiScreen->h / ScreenH,
			TransformWidth * pUiScreen->w / ScreenW,
			TransformHeight * pUiScreen->h / ScreenH};
		pVisible->m_Rect = {
			pUiScreen->x + (AnchorX + VisibleOffsetX - ScreenX0) * pUiScreen->w / ScreenW,
			pUiScreen->y + (AnchorY + VisibleOffsetY - ScreenY0) * pUiScreen->h / ScreenH,
			VisibleWidth * pUiScreen->w / ScreenW,
			BaseUiHeight * Scale};
		pVisible->m_BaseWidth = Horizontal.m_Width / Scale * pUiScreen->w / ScreenW;
		pVisible->m_BaseHeight = BaseUiHeight;
		pVisible->m_StateOffsetX = Horizontal.m_Offset / Scale * pUiScreen->w / ScreenW;
		pVisible->m_StateOffsetY = TransformToVisibleOffsetY * pUiScreen->h / ScreenH;
		pVisible->m_Scalable = Scalable;
		pVisible->m_HorizontalPlacement = HorizontalPlacement;
	}
	return true;
}

CHudEditor::STransformScope CHudEditor::PreviewTransform(EHudEditorElement Element, const CUIRect &DefaultRect, bool Scalable)
{
	return PreviewTransform(Element, DefaultRect, DefaultRect, QmHudEditor::SEdgeMargin{}, Scalable);
}

CHudEditor::STransformScope CHudEditor::PreviewTransform(EHudEditorElement Element, const CUIRect &TransformRect, const CUIRect &VisibleRect, bool Scalable)
{
	return PreviewTransform(Element, TransformRect, VisibleRect, QmHudEditor::SEdgeMargin{}, Scalable);
}

CHudEditor::STransformScope CHudEditor::PreviewTransform(EHudEditorElement Element, const CUIRect &TransformRect, const CUIRect &VisibleRect, const QmHudEditor::SEdgeMargin &EdgeMargin, bool Scalable)
{
	STransformScope Scope;
	ComputeTransformPlacement(Element, TransformRect, VisibleRect, Scalable, Scope, nullptr, EdgeMargin);
	return Scope;
}

CHudEditor::STransformScope CHudEditor::BeginTransform(EHudEditorElement Element, const CUIRect &TransformRect, const CUIRect &VisibleRect, QmHudEditor::EHorizontalPlacement HorizontalPlacement, bool Scalable, bool ApplyMapScreen, float MinimumAnchorY)
{
	return BeginTransform(Element, TransformRect, VisibleRect, QmHudEditor::SEdgeMargin{}, Scalable, ApplyMapScreen, HorizontalPlacement, MinimumAnchorY);
}

CHudEditor::STransformScope CHudEditor::BeginTransform(EHudEditorElement Element, const CUIRect &TransformRect, const CUIRect &VisibleRect, const QmHudEditor::SEdgeMargin &EdgeMargin, bool Scalable, bool ApplyMapScreen, QmHudEditor::EHorizontalPlacement HorizontalPlacement, float MinimumAnchorY)
{
	STransformScope Scope;
	Scope.m_PreviousOpacity = Graphics()->HudOpacity();
	SVisibleElement Visible;
	if(!ComputeTransformPlacement(Element, TransformRect, VisibleRect, Scalable, Scope, &Visible, EdgeMargin, HorizontalPlacement, MinimumAnchorY))
		return Scope;
	m_VisibleFrame.Register(Visible);
	const auto &Settings = State(Element);
	const float Opacity = Settings.m_Enabled ? Settings.m_Opacity / 100.0f : 0.0f;
	Graphics()->SetHudOpacity(Scope.m_PreviousOpacity * (m_Active ? std::max(0.25f, Opacity) : Opacity));

	const float Scale = TransformRect.w > EPSILON ? Scope.m_TargetRect.w / TransformRect.w : 1.0f;
	const bool Transformed =
		std::fabs(Scope.m_TargetRect.x - TransformRect.x) > EPSILON ||
		std::fabs(Scope.m_TargetRect.y - TransformRect.y) > EPSILON ||
		std::fabs(Scale - 1.0f) > EPSILON;
	if(!Transformed || !ApplyMapScreen)
		return Scope;

	Scope.m_Applied = true;
	const float ScreenW = std::max(EPSILON, Scope.m_ScreenX1 - Scope.m_ScreenX0);
	const float ScreenH = std::max(EPSILON, Scope.m_ScreenY1 - Scope.m_ScreenY0);

	const float NewScreenX0 = TransformRect.x - (Scope.m_TargetRect.x - Scope.m_ScreenX0) / Scale;
	const float NewScreenY0 = TransformRect.y - (Scope.m_TargetRect.y - Scope.m_ScreenY0) / Scale;
	Graphics()->MapScreen(NewScreenX0, NewScreenY0, NewScreenX0 + ScreenW / Scale, NewScreenY0 + ScreenH / Scale);
	return Scope;
}

void CHudEditor::EndTransform(const STransformScope &Scope)
{
	Graphics()->SetHudOpacity(Scope.m_PreviousOpacity);
	if(!Scope.m_Applied)
		return;

	Graphics()->MapScreen(Scope.m_ScreenX0, Scope.m_ScreenY0, Scope.m_ScreenX1, Scope.m_ScreenY1);
}

int CHudEditor::FindVisibleElementIndex(EHudEditorElement Element) const
{
	for(size_t i = 0; i < m_VisibleFrame.Elements().size(); ++i)
	{
		if(m_VisibleFrame.Elements()[i].m_Element == Element)
			return static_cast<int>(i);
	}
	return -1;
}

int CHudEditor::FindHoveredVisibleElement() const
{
	const vec2 Mouse(Ui()->MouseX(), Ui()->MouseY());
	if(m_SelectedElement >= 0)
	{
		const int Selected = FindVisibleElementIndex(static_cast<EHudEditorElement>(m_SelectedElement));
		if(Selected >= 0 && m_VisibleFrame.Elements()[Selected].m_Rect.Inside(Mouse))
			return Selected;
	}
	for(int i = (int)m_VisibleFrame.Elements().size() - 1; i >= 0; --i)
	{
		if(m_VisibleFrame.Elements()[i].m_Rect.Inside(Mouse))
			return i;
	}
	return -1;
}

CHudEditor::SAlignmentReferences CHudEditor::BuildAlignmentReferences(EHudEditorElement DraggingElement) const
{
	SAlignmentReferences References;
	for(const SVisibleElement &Visible : m_VisibleFrame.Elements())
	{
		if(Visible.m_Element == DraggingElement || Visible.m_Rect.w <= 0.0f || Visible.m_Rect.h <= 0.0f)
			continue;
		dbg_assert(References.m_XCount < (int)References.m_aXReferences.size(), "too many HUD editor x alignment references");
		dbg_assert(References.m_YCount < (int)References.m_aYReferences.size(), "too many HUD editor y alignment references");
		if(References.m_XCount < (int)References.m_aXReferences.size())
			References.m_aXReferences[References.m_XCount++] = {Visible.m_Rect.x, Visible.m_Rect.w};
		if(References.m_YCount < (int)References.m_aYReferences.size())
			References.m_aYReferences[References.m_YCount++] = {Visible.m_Rect.y, Visible.m_Rect.h};
	}
	return References;
}

void CHudEditor::UpdateInteractionUi()
{
	if(m_InteractionUiActive)
		return;

	Ui()->StartCheck();
	Ui()->Update();
	m_InteractionUiActive = true;
}

bool CHudEditor::HandleElementDoubleClick(EHudEditorElement Element)
{
	auto &State = m_aElementStates[static_cast<int>(Element)];
	if(!Ui()->DoDoubleClickLogic(&State))
		return false;

	BeginUndoCapture();
	State = {};
	m_DirtyLayout = true;
	CommitUndoCapture();
	SaveLayoutConfig();
	return true;
}

void CHudEditor::OnRender()
{
	if(!m_Active)
		return;
	if(!m_VisibleFrame.Complete())
	{
		m_InteractionFrameSkipped = true;
		return;
	}

	const CUIRect *pUiScreen = Ui()->Screen();
	if(pUiScreen == nullptr)
		return;

	UpdateInteractionUi();
	const bool InteractionFrameSkipped = m_InteractionFrameSkipped;
	m_InteractionFrameSkipped = false;

	const vec2 Mouse = Ui()->MousePos();
	const char *const apNames[] = {
		Localize("Health and weapons"),
		Localize("Player state"),
		Localize("Game timer"),
		Localize("Pause notification"),
		Localize("Sudden death"),
		Localize("Score"),
		Localize("Warmup timer"),
		Localize("Dummy actions"),
		Localize("Dummy mini view"),
		Localize("Text information"),
		Localize("Spectator count"),
		Localize("Movement information"),
		Localize("Map progress"),
		Localize("Spectator HUD"),
		Localize("Local time"),
		Localize("Player below"),
		Localize("Dynamic island"),
		Localize("Status bar"),
		Localize("Voting"),
		Localize("Chat"),
		Localize("Input overlay"),
		Localize("HUD notifications"),
		Localize("Mobile island"),
		Localize("Frozen Tees"),
		Localize("Bongo Tee"),
	};
	static_assert(std::size(apNames) == static_cast<size_t>(EHudEditorElement::Count));
	const auto Theme = ResolveConfiguredSecondaryPanelTheme();
	const bool BlurReady = Ui()->RefreshGaussianBlurFromCurrentBackbuffer();
	const ColorRGBA PanelColor = ui_token::color::SURFACE_GLASS.WithAlpha(BlurReady ? 0.69f : 0.93f);
	const auto DrawPanel = [&](const CUIRect &Rect, float Radius) {
		if(BlurReady)
			Ui()->RenderGaussianBlur(Rect, 1.0f, IGraphics::CORNER_ALL, Radius);
		DrawRoundedSurface(Ui(), Rect, PanelColor, Theme.m_Border, Radius, 0.7f);
	};
	const auto Label = [&](const CUIRect &Rect, const char *pText, float Size, ColorRGBA Color, int Align = TEXTALIGN_MC) {
		const auto Old = TextRender()->GetTextColor();
		TextRender()->TextColor(Color);
		const float Width = TextRender()->TextWidth(Size, pText);
		Ui()->DoLabel(&Rect, pText, Size * std::min(1.0f, (Rect.w - 6) / std::max(Width, 1.0f)), Align);
		TextRender()->TextColor(Old);
	};
	const float ToolbarWidth = std::min(428.0f, pUiScreen->w - 16.0f);
	float ToolbarBottom = pUiScreen->y + pUiScreen->h - 6;
	const int StatusIndex = FindVisibleElementIndex(EHudEditorElement::StatusBar);
	if(StatusIndex >= 0 && m_DraggingElement != static_cast<int>(EHudEditorElement::StatusBar))
	{
		const auto &Bar = m_VisibleFrame.Elements()[StatusIndex].m_Rect;
		if(Bar.y + Bar.h > ToolbarBottom - 30)
			ToolbarBottom = Bar.y - 4;
	}
	const CUIRect Toolbar{pUiScreen->Center().x - ToolbarWidth / 2, ToolbarBottom - 30, ToolbarWidth, 30};
	const auto Slot = (Toolbar.w - 6) / 5;
	const auto SelectedIndex = [&](int Id) {
		return Id < 0 ? -1 : FindVisibleElementIndex(static_cast<EHudEditorElement>(Id));
	};
	const auto Corner = [](const CUIRect &Rect, int Id) {
		return vec2(Rect.x + ((Id & 1) ? Rect.w : 0), Rect.y + ((Id & 2) ? Rect.h : 0));
	};
	const int SelectedIndexNow = SelectedIndex(m_SelectedElement);
	if(SelectedIndexNow < 0)
		m_SelectedElement = m_ContextElement = -1;
	int HoveredIndex = m_ShowElementList || Toolbar.Inside(Mouse) || m_ContextElement >= 0 ? -1 : FindHoveredVisibleElement();
	if(!QmUiMobilePlatform() && m_DraggingElement < 0 && m_ContextElement < 0 && !Toolbar.Inside(Mouse) && !m_ShowElementList)
	{
		if(SelectedIndexNow >= 0 && Ui()->MouseButtonClicked(0))
		{
			const auto &Item = m_VisibleFrame.Elements()[SelectedIndexNow];
			for(int i = 0; Item.m_Scalable && i < 4; ++i)
			{
				if(distance(Mouse, Corner(Item.m_Rect, i)) > 5.0f)
					continue;
				m_ResizeCorner = i;
				m_ResizeAnchor = Corner(Item.m_Rect, i ^ 3);
				m_ResizeStart = Mouse;
				m_ResizeStartScale = EnsureState(Item.m_Element).Scale(true);
				m_DraggingElement = m_SelectedElement;
				BeginUndoCapture();
				break;
			}
		}
		if(m_DraggingElement < 0 && (Ui()->MouseButtonClicked(0) || Ui()->MouseButtonClicked(1)))
		{
			m_SelectedElement = HoveredIndex < 0 ? -1 : static_cast<int>(m_VisibleFrame.Elements()[HoveredIndex].m_Element);
			if(Ui()->MouseButtonClicked(1))
			{
				m_ContextElement = m_SelectedElement;
				m_ContextPos = {std::clamp(Mouse.x, pUiScreen->x, pUiScreen->x + pUiScreen->w - 144),
					std::clamp(Mouse.y, pUiScreen->y, pUiScreen->y + pUiScreen->h - 172)};
			}
		}
	}
	if(m_ResizeCorner >= 0 || m_ContextElement >= 0)
		HoveredIndex = -1;

	// 手机：没有滚轮，元素缩放改为「点一下选中 + 拖右下角把手」。
	// 选中后右下角画一个把手指示；拖它按中心距比例改 m_ScalePercent。
	int MobileSelectedIndex = -1;
	CUIRect MobileScaleHandle{};
	bool MobileHandleHovered = false;
	if(QmUiMobilePlatform())
	{
		if(m_MobileSelectedElement >= 0)
			MobileSelectedIndex = FindVisibleElementIndex(static_cast<EHudEditorElement>(m_MobileSelectedElement));
		if(MobileSelectedIndex >= 0)
		{
			const SVisibleElement &Selected = m_VisibleFrame.Elements()[MobileSelectedIndex];
			const float HandleSize = 22.0f;
			MobileScaleHandle = {Selected.m_Rect.x + Selected.m_Rect.w - HandleSize * 0.5f, Selected.m_Rect.y + Selected.m_Rect.h - HandleSize * 0.5f, HandleSize, HandleSize};
			MobileHandleHovered = MobileScaleHandle.Inside(vec2(Ui()->MouseX(), Ui()->MouseY()));
		}
	}

	if(SelectedIndexNow >= 0 && m_DraggingElement < 0 && m_ContextElement < 0 && !Ui()->MouseButton(0))
	{
		const int Dx = int(Input()->KeyPress(KEY_RIGHT)) - int(Input()->KeyPress(KEY_LEFT));
		const int Dy = int(Input()->KeyPress(KEY_DOWN)) - int(Input()->KeyPress(KEY_UP));
		if(Dx || Dy)
		{
			const auto &Item = m_VisibleFrame.Elements()[SelectedIndexNow];
			auto &State = EnsureState(Item.m_Element);
			BeginUndoCapture();
			State.BeginCustomPosition(Item, *pUiScreen);
			const int Step = Input()->ShiftIsPressed() ? 10 : 1;
			if(Item.m_HorizontalPlacement != QmHudEditor::EHorizontalPlacement::DefaultPosition)
				State.m_PosXPermille += Dx * Step;
			State.m_PosYPermille += Dy * Step;
			ClampStateToScreen(State, Item.m_BaseWidth, Item.m_BaseHeight, Item.m_StateOffsetX, Item.m_StateOffsetY);
			m_DirtyLayout = true;
			CommitUndoCapture();
			SaveLayoutConfig();
		}
	}

	bool ShowDragGuideX = false;
	bool ShowDragGuideY = false;
	float DragGuideX = 0.0f;
	float DragGuideY = 0.0f;
	if(m_DraggingElement >= 0)
	{
		const bool MouseReleased = !Ui()->MouseButton(0) && Ui()->LastMouseButton(0);
		if(MouseReleased || InteractionFrameSkipped || FindVisibleElementIndex(static_cast<EHudEditorElement>(m_DraggingElement)) < 0)
		{
			m_DraggingElement = m_ResizeCorner = -1;
			m_DragGrabOffset = vec2(0.0f, 0.0f);
			CommitUndoCapture();
			if(m_DirtyLayout)
				SaveLayoutConfig();
		}
	}

	// 手机：先处理缩放把手，再处理拖动/选中。拖把手时不允许同时拖动元素。
	if(QmUiMobilePlatform())
	{
		if(m_MobileScaling && InteractionFrameSkipped)
		{
			// 可见元数据缺失期间不能沿用旧缩放起点；与旧拖动一样结束本次手势。
			m_MobileScaling = false;
			CommitUndoCapture();
			if(m_DirtyLayout)
				SaveLayoutConfig();
		}
		if(m_MobileScaling && MobileSelectedIndex < 0)
		{
			// 选中的元素中途消失（切 Spectate/换层）：必须退出缩放，否则永远挡住拖动。
			m_MobileScaling = false;
			CommitUndoCapture();
		}
		else if(m_MobileScaling && MobileSelectedIndex >= 0)
		{
			const SVisibleElement &Selected = m_VisibleFrame.Elements()[MobileSelectedIndex];
			SElementState &State = EnsureState(Selected.m_Element);
			const vec2 Center = {Selected.m_Rect.x + Selected.m_Rect.w * 0.5f, Selected.m_Rect.y + Selected.m_Rect.h * 0.5f};
			const float Distance = std::max(1.0f, length(vec2(Ui()->MouseX(), Ui()->MouseY()) - Center));
			State.BeginCustomPosition(Selected, *pUiScreen);
			State.m_ScalePercent = qm_mobile_touch::ScaledPercentByDistance(round_to_int(m_MobileScaleStartPercent), m_MobileScaleStartDistance, Distance, MIN_SCALE_PERCENT, MAX_SCALE_PERCENT);
			ClampStateToScreen(State, Selected.m_BaseWidth, Selected.m_BaseHeight, Selected.m_StateOffsetX, Selected.m_StateOffsetY);
			m_DirtyLayout = true;
			if(!Ui()->MouseButton(0))
			{
				m_MobileScaling = false;
				CommitUndoCapture();
				if(m_DirtyLayout)
					SaveLayoutConfig();
			}
		}
		else if(MobileHandleHovered && Ui()->MouseButtonClicked(0))
		{
			const SVisibleElement &Selected = m_VisibleFrame.Elements()[MobileSelectedIndex];
			SElementState &State = EnsureState(Selected.m_Element);
			const vec2 Center = {Selected.m_Rect.x + Selected.m_Rect.w * 0.5f, Selected.m_Rect.y + Selected.m_Rect.h * 0.5f};
			m_MobileScaling = true;
			BeginUndoCapture();
			m_MobileScaleStartPercent = static_cast<float>(State.m_HasCustom ? State.m_ScalePercent : 100);
			m_MobileScaleStartDistance = std::max(1.0f, length(vec2(Ui()->MouseX(), Ui()->MouseY()) - Center));
			m_DraggingElement = -1;
		}
		else if(HoveredIndex >= 0 && Ui()->MouseButtonClicked(0) && Ui()->ActiveItem() == nullptr)
		{
			m_MobileSelectedElement = static_cast<int>(m_VisibleFrame.Elements()[HoveredIndex].m_Element);
		}
	}

	if(HoveredIndex >= 0 && m_DraggingElement < 0 && !m_MobileScaling && Ui()->MouseButtonClicked(0) && Ui()->ActiveItem() == nullptr)
	{
		const EHudEditorElement Element = m_VisibleFrame.Elements()[HoveredIndex].m_Element;
		if(!HandleElementDoubleClick(Element))
		{
			m_DraggingElement = static_cast<int>(Element);
			const SVisibleElement &Visible = m_VisibleFrame.Elements()[HoveredIndex];
			const float GrabX = Visible.m_HorizontalPlacement == QmHudEditor::EHorizontalPlacement::TransformOrigin ? Visible.m_TargetUiRect.x : Visible.m_Rect.x;
			m_DragGrabOffset = vec2(Ui()->MouseX() - GrabX, Ui()->MouseY() - Visible.m_Rect.y);
			BeginUndoCapture();
		}
	}

	if(m_DraggingElement >= 0 && Ui()->MouseButton(0))
	{
		const int VisibleIndex = FindVisibleElementIndex(static_cast<EHudEditorElement>(m_DraggingElement));
		if(VisibleIndex >= 0)
		{
			const SVisibleElement &Visible = m_VisibleFrame.Elements()[VisibleIndex];
			SElementState &State = EnsureState(Visible.m_Element);
			State.BeginCustomPosition(Visible, *pUiScreen);
			if(m_ResizeCorner >= 0)
			{
				const vec2 Axis = m_ResizeStart - m_ResizeAnchor;
				const float Ratio = dot(Mouse - m_ResizeAnchor, Axis) / std::max(1.0f, dot(Axis, Axis));
				State.m_ScalePercent = std::clamp(round_to_int(m_ResizeStartScale * Ratio * 100), MIN_SCALE_PERCENT, MAX_SCALE_PERCENT);
				const float NewScale = State.Scale(true);
				const float Factor = NewScale / std::max(0.01f, Visible.m_Rect.h / std::max(0.01f, Visible.m_BaseHeight));
				const float NewWidth = Visible.m_Rect.w * Factor;
				const float NewHeight = Visible.m_Rect.h * Factor;
				m_DragGrabOffset = Mouse - m_ResizeAnchor + vec2((m_ResizeCorner & 1) ? 0 : NewWidth, (m_ResizeCorner & 2) ? 0 : NewHeight);
			}
			const float Scale = State.Scale(Visible.m_Scalable);
			const float Width = Visible.m_BaseWidth * Scale;
			const float Height = Visible.m_BaseHeight * Scale;
			const float VisibleOffsetX = Visible.m_StateOffsetX * Scale;
			const float VisibleOffsetY = Visible.m_StateOffsetY * Scale;
			const SAlignmentReferences References = BuildAlignmentReferences(Visible.m_Element);
			// 点锚定以固定的变换原点拖动，内容增减不会改变鼠标抓取的基准。
			if(Visible.m_HorizontalPlacement != QmHudEditor::EHorizontalPlacement::DefaultPosition)
			{
				const QmHudEditor::SSnapAxisResult SnapX = QmHudEditor::ResolveAxisSnapEx(Ui()->MouseX() - m_DragGrabOffset.x - VisibleOffsetX, Width, pUiScreen->x, pUiScreen->w, References.m_aXReferences.data(), References.m_XCount, VisibleOffsetX);
				ShowDragGuideX = SnapX.m_HasGuide;
				DragGuideX = SnapX.m_GuidePosition;
				State.m_PosXPermille = round_to_int(QmHudEditor::StoreAxisAnchor(SnapX.m_Position, Width, pUiScreen->x, pUiScreen->w, VisibleOffsetX) * POSITION_SCALE);
			}
			const QmHudEditor::SSnapAxisResult SnapY = QmHudEditor::ResolveAxisSnapEx(Ui()->MouseY() - m_DragGrabOffset.y - VisibleOffsetY, Height, pUiScreen->y, pUiScreen->h, References.m_aYReferences.data(), References.m_YCount, VisibleOffsetY);
			const float Y = SnapY.m_Position;
			ShowDragGuideY = SnapY.m_HasGuide;
			DragGuideY = SnapY.m_GuidePosition;
			State.m_PosYPermille = round_to_int(QmHudEditor::StoreAxisAnchor(Y, Height, pUiScreen->y, pUiScreen->h, VisibleOffsetY) * POSITION_SCALE);
			m_DirtyLayout = true;
		}
	}

	if(HoveredIndex >= 0)
	{
		const SVisibleElement &Visible = m_VisibleFrame.Elements()[HoveredIndex];
		SElementState &State = EnsureState(Visible.m_Element);
		int DeltaScale = 0;
		if(Visible.m_Scalable && Input()->KeyPress(KEY_MOUSE_WHEEL_UP))
			DeltaScale += 5;
		if(Visible.m_Scalable && Input()->KeyPress(KEY_MOUSE_WHEEL_DOWN))
			DeltaScale -= 5;
		if(DeltaScale != 0)
		{
			BeginUndoCapture();
			State.BeginCustomPosition(Visible, *pUiScreen);
			State.m_ScalePercent = std::clamp(State.m_ScalePercent + DeltaScale, MIN_SCALE_PERCENT, MAX_SCALE_PERCENT);
			ClampStateToScreen(State, Visible.m_BaseWidth, Visible.m_BaseHeight, Visible.m_StateOffsetX, Visible.m_StateOffsetY);
			m_DirtyLayout = true;
			CommitUndoCapture();
			SaveLayoutConfig();
		}
	}

	float PrevX0 = 0.0f;
	float PrevY0 = 0.0f;
	float PrevX1 = 0.0f;
	float PrevY1 = 0.0f;
	Graphics()->GetScreen(&PrevX0, &PrevY0, &PrevX1, &PrevY1);
	Graphics()->MapScreen(pUiScreen->x, pUiScreen->y, pUiScreen->x + pUiScreen->w, pUiScreen->y + pUiScreen->h);

	if(m_DraggingElement >= 0 && (ShowDragGuideX || ShowDragGuideY))
	{
		// 虚线淡色辅助线走公共绘制，和设置页名牌预览保持同一套线型与颜色。
		const ColorRGBA GuideColor = QmDragGuideColor();
		if(ShowDragGuideX)
			QmDrawDragGuideLine(Graphics(), DragGuideX, pUiScreen->y, DragGuideX, pUiScreen->y + pUiScreen->h, GuideColor);
		if(ShowDragGuideY)
			QmDrawDragGuideLine(Graphics(), pUiScreen->x, DragGuideY, pUiScreen->x + pUiScreen->w, DragGuideY, GuideColor);
	}

	for(size_t i = 0; i < m_VisibleFrame.Elements().size(); ++i)
	{
		const bool Hovered = static_cast<int>(i) == HoveredIndex;
		const bool Dragging = m_DraggingElement >= 0 && static_cast<int>(m_VisibleFrame.Elements()[i].m_Element) == m_DraggingElement;
		const auto &Item = m_VisibleFrame.Elements()[i];
		const bool Selected = static_cast<int>(Item.m_Element) == m_SelectedElement;
		if(Hovered || Dragging || Selected)
		{
			const int Index = static_cast<int>(Item.m_Element);
			char aInfo[160];
			if(Item.m_Scalable)
				str_format(aInfo, sizeof(aInfo), "%s   %d%%", apNames[Index], m_aElementStates[Index].m_ScalePercent);
			else
				str_copy(aInfo, apNames[Index]);
			const float Width = TextRender()->TextWidth(8.0f, aInfo) + 10.0f;
			const float Left = std::clamp(Item.m_Rect.x, pUiScreen->x, pUiScreen->x + std::max(0.0f, pUiScreen->w - Width));
			const float Top = Item.m_Rect.y > pUiScreen->y + 17.0f ? Item.m_Rect.y - 16.0f : Item.m_Rect.y + Item.m_Rect.h + 2.0f;
			CUIRect Caption{Left, std::min(Top, pUiScreen->y + pUiScreen->h - 14.0f), Width, 14.0f};
			DrawPanel(Caption, 7.0f);
			Label(Caption, aInfo, 8.0f, ResolveUiSurfaceForeground(PanelColor));
		}

		const ColorRGBA BorderColor = Theme.m_Accent.WithAlpha(Selected || Dragging ? 1.0f : Hovered ? 0.85f : 0.38f);
		DrawRoundedSurface(Ui(), Item.m_Rect, BorderColor.WithAlpha(Selected || Hovered ? 0.12f : 0.025f), BorderColor,
			std::min(5.0f, std::min(Item.m_Rect.w, Item.m_Rect.h) / 2), Selected || Hovered ? 1.0f : 0.6f);
		if(Selected && Item.m_Scalable)
		{
			for(int k = 0; k < 4; ++k)
			{
				const vec2 Pt = Corner(Item.m_Rect, k);
				CUIRect{Pt.x - 3, Pt.y - 3, 6, 6}.Draw(BorderColor, IGraphics::CORNER_ALL, 2);
			}
		}
	}

	const auto Button = [&](CUIRect Rect, const char *pLabel, bool Accent = false) {
		const bool Hot = Rect.Inside(Mouse) && m_DraggingElement < 0 && !m_MobileScaling;
		const ColorRGBA Fill = Accent ? Theme.m_Accent.WithAlpha(0.92f) : Hot ? Theme.m_Selected : ResolveConfiguredControlSurface();
		DrawRoundedSurface(Ui(), Rect, Fill, Hot ? Theme.m_Accent : Theme.m_Border, Rect.h / 2, 0.7f);
		Label(Rect, pLabel, 10.0f, ResolveUiSurfaceForeground(Fill, PanelColor));
		return Hot && Ui()->MouseButtonClicked(0);
	};
	DrawPanel(Toolbar, 15);
	const char *apActions[] = {Localize("Undo"), Localize("Redo"), Localize("Reset all"), Localize("Elements"), Localize("Done")};
	for(int i = 0; i < 5; ++i)
	{
		if(!Button({Toolbar.x + 5 + Slot * i, Toolbar.y + 4, Slot - 4, 22}, apActions[i], i == 4 || (i == 3 && m_ShowElementList)) || m_ContextElement >= 0)
			continue;
		if(i == 0)
			Undo();
		else if(i == 1)
			Redo();
		else if(i == 2)
		{
			BeginUndoCapture();
			ResetLayoutConfig();
			CommitUndoCapture();
		}
		else if(i == 3)
		{
			if(m_ShowElementList)
				m_ShowElementList = false;
			else
				SearchElements("");
		}
		else
			SetActive(false);
	}
	if(m_ShowElementList)
	{
		const float Width = std::min(488.0f, pUiScreen->w - 16);
		constexpr int Rows = (ELEMENT_COUNT + 1) / 2;
		const float Pitch = std::min(26.0f, (Toolbar.y - pUiScreen->y - 58) / Rows);
		const float Height = 44 + Rows * Pitch;
		CUIRect List{pUiScreen->Center().x - Width / 2, Toolbar.y - Height - 6, Width, Height};
		DrawPanel(List, 15);
		CUIRect Search{List.x + 10, List.y + 8, Width - 20, 21};
		s_ElementSearch.SetEmptyText(Localize("Search HUD elements"));
		Ui()->DoClearableEditBox(&s_ElementSearch, &Search, 10);
		m_ElementMatches = 0;
		const float Column = (Width - 24) / 2;
		for(int Id = 0; Id < ELEMENT_COUNT; ++Id)
		{
			if(s_ElementSearch.GetString()[0] && !str_utf8_find_nocase(apNames[Id], s_ElementSearch.GetString()))
				continue;
			auto &Entry = m_aElementStates[Id];
			const float X = List.x + 8 + (m_ElementMatches % 2) * (Column + 8);
			const float Y = List.y + 36 + (m_ElementMatches / 2) * Pitch;
			++m_ElementMatches;
			CUIRect Name{X, Y, Column - 32, Pitch - 3};
			const bool Visible = SelectedIndex(Id) >= 0;
			const bool Hot = Visible && Name.Inside(Mouse);
			if(Hot || m_SelectedElement == Id)
				Name.Draw(Theme.m_Selected, IGraphics::CORNER_ALL, 6);
			if(Hot && Ui()->MouseButtonClicked(0))
			{
				m_SelectedElement = Id;
				m_ShowElementList = false;
			}
			Name.VMargin(5, &Name);
			Label(Name, apNames[Id], 10.0f, ResolveUiSurfaceForeground(PanelColor).WithAlpha(Visible ? 1.0f : 0.58f), TEXTALIGN_ML);
			const auto Element = static_cast<EHudEditorElement>(Id);
			int *pFeature = Element == EHudEditorElement::PlayerBelow ? &ExDisplay::PlayerBelow :
				Element == EHudEditorElement::StatusBar ? &ExDisplay::StatusBar : nullptr;
			const bool Enabled = Entry.m_Enabled && (!pFeature || *pFeature);
			CUIRect Switch{X + Column - 29, Y + (Pitch - 16) / 2, 26, 13};
			const auto Style = ResolveUiToggleStyle(Theme, ResolveConfiguredControlSurface(), PanelColor, Enabled, true);
			Switch.Draw(Style.m_Track, IGraphics::CORNER_ALL, 6.5f);
			CUIRect{Switch.x + (Enabled ? 15 : 2), Switch.y + 2, 9, 9}.Draw(Style.m_Knob, IGraphics::CORNER_ALL, 4.5f);
			if(Switch.Inside(Mouse) && Ui()->MouseButtonClicked(0))
			{
				BeginUndoCapture();
				if(pFeature && !Enabled)
					*pFeature = 1;
				Entry.m_Enabled = !Enabled;
				CommitUndoCapture();
				SaveLayoutConfig();
			}
		}
		if(!m_ElementMatches)
			Ui()->DoLabel(&List, Localize("No results"), 11, TEXTALIGN_MC);
		if(!List.Inside(Mouse) && !Toolbar.Inside(Mouse) && Ui()->MouseButtonClicked(0))
			m_ShowElementList = false;
	}
	if(!m_ShowElementList && (s_ElementSearch.IsActive() || s_ElementSearch.GetString()[0]))
		CloseElementSearch(Ui());
	const int ContextIndex = SelectedIndex(m_ContextElement);
	if(ContextIndex >= 0)
	{
		const auto &Item = m_VisibleFrame.Elements()[ContextIndex];
		auto &State = EnsureState(Item.m_Element);
		const float X = m_ContextPos.x, Y = m_ContextPos.y;
		CUIRect Panel{X, Y, 144, Item.m_Scalable ? 172.0f : 100.0f};
		DrawPanel(Panel, 12);
		auto Slider = [&](int Id, float Top, const char *pTitle, int &Value, int Min, int Max) {
			CUIRect Bar{X + 5, Y + Top, 134, 18};
			if(Bar.Inside(Mouse) && Ui()->MouseButtonClicked(0))
			{
				BeginUndoCapture();
				m_ContextSlider = Id;
			}
			if(m_ContextSlider == Id && Ui()->MouseButton(0))
			{
				Value = Min + round_to_int((Max - Min) * std::clamp((Mouse.x - Bar.x) / Bar.w, 0.0f, 1.0f));
				m_DirtyLayout = true;
			}
			CUIRect Track = Bar;
			Track.HSplitBottom(2, nullptr, &Track);
			Track.Draw(ColorRGBA(1, 1, 1, 0.16f), IGraphics::CORNER_ALL, 1);
			CUIRect Fill = Track;
			Fill.w *= (Value - Min) / (float)(Max - Min);
			if(Fill.w > 0)
				Fill.Draw(Theme.m_Accent, IGraphics::CORNER_ALL, std::min(1.0f, Fill.w / 2));
			CUIRect{Track.x + Fill.w - 3, Track.y - 2, 6, 6}.Draw(Theme.m_ToggleKnob, IGraphics::CORNER_ALL, 3);
			char aLabel[96];
			str_format(aLabel, sizeof(aLabel), "%s  %d%%", pTitle, Value);
			Label(Bar, aLabel, 9.0f, ResolveUiSurfaceForeground(PanelColor));
		};
		const bool Toggle = Button({X + 5, Y + 5, 134, 18}, State.m_Enabled ? Localize("Enabled") : Localize("Disabled"), State.m_Enabled);
		Slider(0, 29, Localize("Opacity"), State.m_Opacity, 0, 100);
		const bool ResetPosition = Button({X + 5, Y + 53, 134, 18}, Localize("Reset position"));
		bool ResetScale = false, CenterElement = false;
		if(Item.m_Scalable)
		{
			Slider(1, 77, Localize("Scale"), State.m_ScalePercent, MIN_SCALE_PERCENT, MAX_SCALE_PERCENT);
			ResetScale = Button({X + 5, Y + 101, 134, 18}, Localize("Reset scale"));
			CenterElement = Button({X + 5, Y + 125, 134, 18}, Localize("Center element"));
		}
		if(m_ContextSlider >= 0 && !Ui()->MouseButton(0))
		{
			m_ContextSlider = -1;
			CommitUndoCapture();
			SaveLayoutConfig();
		}
		const bool Reset = Button({X + 5, Y + Panel.h - 23, 134, 18}, Localize("Reset element"), true);
		if(Reset || CenterElement || ResetScale || Toggle || ResetPosition)
		{
			BeginUndoCapture();
			if(Toggle)
				State.m_Enabled = !State.m_Enabled;
			else if(ResetPosition)
				State.m_HasCustom = false;
			else if(Reset)
				State = {};
			else if(CenterElement)
			{
				State.BeginCustomPosition(Item, *pUiScreen);
				const float Factor = State.Scale(Item.m_Scalable);
				const float Width = Item.m_BaseWidth * Factor;
				const float Height = Item.m_BaseHeight * Factor;
				const float OffsetX = Item.m_StateOffsetX * Factor;
				const float OffsetY = Item.m_StateOffsetY * Factor;
				State.m_PosXPermille = round_to_int(QmHudEditor::StoreAxisAnchor(pUiScreen->Center().x - Width * 0.5f - OffsetX, Width, pUiScreen->x, pUiScreen->w, OffsetX) * POSITION_SCALE);
				State.m_PosYPermille = round_to_int(QmHudEditor::StoreAxisAnchor(pUiScreen->Center().y - Height * 0.5f - OffsetY, Height, pUiScreen->y, pUiScreen->h, OffsetY) * POSITION_SCALE);
			}
			else
			{
				State.BeginCustomPosition(Item, *pUiScreen);
				State.m_ScalePercent = 100;
				ClampStateToScreen(State, Item.m_BaseWidth, Item.m_BaseHeight, Item.m_StateOffsetX, Item.m_StateOffsetY);
			}
			m_DirtyLayout = true;
			CommitUndoCapture();
			SaveLayoutConfig();
		}
		if(Reset || (!Panel.Inside(Mouse) && Ui()->MouseButtonClicked(0)))
			m_ContextElement = -1;
	}

	// 手机：选中的元素右下角画缩放把手，指示这里可以拖。
	if(QmUiMobilePlatform() && MobileSelectedIndex >= 0)
	{
		const SVisibleElement &Selected = m_VisibleFrame.Elements()[MobileSelectedIndex];
		const CUIRect Outline = {Selected.m_Rect.x - 1.0f, Selected.m_Rect.y - 1.0f, Selected.m_Rect.w + 2.0f, Selected.m_Rect.h + 2.0f};
		Outline.Draw(ColorRGBA(0.25f, 0.62f, 1.0f, 0.18f), IGraphics::CORNER_ALL, 4.0f);
		MobileScaleHandle.Draw(ColorRGBA(0.25f, 0.62f, 1.0f, 0.9f), IGraphics::CORNER_ALL, 6.0f);
		// 右下角三根斜线：各平台通用的「拖这里缩放」角标，不依赖某个图标语义。
		{
			Graphics()->LinesBegin();
			Graphics()->SetColor(1.0f, 1.0f, 1.0f, 0.95f);
			const vec2 Corner = {MobileScaleHandle.x + MobileScaleHandle.w - 5.0f, MobileScaleHandle.y + MobileScaleHandle.h - 5.0f};
			for(int i = 0; i < 3; i++)
			{
				const float Offset = 4.5f * i;
				const IGraphics::CLineItem Grip(Corner.x - 6.0f - Offset, Corner.y, Corner.x, Corner.y - 6.0f - Offset);
				Graphics()->LinesDraw(&Grip, 1);
			}
			Graphics()->LinesEnd();
		}
	}

	// 手机上是手指直接点，不画鼠标箭头。
	if(!QmUiMobilePlatform())
		RenderTools()->RenderCursor(Ui()->MousePos(), 24.0f);

	Graphics()->MapScreen(PrevX0, PrevY0, PrevX1, PrevY1);
	Ui()->FinishCheck();
	m_InteractionUiActive = false;
}
