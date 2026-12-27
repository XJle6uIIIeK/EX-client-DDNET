#ifndef ENGINE_SHARED_EX_STORAGE_LAYOUT_H
#define ENGINE_SHARED_EX_STORAGE_LAYOUT_H

class IStorage;

// ExClient 用户存档的唯一布局入口。settings.cfg 单独留在 exclient/ 根目录：
// 它同时是配置系统 v3 的迁移哨兵，移动它会改变“配置是否已收敛”的判定。
namespace ex_storage
{
	inline constexpr const char *ROOT_DIR = "exclient";
	inline constexpr const char *SETTINGS_FILE = "exclient/settings.cfg";

	inline constexpr const char *CONFIG_DIR = "exclient/config";
	inline constexpr const char *CONFIG_CREDENTIALS_DIR = "exclient/config/credentials";
	inline constexpr const char *CONFIG_DRAFTS_DIR = "exclient/config/drafts";
	inline constexpr const char *CONFIG_PACKAGES_DIR = "exclient/config/packages";

	inline constexpr const char *CACHE_DIR = "exclient/cache";
	inline constexpr const char *CACHE_NETWORK_DIR = "exclient/cache/network";
	inline constexpr const char *CACHE_REMOTE_DIR = "exclient/cache/remote";
	inline constexpr const char *CACHE_WORKSHOP_DIR = "exclient/cache/workshop";
	inline constexpr const char *CACHE_WORKSHOP_CATALOG_DIR = "exclient/cache/workshop/catalogs";
	inline constexpr const char *CACHE_WORKSHOP_THUMBS_DIR = "exclient/cache/workshop/thumbs";
	inline constexpr const char *CACHE_FONTS_DIR = "exclient/cache/fonts";
	inline constexpr const char *CACHE_FONT_PREVIEWS_DIR = "exclient/cache/fonts/previews";
	inline constexpr const char *CACHE_MAPS_DIR = "exclient/cache/maps";
	inline constexpr const char *CACHE_MAP_COVERS_DIR = "exclient/cache/maps/covers";
	inline constexpr const char *CACHE_MAP_PREVIEWS_DIR = "exclient/cache/maps/previews";
	inline constexpr const char *CACHE_SETTINGS_DIR = "exclient/cache/settings";
	inline constexpr const char *CACHE_SOCIAL_DIR = "exclient/cache/social";

	inline constexpr const char *STATE_DIR = "exclient/state";
	inline constexpr const char *STATE_MAPS_DIR = "exclient/state/maps";
	inline constexpr const char *STATE_WORKSHOP_DIR = "exclient/state/workshop";
	inline constexpr const char *STATE_LEGACY_DIR = "exclient/state/legacy";
	inline constexpr const char *STATE_LEGACY_CONFLICTS_DIR = "exclient/state/legacy/conflicts";

	inline constexpr const char *CONTENT_DIR = "exclient/content";
	inline constexpr const char *CONTENT_RANK1_DIR = "exclient/content/rank1";
	inline constexpr const char *CONTENT_RANK1_DEMOS_DIR = "exclient/content/rank1/demos";
	inline constexpr const char *CONTENT_RANK1_GHOSTS_DIR = "exclient/content/rank1/ghosts";
	inline constexpr const char *CONTENT_CHAT_LOG_DIR = "exclient/content/chat_logs";
	inline constexpr const char *CONTENT_LYRICS_DIR = "exclient/content/lyrics";
	inline constexpr const char *CONTENT_WIKI_DIR = "exclient/content/wiki";
	inline constexpr const char *CONTENT_WIKI_MEDIA_DIR = "exclient/content/wiki/media";
	// 字体沿用 DDNet 用户根目录的 fonts；商店安装到其下独立子目录。
	inline constexpr const char *FONT_DIR = "fonts";
	inline constexpr const char *FONT_STORE_DIR = "fonts/fonts_store";

	inline constexpr const char *RUNTIME_DIR = "exclient/runtime";
	inline constexpr const char *RUNTIME_EDITOR_DIR = "exclient/runtime/editor";
	inline constexpr const char *RUNTIME_UPDATES_DIR = "exclient/runtime/updates";
	inline constexpr const char *RUNTIME_LOGS_DIR = "exclient/runtime/logs";
	inline constexpr const char *RUNTIME_LOG_FILE = "exclient/runtime/logs/ex_flash.log";

