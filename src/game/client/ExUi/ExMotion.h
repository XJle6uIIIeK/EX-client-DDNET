// 请抬头享受阳光｜日子很好 我很我---------致咩子
/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#ifndef GAME_CLIENT_EXUI_EXMOTION_H
#define GAME_CLIENT_EXUI_EXMOTION_H

#include "ExAnimationBackend.h"

namespace ex_motion
{
	inline int NormalizeMotionLevel(int MotionLevel)
	{
		return ex_animation::NormalizeMotionLevel(MotionLevel);
	}

	inline SUiAnimTransition ApplyMotionLevel(SUiAnimTransition Transition, int MotionLevel)
	{
		return ex_animation::ApplyMotionLevel(Transition, MotionLevel);
	}
} // namespace ex_motion

#endif
