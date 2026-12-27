#include <game/client/components/exclient/netease_hook/ex_netease_hook_metadata.h>
#include <game/client/components/exclient/netease_hook/ex_netease_hook_protocol.h>

#include <gtest/gtest.h>

#include <cstring>
#include <string>
#include <vector>

namespace
{
	ExNeteaseHook::SSnapshot ValidSnapshot()
	{
		ExNeteaseHook::SSnapshot Snapshot;
		Snapshot.m_Sequence = 2;
		Snapshot.m_Status = ExNeteaseHook::STATUS_HAS_MEDIA | ExNeteaseHook::STATUS_PLAYING | ExNeteaseHook::STATUS_HAS_CURRENT_LINE | ExNeteaseHook::STATUS_HAS_COVER;
		Snapshot.m_DurationMs = 180000;
		Snapshot.m_PositionMs = 12000;
		Snapshot.m_CurrentLineStartMs = 10000;
		Snapshot.m_CurrentLineEndMs = 15000;
		std::strcpy(Snapshot.m_aTitle, "title");
		std::strcpy(Snapshot.m_aCurrentLine, "line");
		std::strcpy(Snapshot.m_aCoverPath, "C:/Users/test/AppData/Local/ExClient/netease-hook/cover-1.png");
		ExNeteaseHook::FinalizeSnapshot(&Snapshot);
		return Snapshot;
	}
}

TEST(ExNeteaseHookProtocol, RejectsInvalidMagic)
{
	auto Snapshot = ValidSnapshot();
	Snapshot.m_Magic ^= 1;
	EXPECT_FALSE(ExNeteaseHook::ValidateSnapshot(Snapshot));
}

TEST(ExNeteaseHookProtocol, RejectsUnsupportedSchema)
{
	auto Snapshot = ValidSnapshot();
	Snapshot.m_SchemaVersion++;
	EXPECT_FALSE(ExNeteaseHook::ValidateSnapshot(Snapshot));
}

TEST(ExNeteaseHookProtocol, RejectsInvalidChecksum)
{
	auto Snapshot = ValidSnapshot();
	Snapshot.m_aTitle[0] = 'X';
	EXPECT_FALSE(ExNeteaseHook::ValidateSnapshot(Snapshot));
}

TEST(ExNeteaseHookProtocol, RejectsTornSequence)
{
	EXPECT_FALSE(ExNeteaseHook::IsStableSequence(3, 3));
	EXPECT_FALSE(ExNeteaseHook::IsStableSequence(2, 4));
	EXPECT_TRUE(ExNeteaseHook::IsStableSequence(2, 2));
}

TEST(ExNeteaseHookProtocol, SharedControlFlagsDoNotOverlapSnapshots)
{
	ExNeteaseHook::SSharedBlock Shared{};
	Shared.m_ControlFlags = ExNeteaseHook::CONTROL_STOP_REQUESTED | ExNeteaseHook::CONTROL_STOP_ACKNOWLEDGED;

	EXPECT_EQ(Shared.m_ActiveSequence, 0);
	EXPECT_EQ(Shared.m_aSnapshots[0].m_Sequence, 0u);
	EXPECT_EQ(Shared.m_aSnapshots[1].m_Sequence, 0u);
	EXPECT_EQ(Shared.m_ControlFlags & ExNeteaseHook::CONTROL_STOP_REQUESTED, ExNeteaseHook::CONTROL_STOP_REQUESTED);
	EXPECT_EQ(Shared.m_ControlFlags & ExNeteaseHook::CONTROL_STOP_ACKNOWLEDGED, ExNeteaseHook::CONTROL_STOP_ACKNOWLEDGED);
}

TEST(ExNeteaseHookProtocol, RejectsCurrentLineWithoutBoundaries)
{
	auto Snapshot = ValidSnapshot();
	Snapshot.m_CurrentLineEndMs = Snapshot.m_CurrentLineStartMs;
	ExNeteaseHook::FinalizeSnapshot(&Snapshot);
	EXPECT_FALSE(ExNeteaseHook::ValidateSnapshot(Snapshot));
}

TEST(ExNeteaseHookProtocol, AcceptsCurrentLineWithUnknownBoundaries)
{
	auto Snapshot = ValidSnapshot();
	Snapshot.m_CurrentLineStartMs = -1;
	Snapshot.m_CurrentLineEndMs = -1;
	ExNeteaseHook::FinalizeSnapshot(&Snapshot);
	EXPECT_TRUE(ExNeteaseHook::ValidateSnapshot(Snapshot));
}

