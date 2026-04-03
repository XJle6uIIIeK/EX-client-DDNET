#include "tasnet_rl.h"

#include <game/collision.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace
{
	constexpr float RL_PI = 3.14159265358979323846f;

	float ClampFloat(float V, float MinV, float MaxV)
	{
		return std::max(MinV, std::min(V, MaxV));
	}

	float AngleStepQuantize(float A)
	{
		const float Step = 2.0f * RL_PI / 2048.0f;
		return std::round(A / Step) * Step;
	}

	uint64_t HashMix64(uint64_t H, uint64_t V)
	{
		return H ^ (V + 0x9e3779b97f4a7c15ull + (H << 6) + (H >> 2));
	}

	uint32_t QuantSeedFloat(float V, float Scale)
	{
		return (uint32_t)std::lround(V * Scale);
	}

	uint32_t MacroSeed(const CTasState &State, const vec2 &Goal, int Seed)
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

CTasRLConfig::CTasRLConfig() :
	m_EpsilonStart(1.0f),
	m_EpsilonEnd(0.05f),
	m_EpsilonDecaySteps(200000),
	m_Seed(1),
	m_MaxMacroCount(48)
{
}

CTasRLAgent::CTasRLAgent() :
	m_pCollision(nullptr),
	m_Initialized(false),
	m_DecisionSteps(0),
	m_CurrentEpsilon(1.0f)
{
}

void CTasRLAgent::Init(CCollision *pCollision, const CTasRLConfig &Config)
{
	m_Config = Config;
	m_pCollision = pCollision;
	m_Rng.seed((uint32_t)m_Config.m_Seed);
	m_DecisionSteps = 0;
	m_CurrentEpsilon = m_Config.m_EpsilonStart;
	m_Initialized = true;
}

void CTasRLAgent::RebindMap(CCollision *pCollision, bool ClearReplay)
{
	(void)ClearReplay;
	m_pCollision = pCollision;
}

void CTasRLAgent::ResetTraining()
{
	m_DecisionSteps = 0;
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
	else if(Macro.m_DirectionA == 0)
	{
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
	else if(Idle)
	{
		Score -= 6.0f;
	}

	Score -= 0.04f * (float)Macro.m_Ticks;
	return Score;
}

void CTasRLAgent::PruneMacroActions(const CTasState &State, const vec2 &Goal, std::vector<CTasRLMacroAction> &vMacros, int MaxCountOverride) const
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

	const int MaxCount = std::max(1, MaxCountOverride > 0 ? MaxCountOverride : m_Config.m_MaxMacroCount);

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

void CTasRLAgent::BuildMacroActions(const CTasState &State, const vec2 &Goal, std::vector<CTasRLMacroAction> &vOut, int MaxCountOverride) const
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
	const bool VeryNearGoal = GoalDist <= 24.0f;

	auto DownAngle = [&](int Dir) {
		if(Dir < 0)
			return NormalizeAngle(3.0f * RL_PI / 4.0f);
		if(Dir > 0)
			return NormalizeAngle(RL_PI / 4.0f);
		return NormalizeAngle(RL_PI / 2.0f);
	};

	auto BaseAngle = [&](int Dir) {
		if(NeedUp || Falling)
			return UpAngle(Dir);
		if(NeedDown && !Grounded)
			return DownAngle(Dir);
		return TargetAngle;
	};

	std::mt19937 Rng(MacroSeed(State, Goal, m_Config.m_Seed));
	std::uniform_real_distribution<float> U01(0.0f, 1.0f);

	auto RandInt = [&](int A, int B) {
		if(A > B)
			std::swap(A, B);
		std::uniform_int_distribution<int> Dist(A, B);
		return Dist(Rng);
	};

	auto SampleNoise = [&](float Scale) {
		return (U01(Rng) - U01(Rng)) * Scale;
	};

	std::vector<int> vDirs;
	std::vector<float> vDirW;

	auto AddDir = [&](int Dir, float Weight) {
		if(Dir < -1 || Dir > 1 || Weight <= 0.0f)
			return;
		for(size_t i = 0; i < vDirs.size(); i++)
		{
			if(vDirs[i] == Dir)
			{
				vDirW[i] += Weight;
				return;
			}
		}
		vDirs.push_back(Dir);
		vDirW.push_back(Weight);
	};

	AddDir(GoalDir, 2.6f);
	AddDir(VelDir, 1.4f);
	AddDir(0, GoalDist > 96.0f ? 0.15f : 0.65f);
	AddDir(-1, 0.5f);
	AddDir(1, 0.5f);
	if(BrakeDir != 0 && GoalDist < 160.0f)
		AddDir(BrakeDir, 1.0f);

	auto PickDir = [&]() {
		if(vDirs.empty())
			return 0;
		float Sum = 0.0f;
		for(float W : vDirW)
			Sum += W;
		float R = U01(Rng) * std::max(0.0001f, Sum);
		for(size_t i = 0; i < vDirs.size(); i++)
		{
			R -= vDirW[i];
			if(R <= 0.0f)
				return vDirs[i];
		}
		return vDirs.back();
	};

	auto SampleTicks = [&]() {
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

	auto PickWeapon = [&]() {
		std::vector<int> vWeps;
		for(int i = 0; i < NUM_WEAPONS; i++)
		{
			if(State.m_aWeapons[i])
				vWeps.push_back(i);
		}
		if(vWeps.empty())
			return 0;
		if(U01(Rng) < 0.85f)
			return std::clamp(State.m_ActiveWeapon, 0, NUM_WEAPONS - 1);
		return vWeps[(size_t)RandInt(0, (int)vWeps.size() - 1)];
	};

	auto AddTemplate = [&](int Ticks, int DirA, int DirB, int SwitchTick, int JumpTick, int HookStartTick, int HookStopTick, float AngleA, float AngleB, int AngleSwitchTick) {
		CTasRLMacroAction M;
		M.m_Ticks = Ticks;
		M.m_DirectionA = DirA;
		M.m_DirectionB = DirB;
		M.m_SwitchTick = SwitchTick;
		M.m_JumpTick = JumpTick;
		M.m_HookStartTick = HookStartTick;
		M.m_HookStopTick = HookStopTick;
		M.m_AngleA = AngleA;
		M.m_AngleB = AngleB;
		M.m_AngleSwitchTick = AngleSwitchTick;
		M.m_Fire = false;
		M.m_FireStartTick = -1;
		M.m_FireStopTick = -1;
		M.m_WantedWeapon = PickWeapon();
		AddMacro(vOut, M);
	};

	const int MaxCount = std::max(1, MaxCountOverride > 0 ? MaxCountOverride : m_Config.m_MaxMacroCount);
	const int MaxAttempts = MaxCount * 8;
	const int ForwardDir = GoalDir != 0 ? GoalDir : VelDir;
	const int AltForwardDir = ForwardDir == 0 ? 1 : ForwardDir;
	const int aRunTicks[] = {4, 8, 12, 16, 20};
	const int aNearTicks[] = {1, 2, 4, 6};

	for(int Tick : aRunTicks)
	{
		AddTemplate(Tick, ForwardDir, ForwardDir, -1, -1, -1, -1, BaseAngle(ForwardDir), BaseAngle(ForwardDir), -1);
		AddTemplate(Tick, 0, 0, -1, -1, -1, -1, TargetAngle, TargetAngle, -1);
	}

	if(GoalDir == 0)
	{
		for(int Tick : aRunTicks)
		{
			AddTemplate(Tick, -1, -1, -1, -1, -1, -1, BaseAngle(-1), BaseAngle(-1), -1);
			AddTemplate(Tick, 1, 1, -1, -1, -1, -1, BaseAngle(1), BaseAngle(1), -1);
		}
	}

	if(BrakeDir != 0)
	{
		AddTemplate(4, BrakeDir, 0, 2, -1, -1, -1, BaseAngle(BrakeDir), TargetAngle, 2);
		AddTemplate(7, BrakeDir, GoalDir, 3, -1, -1, -1, BaseAngle(BrakeDir), BaseAngle(GoalDir), 3);
	}

	if(VelDir != 0 && GoalDir != 0 && VelDir != GoalDir)
		AddTemplate(8, VelDir, GoalDir, 2, -1, -1, -1, BaseAngle(VelDir), BaseAngle(GoalDir), 2);

	if(CanJump)
	{
		AddTemplate(6, ForwardDir, ForwardDir, -1, 0, -1, -1, BaseAngle(ForwardDir), BaseAngle(ForwardDir), -1);
		AddTemplate(10, ForwardDir, ForwardDir, -1, 0, -1, -1, BaseAngle(ForwardDir), BaseAngle(ForwardDir), -1);
		AddTemplate(12, ForwardDir, ForwardDir, -1, 0, -1, -1, UpAngle(ForwardDir), UpAngle(ForwardDir), -1);
	}

	if(NeedUp || Falling || Hooked)
	{
		const float aHookAngles[] = {
			UpAngle(ForwardDir),
			NormalizeAngle(UpAngle(ForwardDir) - 0.35f),
			NormalizeAngle(UpAngle(ForwardDir) + 0.35f),
			NormalizeAngle(TargetAngle)};

		for(float Angle : aHookAngles)
		{
			AddTemplate(8, ForwardDir, ForwardDir, -1, CanJump ? 0 : -1, 0, 6, Angle, Angle, -1);
			AddTemplate(12, ForwardDir, ForwardDir, -1, CanJump ? 0 : -1, 0, -1, Angle, Angle, -1);
			AddTemplate(14, ForwardDir, ForwardDir, -1, -1, 1, 8, Angle, Angle, -1);
		}
	}

	if(NeedDown && !Grounded)
	{
		const float Down = DownAngle(ForwardDir);
		AddTemplate(6, ForwardDir, ForwardDir, -1, -1, 0, 3, Down, Down, -1);
		AddTemplate(10, ForwardDir, ForwardDir, -1, -1, 0, 5, Down, Down, -1);
	}

	if(VeryNearGoal)
	{
		for(int Tick : aNearTicks)
		{
			AddTemplate(Tick, GoalDir, GoalDir, -1, CanJump && NeedUp ? 0 : -1, -1, -1, TargetAngle, TargetAngle, -1);
			AddTemplate(Tick, 0, 0, -1, -1, -1, -1, TargetAngle, TargetAngle, -1);
		}
	}

	for(int Attempt = 0; Attempt < MaxAttempts && (int)vOut.size() < MaxCount; Attempt++)
	{
		CTasRLMacroAction M;
		M.m_Ticks = SampleTicks();
		M.m_DirectionA = PickDir();
		M.m_DirectionB = M.m_DirectionA;
		M.m_SwitchTick = -1;

		const float SwitchProb = (GoalDir != 0 && VelDir != 0 && GoalDir != VelDir) ? 0.45f : 0.2f;
		if(M.m_Ticks >= 3 && U01(Rng) < SwitchProb)
		{
			M.m_DirectionB = PickDir();
			if(M.m_DirectionB != M.m_DirectionA)
				M.m_SwitchTick = RandInt(1, M.m_Ticks - 1);
		}

		M.m_JumpTick = -1;
		if(CanJump)
		{
			const float JumpProb = NeedUp ? 0.65f : (GoalDist > 96.0f ? 0.35f : 0.15f);
			if(U01(Rng) < JumpProb)
				M.m_JumpTick = RandInt(0, std::min(2, M.m_Ticks - 1));
		}

		M.m_HookStartTick = -1;
		M.m_HookStopTick = -1;
		{
			float HookProb = Hooked ? 0.4f : (NeedUp || Falling ? 0.6f : (GoalDist > 128.0f ? 0.35f : 0.2f));
			if(U01(Rng) < HookProb && M.m_Ticks >= 2)
			{
				M.m_HookStartTick = RandInt(0, std::min(2, M.m_Ticks - 1));
				const bool Hold = Hooked ? (U01(Rng) < 0.6f) : (U01(Rng) < 0.35f);
				if(Hold)
					M.m_HookStopTick = -1;
				else
					M.m_HookStopTick = RandInt(std::max(M.m_HookStartTick + 1, 1), M.m_Ticks);
			}
		}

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
		AddMacro(vOut, M);
	}

	if(vOut.empty())
	{
		CTasRLMacroAction M;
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
		AddMacro(vOut, M);
	}

	PruneMacroActions(State, Goal, vOut, MaxCount);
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

		if(!Cur.m_Alive || Cur.m_DeepFrozen || Cur.m_LiveFrozen)
			break;
	}

	OutState = Cur;
	return true;
}

float CTasRLAgent::Evaluate(const CTasState &State, const vec2 &Goal, const CTasRLMacroAction &Macro, vec2 PathDir, vec2 Waypoint1, vec2 Waypoint2) const
{
	float Score = MacroHeuristicScore(State, Goal, Macro);

	auto ApplyDirectionalBonus = [&](vec2 Dir, float Weight) {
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

		if(Macro.m_HookStartTick >= 0)
		{
			const float TargetAngle = NormalizeAngle(std::atan2(Dir.y, Dir.x));
			const float AngleErr = std::fabs(NormalizeAngle(Macro.m_AngleA - TargetAngle));
			Score += std::max(0.0f, Weight * 0.75f - 0.2f * AngleErr);
		}
	};

	ApplyDirectionalBonus(PathDir, 0.9f);
	ApplyDirectionalBonus(Waypoint1 - State.m_Pos, 0.6f);
	ApplyDirectionalBonus(Waypoint2 - State.m_Pos, 0.3f);
	return Score;
}

float CTasRLAgent::EvaluateState(const CTasState &State, const vec2 &Goal, vec2 PathDir, vec2 Waypoint1, vec2 Waypoint2) const
{
	std::vector<CTasRLMacroAction> vCandidates;
	BuildMacroActions(State, Goal, vCandidates);
	if(vCandidates.empty())
		return 0.0f;

	float Best = -std::numeric_limits<float>::infinity();
	for(const auto &Candidate : vCandidates)
		Best = std::max(Best, Evaluate(State, Goal, Candidate, PathDir, Waypoint1, Waypoint2));

	return std::isfinite(Best) ? Best : 0.0f;
}

bool CTasRLAgent::EvaluateCandidates(const CTasState &State, const vec2 &Goal, const std::vector<CTasRLMacroAction> &vCandidates, std::vector<float> &vOutScores, vec2 PathDir, vec2 Waypoint1, vec2 Waypoint2) const
{
	vOutScores.clear();
	if(vCandidates.empty())
		return false;

	vOutScores.reserve(vCandidates.size());
	for(const auto &Candidate : vCandidates)
		vOutScores.push_back(Evaluate(State, Goal, Candidate, PathDir, Waypoint1, Waypoint2));
	return true;
}

bool CTasRLAgent::SelectMacro(const CTasState &State, const vec2 &Goal, const std::vector<CTasRLMacroAction> &vCandidates, CTasRLMacroAction &OutMacro, bool Explore, vec2 PathDir, vec2 Waypoint1, vec2 Waypoint2)
{
	if(vCandidates.empty())
		return false;

	auto AdvanceExploreStep = [&]() {
		if(!Explore)
			return;
		m_DecisionSteps++;
		AdvanceEpsilon();
	};

	if(Explore)
	{
		std::uniform_real_distribution<float> Chance(0.0f, 1.0f);
		if(Chance(m_Rng) < m_CurrentEpsilon)
		{
			std::uniform_int_distribution<int> Pick(0, (int)vCandidates.size() - 1);
			OutMacro = vCandidates[(size_t)Pick(m_Rng)];
			AdvanceExploreStep();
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
	AdvanceExploreStep();
	return true;
}

void CTasRLAgent::Remember(const CTasState &State, const vec2 &Goal, const CTasRLMacroAction &Action, float Reward, const CTasState &NextState, bool Done,
	vec2 PathDir, const vec2 &NextGoal, vec2 NextPathDir,
	vec2 Waypoint1, vec2 Waypoint2,
	vec2 NextWaypoint1, vec2 NextWaypoint2)
{
	(void)State;
	(void)Goal;
	(void)Action;
	(void)Reward;
	(void)NextState;
	(void)Done;
	(void)PathDir;
	(void)NextGoal;
	(void)NextPathDir;
	(void)Waypoint1;
	(void)Waypoint2;
	(void)NextWaypoint1;
	(void)NextWaypoint2;
}

bool CTasRLAgent::TrainStep()
{
	return false;
}

void CTasRLAgent::CaptureBestEvalModel()
{
}

bool CTasRLAgent::RestoreBestEvalModel()
{
	return false;
}

size_t CTasRLAgent::ReplaySize() const
{
	return 0;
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

	const float T = ClampFloat((float)m_DecisionSteps / (float)m_Config.m_EpsilonDecaySteps, 0.0f, 1.0f);
	m_CurrentEpsilon = m_Config.m_EpsilonStart + (m_Config.m_EpsilonEnd - m_Config.m_EpsilonStart) * T;
}
