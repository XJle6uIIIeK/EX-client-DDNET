#ifndef GAME_CLIENT_EXUI_EXMODULETYPES_H
#define GAME_CLIENT_EXUI_EXMODULETYPES_H

#include <cstddef>

// 栖梦侧栏模块的类型定义。
// 从 RenderSettingsExClient 函数体提取到公共头，供 ExModuleLayoutAdapter 适配层与渲染层共享。
// 注：ExModuleIdName（id→UI 名，如 QiaFen→keyword_reply）与 s_aExModuleDefaults.m_pKey（持久化 key，如 qiafen）
// 是数据/lambda，留 menus_exclient.cpp；本头只含类型与计数。
namespace ex_module
{
	enum class EExModuleId
	{
		Info,
		ChatBubble,
		GoresActor,
		Gores,
		SoloSplit,
		FocusMode,
		KeyBinds,
		MiniFeatures,
		SkinTransition,
		SkinAppearance,
		CameraView,
		DummyMiniView,
		Coords,
		Streamer,
		FriendNotify,
		BlockWords,
		Translate,
		TranslateUi,
		QiaFen,
		PieMenu,
		EntityOverlay,
		Laser,
		PlayerStats,
		HJAssist,
		InputOverlay,
		HudNotifications,
		DynamicIsland,
		SystemMediaControls,
		Lyrics,
		WeaponAnimation,
		RetiredBindStatus,
		// 本地差异：远程把 Emoticons / MapUpload 插在枚举中段；本地扩展项追加到末尾，
		// 本地改为**追加到末尾**——严格增量，不重编号任何既有 ID，避免顺序迁移与任何
		// 以 (int)Id 为下标的既有表被整体位移。持久化走 m_pKey 字符串，与枚举序无关。
		Emoticons,
		Steam,
		WaterHammerHighlight,
		BetterScoreboard,
		Ime,
		AppearancePreset,
		// 卡片已移除；保留枚举避免重编号后续模块，旧布局解析仍可识别并跳过。
		Tooltip,
		Console,
		SpectatorMode,
		ChatCompletion,
		Timers,
		// Axiom（Gores）服务器辅助卡：从 Gores 模式拆出移动水/方块、自动登录与官网入口。
		AxiomGores,
		Synchronization,
		VoiceChat,
		Count,
	};

	enum class EExModuleColumn
	{
		Full,
		Left,
		Right,
	};

	struct SExModuleEntry
	{
		EExModuleId m_Id;
		EExModuleColumn m_Column;
		int m_OrderInColumn;
		const char *m_pKey;
	};

	constexpr size_t ExModuleCount = static_cast<size_t>(EExModuleId::Count);
} // namespace ex_module

#endif // GAME_CLIENT_EXUI_EXMODULETYPES_H
