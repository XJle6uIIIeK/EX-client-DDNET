#include "agent.h"

#include "game/collision.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <iostream>

namespace
{
constexpr float PI = 3.14159265358979323846f;
constexpr float TWO_PI = 2.0f * PI;

// ----------------------------------------------------------------------------
// Helper: clamp a value to [MinV, MaxV]
// ----------------------------------------------------------------------------
float ClampF(float V, float MinV, float MaxV)
{
	return std::max(MinV, std::min(V, MaxV));
}

// ----------------------------------------------------------------------------
// Helper: quantize angle to 11-bit steps (0..2047 maps to 0..2*PI)
// ----------------------------------------------------------------------------
float AngleStepQuantize(float A)
{
	const float Step = TWO_PI / 2048.0f;
	return std::round(A / Step) * Step;
}

// ----------------------------------------------------------------------------
// Helper: deterministic hash seed from state + goal
// ----------------------------------------------------------------------------
uint64_t HashMix64(uint64_t H, uint64_t V)
{
	return H ^ (V + 0x9e3779b97f4a7c15ull + (H << 6) + (H >> 2));
}

uint32_t QuantSeedFloat(float V, float Scale)
{
	return (uint32_t)std::lround(V * Scale);
}

uint32_t MacroSeed(const tas::CState &State, const vec2 &Goal, int Seed)
{
	uint64_t H = 1469598103934665603ull;
	H = HashMix64(H, QuantSeedFloat(State.m_Pos.x, 0.25f));
	H = HashMix64(H, QuantSeedFloat(State.m_Pos.y, 0.25f));
	H = HashMix64(H, QuantSeedFloat(State.m_Vel.x, 4.0f));
	H = HashMix64(H, QuantSeedFloat(State.m_Vel.y, 4.0f));
	H = HashMix64(H, (uint32_t)State.m_HookState);
	H = HashMix64(H, (uint32_t)State.m_HookTick);
	H = HashMix64(H, (uint32_t)State.m_Jumped);
	H = HashMix64(H, (uint32_t)State.m_Jumps);
	H = HashMix64(H, (uint32_t)State.m_Grounded);
	H = HashMix64(H, (uint32_t)State.m_ActiveWeapon);
	H = HashMix64(H, QuantSeedFloat(Goal.x, 0.25f));
	H = HashMix64(H, QuantSeedFloat(Goal.y, 0.25f));
	H = HashMix64(H, (uint32_t)Seed);
	return (uint32_t)(H ^ (H >> 32));
}

// ----------------------------------------------------------------------------
// Helper: compute hash of switch states for cache key
// ----------------------------------------------------------------------------
uint64_t HashSwitchStates(const std::vector<tas::CSwitchState> &vStates)
{
	uint64_t H = 1469598103934665603ull;
	for(const auto &S : vStates)
	{
		H = HashMix64(H, (uint32_t)S.m_Number);
		H = HashMix64(H, S.m_Active ? 1ull : 0ull);
	}
	return H;
}

} // anonymous namespace

