// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_ex_water_hammer[] = {
		{Localizable("Highlight held hammer and hook inputs while frozen"), "ex_water_hammer_highlight", "水域卡锤卡钩高亮 冻结 卡锤 卡钩 按键显示 冻结卡锤高亮 冻结卡钩高亮"},
		{Localizable("Stuck input display scope"), "ex_water_input_scope", "卡锤 卡钩 显示范围"},
		{Localizable("Own", "Stuck input display scope"), nullptr, "自己的 本体 分身"},
		{Localizable("Others", "Stuck input display scope"), nullptr, "别人的 其他玩家"},
		{Localizable("All", "Stuck input display scope"), nullptr, "全部的"},
		{Localizable("Show hammer icon"), "ex_water_hammer_icon", "卡锤 锤子 图标"},
		{Localizable("Show hook icon"), "ex_water_hook_icon", "卡钩 钩子 图标"},
		{Localizable("Pressed hammer icon color"), "ex_water_hammer_color", "卡锤 按下 图标 颜色"},
		{Localizable("Pressed hook icon color"), "ex_water_hook_color", "卡钩 钩索 按下 图标 颜色"},
	};
	EX_CARD_SEARCH_REGISTER("ex:water_hammer", ex_water_hammer);
}
