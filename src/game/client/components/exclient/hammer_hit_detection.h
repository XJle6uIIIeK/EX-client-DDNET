// 请抬头享受阳光｜日子很好 我很我---------致咩子
#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_HAMMER_HIT_DETECTION_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_HAMMER_HIT_DETECTION_H

#include <base/vmath.h>

#include <cstdint>

enum class EExHammerHitRelation
{
	NONE,
	SELF,
	COUNTERPART,
	EXTERNAL,
};

struct SExHammerAttackSample
{
	int m_ClientId = -1;
	int m_AttackTick = -1;
	int m_Weapon = -1;
	// ExClient: 挥锤后攻击者可能已经切换武器，快照到达时当前武器不再是锤，
	// 仅凭 m_Weapon 会漏判这一次的挥锤。
	int m_PrevWeapon = -1;
	bool m_HammerHitEnabled = true;
	vec2 m_PrevPos = vec2(0.0f, 0.0f);
	vec2 m_CurPos = vec2(0.0f, 0.0f);
	vec2 m_Direction = vec2(0.0f, -1.0f);
	float m_ProximityRadius = 28.0f;
	int m_DDTeam = 0;
	bool m_Solo = false;
	bool m_Super = false;
};

struct SExHammerTargetSample
{
	int m_ClientId = -1;
	vec2 m_PrevPos = vec2(0.0f, 0.0f);
	vec2 m_CurPos = vec2(0.0f, 0.0f);
	float m_ProximityRadius = 28.0f;
	int m_DDTeam = 0;
	bool m_Solo = false;
	bool m_Super = false;
};

struct SExHammerHitMatch
{
	int m_AttackerId = -1;
	int m_TargetId = -1;
};

struct SExHammerHitRecord
{
	int m_AttackerId = -1;
	int m_TargetId = -1;
	int m_SnapshotTick = -1;
	int m_EventOrdinal = -1;
	vec2 m_Pos = vec2(0.0f, 0.0f);
	// The snapshot connection that observed this event, not the attacker's connection.
	int m_Connection = -1;
	bool m_TargetWoke = false;
};

bool ExIsHammerSuperTeam(int DDTeam, bool IsDDRace16);
bool ExIsHammerSuperTeam(int DDTeam, int NumDDRaceTeams);
bool ExIsHammerWakeupTransition(int PrevFreezeEnd, int CurFreezeEnd, int EventTick);

SExHammerHitMatch ExMatchHammerHitEvent(
	vec2 EventPos,
	int EventTick,
	const SExHammerAttackSample *pAttackSamples,
	int NumAttackSamples,
	const SExHammerTargetSample *pTargetSamples,
	int NumTargetSamples);

bool ExIsDuplicateHammerHitEffect(const SExHammerHitRecord &Previous, const SExHammerHitRecord &Current, int64_t ElapsedNs);

class CExHammerHitTracker
{
public:
	static constexpr int MAX_RECORDS = 512;
	static constexpr int ANY_CLIENT = -2;
	static constexpr int ANY_CONNECTION = -1;

	void Reset();
	bool Record(const SExHammerHitRecord &Record);
	bool FindLatest(int AttackerId, int TargetId, int MinSnapshotTick, SExHammerHitRecord *pResult = nullptr, int Connection = ANY_CONNECTION) const;
	int FindLatestTargets(int AttackerId, int MinSnapshotTick, SExHammerHitRecord *pResults, int MaxResults, int Connection = ANY_CONNECTION) const;
	int FindTargetHitsAtTick(int TargetId, int SnapshotTick, SExHammerHitRecord *pResults, int MaxResults, int Connection = ANY_CONNECTION) const;

private:
	struct SEntry
	{
		SExHammerHitRecord m_Record;
		uint64_t m_Sequence = 0;
	};

	SEntry m_aEntries[MAX_RECORDS];
	int m_NextEntry = 0;
	uint64_t m_NextSequence = 1;
};

EExHammerHitRelation ExClassifyHammerHitRelation(const SExHammerHitRecord *pRecord, int TargetId, int LocalClientId, int LocalDummyId);

struct SExHammerWakeupDecisionInput
{
	bool m_aWasInFreeze[2] = {false, false};
	bool m_aInFreeze[2] = {false, false};
	bool m_aExternalHammerWakeup[2] = {false, false};
	int m_ActiveConnection = 0;
	bool m_aSpectating[2] = {false, false};
	bool m_ChatActive = false;
	bool m_ShowPopup = false;
	bool m_AutoUnspec = false;
	bool m_AutoUnspecBoth = false;
	bool m_AutoSwitch = false;
	bool m_AutoCloseChat = false;
};

struct SExHammerWakeupDecision
{
	bool m_aShowPopup[2] = {false, false};
	bool m_aUnspec[2] = {false, false};
	bool m_CloseChat = false;
	int m_SwitchToConnection = -1;
};

SExHammerWakeupDecision ExDecideHammerWakeupActions(const SExHammerWakeupDecisionInput &Input);

class CExHammerWakeupActionTracker
{
public:
	void Reset();
	SExHammerWakeupDecision Decide(const SExHammerWakeupDecisionInput &Input, int SnapshotTick);

private:
	int m_aLastUnspecSnapshotTick[2] = {-1, -1};
};

#endif
