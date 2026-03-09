#include "tasnet_rl.h"

#include <game/collision.h>
#include <game/mapitems.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

namespace
{
	constexpr float RL_PI = 3.14159265358979323846f;

	float ClampFloat(float V, float MinV, float MaxV)
	{
		return std::max(MinV, std::min(V, MaxV));
	}

	float NormalizeValue(float V, float Scale)
	{
		if(Scale <= 0.0f)
			return 0.0f;
		return ClampFloat(V / Scale, -1.0f, 1.0f);
	}

	float AngleStepQuantize(float A)
	{
		const float Step = 2.0f * RL_PI / 2048.0f;
		return std::round(A / Step) * Step;
	}
}

CTasRLMacroAction::CTasRLMacroAction() :
	m_Ticks(1),
	m_DirectionA(0),
	m_DirectionB(0),
	m_SwitchTick(-1),
	m_JumpTick(-1),
	m_HookStartTick(-1),
	m_HookStopTick(-1),
	m_AngleA(0.0f),
	m_AngleB(0.0f),
	m_AngleSwitchTick(-1),
	m_Fire(false),
	m_FireStartTick(-1),
	m_FireStopTick(-1),
	m_WantedWeapon(0)
{
}

bool CTasRLMacroAction::operator==(const CTasRLMacroAction &Other) const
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

CTasRLTransition::CTasRLTransition() :
	m_Goal(0.0f, 0.0f),
	m_NextGoal(0.0f, 0.0f),
	m_PathDir(0.0f, 0.0f),
	m_NextPathDir(0.0f, 0.0f),
	m_Waypoint1(0.0f, 0.0f),
	m_Waypoint2(0.0f, 0.0f),
	m_NextWaypoint1(0.0f, 0.0f),
	m_NextWaypoint2(0.0f, 0.0f),
	m_Reward(0.0f),
	m_Done(false)
{
}

CTasRLConfig::CTasRLConfig() :
	m_WindowRadius(8),
	m_Hidden1(256),
	m_Hidden2(128),
	m_LearningRate(0.00025f),
	m_Gamma(0.99f),
	m_TargetBlend(0.005f),
	m_ReplayCapacity(200000),
	m_BatchSize(64),
	m_WarmupTransitions(2048),
	m_EpsilonStart(1.0f),
	m_EpsilonEnd(0.05f),
	m_EpsilonDecaySteps(200000),
	m_TargetSyncInterval(250),
	m_Seed(1),
	m_MaxMacroCount(96),
	m_ActionSampleCount(0),
	m_HookRayCount(90),
	m_HookRayLength(380.0f)
{
}

CTasReplayBuffer::CTasReplayBuffer() :
	m_Head(0),
	m_Size(0),
	m_Rng(1)
{
}

void CTasReplayBuffer::Init(size_t Capacity, int Seed)
{
	m_vData.clear();
	m_vData.resize(Capacity);
	m_Head = 0;
	m_Size = 0;
	m_Rng.seed((uint32_t)Seed);
}

void CTasReplayBuffer::Clear()
{
	m_Head = 0;
	m_Size = 0;
}

void CTasReplayBuffer::Push(const CTasRLTransition &Transition)
{
	if(m_vData.empty())
		return;

	size_t Index = 0;
	if(m_Size < m_vData.size())
	{
		Index = (m_Head + m_Size) % m_vData.size();
		m_Size++;
	}
	else
	{
		Index = m_Head;
		m_Head = (m_Head + 1) % m_vData.size();
	}

	m_vData[Index] = Transition;
}

bool CTasReplayBuffer::Sample(size_t Count, std::vector<CTasRLTransition> &vOut)
{
	vOut.clear();
	if(m_Size == 0 || Count == 0)
		return false;

	vOut.reserve(Count);
	std::uniform_int_distribution<size_t> Dist(0, m_Size - 1);

	for(size_t i = 0; i < Count; i++)
	{
		const size_t LogicalIndex = Dist(m_Rng);
		const size_t Index = (m_Head + LogicalIndex) % m_vData.size();
		vOut.push_back(m_vData[Index]);
	}

	return !vOut.empty();
}

size_t CTasReplayBuffer::Size() const
{
	return m_Size;
}

size_t CTasReplayBuffer::Capacity() const
{
	return m_vData.size();
}

CTasRLFeatureEncoder::CTasRLFeatureEncoder() :
	m_pCollision(nullptr),
	m_WindowRadius(8),
	m_MapWidth(0),
	m_MapHeight(0),
	m_HookRayCount(90),
	m_HookRayLength(380.0f),
	m_HasTileCache(false)
{
}

void CTasRLFeatureEncoder::Init(CCollision *pCollision, int WindowRadius, int HookRayCount, float HookRayLength)
{
	m_pCollision = pCollision;
	m_WindowRadius = std::max(1, WindowRadius);
	m_MapWidth = m_pCollision ? m_pCollision->GetWidth() : 0;
	m_MapHeight = m_pCollision ? m_pCollision->GetHeight() : 0;
	m_HookRayCount = std::max(8, HookRayCount);
	m_HookRayLength = std::max(32.0f, HookRayLength);
	m_vTileFeatures.clear();
	m_HasTileCache = false;

	if(!m_pCollision || m_MapWidth <= 0 || m_MapHeight <= 0)
		return;

	const int FeatureCount = TileFeatureCount();
	m_vTileFeatures.resize((size_t)m_MapWidth * (size_t)m_MapHeight * (size_t)FeatureCount, 0.0f);

	for(int TileY = 0; TileY < m_MapHeight; TileY++)
	{
		for(int TileX = 0; TileX < m_MapWidth; TileX++)
		{
			const int Index = TileY * m_MapWidth + TileX;
			const int Tile = m_pCollision->GetTileIndex(Index);
			const int Front = m_pCollision->GetFrontTileIndex(Index);

			const bool Death = Tile == TILE_DEATH || Front == TILE_DEATH;
			const bool Freeze =
				Tile == TILE_FREEZE || Front == TILE_FREEZE ||
				Tile == TILE_DFREEZE || Front == TILE_DFREEZE ||
				Tile == TILE_LFREEZE || Front == TILE_LFREEZE;
			const bool Finish = Tile == TILE_FINISH || Front == TILE_FINISH;
			const bool Stopper =
				Tile == TILE_STOP || Front == TILE_STOP ||
				Tile == TILE_STOPS || Front == TILE_STOPS ||
				Tile == TILE_STOPA || Front == TILE_STOPA;
			const bool Tele =
				m_pCollision->IsTeleport(Index) > 0 ||
				m_pCollision->IsEvilTeleport(Index) > 0 ||
				m_pCollision->IsCheckTeleport(Index) ||
				m_pCollision->IsTeleportHook(Index) > 0;
			const bool Speedup = m_pCollision->IsSpeedup(Index) > 0;
			const bool Switch = m_pCollision->GetSwitchNumber(Index) > 0 || m_pCollision->GetSwitchType(Index) != 0;
			const vec2 Center(TileX * 32.0f + 16.0f, TileY * 32.0f + 16.0f);
			const bool Solid = m_pCollision->TestBox(Center, CCharacterCore::PhysicalSizeVec2());
			const bool Safe = !Solid && !Death && !Freeze;
			const bool NoHook = MapIndexNoHook(Index);
			const bool HookableSolid = Solid && !NoHook;

			const size_t Base = ((size_t)TileY * (size_t)m_MapWidth + (size_t)TileX) * (size_t)FeatureCount;
			m_vTileFeatures[Base + 0] = 1.0f;
			m_vTileFeatures[Base + 1] = Solid ? 1.0f : 0.0f;
			m_vTileFeatures[Base + 2] = Death ? 1.0f : 0.0f;
			m_vTileFeatures[Base + 3] = Freeze ? 1.0f : 0.0f;
			m_vTileFeatures[Base + 4] = Finish ? 1.0f : 0.0f;
			m_vTileFeatures[Base + 5] = Stopper ? 1.0f : 0.0f;
			m_vTileFeatures[Base + 6] = Tele ? 1.0f : 0.0f;
			m_vTileFeatures[Base + 7] = Speedup ? 1.0f : 0.0f;
			m_vTileFeatures[Base + 8] = Switch ? 1.0f : 0.0f;
			m_vTileFeatures[Base + 9] = Safe ? 1.0f : 0.0f;
			m_vTileFeatures[Base + 10] = NoHook ? 1.0f : 0.0f;
			m_vTileFeatures[Base + 11] = HookableSolid ? 1.0f : 0.0f;
		}
	}

	m_HasTileCache = true;
}

int CTasRLFeatureEncoder::WindowRadius() const
{
	return m_WindowRadius;
}

int CTasRLFeatureEncoder::TileFeatureCount() const
{
	return 12;
}

int CTasRLFeatureEncoder::ScalarFeatureCount() const
{
	return 44 + m_HookRayCount * 3 + NUM_WEAPONS * 3;
}

float CTasRLFeatureEncoder::NormVel(float V, float Scale) const
{
	return NormalizeValue(V, Scale);
}

float CTasRLFeatureEncoder::NormPos(float V, float Scale) const
{
	return NormalizeValue(V, Scale);
}

int CTasRLFeatureEncoder::StateGoalFeatureSize() const
{
	const int Side = m_WindowRadius * 2 + 1;
	return Side * Side * TileFeatureCount() + ScalarFeatureCount();
}

int CTasRLFeatureEncoder::MacroFeatureSize() const
{
	return 16 + NUM_WEAPONS;
}

int CTasRLFeatureEncoder::FeatureSize() const
{
	return StateGoalFeatureSize() + MacroFeatureSize();
}

