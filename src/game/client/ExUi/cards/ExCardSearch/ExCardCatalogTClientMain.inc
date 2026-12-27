// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_tclient_anti_latency_tools[] = {
		{Localizable("Anti Latency Tools"), nullptr, "延迟补偿工具"},
		{Localizable("Delay before reduction"), nullptr, "降低前延迟"},
		{Localizable("Dont predict other players if you are frozen"), nullptr, "被冻结时不预测其他玩家"},
		{Localizable("Frozen prediction margin"), nullptr, "冻结时预测量"},
		{Localizable("Maximum reduction"), nullptr, "最大降低量"},
		{Localizable("Reduce prediction while frozen"), nullptr, "冻结时降低预测量"},
		{Localizable("Use a fixed prediction margin while frozen"), nullptr, "冻结时使用固定预测量"},
		{nullptr, "ex_pred_margin_in_freeze", nullptr},
		{nullptr, "ex_pred_margin_in_freeze_amount", nullptr},
		{nullptr, "ex_remove_anti", nullptr},
		{nullptr, "ex_remove_anti_delay_ticks", nullptr},
		{nullptr, "ex_remove_anti_ticks", nullptr},
		{nullptr, "ex_unpred_others_in_freeze", nullptr},
	};
	EX_CARD_SEARCH_REGISTER("tclient:anti-latency-tools", tclient_anti_latency_tools);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_tclient_background_draw[] = {
		{Localizable(" seconds"), nullptr, "秒"},
		{Localizable(" seconds (never)"), nullptr, "秒 (不消失)"},
		{Localizable("Background Draw"), nullptr, "背景绘制"},
		{Localizable("Color"), nullptr, "颜色"},
		{Localizable("Draw where mouse is"), nullptr, "绘制鼠标所在位置"},
		{Localizable("Stroke fade time"), nullptr, "笔画消失时间"},
		{Localizable("Width"), nullptr, "宽度"},
		{nullptr, "ex_bg_draw_color", nullptr},
		{nullptr, "ex_bg_draw_fade_time", nullptr},
		{nullptr, "ex_bg_draw_width", nullptr},
	};
	EX_CARD_SEARCH_REGISTER("tclient:background-draw", tclient_background_draw);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_tclient_finish_name[] = {
		{Localizable("Attempt to change your name when near finish"), nullptr, "过终点前尝试改名"},
		{Localizable("Finish Name"), nullptr, "终点前改名"},
		{Localizable("Finish Name:"), nullptr, "恰分名称："},
		{nullptr, "ex_change_name_near_finish", nullptr},
		{nullptr, "ex_finish_name", nullptr},
	};
	EX_CARD_SEARCH_REGISTER("tclient:finish-name", tclient_finish_name);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_tclient_font[] = {
		{Localizable("(Follow Chinese font)"), nullptr, "（跟随中文字体）"},
		{Localizable("(Follow English font)"), nullptr, "（跟随英文字体）"},
		{Localizable("All items"), nullptr, "全部项目"},
		{Localizable("All typefaces"), nullptr, "全部书体"},
		{Localizable("CJK font weight:"), nullptr, "中日韩字体字重："},
		{Localizable("Chinese font:"), nullptr, "中文字体："},
		{Localizable("Default"), nullptr, "默认"},
		{Localizable("Download fonts from the internet instead of shipping them with the client"), nullptr, "从网络下载字体，而不是随客户端一起分发"},
		{Localizable("English font:"), nullptr, "英文字体："},
		{Localizable("Font"), nullptr, "字体"},
		{Localizable("Font store:"), nullptr, "字体商店："},
		{Localizable("Font weight:"), nullptr, "字体字重："},
		{Localizable("Icon symbols:"), nullptr, "图标符号："},
		{Localizable("Installed"), nullptr, "已安装"},
		{Localizable("Preview"), nullptr, "预览"},
		{Localizable("Japanese"), nullptr, "日语"},
		{Localizable("Korean"), nullptr, "韩语"},
		{Localizable("Chinese (Simplified)"), nullptr, "简体中文"},
		{Localizable("Chinese (Traditional)"), nullptr, "繁体中文"},
		{Localizable("Cyrillic"), nullptr, "西里尔文"},
		{Localizable("Greek"), nullptr, "希腊文"},
		{Localizable("Arabic"), nullptr, "阿拉伯文"},
		{Localizable("Font store"), nullptr, "字体商店"},
		{Localizable("Search online fonts…"), nullptr, "搜索在线字体…"},
		{Localizable("Sans-serif"), nullptr, "无衬线"},
		{Localizable("Serif"), nullptr, "衬线"},
		{Localizable("Display"), nullptr, "展示"},
		{Localizable("Handwriting"), nullptr, "手写"},
		{Localizable("Monospace"), nullptr, "等宽"},
		{Localizable("Not installed"), nullptr, "未安装"},
		{Localizable("Total fonts:"), nullptr, "字体总数："},
		{Localizable("Show system fonts"), nullptr, "显示系统字体"},
		{nullptr, "cl_text_entities_size", nullptr},
		{nullptr, "ex_custom_font", nullptr},
		{nullptr, "ex_custom_font_cjk", nullptr},
		{nullptr, "ex_custom_font_icons", nullptr},
		{nullptr, "ex_custom_font_weight", nullptr},
		{nullptr, "ex_custom_font_weight_cjk", nullptr},
	};
	EX_CARD_SEARCH_REGISTER("tclient:font", tclient_font);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_tclient_ghost_tools[] = {
		{Localizable("Ghost tools"), nullptr, "影子工具"},
		{Localizable("Hide ghosts of frozen players"), nullptr, "隐藏冻结玩家的影子"},
		{Localizable("Replay ghost sounds and effects"), nullptr, "影子回放音效 幽灵特效 回放音效"},
		{Localizable("Predicted ghost opacity"), nullptr, "预测影子不透明度"},
		{Localizable("Render ghosts as circles"), nullptr, "将影子渲染为圆圈"},
		{Localizable("Show unpredicted ghosts for other players"), nullptr, "显示其他玩家未预测的影子"},
		{Localizable("Swap ghosts with regular players"), nullptr, "交换影子与普通玩家"},
		{Localizable("Toggle ghost key"), nullptr, "切换影子键"},
		{Localizable("Unpredicted ghost opacity"), nullptr, "未预测影子不透明度"},
		{nullptr, "ex_hide_frozen_ghosts", nullptr},
		{nullptr, "ex_ghost_view_feedback", nullptr},
		{nullptr, "ex_pred_ghosts_alpha", nullptr},
		{nullptr, "ex_render_ghost_as_circle", nullptr},
		{nullptr, "ex_show_others_ghosts", nullptr},
		{nullptr, "ex_swap_ghosts", nullptr},
		{nullptr, "ex_unpred_ghosts_alpha", nullptr},
	};
	EX_CARD_SEARCH_REGISTER("tclient:ghost-tools", tclient_ghost_tools);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_tclient_hud[] = {
		{Localizable("TClient HUD"), nullptr, "TClient HUD"},
		{Localizable("Screen center line color"), nullptr, "屏幕中心线颜色"},
		{Localizable("Screen center line width"), nullptr, "屏幕中心线宽度"},
		{Localizable("Show position and angle (mini debug)"), nullptr, "显示位置和角度（小型调试）"},
		{Localizable("Show the screen center line"), nullptr, "显示屏幕中心线"},
		{nullptr, "ex_mini_debug", nullptr},
		{nullptr, "ex_show_center", nullptr},
		{nullptr, "ex_show_center_color", nullptr},
		{nullptr, "ex_show_center_width", nullptr},
	};
	EX_CARD_SEARCH_REGISTER("tclient:hud", tclient_hud);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_tclient_improved_anti_ping[] = {
		{Localizable("Negative stability buffer"), nullptr, "负稳定性缓冲 用于 Gores"},
		{Localizable("for Gores"), nullptr, "用于 Gores"},
		{Localizable("Optimistic prediction along stable direction"), nullptr, "沿稳定方向更乐观的预测"},
		{Localizable("Uncertainty duration"), nullptr, "不确定性持续时间"},
		{Localizable("Use new smoothing algorithm"), nullptr, "使用新的平滑算法"},
		{nullptr, "ex_antiping_improved", nullptr},
		{nullptr, "ex_antiping_negative_buffer", nullptr},
		{nullptr, "ex_antiping_stable_direction", nullptr},
		{nullptr, "ex_antiping_uncertainty_scale", nullptr},
	};
	EX_CARD_SEARCH_REGISTER("tclient:improved-anti-ping", tclient_improved_anti_ping);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_tclient_motion_blur[] = {
		{Localizable("Motion blur"), "ex_motion_blur", "motion blur"},
		{Localizable("Motion blur strength"), "ex_motion_blur_strength", "blur"},
	};
	EX_CARD_SEARCH_REGISTER("tclient:motion-blur", tclient_motion_blur);
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_tclient_client_visuals[] = {
		{Localizable("Show EX badge"), "ex_client_show_badge", "EXclient"},
		{Localizable("Detect RushieClient"), "ex_detect_rush", "rush"},
		{Localizable("BestClient (online player list)"), "ex_detect_best", "best"},
		{Localizable("Client icons in nameplates"), "ex_client_badges", "badges"},
		{Localizable("Client icons in scoreboard"), "ex_score_badges", "badges"},
	};
	EX_CARD_SEARCH_REGISTER("tclient:client-visuals", tclient_client_visuals);
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_tclient_key_input[] = {
		{Localizable("Snap Tap"), "ex_snap_tap", "snaptap"},
		{Localizable("Direction switch delay"), "ex_snap_tap_delay", "snap tap"},
		{Localizable("Sub-Tick aiming"), nullptr, "Sub-Tick 瞄准"},
		{nullptr, "cl_sub_tick_aiming", nullptr},
		{Localizable("Preserve short presses (Eternal Gores)"), "ex_input_debounce", nullptr},
	};
	EX_CARD_SEARCH_REGISTER("tclient:key-input", tclient_key_input);
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_tclient_input[] = {
		{Localizable("Separate hook prediction"), "ex_snow_input_hook_amount_enabled", nullptr},
		{Localizable("Hook prediction"), "ex_snow_input_hook_amount", nullptr},
		{Localizable("Prediction mode"), "ex_inputs", "best fast input snow next cloud saiko delta meow"},
		{Localizable("Amount"), nullptr, "预测量"},
		{Localizable("Auto margin"), nullptr, "自动边距"},
		{Localizable("Fast input (reduce visual latency)"), nullptr, "快速输入（降低视觉延迟）"},
		{Localizable("Fast input others"), nullptr, "快速输入其他玩家"},
		{Localizable("Input"), nullptr, "输入"},
		{nullptr, "ex_auto_margin", nullptr},
		{nullptr, "ex_fast_input", nullptr},
		{nullptr, "ex_fast_input_amount", nullptr},
		{nullptr, "ex_fast_input_others", nullptr},
	};
	EX_CARD_SEARCH_REGISTER("tclient:input", tclient_input);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_tclient_pet[] = {
		{Localizable("Pet"), nullptr, "宠物"},
		{Localizable("Pet Skin:"), nullptr, "宠物皮肤："},
		{Localizable("Pet alpha"), nullptr, "宠物透明度"},
		{Localizable("Pet size"), nullptr, "宠物大小"},
		{Localizable("Show the pet"), nullptr, "显示宠物"},
		{nullptr, "ex_pet_alpha", nullptr},
		{nullptr, "ex_pet_show", nullptr},
		{nullptr, "ex_pet_size", nullptr},
		{nullptr, "ex_pet_skin", nullptr},
	};
	EX_CARD_SEARCH_REGISTER("tclient:pet", tclient_pet);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_tclient_player_indicator[] = {
		{Localizable("Change indicator offset based on distance to other tees"), nullptr, "根据与其他 Tee 的距离更改指示器偏移量"},
		{Localizable("Hide indicator for tees on your screen"), nullptr, "其他玩家在屏幕内时隐藏指示器"},
		{Localizable("Indicator alive color"), nullptr, "指示器存活颜色"},
		{Localizable("Indicator in freeze color"), nullptr, "指示器冻结颜色"},
		{Localizable("Indicator max distance"), nullptr, "指示器最大距离"},
		{Localizable("Indicator max offset"), nullptr, "指示器最大偏移量"},
		{Localizable("Indicator min offset"), nullptr, "指示器最小偏移量"},
		{Localizable("Indicator offset"), nullptr, "指示器偏移量"},
		{Localizable("Indicator opacity"), nullptr, "指示器不透明度"},
		{Localizable("Indicator safe color"), nullptr, "指示器安全颜色"},
		{Localizable("Indicator size"), nullptr, "显示大小"},
		{Localizable("Only show after joining a team"), nullptr, "仅在加入队伍后显示"},
		{Localizable("Player indicator"), nullptr, "玩家指示器"},
		{Localizable("Render tiny tees instead of circles"), nullptr, "渲染成迷你 Tee 而不是圆圈"},
		{Localizable("Show %s group"), nullptr, "显示 %s 分组"},
		{Localizable("Show all warlist groups"), nullptr, "显示所有敌对群组"},
		{Localizable("Show any enabled Indicators"), nullptr, "开启玩家指示器"},
		{Localizable("Show only freeze Players"), nullptr, "仅显示冻结玩家"},
		{Localizable("Use warlist colors instead of regular colors"), nullptr, "使用敌对列表颜色而不是常规颜色"},
		{Localizable("Use warlist groups for indicator"), nullptr, "使用敌对列表作为指示器"},
		{nullptr, "ex_indicator_alive", nullptr},
		{nullptr, "ex_indicator_dead", nullptr},
		{nullptr, "ex_indicator_freeze", nullptr},
		{nullptr, "ex_indicator_hide_visible_tees", nullptr},
		{nullptr, "ex_indicator_inteam", nullptr},
		{nullptr, "ex_indicator_offset", nullptr},
		{nullptr, "ex_indicator_offset_max", nullptr},
		{nullptr, "ex_indicator_opacity", nullptr},
		{nullptr, "ex_indicator_radius", nullptr},
		{nullptr, "ex_indicator_tees", nullptr},
		{nullptr, "ex_indicator_variable_distance", nullptr},
		{nullptr, "ex_indicator_variable_max_distance", nullptr},
		{nullptr, "ex_player_indicator", nullptr},
		{nullptr, "ex_player_indicator_freeze", nullptr},
		{nullptr, "ex_warlist_indicator", nullptr},
		{nullptr, "ex_warlist_indicator_all", nullptr},
		{nullptr, "ex_warlist_indicator_colors", nullptr},
		{nullptr, "ex_warlist_indicator_enemy", nullptr},
		{nullptr, "ex_warlist_indicator_team", nullptr},
	};
	EX_CARD_SEARCH_REGISTER("tclient:player-indicator", tclient_player_indicator);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_tclient_rainbow[] = {
		{Localizable("Black"), nullptr, "黑色"},
		{Localizable("Pulse"), nullptr, "脉冲"},
		{Localizable("Rainbow"), nullptr, "彩虹"},
		{Localizable("Rainbow Tees"), "ex_rainbow_tees", "彩虹色 Tee"},
		{Localizable("Legacy team colors"), nullptr, "旧版队伍配色"},
		{Localizable("Rainbow hook"), nullptr, "彩虹色钩索"},
		{Localizable("Rainbow others"), nullptr, "将彩虹带给每个人！"},
		{Localizable("Rainbow speed"), nullptr, "颜色变化速度"},
		{Localizable("Rainbow weapons"), nullptr, "彩虹色武器"},
		{Localizable("Random"), nullptr, "随机"},
		{nullptr, "ex_rainbow_hook", nullptr},
		{nullptr, "ex_rainbow_mode", nullptr},
		{nullptr, "ex_rainbow_others", nullptr},
		{nullptr, "ex_rainbow_speed", nullptr},
		{nullptr, "ex_old_team_colors", nullptr},
		{nullptr, "ex_rainbow_weapon", nullptr},
		{Localizable("Also apply to dummy"), "ex_cycle_tee_hue_dummy", "同时应用到分身"},
		{Localizable("Cycle custom Tee hue"), "ex_cycle_tee_hue", "循环自定义 Tee 色调"},
		{Localizable("Hue speed"), "ex_cycle_tee_hue_speed", "变色速度"},
	};
	EX_CARD_SEARCH_REGISTER("tclient:rainbow", tclient_rainbow);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_tclient_tee_status_bar[] = {
		{Localizable("Maximum rows"), nullptr, "最大行数"},
		{Localizable("Only show after joining a team"), nullptr, "仅在加入队伍后显示"},
		{Localizable("Show tee status bar"), nullptr, "显示 Tee 状态栏"},
		{Localizable("Show the number of frozen tees"), nullptr, "显示冻结 Tee 的数量"},
		{Localizable("Show the number of tees still alive"), nullptr, "显示剩余存活 Tee 的数量"},
		{Localizable("Tee size"), nullptr, "Tee 大小"},
		{Localizable("Tee status bar"), nullptr, "Tee 状态栏"},
		{Localizable("Use custom skins instead of the ninja tee"), nullptr, "使用自定义皮肤代替忍者 Tee"},
		{nullptr, "ex_frozen_tees_hud", nullptr},
		{nullptr, "ex_frozen_tees_hud_skins", nullptr},
		{nullptr, "ex_frozen_tees_max_rows", nullptr},
		{nullptr, "ex_frozen_tees_only_inteam", nullptr},
		{nullptr, "ex_frozen_tees_size", nullptr},
		{nullptr, "ex_frozen_tees_text", nullptr},
	};
	EX_CARD_SEARCH_REGISTER("tclient:tee-status-bar", tclient_tee_status_bar);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_tclient_tile_outlines[] = {
		{Localizable("Overlay entities"), "cl_overlay_entities", "实体层透明度"},
		{Localizable("Deep freeze"), "ex_outline_deep_freeze", "深度冻结 深冻图块轮廓颜色"},
		{Localizable("Deep unfreeze"), nullptr, "深度解冻"},
		{Localizable("Freeze"), nullptr, "冻结"},
		{Localizable("Kill"), nullptr, "自杀"},
		{Localizable("Only show outlines in the entities layer"), nullptr, "仅在实体层中显示轮廓"},
		{Localizable("Show all enabled outlines"), nullptr, "显示所有启用的轮廓"},
		{Localizable("Solid"), nullptr, "纯色"},
		{Localizable("Tele"), nullptr, "传送轮廓"},
		{Localizable("Tile rounding"), "ex_entities_rounding", "rounded tiles rounded outlines"},
		{Localizable("Outer corners"), "ex_entities_rounding_mode", nullptr},
		{Localizable("Inner corners"), nullptr, nullptr},
		{Localizable("All corners"), nullptr, nullptr},
		{Localizable("Tile outlines"), nullptr, "墙体轮廓"},
		{Localizable("Unfreeze"), nullptr, "解冻"},
		{Localizable("Width", "Outlines"), nullptr, "宽度", "Outlines"},
		{nullptr, "ex_outline", nullptr},
		{nullptr, "ex_outline_color_deep_freeze", nullptr},
		{nullptr, "ex_outline_color_deep_unfreeze", nullptr},
		{nullptr, "ex_outline_color_freeze", nullptr},
		{nullptr, "ex_outline_color_kill", nullptr},
		{nullptr, "ex_outline_color_solid", nullptr},
		{nullptr, "ex_outline_color_tele", nullptr},
		{nullptr, "ex_outline_color_unfreeze", nullptr},
		{nullptr, "ex_outline_freeze", nullptr},
		{nullptr, "ex_outline_in_entities", nullptr},
		{nullptr, "ex_outline_kill", nullptr},
		{nullptr, "ex_outline_solid", nullptr},
		{nullptr, "ex_outline_tele", nullptr},
		{nullptr, "ex_outline_unfreeze", nullptr},
		{nullptr, "ex_outline_width_freeze", nullptr},
		{nullptr, "ex_outline_width_kill", nullptr},
		{nullptr, "ex_outline_width_solid", nullptr},
		{nullptr, "ex_outline_width_tele", nullptr},
		{nullptr, "ex_outline_width_unfreeze", nullptr},
	};
	EX_CARD_SEARCH_REGISTER("tclient:tile-outlines", tclient_tile_outlines);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_tclient_visual_effects[] = {
		{Localizable("All"), nullptr, "全体"},
		{Localizable("Blue"), nullptr, "蓝色"},
		{Localizable("Enable Jelly Tee"), nullptr, "启用 Q 弹 Tee 果冻变形 果冻弹跳"},
		{Localizable("Fake CTF flags"), nullptr, "伪 CTF 旗帜"},
		{Localizable("Jelly duration"), nullptr, "回弹时长"},
		{Localizable("Jelly others"), nullptr, "其他玩家也使用 Q 弹 Tee"},
		{Localizable("Jelly strength"), nullptr, "Q 弹强度"},
		{Localizable("None"), nullptr, "无"},
		{Localizable("Red"), nullptr, "红色"},
		{Localizable("Self"), nullptr, "自身"},
		{Localizable("Smaller tees"), nullptr, "小尺寸 Tee"},
		{Localizable("Tiny Tee Size"), nullptr, "迷你 Tee 大小"},
		{nullptr, "ex_fake_ctf_flags", nullptr},
		{nullptr, "ex_indicator_tees_size", nullptr},
		{nullptr, "ex_jelly_tee", nullptr},
		{nullptr, "ex_jelly_tee_duration", nullptr},
		{nullptr, "ex_jelly_tee_others", nullptr},
		{nullptr, "ex_jelly_tee_strength", nullptr},
		{nullptr, "ex_tiny_tees", nullptr},
		{nullptr, "ex_tiny_tees_others", nullptr},
	};
	EX_CARD_SEARCH_REGISTER("tclient:visual-effects", tclient_visual_effects);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_tclient_voting[] = {
		{Localizable(" min"), nullptr, "分钟"},
		{Localizable("Auto agree vote"), nullptr, "自动同意投票"},
		{Localizable("Auto map vote"), nullptr, "自动地图投票"},
		{Localizable("Auto reject vote"), nullptr, "自动拒绝投票"},
		{Localizable("Leave empty to disable"), nullptr, "留空以禁用"},
		{Localizable("Message to send in chat:"), nullptr, "要在聊天中发送的消息："},
		{Localizable("Minimum time"), nullptr, "最短时间"},
		{Localizable("Off"), nullptr, "关"},
		{Localizable("Voting"), nullptr, "投票"},
		{nullptr, "ex_auto_vote_when_far", nullptr},
		{nullptr, "ex_auto_vote_when_far_message", nullptr},
		{nullptr, "ex_auto_vote_when_far_time", nullptr},
	};
	EX_CARD_SEARCH_REGISTER("tclient:voting", tclient_voting);
}

namespace
{
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_tclient_particles[] = {
		{Localizable("Sparkles"), "ex_tee_effect", nullptr},
		{Localizable("Fire trail"), nullptr, nullptr},
		{Localizable("Orbit"), nullptr, nullptr},
	};
	EX_CARD_SEARCH_REGISTER("tclient:particles", tclient_particles);
	constexpr ex_card_registry::SCardSettingSearch s_aExSearch_tclient_statusbar[] = {
		{Localizable("Show status bar"), "ex_statusbar", nullptr},
		{Localizable("Hook angle"), nullptr, nullptr},
		{Localizable("Coordinates"), nullptr, nullptr},
	};
	EX_CARD_SEARCH_REGISTER("tclient:statusbar", tclient_statusbar);
}
