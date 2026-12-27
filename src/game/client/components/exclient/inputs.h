/* Copyright © 2026 BestProject Team */
#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_INPUTS_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_INPUTS_H

#include <base/vmath.h>

class CGameClient;
struct CNetObj_PlayerInput;

namespace ExInputs
{
	float EffectiveOffsetTicks();

	int PredictionTicks(float OffsetTicks);
	int PredictionTicksOthers(float OffsetTicks);

	void ApplyOffset(float OffsetTicks, int &Tick, float &Intra);
	bool HasInputChange(const CNetObj_PlayerInput &Previous, const CNetObj_PlayerInput &Current);
	bool TryGetPredPos(const CGameClient &GameClient, int ClientId, int Tick, float Intra, int MaxTick, vec2 &OutPos);

	float ExInterpolationAmount(float Fraction, float DeltaLength, bool Enable);
	vec2 ExInterpolate(vec2 PrevPos, vec2 CurPos, float Fraction, bool Enable);
	float ExInterpolate(float PrevPos, float CurPos, float Fraction, bool Enable);

	bool FastOthers();
	bool ExOthers();
	bool SaikoOthers();
	bool DeltaOthers();
	bool FOthers();
	bool CloudOthers();
	bool AnyOthers();
	bool ImmediateOthers();
} // namespace ExInputs

#endif
