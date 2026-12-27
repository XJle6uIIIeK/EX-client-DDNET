#include <base/system.h>

#include <engine/shared/config.h>

#include <game/client/ExUi/ExModuleLayoutAdapter.h>

#include <gtest/gtest.h>

#include <array>
#include <set>
#include <string>
#include <vector>

using namespace ex_module;

namespace
{
	struct SConfigBackup
	{
		char m_aGlobalCardOrder[sizeof(g_Config.m_ExGlobalCardOrder)];
		char m_aSidebarCardOrder[sizeof(g_Config.m_ExSidebarCardOrder)];
		char m_aSettingsCardOrder[sizeof(g_Config.m_ExSettingsCardOrder)];
		int m_CardOrderMigrated;

		SConfigBackup()
		{
			str_copy(m_aGlobalCardOrder, g_Config.m_ExGlobalCardOrder, sizeof(m_aGlobalCardOrder));
			str_copy(m_aSidebarCardOrder, g_Config.m_ExSidebarCardOrder, sizeof(m_aSidebarCardOrder));
			str_copy(m_aSettingsCardOrder, g_Config.m_ExSettingsCardOrder, sizeof(m_aSettingsCardOrder));
			m_CardOrderMigrated = g_Config.m_ExCardOrderMigrated;
		}

		~SConfigBackup()
		{
			str_copy(g_Config.m_ExGlobalCardOrder, m_aGlobalCardOrder, sizeof(g_Config.m_ExGlobalCardOrder));
			str_copy(g_Config.m_ExSidebarCardOrder, m_aSidebarCardOrder, sizeof(g_Config.m_ExSidebarCardOrder));
			str_copy(g_Config.m_ExSettingsCardOrder, m_aSettingsCardOrder, sizeof(g_Config.m_ExSettingsCardOrder));
			g_Config.m_ExCardOrderMigrated = m_CardOrderMigrated;
		}
	};
} // namespace

// 测试用小规模 defaults（3 卡：Full/Left/Right 各一），复用真实 EExModuleId 占位。
// ParseLegacyExLayout 按 m_pKey 匹配，与 m_Id 数值无关。
static std::vector<SExModuleEntry> MakeTestDefaults()
{
	return {
		{EExModuleId::Info, EExModuleColumn::Full, 0, "info"},
		{EExModuleId::ChatBubble, EExModuleColumn::Left, 0, "chat_bubble"},
		{EExModuleId::CameraView, EExModuleColumn::Right, 0, "camera_view"},
	};
}

// 真实栖梦 s_aExModuleDefaults 全部卡片（key/column/order 与 menus_exclient.cpp 一致）。
// 用于全量往返自洽测试——这是"行为等价"承诺的可信凭证。
static std::vector<SExModuleEntry> MakeAllDefaults()
{
	return {
		{EExModuleId::Info, EExModuleColumn::Full, 0, "info"},
		{EExModuleId::ChatBubble, EExModuleColumn::Left, 0, "chat_bubble"},
		{EExModuleId::SkinAppearance, EExModuleColumn::Left, 1, "skin_appearance"},
		{EExModuleId::SkinTransition, EExModuleColumn::Left, 2, "skin_transition"},
		{EExModuleId::FocusMode, EExModuleColumn::Left, 3, "focus_mode"},
		{EExModuleId::GoresActor, EExModuleColumn::Left, 3, "gores_actor"},
		{EExModuleId::Gores, EExModuleColumn::Left, 4, "gores"},
		{EExModuleId::SoloSplit, EExModuleColumn::Left, 17, "solo_split"},
		{EExModuleId::KeyBinds, EExModuleColumn::Left, 5, "key_binds"},
		{EExModuleId::MiniFeatures, EExModuleColumn::Left, 7, "mini_features"},
		{EExModuleId::Coords, EExModuleColumn::Left, 9, "coords"},
		{EExModuleId::Streamer, EExModuleColumn::Left, 10, "streamer"},
		{EExModuleId::FriendNotify, EExModuleColumn::Left, 11, "friend_notify"},
		{EExModuleId::BlockWords, EExModuleColumn::Left, 12, "block_words"},
		{EExModuleId::Translate, EExModuleColumn::Left, 14, "translate"},
		{EExModuleId::TranslateUi, EExModuleColumn::Left, 15, "translate_ui"},
		{EExModuleId::QiaFen, EExModuleColumn::Left, 13, "qiafen"},
		{EExModuleId::PieMenu, EExModuleColumn::Left, 16, "pie_menu"},
		{EExModuleId::CameraView, EExModuleColumn::Right, 0, "camera_view"},
		{EExModuleId::WeaponAnimation, EExModuleColumn::Right, 1, "weapon_animation"},
		{EExModuleId::EntityOverlay, EExModuleColumn::Right, 2, "entity_overlay"},
		{EExModuleId::Laser, EExModuleColumn::Right, 3, "laser"},
		{EExModuleId::PlayerStats, EExModuleColumn::Right, 4, "map_progress"},
		{EExModuleId::HJAssist, EExModuleColumn::Right, 7, "hj_assist"},
		{EExModuleId::InputOverlay, EExModuleColumn::Right, 10, "input_overlay"},
		{EExModuleId::HudNotifications, EExModuleColumn::Right, 11, "hud_notifications"},
		{EExModuleId::DummyMiniView, EExModuleColumn::Right, 13, "dummy_miniview"},
		{EExModuleId::DynamicIsland, EExModuleColumn::Right, 14, "dynamic_island"},
		{EExModuleId::SystemMediaControls, EExModuleColumn::Right, 15, "system_media_controls"},
		{EExModuleId::Lyrics, EExModuleColumn::Right, 16, "lyrics"},
		{EExModuleId::RetiredBindStatus, EExModuleColumn::Right, 20, "bind_status_hud"},
		// 本地新增卡：模块集合必须覆盖全部 ExModuleCount 项，
		// 否则 MakeAllDefaults().size() 会少于 ExModuleCount（本测试与 roundtrip 均依赖此不变量）。
		{EExModuleId::Emoticons, EExModuleColumn::Left, 18, "emoticons"},
		{EExModuleId::Steam, EExModuleColumn::Right, 22, "steam"},
		{EExModuleId::WaterHammerHighlight, EExModuleColumn::Right, 4, "water_hammer"},
		{EExModuleId::BetterScoreboard, EExModuleColumn::Left, 6, "better_scoreboard"},
		{EExModuleId::Ime, EExModuleColumn::Left, 19, "ime"},
		{EExModuleId::AppearancePreset, EExModuleColumn::Full, 1, "appearance_preset"},
		{EExModuleId::Tooltip, EExModuleColumn::Left, 9, "tooltip"},
		{EExModuleId::Console, EExModuleColumn::Left, 20, "console"},
		{EExModuleId::SpectatorMode, EExModuleColumn::Right, 24, "spectator_mode"},
		{EExModuleId::ChatCompletion, EExModuleColumn::Left, 21, "chat_completion"},
		{EExModuleId::Timers, EExModuleColumn::Right, 25, "timers"},
		{EExModuleId::AxiomGores, EExModuleColumn::Left, 22, "axiom_gores"},
	};
}

