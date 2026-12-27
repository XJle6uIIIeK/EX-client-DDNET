// 验证真实 UI fixture 的进程级共享文字渲染：重复用例不重复加载字体，但文本功能可用。
#include <game/client/ExUi/UiSurface.h>
#include <game/client/ui.h>

#include <test/support/ex_real_ui_fixture.h>

namespace
{
	class ExRealUiFixtureReuse : public ex_ui_test::CRealUiFixture
	{
	};
}

TEST_F(ExRealUiFixtureReuse, SharedTextRenderLoadsFontsOncePerProcess)
{
	// Bundle 创建时只允许加载一次字体；后续每个用例复用同一 TextRender 实例。
	const ex_ui_test::CSharedRealUiText *pBundle = ex_ui_test::SharedRealUiTextForTest();
	ASSERT_NE(pBundle, nullptr);
	EXPECT_EQ(pBundle->m_LoadFontsCalls, 1);
	const auto *pAgain = ex_ui_test::SharedRealUiTextForTest();
	ASSERT_EQ(pAgain, pBundle);
	EXPECT_EQ(pAgain->m_LoadFontsCalls, 1);
}

TEST_F(ExRealUiFixtureReuse, SharedTextRenderStaysUsableAcrossTests)
{
	const ex_ui_test::CSharedRealUiText *pBundle = ex_ui_test::SharedRealUiTextForTest();
	ASSERT_NE(pBundle, nullptr);
	EXPECT_EQ(pBundle->m_LoadFontsCalls, 1);
	EXPECT_EQ(m_Ui.TextRender(), pBundle->m_pText.get());
	// 与既有 popup 测试相同的文字入口：确认共享 TextRender 仍能真实测宽。
	ITextRender *pTextRender = m_Ui.TextRender();
	ASSERT_NE(pTextRender, nullptr);
	EXPECT_GT(pTextRender->TextWidth(12.0f, "Hello"), 0.0f);
}
