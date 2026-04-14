#ifndef GAME_CLIENT_COMPONENTS_TAS_TYPES_H
#define GAME_CLIENT_COMPONENTS_TAS_TYPES_H

#include <base/vmath.h>
#include <game/gamecore.h>

#include <array>
#include <vector>

/**
 * @file types.h
 * @brief Базовые типы TAS модуля
 * 
 * Чёткое разделение: Action (атомарное действие на тик), 
 * Macro (последовательность действий), State (полное состояние).
 */

namespace tas
{

// ============================================================================
// Action - атомарное действие на один тик
// ============================================================================

struct CAction
{
	int m_Direction = 0;        // -1 = left, 0 = none, 1 = right
	bool m_Jump = false;
	bool m_Hook = false;
	bool m_Fire = false;
	int m_WantedWeapon = 0;
	float m_TargetAngle = 0.0f;

	CAction() = default;

	bool operator==(const CAction &Other) const
	{
		return m_Direction == Other.m_Direction &&
		       m_Jump == Other.m_Jump &&
		       m_Hook == Other.m_Hook &&
		       m_Fire == Other.m_Fire &&
		       m_WantedWeapon == Other.m_WantedWeapon &&
		       m_TargetAngle == Other.m_TargetAngle;
	}

	bool operator!=(const CAction &Other) const { return !(*this == Other); }
};

// ============================================================================
// SwitchState - состояние переключателя
// ============================================================================

struct CSwitchState
{
	int m_Number = 0;
	bool m_Active = false;

	CSwitchState() = default;
	CSwitchState(int Number, bool Active) : m_Number(Number), m_Active(Active) {}

	bool operator==(const CSwitchState &Other) const
	{
		return m_Number == Other.m_Number && m_Active == Other.m_Active;
	}

	bool operator<(const CSwitchState &Other) const
	{
		return m_Number < Other.m_Number;
	}
};

// ============================================================================
// Projectile - снаряд для симуляции
// ============================================================================

struct CProjectile
{
	vec2 m_Pos = vec2(0.0f, 0.0f);
	vec2 m_StartPos = vec2(0.0f, 0.0f);
	vec2 m_Direction = vec2(0.0f, 0.0f);
	int m_Type = 0;
	int m_LifeSpan = 0;
	int m_StartTick = 0;
	bool m_Explosive = false;
	float m_Curvature = 0.0f;
	float m_Speed = 0.0f;
	int m_BouncesLeft = 0;

	CProjectile() = default;

	bool operator==(const CProjectile &Other) const
	{
		return m_Pos == Other.m_Pos &&
		       m_StartPos == Other.m_StartPos &&
		       m_Direction == Other.m_Direction &&
		       m_Type == Other.m_Type &&
		       m_LifeSpan == Other.m_LifeSpan &&
		       m_StartTick == Other.m_StartTick &&
		       m_Explosive == Other.m_Explosive &&
		       m_Curvature == Other.m_Curvature &&
		       m_Speed == Other.m_Speed &&
		       m_BouncesLeft == Other.m_BouncesLeft;
	}
};

// ============================================================================
// State - полное состояние персонажа
// ============================================================================

struct CState
{
	// --- Позиция и скорость ---
	vec2 m_Pos = vec2(0.0f, 0.0f);
	vec2 m_Vel = vec2(0.0f, 0.0f);

	// --- Hook ---
	vec2 m_HookPos = vec2(0.0f, 0.0f);
	vec2 m_HookDir = vec2(0.0f, 0.0f);
	vec2 m_HookTeleBase = vec2(0.0f, 0.0f);
	int m_HookTick = 0;
	int m_HookState = HOOK_IDLE;
	bool m_NewHook = false;

	// --- Jump ---
	int m_Jumped = 0;
	int m_JumpedTotal = 0;
	int m_Jumps = 2;

	// --- Направление и угол ---
	int m_Direction = 0;
	int m_Angle = 0;

	// --- Оружие ---
	int m_ActiveWeapon = 0;
	bool m_aWeapons[NUM_WEAPONS] = {false};
	int m_aReloadTimer[NUM_WEAPONS] = {0};
	int m_AttackTick = 0;

	// --- Способности ---
	bool m_Jetpack = false;
	bool m_CollisionDisabled = false;
	bool m_EndlessHook = false;
	bool m_EndlessJump = false;
	bool m_HookHitDisabled = false;
	bool m_Super = false;
	bool m_Solo = false;

	// --- Состояния заморозки ---
	bool m_DeepFrozen = false;
	bool m_LiveFrozen = false;
	bool m_IsInFreeze = false;
	int m_FreezeTime = 0;