bool CTasRLFeatureEncoder::MapIndexNoHook(int Index) const
{
	if(!m_pCollision || Index < 0)
		return false;

	const int Tile = m_pCollision->GetTileIndex(Index);
	const int Front = m_pCollision->GetFrontTileIndex(Index);
	return Tile == TILE_NOHOOK || Front == TILE_NOHOOK;
}

void CTasRLFeatureEncoder::EncodeHookRays(const CTasState &State, std::vector<float> &Out) const
{
	if(!m_pCollision || m_HookRayCount <= 0 || m_HookRayLength <= 0.0f)
	{
		for(int i = 0; i < std::max(0, m_HookRayCount); i++)
		{
			Out.push_back(0.0f);
			Out.push_back(0.0f);
			Out.push_back(1.0f);
		}
		return;
	}

	const float TwoPi = 2.0f * RL_PI;
	const float StepDist = 8.0f;

	for(int Ray = 0; Ray < m_HookRayCount; Ray++)
	{
		const float Angle = TwoPi * (float)Ray / (float)m_HookRayCount;
		const vec2 Dir(std::cos(Angle), std::sin(Angle));

		float HookableHit = 0.0f;
		float NoHookHit = 0.0f;
		float DistNorm = 1.0f;

		for(float Dist = StepDist; Dist <= m_HookRayLength; Dist += StepDist)
		{
			const vec2 Pos = State.m_Pos + Dir * Dist;
			if(!m_pCollision->CheckPoint(Pos.x, Pos.y))
				continue;

			const int Index = m_pCollision->GetPureMapIndex(Pos);
			const bool NoHook = MapIndexNoHook(Index);

			DistNorm = ClampFloat(Dist / m_HookRayLength, 0.0f, 1.0f);
			if(NoHook)
				NoHookHit = 1.0f;
			else
				HookableHit = 1.0f;
			break;
		}

		Out.push_back(HookableHit);
		Out.push_back(NoHookHit);
		Out.push_back(DistNorm);
	}
}

bool CTasRLFeatureEncoder::EncodeTileAt(int TileX, int TileY, std::vector<float> &Out) const
{
	const int FeatureCount = TileFeatureCount();

	if(!m_pCollision || TileX < 0 || TileX >= m_MapWidth || TileY < 0 || TileY >= m_MapHeight)
	{
		for(int i = 0; i < FeatureCount; i++)
			Out.push_back(0.0f);
		return false;
	}

	if(m_HasTileCache)
	{
		const size_t Base = ((size_t)TileY * (size_t)m_MapWidth + (size_t)TileX) * (size_t)FeatureCount;
		Out.insert(Out.end(), m_vTileFeatures.begin() + (ptrdiff_t)Base, m_vTileFeatures.begin() + (ptrdiff_t)(Base + (size_t)FeatureCount));
		return true;
	}

	const int Index = TileY * m_MapWidth + TileX;
	const int Tile = m_pCollision->GetTileIndex(Index);
	const int Front = m_pCollision->GetFrontTileIndex(Index);

	const bool Death = Tile == TILE_DEATH || Front == TILE_DEATH;
	const bool Freeze =
		Tile == TILE_FREEZE || Front == TILE_FREEZE ||
		Tile == TILE_DFREEZE || Front == TILE_DFREEZE ||
		Tile == TILE_LFREEZE || Front == TILE_LFREEZE;
	const bool Finish = Tile == TILE_FINISH || Front == TILE_FINISH;
	const bool Stopper =
		Tile == TILE_STOP || Front == TILE_STOP ||
		Tile == TILE_STOPS || Front == TILE_STOPS ||
		Tile == TILE_STOPA || Front == TILE_STOPA;
	const bool Tele =
		m_pCollision->IsTeleport(Index) > 0 ||
		m_pCollision->IsEvilTeleport(Index) > 0 ||
		m_pCollision->IsCheckTeleport(Index) ||
		m_pCollision->IsTeleportHook(Index) > 0;
	const bool Speedup = m_pCollision->IsSpeedup(Index) > 0;
	const bool Switch = m_pCollision->GetSwitchNumber(Index) > 0 || m_pCollision->GetSwitchType(Index) != 0;
	const vec2 Center(TileX * 32.0f + 16.0f, TileY * 32.0f + 16.0f);
	const bool Solid = m_pCollision->TestBox(Center, CCharacterCore::PhysicalSizeVec2());
	const bool Safe = !Solid && !Death && !Freeze;
	const bool NoHook = MapIndexNoHook(Index);
	const bool HookableSolid = Solid && !NoHook;

	Out.push_back(1.0f);
	Out.push_back(Solid ? 1.0f : 0.0f);
	Out.push_back(Death ? 1.0f : 0.0f);
	Out.push_back(Freeze ? 1.0f : 0.0f);
	Out.push_back(Finish ? 1.0f : 0.0f);
	Out.push_back(Stopper ? 1.0f : 0.0f);
	Out.push_back(Tele ? 1.0f : 0.0f);
	Out.push_back(Speedup ? 1.0f : 0.0f);
	Out.push_back(Switch ? 1.0f : 0.0f);
	Out.push_back(Safe ? 1.0f : 0.0f);
	Out.push_back(NoHook ? 1.0f : 0.0f);
	Out.push_back(HookableSolid ? 1.0f : 0.0f);
	return true;
}

void CTasRLFeatureEncoder::EncodeStateGoal(const CTasState &State, const vec2 &Goal, std::vector<float> &Out, vec2 PathDir, vec2 Waypoint1, vec2 Waypoint2) const
{
	Out.clear();
	Out.reserve(StateGoalFeatureSize());

	const int CenterX = (int)std::floor(State.m_Pos.x / 32.0f);
	const int CenterY = (int)std::floor(State.m_Pos.y / 32.0f);

	for(int DY = -m_WindowRadius; DY <= m_WindowRadius; DY++)
	{
		for(int DX = -m_WindowRadius; DX <= m_WindowRadius; DX++)
			EncodeTileAt(CenterX + DX, CenterY + DY, Out);
	}

	const vec2 ToGoal = Goal - State.m_Pos;
	const float GoalDist = length(ToGoal);
	vec2 GoalDir(0.0f, 0.0f);
	if(GoalDist > 0.0001f)
		GoalDir = ToGoal / GoalDist;

	if(length(PathDir) > 0.0001f)
		PathDir = normalize(PathDir);
	else
		PathDir = GoalDir;

	const vec2 PathSide(-PathDir.y, PathDir.x);
	const float ForwardSpeed = dot(State.m_Vel, PathDir);
	const float SideSpeed = dot(State.m_Vel, PathSide);

	const vec2 ToWaypoint1 = Waypoint1 - State.m_Pos;
	const vec2 ToWaypoint2 = Waypoint2 - State.m_Pos;

	const vec2 HookRel = State.m_HookPos - State.m_Pos;
	const float Speed = length(State.m_Vel);

	Out.push_back(NormPos(ToGoal.x, 512.0f));
	Out.push_back(NormPos(ToGoal.y, 512.0f));
	Out.push_back(NormPos(GoalDist, 1024.0f));
	Out.push_back(GoalDir.x);
	Out.push_back(GoalDir.y);

	Out.push_back(PathDir.x);
	Out.push_back(PathDir.y);
	Out.push_back(NormVel(ForwardSpeed, 20.0f));
	Out.push_back(NormVel(SideSpeed, 20.0f));

	Out.push_back(NormPos(ToWaypoint1.x, 512.0f));
	Out.push_back(NormPos(ToWaypoint1.y, 512.0f));
	Out.push_back(NormPos(ToWaypoint2.x, 512.0f));
	Out.push_back(NormPos(ToWaypoint2.y, 512.0f));

	Out.push_back(NormVel(State.m_Vel.x, 20.0f));
	Out.push_back(NormVel(State.m_Vel.y, 20.0f));
	Out.push_back(NormVel(Speed, 20.0f));

	Out.push_back(NormPos(HookRel.x, 512.0f));
	Out.push_back(NormPos(HookRel.y, 512.0f));
	Out.push_back(State.m_HookDir.x);
	Out.push_back(State.m_HookDir.y);

	EncodeHookRays(State, Out);

	Out.push_back(NormalizeValue((float)State.m_HookTick, 50.0f));
	Out.push_back(NormalizeValue((float)State.m_FreezeTime, 150.0f));
	Out.push_back(NormalizeValue((float)State.m_Jumped, 4.0f));
	Out.push_back(NormalizeValue((float)State.m_JumpedTotal, 4.0f));
	Out.push_back(NormalizeValue((float)State.m_Jumps, 4.0f));
	Out.push_back((float)State.m_Direction);

	Out.push_back(State.m_Grounded ? 1.0f : 0.0f);
	Out.push_back(State.m_Alive ? 1.0f : 0.0f);
	Out.push_back(State.m_IsInFreeze ? 1.0f : 0.0f);
	Out.push_back(State.m_DeepFrozen ? 1.0f : 0.0f);
	Out.push_back(State.m_LiveFrozen ? 1.0f : 0.0f);
	Out.push_back(State.m_NewHook ? 1.0f : 0.0f);
	Out.push_back(State.m_Jetpack ? 1.0f : 0.0f);
	Out.push_back(State.m_CollisionDisabled ? 1.0f : 0.0f);
	Out.push_back(State.m_EndlessHook ? 1.0f : 0.0f);
	Out.push_back(State.m_EndlessJump ? 1.0f : 0.0f);
	Out.push_back(State.m_HookHitDisabled ? 1.0f : 0.0f);
	Out.push_back(State.m_Super ? 1.0f : 0.0f);
	Out.push_back(State.m_Solo ? 1.0f : 0.0f);

	Out.push_back(State.m_HookState == HOOK_IDLE ? 1.0f : 0.0f);
	Out.push_back(State.m_HookState == HOOK_FLYING ? 1.0f : 0.0f);
	Out.push_back(State.m_HookState == HOOK_GRABBED ? 1.0f : 0.0f);
	Out.push_back(State.m_HookState != HOOK_IDLE && State.m_HookState != HOOK_FLYING && State.m_HookState != HOOK_GRABBED ? 1.0f : 0.0f);

	for(int i = 0; i < NUM_WEAPONS; i++)
		Out.push_back(State.m_ActiveWeapon == i ? 1.0f : 0.0f);

	for(int i = 0; i < NUM_WEAPONS; i++)
		Out.push_back(State.m_aWeapons[i] ? 1.0f : 0.0f);

	for(int i = 0; i < NUM_WEAPONS; i++)
		Out.push_back(NormalizeValue((float)State.m_aReloadTimer[i], 50.0f));

	Out.push_back(NormalizeValue((float)State.m_TuneZone, 8.0f));
}

