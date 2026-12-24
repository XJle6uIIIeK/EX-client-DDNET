#include <map>
#include "music_lyrics_presentation.h"

#include "music_lyrics_display.h"

#include <base/secure.h>
#include <base/time.h>

#include <engine/client.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>

#include <game/client/components/qmclient/netease_hook/qm_netease_hook_protocol.h>
#include <game/client/gameclient.h>
#include <game/localization.h>

#include <new>
#include <stdexcept>
#include <string>

namespace
{
	std::string s_CurrentText;
	int NextGroupDelayMs()
	{
		// 组间按整秒随机等待 360～1200 秒，组内句间隔仍为 3 秒。
		return (360 + secure_rand_below(841)) * 1000;
	}
}

void CQmLyricsPresentation::OnConsoleInit()
{
	Console()->Register("+qm_sing", "", CFGFLAG_CLIENT, ConSing, this, "Double-tap the bound key within 400 ms to send the current lyric to public chat");
}

void CQmLyricsPresentation::ConSing(IConsole::IResult *pResult, void *pUserData)
{
	auto *pThis = static_cast<CQmLyricsPresentation *>(pUserData);
	if(!g_Config.m_QmLyricsEnable)
	{
		pThis->m_Singing.Reset();
		return;
	}
	if(pResult->GetInteger(0) == 0)
	{
		pThis->m_Singing.OnStroke(false, 0, {});
		return;
	}
	int64_t NowMs = 0;
	std::string Message;
	try
	{
		int SourceId;
		const auto Source = pThis->CurrentSource(SourceId);
		pThis->SynchronizeSinging(Source, SourceId);
		// time_freq 固定为纳秒频率，先除避免长时间运行后中间乘法溢出。
		NowMs = time_get() / (time_freq() / 1000);
		Message = pThis->m_Singing.OnStroke(true, NowMs, Source.m_Original);
	}
	catch(const std::bad_alloc &)
	{
		return;
	}
	catch(const std::length_error &)
	{
		return;
	}
	if(!Message.empty())
	{
		const bool Sent = pThis->GameClient()->m_Chat.SendAutomaticChat(g_Config.m_ClDummy, Message.c_str());
		pThis->m_Humming.OnSingingResult(Sent, NowMs, NextGroupDelayMs());
	}
}

void CQmLyricsPresentation::OnReset()
{
	m_pTranslation.reset();
	m_OriginalLine.clear();
	m_TranslatedLine.clear();
	m_CommunityLyrics.Reset();
	m_Frame = {};
	m_DisplayHold.Reset();
	m_Humming.Reset();
	m_Singing.Reset();
	OnMapLoad();
}

void CQmLyricsPresentation::OnMapLoad()
{
	m_WorldLyrics.Reset();
	m_WorldLyricsRenderer.Reset(*TextRender());
	ResetPreview();
}

void CQmLyricsPresentation::OnShutdown()
{
	m_pTranslation.reset();
	m_OriginalLine.clear();
	m_TranslatedLine.clear();
	m_CommunityLyrics.Reset();
	OnMapLoad();
}

void CQmLyricsPresentation::OnWindowResize()
{
	OnMapLoad();
}

void CQmLyricsPresentation::OnRender()
{
	// 此时相机已完成本帧更新。两个绘制层共享一次定位，避免换图或切换观战时把首句留在旧视野。
	const bool Available = g_Config.m_QmLyricsEnable && g_Config.m_QmWorldLyrics &&
			       Client()->State() == IClient::STATE_ONLINE &&
			       (g_Config.m_ClDummy == IClient::CONN_MAIN || Client()->DummyConnected());
	const double Now = time_get() / static_cast<double>(time_freq());
	if(Available)
	{
		int SourceId;
		const auto Raw = RawSource(SourceId);
		const auto Source = WithTranslation(m_CommunityLyrics.Apply(SourceId, Raw));
		QmMusicLyrics::SWorldLyricSettings Settings;
		Settings.m_Follow = g_Config.m_QmWorldLyricsAnchor != 0;
		Settings.m_Effects = g_Config.m_QmWorldLyricsEffects != 0;
		Settings.m_Palette = QmMusicLyrics::WorldLyricPalette(g_Config.m_QmWorldLyricsColor);
		CSystemMediaControls::SState Media;
		const auto *pSong = Raw.m_pData ? &Raw.m_pData->m_Song : nullptr;
		if(Settings.m_Effects && (!pSong || pSong->m_Title.empty() || pSong->m_Artist.empty()))
			GameClient()->m_SystemMediaControls.GetStateSnapshot(Media);
		Settings.m_Title = pSong && !pSong->m_Title.empty() ? std::string_view(pSong->m_Title) : Media.m_aTitle;
		Settings.m_Artist = pSong && !pSong->m_Artist.empty() ? std::string_view(pSong->m_Artist) : Media.m_aArtist;
		const auto &Camera = GameClient()->m_Camera;
		const vec2 Anchor = Camera.m_Center + vec2(0.0f, -ui_token::world_lyrics::ABOVE_CAMERA * Camera.m_Zoom);
		m_WorldLyrics.Update(true, SourceId, Source, g_Config.m_QmLyricsLanguage, Anchor, Now, Settings);
	}
	else
		m_WorldLyrics.Update(false, 0, {}, 0, vec2(0.0f, 0.0f), Now);
	if(!m_WorldLyrics.HasLines() && m_WorldLyricsRenderer.HasRows() &&
		(!g_Config.m_QmWorldLyricsEffects || m_WorldLyrics.TitleAlpha(Now) <= 0.0f))
		m_WorldLyricsRenderer.Reset(*TextRender());
}

