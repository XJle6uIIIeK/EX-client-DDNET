#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_MUSIC_LYRICS_EX_SPOTIFY_INTEGRATION_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_MUSIC_LYRICS_EX_SPOTIFY_INTEGRATION_H

#include "music_lyrics_display.h"

#include <game/client/component.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

// 系统媒体会话提供曲目和播放进度，在线查询只使用公开的歌词接口。
class CSpotifyIntegration : public CComponent
{
public:
	CSpotifyIntegration();
	~CSpotifyIntegration() override;

	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnShutdown() override;
	void OnReset() override;
	void OnUpdate() override;

	// 当前句歌词(用于 HUD 歌词岛);无有效歌词时返回 false。
	bool GetCurrentLyric(char *pBuffer, size_t BufferSize) const;
	bool HasCurrentLyric() const;
	bool HasActiveLyrics() const;
	ExMusicLyrics::SSourceSnapshot LyricsSnapshot() const;
	// 当前歌曲身份(标题+歌手的稳定哈希)。
	uint64_t CurrentSongId() const;
	const char *Status() const;

private:
	struct SImpl;
	std::unique_ptr<SImpl> m_pImpl;
};

#endif
