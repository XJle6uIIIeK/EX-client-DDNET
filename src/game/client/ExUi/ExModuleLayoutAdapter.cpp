#include "ExModuleLayoutAdapter.h"

#include <base/system.h>

#include <engine/shared/config.h>

#include <algorithm>

namespace ex_module
{
	int ExModuleColumnToInt(EExModuleColumn Column)
	{
		switch(Column)
		{
		case EExModuleColumn::Full: return 0;
		case EExModuleColumn::Left: return 1;
		case EExModuleColumn::Right: return 2;
		}
		return 0;
	}

	EExModuleColumn ExModuleColumnFromInt(int Column)
	{
		switch(Column)
		{
		case 1: return EExModuleColumn::Left;
		case 2: return EExModuleColumn::Right;
		default: return EExModuleColumn::Full;
		}
	}

	const char *ExModuleColumnToString(EExModuleColumn Column)
	{
		switch(Column)
		{
		case EExModuleColumn::Full: return "full";
		case EExModuleColumn::Left: return "left";
		case EExModuleColumn::Right: return "right";
		}
		return "left";
	}

	// 等价栖梦 ParseExModuleColumn：str_comp_nocase 命中 full/left/right，否则 str_toint 解析整数 0/1/2。
	bool ParseExModuleColumnString(const char *pStr, EExModuleColumn *pOut)
	{
		if(pStr == nullptr || pOut == nullptr)
			return false;
		if(str_comp_nocase(pStr, "full") == 0)
		{
			*pOut = EExModuleColumn::Full;
			return true;
		}
		if(str_comp_nocase(pStr, "left") == 0)
		{
			*pOut = EExModuleColumn::Left;
			return true;
		}
		if(str_comp_nocase(pStr, "right") == 0)
		{
			*pOut = EExModuleColumn::Right;
			return true;
		}
		int Num = 0;
		if(str_toint(pStr, &Num))
		{
			if(Num == 0)
			{
				*pOut = EExModuleColumn::Full;
				return true;
			}
			if(Num == 1)
			{
				*pOut = EExModuleColumn::Left;
				return true;
			}
			if(Num == 2)
			{
				*pOut = EExModuleColumn::Right;
				return true;
			}
		}
		return false;
	}

	const char *ExModuleStableId(EExModuleId Id)
	{
		switch(Id)
		{
		case EExModuleId::Info: return "ex:info";
		case EExModuleId::ChatBubble: return "ex:chat_bubble";
		case EExModuleId::GoresActor: return "ex:gores_actor";
		case EExModuleId::Gores: return "ex:gores";
		case EExModuleId::SoloSplit: return "ex:solo_split";
		case EExModuleId::FocusMode: return "ex:focus_mode";
		case EExModuleId::KeyBinds: return "ex:key_binds";
		case EExModuleId::MiniFeatures: return "ex:mini_features";
		case EExModuleId::SkinTransition: return "ex:skin_transition";
		case EExModuleId::SkinAppearance: return "ex:skin_appearance";
		case EExModuleId::CameraView: return "ex:camera_view";
		case EExModuleId::SpectatorMode: return "ex:spectator_mode";
		case EExModuleId::DummyMiniView: return "ex:dummy_miniview";
		case EExModuleId::Coords: return "ex:coords";
		case EExModuleId::Streamer: return "ex:streamer";
		case EExModuleId::FriendNotify: return "ex:friend_notify";
		case EExModuleId::BlockWords: return "ex:block_words";
		case EExModuleId::Translate: return "ex:translate";
		// 卡片已移除；保留枚举与 stableId 供旧布局解析，模型里找不到卡时会跳过。
		case EExModuleId::TranslateUi: return "ex:translate_ui";
		case EExModuleId::QiaFen: return "ex:qiafen"; // 持久化 key，非 UI 名 keyword_reply
		case EExModuleId::PieMenu: return "ex:pie_menu";
		case EExModuleId::EntityOverlay: return "ex:entity_overlay";
		case EExModuleId::Laser: return "ex:laser";
		case EExModuleId::PlayerStats: return "ex:map_progress";
		case EExModuleId::Synchronization: return "ex:sync";
		case EExModuleId::VoiceChat: return "ex:voice_chat";
		case EExModuleId::HJAssist: return "ex:hj_assist";
		case EExModuleId::InputOverlay: return "ex:input_overlay";
		case EExModuleId::HudNotifications: return "ex:hud_notifications";
		case EExModuleId::DynamicIsland: return "ex:dynamic_island";
		// 已并入灵动岛卡；保留枚举与 stableId 供旧布局解析。
		case EExModuleId::SystemMediaControls: return "ex:system_media_controls";
		case EExModuleId::Lyrics: return "ex:lyrics";
		case EExModuleId::WeaponAnimation: return "ex:weapon_animation";
		case EExModuleId::RetiredBindStatus: return "ex:bind_status_hud";
		// 本地新增卡片（本地专属/新卡）：枚举已扩展，映射必须同步，
		// 否则 ExModuleStableId 返回 nullptr——会打断「全部模块有唯一可逆 stableId」，
		// 并使 MakeAllDefaults() 与 ExModuleCount 不一致。
		case EExModuleId::Emoticons: return "ex:emoticons";
		case EExModuleId::Steam: return "ex:steam";
		case EExModuleId::WaterHammerHighlight: return "ex:water_hammer";
		case EExModuleId::BetterScoreboard: return "ex:better_scoreboard";
		case EExModuleId::Ime: return "ex:ime";
		case EExModuleId::AppearancePreset: return "ex:appearance_preset";
		// 卡片已移除；保留枚举与 stableId 供旧布局解析，模型里找不到卡时会跳过。
		case EExModuleId::Tooltip: return "ex:tooltip";
		case EExModuleId::Console: return "ex:console";
		case EExModuleId::ChatCompletion: return "ex:chat_completion";
		case EExModuleId::Timers: return "ex:timers";
		case EExModuleId::AxiomGores: return "ex:axiom_gores";
		case EExModuleId::Count: break;
		}
		return nullptr;
	}

