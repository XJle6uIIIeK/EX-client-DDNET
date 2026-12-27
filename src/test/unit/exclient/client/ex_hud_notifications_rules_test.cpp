#include <game/client/components/exclient/hud_notifications/hud_notification_catalog.h>
#include <game/client/components/exclient/hud_notifications/hud_notification_rules.h>
#include <game/client/components/exclient/hud_notifications/hud_notification_static_rules.h>
#include <game/localization.h>

#ifdef EX_HUD_NOTIFICATION_STATIC_RULES
#error Old mixed static rule table should not be exposed through hud_notification_rules.h
#endif

#include <base/system.h>

#include <gtest/gtest.h>

TEST(ExHudNotificationRules, AnalyzesSoloMessage)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("You are now in a solo part", ExHudNotifications::ESoloPrompt::Enter);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::Solo);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Solo);
	EXPECT_EQ(Analysis.m_SoloPrompt, ExHudNotifications::ESoloPrompt::Enter);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "You are now in a solo part");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesBasicInfoMessage)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("DDraceNetwork Version: 18.9", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::None);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::BasicInfo);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Status);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "");
	EXPECT_TRUE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesStaticTeamMessage)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("Team save already in progress", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Team);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "Team save already in progress");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, StaticMessageKeyPropagatesForCatalogMessages)
{
	auto Analysis = ExHudNotifications::AnalyzeServerMessage("You will receive whispers", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_MessageKey, ExHudNotifications::EMessageKey::WhispersOn);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "You will receive whispers");

	Analysis = ExHudNotifications::AnalyzeServerMessage("Team save already in progress", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_MessageKey, ExHudNotifications::EMessageKey::TeamSaveInProgress);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Team);
}

TEST(ExHudNotificationRules, AnalyzesStaticTeamMessageInChinese)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("队伍存档已在进行中", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Team);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "Team save already in progress");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesUpdatedChineseTeamValidationMessages)
{
	auto Analysis = ExHudNotifications::AnalyzeServerMessage("这个队伍已经开始比赛了", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Team);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "This team started already");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);

	Analysis = ExHudNotifications::AnalyzeServerMessage("你死亡或处于旁观状态时，不能切换队伍。", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Team);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "You can't change teams while you are dead/a spectator.");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);

	Analysis = ExHudNotifications::AnalyzeServerMessage("你已经使用过练习模式了", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Team);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "You have used practice mode already");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);

	Analysis = ExHudNotifications::AnalyzeServerMessage("这个队伍当前正在存档", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Team);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "This team is currently saving");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, KeepsTeamRangeReportedByServer)
{
	const auto Legacy = ExHudNotifications::AnalyzeServerMessage("You have to be in a team (from 1-63)", ExHudNotifications::ESoloPrompt::None);
	EXPECT_STREQ(Legacy.m_aLocalizedText, Localize("You have to be in a team (from 1-63)"));

	for(const char *pMessage : {"You have to be in a team (from 1-127)", "必须处于 1–127 号队伍中"})
	{
		SCOPED_TRACE(pMessage);
		const auto Analysis = ExHudNotifications::AnalyzeServerMessage(pMessage, ExHudNotifications::ESoloPrompt::None);
		EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Team);
		EXPECT_STREQ(Analysis.m_aLocalizedText, Localize("You have to be in a team (from 1-127)"));
	}
}

