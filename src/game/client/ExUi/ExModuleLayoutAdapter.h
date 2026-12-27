#ifndef GAME_CLIENT_EXUI_EXMODULELAYOUTADAPTER_H
#define GAME_CLIENT_EXUI_EXMODULELAYOUTADAPTER_H

#include <game/client/ExUi/ExCardOrderModel.h>
#include <game/client/ExUi/ExCardRegistry.h>
#include <game/client/ExUi/ExModuleTypes.h>

#include <span>
#include <vector>

namespace ex_module
{
	// 列编码 Full=0/Left=1/Right=2（与栖梦 ParseExModuleColumn 整数分支一致）。
	int ExModuleColumnToInt(EExModuleColumn Column);
	EExModuleColumn ExModuleColumnFromInt(int Column);
	const char *ExModuleColumnToString(EExModuleColumn Column); // "full"/"left"/"right"
	// 等价栖梦 ParseExModuleColumn：str_comp_nocase 命中 full/left/right，否则 str_toint 解析 0/1/2。
	bool ParseExModuleColumnString(const char *pStr, EExModuleColumn *pOut);

	// EExModuleId ↔ stableId（"ex:"+持久化 key）。
	// QiaFen 以持久化 key qiafen 为权威（非 UI 名 keyword_reply），与 s_aExModuleDefaults.m_pKey 一致。
	const char *ExModuleStableId(EExModuleId Id);
	bool ExModuleIdFromStableId(const char *pStableId, EExModuleId *pOut); // 未命中返回 false

	// 栖梦布局解析/序列化（复用栖梦 ParseExModuleLayout 算法：defaults 基准 + Full 保护 + 容错 + Normalize）。
	// vDefaults 提供合法 key 白名单 + 默认 placement（Full 保护基准）；vOut 初始化为 vDefaults 副本后用解析值覆盖。
	// 返回是否至少解析到一条（false=空 config 或全未知 key）；SmartDefaults 均衡由调用方负责（栖梦 SyncExModuleLayout 的事）。
	bool ParseLegacyExLayout(const char *pConfig, const std::vector<SExModuleEntry> &vDefaults, std::vector<SExModuleEntry> &vOut);
	void SerializeLegacyExLayout(const std::vector<SExModuleEntry> &vEntries, char *pOut, int OutSize);
	void NormalizeExLayoutColumns(std::vector<SExModuleEntry> &vEntries);

	// 栖梦折叠状态兼容历史 key[:...];key 格式，写回时仅保留已注册 key 并规范化为 key;key。
	// pCollapsed 按 EExModuleId 索引，Entries 可维持旧 defaults 顺序；未知和重复条目均忽略。
	bool ParseLegacyExCollapsed(const char *pConfig, std::span<const SExModuleEntry> Entries, std::span<bool> Collapsed);
	void SerializeLegacyExCollapsed(std::span<const SExModuleEntry> Entries, std::span<const bool> Collapsed, char *pOut, int OutSize);

	// === CModel 接入（Step 2）：栖梦布局由 ex_card_order::CModel 持有，IsDirty 触发序列化 ===
	// 栖梦布局的 CModel 单例（B1 Task 5 的布局权威，替代 s_aExModuleLayout 的序列化职责）。
	ex_card_order::CModel &ExModuleLayoutModel();
	// 调用方拥有的全局模型导入入口：只覆盖 ex:* 或 tclient:* 的 legacy placement，不创建平行 model。
	bool LoadLegacyExLayoutIntoModel(ex_card_order::CModel &Model, const char *pConfig);
	bool LoadLegacyTClientLayoutIntoModel(ex_card_order::CModel &Model, const char *pConfig);
	bool MoveExModuleInModel(ex_card_order::CModel &Model, EExModuleId Id, EExModuleColumn TargetColumn, int TargetOrder);
	bool MoveExModuleToTabInModel(ex_card_order::CModel &Model, EExModuleId Id, const char *pTargetTab, EExModuleColumn TargetColumn, int TargetOrder);
	bool SerializeLegacyExLayoutFromModel(const ex_card_order::CModel &Model, char *pOut, int OutSize);
	// 栖梦 config → 过渡 singleton CModel：P6 前旧 renderer 保留该 wrapper。
	void LoadExLayoutIntoModel(const char *pConfig, const std::vector<SExModuleEntry> &vDefaults);
	bool LoadExLayoutModelFromGlobalOrder(const char *pConfig, const std::vector<SExModuleEntry> &vDefaults);
	// CModel → SExModuleEntry[]（按 stableId 反查 EExModuleId，column int→枚举，key=stableId 去 "ex:" 前缀 = 持久化 key）。
	// 供 Step 4 的 RefreshExModuleLayoutFromModel（写 s_aExModuleLayout）+ SerializeExLayoutFromModel 复用。
	std::vector<SExModuleEntry> SyncModelToLegacyLayout();
	// CModel → 栖梦 config：CModel entries 转 SExModuleEntry（key 用 stableId 去 "ex:" 前缀 = 持久化 key），SerializeLegacyExLayout 输出。
	void SerializeExLayoutFromModel(char *pOut, int OutSize);
	// CModel → 全局 config：用当前 Ex 子模型更新 ex:* 条目，同时保留已有 tclient:/deck: 等非 Ex 条目。
	bool SerializeMergedGlobalCardOrderFromExModel(const char *pExistingGlobalOrder, char *pOut, int OutSize);
	// 清除旧禅模式布局配置，仅移除对应条目，不重排其他卡片。
	void RemoveLegacyZenModeLayoutConfig();
	bool MigrateExLayoutToGlobalCardOrder(const std::vector<SExModuleEntry> &vDefaults);
	// 过渡 singleton wrapper：P6 前旧 renderer 使用；新路径必须传入调用方拥有的 model。
	bool MoveExModuleInModel(EExModuleId Id, EExModuleColumn TargetColumn, int TargetOrder);
	bool MoveExModuleToTabInModel(EExModuleId Id, const char *pTargetTab, EExModuleColumn TargetColumn, int TargetOrder);
	bool IsExLayoutModelDirty();
	void ClearExLayoutModelDirty();
} // namespace ex_module

#endif // GAME_CLIENT_EXUI_EXMODULELAYOUTADAPTER_H
