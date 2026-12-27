#include <base/fs_path.h>
#include <base/str.h>

#include <engine/shared/ex_storage_layout.h>
#include <engine/storage.h>

#include <gtest/gtest.h>
#include <test/test.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>

namespace
{
	class CExStorageLayout : public testing::Test
	{
	protected:
		CTestInfo m_Info;
		std::unique_ptr<IStorage> m_pStorage;

		void SetUp() override
		{
			m_pStorage = m_Info.CreateTestStorage();
			ASSERT_NE(m_pStorage, nullptr);
			m_Info.m_DeleteTestStorageFilesOnSuccess = false;
		}

		void EnsureFolder(const char *pPath)
		{
			std::string Path = pPath;
			for(size_t Slash = Path.find('/'); Slash != std::string::npos; Slash = Path.find('/', Slash + 1))
			{
				const std::string Parent = Path.substr(0, Slash);
				ASSERT_TRUE(m_pStorage->CreateFolder(Parent.c_str(), IStorage::TYPE_SAVE) ||
					    m_pStorage->FolderExists(Parent.c_str(), IStorage::TYPE_SAVE))
					<< Parent;
			}
			ASSERT_TRUE(m_pStorage->CreateFolder(Path.c_str(), IStorage::TYPE_SAVE) ||
				    m_pStorage->FolderExists(Path.c_str(), IStorage::TYPE_SAVE))
				<< Path;
		}

		void Write(const char *pPath, const std::string &Text)
		{
			const char *pSlash = str_rchr(pPath, '/');
			if(pSlash != nullptr)
				EnsureFolder(std::string(pPath, pSlash - pPath).c_str());
			IOHANDLE File = m_pStorage->OpenFile(pPath, IOFLAG_WRITE, IStorage::TYPE_SAVE);
			ASSERT_NE(File, nullptr) << pPath;
			ASSERT_EQ(io_write(File, Text.data(), Text.size()), Text.size()) << pPath;
			ASSERT_EQ(io_close(File), 0) << pPath;
		}

		std::string Read(const char *pPath)
		{
			char *pText = m_pStorage->ReadFileStr(pPath, IStorage::TYPE_SAVE);
			if(pText == nullptr)
				return {};
			std::string Text(pText);
			free(pText);
			return Text;
		}

		void SetModifiedAge(const char *pPath, std::chrono::seconds Age)
		{
			char aAbsolute[IO_MAX_PATH_LENGTH];
			m_pStorage->GetCompletePath(IStorage::TYPE_SAVE, pPath, aAbsolute, sizeof(aAbsolute));
			ASSERT_NE(aAbsolute[0], '\0') << pPath;
			std::error_code Error;
			std::filesystem::last_write_time(fs_path_from_utf8(aAbsolute), std::filesystem::file_time_type::clock::now() - Age, Error);
			ASSERT_FALSE(Error) << pPath << ": " << Error.message();
		}
	};
}