TEST(ExHudNotificationRules, AnalyzesUpdatedChineseSettingsMessages)
{
	auto Analysis = ExHudNotifications::AnalyzeServerMessage("本服务器允许组队；队伍上锁后，队内任意玩家死亡都会导致全队死亡", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Status);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "Teams are available on this server; if the team is locked, any team member dying will kill the whole team");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);

	Analysis = ExHudNotifications::AnalyzeServerMessage("本服务器允许玩家碰撞", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Status);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "Players can collide on this server");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);

	Analysis = ExHudNotifications::AnalyzeServerMessage("本服务器允许玩家互钩", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Status);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "Players can hook each other on this server");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);

	Analysis = ExHudNotifications::AnalyzeServerMessage("本服务器的成绩是私密的", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Status);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "Scores are private on this server");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesTeamDynamicMessage)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("'Alpha' joined team 5", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Team);
	EXPECT_EQ(Analysis.m_DynamicSemantic.m_Key, ExHudNotifications::EDynamicMessageKey::TeamJoined);
	EXPECT_STREQ(Analysis.m_DynamicSemantic.m_aParamA, "Alpha");
	EXPECT_STREQ(Analysis.m_DynamicSemantic.m_aParamB, "5");
	EXPECT_STREQ(Analysis.m_aLocalizedText, "'Alpha' joined team 5");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesTeamDynamicMessageInChinese)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("'Alpha' 加入了 5 队", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Team);
	EXPECT_EQ(Analysis.m_DynamicSemantic.m_Key, ExHudNotifications::EDynamicMessageKey::TeamJoined);
	EXPECT_STREQ(Analysis.m_DynamicSemantic.m_aParamA, "Alpha");
	EXPECT_STREQ(Analysis.m_DynamicSemantic.m_aParamB, "5");
	EXPECT_STREQ(Analysis.m_aLocalizedText, "'Alpha' joined team 5");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesLockTeamMessageInChinese)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("'Alpha' 锁定了你们的队伍", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Team);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "'Alpha' locked your team.");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesUnlockTeamMessageInChinese)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("'Alpha' 解锁了你们的队伍", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Team);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "'Alpha' unlocked your team.");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesInviteMessageInChinese)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("'Alpha' 邀请你加入 5 队。输入 /team 5 即可加入。", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Team);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "'Alpha' invited you to team 5. Use /team 5 to join");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesTeamAnnouncementInviteMessageInChinese)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("'Alpha' 邀请了 'Beta' 加入你们的队伍。", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Team);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "'Alpha' invited 'Beta' to your team.");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesTeam0ModeMessagesInChinese)
{
	auto Analysis = ExHudNotifications::AnalyzeServerMessage("'Alpha' 关闭了 team 0 模式。", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Team);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "'Alpha' disabled team 0 mode.");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);

	Analysis = ExHudNotifications::AnalyzeServerMessage("'Alpha' 开启了 team 0 模式。你们的队伍现在会按 team 0 规则运作。", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Team);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "'Alpha' enabled team 0 mode. This will make your team behave like team 0.");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesSwapDynamicMessage)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("You have requested to swap with Beta. Use /cancelswap to cancel the request.", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::SwapRescue);
	EXPECT_EQ(Analysis.m_DynamicSemantic.m_Key, ExHudNotifications::EDynamicMessageKey::SwapRequestSent);
	EXPECT_STREQ(Analysis.m_DynamicSemantic.m_aParamA, "Beta");
	EXPECT_STREQ(Analysis.m_aLocalizedText, "You have requested to swap with Beta. Use /cancelswap to cancel the request.");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesSwapDynamicMessageInChinese)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("你已向 Beta 发出交换请求。输入 /cancelswap 可取消", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::SwapRescue);
	EXPECT_EQ(Analysis.m_DynamicSemantic.m_Key, ExHudNotifications::EDynamicMessageKey::SwapRequestSent);
	EXPECT_STREQ(Analysis.m_DynamicSemantic.m_aParamA, "Beta");
	EXPECT_STREQ(Analysis.m_DynamicSemantic.m_aParamB, "");
	EXPECT_STREQ(Analysis.m_aLocalizedText, "You have requested to swap with Beta. Use /cancelswap to cancel the request.");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesStaticSwapRescueMessage)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("Unknown argument. Check '/rescuemode list'", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::SwapRescue);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "Unknown argument. Check '/rescuemode list'");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesStaticSwapRescueMessageInChinese)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("未知救援模式参数", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::SwapRescue);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "Unknown argument. Check '/rescuemode list'");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesWhisperToggleMessagesInChinese)
{
	auto Analysis = ExHudNotifications::AnalyzeServerMessage("你现在会收到私聊消息", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Status);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "You will receive whispers");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);

	Analysis = ExHudNotifications::AnalyzeServerMessage("你将不再收到私聊消息", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Status);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "You will not receive any further whispers");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesShowAllMessagesInChinese)
{
	auto Analysis = ExHudNotifications::AnalyzeServerMessage("你现在可以看到本服所有 tee，不受距离限制", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Status);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "You will now see all tees on this server, no matter the distance");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);

	Analysis = ExHudNotifications::AnalyzeServerMessage("你将不再看到本服所有 tee", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Status);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "You will no longer see all tees on this server");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesRescueDisabledMessageInChinese)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("本服务器未开启救援功能，而你所在的队伍也没有开启 /practice。注意：练习模式下无法获得排名。", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::SwapRescue);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "Rescue is not enabled on this server and you're not in a team with /practice turned on. Note that you can't earn a rank with practice enabled.");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesUnknownEmoteMessageInChinese)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("未知表情。输入 /emote 查看帮助", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Status);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "Unknown emote. Use /emote to see available emotes.");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesTimeoutCodeMessageInChinese)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("你的超时保护码已设置。0.7 客户端在超时后无法重新认领自己的 tee；不过 0.6 客户端可以认领你的 tee ", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Status);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "Your timeout code has been set. 0.7 clients can not reclaim their tees on timeout; however, a 0.6 client can claim your tee");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesHideScoreMessagesInChinese)
{
	auto Analysis = ExHudNotifications::AnalyzeServerMessage("本服务器不允许查看全局积分排行榜", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Status);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "Showing the global top points is not allowed on this server.");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);

	Analysis = ExHudNotifications::AnalyzeServerMessage("本服务器不允许查看 checkpoint 时间", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Status);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "Showing the checkpoint times is not allowed on this server.");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesTimerAndRaceTimeMessagesInChinese)
{
	auto Analysis = ExHudNotifications::AnalyzeServerMessage("计时器显示在 广播。", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Status);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "Timer is displayed in 广播。");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);

	Analysis = ExHudNotifications::AnalyzeServerMessage("你的当前用时是 01:23", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Status);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "Your current race time is 01:23");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesVoteDynamicMessage)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("'Alice' called vote to kick 'Bob' (afk)", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::VoteModeration);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "'Alice' called for vote to kick 'Bob' (reason: afk)");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesStaticStatusMessage)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("Players are not allowed to chat from VPNs at this time", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Status);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "Players are not allowed to chat from VPNs at this time");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, AnalyzesStaticVoteModerationMessage)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("You are running a vote, please try again after the vote is done!", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::VoteModeration);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "You are running a vote, please try again after the vote is done!");
	EXPECT_FALSE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, FallsBackForUnknownMessage)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("regular server message", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Analysis.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Unknown);
	EXPECT_STREQ(Analysis.m_aLocalizedText, "");
	EXPECT_TRUE(Analysis.m_UseFallbackLocalization);
}