	// --- Общее ---
	bool m_Grounded = false;
	bool m_Alive = true;
	int m_TuneZone = 0;

	// --- Динамические объекты ---
	std::vector<CProjectile> m_vProjectiles;
	std::vector<CSwitchState> m_vSwitchStates;

	CState()
	{
		// По умолчанию: hammer и gun доступны
		m_aWeapons[WEAPON_HAMMER] = true;
		m_aWeapons[WEAPON_GUN] = true;
	}

	/// Инициализация из CCharacterCore
	void FromCore(const CCharacterCore &Core)
	{
		m_Pos = Core.m_Pos;
		m_Vel = Core.m_Vel;
		m_HookPos = Core.m_HookPos;
		m_HookDir = Core.m_HookDir;
		m_HookTeleBase = Core.m_HookTeleBase;
		m_HookTick = Core.m_HookTick;
		m_HookState = Core.m_HookState;
		m_NewHook = Core.m_NewHook;
		m_Jumped = Core.m_Jumped;
		m_JumpedTotal = Core.m_JumpedTotal;
		m_Jumps = Core.m_Jumps;
		m_Direction = Core.m_Direction;
		m_Angle = Core.m_Angle;
		m_ActiveWeapon = Core.m_ActiveWeapon;
		for(int i = 0; i < NUM_WEAPONS; i++)
			m_aWeapons[i] = Core.m_aWeapons[i].m_Got;
		m_Jetpack = Core.m_Jetpack;
		m_CollisionDisabled = Core.m_CollisionDisabled;
		m_EndlessHook = Core.m_EndlessHook;
		m_EndlessJump = Core.m_EndlessJump;
		m_HookHitDisabled = Core.m_HookHitDisabled;
		m_Super = Core.m_Super;
		m_Solo = Core.m_Solo;
		m_DeepFrozen = Core.m_DeepFrozen;
		m_LiveFrozen = Core.m_LiveFrozen;
		m_IsInFreeze = Core.m_IsInFreeze;
	}

	/// Конвертация в CCharacterCore
	void ToCore(CCharacterCore &Core) const
	{
		Core.m_Pos = m_Pos;
		Core.m_Vel = m_Vel;
		Core.m_HookPos = m_HookPos;
		Core.m_HookDir = m_HookDir;
		Core.m_HookTeleBase = m_HookTeleBase;
		Core.m_HookTick = m_HookTick;
		Core.m_HookState = m_HookState;
		Core.m_NewHook = m_NewHook;
		Core.m_Jumped = m_Jumped;
		Core.m_JumpedTotal = m_JumpedTotal;
		Core.m_Jumps = m_Jumps;
		Core.m_Direction = m_Direction;
		Core.m_Angle = m_Angle;
		Core.m_ActiveWeapon = m_ActiveWeapon;
		for(int i = 0; i < NUM_WEAPONS; i++)
			Core.m_aWeapons[i].m_Got = m_aWeapons[i];
		Core.m_Jetpack = m_Jetpack;
		Core.m_CollisionDisabled = m_CollisionDisabled;
		Core.m_EndlessHook = m_EndlessHook;
		Core.m_EndlessJump = m_EndlessJump;
		Core.m_HookHitDisabled = m_HookHitDisabled;
		Core.m_Super = m_Super;
		Core.m_Solo = m_Solo;
		Core.m_DeepFrozen = m_DeepFrozen;
		Core.m_LiveFrozen = m_LiveFrozen;
		Core.m_IsInFreeze = m_IsInFreeze;
	}

