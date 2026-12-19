#include "search_answers.h"

#include <base/str.h>

#include <algorithm>
#include <new>
#include <stdexcept>
#include <string>
#include <utility>

namespace qm_search_answers
{

	const std::vector<SAnswer> &Answers()
	{
		// 参考作者的 Q&A.md，按当前卡片和命令整理；不在运行时读取或修改原文。
		static const std::vector<SAnswer> s_vAnswers = {
			{"scoreboard-cursor", "Scoreboard cursor",
				"Bind the scoreboard cursor in Controls, then press the key with the scoreboard open.",
				{"Курсор в таблице счёта", "计分板怎么呼出鼠标？", "计分板鼠标", "计分板光标", "计分板呼出鼠标", "toggle_scoreboard_cursor"},
				{"deck:controls-miscellaneous"}, "bind key toggle_scoreboard_cursor"},
			{"notifications", "Notification bubbles",
				"Adjust the notification panel or disable server and echo alerts separately.",
				{"Всплывающие уведомления", "右边黑黑的气泡怎么调整？", "右边黑黑气泡", "右边气泡", "黑色气泡", "黑黑气泡", "右侧通知", "通知栏", "系统提示"}, {"qm:hud_notifications"}},
			{"screenshots", "Where are screenshots saved?",
				"Open the screenshots folder in the client data directory.",
				{"Где лежат снимки экрана?", "截图保存在哪里？", "截图", "截屏", "screenshots"}, {}, nullptr, "screenshots"},
			{"performance", "Game stutters",
				"Enable qm_perf 1 in F1, reproduce the stutter and check dumps/QmClient_Perf.",
				{"Игра тормозит", "客户端卡顿应该怎么排查？", "卡顿", "卡卡", "掉帧", "性能日志", "性能排查", "调试模式", "帧数低", "fps低", "qm_perf", "qm_perf_auto_record"}, {}, nullptr, "dumps/QmClient_Perf"},
			{"bind-status", "Held keys and dummy indicators",
				"Hide individual indicators in DDRace HUD Pro.",
				{"Индикаторы клавиш и дамми", "HUD 的卡键和分身状态在哪里关？", "卡键状态", "卡锤状态", "分身状态", "分身同步状态", "hud卡键", "ddracehudpro"}, {"qm:bind_status_hud"}},
			{"repeat", "Repeat a chat message",
				"Enable repeat, bind it in chat controls and press the key twice.",
				{"Повтор сообщения", "复读怎么用？", "复读", "复读按键", "repeat"}, {"qm:mini_features", "deck:controls-chat"}},
			{"game-sound", "No game sound",
				"Check master and game volume, background muting and the system mixer.",
				{"Нет звука в игре", "游戏没有声音怎么办？", "游戏没声音", "游戏没有声音", "游戏声音", "游戏音量", "主音量", "没声音", "没有声音"}, {"deck:sound-toggle", "deck:sound-volume"}},
			{"music-sound", "No music",
				"Check the external player or adjust menu music in Sound.",
				{"Не слышно музыку", "音乐没有声音怎么办？", "音乐没声音", "音乐没有声音", "音乐听不到", "音乐音量", "没声音", "没有声音"}, {"deck:sound-volume"}},
			{"lyrics", "Missing lyrics",
				"Check player compatibility and media integration. Some players require a specific version.",
				{"Нет текста песни", "放歌时灵动岛为什么没有歌词？", "歌词", "灵动岛歌词", "没有歌词", "不显示歌词", "歌名", "歌曲信息", "smtc", "网易云"}, {"qm:lyrics", "qm:dynamic_island"}},
			{"spectator-eye", "Spectator icon",
				"The island at the top can display spectator information instead of the HUD icon.",
				{"Значок наблюдателя", "旁观的小眼睛去哪里了？", "旁观眼睛", "旁观小眼睛", "小眼睛", "旁观提示"}, {"qm:dynamic_island"}},
			{"spectate-key", "Spectator controls",
				"Bind +spectate under miscellaneous controls. Replace key with your preferred key.",
				{"Управление наблюдением", "旁观模式选人的按键是什么？", "旁观选人", "旁观模式按键", "旁观按键", "+spectate"}, {"deck:controls-miscellaneous"}, "bind key \"+spectate\""},
			{"server-info", "Missing server message",
				"Check the server information panel and set cl_motd_time to a positive value.",
				{"Нет сообщения сервера", "服务器信息不显示怎么办？", "服务器信息", "进图信息", "motd", "cl_motd_time"}, {"qm:mini_features"}, "cl_motd_time 10"},
			{"translation", "Chat translation",
				"Choose the translation service and target language in the translation settings.",
				{"Перевод чата", "聊天翻译怎么用？", "翻译", "聊天翻译", "翻译服务", "翻译测试"}, {"qm:translate"}},
			{"octagonal-aim", "Eight-way aiming",
				"Adjust the example key, mouse distance and sensitivity to match your settings.",
				{"Восемь направлений прицела", "八角定位的 bind 是什么？", "八角定位", "八角定位bind", "八角定位绑定", "八角", "45度瞄准", "45°瞄准", "45度定位"}, {"qm:bind_editor", "deck:controls-mouse"}, "bind <key> \"+toggle cl_mouse_max_distance 2 330; +toggle inp_mousesens 1 114\""},
			{"held-keys", "Stuck keys",
				"Check continuous input binds and dummy controls. Hiding indicators only changes the HUD.",
				{"Залипание клавиш", "卡键是什么？", "卡键", "卡键是什么意思", "什么是卡键", "卡锤", "卡钩", "卡方向", "持续按键"}, {"deck:controls-movement", "deck:controls-dummy", "qm:bind_status_hud"}},
			{"crash", "Game crash",
				"Record the version, map and last actions. Check dumps/QmClient_Crash for reports.",
				{"Вылет игры", "游戏崩溃了怎么办？", "游戏崩溃", "游戏崩溃了", "客户端崩溃", "崩溃", "闪退", "崩溃报告", "crash"}, {}, nullptr, "dumps/QmClient_Crash"},
			{"steam-start", "Start Steam automatically",
				"Enable automatic startup in Steam integration and restart the client.",
				{"Автозапуск Steam", "怎么启动 QmClient 的同时拉起 Steam？", "启动qmclient的同时拉起steam", "同时拉起steam", "自动启动steam", "拉起steam", "qm_steam_auto_launch", "steam自动启动", "联动steam"}, {"qm:steam"}, "qm_steam_auto_launch 1"},
			{"bug-report", "Report a bug",
				"Include the version, steps, expected result and what happened. Attach a screenshot if possible.",
				{"Сообщить об ошибке", "有 BUG 怎么办？", "有bug", "bug", "bug反馈", "反馈bug", "反馈问题", "报告问题", "功能异常"}, {}},
			{"hammer-double-sound", "Double hammer sound",
				"Disable predicted events in DDNet settings.",
				{"Двойной звук молотка", "为什么锤人的声音有两遍？", "锤人的声音有两遍", "锤人声音两遍", "锤子声音重复", "锤人双重声音", "锤人两次声音", "锤人重音", "锤子音效两遍"}, {"deck:ddnet-gameplay"}, "cl_predict_events 0"},

			// 经作者确认的常用设置与资源问答。
			{"hook-countdown", "Hook countdown",
				"Turn off the original island style and enable the hook timer.",
				{"Таймер крюка", "钩子倒计时怎么开？", "钩子倒计时", "钩索倒计时", "钩子计时", "钩链倒计时", "钩子圆环", "qm_hook_countdown"}, {"qm:dynamic_island"}, "qm_hook_countdown 1"},
			{"skin-colors", "Skin colors",
				"Enable custom colors in Tee and set body and feet separately.",
				{"Цвета скина", "怎么给皮肤调色？", "给皮肤调色", "皮肤调色", "皮肤颜色", "身体颜色", "脚部颜色", "自定义颜色", "皮肤改色"}, {"deck:tee-identity"}},
			{"audio-packs", "Sound packs",
				"Get sound packs from QQ group 1076765929 (join answer: 栖梦QimenG). Extract to the audio folder and select a pack in Sound.",
				{"Звуковые пакеты", "音效有什么用、怎么使用、在哪里下载？", "音效", "音效有啥用", "音效有什么用", "音效怎么使用", "音效怎么用", "音效在哪下", "音效下载", "音频包", "音效包", "音效包放哪里", "替换音效", "下载音效", "音效群"}, {"deck:sound-audio-pack"}, nullptr, "audio"},
			{"chat-export", "Exported chat logs",
				"Open qmclient/content/chat_logs in the data directory.",
				{"Экспорт чата", "导出的聊天记录在哪里？", "导出的聊天记录", "聊天记录导出", "导出聊天记录", "导出聊天", "聊天记录保存位置", "聊天记录文件夹", "聊天导出目录", "聊天记录在哪里", "聊天记录在哪", "聊天记录"}, {}, nullptr, "qmclient/content/chat_logs"},
			{"tee-status-bar", "Hide player portraits",
				"Disable the tee status bar to hide the row of portraits.",
				{"Скрыть портреты игроков", "顶部一排皮肤头像怎么关掉？", "顶部头像", "上面一排皮肤", "顶部一排皮肤", "上面一排头像", "皮肤栏", "头像栏", "队友头像", "玩家头像栏", "Tee状态栏", "冻结状态栏", "这一类皮肤", "qm_frozen_tees_hud"}, {"tclient:tee-status-bar"}, "qm_frozen_tees_hud 0"},
			{"player-ids", "Hide player IDs",
				"Turn off player numbers in nameplate settings.",
				{"Скрыть номера игроков", "名字前面的数字可以关掉吗？", "名字前面的数字", "聊天数字", "玩家编号", "玩家ID", "名字前面的冒号", "关闭ID", "聊天ID", "聊天名字前面的数字", "客户端ID", "cl_show_ids"}, {"deck:appearance-hud-ddrace"}, "cl_show_ids 0"},
			{"super-emote", "Large emotes",
				"Use the emote command shown below.",
				{"Большие эмоции", "可以一直发大表情的指令是什么？", "大表情", "发大表情", "大表情指令", "大表情命令", "一直发大表情", "大表情绑定", "无需蓄力", "不蓄力发大表情", "super_emote"}, {"qm:emoticons"}, "bind key \"super_emote 0\""},

			// 原版 DDNet 的常用操作。
			{"player-name", "Change name and clan",
				"Edit the player details in Tee. Check which character is selected.",
				{"Сменить имя и клан", "怎么修改游戏名字和战队？", "改名", "修改名字", "游戏名字", "改战队", "修改战队", "分身名字", "player_name"}, {"deck:player-identity"}},
			{"skins", "Change skin",
				"Choose your character and select a skin in Tee.",
				{"Сменить скин", "怎么更换角色皮肤？", "换皮肤", "更换皮肤", "角色皮肤", "皮肤放哪里", "自定义皮肤", "皮肤列表"}, {"deck:tee-skin-list"}, nullptr, "skins"},
			{"dummy", "Connect a dummy",
				"Connect the dummy from the game menu and assign its controls.",
				{"Подключить дамми", "如何连接和控制分身？", "分身", "连接分身", "控制分身", "分身同步", "切换分身", "dummy_connect", "dummy_disconnect"}, {"deck:controls-dummy"}, "dummy_connect"},
			{"mouse-sensitivity", "Mouse sensitivity",
				"Adjust in-game sensitivity under mouse controls.",
				{"Чувствительность мыши", "鼠标灵敏度在哪里调？", "鼠标灵敏度", "灵敏度", "鼠标太快", "鼠标太慢", "准心距离", "inp_mousesens"}, {"deck:controls-mouse"}},
			{"entities", "Show entities",
				"Adjust the entity overlay or bind its toggle.",
				{"Показать сущности", "怎么开启实体层？", "实体层", "显示实体层", "地图实体", "实体层透明度", "cl_overlay_entities"}, {"qm:entity_overlay", "deck:controls-miscellaneous"}, "bind key \"toggle cl_overlay_entities 0 100\""},
			{"demo-recording", "Record demos",
				"Start recording in the game menu and open recordings in Demos.",
				{"Запись демо", "怎么录制和查看游戏回放？", "录制回放", "游戏回放", "录像", "录demo", "demo", "自动录制", "回放文件", "stoprecord"}, {"deck:general-recording", "deck:ddnet-demo"}, "record", "demos"},
			{"hook-line", "Hook line",
				"Adjust hook collision display or bind +showhookcoll.",
				{"Линия крюка", "钩子辅助线怎么开？", "钩子辅助线", "钩线", "钩子碰撞线", "钩索辅助线", "+showhookcoll"}, {"deck:controls-movement", "deck:appearance-hook-collision-main"}, "bind key \"+showhookcoll\""},
			{"team-chat", "Team chat",
				"Bind team chat separately in chat controls.",
				{"Командный чат", "怎么发队伍聊天？", "队伍聊天", "队内聊天", "团队聊天", "公共聊天", "聊天按键"}, {"deck:controls-chat"}, "bind key \"+show_chat; chat team\""},
			{"bind-basics", "Bind a key",
				"In F1, enter bind followed by the key and the command.",
				{"Назначить клавишу", "bind 命令怎么用？", "bind", "bind怎么用", "按键绑定", "绑定命令", "key替换", "bind里的key", "组合绑定"}, {"qm:bind_editor", "qm:bind_overview"}, "bind key \"+jump\""},
			{"unbind", "Remove a bind",
				"In F1, use unbind followed by the key name.",
				{"Убрать бинд", "怎么取消一个按键绑定？", "取消绑定", "删除绑定", "解除绑定", "清除绑定", "unbind"}, {"qm:bind_editor", "qm:bind_overview"}, "unbind key"},

			// TClient 的常用工具。
			{"tc-bind-wheel", "Bind wheel",
				"Add a name and a command, then assign a key to the bind wheel.",
				{"Круговое меню биндов", "TC 绑定菜单怎么用？", "绑定轮盘", "绑定菜单", "轮盘", "tc轮盘", "tc绑定轮盘", "tclient轮盘", "bindwheel", "+bindwheel", "+bindmenu"}, {"deck:tclient-bind-wheel-editor"}, "bind key \"+bindwheel\""},
			{"tc-warlist", "War list",
				"Manage names and groups under War List in EXclient.",
				{"Список врагов", "TC 敌对列表怎么用？", "敌对列表", "战争列表", "warlist", "tc敌对列表", "拉黑玩家", "敌对颜色"}, {"deck:tclient-warlist"}},
			{"tc-profiles", "Profiles",
				"Select which player settings to save before creating a profile.",
				{"Профили", "TC 配置方案能保存什么？", "配置方案", "身份预设", "保存身份", "切换身份", "profiles", "tc配置", "tc配置方案"}, {"deck:tclient-profiles"}},
			{"tc-rainbow", "Rainbow colors",
				"Use rainbow settings to select effects and speed.",
				{"Радужные цвета", "TC 彩虹颜色在哪里设置？", "彩虹", "彩虹颜色", "彩虹钩子", "彩虹皮肤", "tc彩虹", "rainbow"}, {"tclient:rainbow"}},
			{"tc-font", "Change font",
				"Select an available font in font settings.",
				{"Сменить шрифт", "怎么更换客户端字体？", "字体", "换字体", "中文字体", "字体商店", "字体字重", "tc字体", "tclient字体"}, {"tclient:font"}},

			// QmClient 的其他常用功能。
			{"chat-bubble", "Chat bubbles",
				"Disable overhead messages in chat bubble settings.",
				{"Облачка чата", "头顶的聊天气泡怎么关？", "聊天气泡", "头顶气泡", "头顶聊天", "漫画气泡", "气泡"}, {"qm:chat_bubble"}},
			{"friend-code", "Share friends",
				"Use the friend list export and import controls.",
				{"Поделиться списком друзей", "好友列表怎么备份或分享？", "好友码", "备份好友", "好友备份", "分享好友", "导入好友", "导出好友", "好友列表备份"}, {"qm:friend_notify"}},
			{"duo-practice-rescue", "Practice rescue",
				"Enable rescue for both frozen characters in practice mode.",
				{"Спасение в тренировке", "自己和分身都冻住了，怎么自动 /r？", "双人练习", "自动救援", "双冻", "自动/r", "qm_duo_practice_auto_rescue"}, {"deck:controls-fast-practice"}},
			{"fast-practice", "Quick practice",
				"Adjust timing and ghost visibility in quick practice settings.",
				{"Быстрая тренировка", "快速练习怎么计时、怎么隐藏主世界影子？", "快速练习", "练习计时", "主世界影子", "影子透明度", "练习绑定", "分支世界", "练习重开"}, {"deck:controls-fast-practice"}},
			{"self-kill", "Prevent accidental kills",
				"Configure protection for the kill key.",
				{"Защита от случайного самоубийства", "怎么防止误按自杀键？", "自杀保护", "防误杀", "误按自杀", "自杀键", "自杀不了", "按k没反应"}, {"qm:self_kill_protection"}},
			{"coordinates", "Show coordinates",
				"Enable coordinates and alignment hints in the display settings.",
				{"Показать координаты", "怎么显示坐标和对齐提示？", "坐标", "对齐提示", "x对齐", "自己坐标", "他人坐标"}, {"qm:coords"}},
			{"steam-path", "Steam path",
				"Check the configured Steam executable path.",
				{"Путь к Steam", "自动启动时找不到 Steam 怎么办？", "找不到steam", "steam路径", "steam没启动", "steam启动失败", "qm_steam_client_path"}, {"qm:steam"}},
			{"steam-playtime", "Steam playtime",
				"Check Steam integration and launch the game through Steam.",
				{"Время игры в Steam", "Steam 为什么没有记录游戏时长？", "steam时长", "steam游戏时长", "steam不计时", "steam没记录时间", "steam不显示游戏中"}, {"qm:steam"}},

			{"follow-friend", "Follow friends",
				"Enable server following for the selected friend.",
				{"Следовать за другом", "怎么自动跟着好友换服务器？", "跨服跟随好友", "好友换服跟着走", "自动跟好友换服"}, {"qm:friend_notify"}},
			{"edit-audio", "Replace individual sounds",
				"Select the effect to replace in the sound pack editor.",
				{"Заменить отдельные звуки", "怎么只换钩子、锤子或跳跃的声音？", "音频包编辑器", "单独换钩子声音", "替换锤子音效", "换跳跃音"}, {"deck:sound-audio-pack"}},
			{"edit-assets", "Combine asset packs",
				"Choose individual parts from different packs in the asset editor.",
				{"Объединить наборы текстур", "怎么把两个材质包的部件拼在一起？", "材质编辑器", "拼材质包", "给贴图改色", "混搭材质"}, {}},
			{"blank-assets", "Hide snow effects",
				"Use a transparent texture for the effect in the asset editor.",
				{"Скрыть снег", "怎么用空白材质隐藏雪花特效？", "怎么隐藏雪花特效", "空白材质", "屏蔽雪花", "透明贴图"}, {"qm:mini_features"}, "qm_blank_asset_fallback 0"},
			{"solo-split", "Split teams",
				"Set separate teams for the player and dummy in solo split settings.",
				{"Разные команды", "怎么让本体和分身一键各进一个队？", "单人分身", "分身单刷", "一键分队", "本体分身各进一队"}, {"qm:solo_split"}, "bind key qm_solo_split"},
			{"zen", "Focus mode",
				"Choose which HUD elements to hide and bind focus mode.",
				{"Режим концентрации", "跑图时怎么一键隐藏聊天、名牌和特效？", "禅模式", "专注模式", "跑图隐藏聊天"}, {"qm:focus_mode"}},
			{"gores-weapons", "Gores weapon switching",
				"Configure hammer and gun switching in Gores settings.",
				{"Смена оружия в Gores", "Gores 怎么自动切锤切枪？", "Gores自动切锤", "自动切锤切枪", "Gores自动切枪"}, {"qm:gores"}},
			{"axiom-login", "Axiom login",
				"Review automatic login options in Axiom Gores settings.",
				{"Вход в Axiom", "进 Axiom 服务器怎么自动登录？", "Axiom自动登录", "自动登录Axiom", "Axiom分身密码"}, {"qm:axiom_gores"}},
			{"scoreboard-stats", "Scoreboard statistics",
				"Choose points or playtime in scoreboard settings.",
				{"Статистика в таблице", "怎么看计分板上别人的积分或累计小时？", "计分板游玩时长", "计分板查分", "队友玩了多少小时", "计分板累计小时"}, {"qm:better_scoreboard"}},
			{"dummy-window", "Dummy mini view",
				"Enable the dummy preview and adjust its size.",
				{"Окно дамми", "怎么看小窗口里的分身画面？", "分身小窗", "分身画中画", "小窗口看分身"}, {"qm:dummy_miniview"}},
			{"dummy-link", "Dummy hook range",
				"Enable the link indicator to see the distance to your dummy.",
				{"Дистанция до дамми", "怎么看分身还在不在钩索距离内？", "分身距离连线", "分身钩得到吗", "分身钩索距离"}, {"qm:hj_assist"}},
			{"input-overlay", "Show inputs",
				"Choose keyboard, mouse and press counters in the input overlay.",
				{"Показать нажатия", "屏幕上怎么显示键盘鼠标和按键次数？", "按键显示", "按键回显", "显示按键次数", "键鼠叠加"}, {"qm:input_overlay"}},
			{"tee-trails", "Tee trails",
				"Enable trails and adjust their length and color.",
				{"След персонажа", "怎么让 Tee 移动时留下拖尾？", "角色拖尾", "移动拖尾", "人物拖尾"}, {"tclient:tee-trails"}},
			{"jelly", "Jelly effect",
				"Enable jelly animation and adjust its strength.",
				{"Эффект желе", "怎么让角色像果冻一样回弹？", "果冻变形", "果冻Tee", "果冻弹跳", "角色回弹"}, {"qm:skin_appearance"}},
			{"skin-outline", "Skin outline",
				"Enable the skin outline and choose its color.",
				{"Контур скина", "怎么给 Tee 的皮肤加一圈轮廓？", "皮肤描边", "皮肤轮廓", "角色描边"}, {"qm:skin_appearance"}},
			{"team-glow", "Team glow",
				"Enable the glow effect for teammates.",
				{"Свечение команды", "怎么让组队的 Tee 发光？", "队伍光晕", "队伍发光", "组队光环"}, {"deck:tee-glow"}},
			{"skin-queue", "Skin rotation",
				"Add skins to the queue and choose when to switch.",
				{"Чередование скинов", "怎么定时换皮肤或进图随机换皮肤？", "皮肤轮换", "定时换皮肤", "进图随机换肤"}, {"deck:tee-skin-queue"}},
			{"map-preview", "Map preview",
				"Open a map preview from the browser and switch the entity overlay as needed.",
				{"Предпросмотр карты", "怎么不进服就预览地图和实体层？", "地图预览", "不进服看地图", "预览整张地图"}, {}},
			{"map-tags", "Map tags",
				"Edit tags for the selected map in the map library.",
				{"Метки карт", "怎么给地图加标签？", "地图标签", "给地图打标签", "社区地图标签"}, {"deck:general-client"}},
			{"demo-video", "Export demo as MP4",
				"Select the demo and use video rendering if available in this build.",
				{"Экспорт демо в MP4", "录好的 Demo 怎么导出成 MP4？", "怎么把回放导出成视频", "回放转视频", "Demo转MP4", "导出回放视频"}, {}},
			{"pose-photo", "Group photo",
				"Set the resolution and entity overlay before taking a photo.",
				{"Групповое фото", "怎么拍高清或带实体层的皮肤合影？", "高清合影截图", "合影超采样", "Pose渲染", "皮肤合照"}, {}},
			{"team-lock", "Lock team",
				"Enable automatic locking after joining a team.",
				{"Закрыть команду", "加入队伍后怎么自动锁队？", "进队怎么自动锁队", "进队自动锁队", "自动锁队"}, {"qm:hj_assist"}},
			{"team-invite", "Team invites",
				"Adjust automatic acceptance of team invitations.",
				{"Приглашения в команду", "怎么自动接受组队邀请？", "自动接受组队邀请", "自动进邀请队伍"}, {}, "qm_auto_accept_team_invite 1"},
			{"word-filter", "Word filter",
				"Edit the chat filter list and choose how matches are displayed.",
				{"Фильтр слов", "怎么过滤聊天里的敏感词？", "过滤聊天敏感词", "聊天屏蔽词"}, {"qm:block_words"}},
			{"streamer", "Streamer mode",
				"Choose which player names and skins to hide while streaming.",
				{"Режим стримера", "直播时怎么隐藏路人的名字和皮肤？", "直播隐藏路人", "直播隐私", "主播模式"}, {"qm:streamer"}},
			{"keyword-reply", "Keyword replies",
				"Add a keyword and the reply in automatic chat responses.",
				{"Ответ по ключевому слову", "怎么让别人发特定词时自动回复？", "关键词自动回复", "触发词回复", "恰分", "别人发特定词时自动回复"}, {"qm:qiafen"}},
			{"player-pie", "Player action wheel",
				"Assign the player menu key and use it over a player.",
				{"Меню действий с игроком", "怎么对着玩家弹出快捷操作圆盘？", "玩家快捷轮盘", "玩家饼菜单", "对着玩家弹出圆盘"}, {"qm:pie_menu"}},
			{"switch-timer", "Switch timer",
				"Enable the switch countdown in HUD settings.",
				{"Таймер переключателя", "机关开关的剩余时间在哪里看？", "机关门倒计时", "开关倒计时", "机关门剩余时间"}, {"qm:dynamic_island"}},
			{"checkpoint-guide", "Missed checkpoints",
				"Enable teleport checkpoint hints.",
				{"Пропущенные контрольные точки", "怎么知道漏踩了传送检查点？", "漏踩CP怎么提示", "漏踩检查点", "传送检查点引导"}, {"qm:mini_features"}},
			{"frozen-input", "Frozen inputs",
				"Enable hammer and hook indicators while frozen.",
				{"Нажатия в заморозке", "冻住时怎么看自己有没有按住锤子或钩子？", "冻结卡锤高亮", "冻结卡钩高亮"}, {"qm:water_hammer"}},
			{"ime", "IME candidates",
				"Enable the IME candidate bar for full-screen text input.",
				{"Варианты ввода IME", "全屏打中文时看不到候选框怎么办？", "全屏打字看不到输入法", "中文候选框不见了", "全屏输入法候选栏"}, {"qm:ime"}},
			{"console-search", "Console search",
				"Press Ctrl+F in F1 to search logs. Use the toolbar to adjust fonts and colors.",
				{"Поиск в консоли", "F1 控制台怎么搜历史日志、改字号和配色？", "F1怎么搜日志", "控制台搜索日志", "控制台字号", "控制台配色"}, {}, "qm_console_settings"},
		};
		return s_vAnswers;
	}