TEST_F(CExStorageLayout, MigratesKnownFilesAndTreesOnce)
{
	Write("exclient/exclient_profiles.cfg", "profiles");
	Write("exclient/statistics.json", "statistics");
	Write("exclient/rank1/demos/run.demo", "demo");
	Write("exclient/workshop/thumbs/asset.webp", "thumb");
	Write("exclient/fontcache/preview.ttf", "preview-font");
	Write("exclient/mapcovers/cover.png", "cover");
	Write("exclient/chat_log/chat.txt", "chat");
	Write("exclient/lyrics/netease/1.yrc", "lyrics");
	Write("wiki/simplified_chinese/deck/guide.md", "wiki");
	Write("ex_flash.log", "flash-log");
	Write("exclient/fonts/UserFont.ttf", "user-font");
	Write("exclient/state/legacy/old_fonts/LegacyUserFont.ttf", "legacy-user-font");
	Write("exclient/content/fonts/installed.ttf", "installed-font");
	Write("exclient/state/legacy/old_content_fonts/legacy-store.ttf", "legacy-store-font");
	Write("fonts/fonts_store/installed.ttf", "installed-font");
	Write("fonts/downloaded_fonts/obsolete.otf", "obsolete-font");
	Write("map_preview_cache/preview.png", "map-preview");
	Write("cache/ex-serverlist.json", "servers");
	Write("cache/ex-serverlist.json.47756.tmp", "stale-server-cache");
	Write("exclient/cache/ex-serverlist.json.82956.tmp", "stale-ex-server-cache");
	Write("ddnet-info.json.57800.tmp", "stale-ddnet-info");
	Write("other-info.json.57800.tmp", "unrelated-temp");
	Write("custom-communities-ddnet-info.json", "communities");
	Write("ex_friend_last_seen.json", "friends");
	Write("ex_local_map_tags.txt", "tags");

	ASSERT_TRUE(ex_storage::MigrateStorageLayout(m_pStorage.get()));
	EXPECT_TRUE(m_pStorage->FileExists(ex_storage::LAYOUT_MIGRATION_MARKER_FILE, IStorage::TYPE_SAVE));
	EXPECT_EQ(Read(ex_storage::PROFILES_FILE), "profiles");
	EXPECT_EQ(Read(ex_storage::STATISTICS_FILE), "statistics");
	EXPECT_EQ(Read("exclient/content/rank1/demos/run.demo"), "demo");
	EXPECT_EQ(Read("exclient/cache/workshop/thumbs/asset.webp"), "thumb");
	EXPECT_EQ(Read("exclient/cache/fonts/previews/preview.ttf"), "preview-font");
	EXPECT_EQ(Read("exclient/cache/maps/covers/cover.png"), "cover");
	EXPECT_EQ(Read("exclient/content/chat_logs/chat.txt"), "chat");
	EXPECT_EQ(Read("exclient/content/lyrics/netease/1.yrc"), "lyrics");
	EXPECT_EQ(Read("exclient/content/wiki/simplified_chinese/deck/guide.md"), "wiki");
	EXPECT_EQ(Read("exclient/runtime/logs/ex_flash.log"), "flash-log");
	EXPECT_EQ(Read("fonts/UserFont.ttf"), "user-font");
	EXPECT_EQ(Read("fonts/LegacyUserFont.ttf"), "legacy-user-font");
	EXPECT_EQ(Read("fonts/fonts_store/installed.ttf"), "installed-font");
	EXPECT_EQ(Read("fonts/fonts_store/legacy-store.ttf"), "legacy-store-font");
	EXPECT_EQ(Read("exclient/state/legacy/old_downloaded_fonts/obsolete.otf"), "obsolete-font");
	EXPECT_EQ(Read("exclient/cache/maps/previews/preview.png"), "map-preview");
	EXPECT_EQ(Read(ex_storage::SERVERLIST_CACHE_FILE), "servers");
	EXPECT_EQ(Read(ex_storage::CUSTOM_COMMUNITIES_CACHE_FILE), "communities");
	EXPECT_EQ(Read(ex_storage::FRIEND_LAST_SEEN_CACHE_FILE), "friends");
	EXPECT_EQ(Read(ex_storage::LOCAL_MAP_TAGS_FILE), "tags");

	EXPECT_FALSE(m_pStorage->FileExists("exclient/exclient_profiles.cfg", IStorage::TYPE_SAVE));
	EXPECT_FALSE(m_pStorage->FileExists("cache/ex-serverlist.json.47756.tmp", IStorage::TYPE_SAVE));
	EXPECT_FALSE(m_pStorage->FileExists("exclient/cache/ex-serverlist.json.82956.tmp", IStorage::TYPE_SAVE));
	EXPECT_FALSE(m_pStorage->FileExists("ddnet-info.json.57800.tmp", IStorage::TYPE_SAVE));
	EXPECT_EQ(Read("other-info.json.57800.tmp"), "unrelated-temp");
	EXPECT_FALSE(m_pStorage->FolderExists("exclient/rank1", IStorage::TYPE_SAVE));
	EXPECT_FALSE(m_pStorage->FolderExists("exclient/workshop/thumbs", IStorage::TYPE_SAVE));
	EXPECT_FALSE(m_pStorage->FolderExists("wiki", IStorage::TYPE_SAVE));

	ASSERT_TRUE(ex_storage::MigrateStorageLayout(m_pStorage.get()));
	EXPECT_EQ(Read(ex_storage::PROFILES_FILE), "profiles");
	EXPECT_EQ(Read("exclient/content/rank1/demos/run.demo"), "demo");
}