	bool operator==(const CState &Other) const
	{
		// Быстрая проверка основных полей
		if(m_Pos != Other.m_Pos || m_Vel != Other.m_Vel ||
		   m_HookPos != Other.m_HookPos || m_HookDir != Other.m_HookDir ||
		   m_HookTeleBase != Other.m_HookTeleBase ||
		   m_HookTick != Other.m_HookTick || m_HookState != Other.m_HookState ||
		   m_NewHook != Other.m_NewHook ||
		   m_Jumped != Other.m_Jumped || m_JumpedTotal != Other.m_JumpedTotal ||
		   m_Jumps != Other.m_Jumps ||
		   m_Direction != Other.m_Direction || m_Angle != Other.m_Angle ||
		   m_ActiveWeapon != Other.m_ActiveWeapon || m_AttackTick != Other.m_AttackTick)
			return false;

		for(int i = 0; i < NUM_WEAPONS; i++)
		{
			if(m_aWeapons[i] != Other.m_aWeapons[i] ||
			   m_aReloadTimer[i] != Other.m_aReloadTimer[i])
				return false;
		}

		if(m_Jetpack != Other.m_Jetpack || m_CollisionDisabled != Other.m_CollisionDisabled ||
		   m_EndlessHook != Other.m_EndlessHook || m_EndlessJump != Other.m_EndlessJump ||
		   m_HookHitDisabled != Other.m_HookHitDisabled || m_Super != Other.m_Super ||
		   m_Solo != Other.m_Solo ||
		   m_DeepFrozen != Other.m_DeepFrozen || m_LiveFrozen != Other.m_LiveFrozen ||
		   m_IsInFreeze != Other.m_IsInFreeze || m_FreezeTime != Other.m_FreezeTime ||
		   m_Grounded != Other.m_Grounded || m_Alive != Other.m_Alive ||
		   m_TuneZone != Other.m_TuneZone)
			return false;

		if(m_vProjectiles.size() != Other.m_vProjectiles.size())
			return false;
		for(size_t i = 0; i < m_vProjectiles.size(); i++)
		{
			if(!(m_vProjectiles[i] == Other.m_vProjectiles[i]))
				return false;
		}

		return m_vSwitchStates == Other.m_vSwitchStates;
	}

	bool operator!=(const CState &Other) const { return !(*this == Other); }
};

// ============================================================================
// MacroAction - макро-действие (последовательность на несколько тиков)
// ============================================================================

struct CMacroAction
{
	int m_Ticks = 0;
	int m_DirectionA = 0;
	int m_DirectionB = 0;
	int m_SwitchTick = -1;
	int m_JumpTick = -1;
	int m_HookStartTick = -1;
	int m_HookStopTick = -1;
	float m_AngleA = 0.0f;
	float m_AngleB = 0.0f;
	int m_AngleSwitchTick = -1;
	bool m_Fire = false;
	int m_FireStartTick = -1;
	int m_FireStopTick = -1;
	int m_WantedWeapon = 0;

	CMacroAction() = default;

	bool operator==(const CMacroAction &Other) const
	{
		return m_Ticks == Other.m_Ticks &&
		       m_DirectionA == Other.m_DirectionA &&
		       m_DirectionB == Other.m_DirectionB &&
		       m_SwitchTick == Other.m_SwitchTick &&
		       m_JumpTick == Other.m_JumpTick &&
		       m_HookStartTick == Other.m_HookStartTick &&
		       m_HookStopTick == Other.m_HookStopTick &&
		       m_AngleA == Other.m_AngleA &&
		       m_AngleB == Other.m_AngleB &&
		       m_AngleSwitchTick == Other.m_AngleSwitchTick &&
		       m_Fire == Other.m_Fire &&
		       m_FireStartTick == Other.m_FireStartTick &&
		       m_FireStopTick == Other.m_FireStopTick &&
		       m_WantedWeapon == Other.m_WantedWeapon;
	}
};

// ============================================================================
// EpisodeStep - шаг эпизода для обучения
// ============================================================================

struct CEpisodeStep
{
	CState m_State;
	CMacroAction m_Macro;
	vec2 m_Goal = vec2(0.0f, 0.0f);
	CState m_NextState;
	float m_Reward = 0.0f;
	bool m_Done = false;
	bool m_Success = false;
	int m_TicksUsed = 0;
	std::vector<CAction> m_vActions;
	std::vector<CState> m_vStates;

	CEpisodeStep() = default;
};

// ============================================================================
// EpisodeResult - результат эпизода
// ============================================================================

struct CEpisodeResult
{
	CState m_StartState;
	CState m_EndState;
	vec2 m_Goal = vec2(0.0f, 0.0f);
	float m_TotalReward = 0.0f;
	int m_DecisionSteps = 0;
	int m_TotalTicks = 0;
	bool m_Success = false;
	bool m_Dead = false;
	std::vector<CEpisodeStep> m_vSteps;

	CEpisodeResult() = default;
};

// ============================================================================
// SearchResult - результат поиска пути
// ============================================================================

struct CSearchResult
{
	bool m_Success = false;
	std::vector<CAction> m_vActions;
	std::vector<CState> m_vStates;
	int m_PlanningMs = 0;
	float m_Score = 0.0f;
	char m_aReason[128] = {0};

	/// Флаги диагностики
	bool m_SelectedFreeze = false;
	bool m_SelectedDeath = false;
	int m_SafeCandidates = 0;
	int m_HazardousCandidates = 0;
};

} // namespace tas

#endif // GAME_CLIENT_COMPONENTS_TAS_TYPES_H