	bool ExModuleIdFromStableId(const char *pStableId, EExModuleId *pOut)
	{
		if(pStableId == nullptr || pOut == nullptr)
			return false;
		for(size_t i = 0; i < ExModuleCount; ++i)
		{
			EExModuleId Id = static_cast<EExModuleId>(i);
			const char *pStable = ExModuleStableId(Id);
			if(pStable != nullptr && str_comp(pStable, pStableId) == 0)
			{
				*pOut = Id;
				return true;
			}
		}
		return false;
	}

	void NormalizeExLayoutColumns(std::vector<SExModuleEntry> &vEntries)
	{
		auto NormalizeColumn = [&](EExModuleColumn Column) {
			std::vector<int> vIndices;
			vIndices.reserve(vEntries.size());
			for(size_t i = 0; i < vEntries.size(); ++i)
			{
				if(vEntries[i].m_Column == Column)
					vIndices.push_back(static_cast<int>(i));
			}
			std::stable_sort(vIndices.begin(), vIndices.end(), [&](int a, int b) {
				if(vEntries[a].m_OrderInColumn != vEntries[b].m_OrderInColumn)
					return vEntries[a].m_OrderInColumn < vEntries[b].m_OrderInColumn;
				return a < b;
			});
			for(size_t i = 0; i < vIndices.size(); ++i)
				vEntries[vIndices[i]].m_OrderInColumn = static_cast<int>(i);
		};
		NormalizeColumn(EExModuleColumn::Left);
		NormalizeColumn(EExModuleColumn::Right);
	}