TEST(ExHudNotificationRules, BasicInfoIsNotQueuedWhenItsCategoryIsDisabled)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("DDraceNetwork Version: 18.9", ExHudNotifications::ESoloPrompt::None);
	// 区间删掉了「按隐藏标志吞消息」的旁路，只剩分类开关决定是否入列。
	const auto Decision = ExHudNotifications::DecideServerMessageEntry(Analysis, true);
	EXPECT_FALSE(Decision.m_QueueNotification);
	EXPECT_FALSE(Decision.m_ClearPendingCompatPrompt);
	EXPECT_FALSE(Decision.m_UseFallbackNotification);
}

TEST(ExHudNotificationRules, DoesNotQueueWhenSystemRouteIsDisabled)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("Team save already in progress", ExHudNotifications::ESoloPrompt::None);
	const auto Decision = ExHudNotifications::DecideServerMessageEntry(Analysis, false);
	EXPECT_FALSE(Decision.m_QueueNotification);
	EXPECT_FALSE(Decision.m_ClearPendingCompatPrompt);
	EXPECT_FALSE(Decision.m_UseFallbackNotification);
}

TEST(ExHudNotificationRules, KeepsUnknownFallbackNotificationWhenSystemRouteIsEnabled)
{
	const auto Analysis = ExHudNotifications::AnalyzeServerMessage("regular server message", ExHudNotifications::ESoloPrompt::None);
	const auto Decision = ExHudNotifications::DecideServerMessageEntry(Analysis, true);
	EXPECT_TRUE(Decision.m_QueueNotification);
	EXPECT_FALSE(Decision.m_ClearPendingCompatPrompt);
	EXPECT_TRUE(Decision.m_UseFallbackNotification);
}