void CQmLyricsPresentation::RenderWorldLyrics(QmMusicLyrics::EWorldLyricLayer Layer)
{
	using namespace QmMusicLyrics;
	const SWorldLyricRenderPass Pass{
		static_cast<EWorldLyricLayer>(g_Config.m_QmWorldLyricsLayer), Layer,
		g_Config.m_QmLyricsEnable && g_Config.m_QmWorldLyrics && Client()->State() == IClient::STATE_ONLINE};
	const auto &Camera = GameClient()->m_Camera;
	m_WorldLyricsRenderer.Render(*TextRender(), *Graphics(), m_WorldLyrics,
		Camera.m_Center, Camera.m_Zoom, Camera.m_Zooming, time_get() / static_cast<double>(time_freq()),
		static_cast<EWorldLyricStyle>(g_Config.m_QmWorldLyricsStyle), g_Config.m_QmWorldLyricsEffects != 0, Pass);
}

void CQmLyricsPresentation::ResetPreview()
{
	m_Preview.Reset();
	m_PreviewRenderer.Reset(*TextRender());
	m_LastPreviewTick = 0;
}

void CQmLyricsPresentation::RenderWorldLyricsPreview(const CUIRect &Rect)
{
	using namespace QmMusicLyrics;
	if(!g_Config.m_QmLyricsEnable)
		return;

	m_LastPreviewTick = time_get();
	const double Now = m_LastPreviewTick / static_cast<double>(time_freq());
	int SourceId;
	const auto Current = CurrentSource(SourceId);
	CSystemMediaControls::SState Media;
	const bool HasSession = GameClient()->m_SystemMediaControls.GetStateSnapshot(Media);
	const auto [Source, Example] = WorldLyricPreviewSource(Current, !HasSession || Media.m_Playing,
		m_LastPreviewTick / (time_freq() / 1000), Localize("Chasing the morning light"));

	SWorldLyricSettings Settings;
	Settings.m_Effects = g_Config.m_QmWorldLyricsEffects != 0;
	Settings.m_Palette = WorldLyricPalette(g_Config.m_QmWorldLyricsColor);
	Settings.m_Title = Example ? Localize("World lyrics") : Media.m_aTitle;
	Settings.m_Artist = Example ? "" : Media.m_aArtist;
	m_Preview.Update(true, Example ? -1 : SourceId, Source, g_Config.m_QmLyricsLanguage, vec2(0.0f, 0.0f), Now, Settings);
	SWorldLyricRenderPass Pass;
	Pass.m_pPreview = &Rect;
	m_PreviewRenderer.Render(*TextRender(), *Graphics(), m_Preview, vec2(0.0f, 0.0f), 1.0f, false, Now,
		static_cast<EWorldLyricStyle>(g_Config.m_QmWorldLyricsStyle), Settings.m_Effects, Pass);
}

void CQmLyricsPresentation::OnStateChange(int NewState, int OldState)
{
	OnReset();
}

QmMusicLyrics::SSourceSnapshot CQmLyricsPresentation::RawSource(int &SourceId) const
{
	if(g_Config.m_QmBrowserLyrics)
	{
		const auto Online = GameClient()->m_SpotifyIntegration.LyricsSnapshot();
		if(Online.m_pData)
		{
			SourceId = static_cast<int>(EQmMusicSource::SPOTIFY);
			return Online;
		}
	}
	const auto Active = GameClient()->m_MusicAppWatcher.ActiveSource();
	SourceId = static_cast<int>(Active);
	switch(Active)
	{
	case EQmMusicSource::NETEASE:
		return GameClient()->m_NeteaseIntegration.LyricsSnapshot();
	case EQmMusicSource::SODA:
	case EQmMusicSource::KUGOU:
	case EQmMusicSource::QQMUSIC:
		if(1 + GameClient()->m_MusicLyricsIntegration.ActiveSource() == SourceId)
			return GameClient()->m_MusicLyricsIntegration.LyricsSnapshot();
		break;
	case EQmMusicSource::SPOTIFY:
		return GameClient()->m_SpotifyIntegration.LyricsSnapshot();
	case EQmMusicSource::LX_MUSIC:
		return GameClient()->m_LxMusicIntegration.LyricsSnapshot();
	case EQmMusicSource::NONE:
		break;
	}
	return {};
}

