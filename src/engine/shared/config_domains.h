// This file can be included several times.

#ifndef CONFIG_DOMAIN
#error "CONFIG_DOMAIN macro not defined"
#define CONFIG_DOMAIN(Name, ConfigPath, PreviousConfigPath, LegacyConfigPath, HasVars) ;
#endif

// ExClient v3：全部变量（DDNet 官方 + TClient + ExClient）合并进单一文件 exclient/settings.cfg。
// 根目录 settings_ddnet.cfg 保留给官方 DDNet/TClient 客户端共享使用，ExClient 只在其作为导入源时读取。
CONFIG_DOMAIN(EXCLIENT, "exclient/settings.cfg", nullptr, nullptr, true)
// 以下三个无变量域（纯命令流：皮肤配置/聊天绑定/战争名单）位于 exclient/config/；
// Previous/Legacy 路径仅用于 v3 一次性迁移读取，迁移完成后旧文件会被删除。
CONFIG_DOMAIN(TCLIENTPROFILES, "exclient/config/exclient_profiles.cfg", "exclient/exclient_profiles.cfg", "exclient_profiles.cfg", false)
CONFIG_DOMAIN(TCLIENTCHATBINDS, "exclient/config/exclient_chatbinds.cfg", "exclient/exclient_chatbinds.cfg", "exclient_chatbinds.cfg", false)
CONFIG_DOMAIN(TCLIENTWARLIST, "exclient/config/exclient_warlist.cfg", "exclient/exclient_warlist.cfg", "exclient_warlist.cfg", false)