	namespace
	{
		std::string Normalize(const char *pText)
		{
			std::string Result;
			while(*pText)
			{
				int Codepoint = str_utf8_decode(&pText);
				if(Codepoint < 0)
					return {};
				if(Codepoint >= 0xff01 && Codepoint <= 0xff5e)
					Codepoint -= 0xfee0;
				if((Codepoint >= 'A' && Codepoint <= 'Z') || (Codepoint >= 0x410 && Codepoint <= 0x42f))
					Codepoint += 'a' - 'A';
				if(Codepoint <= ' ' || Codepoint == 0x3000 || Codepoint == 0x3001 || Codepoint == 0x3002 ||
					Codepoint == '?' || Codepoint == '!' || Codepoint == ',' || Codepoint == ':' || Codepoint == ';' ||
					Codepoint == '"' || Codepoint == '\'' || Codepoint == 0x201c || Codepoint == 0x201d)
					continue;
				char aEncoded[4];
				const int Length = str_utf8_encode(aEncoded, Codepoint);
				Result.append(aEncoded, Length);
			}
			// 只去掉询问和操作措辞；保留“没有”“不显示”等能区分故障的内容。
			for(const char *pWord : {"开启", "关闭", "打开", "关掉", "调整", "请问", "我想", "能不能", "可不可以", "应该", "怎么办", "如何用", "怎么用", "怎么关", "怎么开", "如何", "为什么", "为啥", "怎么", "在哪里关", "在哪里开", "在哪关", "在哪开", "在哪里", "在哪", "哪里", "是什么", "一下", "我的", "这个", "那个", "的", "我", "呀", "啊", "呢", "吗"})
			{
				const size_t Length = str_length(pWord);
				for(size_t Pos = Result.find(pWord); Pos != std::string::npos; Pos = Result.find(pWord, Pos))
					Result.erase(Pos, Length);
			}
			return Result;
		}