namespace tas
{

// ============================================================================
// Construction / Initialization
// ============================================================================

CAgent::CAgent() :
	m_Initialized(false),
	m_CurrentEpsilon(1.0f),
	m_DecisionSteps(0)
{
}

void CAgent::Init(CCollision *pCollision, const CAgentConfig &Config)
{
	m_Config = Config;
	m_pCollision = pCollision;
	m_Initialized = (pCollision != nullptr);
	m_DecisionSteps = 0;
	m_CurrentEpsilon = m_Config.m_EpsilonStart;
}

// ============================================================================
// Private helpers
// ============================================================================

int CAgent::SignDir(float V, float Eps) const
{
	if(V > Eps)
		return 1;
	if(V < -Eps)
		return -1;
	return 0;
}

float CAgent::NormalizeAngle(float A) const
{
	while(A > PI)
		A -= TWO_PI;
	while(A < -PI)
		A += TWO_PI;
	return A;
}

// ============================================================================
// BuildMacroActions -- template-based macro generation
// ============================================================================
//
// Strategy:
//   1. Determine contextual booleans (grounded, hooked, falling, etc.)
//   2. Build weighted direction pool and sample from it
//   3. Generate template macros (deterministic skeletons) for common patterns
//   4. Generate stochastic macros (with noise) to fill the budget
//   5. Prune & deduplicate via PruneMacroActions
//
// Coefficients are documented inline.
// ============================================================================

void CAgent::BuildMacroActions(const CState &State, const vec2 &Goal,
	std::vector<CMacroAction> &vOut, int MaxCountOverride) const
{
	vOut.clear();

	if(!State.m_Alive || !m_Initialized)
		return;

	// --- Contextual analysis ---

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
	const bool VeryNearGoal = GoalDist <= 24.0f;

	const int ForwardDir = GoalDir != 0 ? GoalDir : VelDir;
	const int AltForwardDir = ForwardDir == 0 ? 1 : ForwardDir;

	// --- Angle helpers ---

	auto UpAngle = [this](int Dir) -> float {
		if(Dir < 0)
			return NormalizeAngle(-3.0f * PI / 4.0f);
		if(Dir > 0)
			return NormalizeAngle(-PI / 4.0f);
		return NormalizeAngle(-PI / 2.0f);
	};

	auto DownAngle = [this](int Dir) -> float {
		if(Dir < 0)
			return NormalizeAngle(3.0f * PI / 4.0f);
		if(Dir > 0)
			return NormalizeAngle(PI / 4.0f);
		return NormalizeAngle(PI / 2.0f);
	};

	auto BaseAngle = [&](int Dir) -> float {
		if(NeedUp || Falling)
			return UpAngle(Dir);
		if(NeedDown && !Grounded)
			return DownAngle(Dir);
		return TargetAngle;
	};

	// --- RNG setup ---

	std::mt19937 Rng(MacroSeed(State, Goal, m_Config.m_Seed));
	std::uniform_real_distribution<float> U01(0.0f, 1.0f);

	auto RandInt = [&](int A, int B) -> int {
		if(A > B)
			std::swap(A, B);
		std::uniform_int_distribution<int> Dist(A, B);
		return Dist(Rng);
	};

	auto SampleNoise = [&](float Scale) -> float {
		return (U01(Rng) - U01(Rng)) * Scale;
	};

	// --- Direction pool ---

	struct SDirEntry
	{
		int m_Dir;
		float m_Weight;
	};
	std::vector<SDirEntry> vDirPool;

	auto AddDir = [&](int Dir, float Weight) {
		if(Dir < -1 || Dir > 1 || Weight <= 0.0f)
			return;
		for(auto &E : vDirPool)
		{
			if(E.m_Dir == Dir)
			{
				E.m_Weight += Weight;
				return;
			}
		}
		vDirPool.push_back({Dir, Weight});
	};

	// Weighted direction sampling:
	//   GoalDir  -- strongest bias (we want to move toward target)
	//   VelDir   -- moderate bias (keep momentum)
	//   0        -- low weight for far goal, higher for near (hover)
	//   +/-1     -- exploration
	//   BrakeDir -- deceleration when near goal

	AddDir(GoalDir, 2.6f);
	AddDir(VelDir, 1.4f);
	AddDir(0, GoalDist > 96.0f ? 0.15f : 0.65f);
	AddDir(-1, 0.5f);
	AddDir(1, 0.5f);
	if(BrakeDir != 0 && GoalDist < 160.0f)
		AddDir(BrakeDir, 1.0f);

	auto PickDir = [&]() -> int {
		if(vDirPool.empty())
			return 0;
		float Sum = 0.0f;
		for(const auto &E : vDirPool)
			Sum += E.m_Weight;
		float R = U01(Rng) * std::max(0.0001f, Sum);
		for(const auto &E : vDirPool)
		{
			R -= E.m_Weight;
			if(R <= 0.0f)
				return E.m_Dir;
		}
		return vDirPool.back().m_Dir;
	};

	// --- Tick sampling ---
	// Base tick count depends on distance to goal; closer = fewer ticks.

	auto SampleTicks = [&]() -> int {
		int BaseTicks = 0;
		if(GoalDist <= 24.0f)
			BaseTicks = 1;
		else if(GoalDist <= 64.0f)
			BaseTicks = 3;
		else if(GoalDist <= 128.0f)
			BaseTicks = 5;
		else if(GoalDist <= 256.0f)
			BaseTicks = 8;
		else if(GoalDist <= 512.0f)
			BaseTicks = 10;
		else
			BaseTicks = 12;

		if(NeedUp || Falling || Rising)
			BaseTicks = std::min(20, BaseTicks + 2);
		if(Speed < 1.0f && GoalDist > 96.0f)
			BaseTicks = std::min(20, BaseTicks + 2);
		if(VeryNearGoal)
			BaseTicks = std::min(BaseTicks, 4);

		const int MinTicks = std::max(VeryNearGoal ? 1 : 3, BaseTicks - 2);
		const int MaxTicks = std::min(20, BaseTicks + 4);
		return RandInt(MinTicks, MaxTicks);
	};

	// --- Weapon selection ---

	auto PickWeapon = [&]() -> int {
		std::vector<int> vWeps;
		for(int i = 0; i < NUM_WEAPONS; i++)
		{
			if(State.m_aWeapons[i])
				vWeps.push_back(i);
		}
		if(vWeps.empty())
			return 0;
		// 85% chance to stay on current weapon for stability
		if(U01(Rng) < 0.85f)
			return std::clamp(State.m_ActiveWeapon, 0, NUM_WEAPONS - 1);
		return vWeps[(size_t)RandInt(0, (int)vWeps.size() - 1)];
	};

	// --- AddMacro helper (adds with dedup and validation) ---

	auto AddMacro = [&](CMacroAction &M) {
		// Validate & clamp fields
		M.m_Ticks = std::clamp(M.m_Ticks, 1, 20);
		M.m_DirectionA = std::clamp(M.m_DirectionA, -1, 1);
		M.m_DirectionB = std::clamp(M.m_DirectionB, -1, 1);

		// SwitchTick validation
		if(M.m_SwitchTick < 0 || M.m_SwitchTick >= M.m_Ticks)
		{
			M.m_SwitchTick = -1;
			M.m_DirectionB = M.m_DirectionA;
		}

		// JumpTick validation
		if(M.m_JumpTick < 0 || M.m_JumpTick >= M.m_Ticks)
			M.m_JumpTick = -1;

		// Hook tick validation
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

		// Angle switch tick validation
		if(M.m_AngleSwitchTick < 0 || M.m_AngleSwitchTick >= M.m_Ticks)
		{
			M.m_AngleSwitchTick = -1;
			M.m_AngleB = M.m_AngleA;
		}

		// Quantize angles
		M.m_AngleA = AngleStepQuantize(NormalizeAngle(M.m_AngleA));
		M.m_AngleB = AngleStepQuantize(NormalizeAngle(M.m_AngleB));

		// Fire validation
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

		// Dedup
		for(const auto &Existing : vOut)
		{
			if(Existing == M)
				return;
		}
		vOut.push_back(M);
	};

	// --- Template generation ---
	// Deterministic macro templates for common movement patterns.

	const int MaxCount = std::max(1, MaxCountOverride > 0 ? MaxCountOverride : m_Config.m_MaxMacroCount);
	const int MaxAttempts = MaxCount * 8;

	const int aRunTicks[] = {4, 8, 12, 16, 20};
	const int aNearTicks[] = {1, 2, 4, 6};

	// -- Template 1: Forward running macros (constant direction, no special actions)
	for(int Tick : aRunTicks)
	{
		CMacroAction M;
		M.m_Ticks = Tick;
		M.m_DirectionA = ForwardDir;
		M.m_DirectionB = ForwardDir;
		M.m_SwitchTick = -1;
		M.m_JumpTick = -1;
		M.m_HookStartTick = -1;
		M.m_HookStopTick = -1;
		M.m_AngleA = BaseAngle(ForwardDir);
		M.m_AngleB = BaseAngle(ForwardDir);
		M.m_AngleSwitchTick = -1;
		M.m_Fire = false;
		M.m_WantedWeapon = PickWeapon();
		AddMacro(M);
	}

	// -- Template 2: Idle macros (stop in place)
	for(int Tick : aRunTicks)
	{
		CMacroAction M;
		M.m_Ticks = Tick;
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
		M.m_WantedWeapon = PickWeapon();
		AddMacro(M);
	}

	// -- Template 3: Both-direction run when goal direction is ambiguous
	if(GoalDir == 0)
	{
		for(int Tick : aRunTicks)
		{
			// Left
			CMacroAction M;
			M.m_Ticks = Tick;
			M.m_DirectionA = -1;
			M.m_DirectionB = -1;
			M.m_SwitchTick = -1;
			M.m_JumpTick = -1;
			M.m_HookStartTick = -1;
			M.m_HookStopTick = -1;
			M.m_AngleA = BaseAngle(-1);
			M.m_AngleB = BaseAngle(-1);
			M.m_AngleSwitchTick = -1;
			M.m_Fire = false;
			M.m_WantedWeapon = PickWeapon();
			AddMacro(M);

			// Right
			M.m_DirectionA = 1;
			M.m_DirectionB = 1;
			M.m_AngleA = BaseAngle(1);
			M.m_AngleB = BaseAngle(1);
			AddMacro(M);
		}
	}

	// -- Template 4: Braking macros (decelerate toward goal)
	if(BrakeDir != 0)
	{
		// Brake then stop
		{
			CMacroAction M;
			M.m_Ticks = 4;
			M.m_DirectionA = BrakeDir;
			M.m_DirectionB = 0;
			M.m_SwitchTick = 2;
			M.m_JumpTick = -1;
			M.m_HookStartTick = -1;
			M.m_HookStopTick = -1;
			M.m_AngleA = BaseAngle(BrakeDir);
			M.m_AngleB = TargetAngle;
			M.m_AngleSwitchTick = 2;
			M.m_Fire = false;
			M.m_WantedWeapon = PickWeapon();
			AddMacro(M);
		}
		// Brake then go forward
		{
			CMacroAction M;
			M.m_Ticks = 7;
			M.m_DirectionA = BrakeDir;
			M.m_DirectionB = GoalDir;
			M.m_SwitchTick = 3;
			M.m_JumpTick = -1;
			M.m_HookStartTick = -1;
			M.m_HookStopTick = -1;
			M.m_AngleA = BaseAngle(BrakeDir);
			M.m_AngleB = BaseAngle(GoalDir);
			M.m_AngleSwitchTick = 3;
			M.m_Fire = false;
			M.m_WantedWeapon = PickWeapon();
			AddMacro(M);
		}
	}

	// -- Template 5: Momentum redirect (velocity dir -> goal dir)
	if(VelDir != 0 && GoalDir != 0 && VelDir != GoalDir)
	{
		CMacroAction M;
		M.m_Ticks = 8;
		M.m_DirectionA = VelDir;
		M.m_DirectionB = GoalDir;
		M.m_SwitchTick = 2;
		M.m_JumpTick = -1;
		M.m_HookStartTick = -1;
		M.m_HookStopTick = -1;
		M.m_AngleA = BaseAngle(VelDir);
		M.m_AngleB = BaseAngle(GoalDir);
		M.m_AngleSwitchTick = 2;
		M.m_Fire = false;
		M.m_WantedWeapon = PickWeapon();
		AddMacro(M);
	}

	// -- Template 6: Jump macros
	if(CanJump)
	{
		const int aJumpTickVals[] = {6, 10, 12};
		for(int Tick : aJumpTickVals)
		{
			CMacroAction M;
			M.m_Ticks = Tick;
			M.m_DirectionA = ForwardDir;
			M.m_DirectionB = ForwardDir;
			M.m_SwitchTick = -1;
			M.m_JumpTick = 0;
			M.m_HookStartTick = -1;
			M.m_HookStopTick = -1;
			M.m_Fire = false;

			// Up-angle for the longest jump
			if(Tick >= 12)
			{
				M.m_AngleA = UpAngle(ForwardDir);
				M.m_AngleB = UpAngle(ForwardDir);
			}
			else
			{
				M.m_AngleA = BaseAngle(ForwardDir);
				M.m_AngleB = BaseAngle(ForwardDir);
			}
			M.m_AngleSwitchTick = -1;
			M.m_WantedWeapon = PickWeapon();
			AddMacro(M);
		}
	}

	// -- Template 7: Hook macros (for going up or when falling)
	if(NeedUp || Falling || Hooked)
	{
		const float aHookAngles[] = {
			UpAngle(ForwardDir),
			NormalizeAngle(UpAngle(ForwardDir) - 0.35f),
			NormalizeAngle(UpAngle(ForwardDir) + 0.35f),
			TargetAngle};

		for(float Angle : aHookAngles)
		{
			// Hook + jump start, hold hook
			{
				CMacroAction M;
				M.m_Ticks = 8;
				M.m_DirectionA = ForwardDir;
				M.m_DirectionB = ForwardDir;
				M.m_SwitchTick = -1;
				M.m_JumpTick = CanJump ? 0 : -1;
				M.m_HookStartTick = 0;
				M.m_HookStopTick = 6;
				M.m_AngleA = Angle;
				M.m_AngleB = Angle;
				M.m_AngleSwitchTick = -1;
				M.m_Fire = false;
				M.m_WantedWeapon = PickWeapon();
				AddMacro(M);
			}
			// Hook continuous
			{
				CMacroAction M;
				M.m_Ticks = 12;
				M.m_DirectionA = ForwardDir;
				M.m_DirectionB = ForwardDir;
				M.m_SwitchTick = -1;
				M.m_JumpTick = CanJump ? 0 : -1;
				M.m_HookStartTick = 0;
				M.m_HookStopTick = -1;
				M.m_AngleA = Angle;
				M.m_AngleB = Angle;
				M.m_AngleSwitchTick = -1;
				M.m_Fire = false;
				M.m_WantedWeapon = PickWeapon();
				AddMacro(M);
			}
			// Hook late start (short hold)
			{
				CMacroAction M;
				M.m_Ticks = 14;
				M.m_DirectionA = ForwardDir;
				M.m_DirectionB = ForwardDir;
				M.m_SwitchTick = -1;
				M.m_JumpTick = -1;
				M.m_HookStartTick = 1;
				M.m_HookStopTick = 8;
				M.m_AngleA = Angle;
				M.m_AngleB = Angle;
				M.m_AngleSwitchTick = -1;
				M.m_Fire = false;
				M.m_WantedWeapon = PickWeapon();
				AddMacro(M);
			}
		}
	}

	// -- Template 8: Fast-fall macros (aim down to descend quickly)
	if(NeedDown && !Grounded)
	{
		const float Down = DownAngle(ForwardDir);

		{
			CMacroAction M;
			M.m_Ticks = 6;
			M.m_DirectionA = ForwardDir;
			M.m_DirectionB = ForwardDir;
			M.m_SwitchTick = -1;
			M.m_JumpTick = -1;
			M.m_HookStartTick = 0;
			M.m_HookStopTick = 3;
			M.m_AngleA = Down;
			M.m_AngleB = Down;
			M.m_AngleSwitchTick = -1;
			M.m_Fire = false;
			M.m_WantedWeapon = PickWeapon();
			AddMacro(M);
		}
		{
			CMacroAction M;
			M.m_Ticks = 10;
			M.m_DirectionA = ForwardDir;
			M.m_DirectionB = ForwardDir;
			M.m_SwitchTick = -1;
			M.m_JumpTick = -1;
			M.m_HookStartTick = 0;
			M.m_HookStopTick = 5;
			M.m_AngleA = Down;
			M.m_AngleB = Down;
			M.m_AngleSwitchTick = -1;
			M.m_Fire = false;
			M.m_WantedWeapon = PickWeapon();
			AddMacro(M);
		}
	}

	// -- Template 9: Very-near-goal precision macros
	if(VeryNearGoal)
	{
		for(int Tick : aNearTicks)
		{
			CMacroAction M;
			M.m_Ticks = Tick;
			M.m_DirectionA = GoalDir;
			M.m_DirectionB = GoalDir;
			M.m_SwitchTick = -1;
			M.m_JumpTick = CanJump && NeedUp ? 0 : -1;
			M.m_HookStartTick = -1;
			M.m_HookStopTick = -1;
			M.m_AngleA = TargetAngle;
			M.m_AngleB = TargetAngle;
			M.m_AngleSwitchTick = -1;
			M.m_Fire = false;
			M.m_WantedWeapon = PickWeapon();
			AddMacro(M);

			M.m_DirectionA = 0;
			M.m_DirectionB = 0;
			AddMacro(M);
		}
	}

	// --- Stochastic generation ---
	// Fill remaining budget with randomized macros sampled from the pools.

	for(int Attempt = 0; Attempt < MaxAttempts && (int)vOut.size() < MaxCount; Attempt++)
	{
		CMacroAction M;
		M.m_Ticks = SampleTicks();
		M.m_DirectionA = PickDir();
		M.m_DirectionB = M.m_DirectionA;
		M.m_SwitchTick = -1;

		// Direction switch
		const float SwitchProb = (GoalDir != 0 && VelDir != 0 && GoalDir != VelDir) ? 0.45f : 0.2f;
		if(M.m_Ticks >= 3 && U01(Rng) < SwitchProb)
		{
			M.m_DirectionB = PickDir();
			if(M.m_DirectionB != M.m_DirectionA)
				M.m_SwitchTick = RandInt(1, M.m_Ticks - 1);
		}

		// Jump
		M.m_JumpTick = -1;
		if(CanJump)
		{
			const float JumpProb = NeedUp ? 0.65f : (GoalDist > 96.0f ? 0.35f : 0.15f);
			if(U01(Rng) < JumpProb)
				M.m_JumpTick = RandInt(0, std::min(2, M.m_Ticks - 1));
		}

		// Hook
		M.m_HookStartTick = -1;
		M.m_HookStopTick = -1;
		{
			float HookProb = Hooked ? 0.4f : (NeedUp || Falling ? 0.6f : (GoalDist > 128.0f ? 0.35f : 0.2f));
			if(U01(Rng) < HookProb && M.m_Ticks >= 2)
			{
				M.m_HookStartTick = RandInt(0, std::min(2, M.m_Ticks - 1));
				const bool Hold = Hooked ? (U01(Rng) < 0.6f) : (U01(Rng) < 0.35f);
				if(Hold)
					M.m_HookStopTick = -1; // hold until end
				else
					M.m_HookStopTick = RandInt(std::max(M.m_HookStartTick + 1, 1), M.m_Ticks);
			}
		}

		// Angle
		const float AngleNoiseScale = NeedUp || Falling ? 0.45f : (GoalDist > 256.0f ? 0.3f : 0.2f);
		M.m_AngleA = NormalizeAngle(BaseAngle(M.m_DirectionA) + SampleNoise(AngleNoiseScale));
		M.m_AngleB = M.m_AngleA;
		M.m_AngleSwitchTick = -1;

		const float AngleSwitchProb = (M.m_SwitchTick >= 0) ? 0.8f : 0.3f;
		if(M.m_Ticks >= 2 && U01(Rng) < AngleSwitchProb)
		{
			M.m_AngleB = NormalizeAngle(BaseAngle(M.m_DirectionB) + SampleNoise(AngleNoiseScale * 1.25f));
			M.m_AngleSwitchTick = M.m_SwitchTick >= 0 ? M.m_SwitchTick : RandInt(0, M.m_Ticks - 1);
		}

		// Fire (rarely useful, mostly disabled)
		M.m_Fire = false;
		M.m_FireStartTick = -1;
		M.m_FireStopTick = -1;

		const float FireProb = GoalDist > 256.0f && !Hooked ? 0.05f : 0.02f;
		if(U01(Rng) < FireProb)
		{
			M.m_Fire = true;
			M.m_FireStartTick = 0;
			M.m_FireStopTick = M.m_Ticks;
		}

		M.m_WantedWeapon = PickWeapon();
		AddMacro(M);
	}

	// --- Fallback: ensure at least one macro exists ---
	if(vOut.empty())
	{
		CMacroAction M;
		M.m_Ticks = std::clamp((int)(GoalDist / 64.0f) + 4, 2, 16);
		M.m_DirectionA = GoalDir;
		M.m_DirectionB = GoalDir;
		M.m_SwitchTick = -1;
		M.m_JumpTick = CanJump && NeedUp ? 0 : -1;
		M.m_HookStartTick = -1;
		M.m_HookStopTick = -1;
		M.m_AngleA = TargetAngle;
		M.m_AngleB = TargetAngle;
		M.m_AngleSwitchTick = -1;
		M.m_Fire = false;
		M.m_FireStartTick = -1;
		M.m_FireStopTick = -1;
		M.m_WantedWeapon = PickWeapon();
		AddMacro(M);
	}

	// --- Prune ---
	PruneMacroActions(State, Goal, vOut, MaxCount);
}

// ============================================================================
// PruneMacroActions -- score, rank, and diversity-filter the candidate set
// ============================================================================
//
// Steps:
//   1. If far from goal, remove idle macros (they waste time).
//   2. Score each macro with MacroHeuristicScore.
//   3. Classify into kinds (idle, jump, hook, hook+jump, fire, other).
//   4. Sort by score descending.
//   5. Select top macros with per-kind caps for diversity.
//   6. Fill remaining slots from sorted list (dedup).
// ============================================================================

void CAgent::PruneMacroActions(const CState &State, const vec2 &Goal,
	std::vector<CMacroAction> &vMacros, int MaxCountOverride) const
{
	if(vMacros.empty())
		return;

	const float GoalDist = distance(State.m_Pos, Goal);

	auto IsIdle = [](const CMacroAction &M) {
		return M.m_DirectionA == 0 &&
		       (M.m_SwitchTick < 0 || M.m_DirectionB == 0) &&
		       M.m_JumpTick < 0 &&
		       M.m_HookStartTick < 0 &&
		       !M.m_Fire;
	};

	// Remove idle macros when far from goal (they are counterproductive)
	if(GoalDist > 48.0f)
	{
		vMacros.erase(std::remove_if(vMacros.begin(), vMacros.end(), IsIdle), vMacros.end());
		if(vMacros.empty())
			return;
	}

	// --- Score + classify ---

	struct CScoredMacro
	{
		float m_Score;
		int m_Kind;
		CMacroAction m_Macro;
	};

	auto KindOf = [&](const CMacroAction &M) -> int {
		if(M.m_Fire)
			return 4; // fire (usually disabled)
		if(M.m_HookStartTick >= 0 && M.m_JumpTick >= 0)
			return 3; // hook + jump
		if(M.m_HookStartTick >= 0)
			return 2; // hook only
		if(M.m_JumpTick >= 0)
			return 1; // jump only
		if(IsIdle(M))
			return 0; // idle
		return 5;     // move / other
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

	// Sort: best score first; ties broken by kind (lower = preferred for stability)
	std::stable_sort(vScored.begin(), vScored.end(), [](const CScoredMacro &A, const CScoredMacro &B) {
		if(A.m_Score != B.m_Score)
			return A.m_Score > B.m_Score;
		return A.m_Kind < B.m_Kind;
	});

	const int MaxCount = std::max(1, MaxCountOverride > 0 ? MaxCountOverride : m_Config.m_MaxMacroCount);

	// Per-kind caps ensure diversity (prevent one kind from dominating)
	int aKindCaps[6];
	if(GoalDist <= 48.0f)
	{
		aKindCaps[0] = 2; // allow some idle near goal
	}
	else
	{
		aKindCaps[0] = 0; // no idle far from goal
	}
	aKindCaps[1] = 6;  // jump
	aKindCaps[2] = 8;  // hook
	aKindCaps[3] = 8;  // hook+jump
	aKindCaps[4] = 0;  // fire (disabled)
	aKindCaps[5] = 10; // other/move

	int aKindUsed[6] = {0, 0, 0, 0, 0, 0};

	std::vector<CMacroAction> vSelected;
	vSelected.reserve((size_t)MaxCount);

	// Pass 1: fill respecting kind caps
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

	// Pass 2: fill remaining from sorted list (dedup)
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

// ============================================================================
// MacroHeuristicScore -- score a single macro action
// ============================================================================
//
// Coefficients (documented):
//   +2.0  -- direction matches goal direction
//   -1.5  -- direction opposes goal direction
//   +1.0  -- direction switch aligns with goal
//   +2.0  -- jump when we need to go up
//   +1.2  -- hook base bonus
//   +1.2  -- hook angle alignment bonus
//   +1.2  -- hook when falling or going up (high value)
//   -2.0  -- fire penalty (usually counterproductive)
//   -0.04 -- duration penalty (shorter = better for flexibility)
// ============================================================================

float CAgent::MacroHeuristicScore(const CState &State, const vec2 &Goal,
	const CMacroAction &Macro) const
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

	// --- Direction scoring ---
	if(GoalDir != 0)
	{
		if(Macro.m_DirectionA == GoalDir)
			Score += 2.0f;
		else if(Macro.m_DirectionA == -GoalDir)
			Score -= 1.5f;

		// Bonus for direction switch aligning with goal
		if(Macro.m_SwitchTick >= 0 && Macro.m_DirectionB == GoalDir)
			Score += 1.0f;
	}
	else if(Macro.m_DirectionA == 0)
	{
		// Goal dir is zero; standing still is mildly positive
		Score += 0.5f;
	}

	// --- Jump scoring ---
	if(Macro.m_JumpTick >= 0)
		Score += NeedUp ? 2.0f : 0.5f;

	// --- Hook scoring ---
	if(Macro.m_HookStartTick >= 0)
	{
		Score += 1.2f; // base hook bonus

		// Angle alignment: how close is hook angle to target angle?
		const float AngleErr = std::fabs(NormalizeAngle(Macro.m_AngleA - TargetAngle));
		Score += std::max(0.0f, 1.2f - AngleErr);

		// Context bonuses
		if(NeedUp || Falling)
			Score += 1.2f; // hook is critical when going up or falling
		else if(NeedDown)
			Score += 0.8f; // hook for fast-fall
		else if(std::fabs(ToGoal.x) > 40.0f)
			Score += 1.0f; // hook for horizontal travel
		else
			Score += 0.5f;
	}

	// --- Fire penalty ---
	if(Macro.m_Fire)
		Score -= 2.0f;

	// --- Near-goal adjustments ---
	if(GoalDist <= 48.0f)
	{
		if(Macro.m_Ticks <= 3)
			Score += 1.0f; // prefer short macros near goal
		if(Idle)
			Score += 0.75f; // idle near goal is ok
	}
	else if(Idle)
	{
		Score -= 6.0f; // strong penalty for idle far from goal
	}

	// --- Duration penalty ---
	Score -= 0.04f * (float)Macro.m_Ticks;

	return Score;
}

// ============================================================================
// Evaluate -- score a macro in the context of state + path direction
// ============================================================================
//
// Combines:
//   - MacroHeuristicScore (base score)
//   - Directional bonuses from PathDir, Waypoint1, Waypoint2
//
// Each waypoint contributes less (cascading discount) to avoid overfitting
// to distant waypoints.
// ============================================================================

float CAgent::Evaluate(const CState &State, const vec2 &Goal,
	const CMacroAction &Macro, vec2 PathDir) const
{
	float Score = MacroHeuristicScore(State, Goal, Macro);

	// Apply directional bonus from path/waypoint vectors.
	// We use a helper lambda to avoid repetition.

	auto ApplyDirectionalBonus = [this, &Score, &Macro](vec2 Dir, float Weight) {
		if(length(Dir) <= 0.0001f)
			return;
		const int HorizontalDir = SignDir(Dir.x, 4.0f);
		if(HorizontalDir != 0)
		{
			if(Macro.m_DirectionA == HorizontalDir)
				Score += Weight;
			else if(Macro.m_DirectionA == -HorizontalDir)
				Score -= Weight * 0.5f;
		}

		// Hook angle alignment bonus
		if(Macro.m_HookStartTick >= 0)
		{
			const float TargetAngle = NormalizeAngle(std::atan2(Dir.y, Dir.x));
			const float AngleErr = std::fabs(NormalizeAngle(Macro.m_AngleA - TargetAngle));
			Score += std::max(0.0f, Weight * 0.75f - 0.2f * AngleErr);
		}
	};

	// Path direction bonus (primary)
	ApplyDirectionalBonus(PathDir, 0.9f);

	// Note: If the caller wants waypoint bonuses, they can be added here
	// via additional ApplyDirectionalBonus calls. The current signature only
	// takes PathDir, so we apply the primary path alignment.

	return Score;
}

// ============================================================================
// SelectMacro -- epsilon-greedy selection from candidates
// ============================================================================
//
// If Explore is true and epsilon > random[0,1], pick a random candidate
// (exploration). Otherwise, pick the candidate with the highest Evaluate()
// score (exploitation).
//
// Advances epsilon decay counter after each selection.
// ============================================================================

bool CAgent::SelectMacro(const CState &State, const vec2 &Goal,
	const std::vector<CMacroAction> &vCandidates, CMacroAction &OutMacro, bool Explore,
	vec2 PathDir)
{
	if(vCandidates.empty())
		return false;

	auto AdvanceExploreStep = [&]() {
		if(!Explore)
			return;
		m_DecisionSteps++;
		// Epsilon is advanced via the public AdvanceEpsilon() method
		// which is called by the planner/loop, not per-selection.
		// We increment the step counter here for tracking.
		(void)m_DecisionSteps;
	};

	// --- Exploration: random pick with probability epsilon ---
	if(Explore)
	{
		std::mt19937 Rng((uint32_t)(m_Config.m_Seed + m_DecisionSteps));
		std::uniform_real_distribution<float> Chance(0.0f, 1.0f);
		if(Chance(Rng) < m_CurrentEpsilon)
		{
			std::uniform_int_distribution<int> Pick(0, (int)vCandidates.size() - 1);
			OutMacro = vCandidates[(size_t)Pick(Rng)];
			AdvanceExploreStep();
			return true;
		}
	}

	// --- Exploitation: pick best-scoring macro ---
	float BestScore = -std::numeric_limits<float>::infinity();
	size_t BestIndex = 0;

	for(size_t i = 0; i < vCandidates.size(); i++)
	{
		float S = Evaluate(State, Goal, vCandidates[i], PathDir);
		if(S > BestScore)
		{
			BestScore = S;
			BestIndex = i;
		}
	}

	OutMacro = vCandidates[BestIndex];
	AdvanceExploreStep();
	return true;
}

} // namespace tas