TEST(ExHudNotificationRules, CategoryFiltersKeepCurrentDefaultBehavior)
{
	ExHudNotifications::SServerMessageRouteConfig Config;
	Config.m_RouteSystemMessages = true;

	auto Analysis = ExHudNotifications::AnalyzeServerMessage("DDraceNetwork Version: 18.9", ExHudNotifications::ESoloPrompt::None);
	auto Decision = ExHudNotifications::DecideServerMessageEntry(Analysis, Config);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::BasicInfo);
	EXPECT_FALSE(Decision.m_QueueNotification);

	Analysis = ExHudNotifications::AnalyzeServerMessage("Available practice commands: /rescue /lasttp /telecursor", ExHudNotifications::ESoloPrompt::None);
	Decision = ExHudNotifications::DecideServerMessageEntry(Analysis, Config);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::HelpInfo);
	EXPECT_FALSE(Decision.m_QueueNotification);

	Analysis = ExHudNotifications::AnalyzeServerMessage("Team save already in progress", ExHudNotifications::ESoloPrompt::None);
	Decision = ExHudNotifications::DecideServerMessageEntry(Analysis, Config);
	EXPECT_EQ(Analysis.m_Class, ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_TRUE(Decision.m_QueueNotification);

	Analysis = ExHudNotifications::AnalyzeServerMessage("regular server message", ExHudNotifications::ESoloPrompt::None);
	Decision = ExHudNotifications::DecideServerMessageEntry(Analysis, Config);
	EXPECT_EQ(Analysis.m_Domain, ExHudNotifications::EServerMessageDomain::Unknown);
	EXPECT_TRUE(Decision.m_QueueNotification);
	EXPECT_TRUE(Decision.m_UseFallbackNotification);
}

TEST(ExHudNotificationRules, CategoryFiltersCanEnableBasicAndHelpMessages)
{
	ExHudNotifications::SServerMessageRouteConfig Config;
	Config.m_RouteSystemMessages = true;
	Config.m_ShowBasicInfo = true;
	Config.m_ShowHelpInfo = true;

	auto Analysis = ExHudNotifications::AnalyzeServerMessage("DDraceNetwork Version: 18.9", ExHudNotifications::ESoloPrompt::None);
	auto Decision = ExHudNotifications::DecideServerMessageEntry(Analysis, Config);
	EXPECT_TRUE(Decision.m_QueueNotification);
	EXPECT_TRUE(Decision.m_UseFallbackNotification);

	Analysis = ExHudNotifications::AnalyzeServerMessage("Available practice commands: /rescue /lasttp /telecursor", ExHudNotifications::ESoloPrompt::None);
	Decision = ExHudNotifications::DecideServerMessageEntry(Analysis, Config);
	EXPECT_TRUE(Decision.m_QueueNotification);
	EXPECT_TRUE(Decision.m_UseFallbackNotification);
}

TEST(ExHudNotificationRules, CategoryFiltersCanDisablePromptAndUnknownMessages)
{
	ExHudNotifications::SServerMessageRouteConfig Config;
	Config.m_RouteSystemMessages = true;
	Config.m_ShowPrompts = false;
	Config.m_ShowUnknown = false;

	auto Analysis = ExHudNotifications::AnalyzeServerMessage("Team save already in progress", ExHudNotifications::ESoloPrompt::None);
	auto Decision = ExHudNotifications::DecideServerMessageEntry(Analysis, Config);
	EXPECT_FALSE(Decision.m_QueueNotification);

	Analysis = ExHudNotifications::AnalyzeServerMessage("regular server message", ExHudNotifications::ESoloPrompt::None);
	Decision = ExHudNotifications::DecideServerMessageEntry(Analysis, Config);
	EXPECT_FALSE(Decision.m_QueueNotification);
}

