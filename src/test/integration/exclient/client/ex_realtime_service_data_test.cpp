#include <game/client/components/exclient/ex_realtime_service_data.h>
#include <game/client/components/exclient/sponsor_chat_style.h>

#include <gtest/gtest.h>

#include <cstring>
#include <limits>
#include <string>
#include <utility>

namespace
{
	SExRealtimeMessage Message(const std::string &Type, const std::string &Fields)
	{
		const std::string Json = R"({"type":")" + Type + R"(","data":{)" + Fields + "}}";
		SExRealtimeMessage Result;
		EXPECT_TRUE(ParseExRealtimeMessage(Json.data(), Json.size(), Result));
		return Result;
	}
}

TEST(ExRealtimeServiceData, PrefixedNumericMembersDoNotSupplyNativeStatistics)
{
	const auto Input = Message("playtime", R"("ts\u0000extra":9,"total_seconds\u0000extra":8,"last_start_at\u0000extra":7)");
	const auto Data = ReadExRealtimeServiceData(Input);
	EXPECT_FALSE(Data.m_HasServerTime);
	EXPECT_FALSE(Data.m_HasPlaytimeSeconds);
	EXPECT_FALSE(Data.m_HasSessionStart);
}

TEST(ExRealtimeServiceData, ExactNumericMembersCannotBeShadowed)
{
	const auto Input = Message("playtime", R"("ts\u0000extra":99,"ts":4,"total_seconds\u0000extra":88,"total_seconds":5,"last_start_at\u0000extra":77,"last_start_at":6)");
	const auto Data = ReadExRealtimeServiceData(Input);
	EXPECT_TRUE(Data.m_HasServerTime);
	EXPECT_EQ(Data.m_ServerTime, 4);
	EXPECT_TRUE(Data.m_HasPlaytimeSeconds);
	EXPECT_EQ(Data.m_PlaytimeSeconds, 5);
	EXPECT_TRUE(Data.m_HasSessionStart);
	EXPECT_EQ(Data.m_SessionStart, 6);
}

TEST(ExRealtimeServiceData, ZeroTotalIsPresentWhileZeroTimestampsStayAbsent)
{
	const auto Input = Message("playtime", R"("ts":0,"total_seconds":0,"last_start_at":0)");
	const auto Data = ReadExRealtimeServiceData(Input);
	EXPECT_FALSE(Data.m_HasServerTime);
	EXPECT_TRUE(Data.m_HasPlaytimeSeconds);
	EXPECT_EQ(Data.m_PlaytimeSeconds, 0);
	EXPECT_FALSE(Data.m_HasSessionStart);
}

TEST(ExRealtimeServiceData, FractionsKeepOriginalTruncationAndPositiveTimestampChecks)
{
	const auto Input = Message("playtime", R"("ts":1234.75,"total_seconds":12.9,"last_start_at":0.75)");
	const auto Data = ReadExRealtimeServiceData(Input);
	EXPECT_TRUE(Data.m_HasServerTime);
	EXPECT_EQ(Data.m_ServerTime, 1234);
	EXPECT_TRUE(Data.m_HasPlaytimeSeconds);
	EXPECT_EQ(Data.m_PlaytimeSeconds, 12);
	EXPECT_FALSE(Data.m_HasSessionStart);
}

TEST(ExRealtimeServiceData, InvalidNumericValuesRemainAbsent)
{
	for(const char *pValue : {"-1", "-0.25", "9223372036854775808.0", "true", "\"1\"", "null", "[]", "{}"})
	{
		SCOPED_TRACE(pValue);
		const auto Input = Message("playtime", std::string(R"("ts":)") + pValue + R"(,"total_seconds":)" + pValue + R"(,"last_start_at":)" + pValue);
		const auto Data = ReadExRealtimeServiceData(Input);
		EXPECT_FALSE(Data.m_HasServerTime);
		EXPECT_FALSE(Data.m_HasPlaytimeSeconds);
		EXPECT_FALSE(Data.m_HasSessionStart);
	}
}