TEST(ExNeteaseHookProtocol, RejectsCoverFlagWithoutPathOrUrl)
{
	ExNeteaseHook::SSnapshot Snapshot = ValidSnapshot();
	Snapshot.m_aCoverPath[0] = '\0';
	Snapshot.m_aCoverUrl[0] = '\0';
	ExNeteaseHook::FinalizeSnapshot(&Snapshot);
	EXPECT_FALSE(ExNeteaseHook::ValidateSnapshot(Snapshot));
}

TEST(ExNeteaseHookProtocol, AcceptsCoverUrlWithoutLocalPath)
{
	ExNeteaseHook::SSnapshot Snapshot = ValidSnapshot();
	Snapshot.m_aCoverPath[0] = '\0';
	std::strcpy(Snapshot.m_aCoverUrl, "https://example.invalid/cover.png");
	ExNeteaseHook::FinalizeSnapshot(&Snapshot);
	EXPECT_TRUE(ExNeteaseHook::HasCover(Snapshot));
	EXPECT_TRUE(ExNeteaseHook::ValidateSnapshot(Snapshot));
}

TEST(ExNeteaseHookMetadata, MatchesNeteaseMainWindowTitleWithoutPlaybackHistory)
{
	std::vector<ExNeteaseHook::SLocalTrackMetadata> Tracks = {
		{"100", "What Lovers Do", "Maroon 5, SZA", "Red Pill Blues", "https://example.invalid/old.png", 180000},
		{"200", "What Do You Mean?", "Justin Bieber", "Purpose", "https://example.invalid/current.png", 210000},
		{"300", "I Will Be OK", "FlyBoy, Coby Grant, The Onyx Twins", "I Will Be OK", "https://example.invalid/next.png", 190000},
	};

	const ExNeteaseHook::SLocalTrackMetadata *pTrack = ExNeteaseHook::FindLocalTrackByWindowTitle(Tracks, "What Do You Mean? - Justin Bieber");

	ASSERT_NE(pTrack, nullptr);
	EXPECT_EQ(pTrack->m_SongId, "200");
	EXPECT_EQ(pTrack->m_Title, "What Do You Mean?");
}

TEST(ExNeteaseHookMetadata, MatchesArtistListWithWindowSlashSeparators)
{
	std::vector<ExNeteaseHook::SLocalTrackMetadata> Tracks = {
		{"100", "What Lovers Do", "Maroon 5, SZA", "Red Pill Blues", "", 180000},
		{"200", "I Will Be OK", "FlyBoy, Coby Grant, The Onyx Twins", "I Will Be OK", "", 210000},
	};

	const ExNeteaseHook::SLocalTrackMetadata *pTrack = ExNeteaseHook::FindLocalTrackByWindowTitle(Tracks, "I Will Be OK - FlyBoy / Coby Grant / The Onyx Twins");

	ASSERT_NE(pTrack, nullptr);
	EXPECT_EQ(pTrack->m_SongId, "200");
}

TEST(ExNeteaseHookMetadata, MatchesTitleContainingTheWindowSeparator)
{
	std::vector<ExNeteaseHook::SLocalTrackMetadata> Tracks = {
		{"100", "Live - From Somewhere", "Example Artist", "Album", "", 180000},
	};

	const ExNeteaseHook::SLocalTrackMetadata *pTrack = ExNeteaseHook::FindLocalTrackByWindowTitle(Tracks, "Live - From Somewhere - Example Artist");

	ASSERT_NE(pTrack, nullptr);
	EXPECT_EQ(pTrack->m_SongId, "100");
}

TEST(ExNeteaseHookMetadata, RejectsAmbiguousWindowTitleWithoutASharedSongId)
{
	std::vector<ExNeteaseHook::SLocalTrackMetadata> Tracks = {
		{"100", "Same Title", "Same Artist", "Album A", "", 180000},
		{"200", "Same Title", "Same Artist", "Album B", "", 180000},
	};
	const char *pWindowTitle = "Same Title - Same Artist";

	EXPECT_EQ(ExNeteaseHook::FindLocalTrackByWindowTitle(Tracks, pWindowTitle), nullptr);

	Tracks[0].m_SongId.clear();
	Tracks[1].m_SongId.clear();
	EXPECT_EQ(ExNeteaseHook::FindLocalTrackByWindowTitle(Tracks, pWindowTitle), nullptr);
}