void CTasRLFeatureEncoder::EncodeMacro(const CTasRLMacroAction &Macro, std::vector<float> &Out) const
{
	Out.clear();
	Out.reserve(MacroFeatureSize());

	auto NormTick = [&](int Tick) {
		return Tick < 0 ? -1.0f : NormalizeValue((float)Tick, 20.0f);
	};

	Out.push_back(NormalizeValue((float)Macro.m_Ticks, 20.0f));
	Out.push_back((float)Macro.m_DirectionA);
	Out.push_back((float)Macro.m_DirectionB);
	Out.push_back(NormTick(Macro.m_SwitchTick));
	Out.push_back(NormTick(Macro.m_JumpTick));
	Out.push_back(NormTick(Macro.m_HookStartTick));
	Out.push_back(NormTick(Macro.m_HookStopTick));
	Out.push_back(NormTick(Macro.m_AngleSwitchTick));
	Out.push_back(std::sin(Macro.m_AngleA));
	Out.push_back(std::cos(Macro.m_AngleA));
	Out.push_back(std::sin(Macro.m_AngleB));
	Out.push_back(std::cos(Macro.m_AngleB));
	Out.push_back(Macro.m_Fire ? 1.0f : 0.0f);
	Out.push_back(NormTick(Macro.m_FireStartTick));
	Out.push_back(NormTick(Macro.m_FireStopTick));

	for(int i = 0; i <= NUM_WEAPONS; i++)
		Out.push_back(Macro.m_WantedWeapon == i ? 1.0f : 0.0f);
}

void CTasRLFeatureEncoder::EncodeStateGoalMacro(const CTasState &State, const vec2 &Goal, const CTasRLMacroAction &Macro, std::vector<float> &Out, vec2 PathDir, vec2 Waypoint1, vec2 Waypoint2) const
{
	std::vector<float> StateGoal;
	std::vector<float> MacroPart;
	EncodeStateGoal(State, Goal, StateGoal, PathDir, Waypoint1, Waypoint2);
	EncodeMacro(Macro, MacroPart);

	Out.clear();
	Out.reserve((int)StateGoal.size() + (int)MacroPart.size());
	Out.insert(Out.end(), StateGoal.begin(), StateGoal.end());
	Out.insert(Out.end(), MacroPart.begin(), MacroPart.end());
}

CTasRLNetwork::CTasRLNetwork() :
	m_TrainStep(0),
	m_Beta1(0.9f),
	m_Beta2(0.999f),
	m_Eps(1e-8f)
{
}

void CTasRLNetwork::Init(const std::vector<int> &vLayers, int Seed)
{
	m_vLayers = vLayers;
	m_vWeights.clear();
	m_vBiases.clear();
	m_vMWeights.clear();
	m_vVWeights.clear();
	m_vMBiases.clear();
	m_vVBiases.clear();
	m_TrainStep = 0;

	if(m_vLayers.size() < 2)
		return;

	std::mt19937 Rng((uint32_t)Seed);

	for(size_t l = 1; l < m_vLayers.size(); l++)
	{
		const int In = m_vLayers[l - 1];
		const int Out = m_vLayers[l];

		std::normal_distribution<float> Dist(0.0f, std::sqrt(2.0f / (float)std::max(In, 1)));

		std::vector<float> Weights((size_t)In * (size_t)Out);
		std::vector<float> Biases((size_t)Out, 0.0f);

		for(auto &W : Weights)
			W = Dist(Rng);

		m_vWeights.push_back(std::move(Weights));
		m_vBiases.push_back(std::move(Biases));
		m_vMWeights.emplace_back(m_vWeights.back().size(), 0.0f);
		m_vVWeights.emplace_back(m_vWeights.back().size(), 0.0f);
		m_vMBiases.emplace_back(m_vBiases.back().size(), 0.0f);
		m_vVBiases.emplace_back(m_vBiases.back().size(), 0.0f);
	}
}

bool CTasRLNetwork::IsInitialized() const
{
	return m_vLayers.size() >= 2 && !m_vWeights.empty() && !m_vBiases.empty();
}

int CTasRLNetwork::InputSize() const
{
	return m_vLayers.empty() ? 0 : m_vLayers.front();
}

float CTasRLNetwork::Predict(const std::vector<float> &Input) const
{
	if(!IsInitialized() || (int)Input.size() != InputSize())
		return 0.0f;

	std::vector<float> Activations = Input;

	for(size_t l = 0; l < m_vWeights.size(); l++)
	{
		const int In = m_vLayers[l];
		const int Out = m_vLayers[l + 1];
		std::vector<float> Next((size_t)Out, 0.0f);

		for(int o = 0; o < Out; o++)
		{
			float Sum = m_vBiases[l][o];
			const size_t Base = (size_t)o * (size_t)In;
			for(int i = 0; i < In; i++)
				Sum += m_vWeights[l][Base + (size_t)i] * Activations[i];

			if(l + 1 != m_vWeights.size())
				Sum = std::max(0.0f, Sum);

			Next[o] = Sum;
		}

		Activations.swap(Next);
	}

	return Activations.empty() ? 0.0f : Activations[0];
}

void CTasRLNetwork::PredictBatch(const std::vector<std::vector<float>> &vInputs, std::vector<float> &vOutputs) const
{
	vOutputs.clear();

	if(!IsInitialized() || vInputs.empty())
		return;

	const int Batch = (int)vInputs.size();
	const int In0 = InputSize();

	for(const auto &Input : vInputs)
	{
		if((int)Input.size() != In0)
			return;
	}

	std::vector<float> Activations((size_t)Batch * (size_t)In0);
	for(int b = 0; b < Batch; b++)
	{
		for(int i = 0; i < In0; i++)
			Activations[(size_t)b * (size_t)In0 + (size_t)i] = vInputs[(size_t)b][(size_t)i];
	}

	for(size_t l = 0; l < m_vWeights.size(); l++)
	{
		const int In = m_vLayers[l];
		const int Out = m_vLayers[l + 1];

		std::vector<float> Next((size_t)Batch * (size_t)Out, 0.0f);

		for(int b = 0; b < Batch; b++)
		{
			const float *pA = &Activations[(size_t)b * (size_t)In];
			float *pN = &Next[(size_t)b * (size_t)Out];

			for(int o = 0; o < Out; o++)
			{
				float Sum = m_vBiases[l][o];
				const float *pW = &m_vWeights[l][(size_t)o * (size_t)In];

				for(int i = 0; i < In; i++)
					Sum += pW[i] * pA[i];

				if(l + 1 != m_vWeights.size() && Sum < 0.0f)
					Sum = 0.0f;

				pN[o] = Sum;
			}
		}

		Activations.swap(Next);
	}

	vOutputs.resize((size_t)Batch);
	for(int b = 0; b < Batch; b++)
		vOutputs[(size_t)b] = Activations[(size_t)b];
}


