#include "qm_spotify_integration.h"

#include "music_lyrics_community_format.h"
#include "qm_spotify_parser.h"
#include "qm_spotify_progress.h"

#include <base/system.h>

#include <engine/external/json-parser/json.h>
#include <engine/http.h>
#include <engine/shared/config.h>

#include <game/client/components/qmclient/netease/netease_lyric_parser.h>
#include <game/client/components/qmclient/netease/netease_lyric_timeline.h>
#include <game/client/components/system_media_controls.h>
#include <game/client/gameclient.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string_view>
#include <utility>

namespace
{
	uint64_t IdentityHash(std::string_view Title, std::string_view Artist)
	{
		uint64_t Hash = 1469598103934665603ull;
		auto Mix = [&Hash](char C) {
			Hash ^= (unsigned char)C;
			Hash *= 1099511628211ull;
		};
		for(char C : Title)
			Mix(C);
		Mix('\x1f');
		for(char C : Artist)
			Mix(C);
		return Hash;
	}
	std::string UrlEncode(std::string_view Text)
	{
		constexpr const char HEX[] = "0123456789ABCDEF";
		std::string Result;
		Result.reserve(Text.size() * 3);
		for(unsigned char C : Text)
		{
			if((C >= 'A' && C <= 'Z') || (C >= 'a' && C <= 'z') || (C >= '0' && C <= '9') || C == '-' || C == '.' || C == '_' || C == '~')
			{
				Result += (char)C;
			}
			else
			{
				Result += '%';
				Result += HEX[C >> 4];
				Result += HEX[C & 0x0F];
			}
		}
		return Result;
	}

	void Trim(std::string &Text)
	{
		const auto First = Text.find_first_not_of(" \t\r\n");
		if(First == std::string::npos)
		{
			Text.clear();
			return;
		}
		Text.erase(0, First);
		Text.erase(Text.find_last_not_of(" \t\r\n") + 1);
	}

	void NormalizeTrack(std::string &Title, std::string &Artist)
	{
		Trim(Title);
		Trim(Artist);
		for(const char *pSuffix : {" - YouTube Music", " - YouTube", " (Official Music Video)", " (Official Video)", " (Official Audio)", " (Lyrics)", " [Official Video]", " [Official Audio]"})
		{
			const auto Length = str_length(pSuffix);
			if(Title.size() > (size_t)Length && str_comp_nocase(Title.c_str() + Title.size() - Length, pSuffix) == 0)
				Title.resize(Title.size() - Length);
		}
		if(const auto Album = Artist.find(" • "); Album != std::string::npos)
			Artist.resize(Album);
		for(const char *pSuffix : {" - Topic", "VEVO"})
		{
			const auto Length = str_length(pSuffix);
			if(Artist.size() > (size_t)Length && str_comp_nocase(Artist.c_str() + Artist.size() - Length, pSuffix) == 0)
				Artist.resize(Artist.size() - Length);
		}
		for(const char *pSeparator : {" - ", " – ", " — "})
		{
			const auto Pos = Title.find(pSeparator);
			if(Pos == std::string::npos || Pos == 0)
				continue;
			const auto Prefix = Title.substr(0, Pos);
			if(Artist.empty() || !str_comp_nocase(Prefix.c_str(), Artist.c_str()) || !str_comp_nocase(Artist.c_str(), "YouTube Music"))
			{
				Artist = Prefix;
				Title.erase(0, Pos + str_length(pSeparator));
			}
			break;
		}
		Trim(Title);
		Trim(Artist);
	}

	const json_value *Member(const json_value *pObj, const char *pKey)
	{
		if(pObj && pObj->type == json_object)
			for(unsigned i = 0; i < pObj->u.object.length; ++i)
			{
				const auto &Entry = pObj->u.object.values[i];
				if(std::string_view(Entry.name, Entry.name_length) == pKey)
					return Entry.value;
			}
		return nullptr;
	}

	bool SameField(const json_value *pField, const std::string &Expected)
	{
		return pField && pField->type == json_string && pField->u.string.length == Expected.size() &&
		       str_comp_nocase(pField->u.string.ptr, Expected.c_str()) == 0;
	}

	int64_t MatchTrack(const json_value *pRoot, const std::string &Title, const std::string &Artist, int64_t Duration)
	{
		const auto *pSongs = Member(Member(pRoot, "result"), "songs");
		if(!pSongs || pSongs->type != json_array)
			return 0;
		int64_t Id = 0;
		int64_t Best = 10001;
		for(unsigned i = 0; i < pSongs->u.array.length; i++)
		{
			const auto *pTrack = pSongs->u.array.values[i];
			const auto *pId = Member(pTrack, "id");
			const auto *pArtists = Member(pTrack, "artists");
			const auto *pTime = Member(pTrack, "duration");
			if(!pId || pId->type != json_integer || pId->u.integer <= 0 ||
				!pArtists || pArtists->type != json_array || !SameField(Member(pTrack, "name"), Title))
				continue;
			bool Matched = false;
			for(unsigned j = 0; j < pArtists->u.array.length; j++)
				Matched |= SameField(Member(pArtists->u.array.values[j], "name"), Artist);
			if(!Matched || !pTime || pTime->type != json_integer || pTime->u.integer <= 0)
				continue;
			const int64_t Delta = Duration > 0 ? std::abs(Duration - pTime->u.integer) : 0;
			if(Delta < Best)
			{
				Best = Delta;
				Id = pId->u.integer;
			}
		}
		return Id;
	}

