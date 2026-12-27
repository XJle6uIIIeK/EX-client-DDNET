#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_MUSIC_LYRICS_MUSIC_LYRICS_PRESENTATION_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_MUSIC_LYRICS_MUSIC_LYRICS_PRESENTATION_H

#include "music_humming_state.h"
#include "music_lyrics_community.h"
#include "music_lyrics_display.h"
#include "music_singing_state.h"
#include "music_world_lyrics.h"

#include <engine/console.h>
#include <game/client/components/exclient/translate/translate_backend.h>

#include <game/client/component.h>

class CExLyricsPresentation : public CComponent
{
public:
	struct SFrame
	{
		bool m_Active = false;
		int m_RowCount = 0;
		float m_Progress = -1.0f;
		char m_aaRows[2][1024] = {};
	};

	int Sizeof() const override { return sizeof(*this); }
	void OnConsoleInit() override;
	void OnUpdate() override;
	void OnRender() override;
	void OnReset() override;
	void OnShutdown() override;
	void OnWindowResize() override;
	void OnMapLoad() override;
	void OnStateChange(int NewState, int OldState) override;
	const SFrame &Frame() const { return m_Frame; }
	void RenderWorldLyricsPreview(const CUIRect &Rect);

	template<ExMusicLyrics::EWorldLyricLayer Layer>
	class CRenderWorldLyrics final : public CComponent
	{
		CExLyricsPresentation &m_Owner;

	public:
		explicit CRenderWorldLyrics(CExLyricsPresentation &Owner) :
			m_Owner(Owner) {}
		int Sizeof() const override { return sizeof(*this); }
		void OnRender() override { m_Owner.RenderWorldLyrics(Layer); }
	};
	CRenderWorldLyrics<ExMusicLyrics::EWorldLyricLayer::BACKGROUND> m_RenderWorldLyricsBackground{*this};
	CRenderWorldLyrics<ExMusicLyrics::EWorldLyricLayer::FOREGROUND> m_RenderWorldLyricsForeground{*this};

private:
	void RenderWorldLyrics(ExMusicLyrics::EWorldLyricLayer Layer);
	void ResetPreview();
	static void ConSing(IConsole::IResult *pResult, void *pUserData);
	ExMusicLyrics::SSourceSnapshot RawSource(int &SourceId) const;
	ExMusicLyrics::SSourceSnapshot CurrentSource(int &SourceId) const;
	void SynchronizeSinging(const ExMusicLyrics::SSourceSnapshot &Source, int SourceId);

	void UpdateTranslation(const ExMusicLyrics::SSourceSnapshot &Source);
	ExMusicLyrics::SSourceSnapshot WithTranslation(ExMusicLyrics::SSourceSnapshot Source) const;
	std::unique_ptr<ITranslateBackend> m_pTranslation;
	std::string m_OriginalLine;
	std::string m_TranslatedLine;
	int m_TranslationTarget = -1;
	int64_t m_NextTranslation = 0;
	bool m_Enabled = false;
	SFrame m_Frame;
	ExMusicLyrics::CLyricDisplayHold m_DisplayHold;
	ExMusicLyrics::CCommunityLyrics m_CommunityLyrics;
	ExMusicLyrics::CHummingState m_Humming;
	ExMusicLyrics::CSingingState m_Singing;
	ExMusicLyrics::CWorldLyricsState m_WorldLyrics;
	ExMusicLyrics::CWorldLyricsRenderer m_WorldLyricsRenderer;
	ExMusicLyrics::CWorldLyricsState m_Preview;
	ExMusicLyrics::CWorldLyricsRenderer m_PreviewRenderer;
	int64_t m_LastPreviewTick = 0;
};

#endif
