#ifndef GAME_TCLIENT_NETWORK_VERSION_H
#define GAME_TCLIENT_NETWORK_VERSION_H

// Connection metadata from TaterClient/TClient V10.9.0 (6b4118bf), src/game/version.h.
// Keep local release and build metadata independent of the protocol version.
namespace tclient_network
{
	inline constexpr int DDNET_VERSION = 20010;
	inline constexpr char NAME[] = "TClient";
	inline constexpr char VERSION[] = "10.9.0";
}

#endif
