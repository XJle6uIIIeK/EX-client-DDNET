#ifndef GAME_MAP_EX_OUTLINE_PALETTE_H
#define GAME_MAP_EX_OUTLINE_PALETTE_H

#include <engine/shared/config.h>

#include <game/map/ex_outline_gradient.h>

namespace ex_outline
{
	enum class EType
	{
		SOLID,
		NOHOOK,
		FREEZE,
		DEEP_FREEZE,
		UNFREEZE,
		DEEP_UNFREEZE,
		KILL,
		TELE,
		COUNT,
	};

	struct SPaletteConfig
	{
		int &m_Count;
		std::array<unsigned *, MAX_COLORS> m_apColors;

		int Count() const { return std::clamp(m_Count, 1, MAX_COLORS); }
	};

	inline SPaletteConfig PaletteConfig(EType Type)
	{
		switch(Type)
		{
		case EType::SOLID: return {g_Config.m_ExOutlineColorCountSolid, {&g_Config.m_ExOutlineColorSolid, &g_Config.m_ExOutlineColorSolid2, &g_Config.m_ExOutlineColorSolid3, &g_Config.m_ExOutlineColorSolid4, &g_Config.m_ExOutlineColorSolid5}};
		case EType::NOHOOK: return {g_Config.m_ExOutlineColorCountNoHook, {&g_Config.m_ExOutlineColorNoHook, &g_Config.m_ExOutlineColorNoHook2, &g_Config.m_ExOutlineColorNoHook3, &g_Config.m_ExOutlineColorNoHook4, &g_Config.m_ExOutlineColorNoHook5}};
		case EType::FREEZE: return {g_Config.m_ExOutlineColorCountFreeze, {&g_Config.m_ExOutlineColorFreeze, &g_Config.m_ExOutlineColorFreeze2, &g_Config.m_ExOutlineColorFreeze3, &g_Config.m_ExOutlineColorFreeze4, &g_Config.m_ExOutlineColorFreeze5}};
		case EType::DEEP_FREEZE: return {g_Config.m_ExOutlineColorCountDeepFreeze, {&g_Config.m_ExOutlineColorDeepFreeze, &g_Config.m_ExOutlineColorDeepFreeze2, &g_Config.m_ExOutlineColorDeepFreeze3, &g_Config.m_ExOutlineColorDeepFreeze4, &g_Config.m_ExOutlineColorDeepFreeze5}};
		case EType::UNFREEZE: return {g_Config.m_ExOutlineColorCountUnfreeze, {&g_Config.m_ExOutlineColorUnfreeze, &g_Config.m_ExOutlineColorUnfreeze2, &g_Config.m_ExOutlineColorUnfreeze3, &g_Config.m_ExOutlineColorUnfreeze4, &g_Config.m_ExOutlineColorUnfreeze5}};
		case EType::DEEP_UNFREEZE: return {g_Config.m_ExOutlineColorCountDeepUnfreeze, {&g_Config.m_ExOutlineColorDeepUnfreeze, &g_Config.m_ExOutlineColorDeepUnfreeze2, &g_Config.m_ExOutlineColorDeepUnfreeze3, &g_Config.m_ExOutlineColorDeepUnfreeze4, &g_Config.m_ExOutlineColorDeepUnfreeze5}};
		case EType::KILL: return {g_Config.m_ExOutlineColorCountKill, {&g_Config.m_ExOutlineColorKill, &g_Config.m_ExOutlineColorKill2, &g_Config.m_ExOutlineColorKill3, &g_Config.m_ExOutlineColorKill4, &g_Config.m_ExOutlineColorKill5}};
		case EType::TELE: return {g_Config.m_ExOutlineColorCountTele, {&g_Config.m_ExOutlineColorTele, &g_Config.m_ExOutlineColorTele2, &g_Config.m_ExOutlineColorTele3, &g_Config.m_ExOutlineColorTele4, &g_Config.m_ExOutlineColorTele5}};
		case EType::COUNT: break;
		}
		dbg_assert_failed("invalid outline palette type");
	}

	inline const CGradient *Gradient(EType Type)
	{
		const auto Config = PaletteConfig(Type);
		const int Count = Config.Count();
		if(Count <= 1)
			return nullptr;

		static thread_local std::array<CGradient, (int)EType::COUNT> s_aGradients;
		auto &Gradient = s_aGradients[(int)Type];
		std::array<unsigned, MAX_COLORS> aColors{};
		for(int i = 0; i < Count; ++i)
			aColors[i] = *Config.m_apColors[i];
		Gradient.Update(aColors, Count);
		return &Gradient;
	}
}

#endif