	bool ParseTimedLyrics(const json_value *pRoot, QmMusicLyrics::SLyricsData &Data)
	{
		const auto *pText = Member(Member(pRoot, "lrc"), "lyric");
		if(!pText || pText->type != json_string)
			return false;
		return NeteaseLyrics::ParseLrc(std::string_view(pText->u.string.ptr, pText->u.string.length), &Data.m_Timeline) &&
		       Data.m_Timeline.m_HasTiming && Data.HasLyrics();
	}
} // namespace

struct CSpotifyIntegration::SImpl
{
	enum class EStep
	{
		WAIT,
		LRCLIB,
		SEARCH,
		LRC,
		FINISHED
	};
	EStep m_Step = EStep::WAIT;
	std::shared_ptr<IHttpRequest> m_pRequest;
	std::string m_Title, m_Artist, m_App;
	uint64_t m_SongId = 0;
	int64_t m_PositionMs = 0;
	int64_t m_StartTick = 0;
	int64_t m_Duration = 0;
	int64_t m_RetryAt = 0;
	bool m_Retried = false;
	bool m_HasLyrics = false;
	bool m_Playing = false;
	QmMusicLyrics::SLyricsData m_Lyrics;
	const char *m_pStatus = "Waiting for a media session";

	void Reset()
	{
		if(m_pRequest)
			m_pRequest->Abort();
		*this = SImpl{};
	}

	void Request(IHttp *pHttp, EStep Step, const std::string &Url)
	{
		m_Step = Step;
		m_pStatus = "Looking for synced lyrics";
		m_pRequest = std::shared_ptr<IHttpRequest>(HttpGet(Url.c_str()));
		m_pRequest->LogProgress(HTTPLOG::NONE);
		m_pRequest->FailOnErrorStatus(false);
		m_pRequest->Timeout(CTimeout{4000, 9000, 256, 6});
		m_pRequest->MaxResponseSize(2 << 20);
		m_pRequest->HeaderString("User-Agent", "EXclient/1.0");
		pHttp->Run(m_pRequest);
	}

	void Poll(IHttp *pHttp)
	{
		if(m_Step == EStep::FINISHED && m_RetryAt && time_get() >= m_RetryAt)
		{
			m_RetryAt = 0;
			m_Retried = true;
			m_Step = EStep::WAIT;
		}
		if(m_Step == EStep::WAIT)
		{
			if(!m_Playing || time_get() - m_StartTick < time_freq() / 2)
				return;
			Request(pHttp, EStep::LRCLIB, "https://lrclib.net/api/get?artist_name=" + UrlEncode(m_Artist) + "&track_name=" + UrlEncode(m_Title));
			return;
		}
		if(!m_pRequest || !m_pRequest->Done())
			return;
		auto pRequest = std::move(m_pRequest);
		const bool Ok = pRequest->State() == EHttpState::DONE && pRequest->StatusCode() == 200;
		QmMusicLyrics::SLyricsData Data;
		if(m_Step == EStep::LRCLIB)
		{
			unsigned char *pBytes = nullptr;
			size_t Size = 0;
			if(Ok)
				pRequest->Result(&pBytes, &Size);
			if(!pBytes || !QmSpotify::ParseLrclib(std::string_view((const char *)pBytes, Size), &Data) ||
				!Data.HasLyrics() || !Data.m_Timeline.m_HasTiming ||
				(m_Duration > 0 && Data.m_Song.m_DurationMs > 0 && std::abs(m_Duration - Data.m_Song.m_DurationMs) > 10000))
			{
				Request(pHttp, EStep::SEARCH, "https://music.163.com/api/search/get?s=" + UrlEncode(m_Artist + " " + m_Title) + "&type=1&limit=5&offset=0");
				return;
			}
			m_pStatus = "Synced lyrics from LRCLIB";
		}
		else
		{
			std::unique_ptr<json_value, decltype(&json_value_free)> pRoot(Ok ? pRequest->ResultJson() : nullptr, json_value_free);
			if(m_Step == EStep::SEARCH)
			{
				const auto Id = MatchTrack(pRoot.get(), m_Title, m_Artist, m_Duration);
				if(Id)
				{
					Request(pHttp, EStep::LRC, "https://music.163.com/api/song/lyric?id=" + std::to_string(Id) + "&lv=1&kv=1&tv=-1");
					return;
				}
			}
			if(m_Step != EStep::LRC || !ParseTimedLyrics(pRoot.get(), Data))
			{
				m_Step = EStep::FINISHED;
				m_pStatus = Ok ? "No synced lyrics for this track" : "Lyrics service unavailable";
				if(!Ok && !m_Retried)
					m_RetryAt = time_get() + 30 * time_freq();
				return;
			}
			m_pStatus = "Synced lyrics from NetEase";
		}
		Data.m_Song.m_Title = m_Title;
		Data.m_Song.m_Artist = m_Artist;
		m_Lyrics = std::move(Data);
		m_HasLyrics = true;
		m_Step = EStep::FINISHED;
	}
};