	bool ParseLegacyExLayout(const char *pConfig, const std::vector<SExModuleEntry> &vDefaults, std::vector<SExModuleEntry> &vOut)
	{
		vOut = vDefaults; // 基准（含全卡，缺失卡兜底）
		if(pConfig == nullptr || pConfig[0] == '\0')
		{
			NormalizeExLayoutColumns(vOut);
			return false; // 空 config：调用方据此走 SmartDefaults 回退
		}

		bool AnyParsed = false;
		std::vector<bool> vSeen(vDefaults.size(), false);
		char aEntry[128];
		const char *pEntry = pConfig;
		while((pEntry = str_next_token(pEntry, ";", aEntry, sizeof(aEntry))) != nullptr)
		{
			if(aEntry[0] == '\0')
				continue;

			char aKey[64];
			char aColumn[16] = "";
			char aOrder[16] = "";
			const char *pField = str_next_token(aEntry, ":", aKey, sizeof(aKey));
			if(aKey[0] == '\0')
				continue;

			int Index = -1;
			for(size_t i = 0; i < vDefaults.size(); ++i)
			{
				if(vDefaults[i].m_pKey != nullptr && str_comp(vDefaults[i].m_pKey, aKey) == 0)
				{
					Index = static_cast<int>(i);
					break;
				}
			}
			if(Index < 0)
				continue; // 未知 key 跳过
			if(vSeen[Index])
				continue; // 重复 key 跳过

			const SExModuleEntry &DefaultEntry = vDefaults[Index];
			EExModuleColumn Column = DefaultEntry.m_Column;
			int Order = DefaultEntry.m_OrderInColumn;
			bool InvalidField = false;

			if(pField != nullptr)
			{
				pField = str_next_token(pField, ":", aColumn, sizeof(aColumn));
				if(aColumn[0] != '\0')
				{
					EExModuleColumn ParsedColumn;
					if(ParseExModuleColumnString(aColumn, &ParsedColumn))
						Column = ParsedColumn;
					else
						InvalidField = true;
				}
			}
			if(pField != nullptr)
			{
				str_next_token(pField, ":", aOrder, sizeof(aOrder));
				if(aOrder[0] != '\0')
				{
					int ParsedOrder = 0;
					if(str_toint(aOrder, &ParsedOrder) && ParsedOrder >= 0)
						Order = ParsedOrder;
					else
						InvalidField = true;
				}
			}
			if(InvalidField)
				continue; // 非法字段跳过整条

			// Full 列保护：默认 Full 的卡强制 Full；非 Full 卡解析成 Full 回退默认列
			if(DefaultEntry.m_Column == EExModuleColumn::Full)
				Column = EExModuleColumn::Full;
			else if(Column == EExModuleColumn::Full)
				Column = DefaultEntry.m_Column;

			vOut[Index].m_Column = Column;
			vOut[Index].m_OrderInColumn = Order;
			vSeen[Index] = true;
			AnyParsed = true;
		}
		NormalizeExLayoutColumns(vOut);
		return AnyParsed;
	}

	void SerializeLegacyExLayout(const std::vector<SExModuleEntry> &vEntries, char *pOut, int OutSize)
	{
		if(pOut == nullptr || OutSize <= 0)
			return;
		pOut[0] = '\0';
		bool First = true;
		for(const SExModuleEntry &Entry : vEntries)
		{
			if(Entry.m_pKey == nullptr)
				continue;
			char aEntry[128];
			str_format(aEntry, sizeof(aEntry), "%s:%s:%d", Entry.m_pKey, ExModuleColumnToString(Entry.m_Column), Entry.m_OrderInColumn);
			if(!First)
				str_append(pOut, ";", OutSize);
			str_append(pOut, aEntry, OutSize);
			First = false;
		}
	}

	bool ParseLegacyExCollapsed(const char *pConfig, std::span<const SExModuleEntry> Entries, std::span<bool> Collapsed)
	{
		std::fill(Collapsed.begin(), Collapsed.end(), false);
		if(pConfig == nullptr || pConfig[0] == '\0')
			return false;

		bool AnyParsed = false;
		char aEntry[128];
		const char *pEntry = pConfig;
		while((pEntry = str_next_token(pEntry, ";", aEntry, sizeof(aEntry))) != nullptr)
		{
			if(aEntry[0] == '\0')
				continue;
			char aKey[64];
			str_next_token(aEntry, ":", aKey, sizeof(aKey));
			if(aKey[0] == '\0')
				continue;
			for(const SExModuleEntry &Entry : Entries)
			{
				const size_t StateIndex = static_cast<size_t>(Entry.m_Id);
				if(Entry.m_pKey != nullptr && StateIndex < Collapsed.size() && str_comp(Entry.m_pKey, aKey) == 0)
				{
					Collapsed[StateIndex] = true;
					AnyParsed = true;
					break;
				}
			}
		}
		return AnyParsed;
	}