float CTasRLNetwork::TrainBatch(const std::vector<std::vector<float>> &vInputs, const std::vector<float> &vTargets, float LearningRate)
{
	if(!IsInitialized() || vInputs.empty() || vInputs.size() != vTargets.size())
		return 0.0f;

	std::vector<std::vector<float>> GradW(m_vWeights.size());
	std::vector<std::vector<float>> GradB(m_vBiases.size());

	for(size_t l = 0; l < m_vWeights.size(); l++)
	{
		GradW[l].assign(m_vWeights[l].size(), 0.0f);
		GradB[l].assign(m_vBiases[l].size(), 0.0f);
	}

	float Loss = 0.0f;
	int ValidCount = 0;

	for(size_t Sample = 0; Sample < vInputs.size(); Sample++)
	{
		if((int)vInputs[Sample].size() != InputSize())
			continue;

		std::vector<std::vector<float>> A(m_vLayers.size());
		std::vector<std::vector<float>> Z(m_vWeights.size());

		A[0] = vInputs[Sample];

		for(size_t l = 0; l < m_vWeights.size(); l++)
		{
			const int In = m_vLayers[l];
			const int Out = m_vLayers[l + 1];

			Z[l].assign((size_t)Out, 0.0f);
			A[l + 1].assign((size_t)Out, 0.0f);

			for(int o = 0; o < Out; o++)
			{
				float Sum = m_vBiases[l][o];
				const size_t Base = (size_t)o * (size_t)In;
				for(int i = 0; i < In; i++)
					Sum += m_vWeights[l][Base + (size_t)i] * A[l][i];
				Z[l][o] = Sum;
				A[l + 1][o] = (l + 1 == m_vWeights.size()) ? Sum : std::max(0.0f, Sum);
			}
		}

		const float Pred = A.back().empty() ? 0.0f : A.back()[0];
		const float Diff = Pred - vTargets[Sample];
		Loss += Diff * Diff;
		ValidCount++;

		std::vector<float> Delta(1, 2.0f * Diff);

		for(int l = (int)m_vWeights.size() - 1; l >= 0; l--)
		{
			const int In = m_vLayers[l];
			const int Out = m_vLayers[l + 1];

			for(int o = 0; o < Out; o++)
			{
				GradB[l][o] += Delta[o];
				const size_t Base = (size_t)o * (size_t)In;
				for(int i = 0; i < In; i++)
					GradW[l][Base + (size_t)i] += Delta[o] * A[l][i];
			}

			if(l > 0)
			{
				std::vector<float> PrevDelta((size_t)In, 0.0f);

				for(int i = 0; i < In; i++)
				{
					float Sum = 0.0f;
					for(int o = 0; o < Out; o++)
						Sum += m_vWeights[l][(size_t)o * (size_t)In + (size_t)i] * Delta[o];

					PrevDelta[i] = Z[l - 1][i] > 0.0f ? Sum : 0.0f;
				}

				Delta.swap(PrevDelta);
			}
		}
	}

	if(ValidCount <= 0)
		return 0.0f;

	const float InvCount = 1.0f / (float)ValidCount;
	m_TrainStep++;

	const float BC1 = 1.0f - std::pow(m_Beta1, (float)m_TrainStep);
	const float BC2 = 1.0f - std::pow(m_Beta2, (float)m_TrainStep);

	for(size_t l = 0; l < m_vWeights.size(); l++)
	{
		for(size_t i = 0; i < m_vWeights[l].size(); i++)
		{
			const float G = GradW[l][i] * InvCount;
			m_vMWeights[l][i] = m_Beta1 * m_vMWeights[l][i] + (1.0f - m_Beta1) * G;
			m_vVWeights[l][i] = m_Beta2 * m_vVWeights[l][i] + (1.0f - m_Beta2) * G * G;

			const float MHat = m_vMWeights[l][i] / BC1;
			const float VHat = m_vVWeights[l][i] / BC2;
			m_vWeights[l][i] -= LearningRate * MHat / (std::sqrt(VHat) + m_Eps);
		}

		for(size_t i = 0; i < m_vBiases[l].size(); i++)
		{
			const float G = GradB[l][i] * InvCount;
			m_vMBiases[l][i] = m_Beta1 * m_vMBiases[l][i] + (1.0f - m_Beta1) * G;
			m_vVBiases[l][i] = m_Beta2 * m_vVBiases[l][i] + (1.0f - m_Beta2) * G * G;

			const float MHat = m_vMBiases[l][i] / BC1;
			const float VHat = m_vVBiases[l][i] / BC2;
			m_vBiases[l][i] -= LearningRate * MHat / (std::sqrt(VHat) + m_Eps);
		}
	}

	return Loss * InvCount;
}

void CTasRLNetwork::SoftUpdateFrom(const CTasRLNetwork &Src, float Tau)
{
	if(!Src.IsInitialized())
		return;

	if(m_vLayers != Src.m_vLayers || m_vWeights.size() != Src.m_vWeights.size() || Tau <= 0.0f)
	{
		CopyFrom(Src);
		return;
	}

	if(Tau >= 1.0f)
	{
		CopyFrom(Src);
		return;
	}

	for(size_t l = 0; l < m_vWeights.size(); l++)
	{
		for(size_t i = 0; i < m_vWeights[l].size(); i++)
			m_vWeights[l][i] = m_vWeights[l][i] * (1.0f - Tau) + Src.m_vWeights[l][i] * Tau;

		for(size_t i = 0; i < m_vBiases[l].size(); i++)
			m_vBiases[l][i] = m_vBiases[l][i] * (1.0f - Tau) + Src.m_vBiases[l][i] * Tau;
	}
}

void CTasRLNetwork::CopyFrom(const CTasRLNetwork &Src)
{
	m_vLayers = Src.m_vLayers;
	m_vWeights = Src.m_vWeights;
	m_vBiases = Src.m_vBiases;
	m_Beta1 = Src.m_Beta1;
	m_Beta2 = Src.m_Beta2;
	m_Eps = Src.m_Eps;
	m_TrainStep = 0;

	m_vMWeights.clear();
	m_vVWeights.clear();
	m_vMBiases.clear();
	m_vVBiases.clear();

	for(size_t l = 0; l < m_vWeights.size(); l++)
	{
		m_vMWeights.emplace_back(m_vWeights[l].size(), 0.0f);
		m_vVWeights.emplace_back(m_vWeights[l].size(), 0.0f);
		m_vMBiases.emplace_back(m_vBiases[l].size(), 0.0f);
		m_vVBiases.emplace_back(m_vBiases[l].size(), 0.0f);
	}
}

bool CTasRLNetwork::Save(const char *pFilename) const
{
	if(!pFilename || !IsInitialized())
		return false;

	std::FILE *pFile = std::fopen(pFilename, "wb");
	if(!pFile)
		return false;

	const unsigned int Magic = 0x5441524c;
	const unsigned int Version = 1;
	const unsigned int LayerCount = (unsigned int)m_vLayers.size();

	bool Ok = true;
	Ok = Ok && std::fwrite(&Magic, sizeof(Magic), 1, pFile) == 1;
	Ok = Ok && std::fwrite(&Version, sizeof(Version), 1, pFile) == 1;
	Ok = Ok && std::fwrite(&LayerCount, sizeof(LayerCount), 1, pFile) == 1;

	for(size_t i = 0; Ok && i < m_vLayers.size(); i++)
	{
		const int Value = m_vLayers[i];
		Ok = Ok && std::fwrite(&Value, sizeof(Value), 1, pFile) == 1;
	}

	for(size_t l = 0; Ok && l < m_vWeights.size(); l++)
	{
		const unsigned int WSz = (unsigned int)m_vWeights[l].size();
		const unsigned int BSz = (unsigned int)m_vBiases[l].size();
		Ok = Ok && std::fwrite(&WSz, sizeof(WSz), 1, pFile) == 1;
		Ok = Ok && std::fwrite(m_vWeights[l].data(), sizeof(float), WSz, pFile) == WSz;
		Ok = Ok && std::fwrite(&BSz, sizeof(BSz), 1, pFile) == 1;
		Ok = Ok && std::fwrite(m_vBiases[l].data(), sizeof(float), BSz, pFile) == BSz;
	}

	std::fclose(pFile);
	return Ok;
}

bool CTasRLNetwork::Load(const char *pFilename)
{
	if(!pFilename)
		return false;

	std::FILE *pFile = std::fopen(pFilename, "rb");
	if(!pFile)
		return false;

	unsigned int Magic = 0;
	unsigned int Version = 0;
	unsigned int LayerCount = 0;

	bool Ok = true;
	Ok = Ok && std::fread(&Magic, sizeof(Magic), 1, pFile) == 1;
	Ok = Ok && std::fread(&Version, sizeof(Version), 1, pFile) == 1;
	Ok = Ok && std::fread(&LayerCount, sizeof(LayerCount), 1, pFile) == 1;
	Ok = Ok && Magic == 0x5441524c;
	Ok = Ok && Version == 1;
	Ok = Ok && LayerCount >= 2 && LayerCount <= 16;

	std::vector<int> vLayers;
	std::vector<std::vector<float>> vWeights;
	std::vector<std::vector<float>> vBiases;

	if(Ok)
	{
		vLayers.resize(LayerCount);
		for(unsigned int i = 0; Ok && i < LayerCount; i++)
			Ok = Ok && std::fread(&vLayers[i], sizeof(vLayers[i]), 1, pFile) == 1;
	}

	if(Ok)
	{
		vWeights.resize(LayerCount - 1);
		vBiases.resize(LayerCount - 1);

		for(unsigned int l = 0; Ok && l + 1 < LayerCount; l++)
		{
			unsigned int WSz = 0;
			unsigned int BSz = 0;

			Ok = Ok && std::fread(&WSz, sizeof(WSz), 1, pFile) == 1;
			vWeights[l].resize(WSz);
			Ok = Ok && std::fread(vWeights[l].data(), sizeof(float), WSz, pFile) == WSz;

			Ok = Ok && std::fread(&BSz, sizeof(BSz), 1, pFile) == 1;
			vBiases[l].resize(BSz);
			Ok = Ok && std::fread(vBiases[l].data(), sizeof(float), BSz, pFile) == BSz;
		}
	}

	std::fclose(pFile);

	if(!Ok)
		return false;

	m_vLayers = std::move(vLayers);
	m_vWeights = std::move(vWeights);
	m_vBiases = std::move(vBiases);
	m_TrainStep = 0;

	m_vMWeights.clear();
	m_vVWeights.clear();
	m_vMBiases.clear();
	m_vVBiases.clear();

	for(size_t l = 0; l < m_vWeights.size(); l++)
	{
		m_vMWeights.emplace_back(m_vWeights[l].size(), 0.0f);
		m_vVWeights.emplace_back(m_vWeights[l].size(), 0.0f);
		m_vMBiases.emplace_back(m_vBiases[l].size(), 0.0f);
		m_vVBiases.emplace_back(m_vBiases[l].size(), 0.0f);
	}

	return true;
}

CTasRLAgent::CTasRLAgent() :
	m_pCollision(nullptr),
	m_Initialized(false),
	m_HasBestEvalModel(false),
	m_TrainingSteps(0),
	m_TargetSyncCounter(0),
	m_CurrentEpsilon(1.0f)
{
}