CSpotifyIntegration::CSpotifyIntegration() : m_pImpl(std::make_unique<SImpl>()) {}
CSpotifyIntegration::~CSpotifyIntegration() = default;
void CSpotifyIntegration::OnInit() { m_pImpl->Reset(); }
void CSpotifyIntegration::OnShutdown() { m_pImpl->Reset(); }
void CSpotifyIntegration::OnReset() { m_pImpl->Reset(); }

void CSpotifyIntegration::OnUpdate()
{
	auto &State = *m_pImpl;
	CSystemMediaControls::SState Media{};
	if(!GameClient() || !g_Config.m_QmLyricsEnable || !g_Config.m_QmBrowserLyrics || !g_Config.m_QmSmtcEnable ||
		!GameClient()->m_SystemMediaControls.GetStateSnapshot(Media) || Media.m_PlaybackState == CSystemMediaControls::EPlaybackState::Stopped)
	{
		if(State.m_SongId || State.m_pRequest)
			State.Reset();
		State.m_pStatus = g_Config.m_QmSmtcEnable ? "Waiting for a media session" : "Enable system media controls";
		return;
	}
	std::string Title(Media.m_aTitle), Artist(Media.m_aArtist);
	NormalizeTrack(Title, Artist);
	if(Title.empty() || Artist.empty())
	{
		if(State.m_SongId)
			State.Reset();
		State.m_pStatus = "Missing title or artist in the media session";
		return;
	}
	if(Media.m_PositionUpdatedTick <= 0 || (Media.m_DurationMs <= 0 && Media.m_PositionMs <= 0))
	{
		if(State.m_SongId)
			State.Reset();
		State.m_pStatus = "Player does not report playback position";
		return;
	}
	if(State.m_Title != Title || State.m_Artist != Artist || State.m_App != Media.m_aSourceAppId)
	{
		State.Reset();
		State.m_Title = std::move(Title);
		State.m_Artist = std::move(Artist);
		State.m_App = Media.m_aSourceAppId;
		State.m_SongId = IdentityHash(State.m_Title, State.m_Artist);
		State.m_StartTick = time_get();
	}
	State.m_Duration = Media.m_DurationMs;
	State.m_Playing = Media.m_Playing;
	State.m_PositionMs = std::max<int64_t>(0, Media.m_PositionMs);
	if(Media.m_Playing)
		State.m_PositionMs = QmSpotify::ExtrapolatePositionMs(State.m_PositionMs, Media.m_PositionUpdatedTick, time(), time_freq(), Media.m_PlaybackRate);
	State.Poll(Http());
}

const char *CSpotifyIntegration::Status() const { return m_pImpl->m_pStatus; }
uint64_t CSpotifyIntegration::CurrentSongId() const { return m_pImpl->m_SongId; }
bool CSpotifyIntegration::HasCurrentLyric() const { return g_Config.m_QmLyricsInMediaIsland && !LyricsSnapshot().m_Original.empty(); }
bool CSpotifyIntegration::HasActiveLyrics() const { return g_Config.m_QmLyricsInMediaIsland && m_pImpl->m_HasLyrics && m_pImpl->m_Playing; }

bool CSpotifyIntegration::GetCurrentLyric(char *pBuffer, size_t BufferSize) const
{
	if(!pBuffer || !BufferSize)
		return false;
	pBuffer[0] = '\0';
	if(!HasCurrentLyric())
		return false;
	const auto Text = NeteaseLyrics::TruncateUtf8(LyricsSnapshot().m_Original, BufferSize - 1);
	str_copy(pBuffer, Text.c_str(), BufferSize);
	return pBuffer[0] != '\0';
}

QmMusicLyrics::SSourceSnapshot CSpotifyIntegration::LyricsSnapshot() const
{
	const auto &State = *m_pImpl;
	if(!State.m_HasLyrics)
		return {};
	const auto Line = NeteaseLyrics::SelectCurrentLine(State.m_Lyrics.m_Timeline, State.m_PositionMs);
	const auto *p = Line.m_pLine;
	return {State.m_SongId, 0, 0, State.m_Playing, &State.m_Lyrics,
		p ? std::string_view(p->m_Text) : std::string_view{}, QmMusicLyrics::TranslationAt(State.m_Lyrics, Line.m_Index),
		p ? p->m_StartMs : -1, p ? p->m_EndMs : -1, State.m_PositionMs, {}, false};
}