TEST(ExRealtimeServiceData, MaximumIntegerStatisticsRetainTheirFullRange)
{
	const auto Input = Message("playtime", R"("ts":9223372036854775807,"total_seconds":9223372036854775807,"last_start_at":9223372036854775807)");
	const auto Data = ReadExRealtimeServiceData(Input);
	EXPECT_TRUE(Data.m_HasServerTime);
	EXPECT_EQ(Data.m_ServerTime, std::numeric_limits<int64_t>::max());
	EXPECT_TRUE(Data.m_HasPlaytimeSeconds);
	EXPECT_EQ(Data.m_PlaytimeSeconds, std::numeric_limits<int64_t>::max());
	EXPECT_TRUE(Data.m_HasSessionStart);
	EXPECT_EQ(Data.m_SessionStart, std::numeric_limits<int64_t>::max());
}

TEST(ExRealtimeServiceData, ParserAliasesDoNotBecomeNewNativeStatisticsFields)
{
	const auto Input = Message("playtime", R"("server_time":20,"time":30,"playtime_seconds":40,"playtime":50)");
	ASSERT_TRUE(Input.m_HasServerTime);
	ASSERT_TRUE(Input.m_HasPlaytimeSeconds);
	const auto Data = ReadExRealtimeServiceData(Input);
	EXPECT_FALSE(Data.m_HasServerTime);
	EXPECT_FALSE(Data.m_HasPlaytimeSeconds);
	EXPECT_FALSE(Data.m_HasSessionStart);
}

TEST(ExRealtimeServiceData, InvalidActionTextCannotBecomeStartOrStop)
{
	for(const std::string &Action : {std::string("start\\u0000extra"), std::string("stop\\u0000extra"), std::string("\x80"), std::string("start\\n"), std::string("")})
	{
		SCOPED_TRACE(::testing::PrintToString(Action));
		const auto Input = Message("playtime", R"("total_seconds":5,"action":")" + Action + '"');
		const auto Data = ReadExRealtimeServiceData(Input);
		EXPECT_EQ(Data.m_PlaytimeAction, EExRealtimePlaytimeAction::NONE);
		EXPECT_TRUE(Data.m_HasPlaytimeSeconds);
		EXPECT_EQ(Data.m_PlaytimeSeconds, 5);
	}
}

TEST(ExRealtimeServiceData, ActionMemberMustMatchCompletelyAndCannotShadowExactMember)
{
	const auto Missing = Message("playtime", R"("action\u0000extra":"stop")");
	EXPECT_EQ(ReadExRealtimeServiceData(Missing).m_PlaytimeAction, EExRealtimePlaytimeAction::NONE);
	const auto Exact = Message("playtime", R"("action\u0000extra":"stop","action":"start")");
	EXPECT_EQ(ReadExRealtimeServiceData(Exact).m_PlaytimeAction, EExRealtimePlaytimeAction::START);
}

