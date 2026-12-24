// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr qm_card_registry::SCardSettingSearch s_aQmSearch_deck_tclient_bind_wheel_editor[] = {
		{Localizable("Trigger key"), nullptr, "触发键 绑定键 +bindwheel"},
		{Localizable("Center the cursor when opening the wheel"), "ex_reset_bindwheel_mouse", "鼠标归中"},
		{Localizable("Name"), nullptr, "名称"},
		{Localizable("Command"), nullptr, "命令 add_bindwheel"},
		{Localizable("Add bind"), nullptr, "新建"},
		{Localizable("Remove bind"), nullptr, "删除"},
		{Localizable("Override selected"), nullptr, "保存"},
	};
	QM_CARD_SEARCH_REGISTER("deck:tclient-bind-wheel-editor", deck_tclient_bind_wheel_editor);
}