TEST(ExModuleLayoutAdapter, LegacyMigrationWritesIntoProvidedGlobalModel)
{
	ex_card_order::CModel Model;
	Model.LoadMerged("", ex_card_registry::BuildDefaultEntries());

	ASSERT_TRUE(LoadLegacyExLayoutIntoModel(Model, "chat_bubble:right:0"));
	const int Index = Model.FindByStableId("ex:chat_bubble");
	ASSERT_GE(Index, 0);
	EXPECT_EQ(Model.Entry(Index).m_Column, 2);
	EXPECT_EQ(Model.Entry(Index).m_OrderInColumn, 0);
}

TEST(ExModuleLayoutAdapter, ExplicitModelMoveAndSerializeUsesProvidedModel)
{
	ex_card_order::CModel Model;
	Model.LoadMerged("", ex_card_registry::BuildDefaultEntries());
	Model.ClearDirty();

	ASSERT_TRUE(MoveExModuleInModel(Model, EExModuleId::ChatBubble, EExModuleColumn::Right, 0));
	EXPECT_TRUE(Model.IsDirty());
	char aLayout[4096];
	ASSERT_TRUE(SerializeLegacyExLayoutFromModel(Model, aLayout, sizeof(aLayout)));
	EXPECT_NE(std::string(aLayout).find("chat_bubble:right:0"), std::string::npos);
	EXPECT_FALSE(MoveExModuleInModel(Model, EExModuleId::ChatBubble, EExModuleColumn::Full, 0));
	EXPECT_FALSE(MoveExModuleInModel(Model, EExModuleId::Info, EExModuleColumn::Left, 0));
	EXPECT_FALSE(MoveExModuleToTabInModel(Model, EExModuleId::Info, "search", EExModuleColumn::Left, 0));
}

// 表情卡片必须支持枚举查找、移动，以及全局布局保存和恢复。
TEST(ExModuleLayoutAdapter, EmoticonsMoveAndGlobalLayoutRoundTrip)
{
	ex_card_order::CModel Model;
	Model.LoadMerged("", ex_card_registry::BuildDefaultEntries());
	ASSERT_TRUE(MoveExModuleInModel(Model, EExModuleId::Emoticons, EExModuleColumn::Right, 0));
	const int Index = Model.FindByStableId("ex:emoticons");
	ASSERT_GE(Index, 0);
	EXPECT_EQ(Model.Entry(Index).m_Column, 2);
	EXPECT_EQ(Model.Entry(Index).m_OrderInColumn, 0);
	char aLayout[32768];
	ASSERT_TRUE(Model.Serialize(aLayout, sizeof(aLayout)));

	ex_card_order::CModel Restored;
	ASSERT_TRUE(Restored.LoadMerged(aLayout, ex_card_registry::BuildDefaultEntries()));
	const int RestoredIndex = Restored.FindByStableId("ex:emoticons");
	ASSERT_GE(RestoredIndex, 0);
	EXPECT_EQ(Restored.Entry(RestoredIndex).m_Column, 2);
	EXPECT_EQ(Restored.Entry(RestoredIndex).m_OrderInColumn, 0);
}

// 意图：旧布局升级后仍能找到上传卡片，用户调整的位置保存后不会丢失。
TEST(ExModuleLayoutAdapter, ColumnIntRoundtrip)
{
	EXPECT_EQ(ExModuleColumnToInt(EExModuleColumn::Full), 0);
	EXPECT_EQ(ExModuleColumnToInt(EExModuleColumn::Left), 1);
	EXPECT_EQ(ExModuleColumnToInt(EExModuleColumn::Right), 2);
	EXPECT_EQ(ExModuleColumnFromInt(0), EExModuleColumn::Full);
	EXPECT_EQ(ExModuleColumnFromInt(1), EExModuleColumn::Left);
	EXPECT_EQ(ExModuleColumnFromInt(2), EExModuleColumn::Right);
}

