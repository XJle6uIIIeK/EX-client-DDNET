// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr qm_card_registry::SCardSettingSearch s_aQmSearch_qm_better_scoreboard[] = {
		{Localizable("Better scoreboard"), nullptr, "更好的计分板"},
		{Localizable("Scroll mode"), nullptr, "滚动模式 满人服务器改用固定行高计分板，滚轮翻看其余玩家"},
		{Localizable("Scoreboard point check"), nullptr, "计分板积分检查"},
		{Localizable("Scoreboard playtime"), nullptr, "计分板游玩时间 累计小时 DDStats 计分板游玩时长 计分板累计小时"},
		{Localizable("Show scoreboard after death"), nullptr, "死亡后显示计分板"},
		{Localizable("Use the scoreboard cursor mode to scroll the list"), nullptr, "使用计分板光标模式滚动查看列表"},
		{Localizable("Show total playtime from DDStats instead of points in scoreboard"), nullptr, "计分板用总游戏时长替代分数"},
		{nullptr, "qm_better_scoreboard", nullptr},
		{nullptr, "qm_scoreboard_on_death", nullptr},
		{nullptr, "qm_scoreboard_points", nullptr},
		{nullptr, "qm_scoreboard_playtime", nullptr},
		{nullptr, "qm_scoreboard_scroll", nullptr},
	};
	QM_CARD_SEARCH_REGISTER("qm:better_scoreboard", qm_better_scoreboard);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr qm_card_registry::SCardSettingSearch s_aQmSearch_qm_block_words[] = {
		{Localizable("Behavior"), nullptr, "行为"},
		{Localizable("Both"), nullptr, "两者"},
		{Localizable("Console color"), nullptr, "控制台颜色"},
		{Localizable("Enable word filter list"), nullptr, "启用屏蔽词列表 过滤聊天敏感词 聊天屏蔽词"},
		{Localizable("Hide player messages"), nullptr, "隐藏玩家消息"},
		{Localizable("Literal"), nullptr, "字面"},
		{Localizable("Mode"), nullptr, "模式"},
		{Localizable("Regular expression"), nullptr, "正则表达式"},
		{Localizable("Replace mode"), nullptr, "替换模式"},
		{Localizable("Replacement chars"), nullptr, "替换字符"},
		{Localizable("Separate with commas"), nullptr, "用 , 分隔"},
		{Localizable("Show blocked words in console"), nullptr, "在控制台中显示被屏蔽的词语"},
		{Localizable("Use multi-char replacement based on word length"), nullptr, "根据词语长度使用多字符替换"},
		{Localizable("Word Filter"), nullptr, "屏蔽词"},
		{Localizable("Use public word filter"), nullptr, "公共屏蔽词 公共词库"},
		{Localizable("Public words: %d"), nullptr, "公共词数量：%d"},
		{Localizable("Updating public word list..."), nullptr, "正在更新公共词库..."},
		{Localizable("Public words match literal text in incoming player chat."), nullptr, "公共词按字面匹配收到的玩家聊天。"},
		{Localizable("Word list file"), nullptr, "词表文件"},
		{Localizable("%d words loaded"), nullptr, "已加载 %d 个词"},
		{Localizable("UTF-8 text, one word per line (max 2 MiB)."), nullptr, "UTF-8 文本，每行一个词（最大 2 MiB）。"},
		{nullptr, "qm_public_block_words", nullptr},
		{nullptr, "qm_block_words_action", nullptr},
		{nullptr, "qm_block_words_console_color", nullptr},
		{nullptr, "qm_block_words_enabled", nullptr},
		{nullptr, "qm_block_words_list", nullptr},
		{nullptr, "qm_block_words_file", "文件词表 读取文件 外部词库"},
		{nullptr, "qm_block_words_mode", nullptr},
		{nullptr, "qm_block_words_multi_replace", nullptr},
		{nullptr, "qm_block_words_replacement_char", nullptr},
		{nullptr, "qm_block_words_show_console", nullptr},
	};
	QM_CARD_SEARCH_REGISTER("qm:block_words", qm_block_words);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr qm_card_registry::SCardSettingSearch s_aQmSearch_qm_emoticons[] = {
		{Localizable("Emoticon projectile duration"), nullptr, "表情弹射时长"},
		{Localizable("Emoticon shadow"), nullptr, "表情阴影"},
		{Localizable("Launch emote key"), nullptr, "发射表情按键"},
		{Localizable("Show other players' large emoticons"), nullptr, "显示他人的超大表情"},
		{Localizable("Show other players' launched emoticons"), nullptr, "显示他人的发射表情"},
		{nullptr, "qm_emoticon_projectile_duration", nullptr},
		{nullptr, "qm_emoticon_shadow", nullptr},
		{nullptr, "qm_show_other_launch_emotes", nullptr},
		{nullptr, "qm_show_other_super_emotes", nullptr},
		{Localizable("Emoticon projectile duration"), "qm_emoticon_projectile_duration", "表情弹射时长"},
		{Localizable("Emoticon shadow"), "qm_emoticon_shadow", "表情阴影"},
	};
	QM_CARD_SEARCH_REGISTER("qm:emoticons", qm_emoticons);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr qm_card_registry::SCardSettingSearch s_aQmSearch_qm_friend_notify[] = {
		{Localizable("Auto greet friends entering map"), nullptr, "自动问候进图的好友"},
		{Localizable("Auto refresh server list"), nullptr, "自动刷新服务器列表"},
		{Localizable("Auto-follow delay"), nullptr, "自动跟随延迟 跨服跟随好友 自动跟好友换服"},
		{Localizable("Greeting text"), nullptr, "打招呼文本"},
		{Localizable("Large text announcement for friend joining"), nullptr, "大字播报进服好友"},
		{Localizable("Large text content"), nullptr, "大字文案"},
		{Localizable("Leave empty to disable"), nullptr, "留空以禁用"},
		{Localizable("Notify when friends come online"), nullptr, "好友上线提醒"},
		{Localizable("Please use %s as friend name"), nullptr, "请使用 %s 作为好友名称"},
		{Localizable("Refresh interval"), nullptr, "刷新间隔"},
		{Localizable("Show friends' last seen dates (DDStats)"), nullptr, "好友最近在线日期 DDStats 最后上号"},
		{nullptr, "qm_friend_last_seen", nullptr},
		{nullptr, "qm_friend_auto_follow_delay", nullptr},
		{nullptr, "qm_friend_enter_auto_greet", nullptr},
		{nullptr, "qm_friend_enter_broadcast", nullptr},
		{nullptr, "qm_friend_enter_broadcast_text", nullptr},
		{nullptr, "qm_friend_enter_greet_text", nullptr},
		{nullptr, "qm_friend_online_auto_refresh", nullptr},
		{nullptr, "qm_friend_online_notify", nullptr},
		{nullptr, "qm_friend_online_refresh_seconds", nullptr},
	};
	QM_CARD_SEARCH_REGISTER("qm:friend_notify", qm_friend_notify);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr qm_card_registry::SCardSettingSearch s_aQmSearch_qm_gores[] = {
		{Localizable("Auto enable in Gores mode"), nullptr, "Gores 模式自动启用"},
		{Localizable("Auto weapon switch"), nullptr, "自动切锤 Gores自动切锤 自动切锤切枪"},
		{Localizable("Auto-toggle fast input"), nullptr, "自动开关快速输入"},
		{Localizable("Auto-toggle fast input others"), nullptr, "自动开关快速输入其他玩家"},
		{Localizable("Disable after picking up other weapons"), nullptr, "拿到其他武器时停用"},
		{Localizable("Enable Gores mode"), nullptr, "启用 Gores 模式"},
		{Localizable("Gores mode key"), nullptr, "Gores 模式按键"},
		{Localizable("Hide guide lines"), nullptr, "隐藏辅助线"},
		{Localizable("Skip switch animation when hammering"), nullptr, "锤击时不播放切换武器动画"},
		{Localizable("Temporarily disable dummy hammering"), nullptr, "临时禁用分身锤"},
		{nullptr, "qm_gores", nullptr},
		{nullptr, "qm_gores_auto_enable", nullptr},
		{nullptr, "qm_gores_auto_weapon_switch", nullptr},
		{nullptr, "qm_gores_disable_dummy_hammer", nullptr},
		{nullptr, "qm_gores_disable_if_weapons", nullptr},
		{nullptr, "qm_gores_fast_input", nullptr},
		{nullptr, "qm_gores_fast_input_others", nullptr},
		{nullptr, "qm_gores_hide_guides", nullptr},
		{nullptr, "qm_gores_suppress_switch_anim", nullptr},
	};
	QM_CARD_SEARCH_REGISTER("qm:gores", qm_gores);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr qm_card_registry::SCardSettingSearch s_aQmSearch_qm_axiom_gores[] = {
		{Localizable("Moving block and freeze prediction (experimental)"), nullptr, "移动方块预测 移动水预测 延迟补偿"},
		{Localizable("Show moving tiles in entities"), nullptr, "在实体层显示移动方块 移动水"},
		{Localizable("Auto login Axiom server"), nullptr, "自动登录 Axiom 服务器账号 Axiom自动登录"},
		{Localizable("Axiom dummy password"), nullptr, "Axiom 分身密码"},
		{Localizable("Axiom main account password"), nullptr, "Axiom 主号密码"},
		{Localizable("Axiom website"), nullptr, "Axiom 官网"},
		{Localizable("Your account is your in-game name — register it on the Axiom website. Fill in the registered main and dummy passwords. This option does not register accounts."), nullptr, "账号即游戏内名字，请先在 Axiom 官网注册。分别填入主号与分身的注册密码；不会自动注册账号。"},
		{nullptr, "qm_axiom_auto_login", nullptr},
		{nullptr, "qm_axiom_dummy_login_password", nullptr},
		{nullptr, "qm_axiom_login_password", nullptr},
		{nullptr, "qm_axiom_quad_prediction", nullptr},
		{nullptr, "qm_moving_tiles_entities", nullptr},
	};
	QM_CARD_SEARCH_REGISTER("qm:axiom_gores", qm_axiom_gores);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr qm_card_registry::SCardSettingSearch s_aQmSearch_qm_gores_actor[] = {
		{Localizable("Emoticon ID"), "qm_freeze_chat_emoticon_id", "表情 ID"},
		{Localizable("Send emoticon in water"), "qm_freeze_chat_enabled", "水中发送表情 落水自动表情"},
		{nullptr, "qm_freeze_chat_emoticon", nullptr},
	};
	QM_CARD_SEARCH_REGISTER("qm:gores_actor", qm_gores_actor);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr qm_card_registry::SCardSettingSearch s_aQmSearch_qm_hj_assist[] = {
		{Localizable("Show dummy distance link"), "qm_dummy_distance_link", "本体 分身连线 fenshen lianxian 距离 钩索 分身距离连线 分身钩索距离"},
		{Localizable("Link style"), "qm_dummy_distance_link_style", "直线 水滴 shuidi droplet"},
		{Localizable("Auto switch to the tee that got unfrozen"), nullptr, "自动切换到解冻的 Tee"},
		{Localizable("Auto-lock after joining lockable team"), nullptr, "加入可锁定队伍后自动锁定 进队怎么自动锁队 进队自动锁队"},
		{Localizable("Auto unspec on unfreeze"), nullptr, "解冻自动取消旁观"},
		{Localizable("Auto unspec both tees when either is hammered awake"), nullptr, "任一方被锤醒时两个 Tee 都取消旁观"},
		{Localizable("Automatically close the current chat after waking from freeze"), nullptr, "从冻结状态中醒来自动关闭聊天框"},
		{Localizable("Fade spectators in water"), nullptr, "虚化水中的旁观者"},
		{Localizable("Auto-lock delay (seconds)"), nullptr, "自动锁定延迟（秒）"},
		{Localizable("Show wake-up popup on the other tee"), nullptr, "在另一侧 Tee 显示唤醒提示"},
		{Localizable("Spectator opacity"), nullptr, "旁观者透明度"},
		{nullptr, "qm_auto_close_chat_on_unfreeze", nullptr},
		{nullptr, "qm_auto_switch_on_unfreeze", nullptr},
		{nullptr, "qm_auto_team_lock", nullptr},
		{nullptr, "qm_auto_team_lock_delay", nullptr},
		{nullptr, "qm_auto_unspec_on_unfreeze", nullptr},
		{nullptr, "qm_auto_unspec_both_on_unfreeze", nullptr},
		{nullptr, "qm_freeze_wakeup_popup", nullptr},
		{nullptr, "qm_paused_spectator_alpha", nullptr},
		{nullptr, "qm_paused_spectator_fade", nullptr},
	};
	QM_CARD_SEARCH_REGISTER("qm:hj_assist", qm_hj_assist);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr qm_card_registry::SCardSettingSearch s_aQmSearch_qm_ime[] = {
		{Localizable("Auto manage IME while typing"), nullptr, "输入时自动管理 IME"},
		{Localizable("IME background color"), nullptr, "IME 背景颜色"},
		{Localizable("IME font size"), nullptr, "输入法字号"},
		{Localizable("IME selected text color"), nullptr, "输入法选中文字颜色"},
		{Localizable("IME selection background color"), nullptr, "输入法选中背景颜色"},
		{Localizable("IME text color"), nullptr, "输入法文字颜色"},
		{Localizable("New IME"), nullptr, "新版 IME"},
		{Localizable("IME appearance"), nullptr, "输入法外观 全屏打字看不到输入法 全屏输入法候选栏"},
		{nullptr, "qm_ime_auto_manage", nullptr},
		{nullptr, "qm_ime_bg_color", nullptr},
		{nullptr, "qm_ime_font_size", nullptr},
		{nullptr, "qm_ime_opacity", nullptr},
		{nullptr, "qm_ime_selected_color", nullptr},
		{nullptr, "qm_ime_selected_text_color", nullptr},
		{nullptr, "qm_ime_text_color", nullptr},
		{nullptr, "qm_new_ime", nullptr},
	};
	QM_CARD_SEARCH_REGISTER("qm:ime", qm_ime);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr qm_card_registry::SCardSettingSearch s_aQmSearch_qm_key_binds[] = {
		{Localizable("45° Aim"), nullptr, "45°瞄准"},
		{Localizable("DF"), nullptr, "DF"},
		{Localizable("Gap aim rescue"), nullptr, "瞄缝救人"},
		{Localizable("HDF"), nullptr, "HDF"},
		{Localizable("Left jump"), nullptr, "左跳"},
		{Localizable("Right jump"), nullptr, "右跳"},
	};
	QM_CARD_SEARCH_REGISTER("qm:key_binds", qm_key_binds);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr qm_card_registry::SCardSettingSearch s_aQmSearch_qm_mini_features[] = {
		{Localizable("Auto-accept team invites"), nullptr, "自动接受组队邀请"},
		{Localizable("Automatically fall back to the default asset when a custom asset sprite is fully transparent; turn off to keep blank sprites invisible (e.g. to hide effects)"), nullptr, "自定义资源的贴图全透明时自动回退到默认资源；关闭后空白贴图保持不可见（可用于屏蔽特效）"},
		{Localizable("Blank asset auto fallback"), nullptr, "空白资源自动回退 怎么隐藏雪花特效 空白材质 屏蔽雪花"},
		{Localizable("Color map tune zones by their tune zone number"), nullptr, "按 Tune Zone 编号给地图上的对应区块着色"},
		{Localizable("Enable repeat"), nullptr, "启用复读"},
		{Localizable("Hide input emoticon"), nullptr, "隐藏输入表情"},
		{Localizable("Hide server information on join"), nullptr, "进图时隐藏服务器信息"},
		{Localizable("Message merging"), nullptr, "消息合并"},
		{Localizable("Random emoticon"), nullptr, "随机表情"},
		{Localizable("Short server names"), nullptr, "短服务器名称"},
		{Localizable("Show Qm badge"), nullptr, "显示 Qm 标识"},
		{Localizable("Show tune zone colors"), nullptr, "显示 Tune Zone 颜色"},
		{Localizable("CP guide"), "qm_checkpoint_guide", "CP 引导 吃CP 检查点 传送 寻路 checkpoint guide"},
		{Localizable("Guide to nearby uncollected teleport checkpoints and warn near checkpoint teleporters"), nullptr, "引导补吃附近遗漏的传送检查点，接近检查点回传入口时提醒 漏踩CP怎么提示 漏踩检查点"},
		{Localizable("Show command completion in chat"), nullptr, "聊天中显示命令补全"},
		{Localizable("Chat emoji completion"), nullptr, "聊天表情补全"},
		{nullptr, "qm_auto_accept_team_invite", nullptr},
		{nullptr, "qm_blank_asset_fallback", nullptr},
		{nullptr, "qm_client_show_badge", nullptr},
		{nullptr, "qm_hide_join_server_info", nullptr},
		{nullptr, "qm_message_merge", nullptr},
		{nullptr, "qm_random_emote_on_hit", nullptr},
		{nullptr, "qm_repeat_enabled", nullptr},
		{nullptr, "qm_say_nopop", nullptr},
		{nullptr, "qm_short_server_names", nullptr},
		{nullptr, "qm_show_tune_zone_colors", nullptr},
	};
	QM_CARD_SEARCH_REGISTER("qm:mini_features", qm_mini_features);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr qm_card_registry::SCardSettingSearch s_aQmSearch_qm_pie_menu[] = {
		{Localizable("Add options below"), nullptr, "在下方加入选项"},
		{Localizable("Click a slice to set color"), nullptr, "点击扇区设置颜色"},
		{Localizable("Detection distance"), nullptr, "检测距离"},
		{Localizable("Drag options here to hide them"), nullptr, "把选项拖到这里以隐藏"},
		{Localizable("Drag options here to show them"), nullptr, "把选项拖到这里以显示"},
		{Localizable("Drag to the other list to hide this option"), nullptr, "拖到另一个列表即可隐藏该选项"},
		{Localizable("Drag to the other list to include this option"), nullptr, "拖到另一个列表即可包含该选项"},
		{Localizable("Enable pie menu"), nullptr, "启用饼菜单"},
		{Localizable("Example: A|B|C,D|E (C: main, D: dummy)"), nullptr, "示例：A|B|C,D|E（C 为本体，D 为分身）"},
		{Localizable("Follow server"), nullptr, "跨服跟随"},
		{Localizable("Following: %s"), nullptr, "正在跟随：%s"},
		{Localizable("Friend"), nullptr, "好友"},
		{Localizable("In pie menu"), nullptr, "饼菜单中"},
		{Localizable("Invite to team"), nullptr, "邀请组队"},
		{Localizable("Join team"), nullptr, "加入队伍"},
		{Localizable("Mention"), nullptr, "提及"},
		{Localizable("Not in pie menu"), nullptr, "未使用"},
		{Localizable("Opacity"), nullptr, "不透明度"},
		{Localizable("Pie menu effects"), nullptr, "饼菜单开合效果"},
		{Localizable("Pie menu highlight tint"), nullptr, "饼菜单选中色调"},
		{Localizable("Pie menu preview"), nullptr, "饼菜单预览"},
		{Localizable("Rename queue"), nullptr, "改名名单"},
		{Localizable("Spectate"), nullptr, "观战"},
		{Localizable("UI scale"), nullptr, "UI 大小"},
		{Localizable("View points"), nullptr, "查看积分"},
		{Localizable("Whisper"), nullptr, "私聊"},
		{nullptr, "qm_perf_auto_record", nullptr},
		{nullptr, "qm_pie_menu_color_copy_name", nullptr},
		{nullptr, "qm_pie_menu_color_copy_skin", nullptr},
		{nullptr, "qm_pie_menu_color_follow", nullptr},
		{nullptr, "qm_pie_menu_color_friend", nullptr},
		{nullptr, "qm_pie_menu_color_invite_team", nullptr},
		{nullptr, "qm_pie_menu_color_join_team", nullptr},
		{nullptr, "qm_pie_menu_color_mention", nullptr},
		{nullptr, "qm_pie_menu_color_score", nullptr},
		{nullptr, "qm_pie_menu_color_spectate", nullptr},
		{nullptr, "qm_pie_menu_color_swap", nullptr},
		{nullptr, "qm_pie_menu_color_whisper", nullptr},
		{nullptr, "qm_pie_menu_copy_name_enabled", nullptr},
		{nullptr, "qm_pie_menu_copy_skin_enabled", nullptr},
		{nullptr, "qm_pie_menu_effects", nullptr},
		{nullptr, "qm_pie_menu_enabled", nullptr},
		{nullptr, "qm_pie_menu_follow_enabled", nullptr},
		{nullptr, "qm_pie_menu_friend_enabled", nullptr},
		{nullptr, "qm_pie_menu_invite_team_enabled", nullptr},
		{nullptr, "qm_pie_menu_join_team_enabled", nullptr},
		{nullptr, "qm_pie_menu_max_distance", nullptr},
		{nullptr, "qm_pie_menu_mention_enabled", nullptr},
		{nullptr, "qm_pie_menu_opacity", nullptr},
		{nullptr, "qm_pie_menu_rename_queue", nullptr},
		{nullptr, "qm_pie_menu_scale", nullptr},
		{nullptr, "qm_pie_menu_score_enabled", nullptr},
		{nullptr, "qm_pie_menu_selected_color", nullptr},
		{nullptr, "qm_pie_menu_spectate_enabled", nullptr},
		{nullptr, "qm_pie_menu_swap_enabled", nullptr},
		{nullptr, "qm_pie_menu_whisper_enabled", nullptr},
	};
	QM_CARD_SEARCH_REGISTER("qm:pie_menu", qm_pie_menu);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr qm_card_registry::SCardSettingSearch s_aQmSearch_qm_qiafen[] = {
		{Localizable("Auto reply cooldown"), nullptr, "自动回复冷却"},
		{Localizable("Both sides of keyword rules must be filled"), nullptr, "关键词规则的两侧都必须填写"},
		{Localizable("Enable keyword reply"), nullptr, "启用关键词回复 关键词自动回复 触发词回复"},
		{Localizable("Keyword rules"), nullptr, "关键词规则"},
		{Localizable("Regex"), nullptr, "正则"},
		{Localizable("Rename"), nullptr, "重命名"},
		{Localizable("Reply content"), nullptr, "回复内容"},
		{Localizable("Reply with dummy"), nullptr, "使用分身回复"},
		{Localizable("Rule list"), nullptr, "规则列表"},
		{Localizable("Trigger limits"), nullptr, "触发限制"},
		{nullptr, "qm_auto_reply_cooldown", nullptr},
		{nullptr, "qm_keyword_reply_enabled", nullptr},
		{nullptr, "qm_keyword_reply_rules", nullptr},
		{nullptr, "qm_keyword_reply_use_dummy", nullptr},
		{Localizable("Auto reply"), nullptr, "自动回复"},
		{Localizable("Automatically reply to muted players"), "qm_auto_reply_muted", "对已屏蔽发言的玩家自动回复"},
		{Localizable("Automatically reply while the window is unfocused"), "qm_auto_reply_minimized", "切屏时自动回复"},
		{Localizable("I am away from the game window"), "qm_auto_reply_minimized_message", "我不在游戏窗口前"},
		{Localizable("I muted you"), "qm_auto_reply_muted_message", "我屏蔽你了"},
	};
	QM_CARD_SEARCH_REGISTER("qm:qiafen", qm_qiafen);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr qm_card_registry::SCardSettingSearch s_aQmSearch_qm_solo_split[] = {
		{Localizable("Lock team"), nullptr, "进入单刷模式时立即锁定双方队伍"},
		{Localizable("Auto-connect dummy"), nullptr, "自动连接分身"},
		{Localizable("Solo split enter key"), nullptr, "单刷模式进队按键"},
		{Localizable("Solo split key"), nullptr, "单刷模式按键 单人分身 一键分队"},
		{Localizable("One-key toggle"), nullptr, "一键轮换 单刷模式切换"},
		{Localizable("Separate enter and leave keys"), nullptr, "双按键切换 单刷模式进队出队"},
		{Localizable("Solo split toggle key"), nullptr, "单刷模式轮换按键"},
		{Localizable("Solo split leave key"), nullptr, "单刷模式出队按键"},
		{Localizable("Team when leaving solo split"), nullptr, "退出单刷时的队伍"},
		{nullptr, "qm_solo_split", nullptr},
		{nullptr, "qm_solo_split_enter", nullptr},
		{nullptr, "qm_solo_split_leave", nullptr},
		{nullptr, "qm_solo_split_link_dummy", nullptr},
		{nullptr, "qm_solo_split_restore_team", nullptr},
		{nullptr, "qm_solo_split_auto_team_lock", nullptr},
	};
	QM_CARD_SEARCH_REGISTER("qm:solo_split", qm_solo_split);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