	inline constexpr const char *PROFILES_FILE = "exclient/config/exclient_profiles.cfg";
	inline constexpr const char *CHATBINDS_FILE = "exclient/config/exclient_chatbinds.cfg";
	inline constexpr const char *WARLIST_FILE = "exclient/config/exclient_warlist.cfg";
	inline constexpr const char *TITLE_TOKEN_FILE = "exclient/config/credentials/title_token.txt";
	inline constexpr const char *DEVELOPER_TOKEN_FILE = "exclient/config/credentials/developer_token.txt";
	inline constexpr const char *PLAYTIME_CLIENT_ID_FILE = "exclient/config/credentials/playtime_client_id.txt";
	inline constexpr const char *MACHINE_ID_FILE = "exclient/config/credentials/voice_machine_id.txt";
	inline constexpr const char *NEWS_DRAFT_FILE = "exclient/config/drafts/news.md";
	inline constexpr const char *SPONSORS_DRAFT_FILE = "exclient/config/drafts/sponsors.md";

	inline constexpr const char *SERVERLIST_CACHE_FILE = "exclient/cache/network/serverlist.json";
	inline constexpr const char *CUSTOM_COMMUNITIES_CACHE_FILE = "exclient/cache/network/custom-communities.json";
	inline constexpr const char *BROADCAST_CACHE_FILE = "exclient/cache/remote/broadcast.json";
	inline constexpr const char *NEWS_CACHE_FILE = "exclient/cache/remote/news.json";
	inline constexpr const char *SPONSORS_CACHE_FILE = "exclient/cache/remote/sponsors.json";
	inline constexpr const char *WORD_FILTER_CACHE_FILE = "exclient/cache/remote/public_word_filter.txt";
	inline constexpr const char *WORKSHOP_AUTHOR_CACHE_FILE = "exclient/state/workshop/local_asset_authors.json";
	inline constexpr const char *FRIEND_LAST_SEEN_CACHE_FILE = "exclient/cache/social/friend_last_seen.json";
	inline constexpr const char *MAP_DIFFICULTY_CACHE_FILE = "exclient/cache/maps/difficulty.json";
	inline constexpr const char *DDNET_MAP_DIFFICULTY_CACHE_FILE = "exclient/cache/maps/ddnet_difficulty.json";
	inline constexpr const char *GLYPH_PREWARM_FILE = "exclient/cache/settings/glyph_prewarm.txt";
	inline constexpr const char *SETTINGS_METADATA_FILE = "exclient/cache/settings/runtime_metadata.cfg";

	inline constexpr const char *STATISTICS_FILE = "exclient/state/statistics.json";
	inline constexpr const char *SCORE_CACHE_FILE = "exclient/state/score_cache.sqlite3";
	inline constexpr const char *SAVE_USAGE_FILE = "exclient/state/legacy/save_usage.sqlite3";
	inline constexpr const char *MAP_CATEGORIES_FILE = "exclient/state/maps/categories.json";
	inline constexpr const char *MAP_HISTORY_FILE = "exclient/state/maps/history.json";
	inline constexpr const char *MAP_NOTES_FILE = "exclient/state/maps/notes.json";
	inline constexpr const char *LOCAL_MAP_TAGS_FILE = "exclient/state/maps/local_tags.txt";

	inline constexpr const char *CONFIG_SAVE_LOCK_FILE = "exclient/runtime/config_save.lock";
	inline constexpr const char *LIFECYCLE_MARKER_FILE = "exclient/runtime/lifecycle_pending.marker";
	inline constexpr const char *CRASH_REPORTER_MARKER_FILE = "exclient/runtime/crash_reporter_started_at.marker";
	inline constexpr const char *GRAPHICS_RECOVERY_MARKER_FILE = "exclient/runtime/graphics_recovery.marker";
	inline constexpr const char *EDITOR_COLLAB_SNAPSHOT_FILE = "exclient/runtime/editor/collab_snapshot.map";
	inline constexpr const char *EDITOR_COLLAB_INCOMING_FILE = "exclient/runtime/editor/collab_incoming.map";
	inline constexpr const char *LAYOUT_MIGRATION_MARKER_FILE = "exclient/runtime/storage_layout_v2.done";

	bool EnsureStorageLayout(IStorage *pStorage);
	bool EnsureFolder(IStorage *pStorage, const char *pPath);
	bool StorageLayoutMigrationPending(IStorage *pStorage);
	// 只迁移明确归属 ExClient 的文件；目标已存在且内容不同时保留目标，把旧文件归档到
	// state/legacy/conflicts，避免单个历史冲突永久阻塞布局收敛。
	// 全部旧路径处理完成后才写 marker，可安全重复调用。
	bool MigrateStorageLayout(IStorage *pStorage);
}

#endif