void CTasRLAgent::Init(CCollision *pCollision, const CTasRLConfig &Config)
{
	m_Config = Config;
	m_pCollision = pCollision;
	m_Rng.seed((uint32_t)m_Config.m_Seed);

	m_Encoder.Init(m_pCollision, m_Config.m_WindowRadius, m_Config.m_HookRayCount, m_Config.m_HookRayLength);

	const int InputSize = m_Encoder.FeatureSize();
	m_Online.Init({InputSize, std::max(8, m_Config.m_Hidden1), std::max(8, m_Config.m_Hidden2), 1}, m_Config.m_Seed);
	m_Target.CopyFrom(m_Online);
	m_BestEvalModel.CopyFrom(m_Online);

	m_Replay.Init((size_t)std::max(1, m_Config.m_ReplayCapacity), m_Config.m_Seed ^ 0x9e3779b9);

	m_TrainingSteps = 0;
	m_TargetSyncCounter = 0;
	m_CurrentEpsilon = m_Config.m_EpsilonStart;
	m_HasBestEvalModel = true;
	m_Initialized = m_Online.IsInitialized() && m_Target.IsInitialized();
}

bool CTasRLAgent::RestoreBestEvalModel()
{
	if(!m_Initialized || !m_HasBestEvalModel || !m_BestEvalModel.IsInitialized())
		return false;

	m_Online.CopyFrom(m_BestEvalModel);
	m_Target.CopyFrom(m_BestEvalModel);
	m_TargetSyncCounter = 0;
	return true;
}

void CTasRLAgent::CaptureBestEvalModel()
{
	if(!m_Initialized)
		return;

	m_BestEvalModel.CopyFrom(m_Online);
	m_HasBestEvalModel = true;
}

void CTasRLAgent::RebindMap(CCollision *pCollision, bool ClearReplay)
{
	m_pCollision = pCollision;
	m_Encoder.Init(m_pCollision, m_Config.m_WindowRadius, m_Config.m_HookRayCount, m_Config.m_HookRayLength);

	if(ClearReplay)
		m_Replay.Clear();

	m_TargetSyncCounter = 0;
}

void CTasRLAgent::ResetTraining()
{
	m_Replay.Clear();
	m_Target.CopyFrom(m_Online);
	m_TrainingSteps = 0;
	m_TargetSyncCounter = 0;
	m_CurrentEpsilon = m_Config.m_EpsilonStart;
}

bool CTasRLAgent::IsInitialized() const
{
	return m_Initialized;
}

const CTasRLConfig &CTasRLAgent::Config() const
{
	return m_Config;
}

CTasRLFeatureEncoder &CTasRLAgent::Encoder()
{
	return m_Encoder;
}

const CTasRLFeatureEncoder &CTasRLAgent::Encoder() const
{
	return m_Encoder;
}

int CTasRLAgent::SignDir(float V, float Eps) const
{
	if(V > Eps)
		return 1;
	if(V < -Eps)
		return -1;
	return 0;
}

float CTasRLAgent::NormalizeAngle(float A) const
{
	while(A > RL_PI)
		A -= 2.0f * RL_PI;
	while(A < -RL_PI)
		A += 2.0f * RL_PI;
	return A;
}

float CTasRLAgent::UpAngle(int Dir) const
{
	if(Dir < 0)
		return NormalizeAngle(-3.0f * RL_PI / 4.0f);
	if(Dir > 0)
		return NormalizeAngle(-RL_PI / 4.0f);
	return NormalizeAngle(-RL_PI / 2.0f);
}

float CTasRLAgent::SlightUpAngle(int Dir) const
{
	if(Dir < 0)
		return NormalizeAngle(-2.0f * RL_PI / 3.0f);
	if(Dir > 0)
		return NormalizeAngle(-RL_PI / 3.0f);
	return NormalizeAngle(-RL_PI / 2.0f);
}

float CTasRLAgent::MacroHeuristicScore(const CTasState &State, const vec2 &Goal, const CTasRLMacroAction &Macro) const
{
	const vec2 ToGoal = Goal - State.m_Pos;
	const float GoalDist = length(ToGoal);
	const int GoalDir = SignDir(ToGoal.x, 8.0f);
	const bool NeedUp = Goal.y < State.m_Pos.y - 12.0f;
	const bool NeedDown = Goal.y > State.m_Pos.y + 24.0f;
	const bool Falling = State.m_Vel.y > 0.5f;
	const float TargetAngle = GoalDist > 0.0001f ? NormalizeAngle(std::atan2(ToGoal.y, ToGoal.x)) : 0.0f;

	const bool Idle =
		Macro.m_DirectionA == 0 &&
		(Macro.m_SwitchTick < 0 || Macro.m_DirectionB == 0) &&
		Macro.m_JumpTick < 0 &&
		Macro.m_HookStartTick < 0 &&
		!Macro.m_Fire;

	float Score = 0.0f;

	if(GoalDir != 0)
	{
		if(Macro.m_DirectionA == GoalDir)
			Score += 2.0f;
		else if(Macro.m_DirectionA == -GoalDir)
			Score -= 1.5f;

		if(Macro.m_SwitchTick >= 0 && Macro.m_DirectionB == GoalDir)
			Score += 1.0f;
	}
	else
	{
		if(Macro.m_DirectionA == 0)
			Score += 0.5f;
	}

	if(Macro.m_JumpTick >= 0)
		Score += NeedUp ? 2.0f : 0.5f;

	if(Macro.m_HookStartTick >= 0)
	{
		Score += 1.2f;

		const float AngleErr = std::fabs(NormalizeAngle(Macro.m_AngleA - TargetAngle));
		Score += std::max(0.0f, 1.2f - AngleErr);

		if(NeedUp || Falling)
			Score += 1.2f;
		else if(NeedDown)
			Score += 0.8f;
		else if(std::fabs(ToGoal.x) > 40.0f)
			Score += 1.0f;
		else
			Score += 0.5f;
	}

	if(Macro.m_Fire)
		Score -= 2.0f;

	if(GoalDist <= 48.0f)
	{
		if(Macro.m_Ticks <= 3)
			Score += 1.0f;
		if(Idle)
			Score += 0.75f;
	}
	else
	{
		if(Idle)
			Score -= 6.0f;
	}

	Score -= 0.04f * (float)Macro.m_Ticks;
	return Score;
}

void CTasRLAgent::PruneMacroActions(const CTasState &State, const vec2 &Goal, std::vector<CTasRLMacroAction> &vMacros) const
{
	if(vMacros.empty())
		return;

	const float GoalDist = distance(State.m_Pos, Goal);

	auto IsIdle = [&](const CTasRLMacroAction &M) {
		return M.m_DirectionA == 0 &&
		       (M.m_SwitchTick < 0 || M.m_DirectionB == 0) &&
		       M.m_JumpTick < 0 &&
		       M.m_HookStartTick < 0 &&
		       !M.m_Fire;
	};

	if(GoalDist > 48.0f)
	{
		vMacros.erase(std::remove_if(vMacros.begin(), vMacros.end(), IsIdle), vMacros.end());
		if(vMacros.empty())
			return;
	}

	struct CScoredMacro
	{
		float m_Score;
		int m_Kind;
		CTasRLMacroAction m_Macro;
	};

	auto KindOf = [&](const CTasRLMacroAction &M) {
		if(M.m_Fire)
			return 4;
		if(M.m_HookStartTick >= 0 && M.m_JumpTick >= 0)
			return 3;
		if(M.m_HookStartTick >= 0)
			return 2;
		if(M.m_JumpTick >= 0)
			return 1;
		if(IsIdle(M))
			return 0;
		return 5;
	};

	std::vector<CScoredMacro> vScored;
	vScored.reserve(vMacros.size());

	for(const auto &M : vMacros)
	{
		CScoredMacro S;
		S.m_Score = MacroHeuristicScore(State, Goal, M);
		S.m_Kind = KindOf(M);
		S.m_Macro = M;
		vScored.push_back(S);
	}

	std::stable_sort(vScored.begin(), vScored.end(), [](const CScoredMacro &A, const CScoredMacro &B) {
		if(A.m_Score != B.m_Score)
			return A.m_Score > B.m_Score;
		return A.m_Kind < B.m_Kind;
	});

	const int MaxCount = std::max(1, m_Config.m_MaxMacroCount);

	int aKindCaps[6] = {
		GoalDist <= 48.0f ? 2 : 0,
		6,
		8,
		8,
		0,
		10};

	int aKindUsed[6] = {0, 0, 0, 0, 0, 0};

	std::vector<CTasRLMacroAction> vSelected;
	vSelected.reserve((size_t)MaxCount);

	for(const auto &S : vScored)
	{
		if((int)vSelected.size() >= MaxCount)
			break;

		if(S.m_Kind < 0 || S.m_Kind >= 6)
			continue;

		if(aKindUsed[S.m_Kind] >= aKindCaps[S.m_Kind])
			continue;

		vSelected.push_back(S.m_Macro);
		aKindUsed[S.m_Kind]++;
	}

	for(const auto &S : vScored)
	{
		if((int)vSelected.size() >= MaxCount)
			break;

		bool Exists = false;
		for(const auto &M : vSelected)
		{
			if(M == S.m_Macro)
			{
				Exists = true;
				break;
			}
		}

		if(!Exists)
			vSelected.push_back(S.m_Macro);
	}

	vMacros.swap(vSelected);
}