QmMusicLyrics::SSourceSnapshot CQmLyricsPresentation::CurrentSource(int &SourceId) const
{
	const auto Source = RawSource(SourceId);
	return WithTranslation(m_CommunityLyrics.Apply(SourceId, Source));
}

void CQmLyricsPresentation::SynchronizeSinging(const QmMusicLyrics::SSourceSnapshot &Source, int SourceId)
{
	const int Connection = g_Config.m_ClDummy;
	const bool Online = Client()->State() == IClient::STATE_ONLINE &&
			    (Connection == IClient::CONN_MAIN || Client()->DummyConnected());
	CSystemMediaControls::SState Media;
	IEngineGraphics *pEngineGraphics = Kernel()->RequestInterface<IEngineGraphics>();
	const bool WindowActive = pEngineGraphics == nullptr || pEngineGraphics->WindowActive() != 0;
	const bool Available = g_Config.m_QmSinging && Online && Source.m_SongId != 0 && Source.m_Active &&
			       !GameClient()->m_Menus.IsActive() && !GameClient()->m_Chat.IsActive() &&
			       !GameClient()->m_GameConsole.IsActive() && WindowActive &&
			       GameClient()->m_SystemMediaControls.GetStateSnapshot(Media) && Media.m_Playing;
	m_Singing.Synchronize(Available, {SourceId, Source.m_SongId, Source.m_Generation, Source.m_ProducerPid,
						 Connection, Online ? GameClient()->m_aLocalIds[Connection] : -1});
}

void CQmLyricsPresentation::OnUpdate()
{
	if(m_LastPreviewTick != 0 && time_get() - m_LastPreviewTick > time_freq())
		ResetPreview();
	if(!g_Config.m_QmLyricsEnable)
	{
		// 取消未发送的哼歌和双击，清掉上一个来源的缓存。再次开启时从当前歌词开始。
		if(m_Enabled)
			OnReset();
		m_Enabled = false;
		return;
	}
	m_Enabled = true;
	int Connection = 0;
	int64_t NowMs = 0;
	const std::string *pMessage = nullptr;
	try
	{
		int SourceId;
		const auto Raw = RawSource(SourceId);
		const bool NeedsLyrics = g_Config.m_QmWorldLyrics || g_Config.m_QmLyricsInMediaIsland ||
					 g_Config.m_QmSinging || g_Config.m_QmHumming || m_LastPreviewTick != 0;
		m_CommunityLyrics.Update(SourceId, Raw, NeedsLyrics,
			time_get() / (time_freq() / 1000), Storage(), Engine(), Http());
		const auto Line = m_CommunityLyrics.Apply(SourceId, Raw);
		if(NeedsLyrics)
			UpdateTranslation(Line);
		const auto &Source = Line;
		SynchronizeSinging(Source, SourceId);

		m_Frame = {};
		if(g_Config.m_QmLyricsInMediaIsland)
		{
			const auto Resolved = m_DisplayHold.Resolve(SourceId, WithTranslation(Source), g_Config.m_QmLyricsLanguage);
			m_Frame.m_Active = Resolved.m_Active;
			m_Frame.m_Progress = Resolved.m_Progress;
			const auto &Rows = Resolved.m_Rows;
			m_Frame.m_RowCount = Rows.m_Count;
			for(int Index = 0; Index < Rows.m_Count; ++Index)
				QmNeteaseHook::CopyUtf8Truncated(m_Frame.m_aaRows[Index], sizeof(m_Frame.m_aaRows[Index]), Rows.m_aRows[Index].data(), Rows.m_aRows[Index].size());
		}
		else
			m_DisplayHold.Reset();

		CSystemMediaControls::SState Media;
		const int ActiveConnection = g_Config.m_ClDummy;
		const bool MainOnline = Client()->State() == IClient::STATE_ONLINE;
		const bool HasMedia = g_Config.m_QmHumming && MainOnline &&
				      GameClient()->m_SystemMediaControls.GetStateSnapshot(Media);
		const bool MediaPlaying = HasMedia && Media.m_Playing;
		const int64_t Now = time_get();
		Connection = QmMusicLyrics::ResolveHummingSendConnection(ActiveConnection, Client()->DummyConnected());
		const bool Available = g_Config.m_QmHumming && MainOnline && Source.m_SongId != 0 &&
				       Source.m_Active && Source.m_pData != nullptr && Source.m_pData->HasLyrics() &&
				       MediaPlaying;
		const QmMusicLyrics::SHummingIdentity Identity{SourceId, Source.m_SongId, Source.m_Generation,
			Source.m_ProducerPid, Connection, MainOnline ? GameClient()->m_aLocalIds[Connection] : -1};
		m_Humming.Synchronize(Available, Identity);
		if(!Available)
			return;
		NowMs = Now / (time_freq() / 1000);
		if(m_Humming.NeedsSchedule())
			m_Humming.Schedule(NowMs, NextGroupDelayMs());
		if(m_Humming.GroupDue(NowMs) && !m_Humming.BeginGroup(Source.m_pData->m_Timeline, secure_rand_below(0x7fffffff), NowMs))
			m_Humming.Schedule(NowMs, NextGroupDelayMs());
		pMessage = m_Humming.PendingLine(NowMs);
	}
	catch(const std::bad_alloc &)
	{
		// 只保护发送前的准备；尚未完成的歌词组沿后续帧继续准备。
		return;
	}
	catch(const std::length_error &)
	{
		return;
	}
	if(pMessage)
	{
		const bool Sent = GameClient()->m_Chat.SendAutomaticChat(Connection, pMessage->c_str());
		m_Humming.FinishLine(Sent, NowMs, NextGroupDelayMs());
	}
}