TEST(ExModuleLayoutAdapter, ColumnStringRoundtrip)
{
	EXPECT_STREQ(ExModuleColumnToString(EExModuleColumn::Full), "full");
	EXPECT_STREQ(ExModuleColumnToString(EExModuleColumn::Left), "left");
	EXPECT_STREQ(ExModuleColumnToString(EExModuleColumn::Right), "right");
	EExModuleColumn Col;
	ASSERT_TRUE(ParseExModuleColumnString("left", &Col));
	EXPECT_EQ(Col, EExModuleColumn::Left);
	ASSERT_TRUE(ParseExModuleColumnString("right", &Col));
	EXPECT_EQ(Col, EExModuleColumn::Right);
	ASSERT_TRUE(ParseExModuleColumnString("full", &Col));
	EXPECT_EQ(Col, EExModuleColumn::Full);
	EXPECT_FALSE(ParseExModuleColumnString("invalid", &Col));
	EXPECT_FALSE(ParseExModuleColumnString(nullptr, &Col));
}

// 意图：折叠配置必须继续接受历史 key[:...] 条目，写回时只保留注册 key，
// 不能退化成依赖分号包围的子串匹配，避免 key 前后缀或附加字段破坏状态。
TEST(ExModuleLayoutAdapter, LegacyCollapsedConfigAcceptsSuffixAndNormalizes)
{
	const auto Defaults = MakeTestDefaults();
	std::array<bool, ExModuleCount> aCollapsed = {};
	EXPECT_TRUE(ParseLegacyExCollapsed("chat_bubble:legacy;unknown;camera_view", Defaults, aCollapsed));
	EXPECT_FALSE(aCollapsed[static_cast<size_t>(EExModuleId::Info)]);
	EXPECT_TRUE(aCollapsed[static_cast<size_t>(EExModuleId::ChatBubble)]);
	EXPECT_TRUE(aCollapsed[static_cast<size_t>(EExModuleId::CameraView)]);

	char aSerialized[128];
	SerializeLegacyExCollapsed(Defaults, aCollapsed, aSerialized, sizeof(aSerialized));
	EXPECT_STREQ(aSerialized, "chat_bubble;camera_view");
}

// 意图：旧 defaults 的排列不是 EExModuleId 顺序，折叠状态仍必须按模块状态数组读写。
TEST(ExModuleLayoutAdapter, LegacyCollapsedConfigUsesModuleStateIndices)
{
	const std::array<SExModuleEntry, 2> aDefaults = {
		SExModuleEntry{EExModuleId::SkinTransition, EExModuleColumn::Left, 0, "skin_transition"},
		SExModuleEntry{EExModuleId::GoresActor, EExModuleColumn::Right, 0, "gores_actor"},
	};
	std::array<bool, ExModuleCount> aCollapsed = {};
	ASSERT_TRUE(ParseLegacyExCollapsed("skin_transition", aDefaults, aCollapsed));
	EXPECT_TRUE(aCollapsed[static_cast<size_t>(EExModuleId::SkinTransition)]);
	EXPECT_FALSE(aCollapsed[static_cast<size_t>(EExModuleId::GoresActor)]);

	char aSerialized[128];
	SerializeLegacyExCollapsed(aDefaults, aCollapsed, aSerialized, sizeof(aSerialized));
	EXPECT_STREQ(aSerialized, "skin_transition");
}

// 意图：ParseExModuleColumnString 必须与栖梦 ParseExModuleColumn 等价——
// 接受大小写不敏感（LEFT/Right/FULL）+ 整数形式 0/1/2（历史/手改 config 可能含这些）。
TEST(ExModuleLayoutAdapter, ParseColumnAcceptsNocaseAndInteger)
{
	EExModuleColumn Col;
	ASSERT_TRUE(ParseExModuleColumnString("LEFT", &Col));
	EXPECT_EQ(Col, EExModuleColumn::Left);
	ASSERT_TRUE(ParseExModuleColumnString("Right", &Col));
	EXPECT_EQ(Col, EExModuleColumn::Right);
	ASSERT_TRUE(ParseExModuleColumnString("FULL", &Col));
	EXPECT_EQ(Col, EExModuleColumn::Full);
	ASSERT_TRUE(ParseExModuleColumnString("0", &Col));
	EXPECT_EQ(Col, EExModuleColumn::Full);
	ASSERT_TRUE(ParseExModuleColumnString("1", &Col));
	EXPECT_EQ(Col, EExModuleColumn::Left);
	ASSERT_TRUE(ParseExModuleColumnString("2", &Col));
	EXPECT_EQ(Col, EExModuleColumn::Right);
	EXPECT_FALSE(ParseExModuleColumnString("3", &Col)); // 越界整数
}

// 意图：stableId 映射是迁移兜底与 CModel 接入的单一事实源。
// QiaFen 以持久化 key qiafen 为权威（非 UI 名 keyword_reply），否则迁移丢用户布局。
TEST(ExModuleLayoutAdapter, StableIdMappingUsesPersistentKey)
{
	EXPECT_STREQ(ExModuleStableId(EExModuleId::ChatBubble), "ex:chat_bubble");
	EXPECT_STREQ(ExModuleStableId(EExModuleId::QiaFen), "ex:qiafen");
	EXPECT_STREQ(ExModuleStableId(EExModuleId::Info), "ex:info");
}