void CTasRLAgent::AddMacro(std::vector<CTasRLMacroAction> &vOut, const CTasRLMacroAction &Macro) const
{
	CTasRLMacroAction M = Macro;

	M.m_Ticks = std::clamp(M.m_Ticks, 1, 20);
	M.m_DirectionA = std::clamp(M.m_DirectionA, -1, 1);
	M.m_DirectionB = std::clamp(M.m_DirectionB, -1, 1);

	if(M.m_SwitchTick < 0 || M.m_SwitchTick >= M.m_Ticks)
	{
		M.m_SwitchTick = -1;
		M.m_DirectionB = M.m_DirectionA;
	}

	if(M.m_JumpTick < 0 || M.m_JumpTick >= M.m_Ticks)
		M.m_JumpTick = -1;

	if(M.m_HookStartTick < 0 || M.m_HookStartTick >= M.m_Ticks)
	{
		M.m_HookStartTick = -1;
		M.m_HookStopTick = -1;
	}
	else if(M.m_HookStopTick >= 0)
	{
		if(M.m_HookStopTick <= M.m_HookStartTick || M.m_HookStopTick > M.m_Ticks)
			M.m_HookStopTick = M.m_Ticks;
	}

	if(M.m_AngleSwitchTick < 0 || M.m_AngleSwitchTick >= M.m_Ticks)
	{
		M.m_AngleSwitchTick = -1;
		M.m_AngleB = M.m_AngleA;
	}

	M.m_AngleA = AngleStepQuantize(NormalizeAngle(M.m_AngleA));
	M.m_AngleB = AngleStepQuantize(NormalizeAngle(M.m_AngleB));

	if(!M.m_Fire)
	{
		M.m_FireStartTick = -1;
		M.m_FireStopTick = -1;
	}
	else
	{
		if(M.m_FireStartTick < 0 || M.m_FireStartTick >= M.m_Ticks)
			M.m_FireStartTick = 0;
		if(M.m_FireStopTick <= M.m_FireStartTick || M.m_FireStopTick > M.m_Ticks)
			M.m_FireStopTick = M.m_Ticks;
	}

	M.m_WantedWeapon = std::clamp(M.m_WantedWeapon, 0, (int)NUM_WEAPONS);

	for(const auto &Existing : vOut)
	{
		if(Existing == M)
			return;
	}

	vOut.push_back(M);
}

void CTasRLAgent::BuildMacroActions(const CTasState &State, const vec2 &Goal, std::vector<CTasRLMacroAction> &vOut) const
{
	vOut.clear();

	if(!State.m_Alive)
		return;

	const vec2 ToGoal = Goal - State.m_Pos;
	const float GoalDist = length(ToGoal);
	const float TargetAngle = GoalDist > 0.0001f ? NormalizeAngle(std::atan2(ToGoal.y, ToGoal.x)) : 0.0f;
	const float Speed = length(State.m_Vel);

	const int TargetDir = SignDir(ToGoal.x, 8.0f);
	const int VelDir = SignDir(State.m_Vel.x, 0.4f);
	const int GoalDir = TargetDir != 0 ? TargetDir : VelDir;
	const int BrakeDir = State.m_Vel.x > 0.15f ? -1 : (State.m_Vel.x < -0.15f ? 1 : 0);

	const bool Grounded = State.m_Grounded;
	const bool Hooked = State.m_HookState == HOOK_FLYING || State.m_HookState == HOOK_GRABBED;
	const bool Falling = State.m_Vel.y > 0.5f;
	const bool Rising = State.m_Vel.y < -0.5f;
	const bool CanJump = State.m_Grounded || State.m_EndlessJump || !(State.m_Jumped & 2);
	const bool NeedUp = Goal.y < State.m_Pos.y - 12.0f;
	const bool NeedDown = Goal.y > State.m_Pos.y + 24.0f;
	const bool NearGoal = GoalDist <= 48.0f;
	const bool VeryNearGoal = GoalDist <= 24.0f;

	auto PushUniqueInt = [&](std::vector<int> &v, int Value) {
		if(std::find(v.begin(), v.end(), Value) == v.end())
			v.push_back(Value);
	};

	auto PushUniqueFloat = [&](std::vector<float> &v, float Value) {
		for(float Existing : v)
		{
			if(std::fabs(Existing - Value) < 0.0001f)
				return;
		}
		v.push_back(Value);
	};

	auto DownAngle = [&](int Dir) {
		if(Dir < 0)
			return NormalizeAngle(3.0f * RL_PI / 4.0f);
		if(Dir > 0)
			return NormalizeAngle(RL_PI / 4.0f);
		return NormalizeAngle(RL_PI / 2.0f);
	};

	auto Make = [&]() {
		CTasRLMacroAction M;
		M.m_Ticks = 6;
		M.m_DirectionA = 0;
		M.m_DirectionB = 0;
		M.m_SwitchTick = -1;
		M.m_JumpTick = -1;
		M.m_HookStartTick = -1;
		M.m_HookStopTick = -1;
		M.m_AngleA = TargetAngle;
		M.m_AngleB = TargetAngle;
		M.m_AngleSwitchTick = -1;
		M.m_Fire = false;
		M.m_FireStartTick = -1;
		M.m_FireStopTick = -1;
		M.m_WantedWeapon = 0;
		return M;
	};

	auto BaseMoveAngle = [&](int Dir) {
		if(NeedUp)
			return SlightUpAngle(Dir);
		if(NeedDown && !Grounded)
			return DownAngle(Dir);
		return TargetAngle;
	};

	auto BaseHookAngle = [&](int Dir) {
		if(NeedUp || Falling)
			return UpAngle(Dir);
		if(NeedDown && !Grounded)
			return DownAngle(Dir);
		return TargetAngle;
	};

	int BaseTicks = 0;
	if(GoalDist <= 24.0f)
		BaseTicks = 1;
	else if(GoalDist <= 64.0f)
		BaseTicks = 2;
	else if(GoalDist <= 128.0f)
		BaseTicks = 4;
	else if(GoalDist <= 256.0f)
		BaseTicks = 6;
	else if(GoalDist <= 512.0f)
		BaseTicks = 8;
	else
		BaseTicks = 10;

	if(NeedUp || Falling || Rising)
		BaseTicks = std::min(12, BaseTicks + 2);
	if(Speed < 1.0f && GoalDist > 96.0f)
		BaseTicks = std::min(12, BaseTicks + 1);
	if(VeryNearGoal)
		BaseTicks = std::min(BaseTicks, 3);

	std::vector<int> vMoveTicks;
	for(int DT : {-2, 0, 2})
	{
		const int T = std::clamp(BaseTicks + DT, 1, 12);
		PushUniqueInt(vMoveTicks, T);
	}
	if(NearGoal)
	{
		PushUniqueInt(vMoveTicks, 1);
		PushUniqueInt(vMoveTicks, 2);
		PushUniqueInt(vMoveTicks, 3);
	}
	std::sort(vMoveTicks.begin(), vMoveTicks.end());

	std::vector<int> vDirs;
	PushUniqueInt(vDirs, GoalDir);
	PushUniqueInt(vDirs, VelDir);
	PushUniqueInt(vDirs, 0);
	PushUniqueInt(vDirs, -1);
	PushUniqueInt(vDirs, 1);
	if(BrakeDir != 0 && GoalDist <= 128.0f)
		PushUniqueInt(vDirs, BrakeDir);

	std::vector<float> vMoveAngleOffsets;
	PushUniqueFloat(vMoveAngleOffsets, 0.0f);
	PushUniqueFloat(vMoveAngleOffsets, -0.18f);
	PushUniqueFloat(vMoveAngleOffsets, 0.18f);
	if(NeedUp || Falling)
	{
		PushUniqueFloat(vMoveAngleOffsets, -0.35f);
		PushUniqueFloat(vMoveAngleOffsets, 0.35f);
	}

	for(int Dir : vDirs)
	{
		const bool IdleLike = Dir == 0;
		if(IdleLike && GoalDist > 96.0f && !NeedUp && !NeedDown && BrakeDir == 0)
			continue;

		std::vector<float> vAngles;
		const float MoveBase = BaseMoveAngle(Dir);
		for(float Offset : vMoveAngleOffsets)
			PushUniqueFloat(vAngles, NormalizeAngle(MoveBase + Offset));

		if(NeedUp)
		{
			PushUniqueFloat(vAngles, UpAngle(Dir));
			PushUniqueFloat(vAngles, SlightUpAngle(Dir));
		}
		if(NeedDown && !Grounded)
			PushUniqueFloat(vAngles, DownAngle(Dir));
		PushUniqueFloat(vAngles, TargetAngle);

		for(int Ticks : vMoveTicks)
		{
			if(IdleLike && Ticks > 4 && GoalDist > 64.0f)
				continue;

			for(float Angle : vAngles)
			{
				CTasRLMacroAction M = Make();
				M.m_Ticks = Ticks;
				M.m_DirectionA = Dir;
				M.m_AngleA = Angle;
				AddMacro(vOut, M);
			}
		}
	}

	if(GoalDir != 0 && VelDir != 0 && GoalDir != VelDir)
	{
		for(int Ticks : vMoveTicks)
		{
			if(Ticks < 4)
				continue;

			for(int SwitchTick : {std::max(1, Ticks / 3), std::max(1, Ticks / 2)})
			{
				CTasRLMacroAction M = Make();
				M.m_Ticks = Ticks;
				M.m_DirectionA = VelDir;
				M.m_DirectionB = GoalDir;
				M.m_SwitchTick = std::clamp(SwitchTick, 1, Ticks - 1);
				M.m_AngleA = BaseMoveAngle(VelDir);
				M.m_AngleB = BaseMoveAngle(GoalDir);
				M.m_AngleSwitchTick = M.m_SwitchTick;
				AddMacro(vOut, M);
			}
		}
	}

	if(CanJump)
	{
		std::vector<int> vJumpTicks;
		PushUniqueInt(vJumpTicks, 0);
		PushUniqueInt(vJumpTicks, 1);
		if(NeedUp || Falling)
			PushUniqueInt(vJumpTicks, 2);

		std::vector<int> vJumpMacroTicks;
		for(int T : vMoveTicks)
			PushUniqueInt(vJumpMacroTicks, std::clamp(T + 1, 2, 12));
		if(NeedUp)
			PushUniqueInt(vJumpMacroTicks, std::clamp(BaseTicks + 3, 3, 12));
		std::sort(vJumpMacroTicks.begin(), vJumpMacroTicks.end());

		for(int Dir : vDirs)
		{
			for(int Ticks : vJumpMacroTicks)
			{
				for(int JumpTick : vJumpTicks)
				{
					if(JumpTick >= Ticks)
						continue;

					CTasRLMacroAction M = Make();
					M.m_Ticks = Ticks;
					M.m_DirectionA = Dir;
					M.m_JumpTick = JumpTick;
					M.m_AngleA = NeedUp || Falling ? UpAngle(Dir) : SlightUpAngle(Dir);
					AddMacro(vOut, M);

					if(!Hooked && (NeedUp || Falling || GoalDist > 96.0f))
					{
						CTasRLMacroAction MH = Make();
						MH.m_Ticks = std::max(Ticks, JumpTick + 3);
						MH.m_DirectionA = Dir;
						MH.m_JumpTick = JumpTick;
						MH.m_HookStartTick = std::min(MH.m_Ticks - 1, JumpTick + 1);
						MH.m_HookStopTick = MH.m_Ticks;
						MH.m_AngleA = UpAngle(Dir);
						AddMacro(vOut, MH);
					}
				}
			}
		}
	}

	if(!Hooked)
	{
		std::vector<int> vHookDirs = vDirs;

		std::vector<int> vHookTicks;
		PushUniqueInt(vHookTicks, std::clamp(BaseTicks, 4, 12));
		PushUniqueInt(vHookTicks, std::clamp(BaseTicks + 2, 5, 12));
		if(NeedUp || Falling)
			PushUniqueInt(vHookTicks, std::clamp(BaseTicks + 3, 6, 12));
		std::sort(vHookTicks.begin(), vHookTicks.end());

		for(int Dir : vHookDirs)
		{
			std::vector<float> vAngles;

			PushUniqueFloat(vAngles, BaseHookAngle(Dir));
			PushUniqueFloat(vAngles, TargetAngle);
			PushUniqueFloat(vAngles, NormalizeAngle(TargetAngle - 0.25f));
			PushUniqueFloat(vAngles, NormalizeAngle(TargetAngle + 0.25f));
			PushUniqueFloat(vAngles, NormalizeAngle(TargetAngle - 0.5f));
			PushUniqueFloat(vAngles, NormalizeAngle(TargetAngle + 0.5f));

			if(NeedUp || Falling)
			{
				PushUniqueFloat(vAngles, UpAngle(Dir));
				PushUniqueFloat(vAngles, SlightUpAngle(Dir));
				PushUniqueFloat(vAngles, UpAngle(-1));
				PushUniqueFloat(vAngles, UpAngle(1));
			}

			if(NeedDown && !Grounded)
			{
				PushUniqueFloat(vAngles, DownAngle(Dir));
				PushUniqueFloat(vAngles, DownAngle(-1));
				PushUniqueFloat(vAngles, DownAngle(1));
			}

			if(std::fabs(ToGoal.x) > 32.0f)
			{
				PushUniqueFloat(vAngles, Dir < 0 ? RL_PI : 0.0f);
				PushUniqueFloat(vAngles, Dir < 0 ? NormalizeAngle(3.0f * RL_PI / 4.0f) : NormalizeAngle(RL_PI / 4.0f));
				PushUniqueFloat(vAngles, Dir < 0 ? NormalizeAngle(-3.0f * RL_PI / 4.0f) : NormalizeAngle(-RL_PI / 4.0f));
			}

			for(int Ticks : vHookTicks)
			{
				for(float Angle : vAngles)
				{
					CTasRLMacroAction M = Make();
					M.m_Ticks = Ticks;
					M.m_DirectionA = Dir;
					M.m_HookStartTick = 0;
					M.m_HookStopTick = Ticks;
					M.m_AngleA = Angle;
					AddMacro(vOut, M);

					if(Ticks >= 5)
					{
						CTasRLMacroAction MR = Make();
						MR.m_Ticks = Ticks;
						MR.m_DirectionA = Dir;
						MR.m_HookStartTick = 0;
						MR.m_HookStopTick = std::max(2, Ticks - 2);
						MR.m_AngleA = Angle;
						AddMacro(vOut, MR);
					}
				}
			}
		}
	}
	else
	{
		std::vector<int> vHookedTicks;
		PushUniqueInt(vHookedTicks, 2);
		PushUniqueInt(vHookedTicks, 4);
		PushUniqueInt(vHookedTicks, 6);

		for(int Ticks : vHookedTicks)
		{
			for(float Angle : {TargetAngle, NormalizeAngle(TargetAngle - 0.35f), NormalizeAngle(TargetAngle + 0.35f)})
			{
				CTasRLMacroAction Hold = Make();
				Hold.m_Ticks = Ticks;
				Hold.m_DirectionA = GoalDir;
				Hold.m_HookStartTick = 0;
				Hold.m_HookStopTick = -1;
				Hold.m_AngleA = Angle;
				AddMacro(vOut, Hold);

				CTasRLMacroAction Release = Make();
				Release.m_Ticks = Ticks;
				Release.m_DirectionA = BrakeDir != 0 && GoalDist <= 96.0f ? BrakeDir : GoalDir;
				Release.m_HookStartTick = 0;
				Release.m_HookStopTick = std::min(2, Ticks);
				Release.m_AngleA = Angle;
				AddMacro(vOut, Release);
			}
		}
	}

	if(VeryNearGoal)
	{
		for(int Dir : {0, BrakeDir, GoalDir})
		{
			if(Dir < -1 || Dir > 1)
				continue;

			for(int Ticks : {1, 2, 3})
			{
				CTasRLMacroAction M = Make();
				M.m_Ticks = Ticks;
				M.m_DirectionA = Dir;
				M.m_AngleA = TargetAngle;
				AddMacro(vOut, M);
			}
		}

		if(CanJump)
		{
			CTasRLMacroAction M = Make();
			M.m_Ticks = 2;
			M.m_DirectionA = 0;
			M.m_JumpTick = 0;
			M.m_AngleA = TargetAngle;
			AddMacro(vOut, M);
		}
	}

	PruneMacroActions(State, Goal, vOut);
}

