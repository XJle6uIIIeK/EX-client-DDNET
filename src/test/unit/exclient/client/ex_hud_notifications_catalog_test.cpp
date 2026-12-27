#include <game/client/components/exclient/hud_notifications/hud_notification_catalog.h>
#include <game/client/components/exclient/hud_notifications/hud_notification_rules.h>

#include <gtest/gtest.h>

TEST(ExHudNotifications, MatchesKnownSoloPrompts)
{
	EXPECT_EQ(ExHudNotifications::MatchKnownSoloPrompt("You are now in a solo part"), ExHudNotifications::ESoloPrompt::Enter);
	EXPECT_EQ(ExHudNotifications::MatchKnownSoloPrompt("You are now out of the solo part"), ExHudNotifications::ESoloPrompt::Leave);
	EXPECT_EQ(ExHudNotifications::MatchKnownSoloPrompt("你现在处于单人区域"), ExHudNotifications::ESoloPrompt::Enter);
	EXPECT_EQ(ExHudNotifications::MatchKnownSoloPrompt("你现在已离开单人区域"), ExHudNotifications::ESoloPrompt::Leave);
	EXPECT_EQ(ExHudNotifications::MatchKnownSoloPrompt("regular server message"), ExHudNotifications::ESoloPrompt::None);
}

TEST(ExHudNotifications, CatalogProvidesCanonicalTextAndMetadata)
{
	using namespace ExHudNotifications;

	const auto *pMeta = FindMessageMetadata(EMessageKey::WhispersOn);
	ASSERT_NE(pMeta, nullptr);
	EXPECT_EQ(FindMessageMetadata(EMessageKey::Count), nullptr);
	EXPECT_EQ(pMeta->m_Domain, EServerMessageDomain::Status);
	EXPECT_EQ(pMeta->m_Class, EServerMessageClass::Prompt);
	EXPECT_STREQ(CanonicalMessageText(EMessageKey::WhispersOn), "You will receive whispers");
	EXPECT_STREQ(CanonicalMessageText(EMessageKey::TeamSaveInProgress), "Team save already in progress");
}

TEST(ExHudNotifications, SuppressesOnlyMatchedSoloChatMessages)
{
	EXPECT_TRUE(ExHudNotifications::ShouldSuppressSoloChatMessage("You are now in a solo part", ExHudNotifications::ESoloPrompt::None));
	EXPECT_TRUE(ExHudNotifications::ShouldSuppressSoloChatMessage("You are now in a solo part", ExHudNotifications::ESoloPrompt::Enter));
	EXPECT_FALSE(ExHudNotifications::ShouldSuppressSoloChatMessage("regular server message", ExHudNotifications::ESoloPrompt::Enter));
	EXPECT_FALSE(ExHudNotifications::ShouldSuppressSoloChatMessage("You are now out of the solo part", ExHudNotifications::ESoloPrompt::Enter));
}

