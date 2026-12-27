#include <base/color.h>

#include <game/client/components/exclient/hud_notifications/hud_notifications.h>

#include <gtest/gtest.h>

TEST(ExHudNotifications, BuildsEchoPresentationFromQueuedMessage)
{
	constexpr unsigned FallbackEchoColor = 0x445566;
	const auto PlainEcho = ExHudNotifications::BuildEchoNotificationPayload("Regular echo", FallbackEchoColor);
	EXPECT_STREQ(PlainEcho.m_aText, "Regular echo");
	EXPECT_EQ(PlainEcho.m_Color, FallbackEchoColor);

	const auto ColoredEcho = ExHudNotifications::BuildEchoNotificationPayload("[[$FF7F7F]]禅模式: 开启", FallbackEchoColor);
	const unsigned ExpectedColor = color_cast<ColorHSLA>(ColorRGBA(1.0f, 127.0f / 255.0f, 127.0f / 255.0f, 1.0f)).Pack(false);
	EXPECT_STREQ(ColoredEcho.m_aText, "禅模式: 开启");
	EXPECT_EQ(ColoredEcho.m_Color, ExpectedColor);

	const auto EmptyEcho = ExHudNotifications::BuildEchoNotificationPayload(nullptr, FallbackEchoColor);
	EXPECT_STREQ(EmptyEcho.m_aText, "");
	EXPECT_EQ(EmptyEcho.m_Color, FallbackEchoColor);
}

TEST(ExHudNotifications, ClampsVisibleCount)
{
	EXPECT_EQ(ExHudNotifications::ClampVisibleCount(-1), 1);
	EXPECT_EQ(ExHudNotifications::ClampVisibleCount(0), 1);
	EXPECT_EQ(ExHudNotifications::ClampVisibleCount(3), 3);
	EXPECT_EQ(ExHudNotifications::ClampVisibleCount(20), 8);
}

TEST(ExHudNotifications, ClampsTiming)
{
	EXPECT_EQ(ExHudNotifications::ClampHoldMs(200), 500);
	EXPECT_EQ(ExHudNotifications::ClampHoldMs(2500), 2500);
	EXPECT_EQ(ExHudNotifications::ClampHoldMs(30000), 10000);
	EXPECT_EQ(ExHudNotifications::ClampAnimationMs(0), 0);
	EXPECT_EQ(ExHudNotifications::ClampAnimationMs(9000), 2000);
}

TEST(ExHudNotifications, ClampsTextSize)
{
	EXPECT_EQ(ExHudNotifications::ClampTextSize(0), 1);
	EXPECT_EQ(ExHudNotifications::ClampTextSize(8), 8);
	EXPECT_EQ(ExHudNotifications::ClampTextSize(40), 24);
}

TEST(ExHudNotifications, ScalesSmallTextChrome)
{
	EXPECT_FLOAT_EQ(ExHudNotifications::SmallTextScale(1.0f), 0.33f);
	EXPECT_FLOAT_EQ(ExHudNotifications::PaddingX(1.0f), 1.32f);
	EXPECT_FLOAT_EQ(ExHudNotifications::PaddingY(1.0f), 0.825f);
	EXPECT_FLOAT_EQ(ExHudNotifications::MinBoxWidth(1.0f), 27.06f);
	EXPECT_FLOAT_EQ(ExHudNotifications::PaddingX(8.0f), 4.0f);
	EXPECT_FLOAT_EQ(ExHudNotifications::PaddingY(8.0f), 2.5f);
	EXPECT_FLOAT_EQ(ExHudNotifications::MinBoxWidth(8.0f), 82.0f);
}

TEST(ExHudNotifications, RepeatCounterScaleOvershootsAndSettles)
{
	EXPECT_FLOAT_EQ(ExHudNotifications::RepeatCountElasticScale(-1.0f), 1.0f);
	EXPECT_FLOAT_EQ(ExHudNotifications::RepeatCountElasticScale(0.0f), 1.0f);
	EXPECT_GT(ExHudNotifications::RepeatCountElasticScale(0.5f), 1.0f);
	EXPECT_FLOAT_EQ(ExHudNotifications::RepeatCountElasticScale(1.0f), 1.0f);
	EXPECT_FLOAT_EQ(ExHudNotifications::RepeatCountElasticScale(2.0f), 1.0f);
}

TEST(ExHudNotifications, SelectsTextColorByNotificationKind)
{
	constexpr unsigned SystemColor = 0x111111;
	constexpr unsigned EchoOverrideColor = 0xFF222222;
	constexpr unsigned ChatEchoColor = 0x333333;

	const ExHudNotifications::STextColorConfig System = ExHudNotifications::TextColorConfig(ExHudNotifications::ETextSource::System, 1, SystemColor, EchoOverrideColor, ChatEchoColor);
	EXPECT_EQ(System.m_Color, SystemColor);
	EXPECT_TRUE(System.m_HasAlpha);

	const ExHudNotifications::STextColorConfig EchoInherited = ExHudNotifications::TextColorConfig(ExHudNotifications::ETextSource::Echo, 1, SystemColor, EchoOverrideColor, ChatEchoColor);
	EXPECT_EQ(EchoInherited.m_Color, ChatEchoColor);
	EXPECT_FALSE(EchoInherited.m_HasAlpha);

	const ExHudNotifications::STextColorConfig EchoOverride = ExHudNotifications::TextColorConfig(ExHudNotifications::ETextSource::Echo, 0, SystemColor, EchoOverrideColor, ChatEchoColor);
	EXPECT_EQ(EchoOverride.m_Color, EchoOverrideColor);
	EXPECT_TRUE(EchoOverride.m_HasAlpha);
}
