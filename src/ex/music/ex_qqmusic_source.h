#ifndef EX_MUSIC_EX_QQMUSIC_SOURCE_H
#define EX_MUSIC_EX_QQMUSIC_SOURCE_H

#include "ex_music_source.h"

#include <memory>

namespace ExMusicHook
{
	class CQQMusicSource
	{
		class CImpl;
		std::unique_ptr<CImpl> m_pImpl;

	public:
		CQQMusicSource();
		~CQQMusicSource();
		bool Poll(SPlayback &Out);
	};
}

#endif