TEST(ExModuleLayoutAdapter, StableIdReverseLookup)
{
	EExModuleId Id;
	ASSERT_TRUE(ExModuleIdFromStableId("ex:chat_bubble", &Id));
	EXPECT_EQ(Id, EExModuleId::ChatBubble);
	ASSERT_TRUE(ExModuleIdFromStableId("ex:qiafen", &Id));
	EXPECT_EQ(Id, EExModuleId::QiaFen);
	EXPECT_FALSE(ExModuleIdFromStableId("ex:unknown", &Id));
	EXPECT_FALSE(ExModuleIdFromStableId("ex:nameplate_text", &Id)); // 栖梦枚举无它（已移除）
	EXPECT_FALSE(ExModuleIdFromStableId(nullptr, &Id));
}

// 意图：全部枚举的 stableId 必须唯一且双向可反查（迁移兜底全覆盖）。
TEST(ExModuleLayoutAdapter, AllModulesHaveUniqueReversibleStableId)
{
	std::set<std::string> Ids;
	for(size_t i = 0; i < ExModuleCount; ++i)
	{
		EExModuleId Id = static_cast<EExModuleId>(i);
		const char *pStable = ExModuleStableId(Id);
		ASSERT_NE(pStable, nullptr);
		EXPECT_TRUE(Ids.insert(pStable).second) << "重复 stableId: " << pStable;
		EExModuleId Back;
		EXPECT_TRUE(ExModuleIdFromStableId(pStable, &Back));
		EXPECT_EQ(Back, Id);
	}
	EXPECT_EQ(Ids.size(), ExModuleCount);
}

// 意图：Parse/Serialize 往返保持用户布局，缺失卡用 defaults 兜底（栖梦已验证的"全量+补全"模型）。
TEST(ExModuleLayoutAdapter, ParseSerializeRoundtripKeepsDefaults)
{
	auto Defaults = MakeTestDefaults();
	std::vector<SExModuleEntry> Out;
	EXPECT_TRUE(ParseLegacyExLayout("chat_bubble:left:0;camera_view:right:0", Defaults, Out));
	char aBuf[256];
	SerializeLegacyExLayout(Out, aBuf, sizeof(aBuf));
	const std::string Result(aBuf);
	EXPECT_NE(Result.find("chat_bubble:left:0"), std::string::npos);
	EXPECT_NE(Result.find("camera_view:right:0"), std::string::npos);
	EXPECT_NE(Result.find("info:full:0"), std::string::npos); // 缺失卡 defaults 兜底
}

// 意图：Full 列保护——info（默认 Full）不可改列；非 Full 卡不可拖成 Full（回退默认列）。
TEST(ExModuleLayoutAdapter, FullColumnProtection)
{
	auto Defaults = MakeTestDefaults();
	std::vector<SExModuleEntry> Out;
	EXPECT_TRUE(ParseLegacyExLayout("info:left:0;chat_bubble:full:0", Defaults, Out));
	ASSERT_EQ(Out.size(), 3u);
	EXPECT_EQ(Out[0].m_Column, EExModuleColumn::Full); // info 强制 Full
	EXPECT_EQ(Out[1].m_Column, EExModuleColumn::Left); // chat_bubble 解析成 full 回退 Left
}

// 意图：容错——未知 key 跳过；重复 key 取首次；非法 column/order 字段跳过整条（回退默认）。
TEST(ExModuleLayoutAdapter, ParseToleratesBadKeys)
{
	auto Defaults = MakeTestDefaults();
	std::vector<SExModuleEntry> Out;
	EXPECT_TRUE(ParseLegacyExLayout("unknown:left:0;chat_bubble:left:0;chat_bubble:right:1;camera_view:bad:0", Defaults, Out));
	ASSERT_EQ(Out.size(), 3u);
	EXPECT_EQ(Out[1].m_Column, EExModuleColumn::Left); // chat_bubble 取首次 left:0
	EXPECT_EQ(Out[1].m_OrderInColumn, 0);
	EXPECT_EQ(Out[2].m_Column, EExModuleColumn::Right); // camera_view 非法 column → 默认 right
}

// 意图：空 config 返回 raw defaults（未经 SmartDefaults 均衡），且 Parsed=false。
// SmartDefaults 均衡由调用方（SyncExModuleLayout）负责，适配器不掺和渲染高度耦合的均衡算法。
TEST(ExModuleLayoutAdapter, EmptyConfigReturnsRawDefaultsNotParsed)
{
	auto Defaults = MakeTestDefaults();
	std::vector<SExModuleEntry> Out;
	EXPECT_FALSE(ParseLegacyExLayout("", Defaults, Out)); // 空 config 不算解析到
	ASSERT_EQ(Out.size(), 3u);
	EXPECT_EQ(Out[0].m_Column, EExModuleColumn::Full); // raw defaults
	EXPECT_EQ(Out[1].m_Column, EExModuleColumn::Left);
	EXPECT_EQ(Out[2].m_Column, EExModuleColumn::Right);
}

// 意图：全未知 key（损坏 config / 迁移失败）Parsed=false，调用方据此走 SmartDefaults 回退。
TEST(ExModuleLayoutAdapter, ZeroParsedOnAllUnknownReturnsFalse)
{
	auto Defaults = MakeTestDefaults();
	std::vector<SExModuleEntry> Out;
	EXPECT_FALSE(ParseLegacyExLayout("unknown1:left:0;unknown2:right:1", Defaults, Out));
	ASSERT_EQ(Out.size(), Defaults.size()); // 回退 raw defaults
}