TEST_F(CExStorageLayout, ConflictingTargetArchivesLegacyAndCompletesMigration)
{
	Write("exclient/statistics.json", "legacy-statistics");
	Write(ex_storage::STATISTICS_FILE, "current-statistics");

	ASSERT_TRUE(ex_storage::MigrateStorageLayout(m_pStorage.get()));
	EXPECT_FALSE(m_pStorage->FileExists("exclient/statistics.json", IStorage::TYPE_SAVE));
	EXPECT_EQ(Read(ex_storage::STATISTICS_FILE), "current-statistics");
	EXPECT_EQ(Read("exclient/state/legacy/conflicts/exclient/statistics.json"), "legacy-statistics");
	EXPECT_TRUE(m_pStorage->FileExists(ex_storage::LAYOUT_MIGRATION_MARKER_FILE, IStorage::TYPE_SAVE));
}

TEST_F(CExStorageLayout, WikiConflictsAreArchivedWithoutBlockingTheLayout)
{
	Write("wiki/simplified_chinese/deck/guide.md", "legacy-wiki");
	Write("exclient/content/wiki/simplified_chinese/deck/guide.md", "current-wiki");

	ASSERT_TRUE(ex_storage::MigrateStorageLayout(m_pStorage.get()));
	EXPECT_FALSE(m_pStorage->FolderExists("wiki", IStorage::TYPE_SAVE));
	EXPECT_EQ(Read("exclient/content/wiki/simplified_chinese/deck/guide.md"), "current-wiki");
	EXPECT_EQ(Read("exclient/state/legacy/conflicts/wiki/simplified_chinese/deck/guide.md"), "legacy-wiki");
	EXPECT_TRUE(m_pStorage->FileExists(ex_storage::LAYOUT_MIGRATION_MARKER_FILE, IStorage::TYPE_SAVE));
}

TEST_F(CExStorageLayout, NoReplaceMovePreservesThePublishedFile)
{
	Write("candidate", "candidate contents");
	Write("published", "published contents");
	EXPECT_FALSE(m_pStorage->MoveFileNoReplace("candidate", "published", IStorage::TYPE_SAVE));
	EXPECT_EQ(Read("candidate"), "candidate contents");
	EXPECT_EQ(Read("published"), "published contents");
	ASSERT_TRUE(m_pStorage->MoveFileNoReplace("candidate", "available", IStorage::TYPE_SAVE));
	EXPECT_EQ(Read("available"), "candidate contents");
	EXPECT_FALSE(m_pStorage->FileExists("candidate", IStorage::TYPE_SAVE));
}

TEST_F(CExStorageLayout, FontConflictsArePreservedWithoutBlockingMigration)
{
	Write("exclient/fonts/Shared.ttf", "legacy-user-font");
	Write("fonts/Shared.ttf", "current-user-font");
	Write("exclient/content/fonts/Store.ttf", "legacy-store-font");
	Write("fonts/fonts_store/Store.ttf", "current-store-font");

	ASSERT_TRUE(ex_storage::MigrateStorageLayout(m_pStorage.get()));
	EXPECT_FALSE(m_pStorage->FileExists("exclient/fonts/Shared.ttf", IStorage::TYPE_SAVE));
	EXPECT_FALSE(m_pStorage->FileExists("exclient/content/fonts/Store.ttf", IStorage::TYPE_SAVE));
	EXPECT_EQ(Read("fonts/Shared.ttf"), "current-user-font");
	EXPECT_EQ(Read("fonts/fonts_store/Store.ttf"), "current-store-font");
	EXPECT_EQ(Read("exclient/state/legacy/font_conflicts/Shared.ttf"), "legacy-user-font");
	EXPECT_EQ(Read("exclient/state/legacy/content_font_conflicts/Store.ttf"), "legacy-store-font");
	EXPECT_TRUE(m_pStorage->FileExists(ex_storage::LAYOUT_MIGRATION_MARKER_FILE, IStorage::TYPE_SAVE));
}