TEST(ExRealtimeServiceData, ActionsRetainCaseSensitiveMatching)
{
	for(const auto &[Action, Expected] : {std::pair{"start", EExRealtimePlaytimeAction::START}, std::pair{"stop", EExRealtimePlaytimeAction::STOP}, std::pair{"START", EExRealtimePlaytimeAction::NONE}, std::pair{"resume", EExRealtimePlaytimeAction::NONE}})
	{
		SCOPED_TRACE(Action);
		const auto Input = Message("playtime", std::string(R"("action":")") + Action + '"');
		EXPECT_EQ(ReadExRealtimeServiceData(Input).m_PlaytimeAction, Expected);
	}
}

TEST(ExRealtimeServiceData, EventKindsKeepTheirExistingConsumptionBoundaries)
{
	for(const char *pType : {"time", "sponsors", "title_profile", "title_status"})
	{
		SCOPED_TRACE(pType);
		const auto Input = Message(pType, R"("ts":4,"total_seconds":5,"last_start_at":6,"action":"stop")");
		const auto Data = ReadExRealtimeServiceData(Input);
		EXPECT_EQ(Data.m_HasServerTime, std::string(pType) == "time");
		EXPECT_FALSE(Data.m_HasPlaytimeSeconds);
		EXPECT_FALSE(Data.m_HasSessionStart);
		EXPECT_EQ(Data.m_PlaytimeAction, EExRealtimePlaytimeAction::NONE);
	}
}

TEST(ExRealtimeServiceData, ProfileAuthenticationStillRequiresInteger200AndValidTitle)
{
	for(const auto &[Status, Expected] : {std::pair{"200", true}, std::pair{"200.0", false}, std::pair{"401", false}, std::pair{"true", false}, std::pair{"\"200\"", false}, std::pair{"null", false}})
	{
		SCOPED_TRACE(Status);
		const auto Input = Message("title_profile", std::string(R"("title":"Title","authenticated":true,"status":)") + Status);
		EXPECT_EQ(ReadExRealtimeServiceData(Input).m_TitleAuthenticated, Expected);
	}
}

TEST(ExRealtimeServiceData, ProfilePublicationAcceptsOnlyAValidSuccessOrExplicitUnauthorizedResponse)
{
	for(const auto &[Status, Accepted] : {std::pair{"200", true}, std::pair{"401", true}, std::pair{"200.0", false}, std::pair{"500", false}, std::pair{"null", false}})
	{
		SCOPED_TRACE(Status);
		const auto Input = Message("title_profile", std::string(R"("title":"Title","status":)") + Status);
		EXPECT_EQ(ReadExRealtimeServiceData(Input).m_TitleProfileAccepted, Accepted);
	}
	// 含 NUL 的标题在解析层就被拒绝，这里只要求发布结果保持未接受。
	const std::string InvalidTitleJson = R"({"type":"title_profile","data":{"title":"bad\u0000title","status":200}})";
	SExRealtimeMessage InvalidTitle;
	ParseExRealtimeMessage(InvalidTitleJson.data(), InvalidTitleJson.size(), InvalidTitle);
	EXPECT_FALSE(ReadExRealtimeServiceData(InvalidTitle).m_TitleProfileAccepted);
	const auto ShadowedStatus = Message("title_profile", R"("title":"Title","status\u0000extra":401)");
	EXPECT_FALSE(ReadExRealtimeServiceData(ShadowedStatus).m_TitleProfileAccepted);
}

TEST(ExRealtimeServiceData, UnknownStatusCannotAuthenticateOrShadowAnExactStatus)
{
	const auto Missing = Message("title_profile", R"("title":"Title","status\u0000extra":200,"authenticated":true)");
	EXPECT_FALSE(ReadExRealtimeServiceData(Missing).m_TitleAuthenticated);
	const auto Exact = Message("title_profile", R"("title":"Title","status\u0000extra":401,"status":200)");
	EXPECT_TRUE(ReadExRealtimeServiceData(Exact).m_TitleAuthenticated);
}

TEST(ExRealtimeServiceData, NativeProfileTextUsesExactMembersInsteadOfUnknownPrefixes)
{
	const auto Input = Message("title_profile", R"("title\u0000extra":"Bad","title":"好名字","bound_name\u0000extra":"Bad","bound_name":"玩家😀","style\u0000extra":"Bad","style":"gold","status":200)");
	const auto Data = ReadExRealtimeServiceData(Input);
	EXPECT_STREQ(Data.m_pTitle, "好名字");
	EXPECT_STREQ(Data.m_pBoundName, "玩家😀");
	EXPECT_STREQ(Data.m_pStyle, "gold");
	EXPECT_TRUE(Data.m_TitleAuthenticated);
}

TEST(ExRealtimeServiceData, MissingProfileFieldsKeepWholeSnapshotDefaults)
{
	const auto Input = Message("title_profile", R"("status":200,"title\u0000extra":"Bad","bound_name\u0000extra":"Bad","style\u0000extra":"Bad")");
	const auto Data = ReadExRealtimeServiceData(Input);
	EXPECT_STREQ(Data.m_pTitle, "");
	EXPECT_STREQ(Data.m_pBoundName, "");
	EXPECT_STREQ(Data.m_pStyle, "");
	EXPECT_FALSE(Data.m_TitleProfileAccepted);
	EXPECT_FALSE(Data.m_TitleAuthenticated);
	EXPECT_FALSE(Data.m_ChatStyleSupported);
	EXPECT_FALSE(Data.m_AppearanceSupported);
}

TEST(ExRealtimeServiceData, ExplicitEmptyTitleKeepsSponsorProfileAuthenticated)
{
	const auto Input = Message("title_profile", R"("status":200,"title":"","chat_style":"platinum")");
	const auto Data = ReadExRealtimeServiceData(Input);
	EXPECT_TRUE(Data.m_TitleProfileAccepted);
	EXPECT_TRUE(Data.m_TitleAuthenticated);
	EXPECT_STREQ(Data.m_pTitle, "");
	EXPECT_TRUE(Data.m_ChatStyleSupported);
	EXPECT_EQ(Data.m_ChatStyle, EExSponsorChatStyle::PLATINUM);
}

TEST(ExRealtimeServiceData, TitleProfileRejectsOverlongOrNonSingleLineText)
{
	for(const char *pTitle : {"123456789", "bad\\ntext", "bad\\u0000text", "bad\\u202etext"})
	{
		SCOPED_TRACE(pTitle);
		const std::string Json = std::string(R"({"type":"title_profile","data":{"status":200,"title":")") + pTitle + R"("}})";
		SExRealtimeMessage Message;
		const bool Parsed = ParseExRealtimeMessage(Json.data(), Json.size(), Message);
		// 嵌入 NUL 的成员由 ex_json::Text 判为非法，整条消息被拒收；其余非法标题
		// 可以解析成功，再由标题校验拒绝。两条路径都必须导致不可认证。
		EXPECT_EQ(Parsed, std::strcmp(pTitle, "bad\\u0000text") != 0);
		if(Parsed)
			EXPECT_FALSE(ReadExRealtimeServiceData(Message).m_TitleAuthenticated);
	}
}

TEST(ExRealtimeServiceData, TitleProfilePreservesSupplementaryAndCombiningCodePoints)
{
	const std::string Title = "[𠮷e\u0301\U0001f469\u200d\U0001f4bb]";
	const auto Input = Message("title_profile", std::string(R"("status":200,"title":")") + Title + '"');
	const auto Data = ReadExRealtimeServiceData(Input);
	EXPECT_TRUE(Data.m_TitleAuthenticated);
	EXPECT_EQ(Title, Data.m_pTitle);
}

TEST(ExRealtimeServiceData, InvalidOptionalChatStyleDoesNotDiscardValidProfile)
{
	for(const std::string &Style : {std::string("soft_glow\\u0000extra"), std::string("platinum\\u0000extra"), std::string("\x80")})
	{
		SCOPED_TRACE(::testing::PrintToString(Style));
		const auto Input = Message("title_profile", R"("status":200,"title":"Title","chat_style":")" + Style + '"');
		const auto Data = ReadExRealtimeServiceData(Input);
		EXPECT_TRUE(Data.m_TitleAuthenticated);
		EXPECT_FALSE(Data.m_ChatStyleSupported);
		EXPECT_EQ(Data.m_ChatStyle, EExSponsorChatStyle::NONE);
	}
}

TEST(ExRealtimeServiceData, ChatStyleUsesExactMemberAndKeepsValidUnknownOrEmptySupport)
{
	for(const auto &[Style, Expected] : {std::pair{"fluid", EExSponsorChatStyle::FLUID}, std::pair{"platinum", EExSponsorChatStyle::PLATINUM}, std::pair{"future", EExSponsorChatStyle::NONE}, std::pair{"", EExSponsorChatStyle::NONE}})
	{
		SCOPED_TRACE(Style);
		const auto Input = Message("title_profile", std::string(R"("title":"Title","status":200,"chat_style\u0000extra":"fluid","chat_style":")") + Style + '"');
		const auto Data = ReadExRealtimeServiceData(Input);
		EXPECT_TRUE(Data.m_ChatStyleSupported);
		EXPECT_EQ(Data.m_ChatStyle, Expected);
	}
}

TEST(ExRealtimeServiceData, UnknownAppearanceMemberDoesNotSupplyProfileAppearance)
{
	const auto Input = Message("title_profile", R"("title":"Title","status":200,"appearance\u0000extra":{"style":"sun","color":0,"opacity":0})");
	const auto Data = ReadExRealtimeServiceData(Input);
	EXPECT_TRUE(Data.m_TitleAuthenticated);
	EXPECT_FALSE(Data.m_AppearanceSupported);
	EXPECT_EQ(Data.m_Appearance, SExTitleAppearance{});
}

TEST(ExRealtimeServiceData, NestedAppearanceRequiredMembersMustMatchCompletely)
{
	const char *apNames[] = {"style", "color", "opacity"};
	const char *apValues[] = {"\"sun\"", "0", "0"};
	for(int BadField = 0; BadField < 3; ++BadField)
	{
		SCOPED_TRACE(apNames[BadField]);
		std::string Fields = R"("title":"Title","status":200,"appearance":{)";
		for(int Field = 0; Field < 3; ++Field)
			Fields += std::string(Field == 0 ? "\"" : ",\"") + apNames[Field] + (Field == BadField ? "\\u0000extra" : "") + "\":" + apValues[Field];
		Fields += '}';
		const auto Input = Message("title_profile", Fields);
		const auto Data = ReadExRealtimeServiceData(Input);
		EXPECT_TRUE(Data.m_TitleAuthenticated);
		EXPECT_FALSE(Data.m_AppearanceSupported);
		EXPECT_EQ(Data.m_Appearance, SExTitleAppearance{});
	}
}

TEST(ExRealtimeServiceData, ExactAppearanceCannotBeShadowedAndPreservesZeroValues)
{
	const auto Input = Message("title_profile", R"("title":"Title","status":200,"appearance\u0000extra":{},"appearance":{"style\u0000extra":"moon","style":"sun","color\u0000extra":9,"color":0,"opacity\u0000extra":99,"opacity":0})");
	const auto Data = ReadExRealtimeServiceData(Input);
	EXPECT_TRUE(Data.m_AppearanceSupported);
	EXPECT_EQ(Data.m_Appearance, (SExTitleAppearance{EExTitleBadgeStyle::SUN, 0, 0}));
}

TEST(ExRealtimeServiceData, InvalidAppearanceStyleFallsBackWithoutLosingValidTitle)
{
	for(const std::string &Style : {std::string("sun\\u0000extra"), std::string("moon\\u0000extra"), std::string("\x80")})
	{
		SCOPED_TRACE(::testing::PrintToString(Style));
		const auto Input = Message("title_profile", R"("title":"Title","status":200,"appearance":{"style":")" + Style + R"(","color":0,"opacity":0})");
		const auto Data = ReadExRealtimeServiceData(Input);
		EXPECT_TRUE(Data.m_TitleAuthenticated);
		EXPECT_FALSE(Data.m_AppearanceSupported);
		EXPECT_EQ(Data.m_Appearance, SExTitleAppearance{});
	}
}

TEST(ExRealtimeServiceData, AddressLimitStatusKeepsExactMemberTypeAndEventRules)
{
	for(const char *pFields : {R"("status\u0000extra":409)", R"("status":409.0)", R"("status":"409")"})
	{
		SCOPED_TRACE(pFields);
		const auto Input = Message("title_status", pFields);
		EXPECT_FALSE(ReadExRealtimeServiceData(Input).m_TitleAddressLimitReached);
	}
	const auto Exact = Message("title_status", R"("status\u0000extra":200,"status":409)");
	EXPECT_TRUE(ReadExRealtimeServiceData(Exact).m_TitleAddressLimitReached);
	const auto Profile = Message("title_profile", R"("status":409)");
	EXPECT_FALSE(ReadExRealtimeServiceData(Profile).m_TitleAddressLimitReached);
}

TEST(ExRealtimeServiceData, BorrowedProfileTextRemainsValidWhileMovedPayloadOwnerLives)
{
	auto Input = Message("title_profile", R"("title":"Title","bound_name":"玩家😀","style":"gold","status":200)");
	const auto Data = ReadExRealtimeServiceData(Input);
	const auto Owner = std::move(Input);
	ASSERT_NE(Owner.m_pPayload, nullptr);
	EXPECT_STREQ(Data.m_pTitle, "Title");
	EXPECT_STREQ(Data.m_pBoundName, "玩家😀");
	EXPECT_STREQ(Data.m_pStyle, "gold");
}

TEST(ExRealtimeServiceData, PingWithoutPayloadProducesNoServiceChanges)
{
	SExRealtimeMessage Input;
	const std::string Json = R"({"type":"ping"})";
	ASSERT_TRUE(ParseExRealtimeMessage(Json.data(), Json.size(), Input));
	ASSERT_EQ(Input.m_pPayload, nullptr);
	const auto Data = ReadExRealtimeServiceData(Input);
	EXPECT_FALSE(Data.m_HasServerTime);
	EXPECT_FALSE(Data.m_HasPlaytimeSeconds);
	EXPECT_FALSE(Data.m_HasSessionStart);
	EXPECT_FALSE(Data.m_TitleAuthenticated);
	EXPECT_FALSE(Data.m_TitleAddressLimitReached);
	EXPECT_EQ(Data.m_PlaytimeAction, EExRealtimePlaytimeAction::NONE);
}

TEST(ExRealtimeServiceData, TitleProfileDetectsExtendedAndLegacyServerCapabilities)
{
	const auto Extended = Message("title_profile", R"("status":200,"title":"星轨","appearance":{"style":"earth","color":4169960,"opacity":63,"text_style":0,"backdrop_enabled":true,"backdrop_shape":"horizon","show_logo":false,"text_color_mode":"custom","text_color":13283823,"text_brackets":false,"text_shimmer":false})");
	const auto Data = ReadExRealtimeServiceData(Extended);
	ASSERT_TRUE(Data.m_TitleAuthenticated);
	EXPECT_TRUE(Data.m_AppearanceSupported);
	EXPECT_TRUE(Data.m_ExtendedAppearanceSupported);
	EXPECT_EQ(Data.m_Appearance.m_Style, EExTitleBadgeStyle::EARTH);
	EXPECT_EQ(Data.m_Appearance.m_BackdropShape, EExTitleBackdropShape::HORIZON);
	EXPECT_EQ(Data.m_Appearance.m_TextColorMode, EExTitleTextColorMode::CUSTOM);
	EXPECT_FALSE(Data.m_Appearance.m_ShowLogo);
	EXPECT_FALSE(Data.m_Appearance.m_TextShimmer);

	const auto Legacy = Message("title_profile", R"("status":200,"title":"旧头衔","appearance":{"style":"sun","color":1193046,"opacity":90,"text_style":3})");
	const auto Old = ReadExRealtimeServiceData(Legacy);
	EXPECT_TRUE(Old.m_AppearanceSupported);
	EXPECT_TRUE(Old.m_TextStyleSupported);
	EXPECT_FALSE(Old.m_ExtendedAppearanceSupported);
	EXPECT_FALSE(Old.m_Appearance.m_BackdropEnabled);
	EXPECT_EQ(Old.m_Appearance.m_TextStyle, 3);
}