TEST(ExNeteaseHookMetadata, DoesNotInventMediaForAnIncompleteWindowTitle)
{
	std::vector<ExNeteaseHook::SLocalTrackMetadata> Tracks = {
		{"100", "Known Song", "Known Artist", "Album", "", 180000},
	};

	EXPECT_EQ(ExNeteaseHook::FindLocalTrackByWindowTitle(Tracks, "Known Song"), nullptr);
}

TEST(ExNeteaseHookMetadata, FillsIndependentMediaSnapshotFromMatchedTrack)
{
	const ExNeteaseHook::SLocalTrackMetadata Track{
		"502448541", "What Lovers Do", "Maroon 5, SZA", "Red Pill Blues (Deluxe)",
		"https://example.invalid/cover.jpg", 199923};
	ExNeteaseHook::SSnapshot Snapshot{};

	ASSERT_TRUE(ExNeteaseHook::PopulateSnapshotFromLocalTrack(&Snapshot, Track));

	EXPECT_TRUE(ExNeteaseHook::HasMedia(Snapshot));
	EXPECT_TRUE(ExNeteaseHook::HasCover(Snapshot));
	EXPECT_EQ(Snapshot.m_SongId, 502448541u);
	EXPECT_STREQ(Snapshot.m_aSongId, "502448541");
	EXPECT_STREQ(Snapshot.m_aTitle, "What Lovers Do");
	EXPECT_STREQ(Snapshot.m_aArtist, "Maroon 5, SZA");
	EXPECT_STREQ(Snapshot.m_aAlbum, "Red Pill Blues (Deluxe)");
	EXPECT_STREQ(Snapshot.m_aCoverUrl, "https://example.invalid/cover.jpg");
	EXPECT_EQ(Snapshot.m_DurationMs, 199923);
	EXPECT_EQ(Snapshot.m_PositionMs, 0);
	EXPECT_EQ(Snapshot.m_Status & ExNeteaseHook::STATUS_PLAYING, 0u);
}

TEST(ExNeteaseHookMetadata, TruncatesLongTitleAtACompleteUtf8Character)
{
	ExNeteaseHook::SSnapshot Snapshot{};
	const std::string TitlePrefix = std::string(sizeof(Snapshot.m_aTitle) - 5, 'a') + "\xe9\x9f\xb3";
	const ExNeteaseHook::SLocalTrackMetadata Track{"42", TitlePrefix + "\xe4\xb9\x90", "Artist", "", "", 0};

	ASSERT_TRUE(ExNeteaseHook::PopulateSnapshotFromLocalTrack(&Snapshot, Track));
	EXPECT_STREQ(Snapshot.m_aTitle, TitlePrefix.c_str());
}

TEST(ExNeteaseHookMetadata, MediaKeyChangesWhenTheTrackChanges)
{
	const ExNeteaseHook::SLocalTrackMetadata First{"100", "same title", "artist", "album", "", 180000};
	const ExNeteaseHook::SLocalTrackMetadata Second{"200", "same title", "artist", "album", "", 180000};

	EXPECT_NE(ExNeteaseHook::LocalTrackMediaKey(First), ExNeteaseHook::LocalTrackMediaKey(Second));
}

TEST(ExNeteaseHookWaveOutTimeline, ConvertsOnlyReliableWaveOutPositionUnits)
{
	int64_t PositionMs = -1;
	EXPECT_TRUE(ExNeteaseHook::ConvertWaveOutPositionToMs(ExNeteaseHook::WAVE_OUT_TIME_MS, 1234, 0, 0, &PositionMs));
	EXPECT_EQ(PositionMs, 1234);
	EXPECT_TRUE(ExNeteaseHook::ConvertWaveOutPositionToMs(ExNeteaseHook::WAVE_OUT_TIME_SAMPLES, 88200, 44100, 0, &PositionMs));
	EXPECT_EQ(PositionMs, 2000);
	EXPECT_TRUE(ExNeteaseHook::ConvertWaveOutPositionToMs(ExNeteaseHook::WAVE_OUT_TIME_BYTES, 352800, 0, 176400, &PositionMs));
	EXPECT_EQ(PositionMs, 2000);
	EXPECT_FALSE(ExNeteaseHook::ConvertWaveOutPositionToMs(0x0008, 1, 44100, 176400, &PositionMs));
}