	void SerializeLegacyExCollapsed(std::span<const SExModuleEntry> Entries, std::span<const bool> Collapsed, char *pOut, int OutSize)
	{
		if(pOut == nullptr || OutSize <= 0)
			return;
		pOut[0] = '\0';
		bool First = true;
		for(const SExModuleEntry &Entry : Entries)
		{
			const size_t StateIndex = static_cast<size_t>(Entry.m_Id);
			if(StateIndex >= Collapsed.size() || !Collapsed[StateIndex] || Entry.m_pKey == nullptr)
				continue;
			if(!First)
				str_append(pOut, ";", OutSize);
			str_append(pOut, Entry.m_pKey, OutSize);
			First = false;
		}
	}

	namespace
	{
		std::vector<SExModuleEntry> BuildLegacyExDefaultsFromRegistry()
		{
			std::vector<SExModuleEntry> vDefaults;
			vDefaults.reserve(ExModuleCount);
			for(size_t Index = 0; Index < ExModuleCount; ++Index)
			{
				const EExModuleId Id = static_cast<EExModuleId>(Index);
				const char *pStableId = ExModuleStableId(Id);
				// 默认列/序来自注册表的瀑布分配；注册表里没有默认 placement 的条目按左列首行兜底。
				const ex_card_order::SEntry *pPlacement = pStableId != nullptr ? ex_card_registry::FindDefaultPlacement(pStableId) : nullptr;
				if(pStableId == nullptr || pPlacement == nullptr)
					continue;
				vDefaults.push_back({Id, ExModuleColumnFromInt(pPlacement->m_Column), pPlacement->m_OrderInColumn, pStableId + 3});
			}
			return vDefaults;
		}

		bool ApplyLegacyPlacements(ex_card_order::CModel &Model, const std::vector<ex_card_order::SEntry> &vEntries)
		{
			bool Applied = false;
			for(const ex_card_order::SEntry &Entry : vEntries)
			{
				if(Entry.m_pStableId == nullptr || Model.FindByStableId(Entry.m_pStableId) < 0)
					continue;
				Model.Move(Entry.m_pStableId, Entry.m_Column, Entry.m_OrderInColumn);
				Applied = true;
			}
			return Applied;
		}
	}

	bool LoadLegacyExLayoutIntoModel(ex_card_order::CModel &Model, const char *pConfig)
	{
		const std::vector<SExModuleEntry> vDefaults = BuildLegacyExDefaultsFromRegistry();
		std::vector<SExModuleEntry> vParsed;
		if(!ParseLegacyExLayout(pConfig, vDefaults, vParsed))
			return false;

		std::vector<ex_card_order::SEntry> vEntries;
		vEntries.reserve(vParsed.size());
		for(const SExModuleEntry &Entry : vParsed)
		{
			const char *pStableId = ExModuleStableId(Entry.m_Id);
			if(pStableId == nullptr)
				continue;
			vEntries.push_back({pStableId, nullptr, ExModuleColumnToInt(Entry.m_Column), Entry.m_OrderInColumn});
		}
		return ApplyLegacyPlacements(Model, vEntries);
	}

	bool MoveExModuleInModel(ex_card_order::CModel &Model, EExModuleId Id, EExModuleColumn TargetColumn, int TargetOrder)
	{
		const char *pStableId = ExModuleStableId(Id);
		// 默认全宽卡（瀑布里的独占一行）不能被拖进左右列。
		const ex_card_order::SEntry *pPlacement = pStableId != nullptr ? ex_card_registry::FindDefaultPlacement(pStableId) : nullptr;
		if(pPlacement == nullptr || Model.FindByStableId(pStableId) < 0 || pPlacement->m_Column == 0 || TargetColumn == EExModuleColumn::Full)
			return false;
		Model.Move(pStableId, ExModuleColumnToInt(TargetColumn), TargetOrder);
		return true;
	}

	bool MoveExModuleToTabInModel(ex_card_order::CModel &Model, EExModuleId Id, const char *pTargetTab, EExModuleColumn TargetColumn, int TargetOrder)
	{
		const char *pStableId = ExModuleStableId(Id);
		const ex_card_order::SEntry *pPlacement = pStableId != nullptr ? ex_card_registry::FindDefaultPlacement(pStableId) : nullptr;
		if(pPlacement == nullptr || pTargetTab == nullptr || pTargetTab[0] == '\0' || Model.FindByStableId(pStableId) < 0 || pPlacement->m_Column == 0 || TargetColumn == EExModuleColumn::Full)
			return false;
		Model.MoveToTab(pStableId, pTargetTab, ExModuleColumnToInt(TargetColumn), TargetOrder);
		return true;
	}

