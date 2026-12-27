#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_MUSIC_LYRICS_EX_SPOTIFY_CRYPTO_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_MUSIC_LYRICS_EX_SPOTIFY_CRYPTO_H

#include <cstddef>
#include <string>

// Spotify TOTP(open.spotify.com/api/token)所需的 SHA1 / HMAC-SHA1。
// 输入仅在本次调用中借用，摘要按值返回。
namespace ExSpotifyCrypto
{
	// 计算 HMAC-SHA1,返回 20 字节原始摘要。
	std::string HmacSha1(const unsigned char *pKey, size_t KeyLen, const unsigned char *pData, size_t DataLen);
} // namespace ExSpotifyCrypto

#endif