// 意图：order 空洞由 Normalize 连续化（消除拖拽/迁移后的间距）。
TEST(ExModuleLayoutAdapter, NormalizeFillsOrderGaps)
{
	auto Defaults = MakeTestDefaults();
	std::vector<SExModuleEntry> Out;
	EXPECT_TRUE(ParseLegacyExLayout("chat_bubble:left:5", Defaults, Out));
	EXPECT_EQ(Out[1].m_OrderInColumn, 0); // Left 列仅 chat_bubble，Normalize 后 0
}

// 意图：全部卡片 serialize→parse 等价（行为等价回归基线的核心凭证）。
TEST(ExModuleLayoutAdapter, AllLegacyKeysRoundtripPreservesColumns)
{
	auto Defaults = MakeAllDefaults();
	ASSERT_EQ(Defaults.size(), ExModuleCount);
	char aConfig[2048];
	SerializeLegacyExLayout(Defaults, aConfig, sizeof(aConfig));
	std::vector<SExModuleEntry> Out;
	EXPECT_TRUE(ParseLegacyExLayout(aConfig, Defaults, Out));
	ASSERT_EQ(Out.size(), Defaults.size());
	for(size_t i = 0; i < Defaults.size(); ++i)
	{
		EXPECT_EQ(Out[i].m_Id, Defaults[i].m_Id) << "卡 " << Defaults[i].m_pKey;
		EXPECT_EQ(Out[i].m_Column, Defaults[i].m_Column) << "卡 " << Defaults[i].m_pKey << " 列变化";
	}
}

// === Step 2: CModel 接入 ===

// 意图：CModel 路径（Load+Serialize）必须等价 Step 1b 旧基线（Parse+Serialize），否则 CModel 接入破坏等价性。
TEST(ExModuleLayoutAdapter, LoadSerializeMatchesLegacyBaseline)
{
	auto Defaults = MakeAllDefaults();
	const char *pConfig = "chat_bubble:left:0;camera_view:right:0;coords:left:3";
	std::vector<SExModuleEntry> Legacy;
	ParseLegacyExLayout(pConfig, Defaults, Legacy);
	char aLegacy[2048];
	SerializeLegacyExLayout(Legacy, aLegacy, sizeof(aLegacy));
	LoadExLayoutIntoModel(pConfig, Defaults);
	char aModel[2048];
	SerializeExLayoutFromModel(aModel, sizeof(aModel));
	EXPECT_STREQ(aModel, aLegacy);
}

// 意图：Move 改 CModel 布局，Serialize 反映新位置；Move 后 dirty（触发序列化）。
TEST(ExModuleLayoutAdapter, MoveUpdatesModelAndSetsDirty)
{
	auto Defaults = MakeAllDefaults();
	LoadExLayoutIntoModel("chat_bubble:left:0;camera_view:right:0", Defaults);
	EXPECT_FALSE(IsExLayoutModelDirty()); // Load 后清 dirty
	EXPECT_TRUE(MoveExModuleInModel(EExModuleId::ChatBubble, EExModuleColumn::Right, 0));
	EXPECT_TRUE(IsExLayoutModelDirty()); // Move 置 dirty
	char aBuf[2048];
	SerializeExLayoutFromModel(aBuf, sizeof(aBuf));
	const std::string Result(aBuf);
	EXPECT_NE(Result.find("chat_bubble:right:"), std::string::npos);
	EXPECT_EQ(Result.find("chat_bubble:left:"), std::string::npos);
}

TEST(ExModuleLayoutAdapter, MoveToTabUpdatesGlobalPlacementAndSetsDirty)
{
	auto Defaults = MakeAllDefaults();
	LoadExLayoutIntoModel("chat_bubble:left:0;camera_view:right:0", Defaults);
	EXPECT_FALSE(IsExLayoutModelDirty());

	EXPECT_TRUE(MoveExModuleToTabInModel(EExModuleId::ChatBubble, "search", EExModuleColumn::Right, 0));

	EXPECT_TRUE(IsExLayoutModelDirty());
	char aBuf[4096];
	ExModuleLayoutModel().Serialize(aBuf, sizeof(aBuf));
	const std::string Result(aBuf);
	EXPECT_NE(Result.find("ex:chat_bubble|search|right|0;"), std::string::npos);
	EXPECT_EQ(Result.find("ex:chat_bubble|visual|left|"), std::string::npos);
}

// 意图：Full 保护——非 Full 卡不可拖成 Full（目标 Full 拒绝）。
TEST(ExModuleLayoutAdapter, MoveRejectsFullTarget)
{
	auto Defaults = MakeAllDefaults();
	LoadExLayoutIntoModel("chat_bubble:left:0", Defaults);
	EXPECT_FALSE(MoveExModuleInModel(EExModuleId::ChatBubble, EExModuleColumn::Full, 0));
}

// 意图：SyncModelToLegacyLayout 把 CModel 转 SExModuleEntry[]（全卡 + 列保持），供 Step 4 Refresh + Serialize 复用。
TEST(ExModuleLayoutAdapter, SyncModelToLegacyLayoutPreservesColumns)
{
	auto Defaults = MakeAllDefaults();
	LoadExLayoutIntoModel("chat_bubble:left:0;camera_view:right:0", Defaults);
	std::vector<SExModuleEntry> vEntries = SyncModelToLegacyLayout();
	ASSERT_EQ(vEntries.size(), Defaults.size()); // 全部卡片
	bool FoundChatBubble = false;
	bool FoundCameraView = false;
	for(const SExModuleEntry &E : vEntries)
	{
		std::string Key = E.m_pKey ? E.m_pKey : "";
		if(Key == "chat_bubble")
		{
			EXPECT_EQ(E.m_Column, EExModuleColumn::Left);
			FoundChatBubble = true;
		}
		if(Key == "camera_view")
		{
			EXPECT_EQ(E.m_Column, EExModuleColumn::Right);
			FoundCameraView = true;
		}
	}
	EXPECT_TRUE(FoundChatBubble);
	EXPECT_TRUE(FoundCameraView);
}