		struct SIndexedAnswer
		{
			const SAnswer *m_pAnswer;
			std::vector<std::string> m_vPhrases;
		};

		const std::vector<SIndexedAnswer> &Index()
		{
			static const auto s_vIndex = [] {
				std::vector<SIndexedAnswer> vIndex;
				for(const SAnswer &Answer : Answers())
				{
					SIndexedAnswer Entry{&Answer, {Normalize(Answer.m_pQuestion)}};
					for(const char *pAlias : Answer.m_vAliases)
						Entry.m_vPhrases.push_back(Normalize(pAlias));
					vIndex.push_back(std::move(Entry));
				}
				return vIndex;
			}();
			return s_vIndex;
		}
	}

	SResult Search(const char *pQuery)
	{
		SResult Result;
		if(pQuery == nullptr)
			return Result;
		// 先按既有字节上限截断扫描，超长输入不再先遍历整个 C 字符串。
		size_t Length = 0;
		while(Length <= 512 && pQuery[Length] != '\0')
			++Length;
		if(Length > 512 || !str_utf8_check(pQuery))
			return Result;
		const std::string Query = Normalize(pQuery);
		if(Query.empty())
			return Result;
		const auto Codepoints = std::count_if(Query.begin(), Query.end(), [](unsigned char Character) { return (Character & 0xc0) != 0x80; });
		struct SCandidate
		{
			const SAnswer *m_pAnswer;
			int m_Score;
		};
		std::vector<SCandidate> vCandidates;
		for(const auto &Entry : Index())
		{
			int Score = 0;
			for(const std::string &Phrase : Entry.m_vPhrases)
			{
				if(Phrase.empty())
					continue;
				if(Query == Phrase)
					Score = 100;
				else if(Query.find(Phrase) != std::string::npos)
					Score = std::max(Score, static_cast<int>(80 * Phrase.size() / Query.size()));
				else if(Codepoints >= 2 && Query.size() >= 3 && Phrase.find(Query) != std::string::npos)
					Score = std::max(Score, static_cast<int>(60 * Query.size() / Phrase.size()));
			}
			if(Score > 0)
				vCandidates.push_back({Entry.m_pAnswer, Score});
		}
		std::stable_sort(vCandidates.begin(), vCandidates.end(), [](const auto &Left, const auto &Right) { return Left.m_Score > Right.m_Score; });
		// 只有唯一完整匹配才直接答复；部分匹配或同分歧义交给玩家选择。
		if(!vCandidates.empty() && vCandidates.front().m_Score == 100 && (vCandidates.size() == 1 || vCandidates[1].m_Score < 100))
			Result.m_pAnswer = vCandidates.front().m_pAnswer;
		for(size_t Index = 0; Index < std::min(size_t{5}, vCandidates.size()); ++Index)
			Result.m_vCandidates.push_back(vCandidates[Index].m_pAnswer);
		return Result;
	}

	bool TrySearch(const char *pQuery, SResult &Out)
	{
		try
		{
			SResult Candidate = Search(pQuery);
			Out.m_vCandidates.swap(Candidate.m_vCandidates);
			std::swap(Out.m_pAnswer, Candidate.m_pAnswer);
			return true;
		}
		catch(const std::bad_alloc &)
		{
			return false;
		}
		catch(const std::length_error &)
		{
			return false;
		}
	}
}