TEST(ExHudNotifications, RoutesServerSystemMessagesWhenEnabled)
{
	EXPECT_EQ(ExHudNotifications::ServerMessageRoute("regular server message", ExHudNotifications::ESoloPrompt::None, false), ExHudNotifications::EServerMessageRoute::None);
	EXPECT_EQ(ExHudNotifications::ServerMessageRoute("regular server message", ExHudNotifications::ESoloPrompt::None, true), ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(ExHudNotifications::ServerMessageRoute("Team save already in progress", ExHudNotifications::ESoloPrompt::None, true), ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(ExHudNotifications::ServerMessageRoute("队伍存档已在进行中", ExHudNotifications::ESoloPrompt::None, true), ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(ExHudNotifications::ServerMessageRoute("You are now in a solo part", ExHudNotifications::ESoloPrompt::Enter, true), ExHudNotifications::EServerMessageRoute::Solo);
	EXPECT_EQ(ExHudNotifications::ServerMessageRoute("You are now in a solo part", ExHudNotifications::ESoloPrompt::Enter, false), ExHudNotifications::EServerMessageRoute::None);
	EXPECT_EQ(ExHudNotifications::ServerMessageRoute("You are now in a solo part", ExHudNotifications::ESoloPrompt::None, true), ExHudNotifications::EServerMessageRoute::Solo);
	EXPECT_EQ(ExHudNotifications::ServerMessageRoute("DDraceNetwork 版本: 18.9", ExHudNotifications::ESoloPrompt::None, true), ExHudNotifications::EServerMessageRoute::None);
	EXPECT_EQ(ExHudNotifications::ServerMessageRoute("请访问 DDNet.org，或输入 /info，并确保阅读 /rules", ExHudNotifications::ESoloPrompt::None, true), ExHudNotifications::EServerMessageRoute::None);
	EXPECT_EQ(ExHudNotifications::ServerMessageRoute("'nameless tee' entered and joined the game", ExHudNotifications::ESoloPrompt::None, true), ExHudNotifications::EServerMessageRoute::None);
	EXPECT_EQ(ExHudNotifications::ServerMessageRoute("'nameless tee' joined the game", ExHudNotifications::ESoloPrompt::None, true), ExHudNotifications::EServerMessageRoute::None);
	EXPECT_EQ(ExHudNotifications::ServerMessageRoute("'nameless tee' has left the game", ExHudNotifications::ESoloPrompt::None, true), ExHudNotifications::EServerMessageRoute::None);
	EXPECT_EQ(ExHudNotifications::ServerMessageRoute("'nameless tee' has left the game (Disconnected)", ExHudNotifications::ESoloPrompt::None, true), ExHudNotifications::EServerMessageRoute::None);
	EXPECT_EQ(ExHudNotifications::ServerMessageRoute("", ExHudNotifications::ESoloPrompt::None, true), ExHudNotifications::EServerMessageRoute::None);
	EXPECT_EQ(ExHudNotifications::ServerMessageRoute(nullptr, ExHudNotifications::ESoloPrompt::None, true), ExHudNotifications::EServerMessageRoute::None);
}

TEST(ExHudNotifications, ClassifiesServerSystemMessages)
{
	EXPECT_EQ(ExHudNotifications::ServerMessageClass("DDraceNetwork 版本: 18.9", ExHudNotifications::ESoloPrompt::None), ExHudNotifications::EServerMessageClass::BasicInfo);
	EXPECT_EQ(ExHudNotifications::ServerMessageClass("请访问 DDNet.org，或输入 /info，并确保阅读 /rules", ExHudNotifications::ESoloPrompt::None), ExHudNotifications::EServerMessageClass::BasicInfo);
	EXPECT_EQ(ExHudNotifications::ServerMessageClass("Available practice commands: /rescue /lasttp /telecursor", ExHudNotifications::ESoloPrompt::None), ExHudNotifications::EServerMessageClass::HelpInfo);
	EXPECT_EQ(ExHudNotifications::ServerMessageClass("Example: /map adr3 to call vote for Adrenaline 3. This means that the map name must start with 'a' and contain the characters 'd', 'r' and '3' in that order", ExHudNotifications::ESoloPrompt::None), ExHudNotifications::EServerMessageClass::HelpInfo);
	EXPECT_EQ(ExHudNotifications::ServerMessageClass("'nameless tee' joined the game", ExHudNotifications::ESoloPrompt::None), ExHudNotifications::EServerMessageClass::BasicInfo);
	EXPECT_EQ(ExHudNotifications::ServerMessageClass("'nameless tee' has left the game", ExHudNotifications::ESoloPrompt::None), ExHudNotifications::EServerMessageClass::BasicInfo);
	EXPECT_EQ(ExHudNotifications::ServerMessageClass("'nameless tee' has left the game (Disconnected)", ExHudNotifications::ESoloPrompt::None), ExHudNotifications::EServerMessageClass::BasicInfo);
	EXPECT_EQ(ExHudNotifications::ServerMessageClass("请友善交流。", ExHudNotifications::ESoloPrompt::None), ExHudNotifications::EServerMessageClass::BasicInfo);
	EXPECT_EQ(ExHudNotifications::ServerMessageClass("未设置服务器规则，请联系管理员。", ExHudNotifications::ESoloPrompt::None), ExHudNotifications::EServerMessageClass::BasicInfo);
	EXPECT_EQ(ExHudNotifications::ServerMessageClass("Team save already in progress", ExHudNotifications::ESoloPrompt::None), ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(ExHudNotifications::ServerMessageClass("队伍存档已在进行中", ExHudNotifications::ESoloPrompt::None), ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(ExHudNotifications::ServerMessageClass("You are now in a solo part", ExHudNotifications::ESoloPrompt::Enter), ExHudNotifications::EServerMessageClass::Prompt);
	EXPECT_EQ(ExHudNotifications::ServerMessageClass("", ExHudNotifications::ESoloPrompt::None), ExHudNotifications::EServerMessageClass::None);
	EXPECT_EQ(ExHudNotifications::ServerMessageClass(nullptr, ExHudNotifications::ESoloPrompt::None), ExHudNotifications::EServerMessageClass::None);
}

TEST(ExHudNotifications, KeepsShortSystemFeedbackOutOfBlacklist)
{
	EXPECT_FALSE(ExHudNotifications::ShouldExcludeSystemNotification("Players are not allowed to chat from VPNs at this time"));
	EXPECT_FALSE(ExHudNotifications::ShouldExcludeSystemNotification("You can see other players. To disable this use DDNet client and type /showothers"));
	EXPECT_FALSE(ExHudNotifications::ShouldExcludeSystemNotification("Unknown emote... Say /emote"));
	EXPECT_FALSE(ExHudNotifications::ShouldExcludeSystemNotification("Your timeout code has been set. 0.7 clients can not reclaim their tees on timeout; however, a 0.6 client can claim your tee "));
	EXPECT_FALSE(ExHudNotifications::ShouldExcludeSystemNotification("你的超时保护码已设置。0.7 客户端在超时后无法重新认领自己的 tee；不过 0.6 客户端可以认领你的 tee "));

	EXPECT_EQ(ExHudNotifications::ServerMessageRoute("Players are not allowed to chat from VPNs at this time", ExHudNotifications::ESoloPrompt::None, true), ExHudNotifications::EServerMessageRoute::System);
	EXPECT_EQ(ExHudNotifications::ServerMessageClass("Players are not allowed to chat from VPNs at this time", ExHudNotifications::ESoloPrompt::None), ExHudNotifications::EServerMessageClass::Prompt);
}

TEST(ExHudNotifications, ExcludesHelpAndExampleMessagesFromNotifications)
{
	EXPECT_TRUE(ExHudNotifications::ShouldExcludeSystemNotification("Available practice commands: /rescue /lasttp /telecursor"));
	EXPECT_TRUE(ExHudNotifications::ShouldExcludeSystemNotification("可用练习命令：/rescue /lasttp /telecursor"));
	EXPECT_TRUE(ExHudNotifications::ShouldExcludeSystemNotification("Available rescue modes: auto, manual"));
	EXPECT_TRUE(ExHudNotifications::ShouldExcludeSystemNotification("Example: /map adr3 to call vote for Adrenaline 3. This means that the map name must start with 'a' and contain the characters 'd', 'r' and '3' in that order"));
	EXPECT_TRUE(ExHudNotifications::ShouldExcludeSystemNotification("See /practicecmdlist for a list of all available practice commands. Most commonly used ones are /telecursor, /lasttp and /rescue"));
	EXPECT_TRUE(ExHudNotifications::ShouldExcludeSystemNotification("可用表情命令：/emote surprise /emote blink /emote close /emote angry /emote happy /emote pain /emote normal"));
	EXPECT_TRUE(ExHudNotifications::ShouldExcludeSystemNotification("'nameless tee' has left the game"));
	EXPECT_TRUE(ExHudNotifications::ShouldExcludeSystemNotification("'nameless tee' has left the game (Disconnected)"));
}

TEST(ExHudNotifications, SemanticMetadataDrivesStaticAndDynamicRoutingClassificationAndBlacklist)
{
	const auto *pStaticMeta = ExHudNotifications::FindMessageMetadata(ExHudNotifications::EMessageKey::UnknownEmote);
	ASSERT_NE(pStaticMeta, nullptr);
	EXPECT_FALSE(pStaticMeta->m_ExcludeFromNotifications);

	const auto StaticEnglish = ExHudNotifications::AnalyzeServerMessage("Unknown emote... Say /emote", ExHudNotifications::ESoloPrompt::None);
	const auto StaticChinese = ExHudNotifications::AnalyzeServerMessage("未知表情。输入 /emote 查看帮助", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(StaticEnglish.m_Route, pStaticMeta->m_Route);
	EXPECT_EQ(StaticEnglish.m_Class, pStaticMeta->m_Class);
	EXPECT_EQ(StaticEnglish.m_Domain, pStaticMeta->m_Domain);
	EXPECT_EQ(StaticChinese.m_Route, pStaticMeta->m_Route);
	EXPECT_EQ(StaticChinese.m_Class, pStaticMeta->m_Class);
	EXPECT_EQ(StaticChinese.m_Domain, pStaticMeta->m_Domain);
	EXPECT_FALSE(ExHudNotifications::ShouldExcludeSystemNotification("Unknown emote... Say /emote"));
	EXPECT_FALSE(ExHudNotifications::ShouldExcludeSystemNotification("未知表情。输入 /emote 查看帮助"));
	EXPECT_EQ(ExHudNotifications::ShouldExcludeSystemNotification("Unknown emote... Say /emote"), pStaticMeta->m_ExcludeFromNotifications);
	EXPECT_EQ(ExHudNotifications::ShouldExcludeSystemNotification("未知表情。输入 /emote 查看帮助"), pStaticMeta->m_ExcludeFromNotifications);

	const auto *pTeamJoinedMeta = ExHudNotifications::FindMessageMetadata(ExHudNotifications::EDynamicMessageKey::TeamJoined);
	ASSERT_NE(pTeamJoinedMeta, nullptr);
	const auto TeamJoinedEnglish = ExHudNotifications::AnalyzeServerMessage("'Alpha' joined team 5", ExHudNotifications::ESoloPrompt::None);
	const auto TeamJoinedChinese = ExHudNotifications::AnalyzeServerMessage("'Alpha' 加入了 5 队", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(TeamJoinedEnglish.m_Route, pTeamJoinedMeta->m_Route);
	EXPECT_EQ(TeamJoinedEnglish.m_Class, pTeamJoinedMeta->m_Class);
	EXPECT_EQ(TeamJoinedEnglish.m_Domain, pTeamJoinedMeta->m_Domain);
	EXPECT_EQ(TeamJoinedEnglish.m_DynamicSemantic.m_Key, ExHudNotifications::EDynamicMessageKey::TeamJoined);
	EXPECT_EQ(TeamJoinedChinese.m_DynamicSemantic.m_Key, ExHudNotifications::EDynamicMessageKey::TeamJoined);
	EXPECT_FALSE(pTeamJoinedMeta->m_ExcludeFromNotifications);
	EXPECT_EQ(ExHudNotifications::ShouldExcludeSystemNotification("'Alpha' joined team 5"), pTeamJoinedMeta->m_ExcludeFromNotifications);
	EXPECT_EQ(ExHudNotifications::ShouldExcludeSystemNotification("'Alpha' 加入了 5 队"), pTeamJoinedMeta->m_ExcludeFromNotifications);

	const auto *pSwapMeta = ExHudNotifications::FindMessageMetadata(ExHudNotifications::EDynamicMessageKey::SwapRequestSent);
	ASSERT_NE(pSwapMeta, nullptr);
	const auto SwapEnglish = ExHudNotifications::AnalyzeServerMessage("You have requested to swap with Beta. Use /cancelswap to cancel the request.", ExHudNotifications::ESoloPrompt::None);
	const auto SwapChinese = ExHudNotifications::AnalyzeServerMessage("你已向 Beta 发出交换请求。输入 /cancelswap 可取消", ExHudNotifications::ESoloPrompt::None);
	EXPECT_EQ(SwapEnglish.m_Route, pSwapMeta->m_Route);
	EXPECT_EQ(SwapEnglish.m_Class, pSwapMeta->m_Class);
	EXPECT_EQ(SwapEnglish.m_Domain, pSwapMeta->m_Domain);
	EXPECT_EQ(SwapEnglish.m_DynamicSemantic.m_Key, ExHudNotifications::EDynamicMessageKey::SwapRequestSent);
	EXPECT_EQ(SwapChinese.m_DynamicSemantic.m_Key, ExHudNotifications::EDynamicMessageKey::SwapRequestSent);
	EXPECT_FALSE(pSwapMeta->m_ExcludeFromNotifications);
	EXPECT_EQ(ExHudNotifications::ShouldExcludeSystemNotification("You have requested to swap with Beta. Use /cancelswap to cancel the request."), pSwapMeta->m_ExcludeFromNotifications);
	EXPECT_EQ(ExHudNotifications::ShouldExcludeSystemNotification("你已向 Beta 发出交换请求。输入 /cancelswap 可取消"), pSwapMeta->m_ExcludeFromNotifications);
}