// 意图：全局排序成为权威时，Ex 只读取 ex:* 卡片，忽略其他域卡片，并补齐缺失 Ex defaults。
TEST(ExModuleLayoutAdapter, LoadGlobalOrderIntoModelKeepsOnlyExCardsAndFillsDefaults)
{
	auto Defaults = MakeAllDefaults();
	EXPECT_TRUE(LoadExLayoutModelFromGlobalOrder(
		"tc:auto_reply|tclient|1|0;ex:chat_bubble|visual|2|0;ex:camera_view|visual|1|0;",
		Defaults));

	std::vector<SExModuleEntry> vEntries = SyncModelToLegacyLayout();
	ASSERT_EQ(vEntries.size(), Defaults.size());
	bool FoundChatBubble = false;
	bool FoundCameraView = false;
	bool FoundCoords = false;
	for(const SExModuleEntry &E : vEntries)
	{
		const std::string Key = E.m_pKey != nullptr ? E.m_pKey : "";
		if(Key == "chat_bubble")
		{
			EXPECT_EQ(E.m_Column, EExModuleColumn::Right);
			EXPECT_EQ(E.m_OrderInColumn, 0);
			FoundChatBubble = true;
		}
		else if(Key == "camera_view")
		{
			EXPECT_EQ(E.m_Column, EExModuleColumn::Left);
			EXPECT_EQ(E.m_OrderInColumn, 0);
			FoundCameraView = true;
		}
		else if(Key == "coords")
		{
			EXPECT_EQ(E.m_Column, EExModuleColumn::Left);
			FoundCoords = true;
		}
		EXPECT_FALSE(Key.starts_with("tc:"));
	}
	EXPECT_TRUE(FoundChatBubble);
	EXPECT_TRUE(FoundCameraView);
	EXPECT_TRUE(FoundCoords);
}

// 意图：从全局配置加载 Ex 子模型后，用户可变 tab placement 必须保留，
// 且 tab 指针不能引用解析临时模型的 owned string；后续序列化仍应稳定。
TEST(ExModuleLayoutAdapter, LoadGlobalOrderKeepsMovableTabsWithStableLifetime)
{
	auto Defaults = MakeAllDefaults();
	ASSERT_TRUE(LoadExLayoutModelFromGlobalOrder("ex:chat_bubble|search|2|0;ex:camera_view|search|1|0;", Defaults));

	char aBuf[4096];
	ExModuleLayoutModel().Serialize(aBuf, sizeof(aBuf));
	const std::string Result(aBuf);
	EXPECT_NE(Result.find("ex:chat_bubble|search|right|"), std::string::npos);
	EXPECT_NE(Result.find("ex:camera_view|search|left|"), std::string::npos);
}

// 意图：Ex 子模型回写全局排序时，只更新 ex:* 条目，必须保留 tclient/deck 等非 Ex 卡片。
// 否则 Ex 页面一次拖拽会把全局卡片配置退化成 Ex 子集，破坏全局唯一权威。
TEST(ExModuleLayoutAdapter, SerializeMergedGlobalOrderPreservesNonExCards)
{
	auto Defaults = MakeAllDefaults();
	LoadExLayoutIntoModel("chat_bubble:right:0;camera_view:left:0", Defaults);
	char aMerged[4096];
	SerializeMergedGlobalCardOrderFromExModel(
		"tclient:visual-nameplates|tclient|1|0;ex:chat_bubble|visual|1|5;deck:graphics-display|graphics|2|0;",
		aMerged,
		sizeof(aMerged));

	const std::string Result(aMerged);
	EXPECT_NE(Result.find("tclient:visual-nameplates|tclient|1|0;"), std::string::npos);
	EXPECT_NE(Result.find("deck:graphics-display|graphics|2|0;"), std::string::npos);
	EXPECT_NE(Result.find("ex:chat_bubble|appearance-chat|right|"), std::string::npos);
	EXPECT_NE(Result.find("ex:camera_view|visual|left|"), std::string::npos);
	EXPECT_EQ(Result.find("ex:chat_bubble|visual|1|5;"), std::string::npos);
}

// 意图：全局合并应丢弃注册表外的旧 ex:* 残留。
// 删除/未知卡片残留继续写回会让全局配置越来越脏，并可能让搜索/组件编辑器看到幽灵卡。
TEST(ExModuleLayoutAdapter, SerializeMergedGlobalOrderDropsUnknownExCards)
{
	auto Defaults = MakeAllDefaults();
	LoadExLayoutIntoModel("chat_bubble:right:0", Defaults);
	char aMerged[4096];
	SerializeMergedGlobalCardOrderFromExModel(
		"ex:removed_card|visual|left|0;tclient:visual-nameplates|tclient|left|0;",
		aMerged,
		sizeof(aMerged));

	const std::string Result(aMerged);
	EXPECT_EQ(Result.find("ex:removed_card"), std::string::npos);
	EXPECT_NE(Result.find("tclient:visual-nameplates|tclient|left|0;"), std::string::npos);
	EXPECT_NE(Result.find("ex:chat_bubble|appearance-chat|right|"), std::string::npos);
}