	bool SerializeLegacyExLayoutFromModel(const ex_card_order::CModel &Model, char *pOut, int OutSize)
	{
		if(pOut == nullptr || OutSize <= 0)
			return false;
		pOut[0] = '\0';
		bool First = true;
		for(int Index = 0; Index < Model.Count(); ++Index)
		{
			const ex_card_order::SEntry &Entry = Model.Entry(Index);
			EExModuleId Id;
			if(!ExModuleIdFromStableId(Entry.m_pStableId, &Id))
				continue;
			char aEntry[128];
			str_format(aEntry, sizeof(aEntry), "%s:%s:%d", Entry.m_pStableId + 3, ExModuleColumnToString(ExModuleColumnFromInt(Entry.m_Column)), Entry.m_OrderInColumn);
			const int Needed = str_length(pOut) + str_length(aEntry) + (First ? 0 : 1);
			if(Needed >= OutSize)
				return false;
			if(!First)
				str_append(pOut, ";", OutSize);
			str_append(pOut, aEntry, OutSize);
			First = false;
		}
		return true;
	}

	ex_card_order::CModel &ExModuleLayoutModel()
	{
		static ex_card_order::CModel s_ExLayoutModel;
		return s_ExLayoutModel;
	}

	void LoadExLayoutIntoModel(const char *pConfig, const std::vector<SExModuleEntry> &vDefaults)
	{
		ex_card_order::CModel &Model = ExModuleLayoutModel();
		std::vector<SExModuleEntry> vParsed;
		ParseLegacyExLayout(pConfig, vDefaults, vParsed);
		std::vector<ex_card_order::SEntry> vModelEntries;
		vModelEntries.reserve(vParsed.size());
		for(const SExModuleEntry &E : vParsed)
		{
			const char *pStable = ExModuleStableId(E.m_Id);
			if(pStable == nullptr)
				continue;
			// tab 从注册表查（全局卡全集的默认 tab；栖梦模块在注册表都有对应 ex: 条目）
			const char *pTab = nullptr;
			const ex_card_registry::SCardDefault *pReg = ex_card_registry::FindByStableId(pStable);
			if(pReg != nullptr)
				pTab = pReg->m_pDefaultTab;
			vModelEntries.push_back({pStable, pTab, ExModuleColumnToInt(E.m_Column), E.m_OrderInColumn});
		}
		Model.SetEntries(vModelEntries);
		Model.ClearDirty(); // 加载完成，清除 dirty（后续 Move 才置 dirty 触发序列化）
	}

	bool LoadExLayoutModelFromGlobalOrder(const char *pConfig, const std::vector<SExModuleEntry> &vDefaults)
	{
		if(pConfig == nullptr || pConfig[0] == '\0')
			return false;

		std::vector<ex_card_order::SEntry> vDefaultEntries;
		vDefaultEntries.reserve(vDefaults.size());
		for(const SExModuleEntry &E : vDefaults)
		{
			const char *pStable = ExModuleStableId(E.m_Id);
			if(pStable == nullptr)
				continue;
			const char *pTab = nullptr;
			const ex_card_registry::SCardDefault *pReg = ex_card_registry::FindByStableId(pStable);
			if(pReg != nullptr)
				pTab = pReg->m_pDefaultTab;
			vDefaultEntries.push_back({pStable, pTab, ExModuleColumnToInt(E.m_Column), E.m_OrderInColumn});
		}

		ex_card_order::CModel &Model = ExModuleLayoutModel();
		return Model.LoadMerged(pConfig, vDefaultEntries);
	}

	std::vector<SExModuleEntry> SyncModelToLegacyLayout()
	{
		ex_card_order::CModel &Model = ExModuleLayoutModel();
		std::vector<SExModuleEntry> vEntries;
		vEntries.reserve(Model.Count());
		for(int i = 0; i < Model.Count(); ++i)
		{
			const ex_card_order::SEntry &E = Model.Entry(i);
			EExModuleId Id;
			if(!ExModuleIdFromStableId(E.m_pStableId, &Id))
				continue;
			// stableId "ex:<key>" 去 "ex:" 前缀 = 持久化 key（与 s_aExModuleDefaults.m_pKey 一致）
			const char *pKey = E.m_pStableId + 3;
			vEntries.push_back({Id, ExModuleColumnFromInt(E.m_Column), E.m_OrderInColumn, pKey});
		}
		return vEntries;
	}