bool CTasRLAgent::SimulateMacro(CTasSimulator &Simulator, const CTasState &Start, const CTasRLMacroAction &Macro, CTasState &OutState,
	std::vector<CTasAction> *pOutActions, std::vector<CTasState> *pOutStates) const
{
	if(!Simulator.IsInitialized() || !Start.m_Alive)
	{
		OutState = Start;
		return false;
	}

	if(pOutActions)
		pOutActions->clear();
	if(pOutStates)
		pOutStates->clear();

	CTasState Cur = Start;

	for(int i = 0; i < std::max(1, Macro.m_Ticks); i++)
	{
		CTasAction A;
		A.m_Direction = (Macro.m_SwitchTick >= 0 && i >= Macro.m_SwitchTick) ? Macro.m_DirectionB : Macro.m_DirectionA;
		A.m_Jump = Macro.m_JumpTick == i;
		A.m_Hook = Macro.m_HookStartTick >= 0 && i >= Macro.m_HookStartTick && (Macro.m_HookStopTick < 0 || i < Macro.m_HookStopTick);
		A.m_TargetAngle = (Macro.m_AngleSwitchTick >= 0 && i >= Macro.m_AngleSwitchTick) ? Macro.m_AngleB : Macro.m_AngleA;
		A.m_Fire = Macro.m_Fire && Macro.m_FireStartTick >= 0 && i >= Macro.m_FireStartTick && (Macro.m_FireStopTick < 0 || i < Macro.m_FireStopTick);
		A.m_WantedWeapon = Macro.m_WantedWeapon;

		Cur = Simulator.Simulate(Cur, A);

		if(pOutActions)
			pOutActions->push_back(A);
		if(pOutStates)
			pOutStates->push_back(Cur);

		if(!Cur.m_Alive)
			break;
		if(Cur.m_DeepFrozen || Cur.m_LiveFrozen)
			break;
	}

	OutState = Cur;
	return true;
}
float CTasRLAgent::Evaluate(const CTasState &State, const vec2 &Goal, const CTasRLMacroAction &Macro, vec2 PathDir, vec2 Waypoint1, vec2 Waypoint2) const
{
	if(!m_Initialized)
		return 0.0f;

	std::vector<float> Features;
	m_Encoder.EncodeStateGoalMacro(State, Goal, Macro, Features, PathDir, Waypoint1, Waypoint2);
	return m_Online.Predict(Features);
}

float CTasRLAgent::EvaluateState(const CTasState &State, const vec2 &Goal, vec2 PathDir, vec2 Waypoint1, vec2 Waypoint2) const
{
	if(!m_Initialized)
		return 0.0f;

	std::vector<CTasRLMacroAction> vCandidates;
	BuildMacroActions(State, Goal, vCandidates);
	if(vCandidates.empty())
		return 0.0f;

	std::vector<float> vScores;
	if(!EvaluateCandidates(State, Goal, vCandidates, vScores, PathDir, Waypoint1, Waypoint2) || vScores.empty())
		return 0.0f;

	float Best = -std::numeric_limits<float>::infinity();
	for(float Score : vScores)
		Best = std::max(Best, Score);

	return std::isfinite(Best) ? Best : 0.0f;
}