// 意图：全局合并直接写固定长度 config buffer；容量不足必须显式失败，
// 不能静默写回截断配置，否则下一次启动会把丢尾部卡片当成用户布局。
TEST(ExModuleLayoutAdapter, SerializeMergedGlobalOrderReportsTruncation)
{
	auto Defaults = MakeAllDefaults();
	LoadExLayoutIntoModel("chat_bubble:right:0;camera_view:left:0", Defaults);

	char aSmall[32];
	EXPECT_FALSE(SerializeMergedGlobalCardOrderFromExModel(
		"tclient:visual-nameplates|tclient|left|0;",
		aSmall,
		sizeof(aSmall)));

	char aFull[4096];
	EXPECT_TRUE(SerializeMergedGlobalCardOrderFromExModel(
		"tclient:visual-nameplates|tclient|left|0;",
		aFull,
		sizeof(aFull)));
	EXPECT_NE(std::string(aFull).find("tclient:visual-nameplates|tclient|left|0;"), std::string::npos);
	EXPECT_NE(std::string(aFull).find("ex:chat_bubble|appearance-chat|right|"), std::string::npos);
}

// 意图：首次迁移把旧 Ex 排序落到全局 stableId|tab|column|order 格式，并标记完成。
TEST(ExModuleLayoutAdapter, MigrateGlobalCardOrderWritesPipeFormatAndMarksMigrated)
{
	SConfigBackup Backup;
	auto Defaults = MakeAllDefaults();
	str_copy(g_Config.m_ExSidebarCardOrder, "chat_bubble:right:0;camera_view:left:0", sizeof(g_Config.m_ExSidebarCardOrder));
	g_Config.m_ExGlobalCardOrder[0] = '\0';
	g_Config.m_ExCardOrderMigrated = 0;

	EXPECT_TRUE(MigrateExLayoutToGlobalCardOrder(Defaults));

	EXPECT_EQ(g_Config.m_ExCardOrderMigrated, 1);
	const std::string Result(g_Config.m_ExGlobalCardOrder);
	EXPECT_NE(Result.find("ex:chat_bubble|appearance-chat|right|"), std::string::npos);
	EXPECT_NE(Result.find("ex:camera_view|visual|left|"), std::string::npos);
	// 默认列/序由对称瀑布派生，测试按注册表默认 placement 生成期望串，
	// 不再把某张卡的列号和列内序号写死（写死会在每次调整注册顺序时误报）。
	const auto ExpectPlacement = [&Result](const char *pStableId, const char *pTab) {
		const ex_card_order::SEntry *pPlacement = ex_card_registry::FindDefaultPlacement(pStableId);
		ASSERT_NE(pPlacement, nullptr) << pStableId;
		char aExpected[160];
		str_format(aExpected, sizeof(aExpected), "%s|%s|%s|%d;", pStableId, pTab, pPlacement->m_Column == 1 ? "left" : "right", pPlacement->m_OrderInColumn);
		EXPECT_NE(Result.find(aExpected), std::string::npos) << aExpected;
	};
	EXPECT_NE(Result.find("ex:qiafen|ex-gameplay|"), std::string::npos);
	ExpectPlacement("deck:sound-audio-pack", "sound");
	EXPECT_NE(Result.find("|"), std::string::npos);
	EXPECT_EQ(Result.find("chat_bubble:right"), std::string::npos);
}

// 意图：首次迁移从全局 registry 默认值出发，再合并 Ex 子模型。
// registry 里存在 Ex 页面暂未反查到 EExModuleId 的卡（如 ex:nameplate_text），这些也必须保留，
// 否则迁移会把全局卡片默认表退化成 Ex 子模型 37 卡，违背"注册表是唯一事实源"。
TEST(ExModuleLayoutAdapter, MigrateGlobalCardOrderPreservesRegistryOnlyExCards)
{
	SConfigBackup Backup;
	auto Defaults = MakeAllDefaults();
	str_copy(g_Config.m_ExSidebarCardOrder, "chat_bubble:right:0", sizeof(g_Config.m_ExSidebarCardOrder));
	g_Config.m_ExGlobalCardOrder[0] = '\0';
	g_Config.m_ExCardOrderMigrated = 0;

	EXPECT_TRUE(MigrateExLayoutToGlobalCardOrder(Defaults));

	const std::string Result(g_Config.m_ExGlobalCardOrder);
	EXPECT_NE(Result.find("ex:chat_bubble|appearance-chat|right|"), std::string::npos);
	const ex_card_order::SEntry *pNameplateText = ex_card_registry::FindDefaultPlacement("ex:nameplate_text");
	ASSERT_NE(pNameplateText, nullptr);
	char aNameplateExpected[160];
	str_format(aNameplateExpected, sizeof(aNameplateExpected), "ex:nameplate_text|hud|%s|%d;",
		pNameplateText->m_Column == 1 ? "left" : "right", pNameplateText->m_OrderInColumn);
	EXPECT_NE(Result.find(aNameplateExpected), std::string::npos);
}