	void SerializeExLayoutFromModel(char *pOut, int OutSize)
	{
		SerializeLegacyExLayoutFromModel(ExModuleLayoutModel(), pOut, OutSize);
	}

	bool ParseLegacyTClientLayoutEntries(const char *pConfig, std::vector<ex_card_order::SEntry> &vOut)
	{
		vOut.clear();
		if(pConfig == nullptr || pConfig[0] == '\0')
			return false;

		const char *pEntry = pConfig;
		char aToken[128];
		while((pEntry = str_next_token(pEntry, ";", aToken, sizeof(aToken))) != nullptr)
		{
			if(aToken[0] == '\0')
				continue;

			char aId[80];
			char aColumn[16];
			char aOrder[16];
			const char *pLastColon = nullptr;
			for(const char *pIt = aToken; *pIt != '\0'; ++pIt)
			{
				if(*pIt == ':')
					pLastColon = pIt;
			}
			if(pLastColon == nullptr)
				continue;
			const char *pSecondLastColon = nullptr;
			for(const char *pIt = aToken; pIt < pLastColon; ++pIt)
			{
				if(*pIt == ':')
					pSecondLastColon = pIt;
			}
			if(pSecondLastColon == nullptr)
				continue;
			const int IdLen = (int)(pSecondLastColon - aToken);
			const int ColumnLen = (int)(pLastColon - pSecondLastColon - 1);
			if(IdLen <= 0 || IdLen >= (int)sizeof(aId) || ColumnLen <= 0 || ColumnLen >= (int)sizeof(aColumn))
				continue;
			str_copy(aId, aToken, IdLen + 1);
			str_copy(aColumn, pSecondLastColon + 1, ColumnLen + 1);
			str_copy(aOrder, pLastColon + 1, sizeof(aOrder));

			int LegacyColumn = 0;
			if(!str_toint(aColumn, &LegacyColumn))
				continue;
			int Order = 0;
			if(!str_toint(aOrder, &Order) || Order < 0)
				continue;
			int Column = -1;
			if(LegacyColumn == 0)
				Column = 1;
			else if(LegacyColumn == 1)
				Column = 2;
			else
				continue;

			const ex_card_registry::SCardDefault *pDefault = str_startswith(aId, "tclient:") != nullptr ? ex_card_registry::FindByStableId(aId) : nullptr;
			if(pDefault == nullptr)
				continue;
			vOut.push_back({pDefault->m_pStableId, pDefault->m_pDefaultTab, Column, Order});
		}
		return !vOut.empty();
	}

	bool LoadLegacyTClientLayoutIntoModel(ex_card_order::CModel &Model, const char *pConfig)
	{
		std::vector<ex_card_order::SEntry> vEntries;
		return ParseLegacyTClientLayoutEntries(pConfig, vEntries) && ApplyLegacyPlacements(Model, vEntries);
	}

