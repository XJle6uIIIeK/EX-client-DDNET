// 取色器弹窗的共享测试夹具：真实 UI 与弹层渲染，只替换输入设备、时钟和 GPU。
// 文本输入与调色板生命周期两个功能域共用这里的输入、开窗与坐标辅助。
#ifndef TEST_SUPPORT_QM_COLOR_PICKER_UI_FIXTURE_H
#define TEST_SUPPORT_QM_COLOR_PICKER_UI_FIXTURE_H

#include <engine/keys.h>

#include <game/client/ui_scrollregion.h>

#include <test/support/qm_real_ui_fixture.h>
#include <test/support/qm_ui_test_client.h>
#include <test/support/qm_ui_test_input.h>

#include <string>
#include <vector>

namespace qm_ui_test
{
	class CColorPickerUiFixture : public CRealUiFixture
	{
	protected:
		qm_ui_test::CTestInput m_Input;
		qm_ui_test::CTestUiClient m_Client;
		CUi::SColorPickerPopupContext m_Picker;
		unsigned m_Color = 0;

		IInput *UiInput() override { return &m_Input; }
		IClient *UiClient() override { return &m_Client; }

		void Frame()
		{
			m_Client.AdvanceFrame();
			m_Ui.Update();
			m_Ui.RenderPopupMenus();
		}

		// 需要在指定位置点击时使用：坐标是屏幕逻辑像素，转换与真实窗口一致。
		void FrameAt(vec2 Position, bool Pressed)
		{
			const vec2 Pixels = Position * vec2(m_Ui.Graphics()->WindowWidth(), m_Ui.Graphics()->WindowHeight()) / m_Ui.Screen()->Size();
			const vec2 Delta = Pixels - m_Ui.UpdatedMousePos();
			m_Ui.OnCursorMove(Delta.x, Delta.y);
			m_Input.m_HeldKey = Pressed ? KEY_MOUSE_1 : 0;
			Frame();
		}

		void Click(const vec2 &Position)
		{
			// 热项来自上一帧渲染：先把指针移过去，再按下，否则这一次点击仍按旧位置判定。
			FrameAt(Position, false);
			FrameAt(Position, true);
			FrameAt(Position, false);
		}

		void PressKey(int Key)
		{
			IInput::CEvent Event{};
			Event.m_Flags = IInput::FLAG_PRESS;
			Event.m_Key = Key;
			ASSERT_TRUE(m_Ui.OnInput(Event));
			Frame();
		}

		void TypeText(const char *pText)
		{
			IInput::CEvent Event{};
			Event.m_Flags = IInput::FLAG_TEXT;
			str_copy(Event.m_aText, pText);
			ASSERT_TRUE(m_Ui.OnInput(Event));
		}

		void Open(bool Alpha = true, bool AlphaPercent = false)
		{
			g_Config.m_QmColorPickerShape = CUi::SColorPickerPopupContext::SHAPE_SQUARE;
			m_Picker.m_ColorMode = CUi::SColorPickerPopupContext::MODE_RGBA;
			m_Picker.m_Alpha = Alpha;
			m_Picker.m_AlphaPercent = AlphaPercent;
			m_Picker.m_RgbaColor = ColorRGBA(55.0f / 255.0f, 1.0f, 1.0f / 255.0f, 1.0f);
			m_Picker.m_HslaColor = color_cast<ColorHSLA>(m_Picker.m_RgbaColor);
			m_Picker.m_HsvaColor = color_cast<ColorHSVA>(m_Picker.m_HslaColor);
			m_Color = m_Picker.m_HslaColor.Pack(Alpha);
			m_Picker.m_pHslaColor = &m_Color;
			m_Ui.ShowPopupColorPicker(0.0f, 0.0f, &m_Picker);
			Frame();
			ASSERT_TRUE(m_Ui.IsPopupOpen(&m_Picker));
		}

		void Focus(CLineInput &Input)
		{
			m_Ui.SetActiveItem(&Input);
			Frame();
			ASSERT_TRUE(Input.IsActive());
		}

		void Paste(CLineInput &Input, const char *pText)
		{
			Input.SelectAll();
			m_Input.m_Clipboard = pText;
			m_Input.m_Modifier = true;
			IInput::CEvent Event{};
			Event.m_Flags = IInput::FLAG_PRESS;
			Event.m_Key = KEY_V;
			const bool Handled = m_Ui.OnInput(Event);
			m_Input.m_Modifier = false;
			ASSERT_TRUE(Handled);
			Frame();
		}

		void Blur(CLineInput &Input)
		{
			m_Ui.ReleaseActiveTextInput(&Input);
			Frame();
			EXPECT_FALSE(Input.IsActive());
		}

		void ClearText(CLineInput &Input)
		{
			Input.SelectAll();
			PressKey(KEY_BACKSPACE);
		}

		// 持久化合同：工作副本与配置串解析结果逐项一致（名字 + 打包颜色）。
		const CUIRect *PopupRect() const
		{
			const CUIRect *pPopup = m_Ui.GetPopupMenuRect(&m_Picker);
			if(pPopup == nullptr)
				ADD_FAILURE() << "取色器弹窗未打开";
			return pPopup;
		}

		vec2 CloseButtonCenter() const
		{
			const CUIRect *pPopup = PopupRect();
			if(pPopup == nullptr)
				return vec2(-1.0e6f, -1.0e6f);
			const float Inset = m_Ui.PopupMenuContentInset() * 0.5f;
			const float TitleHeight = 15.0f;
			return {pPopup->x + pPopup->w - Inset - TitleHeight * 0.5f, pPopup->y + Inset + TitleHeight * 0.5f};
		}

		// 页签行：0=HSVA、1=RGBA、2=HSLA、3=OKLCH；右端 46px 是方图/色环切换。
		vec2 ModeTabCenter(int ModeIndex) const
		{
			const CUIRect *pPopup = PopupRect();
			if(pPopup == nullptr)
				return vec2(-1.0e6f, -1.0e6f);
			const float Inset = m_Ui.PopupMenuContentInset() * 0.5f;
			const float TabTop = pPopup->y + Inset + 15.0f + 6.0f;
			return {pPopup->x + Inset + ModeIndex * (42.0f + 2.0f) + 21.0f, TabTop + 7.5f};
		}

		vec2 ShapeToggleCenter() const
		{
			const CUIRect *pPopup = PopupRect();
			if(pPopup == nullptr)
				return vec2(-1.0e6f, -1.0e6f);
			const float Inset = m_Ui.PopupMenuContentInset() * 0.5f;
			const float TabTop = pPopup->y + Inset + 15.0f + 6.0f;
			return {pPopup->x + pPopup->w - Inset - 23.0f, TabTop + 7.5f};
		}
	};
}

#endif
