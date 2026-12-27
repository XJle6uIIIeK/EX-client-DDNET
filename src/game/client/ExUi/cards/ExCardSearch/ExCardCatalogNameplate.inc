// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_deck_appearance_name_plate_hook_strength[] = {
		{Localizable("All"), nullptr, "全体"},
		{Localizable("Hook strength scope"), nullptr, "钩索强度范围"},
		{Localizable("Others"), nullptr, "他人"},
		{Localizable("Self"), nullptr, "自身"},
		{Localizable("Show hook strength icon indicator"), nullptr, "显示钩索强度图标"},
		{Localizable("Show hook strength number indicator"), nullptr, "显示钩索强度数值"},
		{Localizable("Size of hook strength icon and number indicator"), nullptr, "钩索强度图标与数值的大小"},
		{Localizable("Strong hook"), nullptr, "强钩"},
		{Localizable("Strong hook color"), nullptr, "强钩颜色"},
		{Localizable("Weak hook"), nullptr, "弱钩"},
		{Localizable("Weak hook color"), nullptr, "弱钩颜色"},
		{nullptr, "cl_nameplates_strong", nullptr},
		{nullptr, "cl_nameplates_strong_size", nullptr},
		{nullptr, "ex_nameplate_hook_strong_weak_scope", nullptr},
		{nullptr, "ex_nameplate_strong_hook_color", nullptr},
		{nullptr, "ex_nameplate_weak_hook_color", nullptr},
	};
	EX_CARD_SEARCH_REGISTER("deck:appearance-name-plate-hook-strength", deck_appearance_name_plate_hook_strength);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_deck_appearance_name_plate_key_presses[] = {
		{Localizable("All", "Show players' key presses"), nullptr, "全体", "Show players' key presses"},
		{Localizable("None", "Show players' key presses"), nullptr, "禁用", "Show players' key presses"},
		{Localizable("Others", "Show players' key presses"), nullptr, "他人", "Show players' key presses"},
		{Localizable("Own", "Show players' key presses"), nullptr, "自身", "Show players' key presses"},
		{Localizable("Show players' key presses"), nullptr, "显示按键"},
		{Localizable("Size of key press icons"), nullptr, "按键显示图标大小"},
		{nullptr, "cl_direction_size", nullptr},
		{nullptr, "cl_show_direction", nullptr},
	};
	EX_CARD_SEARCH_REGISTER("deck:appearance-name-plate-key-presses", deck_appearance_name_plate_key_presses);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_deck_appearance_name_plate_settings[] = {
		{Localizable("All", "Show name plates"), nullptr, "全体", "Show name plates"},
		{Localizable("Always show nameplates regardless of distance"), "cl_nameplates_always", "始终显示铭牌 始终显示名牌 铭牌常显 准星距离"},
		{Localizable("Clan plates size"), nullptr, "战队名称大小"},
		{Localizable("Client IDs size"), nullptr, "客户端 ID 大小"},
		{Localizable("Coords size"), nullptr, "坐标大小"},
		{Localizable("Current", "Show name plates"), nullptr, "当前角色", "Show name plates"},
		{Localizable("Name plates offset"), nullptr, "昵称距离"},
		{Localizable("Name plates size"), nullptr, "昵称大小"},
		{Localizable("None", "Show name plates"), nullptr, "无", "Show name plates"},
		{Localizable("Others", "Show name plates"), nullptr, "他人", "Show name plates"},
		{Localizable("Others and own", "Show name plates"), nullptr, "他人与自己的其他角色", "Show name plates"},
		{Localizable("Own characters", "Show name plates"), nullptr, "自己的角色", "Show name plates"},
		{Localizable("Show clan above name plates"), nullptr, "显示战队名称"},
		{Localizable("Show client IDs in name plates"), nullptr, "显示客户端 ID"},
		{Localizable("Show client IDs on a separate line"), nullptr, "客户端 ID 换行显示"},
		{Localizable("Show friend icon in name plates"), nullptr, "在昵称中显示好友图标"},
		{Localizable("Show name plates"), nullptr, "显示昵称"},
		{Localizable("Use team colors for name plates"), nullptr, "用队伍颜色显示昵称"},
		{nullptr, "cl_nameplates_clan", nullptr},
		{nullptr, "cl_nameplates_clan_size", nullptr},
		{nullptr, "cl_nameplates_coords_size", nullptr},
		{nullptr, "cl_nameplates_friendmark", nullptr},
		{nullptr, "cl_nameplates_ids", nullptr},
		{nullptr, "cl_nameplates_ids_seperate_line", nullptr},
		{nullptr, "cl_nameplates_ids_size", nullptr},
		{nullptr, "cl_nameplates_offset", nullptr},
		{nullptr, "cl_nameplates_size", nullptr},
		{nullptr, "cl_nameplates_teamcolors", nullptr},
		{nullptr, "ex_nameplate_show_scope", nullptr},
		{Localizable("Show country flags in nameplates"), "ex_nameplate_country", "在玩家昵称旁显示国旗"},
		{Localizable("Wi-Fi signal icon"), nullptr, "wifi ping сигнал"},
		{Localizable("Show ping"), "ex_nameplate_ping_circle", "在玩家昵称旁显示延迟颜色圆圈"},
		{Localizable("Show skin names in nameplate"), "ex_nameplate_skins", "在玩家昵称旁显示皮肤名"},
	};
	EX_CARD_SEARCH_REGISTER("deck:appearance-name-plate-settings", deck_appearance_name_plate_settings);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{

}