	bool SerializeMergedGlobalCardOrderFromExModel(const char *pExistingGlobalOrder, char *pOut, int OutSize)
	{
		if(pOut == nullptr || OutSize <= 0)
			return false;
		pOut[0] = '\0';

		auto AppendToken = [&](const char *pToken, bool *pFirst) {
			if(pToken == nullptr || pFirst == nullptr)
				return false;
			const int Needed = str_length(pOut) + str_length(pToken) + (*pFirst ? 0 : 1);
			if(Needed >= OutSize)
				return false;
			if(!*pFirst)
				str_append(pOut, ";", OutSize);
			str_append(pOut, pToken, OutSize);
			*pFirst = false;
			return true;
		};

		ex_card_order::CModel &Model = ExModuleLayoutModel();
		bool First = true;
		if(pExistingGlobalOrder != nullptr && pExistingGlobalOrder[0] != '\0')
		{
			char aToken[160];
			const char *pEntry = pExistingGlobalOrder;
			while((pEntry = str_next_token(pEntry, ";", aToken, sizeof(aToken))) != nullptr)
			{
				if(aToken[0] == '\0')
					continue;
				if(str_startswith(aToken, "ex:") != nullptr)
				{
					char aStableId[128];
					str_next_token(aToken, "|", aStableId, sizeof(aStableId));
					if(Model.FindByStableId(aStableId) >= 0)
						continue; // Ex 子模型里的卡由后续 Model.Serialize 全量重写
					if(ex_card_registry::FindByStableId(aStableId) == nullptr)
						continue; // 注册表外旧残留不再带回全局配置
				}
				if(!AppendToken(aToken, &First))
					return false;
			}
		}

		char aExEntries[4096];
		if(!Model.Serialize(aExEntries, sizeof(aExEntries)))
			return false;
		char aToken[160];
		const char *pEntry = aExEntries;
		while((pEntry = str_next_token(pEntry, ";", aToken, sizeof(aToken))) != nullptr)
		{
			if(aToken[0] == '\0')
				continue;
			if(!AppendToken(aToken, &First))
				return false;
		}
		if(pOut[0] != '\0')
		{
			if(str_length(pOut) + 1 >= OutSize)
				return false;
			str_append(pOut, ";", OutSize);
		}
		return true;
	}

	bool MigrateExLayoutToGlobalCardOrder(const std::vector<SExModuleEntry> &vDefaults)
	{
		if(g_Config.m_ExCardOrderMigrated != 0)
			return false;
		if(g_Config.m_ExGlobalCardOrder[0] != '\0')
		{
			g_Config.m_ExCardOrderMigrated = 1;
			return false;
		}

		LoadExLayoutIntoModel(g_Config.m_ExSidebarCardOrder, vDefaults);
		ex_card_order::CModel DefaultGlobalModel;
		DefaultGlobalModel.SetEntries(ex_card_registry::BuildDefaultEntries());
		DefaultGlobalModel.ClearDirty();
		char aDefaultGlobalOrder[sizeof(g_Config.m_ExGlobalCardOrder)];
		if(!DefaultGlobalModel.Serialize(aDefaultGlobalOrder, sizeof(aDefaultGlobalOrder)))
			return false;
		char aMigratedGlobalOrder[sizeof(g_Config.m_ExGlobalCardOrder)];
		if(!SerializeMergedGlobalCardOrderFromExModel(aDefaultGlobalOrder, aMigratedGlobalOrder, sizeof(aMigratedGlobalOrder)))
			return false;
		std::vector<ex_card_order::SEntry> vLegacyTClientEntries;
		if(ParseLegacyTClientLayoutEntries(g_Config.m_ExSettingsCardOrder, vLegacyTClientEntries))
		{
			char aTClientMigratedOrder[sizeof(g_Config.m_ExGlobalCardOrder)];
			if(!ex_card_order::SerializeMergedReplacingPrefix(aMigratedGlobalOrder, "tclient:", vLegacyTClientEntries, aTClientMigratedOrder, sizeof(aTClientMigratedOrder)))
				return false;
			str_copy(aMigratedGlobalOrder, aTClientMigratedOrder, sizeof(aMigratedGlobalOrder));
		}
		str_copy(g_Config.m_ExGlobalCardOrder, aMigratedGlobalOrder, sizeof(g_Config.m_ExGlobalCardOrder));
		g_Config.m_ExCardOrderMigrated = 1;
		return g_Config.m_ExGlobalCardOrder[0] != '\0';
	}

	bool MoveExModuleInModel(EExModuleId Id, EExModuleColumn TargetColumn, int TargetOrder)
	{
		return MoveExModuleInModel(ExModuleLayoutModel(), Id, TargetColumn, TargetOrder);
	}

	bool MoveExModuleToTabInModel(EExModuleId Id, const char *pTargetTab, EExModuleColumn TargetColumn, int TargetOrder)
	{
		return MoveExModuleToTabInModel(ExModuleLayoutModel(), Id, pTargetTab, TargetColumn, TargetOrder);
	}

	bool IsExLayoutModelDirty() { return ExModuleLayoutModel().IsDirty(); }
	void ClearExLayoutModelDirty() { ExModuleLayoutModel().ClearDirty(); }
} // namespace ex_module