void CQmLyricsPresentation::UpdateTranslation(const QmMusicLyrics::SSourceSnapshot &Source)
{
	static constexpr const char *s_apCodes[] = {"ru", "en", "de", "fr", "es", "uk", "pl", "ja", "ko", "pt"};
	const int Target = std::clamp(g_Config.m_ExLyricsTarget, 0, static_cast<int>(std::size(s_apCodes)) - 1);
	static std::map<std::string, std::string, std::less<>> s_Cache;
	static uint64_t s_Song = 0;
	static int s_Target = -1;
	if(!g_Config.m_QmLyricsLanguage || !Source.m_Active || s_Song != Source.m_SongId || s_Target != Target)
	{
		s_Cache.clear();
		s_Song = Source.m_SongId;
		s_Target = Target;
		m_pTranslation.reset();
		m_NextTranslation = 0;
		m_OriginalLine.clear();
		m_TranslatedLine.clear();
	}
	if(!g_Config.m_QmLyricsLanguage || !Source.m_Active)
		return;
	m_TranslationTarget = Target;
	const int64_t Now = time_get();
	if(m_pTranslation)
	{
		CTranslateResponse Response;
		if(const auto Result = m_pTranslation->Update(Response); Result.has_value())
		{
			if(*Result && !Response.m_Error && Response.m_Text[0])
				s_Cache[m_OriginalLine] = Response.m_Text;
			else
				m_NextTranslation = Now + time_freq() * 2;
			m_pTranslation.reset();
		}
	}
	s_CurrentText = Source.m_Original;
	const auto Current = s_Cache.find(Source.m_Original);
	m_TranslatedLine = Current == s_Cache.end() ? "" : Current->second;
	if(m_pTranslation || Now < m_NextTranslation)
		return;
	const auto Queue = [&](std::string_view Line) {
		if(Line.empty() || Line.size() > 900 || s_Cache.contains(Line))
			return false;
		if(s_Cache.size() >= 512)
			s_Cache.clear();
		m_OriginalLine = Line;
		m_pTranslation = CreateLyricsTranslator(*Http(), m_OriginalLine.c_str(), s_apCodes[Target]);
		m_NextTranslation = Now + time_freq() / 2;
		return true;
	};
	if(Queue(Source.m_Original) || !Source.m_pData)
		return;
	const auto &Lines = Source.m_pData->m_Timeline.m_vLines;
	auto It = std::upper_bound(Lines.begin(), Lines.end(), Source.m_PositionMs,
		[](int64_t Time, const auto &Line) { return Time < Line.m_StartMs; });
	for(int i = 0; i < 4 && It != Lines.end(); ++i, ++It)
		if(Queue(It->m_Text))
			break;
}

QmMusicLyrics::SSourceSnapshot CQmLyricsPresentation::WithTranslation(QmMusicLyrics::SSourceSnapshot Source) const
{
	if(g_Config.m_QmLyricsLanguage)
		Source.m_Translation = m_TranslationTarget == g_Config.m_ExLyricsTarget && Source.m_Original == s_CurrentText ?
			std::string_view(m_TranslatedLine) : std::string_view();
	if(g_Config.m_QmLyricsLanguage == 1 && Source.m_Translation.empty())
	{
		Source.m_Original = {};
		Source.m_pData = nullptr;
		Source.m_Active = false;
	}
	return Source;
}