namespace
{
	constexpr qm_card_registry::SCardSettingSearch s_aQmSearch_qm_translate[] = {
		{Localizable("API key"), nullptr, "API 密钥"},
		{Localizable("Advanced options"), nullptr, "高级选项"},
		{Localizable("Always translate"), nullptr, "始终翻译"},
		{Localizable("Auto concurrency: %d (smart default)"), nullptr, "自动并发数：%d（智能默认）"},
		{Localizable("Auto translate received messages"), nullptr, "自动翻译收到的聊天消息"},
		{Localizable("Auto translate sent messages"), nullptr, "自动翻译发送的聊天消息"},
		{Localizable("Concurrency (0 = auto)"), nullptr, "并发数（0 = 自动）"},
		{Localizable("Custom"), nullptr, "自定义"},
		{Localizable("Custom API key"), nullptr, "自定义 API 密钥"},
		{Localizable("Custom prompt template"), nullptr, "自定义提示词模板"},
		{Localizable("Custom…"), nullptr, "自定义…"},
		{Localizable("DeepSeek"), nullptr, "DeepSeek"},
		{Localizable("DeepSeek API key"), nullptr, "DeepSeek API 密钥"},
		{Localizable("Enable FTAPI auto-translate (may overload the service)"), nullptr, "启用 FTAPI 自动翻译（可能导致服务过载）"},
		{Localizable("Enable thinking mode (slower)"), nullptr, "启用思考模式（较慢）"},
		{Localizable("Endpoint"), nullptr, "端点"},
		{Localizable("Endpoint (optional)"), nullptr, "端点（可选）"},
		{Localizable("LLM provider"), nullptr, "LLM 提供商"},
		{Localizable("Leave empty to use default prompt"), nullptr, "留空使用默认提示词"},
		{Localizable("Make sure the backend supports OpenAI-compatible thinking parameters"), nullptr, "确保后端支持 OpenAI 兼容的思考参数"},
		{Localizable("Manual concurrency: %d"), nullptr, "手动并发数：%d"},
		{Localizable("Minimum match chars"), nullptr, "最少匹配字符数"},
		{Localizable("Model"), nullptr, "模型"},
		{Localizable("MyMemory needs no registration (anonymous daily quota)"), nullptr, "MyMemory 无需注册（匿名每日配额）"},
		{Localizable("OpenAI"), nullptr, "OpenAI"},
		{Localizable("OpenAI API key"), nullptr, "OpenAI API 密钥"},
		{Localizable("Original language for incoming and outgoing text"), nullptr, "接收与发送消息共用的原文语言"},
		{Localizable("Original message language"), nullptr, "原文语言"},
		{Localizable("Receive translation method"), nullptr, "接收翻译方式"},
		{Localizable("Region"), nullptr, "地域"},
		{Localizable("SecretId"), nullptr, "密钥 ID"},
		{Localizable("SecretKey"), nullptr, "密钥"},
		{Localizable("Send translation method"), nullptr, "发送翻译方式"},
		{Localizable("Target language ratio"), nullptr, "目标语言比例"},
		{Localizable("Tencent Cloud SecretId"), nullptr, "腾讯云密钥 ID"},
		{Localizable("Tencent Cloud SecretKey"), nullptr, "腾讯云密钥"},
		{Localizable("Thinking mode requires a reasoning model"), nullptr, "启用思考模式需要使用推理模型"},
		{Localizable("Translate only when needed"), nullptr, "仅在需要时翻译"},
		{Localizable("Translate only when not in target language"), nullptr, "仅在非目标语言时翻译"},
		{Localizable("Translate outgoing messages to"), nullptr, "发送消息译为"},
		{Localizable("Translate received messages to"), nullptr, "收到消息译为"},
		{Localizable("Translation service"), nullptr, "翻译服务"},
		{nullptr, "Shengyan", "声岩"},
		{Localizable("Built-in Shengyan LLM via QmClient service, no API key required."), nullptr, "内置 Shengyan 大模型翻译（经由 QmClient 服务代理，无需配置 API 密钥）。"},
		{Localizable("Zhipu AI"), nullptr, "智谱清言"},
		{Localizable("Zhipu API key"), nullptr, "智谱 API 密钥"},
		{Localizable("Zhipu free models allow only 1 concurrent request"), nullptr, "智谱免费模型只允许 1 个并发请求"},
		{Localizable("Allow FTAPI to auto-translate received chat messages. Busy chats can overload the free service. Outgoing auto-translation is controlled separately."), nullptr, "接收消息 FTAPI 自动翻译，发送自动翻译单独设置"},
		{Localizable("Show original text below translations"), nullptr, "下方显示原始信息 原始 原文 信息 字幕"},
		{nullptr, "qm_translate_auto", nullptr},
		{nullptr, "qm_translate_auto_mode", nullptr},
		{nullptr, "qm_translate_auto_outgoing", nullptr},
		{nullptr, "qm_translate_auto_outgoing_mode", nullptr},
		{nullptr, "qm_translate_backend", nullptr},
		{nullptr, "qm_translate_deepl_key", nullptr},
		{nullptr, "qm_translate_ftapi_auto_enable", nullptr},
		{nullptr, "qm_translate_libre_endpoint", nullptr},
		{nullptr, "qm_translate_libre_key", nullptr},
		{nullptr, "qm_translate_llm_concurrency", nullptr},
		{nullptr, "qm_translate_llm_enable_thinking", nullptr},
		{nullptr, "qm_translate_llm_endpoint_custom", nullptr},
		{nullptr, "qm_translate_llm_endpoint_deepseek", nullptr},
		{nullptr, "qm_translate_llm_endpoint_openai", nullptr},
		{nullptr, "qm_translate_llm_endpoint_zhipu", nullptr},
		{nullptr, "qm_translate_llm_key_custom", nullptr},
		{nullptr, "qm_translate_llm_key_deepseek", nullptr},
		{nullptr, "qm_translate_llm_key_openai", nullptr},
		{nullptr, "qm_translate_llm_key_zhipu", nullptr},
		{nullptr, "qm_translate_llm_model_custom", nullptr},
		{nullptr, "qm_translate_llm_model_deepseek", nullptr},
		{nullptr, "qm_translate_llm_model_openai", nullptr},
		{nullptr, "qm_translate_llm_model_zhipu", nullptr},
		{nullptr, "qm_translate_llm_provider", nullptr},
		{nullptr, "qm_translate_local_detect_min_chars", nullptr},
		{nullptr, "qm_translate_local_detect_ratio", nullptr},
		{nullptr, "qm_translate_outgoing_target", nullptr},
		{nullptr, "qm_translate_show_advanced", nullptr},
		{nullptr, "qm_translate_source", nullptr},
		{nullptr, "qm_translate_system_prompt", nullptr},
		{nullptr, "qm_translate_target", nullptr},
		{nullptr, "qm_translate_tc_endpoint", nullptr},
		{nullptr, "qm_translate_tc_region", nullptr},
		{nullptr, "qm_translate_tc_secret_id", nullptr},
		{nullptr, "qm_translate_tc_secret_key", nullptr},
		{Localizable("APP ID"), nullptr, "应用 ID"},
		{Localizable("Authentication"), nullptr, "认证方式"},
		{Localizable("Bearer API key"), nullptr, "Bearer API 密钥"},
		{Localizable("DeepL API quota depends on your subscription. Get an API key at deepl.com."), nullptr, "DeepL API 额度取决于订阅方案。请在 deepl.com 获取 API 密钥。"},
		{Localizable("Failed"), nullptr, "失败"},
		{Localizable("Local service without authentication"), nullptr, "本机服务，无需认证"},
		{Localizable("Send sampling and token limit parameters"), nullptr, "发送采样与 token 上限参数"},
		{Localizable("Success"), nullptr, "成功"},
		{Localizable("Testing translation..."), nullptr, "正在测试翻译…"},
		{Localizable("Thinking controls depend on the model server. Server defaults do not guarantee that thinking is disabled."), nullptr, "思考控制取决于模型服务。使用服务默认值不代表已关闭思考。"},
		{Localizable("Thinking parameters"), nullptr, "思考参数格式"},
		{Localizable("Translated/original text size"), nullptr, "译文字号 原文字号 下方 字号"},
		{Localizable("Translation diagnostics"), nullptr, "翻译诊断"},
		{Localizable("Use server defaults"), nullptr, "使用服务默认值"},
		{nullptr, "qm_chat_translation_size", nullptr},
		{nullptr, "qm_translate_baidu_app_id", nullptr},
		{nullptr, "qm_translate_baidu_key", nullptr},
		{nullptr, "qm_translate_llm_custom_auth", nullptr},
		{nullptr, "qm_translate_llm_custom_parameters", nullptr},
		{nullptr, "qm_translate_llm_custom_thinking", nullptr},
	};
	QM_CARD_SEARCH_REGISTER("qm:translate", qm_translate);
}

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。

// 声明式搜索索引：文案随所属卡片声明，静态初始化时自动注册。
