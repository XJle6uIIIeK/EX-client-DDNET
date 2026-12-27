// 请抬头享受阳光｜日子很好 我很我---------致咩子
#include <gtest/gtest.h>
#include <test/support/exclient_source_contract_test.h>

TEST(ExChatMessageMergeContract, SettingIsDefaultAndLocalized)
{
	const std::string Config = ReadRepoFile("src/engine/shared/config_variables_exclient.h");
	const std::string Translations = ReadRepoFile("exclient_scripts/languages_exclient/translations/i18n/exclient.toml");

	EXPECT_NE(Config.find("MACRO_CONFIG_INT(ExMessageMerge, ex_message_merge, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE"), std::string::npos);
	EXPECT_TRUE(ContainsAll(Translations, {"key = \"Message merging\"", "simplified_chinese = \"消息合并\""}));
}