// 意图：首次迁移不能只把 Ex 旧排序合入全局配置；一旦 registry 默认 Tclient 卡片写入
// ex_global_card_order，Tclient 页面就会停止读取旧 ex_settings_card_order。必须在同一迁移内保留老用户顺序。
TEST(ExModuleLayoutAdapter, MigrateGlobalCardOrderPreservesLegacyTClientOrder)
{
	SConfigBackup Backup;
	auto Defaults = MakeAllDefaults();
	str_copy(g_Config.m_ExSidebarCardOrder, "chat_bubble:right:0", sizeof(g_Config.m_ExSidebarCardOrder));
	str_copy(g_Config.m_ExSettingsCardOrder, "tclient:input:1:0;tclient:visual-nameplates:0:0", sizeof(g_Config.m_ExSettingsCardOrder));
	g_Config.m_ExGlobalCardOrder[0] = '\0';
	g_Config.m_ExCardOrderMigrated = 0;

	EXPECT_TRUE(MigrateExLayoutToGlobalCardOrder(Defaults));

	const std::string Result(g_Config.m_ExGlobalCardOrder);
	EXPECT_NE(Result.find("tclient:visual-nameplates|appearance-name-plate|left|0;"), std::string::npos);
	// 旧 tclient 顺序的列/序仍被保留，但归属页跟随注册表：预测三卡已整卡迁到
	// DDNet 页的「网络补偿」子页签（ddnet-prediction），迁移输出不再写回 tclient。
	EXPECT_NE(Result.find("tclient:input|ddnet-prediction|right|0;"), std::string::npos);
	EXPECT_EQ(Result.find("tclient:input|tclient|"), std::string::npos);
	EXPECT_EQ(Result.find("tclient:anti-latency-tools|tclient|"), std::string::npos);
	EXPECT_EQ(Result.find("tclient:improved-anti-ping|tclient|"), std::string::npos);
	// 旧配置里只出现过 tclient:input，所以迁移输出只写这一张；另外两张不在旧序里，
	// 由注册表默认归属兜底（同样是 ddnet-prediction），不参与这次序列化。
	EXPECT_NE(Result.find("tclient:input|ddnet-prediction|"), std::string::npos);
}

// 意图：迁移只有完整写出全局配置后才能覆盖 config 和标记完成；
// 如果默认注册表未来超过固定 buffer，不能留下半截 ex_global_card_order。
TEST(ExModuleLayoutAdapter, MigrateGlobalCardOrderDoesNotMarkOrMutateOnSerializeFailure)
{
	SConfigBackup Backup;
	std::vector<SExModuleEntry> Defaults;
	for(int i = 0; i < 256; ++i)
		Defaults.push_back({EExModuleId::ChatBubble, EExModuleColumn::Left, i, "chat_bubble"});
	str_copy(g_Config.m_ExSidebarCardOrder, "chat_bubble:right:0", sizeof(g_Config.m_ExSidebarCardOrder));
	g_Config.m_ExGlobalCardOrder[0] = '\0';
	g_Config.m_ExCardOrderMigrated = 0;

	EXPECT_FALSE(MigrateExLayoutToGlobalCardOrder(Defaults));

	EXPECT_STREQ(g_Config.m_ExGlobalCardOrder, "");
	EXPECT_EQ(g_Config.m_ExCardOrderMigrated, 0);
}

// 意图：已有全局排序或已迁移时不覆盖用户当前配置。
TEST(ExModuleLayoutAdapter, MigrateGlobalCardOrderIsIdempotent)
{
	SConfigBackup Backup;
	auto Defaults = MakeAllDefaults();
	str_copy(g_Config.m_ExSidebarCardOrder, "chat_bubble:right:0", sizeof(g_Config.m_ExSidebarCardOrder));
	str_copy(g_Config.m_ExGlobalCardOrder, "ex:chat_bubble|search|1|0;", sizeof(g_Config.m_ExGlobalCardOrder));
	g_Config.m_ExCardOrderMigrated = 1;

	EXPECT_FALSE(MigrateExLayoutToGlobalCardOrder(Defaults));

	EXPECT_EQ(g_Config.m_ExCardOrderMigrated, 1);
	EXPECT_STREQ(g_Config.m_ExGlobalCardOrder, "ex:chat_bubble|search|1|0;");
}

// 换皮卡恢复注册后，旧布局里的位置继续保留，Tee 外观卡的用户位置不被改写。
TEST(ExModuleLayoutAdapter, RestoredSkinTransitionCardKeepsAppearanceLayout)
{
	char aSerialized[256];
	ex_card_order::CModel OldModel;
	OldModel.SetEntries({{"ex:skin_transition", "search", 2, 0}, {"ex:skin_appearance", "search", 2, 1}});
	ASSERT_TRUE(OldModel.Serialize(aSerialized, sizeof(aSerialized)));
	ex_card_order::CModel ReloadedModel;
	ASSERT_TRUE(ReloadedModel.LoadMerged(aSerialized, ex_card_registry::BuildDefaultEntries()));
	const int TransitionIndex = ReloadedModel.FindByStableId("ex:skin_transition");
	ASSERT_GE(TransitionIndex, 0);
	EXPECT_STREQ(ReloadedModel.Entry(TransitionIndex).m_pDefaultTab, "search");
	EXPECT_EQ(ReloadedModel.Entry(TransitionIndex).m_Column, 2);
	const int AppearanceIndex = ReloadedModel.FindByStableId("ex:skin_appearance");
	ASSERT_GE(AppearanceIndex, 0);
	EXPECT_STREQ(ReloadedModel.Entry(AppearanceIndex).m_pDefaultTab, "search");
	EXPECT_EQ(ReloadedModel.Entry(AppearanceIndex).m_Column, 2);
	char aGlobalSerialized[sizeof(g_Config.m_ExGlobalCardOrder)];
	ASSERT_TRUE(ReloadedModel.Serialize(aGlobalSerialized, sizeof(aGlobalSerialized)));
	EXPECT_NE(std::string(aGlobalSerialized).find("ex:skin_transition"), std::string::npos);
}