bool CTasRLAgent::EvaluateCandidates(const CTasState &State, const vec2 &Goal, const std::vector<CTasRLMacroAction> &vCandidates, std::vector<float> &vOutScores, vec2 PathDir, vec2 Waypoint1, vec2 Waypoint2) const
{
	vOutScores.clear();

	if(!m_Initialized || vCandidates.empty())
		return false;

	std::vector<float> StateGoal;
	m_Encoder.EncodeStateGoal(State, Goal, StateGoal, PathDir, Waypoint1, Waypoint2);

	if((int)StateGoal.size() != m_Encoder.StateGoalFeatureSize())
		return false;

	const int FullSize = m_Encoder.FeatureSize();

	std::vector<std::vector<float>> vInputs;
	vInputs.reserve(vCandidates.size());

	std::vector<float> MacroPart;

	for(const auto &Macro : vCandidates)
	{
		m_Encoder.EncodeMacro(Macro, MacroPart);

		vInputs.emplace_back();
		std::vector<float> &Features = vInputs.back();
		Features.reserve((size_t)FullSize);
		Features.insert(Features.end(), StateGoal.begin(), StateGoal.end());
		Features.insert(Features.end(), MacroPart.begin(), MacroPart.end());
	}

	m_Online.PredictBatch(vInputs, vOutScores);
	return vOutScores.size() == vCandidates.size();
}

bool CTasRLAgent::SelectMacro(const CTasState &State, const vec2 &Goal, const std::vector<CTasRLMacroAction> &vCandidates, CTasRLMacroAction &OutMacro, bool Explore, vec2 PathDir, vec2 Waypoint1, vec2 Waypoint2)
{
	if(!m_Initialized || vCandidates.empty())
		return false;

	if(Explore)
	{
		std::uniform_real_distribution<float> Chance(0.0f, 1.0f);
		if(Chance(m_Rng) < m_CurrentEpsilon)
		{
			std::uniform_int_distribution<int> Pick(0, (int)vCandidates.size() - 1);
			OutMacro = vCandidates[(size_t)Pick(m_Rng)];
			return true;
		}
	}

	std::vector<float> vScores;
	if(!EvaluateCandidates(State, Goal, vCandidates, vScores, PathDir, Waypoint1, Waypoint2))
		return false;

	float BestScore = -std::numeric_limits<float>::infinity();
	size_t BestIndex = 0;

	for(size_t i = 0; i < vScores.size(); i++)
	{
		if(vScores[i] > BestScore)
		{
			BestScore = vScores[i];
			BestIndex = i;
		}
	}

	OutMacro = vCandidates[BestIndex];
	return true;
}

void CTasRLAgent::Remember(const CTasState &State, const vec2 &Goal, const CTasRLMacroAction &Action, float Reward, const CTasState &NextState, bool Done,
	vec2 PathDir, const vec2 &NextGoal, vec2 NextPathDir,
	vec2 Waypoint1, vec2 Waypoint2,
	vec2 NextWaypoint1, vec2 NextWaypoint2)
{
	if(!m_Initialized)
		return;

	if(length(PathDir) > 0.0001f)
		PathDir = normalize(PathDir);
	if(length(NextPathDir) > 0.0001f)
		NextPathDir = normalize(NextPathDir);

	CTasRLTransition T;
	T.m_State = State;
	T.m_Goal = Goal;
	T.m_NextGoal = NextGoal;
	T.m_PathDir = PathDir;
	T.m_NextPathDir = NextPathDir;
	T.m_Waypoint1 = Waypoint1;
	T.m_Waypoint2 = Waypoint2;
	T.m_NextWaypoint1 = NextWaypoint1;
	T.m_NextWaypoint2 = NextWaypoint2;
	T.m_Action = Action;
	T.m_Reward = Reward;
	T.m_NextState = NextState;
	T.m_Done = Done;
	m_Replay.Push(T);
}

bool CTasRLAgent::TrainStep()
{
	if(!m_Initialized || m_Replay.Size() < (size_t)std::max(1, m_Config.m_WarmupTransitions))
		return false;

	std::vector<CTasRLTransition> vBatch;
	if(!m_Replay.Sample((size_t)std::max(1, m_Config.m_BatchSize), vBatch))
		return false;

	std::vector<std::vector<float>> vInputs;
	std::vector<float> vTargets;
	vInputs.reserve(vBatch.size());
	vTargets.reserve(vBatch.size());

	std::vector<float> CurFeatures;
	std::vector<float> NextStateGoal;
	std::vector<float> MacroPart;
	std::vector<std::vector<float>> vNextInputs;
	std::vector<float> vNextOnlineScores;
	std::vector<float> vNextTargetScores;
	std::vector<CTasRLMacroAction> vNextCandidates;

	for(const auto &T : vBatch)
	{
		m_Encoder.EncodeStateGoalMacro(T.m_State, T.m_Goal, T.m_Action, CurFeatures, T.m_PathDir, T.m_Waypoint1, T.m_Waypoint2);
		if((int)CurFeatures.size() != m_Online.InputSize())
			continue;

		float Target = T.m_Reward;

		if(!T.m_Done && T.m_NextState.m_Alive)
		{
			vNextCandidates.clear();
			BuildMacroActions(T.m_NextState, T.m_NextGoal, vNextCandidates);

			if(!vNextCandidates.empty())
			{
				if(m_Config.m_ActionSampleCount > 0 && (int)vNextCandidates.size() > m_Config.m_ActionSampleCount)
				{
					std::shuffle(vNextCandidates.begin(), vNextCandidates.end(), m_Rng);
					vNextCandidates.resize((size_t)m_Config.m_ActionSampleCount);
				}

				m_Encoder.EncodeStateGoal(T.m_NextState, T.m_NextGoal, NextStateGoal, T.m_NextPathDir, T.m_NextWaypoint1, T.m_NextWaypoint2);

				vNextInputs.clear();
				vNextInputs.reserve(vNextCandidates.size());

				for(const auto &NextMacro : vNextCandidates)
				{
					m_Encoder.EncodeMacro(NextMacro, MacroPart);

					vNextInputs.emplace_back();
					std::vector<float> &Input = vNextInputs.back();
					Input.reserve(NextStateGoal.size() + MacroPart.size());
					Input.insert(Input.end(), NextStateGoal.begin(), NextStateGoal.end());
					Input.insert(Input.end(), MacroPart.begin(), MacroPart.end());
				}

				vNextOnlineScores.clear();
				vNextTargetScores.clear();
				m_Online.PredictBatch(vNextInputs, vNextOnlineScores);
				m_Target.PredictBatch(vNextInputs, vNextTargetScores);

				if(vNextOnlineScores.size() == vNextInputs.size() && vNextTargetScores.size() == vNextInputs.size() && !vNextInputs.empty())
				{
					size_t BestIndex = 0;
					float BestOnline = vNextOnlineScores[0];

					for(size_t i = 1; i < vNextOnlineScores.size(); i++)
					{
						if(vNextOnlineScores[i] > BestOnline)
						{
							BestOnline = vNextOnlineScores[i];
							BestIndex = i;
						}
					}

					const float BestNext = vNextTargetScores[BestIndex];
					if(std::isfinite(BestNext))
						Target += m_Config.m_Gamma * BestNext;
				}
			}
		}

		vInputs.push_back(CurFeatures);
		vTargets.push_back(Target);
	}

	if(vInputs.empty())
		return false;

	m_Online.TrainBatch(vInputs, vTargets, m_Config.m_LearningRate);

	if(m_Config.m_TargetBlend >= 1.0f)
		m_Target.CopyFrom(m_Online);
	else if(m_Config.m_TargetBlend > 0.0f)
		m_Target.SoftUpdateFrom(m_Online, m_Config.m_TargetBlend);
	else if(m_Config.m_TargetSyncInterval > 0)
	{
		m_TargetSyncCounter++;
		if(m_TargetSyncCounter >= m_Config.m_TargetSyncInterval)
		{
			m_Target.CopyFrom(m_Online);
			m_TargetSyncCounter = 0;
		}
	}

	m_TrainingSteps++;
	AdvanceEpsilon();
	return true;
}

size_t CTasRLAgent::ReplaySize() const
{
	return m_Replay.Size();
}

float CTasRLAgent::Epsilon() const
{
	return m_CurrentEpsilon;
}

void CTasRLAgent::SetEpsilon(float Epsilon)
{
	m_CurrentEpsilon = ClampFloat(Epsilon, 0.0f, 1.0f);
}

void CTasRLAgent::AdvanceEpsilon()
{
	if(m_Config.m_EpsilonDecaySteps <= 0)
	{
		m_CurrentEpsilon = m_Config.m_EpsilonEnd;
		return;
	}

	const float T = ClampFloat((float)m_TrainingSteps / (float)m_Config.m_EpsilonDecaySteps, 0.0f, 1.0f);
	m_CurrentEpsilon = m_Config.m_EpsilonStart + (m_Config.m_EpsilonEnd - m_Config.m_EpsilonStart) * T;
}

bool CTasRLAgent::SaveModel(const char *pFilename) const
{
	return m_Online.Save(pFilename);
}

bool CTasRLAgent::LoadModel(const char *pFilename)
{
	if(!m_Online.Load(pFilename))
		return false;

	m_Target.CopyFrom(m_Online);
	m_Initialized = m_Online.IsInitialized() && m_Target.IsInitialized();
	return m_Initialized;
}