TEST(ExHudNotificationRules, DisabledCategoryFiltersRouteNonEmptySystemMessages)
{
	ExHudNotifications::SServerMessageRouteConfig Config;
	Config.m_RouteSystemMessages = true;
	Config.m_UseCategoryFilters = false;

	auto Analysis = ExHudNotifications::AnalyzeServerMessage("DDraceNetwork Version: 18.9", ExHudNotifications::ESoloPrompt::None);
	auto Decision = ExHudNotifications::DecideServerMessageEntry(Analysis, Config);
	EXPECT_TRUE(Decision.m_QueueNotification);
	EXPECT_TRUE(Decision.m_UseFallbackNotification);

	Analysis = ExHudNotifications::AnalyzeServerMessage("Available practice commands: /rescue /lasttp /telecursor", ExHudNotifications::ESoloPrompt::None);
	Decision = ExHudNotifications::DecideServerMessageEntry(Analysis, Config);
	EXPECT_TRUE(Decision.m_QueueNotification);
	EXPECT_TRUE(Decision.m_UseFallbackNotification);
}

TEST(ExHudNotificationRules, QueuedServerNotificationsAreSuppressedFromChat)
{
	ExHudNotifications::SServerMessageRouteConfig Config;
	Config.m_RouteSystemMessages = true;
	Config.m_ShowBasicInfo = true;
	Config.m_ShowHelpInfo = true;

	const auto Prompt = ExHudNotifications::AnalyzeServerMessage("Welcome to DDraceNetwork!", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(Prompt.m_Route, ExHudNotifications::EServerMessageRoute::System);
	EXPECT_TRUE(ExHudNotifications::DecideServerMessageEntry(Prompt, Config).m_QueueNotification);
	EXPECT_TRUE(ExHudNotifications::ShouldSuppressServerMessageChat(Prompt));

	const auto BasicInfo = ExHudNotifications::AnalyzeServerMessage("DDraceNetwork Version: 20.0", ExHudNotifications::ESoloPrompt::None);
	EXPECT_TRUE(ExHudNotifications::DecideServerMessageEntry(BasicInfo, Config).m_QueueNotification);
	EXPECT_TRUE(ExHudNotifications::ShouldSuppressServerMessageChat(BasicInfo));

	const auto HelpInfo = ExHudNotifications::AnalyzeServerMessage("Available practice commands: /rescue /lasttp /telecursor", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(HelpInfo.m_Class, ExHudNotifications::EServerMessageClass::HelpInfo);
	EXPECT_TRUE(ExHudNotifications::DecideServerMessageEntry(HelpInfo, Config).m_QueueNotification);
	EXPECT_TRUE(ExHudNotifications::ShouldSuppressServerMessageChat(HelpInfo));

	const auto Solo = ExHudNotifications::AnalyzeServerMessage("You are now in a solo part", ExHudNotifications::ESoloPrompt::Enter);
	EXPECT_EQ(Solo.m_Route, ExHudNotifications::EServerMessageRoute::Solo);
	EXPECT_TRUE(ExHudNotifications::DecideServerMessageEntry(Solo, Config).m_QueueNotification);
	EXPECT_TRUE(ExHudNotifications::ShouldSuppressServerMessageChat(Solo));

	const char *const apTeamStartWarnings[] = {
		"Please join a team before you start",
		"你必须与其他玩家组队才能开始",
	};
	for(const char *pMessage : apTeamStartWarnings)
	{
		const auto Analysis = ExHudNotifications::AnalyzeServerMessage(pMessage, ExHudNotifications::ESoloPrompt::None);
		EXPECT_TRUE(ExHudNotifications::DecideServerMessageEntry(Analysis, Config).m_QueueNotification);
		EXPECT_TRUE(ExHudNotifications::ShouldSuppressServerMessageChat(Analysis));
	}
}
