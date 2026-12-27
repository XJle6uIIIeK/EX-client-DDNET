#include <engine/shared/websocket_client.h>

#include <gtest/gtest.h>

TEST(ExWebSocket, ParsesWsAndWssUrls)
{
	SExWebSocketConnectConfig Config;
	EXPECT_EQ(ParseExWebSocketUrl("ws://127.0.0.1:9000/ex", Config), "");
	EXPECT_FALSE(Config.m_UseTls);
	EXPECT_EQ(Config.m_Host, "127.0.0.1");
	EXPECT_EQ(Config.m_Port, 9000);
	EXPECT_EQ(Config.m_Path, "/ex");
	EXPECT_EQ(ParseExWebSocketUrl("wss://qmclient.icu/ws", Config), "");
	EXPECT_TRUE(Config.m_UseTls);
	EXPECT_EQ(Config.m_Port, 443);
}

TEST(ExWebSocket, RejectsInvalidUrlsAndTlsBypass)
{
	SExWebSocketConnectConfig Config;
	EXPECT_NE(ParseExWebSocketUrl("http://example.invalid/ws", Config), "");
	EXPECT_NE(ParseExWebSocketUrl("ws://bad host/ws", Config), "");
	EXPECT_NE(ParseExWebSocketUrl("ws://example.invalid:0/ws", Config), "");
	EXPECT_NE(ParseExWebSocketUrl("ws://[::1/ws", Config), "");

	auto pClient = CreateExWebSocketClient({});
	ASSERT_EQ(ParseExWebSocketUrl("wss://example.invalid/ws", Config), "");
	Config.m_AllowInsecureTls = true;
	std::string Error;
	EXPECT_FALSE(pClient->Connect(Config, Error));
	EXPECT_FALSE(Error.empty());
}

TEST(ExWebSocket, BackoffIsBounded)
{
	for(int Attempt = 0; Attempt < 12; ++Attempt)
	{
		const int Delay = ExWebSocketBackoffDelayMs(Attempt, 1000, 5000);
		EXPECT_GE(Delay, 1000);
		EXPECT_LE(Delay, 6251);
	}
}
