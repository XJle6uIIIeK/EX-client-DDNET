#include <test/support/ex_color_picker_ui_fixture.h>

class ExColorPickerPopup : public ex_ui_test::CColorPickerUiFixture
{
};

TEST_F(ExColorPickerPopup, CompactPopupKeepsLiveColorOnClose)
{
	Open();
	ASSERT_FALSE(HasFatalFailure());
	ASSERT_NE(PopupRect(), nullptr);
	EXPECT_LT(PopupRect()->h, 300.0f);
	const unsigned Initial = m_Color;
	Focus(m_Picker.m_HexInput);
	Paste(m_Picker.m_HexInput, "#ffaa3380");
	const unsigned Edited = m_Color;
	ASSERT_NE(Initial, Edited);
	Click(CloseButtonCenter());
	EXPECT_FALSE(m_Ui.IsPopupOpen(&m_Picker));
	EXPECT_EQ(Edited, m_Color);
}