TEST_F(CExStorageLayout, LiveFontDirectoriesWinOverArchivedCopies)
{
	Write("exclient/fonts/Live.ttf", "live-font");
	Write("exclient/state/legacy/old_fonts/Live.ttf", "archived-font");
	Write("exclient/content/fonts/Store.ttf", "live-store-font");
	Write("exclient/state/legacy/old_content_fonts/Store.ttf", "archived-store-font");

	ASSERT_TRUE(ex_storage::MigrateStorageLayout(m_pStorage.get()));
	EXPECT_EQ(Read("fonts/Live.ttf"), "live-font");
	EXPECT_EQ(Read("fonts/fonts_store/Store.ttf"), "live-store-font");
	EXPECT_EQ(Read("exclient/state/legacy/font_conflicts/Live.ttf"), "archived-font");
	EXPECT_EQ(Read("exclient/state/legacy/content_font_conflicts/Store.ttf"), "archived-store-font");
}

TEST_F(CExStorageLayout, PreviousLayoutMarkerDoesNotSkipFontRestore)
{
	Write("exclient/runtime/storage_layout_v1.done", "old-layout");
	Write("exclient/state/legacy/old_fonts/Restored.ttf", "legacy-font");

	EXPECT_TRUE(ex_storage::StorageLayoutMigrationPending(m_pStorage.get()));
	ASSERT_TRUE(ex_storage::MigrateStorageLayout(m_pStorage.get()));
	EXPECT_EQ(Read("fonts/Restored.ttf"), "legacy-font");
	EXPECT_TRUE(m_pStorage->FileExists(ex_storage::LAYOUT_MIGRATION_MARKER_FILE, IStorage::TYPE_SAVE));
}

TEST_F(CExStorageLayout, IdenticalTargetCompletesMigrationWithoutOverwrite)
{
	Write("exclient/statistics.json", "same-statistics");
	Write(ex_storage::STATISTICS_FILE, "same-statistics");

	ASSERT_TRUE(ex_storage::MigrateStorageLayout(m_pStorage.get()));
	EXPECT_FALSE(m_pStorage->FileExists("exclient/statistics.json", IStorage::TYPE_SAVE));
	EXPECT_EQ(Read(ex_storage::STATISTICS_FILE), "same-statistics");
	EXPECT_TRUE(m_pStorage->FileExists(ex_storage::LAYOUT_MIGRATION_MARKER_FILE, IStorage::TYPE_SAVE));
}

TEST_F(CExStorageLayout, NewestDuplicateCacheWinsAndOlderCopyIsPreserved)
{
	Write("cache/ex-serverlist.json", "older-serverlist");
	Write("exclient/cache/ex-serverlist.json", "newer-serverlist");
	SetModifiedAge("cache/ex-serverlist.json", std::chrono::hours(2));
	SetModifiedAge("exclient/cache/ex-serverlist.json", std::chrono::hours(1));

	ASSERT_TRUE(ex_storage::MigrateStorageLayout(m_pStorage.get()));
	EXPECT_EQ(Read(ex_storage::SERVERLIST_CACHE_FILE), "newer-serverlist");
	EXPECT_FALSE(m_pStorage->FileExists("cache/ex-serverlist.json", IStorage::TYPE_SAVE));
	EXPECT_FALSE(m_pStorage->FileExists("exclient/cache/ex-serverlist.json", IStorage::TYPE_SAVE));
	EXPECT_EQ(Read("exclient/state/legacy/cache/serverlist.json"), "older-serverlist");
	EXPECT_TRUE(m_pStorage->FileExists(ex_storage::LAYOUT_MIGRATION_MARKER_FILE, IStorage::TYPE_SAVE));
}
