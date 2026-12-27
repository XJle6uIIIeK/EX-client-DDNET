#include <game/client/components/ex_run_alerts.h>
#include <game/client/components/qmclient/bind_index.h>
#include <game/client/QmUi/QmPieMenuRender.h>
#include "tclient/draw_room.h"
#include "ex_display.h"
#include "ghost_pace.h"
/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#include <game/client/components/bestclient/cursor_trail.h>
#include "hud.h"

#include "binds.h"
#include "camera.h"
#include "controls.h"
#include "qmclient/music_lyrics/qm_spotify_progress.h"
#include "voting.h"

#include <base/color.h>
#include <base/str.h>

#include <engine/graphics.h>
#include <engine/image.h>
#include <engine/shared/config.h>
#include <engine/shared/video.h>
#include <engine/textrender.h>

#include <generated/client_data.h>
#include <generated/protocol.h>

#include <game/client/QmUi/QmAnimResolve.h>
#include <game/client/QmUi/QmFinishSummary.h>
#include <game/client/QmUi/QmHookCountdownRender.h>
#include <game/client/QmUi/QmIslandMessage.h>
#include <game/client/QmUi/QmLayout.h>
#include <game/client/QmUi/UiSurface.h>
#include <game/client/QmUi/UiTextRenderState.h>
#include <game/client/QmUi/UiTheme.h>
#include <game/client/QmUi/UiTokens.h>
#include <game/client/animstate.h>
#include <game/client/components/infomessages.h>
#include <game/client/components/qmclient/cursor_rotation.h>
#include <game/client/components/qmclient/demo_display.h>
#include <game/client/components/qmclient/dummy_mini_view_layout.h>
#include <game/client/components/qmclient/dummy_miniview_render.h>
#include <game/client/components/qmclient/local_time_format.h>
#include <game/client/components/qmclient/modes.h>
#include <game/client/components/qmclient/perf_logging.h>
#include <game/client/components/qmclient/player_state_hud_bounds.h>
#include <game/client/components/qmclient/race_timing.h>
#include <game/client/components/qmclient/rank_ghost.h>
#include <game/client/components/qmclient/score_hud_layout.h>
#include <game/client/components/qmclient/spectator_hud_layout.h>
#include <game/client/components/qmclient/spectator_hud_text.h>
#include <game/client/components/qmclient/voting_hud.h>
#include <game/client/components/scoreboard.h>
#include <game/client/gameclient.h>
#include <game/client/prediction/entities/character.h>
#include <game/client/qm_icon.h>
#include <game/client/qm_icon_font_render.h>
#include <game/layers.h>
#include <game/localization.h>
#include <game/mapitems.h>

#include <algorithm>
#include <array>
#include <cinttypes>
#include <cmath>
#include <cstdint>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
	constexpr float MEDIA_ISLAND_SATELLITE_RING_RADIUS_SCALE = 0.75f;
	constexpr float MEDIA_ISLAND_SATELLITE_RING_THICKNESS_SCALE = 0.15f;
	constexpr float MEDIA_ISLAND_OUTER_SHADOW_PIXELS = 5.0f;
	constexpr float MEDIA_ISLAND_OUTER_SHADOW_OPACITY = 0.35f;

	ColorRGBA GetPredictionNetworkColor(float PacketLoss, bool ConnectionProblems)
	{
		if(ConnectionProblems || PacketLoss >= 5.0f)
			return ColorRGBA(1.0f, 0.25f, 0.18f, 1.0f);
		if(PacketLoss >= 1.0f)
			return ColorRGBA(1.0f, 0.74f, 0.18f, 1.0f);
		return ColorRGBA(0.35f, 1.0f, 0.38f, 1.0f);
	}

	uint64_t HudLocalTimeNodeKey(const char *pScope)
	{
		static const uint64_t s_BaseKey = static_cast<uint64_t>(str_quickhash("hud_local_time_v2"));
		return (s_BaseKey << 32) | static_cast<uint64_t>(str_quickhash(pScope));
	}

	uint64_t HudMediaIslandNodeKey(const char *pScope)
	{
		static const uint64_t s_BaseKey = static_cast<uint64_t>(str_quickhash("hud_media_island"));
		return (s_BaseKey << 32) | static_cast<uint64_t>(str_quickhash(pScope));
	}

	void RelaxMediaIslandEntranceSprings(CUiV2AnimationRuntime &AnimRuntime)
	{
		// 隐藏即打断：入场弹簧目标回落到 0，以当前速度回落；重现时继承速度继续（可中断 + 速度继承）。
		QmHudMediaIslandResolveEntranceSprings(AnimRuntime, HudMediaIslandNodeKey("entrance_drop"), HudMediaIslandNodeKey("entrance_expand"), false);
	}

	uint64_t HudRecordingStatusNodeKey(const char *pScope)
	{
		static const uint64_t s_BaseKey = static_cast<uint64_t>(str_quickhash("hud_recording_status"));
		return (s_BaseKey << 32) | static_cast<uint64_t>(str_quickhash(pScope));
	}

	uint64_t HudSwitchCountdownNodeKey(int Index)
	{
		static const uint64_t s_BaseKey = static_cast<uint64_t>(str_quickhash("hud_switch_countdown"));
		return (s_BaseKey << 32) | static_cast<uint64_t>(Index);
	}

	int GetDisplayedCheckpoint(CGameClient &GameClient)
	{
		if(GameClient.m_Snap.m_pGameInfoObj == nullptr)
			return 0;

		int ClientId = -1;
		if(GameClient.m_Snap.m_pLocalCharacter != nullptr && !GameClient.m_Snap.m_SpecInfo.m_Active &&
			!(GameClient.m_Snap.m_pGameInfoObj->m_GameStateFlags & GAMESTATEFLAG_GAMEOVER))
		{
			ClientId = GameClient.m_Snap.m_LocalClientId;
		}
		else if(GameClient.m_Snap.m_SpecInfo.m_Active && GameClient.m_Snap.m_SpecInfo.m_SpectatorId != SPEC_FREEVIEW)
		{
			ClientId = GameClient.m_Snap.m_SpecInfo.m_SpectatorId;
		}

		if(ClientId < 0 || ClientId >= MAX_CLIENTS)
			return 0;

		CCharacter *pCharacter = nullptr;
		if(ClientId == GameClient.m_Snap.m_LocalClientId && !GameClient.m_Snap.m_SpecInfo.m_Active)
			pCharacter = GameClient.m_PredictedWorld.GetCharacterById(ClientId);
		if(pCharacter == nullptr)
			pCharacter = GameClient.m_GameWorld.GetCharacterById(ClientId);
		if(pCharacter == nullptr)
			pCharacter = GameClient.m_PredictedWorld.GetCharacterById(ClientId);

		if(pCharacter != nullptr && pCharacter->m_TeleCheckpoint > 0)
			return pCharacter->m_TeleCheckpoint;

		const auto &Character = GameClient.m_Snap.m_aCharacters[ClientId];
		if(Character.m_HasExtendedData && Character.m_ExtendedData.m_TeleCheckpoint > 0)
			return Character.m_ExtendedData.m_TeleCheckpoint;

		return 0;
	}

	ColorRGBA LerpColor(const ColorRGBA &From, const ColorRGBA &To, float Amount)
	{
		Amount = std::clamp(Amount, 0.0f, 1.0f);
		return ColorRGBA(
			mix(From.r, To.r, Amount),
			mix(From.g, To.g, Amount),
			mix(From.b, To.b, Amount),
			mix(From.a, To.a, Amount));
	}

	struct SSwapCountdownInfo
	{
		ColorRGBA m_TextColor = ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f);
		char m_aText[128] = {0};
		char m_aFromName[MAX_NAME_LENGTH]{}, m_aToName[MAX_NAME_LENGTH]{};
		int m_FromClientId = -1, m_ToClientId = -1;
		int m_Dummy = 0;
		int m_InstanceId = 0;
		int m_StartTick = 0;
		bool m_Outgoing = false;
		SHudMediaIslandSwapLifecycle m_Lifecycle{};
	};

	struct SSwapCountdownList
	{
		std::array<SSwapCountdownInfo, NUM_DUMMIES *(MAX_CLIENTS + 1)> m_aInfos{};
		int m_Count = 0;
	};

	struct SRestoreHudTransform
	{
		CHudEditor &m_Editor;
		const CHudEditor::STransformScope &m_Scope;
		~SRestoreHudTransform() { m_Editor.EndTransform(m_Scope); }
	};

	struct SHudGameTimerInfo
	{
		bool m_Visible = false;
		bool m_IsCritical = false;
		float m_Alpha = 1.0f;
		float m_FontSize = 10.0f;
		float m_X = 0.0f;
		float m_Y = 2.0f;
		float m_W = 0.0f;
		float m_Left = 0.0f;
		char m_aText[32] = {};
	};

	struct SHudTopTimerCapsuleInfo
	{
		bool m_Visible = false;
		bool m_IsCritical = false;
		float m_Alpha = 1.0f;
		float m_FontSize = 10.0f;
		float m_BoxX = 0.0f;
		float m_BoxY = 1.0f;
		float m_BoxW = 0.0f;
		float m_BoxH = 16.0f;
		float m_TextX = 0.0f;
		float m_TextY = 0.0f;
		char m_aText[32] = {};
	};

	SHudFrozenTeamInfo BuildHudFrozenTeamInfo(const CGameClient &GameClient)
	{
		SHudFrozenTeamInfo Result;
		if(!GameClient.m_GameInfo.m_EntitiesDDRace)
			return Result;

		Result.m_Available = true;
		if(GameClient.m_Snap.m_LocalClientId >= 0 && GameClient.m_Snap.m_SpecInfo.m_SpectatorId >= 0)
		{
			if(GameClient.m_Snap.m_SpecInfo.m_Active == 1 && GameClient.m_Snap.m_SpecInfo.m_SpectatorId != -1)
				Result.m_LocalTeamId = GameClient.m_Teams.Team(GameClient.m_Snap.m_SpecInfo.m_SpectatorId);
			else
				Result.m_LocalTeamId = GameClient.m_Teams.Team(GameClient.m_Snap.m_LocalClientId);
		}

		for(int i = 0; i < MAX_CLIENTS; i++)
		{
			if(!GameClient.m_Snap.m_apPlayerInfos[i])
				continue;

			if(GameClient.m_Teams.Team(i) == Result.m_LocalTeamId)
			{
				Result.m_NumInTeam++;
				if(QmHudTeeIsFrozen(
					   GameClient.m_aClients[i].m_HudFrozenTeeState,
					   GameClient.m_aClients[i].m_FreezeEnd,
					   GameClient.m_aClients[i].m_DeepFrozen))
					Result.m_NumFrozen++;
			}
		}

		return Result;
	}

	bool BuildHudFrozenSummaryText(const SHudFrozenTeamInfo &FrozenInfo, char *pBuf, size_t BufSize)
	{
		pBuf[0] = '\0';
		if(!FrozenInfo.m_Available || g_Config.m_QmShowFrozenText <= 0)
			return false;

		if(g_Config.m_QmShowFrozenText == 1)
			str_format(pBuf, BufSize, "%d/%d", FrozenInfo.m_NumInTeam - FrozenInfo.m_NumFrozen, FrozenInfo.m_NumInTeam);
		else if(g_Config.m_QmShowFrozenText == 2)
			str_format(pBuf, BufSize, "%d/%d", FrozenInfo.m_NumFrozen, FrozenInfo.m_NumInTeam);
		else
			return false;

		return true;
	}

	bool BuildHudTeamText(const CGameClient &GameClient, char *pBuf, size_t BufSize)
	{
		pBuf[0] = '\0';
		int ClientId = GameClient.m_Snap.m_LocalClientId;
		if(GameClient.m_Snap.m_SpecInfo.m_Active)
		{
			if(GameClient.m_Snap.m_SpecInfo.m_SpectatorId == SPEC_FREEVIEW)
				return false;
			ClientId = GameClient.m_Snap.m_SpecInfo.m_SpectatorId;
		}
		if(ClientId < 0 || ClientId >= MAX_CLIENTS || GameClient.m_Snap.m_apPlayerInfos[ClientId] == nullptr)
			return false;

		const int Team = GameClient.m_Teams.Team(ClientId);
		if(!QmHudMediaIslandShouldShowTeam(g_Config.m_QmHudIslandShowTeam, GameClient.m_GameInfo.m_EntitiesDDRace, Team))
			return false;

		str_format(pBuf, BufSize, Localize("Team %d"), Team);
		return pBuf[0] != '\0';
	}

	SHudGameTimerInfo BuildHudGameTimerInfo(const CGameClient &GameClient, const IClient &Client, ITextRender *pTextRender, float HudWidth)
	{
		SHudGameTimerInfo Result;
		// Rank 1 查看模式有自己的 demo 播放头，不能从当前在线快照的 round start tick
		// 计算本地游戏时间；直接使用该回放的实际成绩与播放进度。
		CRankGhost::SViewState ViewState;
		if(GameClient.m_RankGhost.GetViewState(ViewState))
		{
			const int64_t TimeCentiseconds = (int64_t)std::llround(ViewState.m_CurSeconds * 100.0f);
			str_time(TimeCentiseconds, TIME_DAYS, Result.m_aText, sizeof(Result.m_aText));

			static float s_TextWidthM = pTextRender->TextWidth(Result.m_FontSize, "00:00", -1, -1.0f);
			static float s_TextWidthH = pTextRender->TextWidth(Result.m_FontSize, "00:00:00", -1, -1.0f);
			static float s_TextWidth0D = pTextRender->TextWidth(Result.m_FontSize, "0d 00:00:00", -1, -1.0f);
			static float s_TextWidth00D = pTextRender->TextWidth(Result.m_FontSize, "00d 00:00:00", -1, -1.0f);
			static float s_TextWidth000D = pTextRender->TextWidth(Result.m_FontSize, "000d 00:00:00", -1, -1.0f);
			Result.m_W = qm_race_timing::GameTimerTextWidth(TimeCentiseconds, s_TextWidthM, s_TextWidthH, s_TextWidth0D, s_TextWidth00D, s_TextWidth000D);
			Result.m_X = HudWidth * 0.5f - Result.m_W * 0.5f;
			Result.m_Left = Result.m_X;
			Result.m_Visible = true;
			return Result;
		}

		const CNetObj_GameInfo *pGameInfoObj = GameClient.m_Snap.m_pGameInfoObj;
		if(pGameInfoObj == nullptr || (pGameInfoObj->m_GameStateFlags & GAMESTATEFLAG_SUDDENDEATH) != 0)
			return Result;

		const int64_t Time = qm_race_timing::GameTimerSeconds(Client.GameTick(g_Config.m_ClDummy), pGameInfoObj->m_RoundStartTick,
			pGameInfoObj->m_WarmupTimer, pGameInfoObj->m_TimeLimit, Client.GameTickSpeed(),
			(pGameInfoObj->m_GameStateFlags & GAMESTATEFLAG_RACETIME) != 0,
			(pGameInfoObj->m_GameStateFlags & GAMESTATEFLAG_GAMEOVER) != 0);
		const int64_t TimeCentiseconds = Time * 100;
		str_time(TimeCentiseconds, TIME_DAYS, Result.m_aText, sizeof(Result.m_aText));

		static float s_TextWidthM = pTextRender->TextWidth(Result.m_FontSize, "00:00", -1, -1.0f);
		static float s_TextWidthH = pTextRender->TextWidth(Result.m_FontSize, "00:00:00", -1, -1.0f);
		static float s_TextWidth0D = pTextRender->TextWidth(Result.m_FontSize, "0d 00:00:00", -1, -1.0f);
		static float s_TextWidth00D = pTextRender->TextWidth(Result.m_FontSize, "00d 00:00:00", -1, -1.0f);
		static float s_TextWidth000D = pTextRender->TextWidth(Result.m_FontSize, "000d 00:00:00", -1, -1.0f);

		Result.m_W = qm_race_timing::GameTimerTextWidth(TimeCentiseconds, s_TextWidthM, s_TextWidthH, s_TextWidth0D, s_TextWidth00D, s_TextWidth000D);

		Result.m_X = HudWidth * 0.5f - Result.m_W * 0.5f;
		Result.m_Left = Result.m_X;
		Result.m_IsCritical = pGameInfoObj->m_TimeLimit && Time <= 60 && pGameInfoObj->m_WarmupTimer <= 0;
		Result.m_Alpha = Time <= 10 && (2 * time_get() / time_freq()) % 2 ? 0.5f : 1.0f;
		Result.m_Visible = true;
		return Result;
	}

	SHudTopTimerCapsuleInfo BuildHudTopTimerCapsuleInfo(const SHudGameTimerInfo &TimerInfo)
	{
		SHudTopTimerCapsuleInfo Result;
		if(!TimerInfo.m_Visible)
			return Result;

		constexpr float BoxY = 1.0f;
		constexpr float BoxH = QmHudMediaIslandScaled(16.0f);
		constexpr float PaddingX = QmHudMediaIslandScaled(4.0f);
		const float TimerTextWidth = TimerInfo.m_W * QmHudMediaIslandDesignScale;

		Result.m_Visible = true;
		Result.m_IsCritical = TimerInfo.m_IsCritical;
		Result.m_Alpha = TimerInfo.m_Alpha;
		Result.m_FontSize = QmHudMediaIslandScaled(TimerInfo.m_FontSize);
		Result.m_BoxY = BoxY;
		Result.m_BoxH = BoxH;
		Result.m_BoxW = std::round(TimerTextWidth + PaddingX * 2.0f);
		Result.m_BoxX = std::round(TimerInfo.m_X + TimerInfo.m_W * 0.5f - Result.m_BoxW * 0.5f);
		Result.m_TextX = std::round(Result.m_BoxX + (Result.m_BoxW - TimerTextWidth) * 0.5f);
		Result.m_TextY = std::round(BoxY + (BoxH - Result.m_FontSize) * 0.5f - QmHudMediaIslandScaled(0.5f));
		str_copy(Result.m_aText, TimerInfo.m_aText, sizeof(Result.m_aText));
		return Result;
	}

	bool BuildHudRecordingStatusText(const CGameClient &GameClient, char *pBuf, size_t BufSize)
	{
		pBuf[0] = '\0';

		const auto &&AppendRecorderInfo = [&](int Recorder, const char *pName) {
			if(GameClient.DemoRecorder(Recorder)->IsRecording())
			{
				char aTime[32];
				str_time((int64_t)GameClient.DemoRecorder(Recorder)->Length() * 100, TIME_HOURS, aTime, sizeof(aTime));
				if(pBuf[0] != '\0')
					str_append(pBuf, "  ", BufSize);
				str_append(pBuf, pName, BufSize);
				str_append(pBuf, " ", BufSize);
				str_append(pBuf, aTime, BufSize);
			}
		};

		AppendRecorderInfo(RECORDER_MANUAL, Localize("Manual"));
		AppendRecorderInfo(RECORDER_RACE, Localize("Race"));
		AppendRecorderInfo(RECORDER_AUTO, Localize("Auto"));
		AppendRecorderInfo(RECORDER_REPLAYS, Localize("Replay"));
		return pBuf[0] != '\0';
	}

	bool ShouldRenderHudLocalTime(const CGameClient &GameClient)
	{
		return g_Config.m_ClShowLocalTimeAlways || GameClient.m_Scoreboard.IsActive() || GameClient.m_HudEditor.IsActive();
	}

	float MeasureInfoStackLineWidth(ITextRender *pTextRender, float FontSize, const char *pText)
	{
		if(pText == nullptr)
			return 0.0f;
		return std::round(pTextRender->TextBoundingBox(FontSize, pText).m_W);
	}

	void DrawSmoothRoundedRect(IGraphics *pGraphics, float x, float y, float w, float h, float r, ColorRGBA Color, int Corners = IGraphics::CORNER_ALL)
	{
		if(pGraphics == nullptr || w <= 0.0f || h <= 0.0f)
			return;

		r = std::clamp(r, 0.0f, std::min(w, h) * 0.5f);

		pGraphics->TextureClear();
		pGraphics->QuadsBegin();
		pGraphics->SetColor(Color);

		if(Corners == 0 || r <= 0.0f)
		{
			IGraphics::CQuadItem QuadItem(x, y, w, h);
			pGraphics->QuadsDrawTL(&QuadItem, 1);
			pGraphics->QuadsEnd();
			return;
		}

		constexpr int NumSegments = 20;
		constexpr float Pi = 3.14159265359f;
		const float SegmentAngle = Pi / 2.0f / NumSegments;
		std::array<IGraphics::CFreeformItem, NumSegments * 2> aFreeform;
		int NumFreeformItems = 0;

		for(int i = 0; i < NumSegments; i += 2)
		{
			const float A1 = i * SegmentAngle;
			const float A2 = (i + 1) * SegmentAngle;
			const float A3 = (i + 2) * SegmentAngle;
			const float Ca1 = std::cos(A1);
			const float Ca2 = std::cos(A2);
			const float Ca3 = std::cos(A3);
			const float Sa1 = std::sin(A1);
			const float Sa2 = std::sin(A2);
			const float Sa3 = std::sin(A3);

			if(Corners & IGraphics::CORNER_TL)
				aFreeform[NumFreeformItems++] = IGraphics::CFreeformItem(
					x + r, y + r,
					x + (1.0f - Ca1) * r, y + (1.0f - Sa1) * r,
					x + (1.0f - Ca3) * r, y + (1.0f - Sa3) * r,
					x + (1.0f - Ca2) * r, y + (1.0f - Sa2) * r);

			if(Corners & IGraphics::CORNER_TR)
				aFreeform[NumFreeformItems++] = IGraphics::CFreeformItem(
					x + w - r, y + r,
					x + w - r + Ca1 * r, y + (1.0f - Sa1) * r,
					x + w - r + Ca3 * r, y + (1.0f - Sa3) * r,
					x + w - r + Ca2 * r, y + (1.0f - Sa2) * r);

			if(Corners & IGraphics::CORNER_BL)
				aFreeform[NumFreeformItems++] = IGraphics::CFreeformItem(
					x + r, y + h - r,
					x + (1.0f - Ca1) * r, y + h - r + Sa1 * r,
					x + (1.0f - Ca3) * r, y + h - r + Sa3 * r,
					x + (1.0f - Ca2) * r, y + h - r + Sa2 * r);

			if(Corners & IGraphics::CORNER_BR)
				aFreeform[NumFreeformItems++] = IGraphics::CFreeformItem(
					x + w - r, y + h - r,
					x + w - r + Ca1 * r, y + h - r + Sa1 * r,
					x + w - r + Ca3 * r, y + h - r + Sa3 * r,
					x + w - r + Ca2 * r, y + h - r + Sa2 * r);
		}

		if(NumFreeformItems > 0)
			pGraphics->QuadsDrawFreeform(aFreeform.data(), NumFreeformItems);

		std::array<IGraphics::CQuadItem, 9> aQuads;
		int NumQuadItems = 0;
		aQuads[NumQuadItems++] = IGraphics::CQuadItem(x + r, y + r, w - r * 2.0f, h - r * 2.0f);
		aQuads[NumQuadItems++] = IGraphics::CQuadItem(x + r, y, w - r * 2.0f, r);
		aQuads[NumQuadItems++] = IGraphics::CQuadItem(x + r, y + h - r, w - r * 2.0f, r);
		aQuads[NumQuadItems++] = IGraphics::CQuadItem(x, y + r, r, h - r * 2.0f);
		aQuads[NumQuadItems++] = IGraphics::CQuadItem(x + w - r, y + r, r, h - r * 2.0f);

		if(!(Corners & IGraphics::CORNER_TL))
			aQuads[NumQuadItems++] = IGraphics::CQuadItem(x, y, r, r);
		if(!(Corners & IGraphics::CORNER_TR))
			aQuads[NumQuadItems++] = IGraphics::CQuadItem(x + w, y, -r, r);
		if(!(Corners & IGraphics::CORNER_BL))
			aQuads[NumQuadItems++] = IGraphics::CQuadItem(x, y + h, r, -r);
		if(!(Corners & IGraphics::CORNER_BR))
			aQuads[NumQuadItems++] = IGraphics::CQuadItem(x + w, y + h, -r, -r);

		pGraphics->QuadsDrawTL(aQuads.data(), NumQuadItems);
		pGraphics->QuadsEnd();
	}

	// 分身小窗边框配色：沿用原有分层色，只把整条边框收窄。
	ColorRGBA DummyMiniViewFrameColor()
	{
		return ColorRGBA(0.07f, 0.09f, 0.13f, 0.96f);
	}

	ColorRGBA DummyMiniViewRimColor()
	{
		return ColorRGBA(0.02f, 0.03f, 0.05f, 0.92f);
	}

	ColorRGBA DummyMiniViewInnerColor()
	{
		return ColorRGBA(0.03f, 0.04f, 0.06f, 0.92f);
	}

	// 分身小窗边框给 HUD 的 SDF 圆角参数：x=边框宽、y=一个屏幕像素对应的 HUD 长度、
	// z=圆角羽化的外扩留白、w=边框取渐变（关闭）。
	IGraphics::SRoundedRectSdfParams HudRoundedRectSdfParams(const CUIRect &Rect, float Radius, int Corners, ColorRGBA FillColor, ColorRGBA BorderColor, float BorderWidth, float ScreenPixelSize)
	{
		IGraphics::SRoundedRectSdfParams Params;
		const float PixelSize = std::clamp(ScreenPixelSize, 0.0001f, 4.0f);
		Params.m_Rect = vec4(Rect.x, Rect.y, Rect.w, Rect.h);
		Params.m_FillColor = vec4(FillColor.r, FillColor.g, FillColor.b, FillColor.a);
		Params.m_BorderColor = vec4(BorderColor.r, BorderColor.g, BorderColor.b, BorderColor.a);
		Params.m_CornerRadii = QmDummyMiniViewLayout::ResolveFrameCornerRadii(Radius, Corners);
		Params.m_Params = vec4(std::max(0.0f, BorderWidth), PixelSize, PixelSize * 2.0f, 0.0f);
		return Params;
	}

	// 边框底层：先铺满画布色与内底色。离屏画面回贴用的圆角遮罩是几何光栅化，
	// 非整数像素边缘不抗锯齿，先垫底避免漏出背景；画面贴上来后再补环带羽化。
	void DrawHudDummyMiniViewFrameBase(IGraphics *pGraphics, const QmDummyMiniViewLayout::SFrameGeometry &Frame, int Corners, float ScreenPixelSize, ColorRGBA AccentColor)
	{
		if(pGraphics == nullptr || !Frame.m_HasContent)
			return;

		if(pGraphics->HasRoundedRectSdf())
		{
			pGraphics->RenderRoundedRectSdf(HudRoundedRectSdfParams(Frame.m_Outer, Frame.m_Radius, Corners,
				DummyMiniViewFrameColor(), DummyMiniViewFrameColor(), 0.0f, ScreenPixelSize));
			pGraphics->RenderRoundedRectSdf(HudRoundedRectSdfParams(Frame.m_Content, Frame.m_ContentRadius, Corners,
				DummyMiniViewInnerColor(), DummyMiniViewInnerColor(), 0.0f, ScreenPixelSize));
			return;
		}

		// 几何回退：引擎的圆角抗锯齿只羽化外缘，逐层内缩即可得到包边与强调线。
		pGraphics->DrawRoundedRectAntialias(Frame.m_Outer.x, Frame.m_Outer.y, Frame.m_Outer.w, Frame.m_Outer.h, Frame.m_Radius, Corners, DummyMiniViewRimColor());
		if(Frame.m_AccentWidth > 0.0f)
			pGraphics->DrawRoundedRectAntialias(Frame.m_Accent.x, Frame.m_Accent.y, Frame.m_Accent.w, Frame.m_Accent.h, Frame.m_AccentRadius, Corners, AccentColor);
		pGraphics->DrawRoundedRectAntialias(Frame.m_Body.x, Frame.m_Body.y, Frame.m_Body.w, Frame.m_Body.h, Frame.m_BodyRadius, Corners, DummyMiniViewFrameColor());
		pGraphics->DrawRoundedRectAntialias(Frame.m_Content.x, Frame.m_Content.y, Frame.m_Content.w, Frame.m_Content.h, Frame.m_ContentRadius, Corners, DummyMiniViewInnerColor());
	}

	// 画面回贴后的边框环带：SDF 环带内缘的 1 像素羽化正好磨平画面圆角遮罩的硬边，
	// 外面再叠强调线与外圈深色包边。几何回退路径的边框已在底层画完，这里直接跳过。
	void DrawHudDummyMiniViewFrameBezel(IGraphics *pGraphics, const QmDummyMiniViewLayout::SFrameGeometry &Frame, int Corners, float ScreenPixelSize, ColorRGBA AccentColor)
	{
		if(pGraphics == nullptr || !pGraphics->HasRoundedRectSdf() || !Frame.m_HasContent)
			return;

		const ColorRGBA Transparent(0.0f, 0.0f, 0.0f, 0.0f);
		pGraphics->RenderRoundedRectSdf(HudRoundedRectSdfParams(Frame.m_Outer, Frame.m_Radius, Corners,
			Transparent, DummyMiniViewFrameColor(), Frame.m_BezelWidth, ScreenPixelSize));
		if(Frame.m_AccentWidth > 0.0f)
			pGraphics->RenderRoundedRectSdf(HudRoundedRectSdfParams(Frame.m_Accent, Frame.m_AccentRadius, Corners,
				Transparent, AccentColor, Frame.m_AccentWidth, ScreenPixelSize));
		if(Frame.m_RimWidth > 0.0f)
			pGraphics->RenderRoundedRectSdf(HudRoundedRectSdfParams(Frame.m_Outer, Frame.m_Radius, Corners,
				Transparent, DummyMiniViewRimColor(), Frame.m_RimWidth, ScreenPixelSize));
	}

	void DrawSmoothCircle(IGraphics *pGraphics, vec2 Center, float Radius, ColorRGBA Color)
	{
		if(pGraphics == nullptr || Radius <= 0.0f)
			return;

		constexpr int NumSegments = 48;
		pGraphics->TextureClear();
		pGraphics->QuadsBegin();
		pGraphics->SetColor(Color);
		pGraphics->DrawCircle(Center.x, Center.y, Radius, NumSegments);
		pGraphics->QuadsEnd();
	}

	void DrawMediaIslandArcGeometry(IGraphics *pGraphics, vec2 Center, float Radius, float Thickness, float Progress, ColorRGBA Color)
	{
		Progress = std::clamp(Progress, 0.0f, 1.0f);
		if(pGraphics == nullptr || Radius <= 0.0f || Thickness <= 0.0f || Progress <= 0.0f)
			return;

		constexpr int MaxSegments = 64;
		constexpr float Pi = 3.14159265359f;
		const int NumSegments = std::max(1, (int)std::ceil(MaxSegments * Progress));
		const float OuterRadius = Radius + Thickness * 0.5f;
		const float InnerRadius = std::max(0.0f, Radius - Thickness * 0.5f);
		const float Sweep = 2.0f * Pi * Progress;
		std::array<IGraphics::CFreeformItem, MaxSegments> aSegments;
		for(int i = 0; i < NumSegments; ++i)
		{
			const float Angle0 = Sweep * i / NumSegments;
			const float Angle1 = Sweep * (i + 1) / NumSegments;
			const vec2 Direction0(std::sin(Angle0), -std::cos(Angle0));
			const vec2 Direction1(std::sin(Angle1), -std::cos(Angle1));
			aSegments[i] = IGraphics::CFreeformItem(
				Center + Direction0 * OuterRadius,
				Center + Direction1 * OuterRadius,
				Center + Direction0 * InnerRadius,
				Center + Direction1 * InnerRadius);
		}

		pGraphics->TextureClear();
		pGraphics->QuadsBegin();
		pGraphics->SetColor(Color);
		pGraphics->QuadsDrawFreeform(aSegments.data(), NumSegments);
		pGraphics->QuadsEnd();
	}

	ColorRGBA MediaIslandCountdownColor(EHudMediaIslandCountdownType Type)
	{
		switch(Type)
		{
		case EHudMediaIslandCountdownType::SWAP: return ColorRGBA(0.10f, 0.90f, 1.0f, 1.0f);
		case EHudMediaIslandCountdownType::SWITCH: return ColorRGBA(1.0f, 0.55f, 0.10f, 1.0f);
		case EHudMediaIslandCountdownType::MUTE: return ColorRGBA(1.0f, 0.20f, 0.24f, 1.0f);
		}
		return ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f);
	}

	// 灵动岛连接质量分档（用户校准：数据流量图标，Phosphor cell-signal 按档位）。
	// 语义对齐系统状态栏：图标常驻信息栈左缘。对局中按延迟分三档，
	// 未连接/延迟未知显示 NONE（空信号档、暗色），不隐藏——否则主菜单
	// 与断线时用户根本看不到该图标。
	enum class EHudConnectionQuality
	{
		NONE = 0,
		LOW,
		MEDIUM,
		HIGH,
	};
	// 延迟源：对局中用快照本地玩家的服务器广播延迟（与计分板同源、实时）；
	// m_CurrentServerInfo.m_Latency 是 client 主动探测的往返值，对局内每 10 分钟
	// 才刷新一次，用它分档会长期停留在旧档位（用户实测 44ms 显示两格）。
	// 快照不可用（未进图/断线瞬间）时回退 serverinfo 探测值。
	int HudConnectionLatency(const IClient *pClient, const CGameClient *pGameClient)
	{
		if(pClient == nullptr || pClient->State() != IClient::STATE_ONLINE)
			return -1;
		int Latency = -1;
		if(pGameClient != nullptr && pGameClient->m_Snap.m_LocalClientId >= 0 &&
			pGameClient->m_Snap.m_LocalClientId < MAX_CLIENTS &&
			pGameClient->m_Snap.m_apPlayerInfos[pGameClient->m_Snap.m_LocalClientId] != nullptr)
			Latency = pGameClient->m_Snap.m_apPlayerInfos[pGameClient->m_Snap.m_LocalClientId]->m_Latency;
		if(Latency <= 0)
			Latency = pClient->ServerInfo().m_Latency;
		return Latency;
	}

	EHudConnectionQuality HudConnectionQuality(int Latency)
	{
		if(Latency <= 0)
			return EHudConnectionQuality::NONE;
		if(Latency <= 60)
			return EHudConnectionQuality::HIGH;
		if(Latency <= 130)
			return EHudConnectionQuality::MEDIUM;
		return EHudConnectionQuality::LOW;
	}
	struct SLeftWingDetail
	{
		char m_aLabel[128]{};
		float m_IconWidth = 0.0f;
		float m_LabelWidth = 0.0f;
		float Width() const { return m_IconWidth + m_LabelWidth; }
	};

	SLeftWingDetail BuildLeftWingDetail(const SHudMediaIslandLeftWingPlan &Plan, ITextRender &TextRender, float Font, int Latency, const char *pFrozen, const char *pRecording)
	{
		SLeftWingDetail Detail;
		if(Plan.m_FrozenOnLeft)
			str_copy(Detail.m_aLabel, pFrozen);
		else if(Plan.m_RecordingOnLeft)
			str_copy(Detail.m_aLabel, pRecording);
		else if(Plan.m_MapProgressOnLeft)
			str_copy(Detail.m_aLabel, "100.0%");
		else if(Plan.m_SignalSplitLeft && Latency > 0)
			str_format(Detail.m_aLabel, sizeof(Detail.m_aLabel), "%dms", Latency);
		else if(Plan.m_SignalSplitLeft)
			str_copy(Detail.m_aLabel, "--");
		else
			return Detail;
		Detail.m_IconWidth = Plan.m_SignalSplitLeft ? QmHudConnectionSignalSlot().m_Width : Font + QmHudMediaIslandScaled(1.0f);
		Detail.m_LabelWidth = std::min(QmHudMediaIslandScaled(42.0f), TextRender.TextWidth(Font, Detail.m_aLabel));
		return Detail;
	}

	float IslandPanelWidth(bool SwapActive, bool VoteActive)
	{
		const float VoteWidth = VoteActive ? 126.0f : 0.0f;
		return std::max(SwapActive ? 116.0f : 0.0f, VoteWidth);
	}

	void DrawMediaIslandOuterShadowFallback(IGraphics *pGraphics, const SHudMediaIslandSdfRenderState &State)
	{
		if(pGraphics == nullptr || State.m_OuterShadowSize <= 0.0f || State.m_OuterShadowOpacity <= 0.0f)
			return;

		constexpr int LayerCount = 4;
		const ColorRGBA LayerColor(0.0f, 0.0f, 0.0f, std::clamp(State.m_OuterShadowOpacity, 0.0f, 1.0f) / LayerCount);
		for(int Layer = LayerCount; Layer >= 1; --Layer)
		{
			const float Expansion = State.m_OuterShadowSize * Layer / LayerCount;
			DrawSmoothRoundedRect(
				pGraphics,
				State.m_MainRect.x - Expansion,
				State.m_MainRect.y - Expansion,
				State.m_MainRect.w + Expansion * 2.0f,
				State.m_MainRect.h + Expansion * 2.0f,
				State.m_MainRadius + Expansion,
				LayerColor,
				State.m_MainCorners);
			for(int i = 0; i < State.m_ItemCount; ++i)
			{
				const SHudMediaIslandSdfItem &Item = State.m_Items[i];
				const float Radius = std::max(0.0f, std::min(Item.m_Radii.x, Item.m_Radii.y));
				DrawSmoothRoundedRect(
					pGraphics,
					Item.m_Center.x - Item.m_Radii.x - Expansion,
					Item.m_Center.y - Item.m_Radii.y - Expansion,
					Item.m_Radii.x * 2.0f + Expansion * 2.0f,
					Item.m_Radii.y * 2.0f + Expansion * 2.0f,
					Radius + Expansion,
					LayerColor);
			}
			if(State.m_HasRightCapsule && State.m_RightCapsule.m_Rect.w > 0.0f && State.m_RightCapsule.m_Rect.h > 0.0f)
			{
				const CUIRect &Rect = State.m_RightCapsule.m_Rect;
				DrawSmoothRoundedRect(
					pGraphics,
					Rect.x - Expansion,
					Rect.y - Expansion,
					Rect.w + Expansion * 2.0f,
					Rect.h + Expansion * 2.0f,
					State.m_RightCapsule.m_Radius + Expansion,
					LayerColor,
					IGraphics::CORNER_ALL);
			}
		}
	}

	void DrawMediaIslandGeometryFallback(IGraphics *pGraphics, const SHudMediaIslandSdfRenderState &State)
	{
		if(pGraphics == nullptr)
			return;
		DrawMediaIslandOuterShadowFallback(pGraphics, State);
		DrawSmoothRoundedRect(pGraphics, State.m_MainRect.x, State.m_MainRect.y, State.m_MainRect.w, State.m_MainRect.h, State.m_MainRadius, State.m_BackgroundColor, State.m_MainCorners);
		for(int i = 0; i < State.m_ItemCount; ++i)
		{
			const SHudMediaIslandSdfItem &Item = State.m_Items[i];
			const float Radius = std::max(0.0f, std::min(Item.m_Radii.x, Item.m_Radii.y));
			DrawSmoothRoundedRect(
				pGraphics,
				Item.m_Center.x - Item.m_Radii.x,
				Item.m_Center.y - Item.m_Radii.y,
				Item.m_Radii.x * 2.0f,
				Item.m_Radii.y * 2.0f,
				Radius,
				State.m_BackgroundColor);
			if(Item.m_ContentAlpha > 0.001f)
			{
				const float RingRadius = State.m_RingRadius * Item.m_ContentScale;
				const float RingThickness = State.m_RingThickness * Item.m_ContentScale;
				DrawMediaIslandArcGeometry(pGraphics, Item.m_Center, RingRadius, RingThickness, 1.0f, Item.m_RingColor.WithAlpha(Item.m_RingColor.a * 0.18f * Item.m_ContentAlpha));
				DrawMediaIslandArcGeometry(pGraphics, Item.m_Center, RingRadius, RingThickness, Item.m_CountdownProgress, Item.m_RingColor.WithAlpha(Item.m_RingColor.a * Item.m_ContentAlpha));
			}
		}
		if(State.m_AttachedCard.m_Rect.w > 0.0f && State.m_AttachedCard.m_Rect.h > 0.0f)
		{
			const CUIRect &Rect = State.m_AttachedCard.m_Rect;
			DrawSmoothRoundedRect(pGraphics, Rect.x, Rect.y, Rect.w, Rect.h, State.m_AttachedCard.m_Radius, State.m_BackgroundColor, IGraphics::CORNER_ALL);
		}
		if(State.m_HasRightCapsule && State.m_RightCapsule.m_Rect.w > 0.0f && State.m_RightCapsule.m_Rect.h > 0.0f)
		{
			const CUIRect &Rect = State.m_RightCapsule.m_Rect;
			DrawSmoothRoundedRect(pGraphics, Rect.x, Rect.y, Rect.w, Rect.h, State.m_RightCapsule.m_Radius, State.m_BackgroundColor, IGraphics::CORNER_ALL);
		}
	}

	void DrawMediaIslandCountdownSatellite(
		IGraphics *pGraphics,
		vec2 Center,
		float SatelliteRadius,
		float RingRadius,
		float RingThickness,
		float Progress,
		float Alpha,
		float ScreenPixelSize,
		ColorRGBA BackgroundColor,
		ColorRGBA RingColor)
	{
		Alpha = std::clamp(Alpha, 0.0f, 1.0f);
		if(pGraphics == nullptr || SatelliteRadius <= 0.0f || RingRadius <= 0.0f || RingThickness <= 0.0f || Alpha <= 0.0f)
			return;

		BackgroundColor.a *= Alpha;
		SHudMediaIslandSdfRenderState State;
		State.m_MainRect = {Center.x - SatelliteRadius, Center.y - SatelliteRadius, SatelliteRadius * 2.0f, SatelliteRadius * 2.0f};
		State.m_MainRadius = SatelliteRadius;
		State.m_MainCorners = IGraphics::CORNER_ALL;
		State.m_ItemCount = 1;
		State.m_Items[0].m_Center = Center;
		State.m_Items[0].m_Radii = vec2();
		State.m_Items[0].m_ContentAlpha = Alpha;
		State.m_Items[0].m_CountdownProgress = std::clamp(Progress, 0.0f, 1.0f);
		State.m_Items[0].m_RingColor = RingColor;
		State.m_RingRadius = RingRadius;
		State.m_RingThickness = RingThickness;
		State.m_BackgroundColor = BackgroundColor;
		State.m_ScreenPixelSize = std::max(ScreenPixelSize, 0.0001f);
		State.m_OuterShadowSize = State.m_ScreenPixelSize * MEDIA_ISLAND_OUTER_SHADOW_PIXELS;
		State.m_OuterShadowOpacity = MEDIA_ISLAND_OUTER_SHADOW_OPACITY * BackgroundColor.a;
		State.m_Rect = QmHudMediaIslandSdfOuterRect(State);

		IGraphics::SMediaIslandSdfParams GpuSdfParams;
		if(!QmHudMediaIslandBuildGpuSdfParams(State, GpuSdfParams))
			return;
		if(pGraphics->HasMediaIslandSdf())
			pGraphics->RenderMediaIslandSdf(GpuSdfParams);
		else
			DrawMediaIslandGeometryFallback(pGraphics, State);
	}

	EQmIcon MediaIslandCountdownIcon(EHudMediaIslandCountdownType Type, bool Completed = false, bool SwapOutgoing = false)
	{
		if(Completed)
			return EQmIcon::CHECK;
		switch(Type)
		{
		case EHudMediaIslandCountdownType::SWAP: return SwapOutgoing ? EQmIcon::ARROW_RIGHT : EQmIcon::ARROW_LEFT;
		case EHudMediaIslandCountdownType::SWITCH: return EQmIcon::SWAP;
		case EHudMediaIslandCountdownType::MUTE: return EQmIcon::SPEAKER_SLASH;
		}
		return EQmIcon::COUNT;
	}

	const char *MediaIslandCountdownFontIcon(EQmIcon Icon)
	{
		switch(Icon)
		{
		case EQmIcon::CHECK: return "\xEE\x86\x82";
		case EQmIcon::ARROW_LEFT: return "\xEE\x81\x98";
		case EQmIcon::ARROW_RIGHT: return "\xEE\x81\xAC";
		case EQmIcon::SWAP: return "\xEE\xA0\xBC";
		case EQmIcon::SPEAKER_SLASH: return "\xEE\x91\x9A";
		default: return nullptr;
		}
	}

	// Rotation 为弧度，绕四边形中心旋转（QuadsSetRotation 的中心就是 quad 中心）；
	// 封面是圆形贴图，转起来只是图案在转，轮廓不变。
	void DrawIslandLyric(IGraphics &Graphics, ITextRender &TextRender, const CUIRect &Row, const char *pLine, float Size, ColorRGBA Color, float Progress)
	{
		if(Row.w <= 0 || !pLine[0])
			return;
		const float Width = TextRender.TextWidth(Size, pLine);
		const float X = Row.x - QmLyricsScrollOffset(Width, Row.w, Progress);
		const float Y = Row.y + (Row.h - Size) * 0.5f;
		float X0, Y0, X1, Y1;
		Graphics.GetScreen(&X0, &Y0, &X1, &Y1);
		if(X1 <= X0 || Y1 <= Y0)
			return;
		const float ScaleX = Graphics.ScreenWidth() / (X1 - X0);
		const float ScaleY = Graphics.ScreenHeight() / (Y1 - Y0);
		const int Left = std::max(0, (int)std::floor((Row.x - X0) * ScaleX));
		const int Top = std::max(0, (int)std::floor((Row.y - Y0) * ScaleY));
		const int Bottom = std::min(Graphics.ScreenHeight(), (int)std::ceil((Row.y + Row.h - Y0) * ScaleY));
		const auto Draw = [&](float End, float Alpha) {
			const int Right = std::min(Graphics.ScreenWidth(), (int)std::ceil((std::min(Row.x + Row.w, End) - X0) * ScaleX));
			if(Right <= Left || Bottom <= Top)
				return;
			Graphics.ClipEnable(Left, Top, Right - Left, Bottom - Top);
			TextRender.TextColor(Color.WithMultipliedAlpha(Alpha));
			TextRender.Text(X, Y, Size, pLine, -1.0f);
			Graphics.ClipDisable();
		};
		const bool Timed = std::isfinite(Progress) && Progress >= 0.0f && Progress < 1.0f;
		Draw(Row.x + Row.w, Timed ? 0.48f : 1.0f);
		if(Timed)
			Draw(X + Width * Progress, 1.0f);
	}

	// Keep cover UVs in HUD space, including when the editor scales the island.
	bool DrawIslandArt(IGraphics *pGraphics, IGraphics::CTextureHandle Texture, const CUIRect &Art)
	{
		if(!Texture.IsValid() || Texture.IsNullTexture() || !pGraphics->IsTextureHandleAllocated(Texture))
			return false;
		pGraphics->WrapClamp();
		pGraphics->TextureSet(Texture);
		pGraphics->QuadsBegin();
		pGraphics->SetColor(1, 1, 1, 1);
		const auto Band = [&](float Top, float Bottom, float A, float B) {
			pGraphics->QuadsSetSubsetFree(A, Top, 1 - A, Top, B, Bottom, 1 - B, Bottom);
			const float L = Art.x, R = Art.x + Art.w;
			const float Y0 = Art.y + Top * Art.h, Y1 = Art.y + Bottom * Art.h;
			const IGraphics::CFreeformItem Quad(L + A * Art.w, Y0, R - A * Art.w, Y0,
				L + B * Art.w, Y1, R - B * Art.w, Y1);
			pGraphics->QuadsDrawFreeform(&Quad, 1);
		};
		constexpr float Radius = 0.27f;
		Band(Radius, 1 - Radius, 0, 0);
		float Top = 0, Inset = Radius;
		for(int i = 1; i <= 6; ++i)
		{
			const float Angle = i * (pi / 12.0f);
			const float Bottom = Radius * (1 - std::cos(Angle));
			const float Next = Radius * (1 - std::sin(Angle));
			Band(Top, Bottom, Inset, Next);
			Band(1 - Bottom, 1 - Top, Next, Inset);
			Top = Bottom;
			Inset = Next;
		}
		pGraphics->QuadsSetSubset(0, 0, 1, 1);
		pGraphics->QuadsEnd();
		pGraphics->WrapNormal();
		pGraphics->TextureClear();
		return true;
	}

	bool BuildSwapCountdownInfo(const CGameClient &GameClient, IClient &Client, int Dummy, const SSwapCountdownState &State, SSwapCountdownInfo &Out)
	{
		if(Dummy < 0 || Dummy >= NUM_DUMMIES)
			return false;

		const auto InstanceId = QmSwapCountdownDisplayId(State.m_InstanceId, Dummy);
		if(!InstanceId)
			return false;

		const int StartTick = State.m_StartTick;
		if(StartTick <= 0)
			return false;

		const int TickSpeed = Client.GameTickSpeed();
		const int CurTick = Client.GameTick(Dummy);
		const SHudMediaIslandSwapLifecycle Lifecycle = QmHudMediaIslandSwapLifecycle(StartTick, CurTick, TickSpeed);
		if(!Lifecycle.m_Visible)
			return false;

		const char *pCounterpart = State.m_Counterpart.c_str();
		if(pCounterpart[0] == '\0')
			pCounterpart = "?";
		const int TargetClientId = GameClient.m_aLocalIds[Dummy];
		const char *pLocal = TargetClientId >= 0 && TargetClientId < MAX_CLIENTS && GameClient.m_aClients[TargetClientId].m_aName[0] != '\0' ?
					     GameClient.m_aClients[TargetClientId].m_aName :
					     (Dummy == 0 ? Client.PlayerName() : Client.DummyName());
		const int SecondsLeft = Lifecycle.m_SecondsLeft;
		Out.m_Dummy = Dummy;
		Out.m_InstanceId = *InstanceId;
		Out.m_StartTick = StartTick;
		Out.m_Outgoing = State.m_Outgoing;
		Out.m_Lifecycle = Lifecycle;
		const char *pFrom = Out.m_Outgoing ? pLocal : pCounterpart;
		const char *pTo = Out.m_Outgoing ? pCounterpart : pLocal;
		str_copy(Out.m_aFromName, pFrom);
		str_copy(Out.m_aToName, pTo);
		int CounterpartId = -1;
		for(int i = 0; i < MAX_CLIENTS; ++i)
		{
			if(GameClient.m_aClients[i].m_Active && str_comp(GameClient.m_aClients[i].m_aName, pCounterpart) == 0)
			{
				CounterpartId = i;
				break;
			}
		}
		Out.m_FromClientId = Out.m_Outgoing ? TargetClientId : CounterpartId;
		Out.m_ToClientId = Out.m_Outgoing ? CounterpartId : TargetClientId;
		if(!Lifecycle.m_Completed)
		{
			str_format(Out.m_aText, sizeof(Out.m_aText), Localize("%s → %s: swap in %d s"), pFrom, pTo, SecondsLeft);
			Out.m_TextColor = ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f);
		}
		else
		{
			str_format(Out.m_aText, sizeof(Out.m_aText), Localize("%s → %s: swap ready!"), pFrom, pTo);
			Out.m_TextColor = ColorRGBA(0.5f, 1.0f, 0.5f, 1.0f);
		}

		return true;
	}

	bool BuildSwapCountdownList(const CGameClient &GameClient, IClient &Client, SSwapCountdownList &Out)
	{
		Out.m_Count = 0;
		for(int Dummy = 0; Dummy < NUM_DUMMIES; ++Dummy)
		{
			if(!QmHudMediaIslandSwapVisibleForConnection(Dummy, g_Config.m_ClDummy))
				continue;
			for(const SSwapCountdownState &State : GameClient.m_TClient.GetSwapCountdowns(Dummy))
			{
				if(Out.m_Count < (int)Out.m_aInfos.size() && BuildSwapCountdownInfo(GameClient, Client, Dummy, State, Out.m_aInfos[Out.m_Count]))
					++Out.m_Count;
			}
		}
		return Out.m_Count > 0;
	}

	float ResolveAnimatedLayoutValueEx(CUiV2AnimationRuntime &AnimRuntime, uint64_t NodeKey, EUiAnimProperty Property, float Target, float &LastTarget, float DurationSec, float DelaySec, EEasing Easing)
	{
		LastTarget = Target;
		if(DelaySec > 0.0f)
			return ResolveUiAnimValue(AnimRuntime, NodeKey, Property, Target, DurationSec + DelaySec, Easing);
		return ResolveUiAnimValue(AnimRuntime, NodeKey, Property, Target, DurationSec, Easing);
	}

	float ResolveAnimatedLayoutValue(CUiV2AnimationRuntime &AnimRuntime, uint64_t NodeKey, EUiAnimProperty Property, float Target, float &LastTarget)
	{
		return ResolveAnimatedLayoutValueEx(AnimRuntime, NodeKey, Property, Target, LastTarget, 0.10f, 0.0f, EEasing::EASE_OUT);
	}

	int GetMediaIslandSpectatorCount(const CGameClient &GameClient, const IClient &Client)
	{
		int Count = 0;
		if(Client.IsSixup())
		{
			for(int i = 0; i < MAX_CLIENTS; ++i)
			{
				if(i == GameClient.m_aLocalIds[0] || (Client.DummyConnected() && i == GameClient.m_aLocalIds[1]))
					continue;

				if(Client.m_TranslationContext.m_aClients[i].m_PlayerFlags7 & protocol7::PLAYERFLAG_WATCHING)
					++Count;
			}
		}
		else if(const CNetObj_SpectatorCount *pSpectatorCount = GameClient.m_Snap.m_pSpectatorCount)
		{
			Count = std::max(pSpectatorCount->m_NumSpectators, 0);
		}

		return Count;
	}

}

CHud::CHud()
{
	m_DDRaceEffectsTextContainerIndex.Reset();
	m_PlayerAngleTextContainerIndex.Reset();
	m_PlayerPrevAngle = -INFINITY;
	m_DiagnosticLossSignature = UINT64_MAX;
	m_LocalTimeV2AnimState.Reset();
	m_MediaIslandAnimState.Reset();
	m_MediaIslandFrameCache.Reset();
	m_RecordingStatusAnimState.Reset();
	m_SwitchCountdownAnimState.Reset();
	ResetSwitchCountdownRings();
	m_SwitchCountdownTracker.Reset();
	m_HookCountdownRing.Reset();
	m_MediaIslandMuteState.Reset();
	m_vLocalTimeLayoutChildrenScratch.resize(1);

	for(int i = 0; i < 2; i++)
	{
		m_aPlayerSpeedTextContainers[i].Reset();
		m_aPlayerPrevSpeed[i] = -INFINITY;
		m_aPlayerPositionContainers[i].Reset();
		m_aPlayerPrevPosition[i] = -INFINITY;
	}
}

void CHud::HandleSpamProtectionMessage(const char *pMessage)
{
	if(pMessage == nullptr || Client()->State() == IClient::STATE_DEMOPLAYBACK)
		return;

	const char *pMainName = Client()->PlayerName();
	const int MainId = GameClient()->m_aLocalIds[0];
	if(MainId >= 0 && MainId < MAX_CLIENTS && GameClient()->m_aClients[MainId].m_aName[0] != '\0')
		pMainName = GameClient()->m_aClients[MainId].m_aName;

	const char *pDummyName = "";
	if(Client()->DummyConnected())
	{
		pDummyName = Client()->DummyName();
		const int DummyId = GameClient()->m_aLocalIds[1];
		if(DummyId >= 0 && DummyId < MAX_CLIENTS && GameClient()->m_aClients[DummyId].m_aName[0] != '\0')
			pDummyName = GameClient()->m_aClients[DummyId].m_aName;
	}

	int Seconds = 0;
	const EHudMediaIslandMuteMessage Message = QmHudParseSpamProtectionMute(pMessage, pMainName, pDummyName, Seconds);
	if(Message == EHudMediaIslandMuteMessage::NONE || Seconds <= 0)
		return;

	auto &MuteState = m_MediaIslandMuteState;
	const int64_t Now = time_get();
	const int64_t RemainingTicks = static_cast<int64_t>(Seconds) * time_freq();
	if(Message == EHudMediaIslandMuteMessage::SPAM_BROADCAST)
	{
		const bool Duplicate = MuteState.m_Confirmed && Now < MuteState.m_EndTick && std::abs(MuteState.m_DurationTicks - RemainingTicks) < time_freq();
		if(Duplicate)
			return;
		MuteState.m_Confirmed = true;
		MuteState.m_TriggerTick = Now;
		MuteState.m_DurationTicks = RemainingTicks;
		MuteState.m_EndTick = Now + RemainingTicks;
	}
	else if(MuteState.m_Confirmed && Now < MuteState.m_EndTick)
	{
		MuteState.m_EndTick = Now + RemainingTicks;
	}
}

void CHud::ResetHudContainers()
{
	for(auto &ScoreInfo : m_aScoreInfo)
	{
		TextRender()->DeleteTextContainer(ScoreInfo.m_OptionalNameTextContainerIndex);
		TextRender()->DeleteTextContainer(ScoreInfo.m_TextRankContainerIndex);
		TextRender()->DeleteTextContainer(ScoreInfo.m_TextScoreContainerIndex);
		Graphics()->DeleteQuadContainer(ScoreInfo.m_RoundRectQuadContainerIndex);

		ScoreInfo.Reset();
	}

	TextRender()->DeleteTextContainer(m_DDRaceEffectsTextContainerIndex);
	TextRender()->DeleteTextContainer(m_PlayerAngleTextContainerIndex);
	m_PlayerPrevAngle = -INFINITY;
	for(int i = 0; i < 2; i++)
	{
		TextRender()->DeleteTextContainer(m_aPlayerSpeedTextContainers[i]);
		m_aPlayerPrevSpeed[i] = -INFINITY;
		TextRender()->DeleteTextContainer(m_aPlayerPositionContainers[i]);
		m_aPlayerPrevPosition[i] = -INFINITY;
	}

	m_DiagnosticLossSignature = UINT64_MAX;
	m_LocalTimeV2AnimState.Reset();
	m_MediaIslandAnimState.Reset();
	m_MediaIslandFrameCache.Reset();
	m_RecordingStatusAnimState.Reset();
	m_SwitchCountdownAnimState.Reset();
	ResetSwitchCountdownRings();
	m_SwitchCountdownTracker.Reset();
	m_HookCountdownRing.Reset();
	m_WeaponBarAnim.Reset();
}

void CHud::OnWindowResize()
{
	ResetHudContainers();
}

void CHud::OnReset()
{
	m_FinishSummarySurface.Reset(*Graphics());
	m_MainIslandAnchorValid = false;
	m_MainIslandAnchor = {};
	m_MessageMotion = {};
	m_TimeCpDiff = 0.0f;
	m_DDRaceTime = 0;
	m_FinishTimeLastReceivedTick = 0;
	m_TimeCpLastReceivedTick = 0;
	m_ShowFinishTime = false;
	m_aPlayerRecord[0] = -1.0f;
	m_aPlayerRecord[1] = -1.0f;
	m_aPlayerSpeed[0] = 0;
	m_aPlayerSpeed[1] = 0;
	m_aLastPlayerSpeedChange[0] = ESpeedChange::NONE;
	m_aLastPlayerSpeedChange[1] = ESpeedChange::NONE;
	m_LastSpectatorCountTick = 0;
	for(auto &Progress : m_aIslandMapProgress)
		Progress.Reset();
	for(auto &Progress : m_aMapProgress)
		Progress.Reset();
	m_MediaIslandAnimState.Reset();
	m_MediaIslandFrameCache.Reset();
	m_MediaIslandMuteState.Reset();
	m_RecordingStatusAnimState.Reset();

	ResetHudContainers();
}

void CHud::OnShutdown()
{
	m_QqIcon.Shutdown(Graphics());
}

void CHud::OnInit()
{
	OnReset();
	m_QqIcon.Init(Graphics());

	Graphics()->SetColor(1.0, 1.0, 1.0, 1.0);

	m_HudQuadContainerIndex = Graphics()->CreateQuadContainer(false);
	Graphics()->QuadsSetSubset(0, 0, 1, 1);
	PrepareAmmoHealthAndArmorQuads();

	// all cursors for the different weapons
	for(int i = 0; i < NUM_WEAPONS; ++i)
	{
		float ScaleX, ScaleY;
		Graphics()->GetSpriteScale(g_pData->m_Weapons.m_aId[i].m_pSpriteCursor, ScaleX, ScaleY);
		m_aCursorOffset[i] = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, 64.f * ScaleX, 64.f * ScaleY);
	}

	// the flags
	m_FlagOffset = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, 0.f, 0.f, 8.f, 16.f);

	PreparePlayerStateQuads();

	Graphics()->QuadContainerUpload(m_HudQuadContainerIndex);
}

void CHud::DestroyDummyMiniViewRenderTarget()
{
	if(m_DummyMiniViewGraphicsVersion == Graphics()->GraphicsResourcesResetVersion())
		Graphics()->DestroyRenderTarget(&m_DummyMiniViewRenderTarget);
	else
		m_DummyMiniViewRenderTarget.Invalidate();
	m_DummyMiniViewRenderTargetWidth = 0;
	m_DummyMiniViewRenderTargetHeight = 0;
}

IGraphics::CRenderTargetHandle CHud::MediaIslandBlurBackdrop()
{
	if(!QmHudMediaIslandShouldPrepareBackdropBlur(g_Config.m_QmHudIslandBgOpacity, g_Config.m_QmGaussianBlur != 0) || !Graphics()->HasMediaIslandSdf())
		return IGraphics::CRenderTargetHandle();
	// 共享背景层已冻结，HUD 按需复用本帧模糊，无需自行捕获交换链。
	Ui()->PrepareGaussianBlur();
	if(!Ui()->GaussianBlurTargetReady())
		return IGraphics::CRenderTargetHandle();
	return Ui()->GaussianBlurTarget();
}

void CHud::OnRelease()
{
	m_FinishSummarySurface.Reset(*Graphics());
	DestroyDummyMiniViewRenderTarget();
	m_MediaIslandFrameCache.Reset();
}

void CHud::RenderGameTimer()
{
	SHudGameTimerInfo TimerInfo = BuildHudGameTimerInfo(*GameClient(), *Client(), TextRender(), m_Width);
	const bool Preview = GameClient()->m_HudEditor.IsActive() && g_Config.m_ClShowhudTimer && !TimerInfo.m_Visible;
	if(!TimerInfo.m_Visible && !Preview)
		return;
	if(Preview)
	{
		str_copy(TimerInfo.m_aText, "11:56.13", sizeof(TimerInfo.m_aText));
		TimerInfo.m_FontSize = 10.0f;
		TimerInfo.m_W = TextRender()->TextWidth(TimerInfo.m_FontSize, TimerInfo.m_aText, -1, -1.0f);
		TimerInfo.m_X = m_Width * 0.5f - TimerInfo.m_W * 0.5f;
		TimerInfo.m_Left = TimerInfo.m_X;
		TimerInfo.m_Visible = true;
		TimerInfo.m_Alpha = 1.0f;
		TimerInfo.m_IsCritical = false;
	}

	const SHudTopTimerCapsuleInfo TimerCapsule = BuildHudTopTimerCapsuleInfo(TimerInfo);
	if(!TimerCapsule.m_Visible)
		return;

	float RecordingScreenX0, RecordingScreenY0, RecordingScreenX1, RecordingScreenY1;
	Graphics()->GetScreen(&RecordingScreenX0, &RecordingScreenY0, &RecordingScreenX1, &RecordingScreenY1);
	const float RecordingDotScreenPixelSize = QmHudMediaIslandScreenPixelSize(
		RecordingScreenX0, RecordingScreenY0, RecordingScreenX1, RecordingScreenY1, Graphics()->ScreenWidth(), Graphics()->ScreenHeight());

	constexpr float TimerRadius = QmHudMediaIslandScaled(8.0f);
	constexpr float StatusSectionGap = QmHudMediaIslandScaled(3.0f);
	constexpr float StatusPaddingLeft = QmHudMediaIslandScaled(4.0f);
	constexpr float StatusPaddingRight = QmHudMediaIslandScaled(5.0f);
	constexpr float StatusDotSize = QmHudMediaIslandScaled(5.0f);
	constexpr float StatusDotGap = QmHudMediaIslandScaled(4.0f);
	constexpr float StatusFontSize = QmHudMediaIslandScaled(5.3f);

	char aRecordingBuf[512];
	const bool ShowRecordingStatus = BuildHudRecordingStatusText(*GameClient(), aRecordingBuf, sizeof(aRecordingBuf));
	const float StatusTextWidth = ShowRecordingStatus ? std::round(TextRender()->TextBoundingBox(StatusFontSize, aRecordingBuf).m_W) : 0.0f;
	const float RawCollapsedWidth = StatusPaddingLeft + StatusDotSize + StatusPaddingRight;
	const float RawExpandedWidth = StatusPaddingLeft + StatusDotSize + StatusDotGap + StatusTextWidth + StatusPaddingRight;
	const bool ScoreboardExpanded = GameClient()->m_Scoreboard.IsActive();
	const float TimerBoxX = TimerCapsule.m_BoxX;
	const float TimerTextX = TimerCapsule.m_TextX;
	const float StatusSectionX = TimerBoxX + TimerCapsule.m_BoxW + StatusSectionGap;
	const float CollapsedWidth = RawCollapsedWidth;
	const float ExpandedWidth = RawExpandedWidth;
	const float TargetStatusWidth = ShowRecordingStatus ? (ScoreboardExpanded ? ExpandedWidth : CollapsedWidth) : 0.0f;
	const float TargetStatusAlpha = ShowRecordingStatus ? 1.0f : 0.0f;
	const float TargetTextAlpha = ShowRecordingStatus && ScoreboardExpanded ? 1.0f : 0.0f;

	CUiV2AnimationRuntime &AnimRuntime = GameClient()->UiRuntimeV2()->AnimRuntime();
	const uint64_t StatusBoxNode = HudRecordingStatusNodeKey("box");
	const uint64_t StatusTextNode = HudRecordingStatusNodeKey("text");
	if(!m_RecordingStatusAnimState.m_Initialized)
	{
		m_RecordingStatusAnimState.m_TargetWidth = TargetStatusWidth;
		m_RecordingStatusAnimState.m_TargetAlpha = TargetStatusAlpha;
		m_RecordingStatusAnimState.m_TargetTextAlpha = TargetTextAlpha;
		SetUiPresentationStateValue(AnimRuntime, StatusBoxNode, EUiAnimProperty::WIDTH, TargetStatusWidth);
		SetUiPresentationStateValue(AnimRuntime, StatusBoxNode, EUiAnimProperty::ALPHA, TargetStatusAlpha);
		SetUiPresentationStateValue(AnimRuntime, StatusTextNode, EUiAnimProperty::ALPHA, TargetTextAlpha);
		m_RecordingStatusAnimState.m_Initialized = true;
	}

	const float StatusWidth = ResolveAnimatedLayoutValueEx(AnimRuntime, StatusBoxNode, EUiAnimProperty::WIDTH, TargetStatusWidth, m_RecordingStatusAnimState.m_TargetWidth, 0.16f, 0.0f, EEasing::EASE_OUT);
	const float StatusAlpha = std::clamp(ResolveAnimatedLayoutValueEx(AnimRuntime, StatusBoxNode, EUiAnimProperty::ALPHA, TargetStatusAlpha, m_RecordingStatusAnimState.m_TargetAlpha, 0.10f, 0.0f, EEasing::EASE_OUT), 0.0f, 1.0f);
	const float StatusTextAlpha = std::clamp(ResolveAnimatedLayoutValueEx(AnimRuntime, StatusTextNode, EUiAnimProperty::ALPHA, TargetTextAlpha, m_RecordingStatusAnimState.m_TargetTextAlpha, 0.08f, 0.0f, EEasing::EASE_OUT), 0.0f, 1.0f);
	const bool RenderStatusSection = StatusWidth > 1.0f && StatusAlpha > 0.01f;
	const float CombinedWidth = TimerCapsule.m_BoxW + (RenderStatusSection ? (StatusSectionGap + StatusWidth) : 0.0f);
	const CUIRect TimerRect = {TimerBoxX, TimerCapsule.m_BoxY, CombinedWidth, TimerCapsule.m_BoxH};
	const auto HudEditorScope = GameClient()->m_HudEditor.BeginTransform(EHudEditorElement::GameTimer, TimerRect);

	const unsigned int PrevFlags = TextRender()->GetRenderFlags();
	const ColorRGBA PrevTextColor = TextRender()->GetTextColor();
	const ColorRGBA PrevOutlineColor = TextRender()->GetTextOutlineColor();
	TextRender()->SetRenderFlags(ETextRenderFlags::TEXT_RENDER_FLAG_NO_PIXEL_ALIGNMENT);
	TextRender()->TextOutlineColor(0.0f, 0.0f, 0.0f, 0.42f);

	DrawSmoothRoundedRect(Graphics(), TimerBoxX, TimerCapsule.m_BoxY, CombinedWidth, TimerCapsule.m_BoxH, TimerRadius, ColorRGBA(0.04f, 0.05f, 0.07f, 0.80f), HudEditorScope.m_Corners);
	if(TimerCapsule.m_IsCritical)
		TextRender()->TextColor(1.0f, 0.25f, 0.25f, TimerCapsule.m_Alpha);
	else
		TextRender()->TextColor(0.98f, 0.99f, 1.0f, 0.98f);
	TextRender()->Text(TimerTextX, TimerCapsule.m_TextY, TimerCapsule.m_FontSize, TimerCapsule.m_aText, -1.0f);

	if(RenderStatusSection)
	{
		const float DividerX = TimerBoxX + TimerCapsule.m_BoxW + StatusSectionGap * 0.5f;
		Graphics()->DrawRect(DividerX, TimerCapsule.m_BoxY + QmHudMediaIslandScaled(4.0f), QmHudMediaIslandScaled(0.75f), TimerCapsule.m_BoxH - QmHudMediaIslandScaled(8.0f), ColorRGBA(1.0f, 1.0f, 1.0f, 0.10f * StatusAlpha), IGraphics::CORNER_ALL, QmHudMediaIslandScaled(0.375f));

		const vec2 DotCenter(StatusSectionX + StatusPaddingLeft + StatusDotSize * 0.5f, TimerCapsule.m_BoxY + TimerCapsule.m_BoxH * 0.5f);
		(void)DotCenter;
		// 用户校准：录制状态不再显示红点；计分板（Tab）展开时保留文本状态显示。

		if(QmHudRecordingPresentation(ShowRecordingStatus, ScoreboardExpanded, false, false).RecordingTextAlpha(StatusTextAlpha) > 0.001f && StatusWidth > RawCollapsedWidth + QmHudMediaIslandScaled(2.0f))
		{
			const float TextX = StatusSectionX + StatusPaddingLeft + StatusDotSize + StatusDotGap;
			const float TextY = TimerCapsule.m_BoxY + (TimerCapsule.m_BoxH - StatusFontSize) * 0.5f - QmHudMediaIslandScaled(0.5f);
			TextRender()->TextColor(0.97f, 0.98f, 1.0f, 0.90f * StatusTextAlpha);
			TextRender()->Text(TextX, TextY, StatusFontSize, aRecordingBuf, -1.0f);
		}
	}

	TextRender()->TextColor(PrevTextColor);
	TextRender()->TextOutlineColor(PrevOutlineColor);
	TextRender()->SetRenderFlags(PrevFlags);
	GameClient()->m_HudEditor.EndTransform(HudEditorScope);
}

void CHud::RenderPauseNotification()
{
	const bool Paused = (GameClient()->m_Snap.m_pGameInfoObj->m_GameStateFlags & GAMESTATEFLAG_PAUSED) != 0;
	const bool GameOver = (GameClient()->m_Snap.m_pGameInfoObj->m_GameStateFlags & GAMESTATEFLAG_GAMEOVER) != 0;
	if(!Paused || GameOver)
		return;

	const char *pText = Localize("Game paused");
	float FontSize = 20.0f;
	float w = TextRender()->TextWidth(FontSize, pText, -1, -1.0f);
	const float X = 150.0f * Graphics()->ScreenAspect() - w / 2.0f;
	const float Y = 50.0f;
	const auto HudEditorScope = GameClient()->m_HudEditor.BeginTransform(EHudEditorElement::PauseNotification, {X, Y, w, FontSize + 4.0f});
	TextRender()->Text(X, Y, FontSize, pText, -1.0f);
	GameClient()->m_HudEditor.EndTransform(HudEditorScope);
}

void CHud::RenderSuddenDeath()
{
	const bool SuddenDeath = (GameClient()->m_Snap.m_pGameInfoObj->m_GameStateFlags & GAMESTATEFLAG_SUDDENDEATH) != 0;
	if(!SuddenDeath)
		return;

	float Half = m_Width / 2.0f;
	const char *pText = Localize("Sudden Death");
	float FontSize = 12.0f;
	float w = TextRender()->TextWidth(FontSize, pText, -1, -1.0f);
	const float X = Half - w / 2.0f;
	const float Y = 2.0f;
	const auto HudEditorScope = GameClient()->m_HudEditor.BeginTransform(EHudEditorElement::SuddenDeath, {X, Y, w, FontSize + 4.0f});
	TextRender()->Text(X, Y, FontSize, pText, -1.0f);
	GameClient()->m_HudEditor.EndTransform(HudEditorScope);
}

void CHud::RenderScoreHud()
{
	// render small score hud
	if(!(GameClient()->m_Snap.m_pGameInfoObj->m_GameStateFlags & GAMESTATEFLAG_GAMEOVER))
	{
		// 选框宽度跟随内容：分数位数、名次位数和旗帜/人物占位变化时都从左缘伸缩，
		// 不再用固定 150 宽的框把左侧空出来。
		const float EditorWidth = m_ScoreHudEditorWidth > 0.0f ? m_ScoreHudEditorWidth : 150.0f;
		const auto HudEditorScope = GameClient()->m_HudEditor.BeginTransform(EHudEditorElement::ScoreHud, {m_Width - EditorWidth, 229.0f, EditorWidth, 56.0f});
		const int ScoreHudCorners = HudEditorScope.m_Corners;
		float StartY = 229.0f; // the height of this display is 56, so EndY is 285

		const float ScoreSingleBoxHeight = 18.0f;

		bool ForceScoreInfoInit = !m_aScoreInfo[0].m_Initialized || !m_aScoreInfo[1].m_Initialized;
		m_aScoreInfo[0].m_Initialized = m_aScoreInfo[1].m_Initialized = true;

		if(GameClient()->IsTeamPlay() && GameClient()->m_Snap.m_pGameDataObj)
		{
			char aScoreTeam[2][16];
			str_format(aScoreTeam[TEAM_RED], sizeof(aScoreTeam[TEAM_RED]), "%d", GameClient()->m_Snap.m_pGameDataObj->m_TeamscoreRed);
			str_format(aScoreTeam[TEAM_BLUE], sizeof(aScoreTeam[TEAM_BLUE]), "%d", GameClient()->m_Snap.m_pGameDataObj->m_TeamscoreBlue);

			bool aRecreateTeamScore[2];

			const int aFlagCarrier[2] = {
				GameClient()->m_Snap.m_pGameDataObj->m_FlagCarrierRed,
				GameClient()->m_Snap.m_pGameDataObj->m_FlagCarrierBlue};

			bool RecreateRect = ForceScoreInfoInit;
			for(int t = 0; t < 2; t++)
			{
				if(m_aScoreInfo[t].m_RoundRectCorners != ScoreHudCorners)
					RecreateRect = true;
				aRecreateTeamScore[t] = str_comp(aScoreTeam[t], m_aScoreInfo[t].m_aScoreText) != 0 ||
							SScoreInfo::NeedsTextContainer(m_aScoreInfo[t].m_TextScoreContainerIndex, aScoreTeam[t]);
				if(aRecreateTeamScore[t])
				{
					m_aScoreInfo[t].m_ScoreTextWidth = TextRender()->TextWidth(14.0f, aScoreTeam[t], -1, -1.0f);
					str_copy(m_aScoreInfo[t].m_aScoreText, aScoreTeam[t]);
					RecreateRect = true;
				}
			}

			static float s_TextWidth100 = TextRender()->TextWidth(14.0f, "100", -1, -1.0f);
			float ScoreWidthMax = std::max(std::max(m_aScoreInfo[0].m_ScoreTextWidth, m_aScoreInfo[1].m_ScoreTextWidth), s_TextWidth100);
			float Split = 3.0f;
			float ImageSize = (GameClient()->m_Snap.m_pGameInfoObj->m_GameFlags & GAMEFLAG_FLAGS) ? 16.0f : Split;
			m_ScoreHudEditorWidth = QmScoreHudTeamBoxRect(m_Width, 229.0f, ScoreWidthMax, ImageSize, 56.0f).w;
			for(int t = 0; t < 2; t++)
			{
				const CUIRect TeamBox = QmScoreHudTeamBoxRect(m_Width, StartY + t * 20, ScoreWidthMax, ImageSize, ScoreSingleBoxHeight);
				// draw box
				if(RecreateRect)
				{
					Graphics()->DeleteQuadContainer(m_aScoreInfo[t].m_RoundRectQuadContainerIndex);

					if(t == 0)
						Graphics()->SetColor(0.975f, 0.17f, 0.17f, 0.3f);
					else
						Graphics()->SetColor(0.17f, 0.46f, 0.975f, 0.3f);
					m_aScoreInfo[t].m_RoundRectQuadContainerIndex = Graphics()->CreateRectQuadContainer(TeamBox.x, TeamBox.y, TeamBox.w, TeamBox.h, 5.0f, ScoreHudCorners);
					m_aScoreInfo[t].m_RoundRectCorners = ScoreHudCorners;
				}
				if(m_aScoreInfo[t].m_RoundRectQuadContainerIndex != -1)
				{
					Ui()->RenderGaussianBlur({TeamBox.x, TeamBox.y, TeamBox.w, TeamBox.h}, 1.0f, ScoreHudCorners, 5.0f);
					Graphics()->TextureClear();
					Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
					Graphics()->RenderQuadContainer(m_aScoreInfo[t].m_RoundRectQuadContainerIndex, -1);
				}

				// draw score
				if(aRecreateTeamScore[t])
				{
					CTextCursor Cursor;
					Cursor.SetPosition(vec2(m_Width - ScoreWidthMax + (ScoreWidthMax - m_aScoreInfo[t].m_ScoreTextWidth) / 2 - Split, StartY + t * 20 + (18.f - 14.f) / 2.f));
					Cursor.m_FontSize = 14.0f;
					TextRender()->RecreateTextContainer(m_aScoreInfo[t].m_TextScoreContainerIndex, &Cursor, aScoreTeam[t]);
				}
				if(m_aScoreInfo[t].m_TextScoreContainerIndex.Valid())
				{
					ColorRGBA TColor(1.f, 1.f, 1.f, 1.f);
					ColorRGBA TOutlineColor(0.f, 0.f, 0.f, 0.3f);
					TextRender()->RenderTextContainer(m_aScoreInfo[t].m_TextScoreContainerIndex, TColor, TOutlineColor);
				}

				if(GameClient()->m_Snap.m_pGameInfoObj->m_GameFlags & GAMEFLAG_FLAGS)
				{
					int BlinkTimer = (GameClient()->m_aFlagDropTick[t] != 0 &&
								 (Client()->GameTick(g_Config.m_ClDummy) - GameClient()->m_aFlagDropTick[t]) / Client()->GameTickSpeed() >= 25) ?
								 10 :
								 20;
					if(aFlagCarrier[t] == FLAG_ATSTAND || (aFlagCarrier[t] == FLAG_TAKEN && ((Client()->GameTick(g_Config.m_ClDummy) / BlinkTimer) & 1)))
					{
						// draw flag
						Graphics()->TextureSet(t == 0 ? GameClient()->m_GameSkin.m_SpriteFlagRed : GameClient()->m_GameSkin.m_SpriteFlagBlue);
						Graphics()->SetColor(1.f, 1.f, 1.f, 1.f);
						Graphics()->RenderQuadContainerAsSprite(m_HudQuadContainerIndex, m_FlagOffset, m_Width - ScoreWidthMax - ImageSize, StartY + 1.0f + t * 20);
					}
					else if(aFlagCarrier[t] >= 0)
					{
						// draw name of the flag holder
						int Id = aFlagCarrier[t] % MAX_CLIENTS;
						char aNameBuf[MAX_NAME_LENGTH];
						GameClient()->FormatStreamerName(Id, aNameBuf, sizeof(aNameBuf));
						const char *pName = aNameBuf;
						if(str_comp(pName, m_aScoreInfo[t].m_aPlayerNameText) != 0 || RecreateRect ||
							SScoreInfo::NeedsTextContainer(m_aScoreInfo[t].m_OptionalNameTextContainerIndex, pName))
						{
							str_copy(m_aScoreInfo[t].m_aPlayerNameText, pName);

							const float NameWidth = TextRender()->TextWidth(8.0f, pName, -1, -1.0f);

							CTextCursor Cursor;
							Cursor.SetPosition(vec2(QmScoreHudNameX(TeamBox.x, TeamBox.w, NameWidth, m_Width), StartY + (t + 1) * 20.0f - 2.0f));
							Cursor.m_FontSize = 8.0f;
							TextRender()->RecreateTextContainer(m_aScoreInfo[t].m_OptionalNameTextContainerIndex, &Cursor, pName);
						}

						if(m_aScoreInfo[t].m_OptionalNameTextContainerIndex.Valid())
						{
							ColorRGBA TColor(1.f, 1.f, 1.f, 1.f);
							ColorRGBA TOutlineColor(0.f, 0.f, 0.f, 0.3f);
							TextRender()->RenderTextContainer(m_aScoreInfo[t].m_OptionalNameTextContainerIndex, TColor, TOutlineColor);
						}

						// draw tee of the flag holder
						CTeeRenderInfo TeeInfo = GameClient()->m_aClients[Id].m_RenderInfo;
						TeeInfo.m_Size = ScoreSingleBoxHeight;

						RenderTools()->RenderIdleTeeAtCenter(&TeeInfo, vec2(m_Width - ScoreWidthMax - TeeInfo.m_Size / 2 - Split, StartY + (t * 20) + ScoreSingleBoxHeight / 2.0f));
					}
				}
				StartY += 8.0f;
			}
		}
		else
		{
			int Local = -1;
			int aPos[2] = {1, 2};
			const CNetObj_PlayerInfo *apPlayerInfo[2] = {nullptr, nullptr};
			int i = 0;
			for(int t = 0; t < 2 && i < MAX_CLIENTS && GameClient()->m_Snap.m_apInfoByScore[i]; ++i)
			{
				if(GameClient()->m_Snap.m_apInfoByScore[i]->m_Team != TEAM_SPECTATORS)
				{
					apPlayerInfo[t] = GameClient()->m_Snap.m_apInfoByScore[i];
					if(apPlayerInfo[t]->m_ClientId == GameClient()->m_Snap.m_LocalClientId)
						Local = t;
					++t;
				}
			}
			// search local player info if not a spectator, nor within top2 scores
			if(Local == -1 && GameClient()->m_Snap.m_pLocalInfo && GameClient()->m_Snap.m_pLocalInfo->m_Team != TEAM_SPECTATORS)
			{
				for(; i < MAX_CLIENTS && GameClient()->m_Snap.m_apInfoByScore[i]; ++i)
				{
					if(GameClient()->m_Snap.m_apInfoByScore[i]->m_Team != TEAM_SPECTATORS)
						++aPos[1];
					if(GameClient()->m_Snap.m_apInfoByScore[i]->m_ClientId == GameClient()->m_Snap.m_LocalClientId)
					{
						apPlayerInfo[1] = GameClient()->m_Snap.m_apInfoByScore[i];
						Local = 1;
						break;
					}
				}
			}
			char aScore[2][16];
			for(int t = 0; t < 2; ++t)
			{
				if(apPlayerInfo[t])
					GameClient()->m_Snap.m_aPlayerScores[apPlayerInfo[t]->m_ClientId].Format(aScore[t], sizeof(aScore[t]));
				else
					aScore[t][0] = 0;
			}

			const bool RecreateScores = str_comp(aScore[0], m_aScoreInfo[0].m_aScoreText) != 0 ||
						    str_comp(aScore[1], m_aScoreInfo[1].m_aScoreText) != 0 ||
						    SScoreInfo::NeedsTextContainer(m_aScoreInfo[0].m_TextScoreContainerIndex, aScore[0]) ||
						    SScoreInfo::NeedsTextContainer(m_aScoreInfo[1].m_TextScoreContainerIndex, aScore[1]) ||
						    m_LastLocalClientId != GameClient()->m_Snap.m_LocalClientId;
			m_LastLocalClientId = GameClient()->m_Snap.m_LocalClientId;

			bool RecreateRect = ForceScoreInfoInit;
			for(int t = 0; t < 2; t++)
			{
				if(m_aScoreInfo[t].m_RoundRectCorners != ScoreHudCorners)
					RecreateRect = true;
				if(RecreateScores)
				{
					m_aScoreInfo[t].m_ScoreTextWidth = TextRender()->TextWidth(14.0f, aScore[t], -1, -1.0f);
					str_copy(m_aScoreInfo[t].m_aScoreText, aScore[t]);
					RecreateRect = true;
				}

				if(apPlayerInfo[t])
				{
					int Id = apPlayerInfo[t]->m_ClientId;
					if(Id >= 0 && Id < MAX_CLIENTS)
					{
						char aNameBuf[MAX_NAME_LENGTH];
						GameClient()->FormatStreamerName(Id, aNameBuf, sizeof(aNameBuf));
						const char *pName = aNameBuf;
						if(str_comp(pName, m_aScoreInfo[t].m_aPlayerNameText) != 0 ||
							SScoreInfo::NeedsTextContainer(m_aScoreInfo[t].m_OptionalNameTextContainerIndex, pName))
							RecreateRect = true;
					}
				}
				else
				{
					if(m_aScoreInfo[t].m_aPlayerNameText[0] != 0)
						RecreateRect = true;
				}

				char aBuf[16];
				str_format(aBuf, sizeof(aBuf), "%d.", aPos[t]);
				if(str_comp(aBuf, m_aScoreInfo[t].m_aRankText) != 0 ||
					SScoreInfo::NeedsTextContainer(m_aScoreInfo[t].m_TextRankContainerIndex, aBuf))
				{
					m_aScoreInfo[t].m_RankTextWidth = TextRender()->TextWidth(10.0f, aBuf, -1, -1.0f);
					RecreateRect = true;
				}
			}

			static float s_TextWidth10 = TextRender()->TextWidth(14.0f, "10", -1, -1.0f);
			float ScoreWidthMax = std::max(std::max(m_aScoreInfo[0].m_ScoreTextWidth, m_aScoreInfo[1].m_ScoreTextWidth), s_TextWidth10);
			float Split = 3.0f;
			const auto ScoreLayout = QmScoreHudLayout(m_Width, ScoreWidthMax, std::max(m_aScoreInfo[0].m_RankTextWidth, m_aScoreInfo[1].m_RankTextWidth), ScoreSingleBoxHeight);
			m_ScoreHudEditorWidth = ScoreLayout.m_BoxWidth;

			for(int t = 0; t < 2; t++)
			{
				// draw box
				if(RecreateRect)
				{
					Graphics()->DeleteQuadContainer(m_aScoreInfo[t].m_RoundRectQuadContainerIndex);

					if(t == Local)
						Graphics()->SetColor(1.0f, 1.0f, 1.0f, 0.25f);
					else
						Graphics()->SetColor(0.0f, 0.0f, 0.0f, 0.25f);
					m_aScoreInfo[t].m_RoundRectQuadContainerIndex = Graphics()->CreateRectQuadContainer(ScoreLayout.m_BoxLeft, StartY + t * 20, ScoreLayout.m_BoxWidth, ScoreSingleBoxHeight, 5.0f, ScoreHudCorners);
					m_aScoreInfo[t].m_RoundRectCorners = ScoreHudCorners;
				}
				if(m_aScoreInfo[t].m_RoundRectQuadContainerIndex != -1)
				{
					Ui()->RenderGaussianBlur({ScoreLayout.m_BoxLeft, StartY + t * 20, ScoreLayout.m_BoxWidth, ScoreSingleBoxHeight}, 1.0f, ScoreHudCorners, 5.0f);
					Graphics()->TextureClear();
					Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
					Graphics()->RenderQuadContainer(m_aScoreInfo[t].m_RoundRectQuadContainerIndex, -1);
				}

				if(RecreateScores)
				{
					CTextCursor Cursor;
					Cursor.SetPosition(vec2(m_Width - ScoreWidthMax + (ScoreWidthMax - m_aScoreInfo[t].m_ScoreTextWidth) - Split, StartY + t * 20 + (18.f - 14.f) / 2.f));
					Cursor.m_FontSize = 14.0f;
					TextRender()->RecreateTextContainer(m_aScoreInfo[t].m_TextScoreContainerIndex, &Cursor, aScore[t]);
				}
				// draw score
				if(m_aScoreInfo[t].m_TextScoreContainerIndex.Valid())
				{
					ColorRGBA TColor(1.f, 1.f, 1.f, 1.f);
					ColorRGBA TOutlineColor(0.f, 0.f, 0.f, 0.3f);
					TextRender()->RenderTextContainer(m_aScoreInfo[t].m_TextScoreContainerIndex, TColor, TOutlineColor);
				}

				if(apPlayerInfo[t])
				{
					// draw name
					int Id = apPlayerInfo[t]->m_ClientId;
					if(Id >= 0 && Id < MAX_CLIENTS)
					{
						char aNameBuf[MAX_NAME_LENGTH];
						GameClient()->FormatStreamerName(Id, aNameBuf, sizeof(aNameBuf));
						const char *pName = aNameBuf;
						if(RecreateRect)
						{
							str_copy(m_aScoreInfo[t].m_aPlayerNameText, pName);

							CTextCursor Cursor;
							Cursor.SetPosition(vec2(ScoreLayout.m_RankX, StartY + (t + 1) * 20.0f - 2.0f));
							Cursor.m_FontSize = 8.0f;
							Cursor.m_LineWidth = m_Width - Split - ScoreLayout.m_RankX;
							Cursor.m_Flags |= TEXTFLAG_ELLIPSIS_AT_END;
							TextRender()->RecreateTextContainer(m_aScoreInfo[t].m_OptionalNameTextContainerIndex, &Cursor, pName);
						}

						if(m_aScoreInfo[t].m_OptionalNameTextContainerIndex.Valid())
						{
							ColorRGBA TColor(1.f, 1.f, 1.f, 1.f);
							ColorRGBA TOutlineColor(0.f, 0.f, 0.f, 0.3f);
							TextRender()->RenderTextContainer(m_aScoreInfo[t].m_OptionalNameTextContainerIndex, TColor, TOutlineColor);
						}

						// draw tee
						CTeeRenderInfo TeeInfo = GameClient()->m_aClients[Id].m_RenderInfo;
						TeeInfo.m_Size = ScoreSingleBoxHeight;

						RenderTools()->RenderIdleTeeAtCenter(&TeeInfo, vec2(ScoreLayout.m_TeeX, StartY + (t * 20) + ScoreSingleBoxHeight / 2.0f));
					}
				}
				else
				{
					m_aScoreInfo[t].m_aPlayerNameText[0] = 0;
				}

				// draw position
				char aBuf[16];
				str_format(aBuf, sizeof(aBuf), "%d.", aPos[t]);
				if(RecreateRect)
				{
					str_copy(m_aScoreInfo[t].m_aRankText, aBuf);

					CTextCursor Cursor;
					Cursor.SetPosition(vec2(ScoreLayout.m_RankX, StartY + t * 20 + (18.f - 10.f) / 2.f));
					Cursor.m_FontSize = 10.0f;
					TextRender()->RecreateTextContainer(m_aScoreInfo[t].m_TextRankContainerIndex, &Cursor, aBuf);
				}
				if(m_aScoreInfo[t].m_TextRankContainerIndex.Valid())
				{
					ColorRGBA TColor(1.f, 1.f, 1.f, 1.f);
					ColorRGBA TOutlineColor(0.f, 0.f, 0.f, 0.3f);
					TextRender()->RenderTextContainer(m_aScoreInfo[t].m_TextRankContainerIndex, TColor, TOutlineColor);
				}

				StartY += 8.0f;
			}
		}
		GameClient()->m_HudEditor.EndTransform(HudEditorScope);
	}
}

void CHud::RenderWarmupTimer()
{
	// render warmup timer
	const bool RaceTime = (GameClient()->m_Snap.m_pGameInfoObj->m_GameStateFlags & GAMESTATEFLAG_RACETIME) != 0;
	if(GameClient()->m_Snap.m_pGameInfoObj->m_WarmupTimer <= 0 || RaceTime)
		return;

	char aBuf[256];
	float FontSize = 20.0f;
	float w = TextRender()->TextWidth(FontSize, Localize("Warmup"), -1, -1.0f);
	const int Seconds = GameClient()->m_Snap.m_pGameInfoObj->m_WarmupTimer / Client()->GameTickSpeed();
	if(Seconds < 5)
		str_format(aBuf, sizeof(aBuf), "%d.%d", Seconds, (GameClient()->m_Snap.m_pGameInfoObj->m_WarmupTimer * 10 / Client()->GameTickSpeed()) % 10);
	else
		str_format(aBuf, sizeof(aBuf), "%d", Seconds);
	const float LabelWidth = w;
	w = TextRender()->TextWidth(FontSize, Seconds < 5 ? "0.0" : aBuf, -1, -1.0f);
	const float MaxWidth = std::max(LabelWidth, w);
	const float BaseX = 150.0f * Graphics()->ScreenAspect() - MaxWidth / 2.0f;
	const float BaseY = 50.0f;
	const auto HudEditorScope = GameClient()->m_HudEditor.BeginTransform(EHudEditorElement::WarmupTimer, {BaseX, BaseY, MaxWidth, 45.0f});

	TextRender()->Text(150 * Graphics()->ScreenAspect() + -LabelWidth / 2, BaseY, FontSize, Localize("Warmup"), -1.0f);
	TextRender()->Text(150 * Graphics()->ScreenAspect() + -w / 2, BaseY + 25.0f, FontSize, aBuf, -1.0f);

	GameClient()->m_HudEditor.EndTransform(HudEditorScope);
}

namespace
{
	struct SHudDummyMiniViewState
	{
		bool m_HasSignal = false;
		char m_aPlaceholderTitle[48] = {};
		char m_aPlaceholderSubtitle[256] = {};
		ColorRGBA m_TargetAccent = ColorRGBA(0.35f, 0.78f, 1.0f, 1.0f);
	};

	bool IsDummyMiniViewPredictedLocalTarget(const CGameClient &GameClient, int MiniViewClientId)
	{
		return GameClient.PredictDummy() &&
		       MiniViewClientId >= 0 &&
		       MiniViewClientId == GameClient.m_aLocalIds[!g_Config.m_ClDummy];
	}

	bool TryGetDummyMiniViewTargetPos(const CGameClient &GameClient, const IClient &Client, int MiniViewClientId, vec2 &OutPos, bool *pFromSnapshot = nullptr)
	{
		if(pFromSnapshot != nullptr)
			*pFromSnapshot = false;

		if(MiniViewClientId < 0 || MiniViewClientId >= MAX_CLIENTS)
			return false;

		const CGameClient::CClientData &MiniClient = GameClient.m_aClients[MiniViewClientId];
		if(!MiniClient.m_Active)
			return false;

		if(GameClient.m_Snap.m_aCharacters[MiniViewClientId].m_Active)
		{
			OutPos = MiniClient.m_RenderPos;
			if(MiniClient.m_RenderCur.m_Tick < 0 && MiniClient.m_RenderPrev.m_Tick < 0)
				OutPos = vec2(MiniClient.m_Snapped.m_X, MiniClient.m_Snapped.m_Y);
			if(pFromSnapshot != nullptr)
				*pFromSnapshot = true;
			return true;
		}

		if(MiniViewClientId == GameClient.m_Snap.m_LocalClientId)
		{
			OutPos = GameClient.m_LocalCharacterPos;
			return true;
		}

		if(IsDummyMiniViewPredictedLocalTarget(GameClient, MiniViewClientId))
		{
			OutPos = mix(MiniClient.m_PrevPredicted.m_Pos, MiniClient.m_Predicted.m_Pos, Client.PredIntraGameTick(g_Config.m_ClDummy));
			return true;
		}

		return false;
	}

	void RenderHudEllipsizedText(ITextRender *pTextRender, float X, float Y, float FontSize, float MaxWidth, const char *pText)
	{
		if(pTextRender == nullptr || pText == nullptr || pText[0] == '\0' || MaxWidth <= 0.0f)
			return;

		const float TextWidth = std::round(pTextRender->TextBoundingBox(FontSize, pText).m_W);
		if(TextWidth <= MaxWidth + 0.01f)
		{
			pTextRender->Text(X, Y, FontSize, pText, -1.0f);
			return;
		}

		CTextCursor Cursor;
		Cursor.m_FontSize = FontSize;
		Cursor.m_LineWidth = MaxWidth;
		Cursor.m_Flags = TEXTFLAG_RENDER | TEXTFLAG_ELLIPSIS_AT_END;
		Cursor.SetPosition(vec2(X, Y));
		pTextRender->TextEx(&Cursor, pText);
	}

	SHudDummyMiniViewState BuildHudDummyMiniViewState(const CGameClient &GameClient, const IClient &Client, bool Preview, int DummyClientId, int MiniViewClientId)
	{
		SHudDummyMiniViewState State;
		const bool TargetIsDummy = MiniViewClientId >= 0 ? (MiniViewClientId == DummyClientId) : !g_Config.m_ClDummy;
		State.m_TargetAccent = TargetIsDummy ? ColorRGBA(0.35f, 0.78f, 1.0f, 1.0f) : ColorRGBA(1.0f, 0.74f, 0.34f, 1.0f);
		str_copy(State.m_aPlaceholderTitle, Localize("Dummy mini view"), sizeof(State.m_aPlaceholderTitle));

		if(MiniViewClientId >= 0 && MiniViewClientId < MAX_CLIENTS)
		{
			vec2 TargetPos;
			State.m_HasSignal = TryGetDummyMiniViewTargetPos(GameClient, Client, MiniViewClientId, TargetPos);
		}

		if(Preview)
		{
			str_copy(State.m_aPlaceholderSubtitle, Localize("HUD editor preview"), sizeof(State.m_aPlaceholderSubtitle));
		}
		else if(!Client.DummyConnected())
		{
			str_copy(State.m_aPlaceholderSubtitle, Localize("Connect dummy to enable"), sizeof(State.m_aPlaceholderSubtitle));
		}
		else
		{
			if(!State.m_HasSignal)
				str_copy(State.m_aPlaceholderSubtitle, Localize("Waiting for snapshot"), sizeof(State.m_aPlaceholderSubtitle));
		}

		return State;
	}

	bool IsDummyMiniViewTargetOutsideCurrentView(const CGameClient &GameClient, IGraphics *pGraphics, int MiniViewClientId)
	{
		if(!g_Config.m_QmDummyMiniViewAuto || pGraphics == nullptr)
			return true;
		if(MiniViewClientId < 0 || MiniViewClientId >= MAX_CLIENTS)
			return true;

		vec2 TargetPos;
		if(!TryGetDummyMiniViewTargetPos(GameClient, *GameClient.Client(), MiniViewClientId, TargetPos))
			return true;

		float ViewWidth = 0.0f;
		float ViewHeight = 0.0f;
		pGraphics->CalcScreenParams(pGraphics->GameScreenAspect(), GameClient.m_Camera.m_Zoom, &ViewWidth, &ViewHeight);

		const vec2 Center = GameClient.m_Camera.m_Center;
		constexpr float TileMargin = 32.0f;
		const float Left = Center.x - ViewWidth * 0.5f - TileMargin;
		const float Right = Center.x + ViewWidth * 0.5f + TileMargin;
		const float Top = Center.y - ViewHeight * 0.5f - TileMargin;
		const float Bottom = Center.y + ViewHeight * 0.5f + TileMargin;

		return TargetPos.x < Left || TargetPos.x > Right || TargetPos.y < Top || TargetPos.y > Bottom;
	}
}

bool CHud::GetDummyMiniMapRect(float &X, float &Y, float &W, float &H) const
{
	if(!g_Config.m_QmDummyMiniView)
		return false;
	if(!GameClient()->m_HudEditor.IsActive())
	{
		if(!Client()->DummyConnected())
			return false;

		const int DummyClientId = GameClient()->m_aLocalIds[1];
		const int MainClientId = GameClient()->m_aLocalIds[0];
		if(DummyClientId < 0 || DummyClientId >= MAX_CLIENTS)
			return false;
		const int MiniViewClientId = g_Config.m_ClDummy ? MainClientId : DummyClientId;
		if(MiniViewClientId < 0 || MiniViewClientId >= MAX_CLIENTS)
			return false;
		const CGameClient::CClientData &MiniClient = GameClient()->m_aClients[MiniViewClientId];
		if(!MiniClient.m_Active)
			return false;
		vec2 TargetPos;
		if(!TryGetDummyMiniViewTargetPos(*GameClient(), *Client(), MiniViewClientId, TargetPos))
			return false;
		if(!IsDummyMiniViewTargetOutsideCurrentView(*GameClient(), Graphics(), MiniViewClientId))
			return false;

		const int MapW = GameClient()->Collision()->GetWidth();
		const int MapH = GameClient()->Collision()->GetHeight();
		if(MapW <= 0 || MapH <= 0)
			return false;
	}

	const float SizeScale = g_Config.m_QmDummyMiniViewSize / 100.0f;
	const float MaxHeight = 80.0f * SizeScale;
	const float Margin = 5.0f;
	const float Aspect = m_Width / m_Height;

	H = MaxHeight;
	W = MaxHeight * Aspect;
	if(W > m_Width - Margin * 2.0f)
	{
		W = m_Width - Margin * 2.0f;
		H = W / Aspect;
	}

	X = m_Width - Margin - W;
	Y = Margin;

	Y = std::min(m_Height - H - Margin, QmHudTopEffectY(Y, H, X, X + W, m_FrozenHudRect, m_FrozenHudRect.w > 0.0f, 4.0f));
	return true;
}

void CHud::RenderDummyMiniMap()
{
	int BackendMajor = 0;
	int BackendMinor = 0;
	int BackendPatch = 0;
	const char *pBackendName = "";
	const auto Backend = Graphics()->GetDetectedContextVersion(BackendMajor, BackendMinor, BackendPatch, pBackendName) ?
				     QmDummyMiniViewLayout::ResolveBackend(pBackendName) :
				     QmDummyMiniViewLayout::EBackend::UNKNOWN;
	if(m_DummyMiniViewGraphicsVersion != Graphics()->GraphicsResourcesResetVersion())
	{
		// 图形重建已经释放旧 GPU 资源，旧 ID 不能再提交销毁命令。
		m_DummyMiniViewRenderTarget.Invalidate();
		m_DummyMiniViewRenderTargetWidth = 0;
		m_DummyMiniViewRenderTargetHeight = 0;
		m_DummyMiniViewGraphicsVersion = Graphics()->GraphicsResourcesResetVersion();
	}
	float MiniX = 0.0f;
	float MiniY = 0.0f;
	float MiniW = 0.0f;
	float MiniH = 0.0f;
	if(!GetDummyMiniMapRect(MiniX, MiniY, MiniW, MiniH))
	{
		if(m_DummyMiniViewRenderTarget.IsValid() && !g_Config.m_QmDummyMiniView)
			DestroyDummyMiniViewRenderTarget();
		return;
	}
	const auto HudEditorScope = GameClient()->m_HudEditor.BeginTransform(EHudEditorElement::DummyMiniMap, {MiniX, MiniY, MiniW, MiniH}, true, false);
	if(HudEditorScope.m_TargetRect.w > 0.0f && HudEditorScope.m_TargetRect.h > 0.0f)
	{
		MiniX = HudEditorScope.m_TargetRect.x;
		MiniY = HudEditorScope.m_TargetRect.y;
		MiniW = HudEditorScope.m_TargetRect.w;
		MiniH = HudEditorScope.m_TargetRect.h;
	}

	const int DummyClientId = GameClient()->m_aLocalIds[1];
	const int MainClientId = GameClient()->m_aLocalIds[0];
	int MiniViewClientId = g_Config.m_ClDummy ? MainClientId : DummyClientId;
	if(MiniViewClientId < 0 || MiniViewClientId >= MAX_CLIENTS)
		MiniViewClientId = -1;

	SHudDummyMiniViewState ViewState = BuildHudDummyMiniViewState(*GameClient(), *Client(), GameClient()->m_HudEditor.IsActive(), DummyClientId, MiniViewClientId);
	if(!Graphics()->IsRenderTargetSupported())
	{
		DestroyDummyMiniViewRenderTarget();
		ViewState.m_HasSignal = false;
		str_copy(ViewState.m_aPlaceholderSubtitle, Localize("Graphics backend does not support dummy mini view"));
	}

	// 边框各层尺寸统一由布局头文件解析：画面矩形与圆角必须和边框环带内缘同源，
	// 否则离屏画面回贴后会与边框错位或在圆角处露缝。
	const QmDummyMiniViewLayout::SFrameStyle FrameStyle;
	const float Radius = std::clamp(MiniH * 0.11f, 5.0f, 7.5f);
	const auto Frame = QmDummyMiniViewLayout::ResolveFrame({MiniX, MiniY, MiniW, MiniH}, Radius, FrameStyle);
	if(!Frame.m_HasContent)
	{
		GameClient()->m_HudEditor.EndTransform(HudEditorScope);
		return;
	}

	float SavedX0 = 0.0f;
	float SavedY0 = 0.0f;
	float SavedX1 = 0.0f;
	float SavedY1 = 0.0f;
	Graphics()->GetScreen(&SavedX0, &SavedY0, &SavedX1, &SavedY1);
	const int ScreenW = Graphics()->ScreenWidth();
	const int ScreenH = Graphics()->ScreenHeight();
	// 边框已经细到 1~2 屏幕像素，SDF 羽化宽度必须换算到当前映射下的实际像素。
	const float ScreenPixelSize = QmHudMediaIslandScreenPixelSize(SavedX0, SavedY0, SavedX1, SavedY1, ScreenW, ScreenH);
	const ColorRGBA MiniViewAccent = ViewState.m_TargetAccent.WithAlpha(0.24f);
	DrawHudDummyMiniViewFrameBase(Graphics(), Frame, HudEditorScope.m_Corners, ScreenPixelSize, MiniViewAccent);

	if(ViewState.m_HasSignal && MiniViewClientId >= 0)
	{
		Graphics()->TextureClear();

		// 使用 HUD 编辑器变换后的投影计算尺寸；离屏目标保留完整内框，屏幕交集仅判断可见性。
		const auto Viewport = QmDummyMiniViewLayout::ResolveViewport(
			{Frame.m_Content.x, Frame.m_Content.y, Frame.m_Content.w, Frame.m_Content.h},
			{SavedX0, SavedY0, SavedX1 - SavedX0, SavedY1 - SavedY0}, ScreenW, ScreenH);
		const int ViewW = Viewport.IsVisible() ? std::max(1, (int)std::round(Frame.m_Content.w * ScreenW / (SavedX1 - SavedX0))) : 0;
		const int ViewH = Viewport.IsVisible() ? std::max(1, (int)std::round(Frame.m_Content.h * ScreenH / (SavedY1 - SavedY0))) : 0;
		const auto TargetSize = ResolveQmDummyMiniViewTargetSize(ViewW, ViewH,
			m_DummyMiniViewRenderTargetWidth, m_DummyMiniViewRenderTargetHeight, ScreenW, ScreenH);
		if(TargetSize.m_W > 0 && TargetSize.m_H > 0)
		{
			const ColorRGBA MiniClearColor = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_ClOverlayEntities ? g_Config.m_ClBackgroundEntitiesColor : g_Config.m_ClBackgroundColor));
			const bool TargetSizeChanged = TargetSize.m_W != m_DummyMiniViewRenderTargetWidth || TargetSize.m_H != m_DummyMiniViewRenderTargetHeight;
			if(TargetSizeChanged || !m_DummyMiniViewRenderTarget.IsValid())
			{
				DestroyDummyMiniViewRenderTarget();
				m_DummyMiniViewRenderTarget = Graphics()->CreateRenderTarget(TargetSize.m_W, TargetSize.m_H);
				if(m_DummyMiniViewRenderTarget.IsValid())
				{
					m_DummyMiniViewRenderTargetWidth = TargetSize.m_W;
					m_DummyMiniViewRenderTargetHeight = TargetSize.m_H;
				}
			}
			const bool RenderingMiniView = m_DummyMiniViewRenderTarget.IsValid() && Graphics()->BeginRenderTarget(m_DummyMiniViewRenderTarget, MiniClearColor);
			if(!RenderingMiniView)
			{
				ViewState.m_HasSignal = false;
				str_copy(ViewState.m_aPlaceholderSubtitle, Localize("Dummy mini view rendering unavailable"));
			}

			if(RenderingMiniView)
			{
				Graphics()->MapScreen(0.0f, 0.0f, 100.0f, 100.0f);
				Graphics()->DrawRect(0.0f, 0.0f, 100.0f, 100.0f, MiniClearColor, IGraphics::CORNER_NONE, 0.0f);

				const CGameClient::CClientData &MiniClient = GameClient()->m_aClients[MiniViewClientId];
				vec2 MiniPos(0.0f, 0.0f);
				bool HasSnapshotSignal = false;
				if(!TryGetDummyMiniViewTargetPos(*GameClient(), *Client(), MiniViewClientId, MiniPos, &HasSnapshotSignal))
				{
					Graphics()->EndRenderTarget();
					Graphics()->MapScreen(SavedX0, SavedY0, SavedX1, SavedY1);
					// 目标位置失效时也要把边框补完，否则只剩底层画布色。
					DrawHudDummyMiniViewFrameBezel(Graphics(), Frame, HudEditorScope.m_Corners, ScreenPixelSize, MiniViewAccent);
					GameClient()->m_HudEditor.EndTransform(HudEditorScope);
					return;
				}

				const float ZoomScale = std::max(0.1f, g_Config.m_QmDummyMiniViewZoom / 100.0f);
				const float MiniZoom = GameClient()->m_Camera.m_Zoom * ZoomScale;

				bool RenderedBackground = false;
				if(g_Config.m_ClOverlayEntities == 100)
					RenderedBackground = GameClient()->m_Background.RenderCustom(MiniPos, MiniZoom);
				if(!RenderedBackground)
					GameClient()->m_MapLayersBackground.RenderCustom(MiniPos, MiniZoom);

				float aPoints[4];
				Graphics()->MapScreenToWorld(MiniPos.x, MiniPos.y, 100.0f, 100.0f, 100.0f, 0, 0, Graphics()->GameScreenAspect(), MiniZoom, aPoints);
				Graphics()->MapScreen(aPoints[0], aPoints[1], aPoints[2], aPoints[3]);

				// 小窗只绘制已有状态，不新增特效或声音。
				const bool PrevMiniRender = GameClient()->IsRenderingDummyMiniMap();
				GameClient()->SetRenderingDummyMiniMap(true);

				GameClient()->m_Particles.RenderGroup(CParticles::GROUP_PROJECTILE_TRAIL);
				GameClient()->m_Particles.RenderGroup(CParticles::GROUP_TRAIL_EXTRA);
				GameClient()->m_Items.OnRender();
				GameClient()->m_Players.OnRender();
				GameClient()->m_MapLayersForeground.RenderCustom(MiniPos, MiniZoom);
				GameClient()->m_Particles.RenderGroup(CParticles::GROUP_EXPLOSIONS);
				GameClient()->m_Particles.RenderGroup(CParticles::GROUP_EXTRA);
				GameClient()->m_Particles.RenderGroup(CParticles::GROUP_GENERAL);

				if(!HasSnapshotSignal)
				{
					CTeeRenderInfo TeeInfo = MiniClient.m_RenderInfo;
					RenderTools()->RenderIdleTeeAtCenter(&TeeInfo, MiniPos);
				}

				GameClient()->SetRenderingDummyMiniMap(PrevMiniRender);

				Graphics()->EndRenderTarget();
				Graphics()->MapScreen(SavedX0, SavedY0, SavedX1, SavedY1);

				IGraphics::SRenderTargetDrawParams DrawParams;
				DrawParams.m_X = Frame.m_Content.x;
				DrawParams.m_Y = Frame.m_Content.y;
				DrawParams.m_W = Frame.m_Content.w;
				DrawParams.m_H = Frame.m_Content.h;
				DrawParams.m_Corners = HudEditorScope.m_Corners;
				DrawParams.m_Rounding = Frame.m_ContentRadius;
				DrawParams.m_CornerSmoothing = QmEffectiveCornerSmoothing();
				DrawParams.m_CornerCurve = (float)g_Config.m_QmUiCornerCurve;
				DrawParams.m_CornerSeam = QmEffectiveCapsuleSeam();
				DrawParams.m_Opaque = true;
				if(Backend == QmDummyMiniViewLayout::EBackend::VULKAN)
					DrawParams.SetTextureCoordinates(0.0f, 0.0f, 1.0f, 1.0f);
				Graphics()->DrawRenderTarget(m_DummyMiniViewRenderTarget, DrawParams);
			}
		}
	}

	// 画面回贴之后再补边框环带：SDF 内缘的 1 像素羽化盖住画面圆角遮罩的硬边，
	// 这也是「毛边」的来源；几何回退路径已在底层画好边框，这里不重复。
	DrawHudDummyMiniViewFrameBezel(Graphics(), Frame, HudEditorScope.m_Corners, ScreenPixelSize, MiniViewAccent);

	if(!ViewState.m_HasSignal)
	{
		const unsigned int PrevFlags = TextRender()->GetRenderFlags();
		const ColorRGBA PrevTextColor = TextRender()->GetTextColor();
		const ColorRGBA PrevOutlineColor = TextRender()->GetTextOutlineColor();
		TextRender()->SetRenderFlags(ETextRenderFlags::TEXT_RENDER_FLAG_NO_PIXEL_ALIGNMENT);
		TextRender()->TextOutlineColor(0.0f, 0.0f, 0.0f, 0.36f);

		const float PlaceholderIconSize = std::clamp(std::min(Frame.m_Content.w, Frame.m_Content.h) * 0.14f, 7.0f, 11.0f);
		const float PlaceholderTitleSize = std::clamp(MiniH * 0.078f, 5.3f, 6.6f);
		const float PlaceholderBodySize = std::clamp(MiniH * 0.062f, 4.6f, 5.4f);
		const vec2 PlaceholderCenter(Frame.m_Content.x + Frame.m_Content.w * 0.5f, Frame.m_Content.y + Frame.m_Content.h * 0.52f);

		DrawSmoothCircle(Graphics(), vec2(PlaceholderCenter.x, PlaceholderCenter.y - 7.5f), PlaceholderIconSize * 0.9f, ViewState.m_TargetAccent.WithAlpha(0.16f));
		TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, 0.68f);
		const float CameraWidth = PlaceholderIconSize;
		Ui()->DrawQmIconAt(PlaceholderCenter.x - CameraWidth * 0.5f, PlaceholderCenter.y - PlaceholderIconSize - 8.0f, PlaceholderIconSize, EQmIcon::CAMERA, FontIcons::FONT_ICON_CAMERA, TextRender()->GetTextColor());

		TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
		TextRender()->TextColor(0.97f, 0.98f, 1.0f, 0.90f);
		const float TitleWidth = TextRender()->TextWidth(PlaceholderTitleSize, ViewState.m_aPlaceholderTitle);
		TextRender()->Text(PlaceholderCenter.x - TitleWidth * 0.5f, PlaceholderCenter.y - 3.0f, PlaceholderTitleSize, ViewState.m_aPlaceholderTitle, -1.0f);

		TextRender()->TextColor(1.0f, 1.0f, 1.0f, 0.64f);
		const float SubtitleMaxWidth = std::max(0.0f, Frame.m_Content.w - 16.0f);
		RenderHudEllipsizedText(TextRender(), PlaceholderCenter.x - SubtitleMaxWidth * 0.5f, PlaceholderCenter.y + 4.2f, PlaceholderBodySize, SubtitleMaxWidth, ViewState.m_aPlaceholderSubtitle);

		TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
		TextRender()->SetRenderFlags(PrevFlags);
		TextRender()->TextColor(PrevTextColor);
		TextRender()->TextOutlineColor(PrevOutlineColor);
	}

	GameClient()->m_HudEditor.UpdateVisibleRect(EHudEditorElement::DummyMiniMap, {MiniX, MiniY, MiniW, MiniH});
	GameClient()->m_HudEditor.EndTransform(HudEditorScope);
}

void CHud::RenderTextInfo()
{
	const bool ShowLoss = g_Config.m_ClShowPacketLoss && Client()->State() != IClient::STATE_DEMOPLAYBACK;
	char aLoss[16] = "";
	float X = 0.0f;
	float Y = 5.0f;
	if(ShowLoss)
	{
		const float PacketLoss = Client()->PacketLoss();
		str_format(aLoss, sizeof(aLoss), "%.1f%%", PacketLoss);
		constexpr float FontSize = ui_token::hud::font::BODY;
		const float Width = TextRender()->TextWidth(FontSize, aLoss);
		X = m_Width - 10.0f - Width;

		float MiniX, MiniY, MiniW, MiniH;
		if(GetDummyMiniMapRect(MiniX, MiniY, MiniW, MiniH))
		{
			X = MiniX + MiniW - Width;
			Y = MiniY + MiniH + 4.0f;
		}

		const auto Scope = GameClient()->m_HudEditor.BeginTransform(EHudEditorElement::TextInfo, {X - 2.0f, Y - 2.0f, Width + 4.0f, FontSize + 4.0f});
		const CUiScopedTextRenderState TextState(*TextRender());
		TextRender()->TextColor(GetPredictionNetworkColor(PacketLoss, Client()->ConnectionProblems()));
		TextRender()->TextOutlineColor(TextRender()->DefaultTextOutlineColor());
		TextRender()->Text(X, Y, FontSize, aLoss, -1.0f);
		GameClient()->m_HudEditor.EndTransform(Scope);
	}

	if(QmMacosGraphicsDiagnosticsEnabled())
	{
		const auto PositionBucket = [](float Position) { return std::clamp(round_to_int(Position), -32768, 32767); };
		const int aFields[] = {ShowLoss, PositionBucket(X), PositionBucket(Y), str_length(aLoss)};
		uint64_t Signature = 1469598103934665603ULL;
		for(int Field : aFields)
			Signature = (Signature ^ static_cast<uint32_t>(Field)) * 1099511628211ULL;
		if(Signature != m_DiagnosticLossSignature)
		{
			char aPayload[384];
			const float Alpha = ShowLoss ? 1.0f : 0.0f;
			str_format(aPayload, sizeof(aPayload), "event=hud_text_info item=loss enabled=%d rendered=%d target_alpha=%.3f resolved_alpha=%.3f target_x=%.1f target_y=%.1f resolved_x=%.1f resolved_y=%.1f text_container=-1 text_container_valid=0 text_len=%d",
				ShowLoss, ShowLoss, Alpha, Alpha, X, Y, X, Y, str_length(aLoss));
			QmMacosGraphicsDiagnosticsLogPayload("perf/autodiag_hud", aPayload, Client());
			m_DiagnosticLossSignature = Signature;
		}
	}

	const auto &Snap = GameClient()->m_Snap;
	const auto MiniDebugTarget = g_Config.m_QmMiniDebug ?
					     QmHudMiniDebugTarget(Snap.m_SpecInfo.m_Active, Snap.m_LocalClientId, Snap.m_SpecInfo.m_SpectatorId) :
					     std::nullopt;
	if(MiniDebugTarget.has_value())
	{
		const int PlayerId = *MiniDebugTarget;
		const bool FreeView = PlayerId == SPEC_FREEVIEW;
		float FontSize = 8.0f;
		float TextHeight = 11.0f;
		char aBuf[64];
		float OffsetY = 3.0f;

		if(!FreeView && g_Config.m_ClShowhudDDRace && Snap.m_aCharacters[PlayerId].m_HasExtendedData)
			OffsetY += 50.0f;
		else if(!FreeView && g_Config.m_ClShowhudHealthAmmo)
			OffsetY += 27.0f;

		const vec2 Pos = FreeView ? GameClient()->m_Controls.m_aMousePos[g_Config.m_ClDummy] : GameClient()->m_aClients[PlayerId].m_RenderPos;

		str_format(aBuf, sizeof(aBuf), "X: %.2f", Pos.x / 32.0f);
		TextRender()->Text(4, OffsetY, FontSize, aBuf, -1.0f);

		OffsetY += TextHeight;
		str_format(aBuf, sizeof(aBuf), "Y: %.2f", Pos.y / 32.0f);
		TextRender()->Text(4, OffsetY, FontSize, aBuf, -1.0f);
		if(!FreeView)
		{
			OffsetY += TextHeight;
			str_format(aBuf, sizeof(aBuf), "Angle: %d", GameClient()->m_aClients[PlayerId].m_RenderCur.m_Angle);
			TextRender()->Text(4.0f, OffsetY, FontSize, aBuf, -1.0f);

			OffsetY += TextHeight;
			str_format(aBuf, sizeof(aBuf), "VelY: %.2f", Snap.m_aCharacters[PlayerId].m_Cur.m_VelY / 256.0f * 50.0f / 32.0f);
			TextRender()->Text(4.0f, OffsetY, FontSize, aBuf, -1.0f);

			OffsetY += TextHeight;

			str_format(aBuf, sizeof(aBuf), "VelX: %.2f", Snap.m_aCharacters[PlayerId].m_Cur.m_VelX / 256.0f * 50.0f / 32.0f);
			TextRender()->Text(4.0f, OffsetY, FontSize, aBuf, -1.0f);
		}
	}
	// 手机上不画这个准星：它本来是给鼠标用户标示屏幕中心，触屏观战只会被当成多余的“光标”。
	if(g_Config.m_QmRenderCursorSpec && !QmUiMobilePlatform() && GameClient()->m_Snap.m_SpecInfo.m_SpectatorId == SPEC_FREEVIEW)
	{
		int CurWeapon = 1;
		Graphics()->SetColor(1.f, 1.f, 1.f, g_Config.m_QmRenderCursorSpecAlpha / 100.0f);
		Graphics()->TextureSet(GameClient()->m_GameSkin.m_aSpriteWeaponCursors[CurWeapon]);
		Graphics()->RenderQuadContainerAsSprite(m_HudQuadContainerIndex, m_aCursorOffset[CurWeapon], m_Width / 2.0f, m_Height / 2.0f, 0.36f, 0.36f);
	}
}

bool CHud::ShowFrozenRoster(const SHudFrozenTeamInfo &Info) const
{
	return g_Config.m_QmShowFrozenHud && Info.m_NumInTeam > 0 && !GameClient()->m_Scoreboard.IsActive() &&
		(Info.m_LocalTeamId != 0 || !g_Config.m_QmFrozenHudTeamOnly);
}

void CHud::RenderFrozenHud()
{
	if((!g_Config.m_QmShowFrozenText && !g_Config.m_QmShowFrozenHud) || !GameClient()->m_GameInfo.m_EntitiesDDRace)
		return;

	const bool IslandVisible = HasVisibleMediaIsland();
	const auto FrozenInfo = m_MediaIslandFrameCache.m_FrozenTeam;
	char aBuf[64];
	if(!IslandVisible && BuildHudFrozenSummaryText(FrozenInfo, aBuf, sizeof(aBuf)))
		TextRender()->Text(m_Width / 2.0f - TextRender()->TextWidth(10.0f, aBuf) / 2.0f, 12.0f, 10.0f, aBuf);

	if(IslandVisible || !ShowFrozenRoster(FrozenInfo))
		return;

	CHudEditor &Editor = GameClient()->m_HudEditor;
	const auto &State = Editor.LayoutState(EHudEditorElement::FrozenTees);
	const float Scale = State.Scale();
	// 只有默认位置跟随灵动岛，拖走后岛的伸缩不应改变列表的行数。
	const float IslandRight = State.m_HasCustom ? 0.0f : GetTopIslandAvoidanceRight();
	auto Layout = QmHudFrozenTeeLayout(m_Width, m_Height, FrozenInfo.m_NumInTeam, g_Config.m_QmFrozenHudTeeSize, g_Config.m_QmFrozenMaxRows,
		g_Config.m_ClShowPerf || g_Config.m_ClShowPacketLoss, IslandRight, Scale);
	if(Layout.Capacity() == 0)
		return;
	if(State.m_HasCustom && Layout.m_Rows > 1 && (g_Config.m_ClShowKillMessages || g_Config.m_ClShowFinishMessages) && !GetQmFocusModeDecisions().m_HideInfoMessages)
		Layout.LimitHeight(QmInfoMessages::MaxFrozenHudHeight(State.AnchorY(m_Height), GameClient()->m_InfoMessages.StartY()) / Scale);

	const auto Scope = Editor.BeginTransform(EHudEditorElement::FrozenTees, Layout.m_Rect);
	const SRestoreHudTransform RestoreTransform{Editor, Scope};
	m_FrozenHudRect = Scope.m_VisibleRect.w > 0.0f ? Scope.m_VisibleRect : Layout.m_Rect;
	{
		const CUiScopedGaussianBlur Blur(Ui());
		Layout.m_Rect.Draw(ui_token::color::SURFACE_GLASS, Scope.m_Corners, ui_token::radius::BASE);
	}

	RenderFrozenRoster(FrozenInfo, Layout, 1.0f, false);
}

void CHud::RenderFrozenRoster(const SHudFrozenTeamInfo &FrozenInfo, const SHudFrozenTeeLayout &Layout, float Opacity, bool InIsland)
{
	CTeeRenderInfo FreezeInfo;
	if(!g_Config.m_QmShowFrozenHudSkins)
	{
		const CSkin *pSkin = GameClient()->m_Skins.Find("x_ninja");
		FreezeInfo.m_OriginalRenderSkin = pSkin->m_OriginalSkin;
		FreezeInfo.m_ColorableRenderSkin = pSkin->m_ColorableSkin;
		FreezeInfo.m_BloodColor = pSkin->m_BloodColor;
		FreezeInfo.m_SkinMetrics = pSkin->m_Metrics;
		FreezeInfo.m_ColorBody = ColorRGBA(1.0f, 1.0f, 1.0f);
		FreezeInfo.m_ColorFeet = ColorRGBA(1.0f, 1.0f, 1.0f);
		FreezeInfo.m_CustomColoredSkin = false;
	}

	// 空间不足时先显示未冻结的队员，再用剩余位置显示冻结的队员。
	const bool Overflow = FrozenInfo.m_NumInTeam > Layout.Capacity();
	int NumDisplayed = 0;
	for(int Pass = 0; Pass < (Overflow ? 2 : 1); ++Pass)
	{
		for(int i = 0; i < MAX_CLIENTS && NumDisplayed < Layout.Capacity(); ++i)
		{
			if(!GameClient()->m_Snap.m_apPlayerInfos[i] || GameClient()->m_Teams.Team(i) != FrozenInfo.m_LocalTeamId)
				continue;

			const auto &Player = GameClient()->m_aClients[i];
			const bool Frozen = QmHudTeeIsFrozen(Player.m_HudFrozenTeeState, Player.m_FreezeEnd, Player.m_DeepFrozen);
			if(Overflow && Frozen != (Pass == 1))
				continue;

			vec2 Pos = Layout.TeePosition(NumDisplayed);
			if(InIsland)
			{
				const int LastRowCount = FrozenInfo.m_NumInTeam % Layout.m_Columns;
				if(!Overflow && LastRowCount > 0 && NumDisplayed >= FrozenInfo.m_NumInTeam - LastRowCount)
					Pos.x += (Layout.m_Columns - LastRowCount) * Layout.m_TeeSize * 0.5f;
				DrawSmoothCircle(Graphics(), Pos - vec2(0, Layout.m_TeeSize * 0.16f), Layout.m_TeeSize * 0.47f,
					Frozen ? ColorRGBA(0.48f, 0.68f, 1.0f, 0.10f * Opacity) : ColorRGBA(0.27f, 0.96f, 0.75f, 0.18f * Opacity));
			}
			CTeeRenderInfo TeeInfo = Frozen && !g_Config.m_QmShowFrozenHudSkins ? FreezeInfo : Player.m_RenderInfo;
			TeeInfo.m_Size = Layout.m_TeeSize;
			float Alpha = 1.0f;
			if(g_Config.m_QmShowFrozenHudSkins && Frozen)
			{
				Alpha = 0.6f;
				TeeInfo.m_ColorBody.r *= 0.4f;
				TeeInfo.m_ColorBody.g *= 0.4f;
				TeeInfo.m_ColorBody.b *= 0.4f;
				TeeInfo.m_ColorFeet.r *= 0.4f;
				TeeInfo.m_ColorFeet.g *= 0.4f;
				TeeInfo.m_ColorFeet.b *= 0.4f;
			}
			RenderTools()->RenderTee(CAnimState::GetIdle(), &TeeInfo, Frozen ? EMOTE_PAIN : Player.m_RenderCur.m_Emote, vec2(1.0f, 0.0f), Pos, Alpha * Opacity);
			++NumDisplayed;
		}
	}
}

void CHud::RenderSwapCountdown()
{
	SSwapCountdownList SwapList;
	if(!BuildSwapCountdownList(*GameClient(), *Client(), SwapList))
		return;

	const float FontSize = 8.0f;
	const float X = 5.0f;
	const float Y = m_Height - 12.0f;
	const float LineHeight = 9.0f;

	for(int i = 0; i < SwapList.m_Count; ++i)
	{
		TextRender()->TextColor(SwapList.m_aInfos[i].m_TextColor);
		TextRender()->Text(X, Y - LineHeight * i, FontSize, SwapList.m_aInfos[i].m_aText, -1.0f);
	}
	TextRender()->TextColor(TextRender()->DefaultTextColor());
}

void CHud::UpdateSwitchCountdownTracker()
{
	if(!g_Config.m_QmSwitchCountdown)
	{
		if(!m_SwitchCountdownTracker.Empty())
			m_SwitchCountdownTracker.Reset();
		ResetSwitchCountdownRings();
		return;
	}
	if(!QmHudSwitchCountdownShowsFollowTee(g_Config.m_QmSwitchCountdownMode))
		ResetSwitchCountdownRings();

	const int TickSpeed = Client()->GameTickSpeed();
	if(TickSpeed <= 0 || Collision() == nullptr)
		return;

	const auto UpdateSwitchCountdownFromClient = [&](int ClientId, int Connection, bool UsePredictedPos) {
		if(ClientId < 0 || ClientId >= MAX_CLIENTS || Connection < 0 || Connection >= NUM_DUMMIES)
			return;
		if(!GameClient()->m_Snap.m_aCharacters[ClientId].m_Active)
			return;

		const vec2 Pos = UsePredictedPos ?
					 GameClient()->m_aClients[ClientId].m_Predicted.m_Pos :
					 vec2(GameClient()->m_Snap.m_aCharacters[ClientId].m_Cur.m_X, GameClient()->m_Snap.m_aCharacters[ClientId].m_Cur.m_Y);

		const int Team = GameClient()->m_Teams.Team(ClientId);
		if(Team < 0 || Team >= NUM_DDRACE_TEAMS)
			return;

		const int MapIndex = QmHudSwitchCountdownMapIndex(*Collision(), Pos);
		if(MapIndex < 0)
			return;

		const int SwitchType = Collision()->GetSwitchType(MapIndex);
		if(SwitchType != TILE_SWITCHTIMEDOPEN && SwitchType != TILE_SWITCHTIMEDCLOSE)
			return;

		const int SwitchNumber = Collision()->GetSwitchNumber(MapIndex);
		if(SwitchNumber <= 0 || SwitchNumber >= 256)
			return;

		const int CurTick = Client()->GameTick(Connection);
		const int Delay = Collision()->GetSwitchDelay(MapIndex);
		m_SwitchCountdownTracker.Track(Team, SwitchNumber, CurTick, Delay, TickSpeed, ClientId, Connection);
	};

	UpdateSwitchCountdownFromClient(GameClient()->m_aLocalIds[0], 0, GameClient()->Predict());
	if(Client()->DummyConnected())
		UpdateSwitchCountdownFromClient(GameClient()->m_aLocalIds[1], 1, GameClient()->PredictDummy());

	m_SwitchCountdownTracker.RemoveExpired([&](int Connection, int ClientId, int64_t EndTick) {
		const bool ConnectionActive = Connection == 0 || (Connection == 1 && Client()->DummyConnected());
		return !ConnectionActive || ClientId < 0 || ClientId != GameClient()->m_aLocalIds[Connection] || EndTick <= Client()->GameTick(Connection);
	});
}

bool CHud::HasActiveSwitchCountdown() const
{
	if(!g_Config.m_QmSwitchCountdown || !QmHudSwitchCountdownShowsMediaIsland(g_Config.m_QmSwitchCountdownMode))
		return false;
	const int TickSpeed = Client()->GameTickSpeed();
	if(TickSpeed <= 0)
		return false;

	const int Team = GameClient()->SwitchStateTeam();
	if(!m_SwitchCountdownTracker.TracksTeam(Team))
		return false;

	const int CurTick = Client()->GameTick(g_Config.m_ClDummy);
	for(int i = 1; i < 256; ++i)
	{
		if(m_SwitchCountdownTracker.m_aaEndTick[Team][i] > CurTick && m_SwitchCountdownTracker.m_aaTouchTick[Team][i] > 0)
			return true;
	}

	return false;
}

bool CHud::BuildSwitchCountdownSummary(char *pBuf, const size_t BufSize) const
{
	pBuf[0] = '\0';

	const int TickSpeed = Client()->GameTickSpeed();
	if(TickSpeed <= 0)
		return false;

	const int Team = GameClient()->SwitchStateTeam();
	if(!m_SwitchCountdownTracker.TracksTeam(Team))
		return false;

	struct SSwitchCountdownEntry
	{
		int m_Number = 0;
		int64_t m_EndTick = 0;
		int m_LastTouchTick = 0;
	};

	std::array<SSwitchCountdownEntry, 256> aEntries;
	int EntryCount = 0;
	const int CurTick = Client()->GameTick(g_Config.m_ClDummy);

	for(int i = 1; i < 256; ++i)
	{
		const int64_t EndTick = m_SwitchCountdownTracker.m_aaEndTick[Team][i];
		const int TouchTick = m_SwitchCountdownTracker.m_aaTouchTick[Team][i];
		if(EndTick <= CurTick || TouchTick <= 0)
			continue;

		if(EntryCount < (int)aEntries.size())
		{
			aEntries[EntryCount].m_Number = i;
			aEntries[EntryCount].m_EndTick = EndTick;
			aEntries[EntryCount].m_LastTouchTick = TouchTick;
			++EntryCount;
		}
	}

	if(EntryCount <= 0)
		return false;

	std::sort(aEntries.begin(), aEntries.begin() + EntryCount, [](const SSwitchCountdownEntry &A, const SSwitchCountdownEntry &B) {
		return A.m_LastTouchTick > B.m_LastTouchTick;
	});

	const int RenderCount = std::min(EntryCount, SWITCH_COUNTDOWN_MAX_LINES);
	for(int i = 0; i < RenderCount; ++i)
	{
		const uint64_t SecondsLeft = QmHudSwitchCountdownSecondsLeft(aEntries[i].m_EndTick, CurTick, TickSpeed);
		if(SecondsLeft == 0)
			continue;
		char aItemBuf[64];
		str_format(aItemBuf, sizeof(aItemBuf), Localize("Switch #%d: %s s"), aEntries[i].m_Number, std::to_string(SecondsLeft).c_str());
		if(pBuf[0] != '\0')
			str_append(pBuf, "  ", BufSize);
		str_append(pBuf, aItemBuf, BufSize);
	}

	return pBuf[0] != '\0';
}

void CHud::RenderSwitchCountdowns()
{
	UpdateSwitchCountdownTracker();

	const int TickSpeed = Client()->GameTickSpeed();
	if(TickSpeed <= 0)
		return;

	const int CurTick = Client()->GameTick(g_Config.m_ClDummy);

	struct SSwitchCountdownEntry
	{
		int m_Number;
		int64_t m_EndTick;
		int m_LastTouchTick;
	};

	std::array<SSwitchCountdownEntry, 256> aEntries;
	int EntryCount = 0;

	const int Team = GameClient()->SwitchStateTeam();
	if(Team < 0 || Team >= NUM_DDRACE_TEAMS)
		return;

	for(int i = 1; i < 256; ++i)
	{
		const int64_t EndTick = m_SwitchCountdownTracker.m_aaEndTick[Team][i];
		if(EndTick <= CurTick)
		{
			m_SwitchCountdownTracker.m_aaEndTick[Team][i] = 0;
			m_SwitchCountdownTracker.m_aaTouchTick[Team][i] = 0;
			continue;
		}

		const int TouchTick = m_SwitchCountdownTracker.m_aaTouchTick[Team][i];
		if(TouchTick <= 0)
			continue;

		if(EntryCount < (int)aEntries.size())
		{
			aEntries[EntryCount] = {i, EndTick, TouchTick};
			EntryCount++;
		}
	}

	if(EntryCount > 0)
	{
		std::sort(aEntries.begin(), aEntries.begin() + EntryCount, [](const SSwitchCountdownEntry &A, const SSwitchCountdownEntry &B) {
			return A.m_LastTouchTick > B.m_LastTouchTick;
		});
	}

	const int RenderCount = std::min(EntryCount, SWITCH_COUNTDOWN_MAX_LINES);

	const float FontSize = 8.0f;
	const float BaseX = 5.0f;
	const float BaseY = m_Height - 12.0f;
	const float SwapGap = 6.0f;
	const float ItemGap = 8.0f;
	const float SlideOffsetY = 10.0f;
	const float SlideOffsetX = 12.0f;

	float SwitchBaseX = BaseX;
	SSwapCountdownList SwapList;
	if(BuildSwapCountdownList(*GameClient(), *Client(), SwapList))
	{
		float SwapWidth = 0.0f;
		for(int i = 0; i < SwapList.m_Count; ++i)
			SwapWidth = std::max(SwapWidth, TextRender()->TextWidth(FontSize, SwapList.m_aInfos[i].m_aText, -1, -1.0f));
		SwitchBaseX += SwapWidth + SwapGap;
	}

	CUiV2AnimationRuntime *pAnimRuntime = &GameClient()->UiRuntimeV2()->AnimRuntime();
	SHudSwitchCountdownAnimState &AnimState = m_SwitchCountdownAnimState;
	std::array<bool, SWITCH_COUNTDOWN_MAX_LINES> aShouldShow = {false, false, false};
	std::array<char[64], SWITCH_COUNTDOWN_MAX_LINES> aCurrentText;
	std::array<float, SWITCH_COUNTDOWN_MAX_LINES> aCurrentWidth = {0.0f, 0.0f, 0.0f};
	std::array<int, SWITCH_COUNTDOWN_MAX_LINES> aCurrentNumber = {-1, -1, -1};
	std::array<float, SWITCH_COUNTDOWN_MAX_LINES> aCurrentTargetX = {0.0f, 0.0f, 0.0f};

	for(int i = 0; i < RenderCount; ++i)
	{
		const uint64_t SecondsLeft = QmHudSwitchCountdownSecondsLeft(aEntries[i].m_EndTick, CurTick, TickSpeed);
		if(SecondsLeft == 0)
			continue;
		str_format(aCurrentText[i], sizeof(aCurrentText[i]), Localize("Switch #%d: %s s"), aEntries[i].m_Number, std::to_string(SecondsLeft).c_str());
		aCurrentWidth[i] = TextRender()->TextWidth(FontSize, aCurrentText[i], -1, -1.0f);
		aCurrentNumber[i] = aEntries[i].m_Number;
		aShouldShow[i] = true;
	}

	float CursorX = SwitchBaseX;
	for(int i = 0; i < SWITCH_COUNTDOWN_MAX_LINES; ++i)
	{
		if(!aShouldShow[i])
			continue;
		aCurrentTargetX[i] = CursorX;
		CursorX += aCurrentWidth[i] + ItemGap;
	}

	for(int i = 0; i < SWITCH_COUNTDOWN_MAX_LINES; ++i)
	{
		const bool ShouldShow = aShouldShow[i];
		const bool WasVisible = AnimState.m_aWasVisible[i];
		const bool IsNewEntry = ShouldShow && (!WasVisible || AnimState.m_aLastSwitchNumber[i] != aCurrentNumber[i]);

		if(ShouldShow)
		{
			str_copy(AnimState.m_aaLastText[i], aCurrentText[i], sizeof(AnimState.m_aaLastText[i]));
			AnimState.m_aLastWidth[i] = aCurrentWidth[i];
			AnimState.m_aLastSwitchNumber[i] = aCurrentNumber[i];
		}

		const float TargetX = ShouldShow ? aCurrentTargetX[i] : AnimState.m_aTargetX[i];
		const float TargetY = (!ShouldShow && WasVisible) ? (BaseY + SlideOffsetY) : BaseY;
		const float TargetAlpha = ShouldShow ? 1.0f : 0.0f;
		float X = TargetX;
		float Y = TargetY;
		float Alpha = TargetAlpha;

		if(pAnimRuntime != nullptr)
		{
			const uint64_t NodeKey = HudSwitchCountdownNodeKey(i);
			if(!AnimState.m_aPositionInitialized[i])
			{
				SetUiPresentationStateValue(*pAnimRuntime, NodeKey, EUiAnimProperty::POS_X, TargetX);
				SetUiPresentationStateValue(*pAnimRuntime, NodeKey, EUiAnimProperty::POS_Y, TargetY);
				AnimState.m_aTargetX[i] = TargetX;
				AnimState.m_aTargetY[i] = TargetY;
				AnimState.m_aPositionInitialized[i] = true;
			}
			if(!AnimState.m_aAlphaInitialized[i])
			{
				SetUiPresentationStateValue(*pAnimRuntime, NodeKey, EUiAnimProperty::ALPHA, TargetAlpha);
				AnimState.m_aTargetAlpha[i] = TargetAlpha;
				AnimState.m_aAlphaInitialized[i] = true;
			}

			if(IsNewEntry)
			{
				SetUiPresentationStateValue(*pAnimRuntime, NodeKey, EUiAnimProperty::POS_X, TargetX);
				SetUiPresentationStateValue(*pAnimRuntime, NodeKey, EUiAnimProperty::POS_Y, BaseY - SlideOffsetY);
				SetUiPresentationStateValue(*pAnimRuntime, NodeKey, EUiAnimProperty::ALPHA, 0.0f);
				AnimState.m_aTargetX[i] = TargetX;
				AnimState.m_aTargetY[i] = BaseY - SlideOffsetY;
				AnimState.m_aTargetAlpha[i] = 0.0f;
			}
			else
			{
				const bool ExistingEntry = ShouldShow && WasVisible;
				const bool ExistingReflow = ExistingEntry && std::abs(TargetX - AnimState.m_aTargetX[i]) > 0.5f;
				if(ExistingReflow)
				{
					// Existing items also replay declarative animation: slide in from left and fade in.
					SetUiPresentationStateValue(*pAnimRuntime, NodeKey, EUiAnimProperty::POS_X, TargetX - SlideOffsetX);
					SetUiPresentationStateValue(*pAnimRuntime, NodeKey, EUiAnimProperty::ALPHA, 0.0f);
					AnimState.m_aTargetX[i] = TargetX - SlideOffsetX;
					AnimState.m_aTargetAlpha[i] = 0.0f;
				}
			}

			X = ResolveAnimatedLayoutValue(*pAnimRuntime, NodeKey, EUiAnimProperty::POS_X, TargetX, AnimState.m_aTargetX[i]);
			Y = ResolveAnimatedLayoutValue(*pAnimRuntime, NodeKey, EUiAnimProperty::POS_Y, TargetY, AnimState.m_aTargetY[i]);
			Alpha = std::clamp(ResolveAnimatedLayoutValue(*pAnimRuntime, NodeKey, EUiAnimProperty::ALPHA, TargetAlpha, AnimState.m_aTargetAlpha[i]), 0.0f, 1.0f);
		}

		const char *pRenderText = AnimState.m_aaLastText[i];
		if(pRenderText[0] != '\0' && Alpha > 0.01f)
		{
			ColorRGBA TextColor = TextRender()->DefaultTextColor();
			ColorRGBA OutlineColor = TextRender()->DefaultTextOutlineColor();
			TextColor.a *= Alpha;
			OutlineColor.a *= Alpha;
			TextRender()->TextColor(TextColor);
			TextRender()->TextOutlineColor(OutlineColor);
			TextRender()->Text(X, Y, FontSize, pRenderText, -1.0f);
			TextRender()->TextColor(TextRender()->DefaultTextColor());
			TextRender()->TextOutlineColor(TextRender()->DefaultTextOutlineColor());
		}

		if(!ShouldShow)
		{
			if(pAnimRuntime == nullptr)
			{
				AnimState.m_aaLastText[i][0] = '\0';
				AnimState.m_aLastWidth[i] = 0.0f;
				AnimState.m_aLastSwitchNumber[i] = -1;
			}
			else
			{
				const uint64_t NodeKey = HudSwitchCountdownNodeKey(i);
				if(Alpha <= 0.01f && !pAnimRuntime->HasActiveAnimation(NodeKey, EUiAnimProperty::ALPHA))
				{
					AnimState.m_aaLastText[i][0] = '\0';
					AnimState.m_aLastWidth[i] = 0.0f;
					AnimState.m_aLastSwitchNumber[i] = -1;
				}
			}
		}

		AnimState.m_aWasVisible[i] = ShouldShow;
	}
}

void CHud::ResetSwitchCountdownRings()
{
	for(auto &Ring : m_aSwitchCountdownRings)
		Ring.Reset();
}

void CHud::RenderFollowSwitchCountdowns()
{
	if(!g_Config.m_QmSwitchCountdown || !QmHudSwitchCountdownShowsFollowTee(g_Config.m_QmSwitchCountdownMode))
	{
		ResetSwitchCountdownRings();
		return;
	}
	const int TickSpeed = Client()->GameTickSpeed();
	if(TickSpeed <= 0)
	{
		ResetSwitchCountdownRings();
		return;
	}

	std::array<SHudSwitchCountdownEntry, NUM_DUMMIES * 255> aCandidates{};
	int CandidateCount = 0;
	for(int Connection = 0; Connection < NUM_DUMMIES; ++Connection)
	{
		if(Connection == 1 && !Client()->DummyConnected())
			continue;
		const int ClientId = GameClient()->m_aLocalIds[Connection];
		if(ClientId < 0 || ClientId >= MAX_CLIENTS || !GameClient()->m_Snap.m_aCharacters[ClientId].m_Active)
			continue;
		const int Team = GameClient()->m_Teams.Team(ClientId);
		if(!m_SwitchCountdownTracker.TracksTeam(Team))
			continue;
		const int CurTick = Client()->GameTick(Connection);
		for(int Number = 1; Number < 256; ++Number)
		{
			const int64_t EndTick = m_SwitchCountdownTracker.m_aaEndTick[Team][Number];
			const int TriggerTick = m_SwitchCountdownTracker.m_aaTouchTick[Team][Number];
			if(EndTick <= CurTick || TriggerTick <= 0 ||
				m_SwitchCountdownTracker.m_aaClientId[Team][Number] != ClientId ||
				m_SwitchCountdownTracker.m_aaConnection[Team][Number] != Connection)
				continue;
			aCandidates[CandidateCount++] = {Team, Number, ClientId, Connection, TriggerTick, EndTick, CurTick};
		}
	}

	std::array<SHudSwitchCountdownEntry, SWITCH_COUNTDOWN_MAX_LINES> aSelected{};
	const int SelectedCount = QmHudSelectLatestSwitchCountdowns(
		aCandidates.data(),
		CandidateCount,
		aSelected.data(),
		aSelected.size());
	for(auto &Ring : m_aSwitchCountdownRings)
		Ring.m_Seen = false;

	std::array<int, SWITCH_COUNTDOWN_MAX_LINES> aStateIndices{};
	aStateIndices.fill(-1);
	for(int i = 0; i < SelectedCount; ++i)
	{
		for(int StateIndex = 0; StateIndex < SWITCH_COUNTDOWN_MAX_LINES; ++StateIndex)
		{
			const auto &Ring = m_aSwitchCountdownRings[StateIndex];
			if(Ring.m_ClientId == aSelected[i].m_ClientId && Ring.m_Team == aSelected[i].m_Team && Ring.m_Number == aSelected[i].m_Number)
			{
				aStateIndices[i] = StateIndex;
				m_aSwitchCountdownRings[StateIndex].m_Seen = true;
				break;
			}
		}
	}
	for(int i = 0; i < SelectedCount; ++i)
	{
		if(aStateIndices[i] < 0)
		{
			for(int StateIndex = 0; StateIndex < SWITCH_COUNTDOWN_MAX_LINES; ++StateIndex)
			{
				if(m_aSwitchCountdownRings[StateIndex].m_Seen)
					continue;
				aStateIndices[i] = StateIndex;
				m_aSwitchCountdownRings[StateIndex].Reset();
				m_aSwitchCountdownRings[StateIndex].m_Seen = true;
				break;
			}
		}
		if(aStateIndices[i] < 0)
			continue;

		auto &Ring = m_aSwitchCountdownRings[aStateIndices[i]];
		Ring.m_Team = aSelected[i].m_Team;
		Ring.m_Number = aSelected[i].m_Number;
		Ring.m_ClientId = aSelected[i].m_ClientId;
		Ring.m_Connection = aSelected[i].m_Connection;
		Ring.m_TriggerTick = aSelected[i].m_TriggerTick;
		Ring.m_EndTick = aSelected[i].m_EndTick;
		Ring.m_LayoutSlot = 0;
		for(int Previous = 0; Previous < i; ++Previous)
		{
			if(aSelected[Previous].m_ClientId == aSelected[i].m_ClientId)
				++Ring.m_LayoutSlot;
		}
	}

	float SavedScreenX0, SavedScreenY0, SavedScreenX1, SavedScreenY1;
	Graphics()->GetScreen(&SavedScreenX0, &SavedScreenY0, &SavedScreenX1, &SavedScreenY1);
	Graphics()->MapScreenToGameInterface(GameClient()->m_Camera.m_Center.x, GameClient()->m_Camera.m_Center.y, GameClient()->m_Camera.m_Zoom);
	float ScreenX0, ScreenY0, ScreenX1, ScreenY1;
	Graphics()->GetScreen(&ScreenX0, &ScreenY0, &ScreenX1, &ScreenY1);

	const float Delta = GameClient()->UiRuntimeV2()->FrameClock().m_RenderDt;
	// Preserve the previous ring's outer footprint while adopting the satellite proportions.
	constexpr float SatelliteRadius = 9.0f + 2.5f * 0.5f;
	constexpr float RingRadius = SatelliteRadius * MEDIA_ISLAND_SATELLITE_RING_RADIUS_SCALE;
	const float RingThickness = std::max(1.0f, SatelliteRadius * MEDIA_ISLAND_SATELLITE_RING_THICKNESS_SCALE);
	const float ScreenPixelSize = std::max(
		(ScreenX1 - ScreenX0) / std::max(1, Graphics()->ScreenWidth()),
		(ScreenY1 - ScreenY0) / std::max(1, Graphics()->ScreenHeight()));
	const ColorRGBA RingColor = MediaIslandCountdownColor(EHudMediaIslandCountdownType::SWITCH);
	ColorRGBA BackgroundColor = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_QmHudIslandBgColor));
	BackgroundColor.a = std::clamp(g_Config.m_QmHudIslandBgOpacity / 100.0f, 0.0f, 1.0f);
	for(auto &Ring : m_aSwitchCountdownRings)
	{
		if(Ring.m_Seen && (Ring.m_ClientId < 0 || Ring.m_ClientId >= MAX_CLIENTS || !GameClient()->m_Snap.m_aCharacters[Ring.m_ClientId].m_Active))
			Ring.m_Seen = false;
		if(Ring.m_Seen)
		{
			const vec2 TeePosition = GameClient()->m_aClients[Ring.m_ClientId].m_RenderPos;
			const bool PetVisible = g_Config.m_QmPetShow > 0 && GameClient()->m_Pet.IsVisibleForClient(Ring.m_ClientId);
			const vec2 PetPosition = PetVisible ? GameClient()->m_Pet.Position() : vec2();
			const int Side = QmHudSwitchCountdownFollowSide(TeePosition.x, PetVisible, PetPosition.x);
			const float Now = Client()->GameTick(Ring.m_Connection) / static_cast<float>(TickSpeed);
			const vec2 Target = QmHudSwitchCountdownFollowTarget(TeePosition, Side, Ring.m_LayoutSlot, Now);
			if(!Ring.m_Initialized)
			{
				Ring.m_Position = Target;
				Ring.m_Velocity = vec2();
				Ring.m_Initialized = true;
			}
			QmTClientPetAdvanceSpring(Ring.m_Position, Ring.m_Velocity, Target, Delta);
			Ring.m_Alpha = std::min(1.0f, Ring.m_Alpha + Delta);
		}
		else
		{
			Ring.m_Alpha = std::max(0.0f, Ring.m_Alpha - Delta);
		}

		if(Ring.m_Alpha <= 0.0f)
		{
			if(!Ring.m_Seen)
				Ring.Reset();
			continue;
		}
		if(!in_range(Ring.m_Position.x, ScreenX0 - SatelliteRadius, ScreenX1 + SatelliteRadius) ||
			!in_range(Ring.m_Position.y, ScreenY0 - SatelliteRadius, ScreenY1 + SatelliteRadius))
			continue;

		const int CurTick = Client()->GameTick(std::clamp(Ring.m_Connection, 0, NUM_DUMMIES - 1));
		const int64_t DurationTicks = Ring.m_EndTick - Ring.m_TriggerTick;
		const float Progress = DurationTicks > 0 ? std::clamp((Ring.m_EndTick - CurTick) / static_cast<float>(DurationTicks), 0.0f, 1.0f) : 0.0f;
		DrawMediaIslandCountdownSatellite(
			Graphics(),
			Ring.m_Position,
			SatelliteRadius,
			RingRadius,
			RingThickness,
			Progress,
			Ring.m_Alpha,
			ScreenPixelSize,
			BackgroundColor,
			RingColor);
	}
	Graphics()->MapScreen(SavedScreenX0, SavedScreenY0, SavedScreenX1, SavedScreenY1);
}

void CHud::ResetHookCountdownRing()
{
	m_HookCountdownRing.Reset();
}

void CHud::UpdateHookCountdownTracker()
{
	if(!g_Config.m_QmHookCountdown || Client()->GameTickSpeed() <= 0)
	{
		ResetHookCountdownRing();
		return;
	}

	// 仍只显示当前控制角色的玩家钩，切分身时不带走上一枚环。
	const int Connection = std::clamp(g_Config.m_ClDummy, 0, NUM_DUMMIES - 1);
	const int ClientId = GameClient()->m_aLocalIds[Connection];
	if(!in_range(ClientId, MAX_CLIENTS - 1) || !GameClient()->m_Snap.m_aCharacters[ClientId].m_Active)
	{
		ResetHookCountdownRing();
		return;
	}

	const auto &Local = GameClient()->m_aClients[ClientId];
	const CNetObj_Character &Character = Local.m_RenderCur;
	const CNetObj_Character &Previous = Local.m_RenderPrev;
	SQmHookCountdownInput Input;
	Input.m_ClientId = ClientId;
	Input.m_Connection = Connection;
	Input.m_HookAttached = Character.m_HookState == HOOK_GRABBED;
	const int HookedPlayer = Character.m_HookedPlayer;
	if(Input.m_HookAttached && in_range(HookedPlayer, MAX_CLIENTS - 1) && GameClient()->m_Snap.m_aCharacters[HookedPlayer].m_Active)
	{
		Input.m_HookedPlayer = HookedPlayer;
		Input.m_SourcePosition = Local.m_RenderPos;
		Input.m_TargetPosition = GameClient()->m_aClients[HookedPlayer].m_RenderPos;
		// 与 CPlayers::RenderHook 共用位置来源，平滑幽灵模式下也贴住可见钩链。
		if(g_Config.m_QmSwapGhosts && Client()->State() != IClient::STATE_DEMOPLAYBACK && GameClient()->m_Snap.m_LocalClientId == ClientId)
			Input.m_TargetPosition = GameClient()->GetSmoothPos(HookedPlayer);
		const float Intra = Local.m_IsPredicted ? Client()->PredIntraGameTick(Connection) : Client()->IntraGameTick(Connection);
		const bool SameGrab = Previous.m_HookState == HOOK_GRABBED && Previous.m_HookedPlayer == HookedPlayer;
		Input.m_HookTick = QmHookCountdownInterpolatedTick(Previous.m_HookTick, Character.m_HookTick, Intra, SameGrab);
		Input.m_HookDurationSeconds = GameClient()->m_aTuning[Connection].m_HookDuration;
		Input.m_EndlessHook = Local.m_IsPredictedLocal ? Local.m_Predicted.m_EndlessHook : Local.m_EndlessHook;
	}
	m_HookCountdownRing.Update(Input, GameClient()->UiRuntimeV2()->FrameClock().m_RenderDt);
}

void CHud::RenderFollowHookCountdown()
{
	const SQmHookCountdownVisual &Visual = m_HookCountdownRing.Visual();
	if(Visual.m_Alpha <= 0.0f)
		return;

	float SavedScreenX0, SavedScreenY0, SavedScreenX1, SavedScreenY1;
	Graphics()->GetScreen(&SavedScreenX0, &SavedScreenY0, &SavedScreenX1, &SavedScreenY1);
	Graphics()->MapScreenToGameInterface(GameClient()->m_Camera.m_Center.x, GameClient()->m_Camera.m_Center.y, GameClient()->m_Camera.m_Zoom);
	float ScreenX0, ScreenY0, ScreenX1, ScreenY1;
	Graphics()->GetScreen(&ScreenX0, &ScreenY0, &ScreenX1, &ScreenY1);
	const float ScreenPixelSize = QmHudMediaIslandScreenPixelSize(ScreenX0, ScreenY0, ScreenX1, ScreenY1, Graphics()->ScreenWidth(), Graphics()->ScreenHeight());
	// 裁剪半径必须跟着可调尺寸一起放大，并且带上彩虹光晕的外圈，
	// 否则调大后光晕边缘会被提前裁成一条硬边。
	const float Radius = qm_hook_countdown_ui::RenderClipRadius(Visual) + ScreenPixelSize * 2.5f;
	if(in_range(Visual.m_Position.x, ScreenX0 - Radius, ScreenX1 + Radius) &&
		in_range(Visual.m_Position.y, ScreenY0 - Radius, ScreenY1 + Radius))
		qm_hook_countdown_ui::Render(Graphics(), Visual, ScreenPixelSize);
	Graphics()->MapScreen(SavedScreenX0, SavedScreenY0, SavedScreenX1, SavedScreenY1);
}

void CHud::RenderConnectionWarning()
{
	if(Client()->ConnectionProblems())
	{
		const char *pText = Localize("Connection Problems…");
		float w = TextRender()->TextWidth(24, pText, -1, -1.0f);
		TextRender()->Text(150 * Graphics()->ScreenAspect() - w / 2, 50, 24, pText, -1.0f);
	}
}

void CHud::RenderTeambalanceWarning()
{
	// render prompt about team-balance
	bool Flash = time() / (time_freq() / 2) % 2 == 0;
	if(GameClient()->IsTeamPlay())
	{
		int TeamDiff = GameClient()->m_Snap.m_aTeamSize[TEAM_RED] - GameClient()->m_Snap.m_aTeamSize[TEAM_BLUE];
		if(g_Config.m_ClWarningTeambalance && (TeamDiff >= 2 || TeamDiff <= -2))
		{
			const char *pText = Localize("Please balance teams!");
			if(Flash)
				TextRender()->TextColor(1, 1, 0.5f, 1);
			else
				TextRender()->TextColor(0.7f, 0.7f, 0.2f, 1.0f);
			TextRender()->Text(5, 50, 6, pText, -1.0f);
			TextRender()->TextColor(TextRender()->DefaultTextColor());
		}
	}
}

void CHud::RenderCursor()
{
	if(GameClient()->m_HudEditor.IsActive())
		return;

	const float Scale = (float)g_Config.m_QmCursorScale / 100.0f;
	if(Scale <= 0.0f)
		return;

	int CurWeapon = 0;
	vec2 TargetPos;
	float Alpha = 1.0f;

	const vec2 Center = GameClient()->m_Camera.m_Center;
	float aPoints[4];
	Graphics()->MapScreenToWorld(Center.x, Center.y, 100.0f, 100.0f, 100.0f, 0, 0, Graphics()->GameScreenAspect(), 1.0f, aPoints);
	Graphics()->MapScreen(aPoints[0], aPoints[1], aPoints[2], aPoints[3]);

	if(Client()->State() != IClient::STATE_DEMOPLAYBACK && GameClient()->m_Snap.m_pLocalCharacter)
	{
		// Render local cursor
		CurWeapon = std::max(0, GameClient()->m_aClients[GameClient()->m_Snap.m_LocalClientId].m_Predicted.m_ActiveWeapon);
		TargetPos = GameClient()->m_Controls.m_aTargetPos[g_Config.m_ClDummy];
	}
	else
	{
		// Render spec cursor
		if(!g_Config.m_ClSpecCursor || !GameClient()->m_CursorInfo.IsAvailable())
			return;

		bool RenderSpecCursor = (GameClient()->m_Snap.m_SpecInfo.m_Active && GameClient()->m_Snap.m_SpecInfo.m_SpectatorId != SPEC_FREEVIEW) || Client()->State() == IClient::STATE_DEMOPLAYBACK;

		if(!RenderSpecCursor)
			return;

		// Calculate factor to keep cursor on screen
		const vec2 HalfSize = vec2(Center.x - aPoints[0], Center.y - aPoints[1]);
		const vec2 ScreenPos = (GameClient()->m_CursorInfo.WorldTarget() - Center) / GameClient()->m_Camera.m_Zoom;
		const float ClampFactor = std::max({1.0f,
			absolute(ScreenPos.x / HalfSize.x),
			absolute(ScreenPos.y / HalfSize.y)});

		CurWeapon = std::max(0, GameClient()->m_CursorInfo.Weapon() % NUM_WEAPONS);
		TargetPos = ScreenPos / ClampFactor + Center;
		if(ClampFactor != 1.0f)
			Alpha /= 2.0f;
	}

	// 光标自转：绕武器光标精灵自身中心转，单位是度/秒；速度为 0 时保持原绘制路径。
	const float RotationSpeed = (float)g_Config.m_QmCursorRotation;
	const bool Rotating = RotationSpeed != 0.0f;
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, Alpha);
	Graphics()->TextureSet(GameClient()->m_GameSkin.m_aSpriteWeaponCursors[CurWeapon]);
	if(Rotating)
		Graphics()->QuadsSetRotation(QmCursorRotationRadians(g_Config.m_QmCursorRotation, Client()->GlobalTime()));
	static CCursorTrail s_CursorTrail;
	s_CursorTrail.Draw(TargetPos - Center, [&](vec2 Offset, float Fade) {
		Graphics()->SetColor(1.0f, 1.0f, 1.0f, Alpha * Fade);
		Graphics()->RenderQuadContainerAsSprite(m_HudQuadContainerIndex, m_aCursorOffset[CurWeapon], Center.x + Offset.x, Center.y + Offset.y, Scale, Scale);
	});
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, Alpha);
	Graphics()->RenderQuadContainerAsSprite(m_HudQuadContainerIndex, m_aCursorOffset[CurWeapon], TargetPos.x, TargetPos.y, Scale, Scale);
	if(Rotating)
		Graphics()->QuadsSetRotation(0.0f);
}

void CHud::PrepareAmmoHealthAndArmorQuads()
{
	float x = 5;
	float y = 5;
	IGraphics::CQuadItem Array[10];

	// ammo of the different weapons
	for(int i = 0; i < NUM_WEAPONS; ++i)
	{
		// 0.6
		for(int n = 0; n < 10; n++)
			Array[n] = IGraphics::CQuadItem(x + n * 12, y, 10, 10);

		m_aAmmoOffset[i] = Graphics()->QuadContainerAddQuads(m_HudQuadContainerIndex, Array, 10);

		// 0.7
		if(i == WEAPON_GRENADE)
		{
			// special case for 0.7 grenade
			for(int n = 0; n < 10; n++)
				Array[n] = IGraphics::CQuadItem(1 + x + n * 12, y, 10, 10);
		}
		else
		{
			for(int n = 0; n < 10; n++)
				Array[n] = IGraphics::CQuadItem(x + n * 12, y, 12, 12);
		}

		Graphics()->QuadContainerAddQuads(m_HudQuadContainerIndex, Array, 10);
	}

	// health
	for(int i = 0; i < 10; ++i)
		Array[i] = IGraphics::CQuadItem(x + i * 12, y, 10, 10);
	m_HealthOffset = Graphics()->QuadContainerAddQuads(m_HudQuadContainerIndex, Array, 10);

	// 0.7
	for(int i = 0; i < 10; ++i)
		Array[i] = IGraphics::CQuadItem(x + i * 12, y, 12, 12);
	Graphics()->QuadContainerAddQuads(m_HudQuadContainerIndex, Array, 10);

	// empty health
	for(int i = 0; i < 10; ++i)
		Array[i] = IGraphics::CQuadItem(x + i * 12, y, 10, 10);
	m_EmptyHealthOffset = Graphics()->QuadContainerAddQuads(m_HudQuadContainerIndex, Array, 10);

	// 0.7
	for(int i = 0; i < 10; ++i)
		Array[i] = IGraphics::CQuadItem(x + i * 12, y, 12, 12);
	Graphics()->QuadContainerAddQuads(m_HudQuadContainerIndex, Array, 10);

	// armor meter
	for(int i = 0; i < 10; ++i)
		Array[i] = IGraphics::CQuadItem(x + i * 12, y + 12, 10, 10);
	m_ArmorOffset = Graphics()->QuadContainerAddQuads(m_HudQuadContainerIndex, Array, 10);

	// 0.7
	for(int i = 0; i < 10; ++i)
		Array[i] = IGraphics::CQuadItem(x + i * 12, y + 12, 12, 12);
	Graphics()->QuadContainerAddQuads(m_HudQuadContainerIndex, Array, 10);

	// empty armor meter
	for(int i = 0; i < 10; ++i)
		Array[i] = IGraphics::CQuadItem(x + i * 12, y + 12, 10, 10);
	m_EmptyArmorOffset = Graphics()->QuadContainerAddQuads(m_HudQuadContainerIndex, Array, 10);

	// 0.7
	for(int i = 0; i < 10; ++i)
		Array[i] = IGraphics::CQuadItem(x + i * 12, y + 12, 12, 12);
	Graphics()->QuadContainerAddQuads(m_HudQuadContainerIndex, Array, 10);
}

void CHud::RenderAmmoHealthAndArmor(const CNetObj_Character *pCharacter)
{
	if(!pCharacter)
		return;

	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	bool IsSixupGameSkin = GameClient()->m_GameSkin.IsSixup();
	int QuadOffsetSixup = (IsSixupGameSkin ? 10 : 0);

	if(GameClient()->m_GameInfo.m_HudAmmo)
	{
		// ammo display
		float AmmoOffsetY = GameClient()->m_GameInfo.m_HudHealthArmor ? 24 : 0;
		int CurWeapon = pCharacter->m_Weapon % NUM_WEAPONS;
		// 0.7 only
		if(CurWeapon == WEAPON_NINJA)
		{
			if(!GameClient()->m_GameInfo.m_HudDDRace && Client()->IsSixup())
			{
				const int DurationTicks = g_pData->m_Weapons.m_Ninja.m_Duration * Client()->GameTickSpeed() / 1000;
				const float NinjaProgress = QmHudNinjaProgress(pCharacter->m_AmmoCount, Client()->GameTick(g_Config.m_ClDummy), DurationTicks);
				RenderNinjaBarPos(5 + 10 * 12, 5, 6.f, 24.f, NinjaProgress);
			}
		}
		else if(CurWeapon >= 0 && GameClient()->m_GameSkin.m_aSpriteWeaponProjectiles[CurWeapon].IsValid())
		{
			Graphics()->TextureSet(GameClient()->m_GameSkin.m_aSpriteWeaponProjectiles[CurWeapon]);
			if(AmmoOffsetY > 0)
			{
				Graphics()->RenderQuadContainerEx(m_HudQuadContainerIndex, m_aAmmoOffset[CurWeapon] + QuadOffsetSixup, std::clamp(pCharacter->m_AmmoCount, 0, 10), 0, AmmoOffsetY);
			}
			else
			{
				Graphics()->RenderQuadContainer(m_HudQuadContainerIndex, m_aAmmoOffset[CurWeapon] + QuadOffsetSixup, std::clamp(pCharacter->m_AmmoCount, 0, 10));
			}
		}
	}

	if(GameClient()->m_GameInfo.m_HudHealthArmor)
	{
		// health display
		const int DisplayHealth = std::min(pCharacter->m_Health, 10);
		Graphics()->TextureSet(GameClient()->m_GameSkin.m_SpriteHealthFull);
		Graphics()->RenderQuadContainer(m_HudQuadContainerIndex, m_HealthOffset + QuadOffsetSixup, DisplayHealth);
		Graphics()->TextureSet(GameClient()->m_GameSkin.m_SpriteHealthEmpty);
		Graphics()->RenderQuadContainer(m_HudQuadContainerIndex, m_EmptyHealthOffset + QuadOffsetSixup + DisplayHealth, 10 - DisplayHealth);

		// armor display
		const int DisplayArmor = std::min(pCharacter->m_Armor, 10);
		Graphics()->TextureSet(GameClient()->m_GameSkin.m_SpriteArmorFull);
		Graphics()->RenderQuadContainer(m_HudQuadContainerIndex, m_ArmorOffset + QuadOffsetSixup, DisplayArmor);
		Graphics()->TextureSet(GameClient()->m_GameSkin.m_SpriteArmorEmpty);
		Graphics()->RenderQuadContainer(m_HudQuadContainerIndex, m_ArmorOffset + QuadOffsetSixup + DisplayArmor, 10 - DisplayArmor);
	}
}

void CHud::PreparePlayerStateQuads()
{
	float x = 5;
	float y = 5 + 24;
	IGraphics::CQuadItem Array[10];

	// Quads for displaying the available and used jumps
	for(int i = 0; i < 10; ++i)
		Array[i] = IGraphics::CQuadItem(x + i * 12, y, 12, 12);
	m_AirjumpOffset = Graphics()->QuadContainerAddQuads(m_HudQuadContainerIndex, Array, 10);

	for(int i = 0; i < 10; ++i)
		Array[i] = IGraphics::CQuadItem(x + i * 12, y, 12, 12);
	m_AirjumpEmptyOffset = Graphics()->QuadContainerAddQuads(m_HudQuadContainerIndex, Array, 10);

	// Quads for displaying weapons
	for(int Weapon = 0; Weapon < NUM_WEAPONS; ++Weapon)
	{
		const CDataWeaponspec &WeaponSpec = g_pData->m_Weapons.m_aId[Weapon];
		float ScaleX, ScaleY;
		Graphics()->GetSpriteScale(WeaponSpec.m_pSpriteBody, ScaleX, ScaleY);
		constexpr float HudWeaponScale = 0.25f;
		float Width = WeaponSpec.m_VisualSize * ScaleX * HudWeaponScale;
		float Height = WeaponSpec.m_VisualSize * ScaleY * HudWeaponScale;
		m_aWeaponOffset[Weapon] = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, Width, Height);
		m_aWeaponHudSize[Weapon] = vec2(Width, Height);
	}

	// Quads for displaying capabilities
	m_EndlessJumpOffset = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, 0.f, 0.f, 12.f, 12.f);
	m_EndlessHookOffset = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, 0.f, 0.f, 12.f, 12.f);
	m_JetpackOffset = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, 0.f, 0.f, 12.f, 12.f);
	m_TeleportGrenadeOffset = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, 0.f, 0.f, 12.f, 12.f);
	m_TeleportGunOffset = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, 0.f, 0.f, 12.f, 12.f);
	m_TeleportLaserOffset = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, 0.f, 0.f, 12.f, 12.f);

	// Quads for displaying prohibited capabilities
	m_SoloOffset = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, 0.f, 0.f, 12.f, 12.f);
	m_CollisionDisabledOffset = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, 0.f, 0.f, 12.f, 12.f);
	m_HookHitDisabledOffset = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, 0.f, 0.f, 12.f, 12.f);
	m_HammerHitDisabledOffset = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, 0.f, 0.f, 12.f, 12.f);
	m_GunHitDisabledOffset = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, 0.f, 0.f, 12.f, 12.f);
	m_ShotgunHitDisabledOffset = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, 0.f, 0.f, 12.f, 12.f);
	m_GrenadeHitDisabledOffset = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, 0.f, 0.f, 12.f, 12.f);
	m_LaserHitDisabledOffset = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, 0.f, 0.f, 12.f, 12.f);

	// Quads for displaying freeze status
	m_DeepFrozenOffset = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, 0.f, 0.f, 12.f, 12.f);
	m_LiveFrozenOffset = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, 0.f, 0.f, 12.f, 12.f);

	// Quads for displaying dummy actions
	m_DummyHammerOffset = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, 0.f, 0.f, 12.f, 12.f);
	m_DummyCopyOffset = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, 0.f, 0.f, 12.f, 12.f);

	// Quads for displaying team modes
	m_PracticeModeOffset = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, 0.f, 0.f, 12.f, 12.f);
	m_LockModeOffset = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, 0.f, 0.f, 12.f, 12.f);
	m_Team0ModeOffset = Graphics()->QuadContainerAddSprite(m_HudQuadContainerIndex, 0.f, 0.f, 12.f, 12.f);
}

QmHudMapProgress::ESurface CHud::MapProgressSurface() const
{
	const bool Enabled = GameClient()->m_HudEditor.IsActive() ||
			     (GameClient()->m_TClient.IsGoresMapProgressEnabled() && !GetQmFocusModeDecisions().m_HideMapProgress);
	return QmHudMapProgress::ResolveSurface(Enabled, g_Config.m_QmPlayerStatsMapProgressStyle, true);
}

void CHud::EnsureMediaIslandFrameCache() const
{
	const uint64_t CurrentFrame = Client()->PerfFrame();
	SHudMediaIslandFrameCache &Cache = m_MediaIslandFrameCache;
	if(Cache.m_Valid && Cache.m_Frame == CurrentFrame)
		return;

	Cache.Reset();
	Cache.m_Frame = CurrentFrame;
	Cache.m_Valid = true;
	const bool MusicLyricsEnabled = GameClient()->m_MusicAppWatcher.ActiveSource() != EQmMusicSource::NONE;
	const bool MediaHudEnabled = g_Config.m_QmSmtcShowHud && SystemMediaControls::AnyMediaSourceEnabled(g_Config.m_QmSmtcEnable != 0, MusicLyricsEnabled);
	const bool HasSession = MediaHudEnabled && GameClient()->m_SystemMediaControls.GetStateSnapshot(Cache.m_MediaState);
	Cache.m_HasMediaState = MediaHudEnabled && HasSession;

	const auto &Lyrics = GameClient()->m_LyricsPresentation.Frame();
	Cache.m_LyricsActive = Lyrics.m_Active;
	Cache.m_ShowLyrics = Lyrics.m_RowCount > 0;
	Cache.m_LyricsRowCount = Lyrics.m_RowCount;
	str_copy(Cache.m_aLyrics, Lyrics.m_aaRows[0], sizeof(Cache.m_aLyrics));
	str_copy(Cache.m_aLyricsTranslation, Lyrics.m_aaRows[1], sizeof(Cache.m_aLyricsTranslation));
	if(g_Config.m_QmShowFrozenText || g_Config.m_QmShowFrozenHud)
		Cache.m_FrozenTeam = BuildHudFrozenTeamInfo(*GameClient());
	Cache.m_SpectatorCount = GetMediaIslandSpectatorCount(*GameClient(), *Client());
	if(GameClient()->m_FinishSummary.Visible() || m_MediaIslandAnimState.m_FinishSummaryProgress > 0.001f || m_MediaIslandAnimState.m_FinishSummaryMorph.Active())
	{
		Cache.m_HasVisible = true;
		return;
	}
	if(MapProgressSurface() == QmHudMapProgress::ESurface::ISLAND)
	{
		Cache.m_HasVisible = true;
		return;
	}

	if(m_MediaIslandMuteState.m_Confirmed && time_get() < m_MediaIslandMuteState.m_EndTick)
	{
		Cache.m_HasVisible = true;
		return;
	}
	if(Cache.m_SpectatorCount > 0)
	{
		Cache.m_HasVisible = true;
		return;
	}

	const int Dummy = g_Config.m_ClDummy;
	const auto &vSwaps = GameClient()->m_TClient.GetSwapCountdowns(Dummy);
	if(std::any_of(vSwaps.begin(), vSwaps.end(), [&](const SSwapCountdownState &Swap) {
		   return QmHudMediaIslandVisibleSwap(Swap, Dummy, Client()->GameTick(Dummy), Client()->GameTickSpeed()).has_value();
	   }))
	{
		Cache.m_HasVisible = true;
		return;
	}

	if(HasActiveSwitchCountdown())
	{
		Cache.m_HasVisible = true;
		return;
	}

	if(ShouldRenderHudLocalTime(*GameClient()))
	{
		Cache.m_HasVisible = true;
		return;
	}
	char aFrozenSummaryBuf[64];
	if(BuildHudFrozenSummaryText(Cache.m_FrozenTeam, aFrozenSummaryBuf, sizeof(aFrozenSummaryBuf)))
	{
		Cache.m_HasVisible = true;
		return;
	}

	char aTeamBuf[32];
	if(BuildHudTeamText(*GameClient(), aTeamBuf, sizeof(aTeamBuf)))
	{
		Cache.m_HasVisible = true;
		return;
	}

	if(g_Config.m_ClShowhudTimer)
	{
		const SHudGameTimerInfo TimerInfo = BuildHudGameTimerInfo(*GameClient(), *Client(), TextRender(), m_Width);
		if(TimerInfo.m_Visible)
		{
			Cache.m_HasVisible = true;
			return;
		}
	}

	Cache.m_HasVisible = ShowFrozenRoster(Cache.m_FrozenTeam) || Cache.m_ShowLyrics || Cache.m_LyricsActive || Cache.m_HasMediaState;
}

bool CHud::HasVisibleMediaIsland() const
{
	EnsureMediaIslandFrameCache();
	const auto &Voting = GameClient()->m_Voting;
	const bool VoteVisible = (Voting.IsVoting() || m_MediaIslandAnimState.m_VoteActive) &&
		Voting.GetVoteHudSurface() == EVoteHudSurface::ISLAND && (Voting.TakenChoice() == 0 || ExRunAlerts::Offer.Pending() || GameClient()->m_Scoreboard.IsActive());
	return m_MediaIslandFrameCache.m_HasVisible || m_MediaIslandAnimState.m_SwapSlice.m_Active || VoteVisible ||
	       GameClient()->m_IslandMessages.Current().m_Kind != QmIslandMessages::EKind::NONE;
}

bool CHud::HasIncomingSwapSlice() const
{
	const int TickSpeed = Client()->GameTickSpeed();
	for(int Dummy = 0; Dummy < NUM_DUMMIES && TickSpeed > 0; ++Dummy)
	{
		if(!QmHudMediaIslandSwapVisibleForConnection(Dummy, g_Config.m_ClDummy))
			continue;
		const int CurTick = Client()->GameTick(Dummy);
		const double ExactTick = static_cast<double>(CurTick) + std::clamp(static_cast<double>(Client()->IntraGameTick(Dummy)), 0.0, 1.0);
		for(const auto &Swap : GameClient()->m_TClient.GetSwapCountdowns(Dummy))
		{
			const auto Lifecycle = QmHudMediaIslandSwapLifecycle(Swap.m_StartTick, CurTick, TickSpeed);
			if(!Swap.m_Outgoing && Lifecycle.m_Visible && !Lifecycle.m_Completed && static_cast<double>(Lifecycle.m_EndTick) - ExactTick <= 10.0 * static_cast<double>(TickSpeed))
				return true;
		}
	}
	return false;
}

namespace
{
	struct SSpectatorInk
	{
		float m_EyeWidth;
		float m_CountWidth;
	};

	SSpectatorInk MeasureSpectatorInk(ITextRender &TextRender, float IconSize, float FontSize, const char *pCount)
	{
		const float CountWidth = TextRender.TextBoundingBox(FontSize, pCount).m_W;
		const CUiScopedTextRenderState TextState(TextRender);
		TextRender.SetFontPreset(EFontPreset::ICON_FONT);
		return {TextRender.TextBoundingBox(IconSize, FontIcons::FONT_ICON_EYE).m_W, CountWidth};
	}

	float SpectatorInkCenterY(ITextRender &TextRender, float FontSize, const char *pText)
	{
		float Top, Bottom;
		STextSizeProperties Properties{};
		Properties.m_pVisualTop = &Top;
		Properties.m_pVisualBottom = &Bottom;
		TextRender.TextWidth(FontSize, pText, -1, -1.0f, 0, Properties);
		return (Top + Bottom) * 0.5f;
	}
}

float CHud::GetTopIslandAvoidanceRight() const
{
	if(m_MediaIslandLastVisibleRectValid)
		return m_MediaIslandLastVisibleRect.x + m_MediaIslandLastVisibleRect.w;
	EnsureMediaIslandFrameCache();
	if(m_MediaIslandFrameCache.m_AvoidanceValid)
		return m_MediaIslandFrameCache.m_AvoidanceRight;
	if(GameClient()->m_FinishSummary.Visible() || m_MediaIslandAnimState.m_FinishSummaryProgress > 0.001f || m_MediaIslandAnimState.m_FinishSummaryMorph.Active())
	{
		const CUIRect Expanded = qm_finish_summary::ExpandedRect(m_Width, m_Height, 0.0f);
		return Expanded.x + Expanded.w;
	}

	const bool ShowLocalTime = ShouldRenderHudLocalTime(*GameClient());
	const SHudGameTimerInfo TimerInfo = g_Config.m_ClShowhudTimer ? BuildHudGameTimerInfo(*GameClient(), *Client(), TextRender(), m_Width) : SHudGameTimerInfo{};
	const SHudTopTimerCapsuleInfo TimerCapsule = BuildHudTopTimerCapsuleInfo(TimerInfo);
	const auto &FrozenInfo = m_MediaIslandFrameCache.m_FrozenTeam;
	char aFrozenSummaryBuf[64];
	const bool ShowFrozenSummary = BuildHudFrozenSummaryText(FrozenInfo, aFrozenSummaryBuf, sizeof(aFrozenSummaryBuf));

	char aRecordingBuf[512];
	const bool ShowRecordingStatus = TimerCapsule.m_Visible && BuildHudRecordingStatusText(*GameClient(), aRecordingBuf, sizeof(aRecordingBuf));
	const bool ScoreboardExpanded = GameClient()->m_Scoreboard.IsActive();
	const SHudRecordingPresentation RecordingPresentation = QmHudRecordingPresentation(ShowRecordingStatus, ScoreboardExpanded, ShowLocalTime, ShowFrozenSummary);
	const bool ShowInfoStack = RecordingPresentation.m_ShowInfoStack;
	const int SpectatorCount = m_MediaIslandFrameCache.m_SpectatorCount;
	const bool ShowSpectator = SpectatorCount > 0;
	const bool ShowSpectatorSatellite = ShowSpectator || QmHudMediaIslandBlobProgressOf(m_MediaIslandAnimState.m_SpectatorLiquidSpring.m_Progress) > 0.0f;
	char aTeamBuf[32];
	const bool ShowTeam = BuildHudTeamText(*GameClient(), aTeamBuf, sizeof(aTeamBuf));

	const CSystemMediaControls::SState &MediaState = m_MediaIslandFrameCache.m_MediaState;
	const bool HasMediaState = m_MediaIslandFrameCache.m_HasMediaState;
	const bool ShowMapProgress = MapProgressSurface() == QmHudMapProgress::ESurface::ISLAND;
	const auto LeftPlan = QmHudMediaIslandPlanLeftWing(HasMediaState, ShowTeam, ShowFrozenSummary, ShowRecordingStatus, ShowMapProgress, ShowInfoStack, TimerCapsule.m_Visible);
	const bool ShowMapProgressRow = ShowMapProgress && !LeftPlan.m_MapProgressOnLeft;
	const auto &Voting = GameClient()->m_Voting;
	const bool VoteVisible = (Voting.IsVoting() || m_MediaIslandAnimState.m_VoteActive) &&
		Voting.GetVoteHudSurface() == EVoteHudSurface::ISLAND && (Voting.TakenChoice() == 0 || ExRunAlerts::Offer.Pending() || GameClient()->m_Scoreboard.IsActive());
	const bool SwapSliceActive = m_MediaIslandAnimState.m_SwapSlice.m_Active || HasIncomingSwapSlice();
	const bool ShowTopRow = HasMediaState || ShowInfoStack || TimerCapsule.m_Visible || ShowRecordingStatus || ShowSpectatorSatellite || LeftPlan.HasNonMediaLeftContent();
	if(!ShowTopRow && !ShowMapProgress && !VoteVisible && !SwapSliceActive)
	{
		m_MediaIslandFrameCache.m_AvoidanceValid = true;
		m_MediaIslandFrameCache.m_AvoidanceRight = 0.0f;
		return 0.0f;
	}

	constexpr float BaseIslandHeight = QmHudMediaIslandScaled(QmHudMediaIslandBaseHeight);
	constexpr float CoverSize = QmHudMediaIslandScaled(12.0f);
	constexpr float PaddingX = QmHudMediaIslandScaled(2.0f);
	constexpr float Gap = QmHudMediaIslandScaled(2.0f);
	constexpr float SpectatorGap = QmHudMediaIslandScaled(1.0f);
	constexpr float SpectatorSatelliteIconSize = QmHudMediaIslandScaled(6.4f);
	constexpr float SpectatorSatelliteRestGap = QmHudMediaIslandScaled(3.0f);
	constexpr float TitleFontSize = QmHudMediaIslandScaled(5.8f);
	constexpr float MetaFontSize = QmHudMediaIslandScaled(5.3f);
	constexpr float ScreenPadding = 5.0f;
	constexpr float GapToTimer = QmHudMediaIslandScaled(3.0f);
	constexpr float TimerToStatusGap = QmHudMediaIslandScaled(3.0f);
	constexpr float StatusPaddingLeft = QmHudMediaIslandScaled(4.0f);
	constexpr float StatusPaddingRight = QmHudMediaIslandScaled(5.0f);
	constexpr float StatusDotSize = QmHudMediaIslandScaled(5.0f);
	constexpr float StatusFontSize = QmHudMediaIslandScaled(5.3f);
	constexpr float StackedStatusFontSize = QmHudMediaIslandScaled(4.4f);
	constexpr float WaveformSlotWidth = QmHudMediaIslandScaled(12.0f);

	char aSpectatorBuf[16];
	str_format(aSpectatorBuf, sizeof(aSpectatorBuf), "%d", ShowSpectator ? SpectatorCount : std::max(0, m_MediaIslandAnimState.m_SpectatorDisplayCount));

	char aTimeBuf[16];
	QmFormatLocalTime(aTimeBuf, sizeof(aTimeBuf), g_Config.m_QmShowLocalTimeSeconds != 0);
	if(aTimeBuf[0] == '\0')
		str_copy(aTimeBuf, "00:00", sizeof(aTimeBuf));

	const int Latency = LeftPlan.m_SignalSplitLeft ? HudConnectionLatency(Client(), GameClient()) : -1;
	const auto Detail = BuildLeftWingDetail(LeftPlan, *TextRender(), MetaFontSize, Latency, aFrozenSummaryBuf, RecordingPresentation.m_ShowRecordingText ? aRecordingBuf : "REC");
	const bool ShowWaveform = HasMediaState;
	const float TeamIconWidth = MetaFontSize;
	const auto SpectatorInk = ShowSpectatorSatellite ? MeasureSpectatorInk(*TextRender(), SpectatorSatelliteIconSize, MetaFontSize, aSpectatorBuf) : SSpectatorInk{};
	const float SpectatorSatelliteWidth = QmHudMediaIslandSpectatorContentLayout(0, 0, BaseIslandHeight, SpectatorSatellitePaddingX,
		SpectatorInk.m_EyeWidth, SpectatorGap, SpectatorInk.m_CountWidth, 1.0f)
						      .m_CapsuleWidth;
	const float TeamTextWidth = ShowTeam ? TextRender()->TextWidth(MetaFontSize, aTeamBuf) : 0.0f;
	const float TeamWidth = ShowTeam ? TeamIconWidth + SpectatorGap + TeamTextWidth : 0.0f;
	const float RawCollapsedStatusWidth = StatusPaddingLeft + StatusDotSize + StatusPaddingRight;
	// 状态区行内容：本地时间 > 冻结摘要 > 录像状态；多出来的退到第二行。
	// 计分板展开时录像详情不再顶掉本地时间（与 RenderMediaIsland 同源）。
	const SHudInfoStackLines InfoStackLines = QmHudInfoStackLines(ShowLocalTime ? aTimeBuf : "",
		ShowFrozenSummary && !LeftPlan.m_FrozenOnLeft ? aFrozenSummaryBuf : "",
		RecordingPresentation.m_ShowRecordingText && !LeftPlan.m_RecordingOnLeft ? aRecordingBuf : "");
	const bool StackHasTwoRows = InfoStackLines.m_HasSecondary;
	// 布局/测量按目标字号：单行 5.3，两行 4.4（见绘制处的分字号说明）。
	const float InfoStackFontSize = StackHasTwoRows ? StackedStatusFontSize : StatusFontSize;
	const float PrimaryTextWidth = MeasureInfoStackLineWidth(TextRender(), InfoStackFontSize, InfoStackLines.m_pPrimary);
	const float SecondaryTextWidth = StackHasTwoRows ? MeasureInfoStackLineWidth(TextRender(), InfoStackFontSize, InfoStackLines.m_aSecondary) : 0.0f;
	// 连接质量图标（数据流量语义，常驻）：对局中按延迟分档，其余情况空信号档；
	// 与 RenderMediaIsland 同口径。占位跟随状态区存在，不依赖信息栈。
	const SHudConnectionSignalSlot ConnectionSlot = QmHudConnectionSignalSlot();
	const float RightSignalWidth = LeftPlan.m_SignalSplitLeft ? 0.0f : ConnectionSlot.m_Width;
	const float InfoStackWidth = ShowInfoStack ? StatusPaddingLeft + RightSignalWidth + std::max(PrimaryTextWidth, SecondaryTextWidth) + StatusPaddingRight : 0.0f;
	const bool ShowCover = HasMediaState;

	const int MetaItemCount = (ShowTeam ? 1 : 0) + (ShowWaveform ? 1 : 0);
	float BaseWidth = PaddingX;
	if(ShowCover)
		BaseWidth += CoverSize;
	if(ShowCover && MetaItemCount > 0)
		BaseWidth += Gap;
	if(ShowTeam)
		BaseWidth += TeamWidth;
	if(ShowTeam && ShowWaveform)
		BaseWidth += Gap;
	if(ShowWaveform)
		BaseWidth += WaveformSlotWidth;
	BaseWidth += PaddingX;
	if(!ShowCover && MetaItemCount == 0)
		BaseWidth = 0.0f;
	if(Detail.Width() > 0)
		BaseWidth = PaddingX * 2 + Detail.Width() + (ShowTeam ? Gap + TeamWidth : 0.0f);
	// 与 RenderMediaIsland 共用同一判定，避免两处保留宽度不同源。
	if(QmHudMediaIslandShouldReserveMainCapsule(HasMediaState, ShowTeam, m_MediaIslandAnimState.HasVisibleCountdownSatellite(), TimerCapsule.m_Visible))
		BaseWidth = std::max(BaseWidth, BaseIslandHeight);

	const int64_t Now = time_get();
	const bool TrackDetailsExpanded = HasMediaState && QmHudMediaIslandShouldShowTrackDetails(Now, m_MediaIslandAnimState.m_TrackDetailsUntilTick, g_Config.m_QmHudIslandAlwaysShowTrackDetails != 0);
	const float MaxTitleWidth = std::clamp(m_Width * 0.18f * QmHudMediaIslandDesignScale, QmHudMediaIslandScaled(42.0f), QmHudMediaIslandScaled(88.0f));
	float RightSlotWidth = 0.0f;
	if(ShowInfoStack)
		RightSlotWidth = InfoStackWidth;
	else if(ShowRecordingStatus)
		RightSlotWidth = StatusPaddingLeft + ConnectionSlot.m_Width + RawCollapsedStatusWidth;
	QmHudMediaIslandEqualizeWingWidths(HasMediaState, TrackDetailsExpanded, TimerCapsule.m_Visible, LeftPlan.HasNonMediaLeftContent(), BaseWidth, RightSlotWidth);
	const float RightSlotGap = RightSlotWidth > 0.0f && (TimerCapsule.m_Visible || BaseWidth > 0.0f) ? TimerToStatusGap : 0.0f;
	const float MaxUnifiedWidth = std::max(0.0f, m_Width - ScreenPadding * 2.0f);
	const float MaxIslandWidth = TimerCapsule.m_Visible ?
					     std::max(BaseWidth, MaxUnifiedWidth - GapToTimer - TimerCapsule.m_BoxW - RightSlotGap - RightSlotWidth) :
					     BaseWidth + (ShowCover ? (Gap + MaxTitleWidth) : 0.0f);
	const float MaxExpandedTitleWidth = std::max(0.0f, MaxIslandWidth - BaseWidth - Gap);
	const char *pDisplayTitle = "";
	if(HasMediaState)
	{
		if(MediaState.m_aTitle[0] != '\0')
			pDisplayTitle = MediaState.m_aTitle;
		else if(MediaState.m_aArtist[0] != '\0')
			pDisplayTitle = MediaState.m_aArtist;
		else if(MediaState.m_aAlbum[0] != '\0')
			pDisplayTitle = MediaState.m_aAlbum;
	}
	char aAvoidanceTrackMeta[256];
	aAvoidanceTrackMeta[0] = '\0';
	if(HasMediaState && MediaState.m_aArtist[0] != '\0' && MediaState.m_aAlbum[0] != '\0')
		str_format(aAvoidanceTrackMeta, sizeof(aAvoidanceTrackMeta), "%s - %s", MediaState.m_aArtist, MediaState.m_aAlbum);
	else if(HasMediaState && MediaState.m_aArtist[0] != '\0')
		str_copy(aAvoidanceTrackMeta, MediaState.m_aArtist, sizeof(aAvoidanceTrackMeta));
	else if(HasMediaState && MediaState.m_aAlbum[0] != '\0')
		str_copy(aAvoidanceTrackMeta, MediaState.m_aAlbum, sizeof(aAvoidanceTrackMeta));
	const float NaturalTitleWidth = std::round(std::max(TextRender()->TextBoundingBox(TitleFontSize, pDisplayTitle).m_W, aAvoidanceTrackMeta[0] != '\0' ? TextRender()->TextBoundingBox(MetaFontSize, aAvoidanceTrackMeta).m_W : 0.0f));
	const float TitleWidth = (TrackDetailsExpanded && ShowCover) ? std::clamp(NaturalTitleWidth, 0.0f, std::min(MaxTitleWidth, MaxExpandedTitleWidth)) : 0.0f;

	float TargetWidth = BaseWidth;
	if(TrackDetailsExpanded && TitleWidth > 0.0f)
		TargetWidth += Gap + TitleWidth;

	if(ShowMapProgressRow)
	{
		const float OtherWidth = (TimerCapsule.m_Visible ? TimerCapsule.m_BoxW + GapToTimer : 0.0f) + RightSlotGap + RightSlotWidth;
		TargetWidth = std::max(TargetWidth, QmHudMapProgress::MeasureMinimumWidth(*TextRender(), QmHudMediaIslandDesignScale, Client()->GetCurrentMap()) - OtherWidth);
	}
	const float MainToTimerGap = TargetWidth > 0.0f ? GapToTimer : 0.0f;
	const float PlannedUnifiedWidth = TimerCapsule.m_Visible ?
						  TargetWidth + MainToTimerGap + TimerCapsule.m_BoxW + RightSlotGap + RightSlotWidth :
						  TargetWidth + RightSlotGap + RightSlotWidth;
	const float MaxTargetX = std::max(ScreenPadding, m_Width - ScreenPadding - PlannedUnifiedWidth);
	const float TargetX = TimerCapsule.m_Visible ?
				      QmHudMediaIslandAnchorTimer(m_Width * 0.5f, TimerCapsule.m_BoxW, TargetWidth, MainToTimerGap).m_MainX :
				      std::clamp(m_Width * 0.5f - PlannedUnifiedWidth * 0.5f, ScreenPadding, MaxTargetX);
	const float TimerBoxX = TimerCapsule.m_Visible ? TargetX + TargetWidth + MainToTimerGap : TimerCapsule.m_BoxX;
	const float TimerBoxRight = TimerBoxX + TimerCapsule.m_BoxW;

	const float StatusAnchorRight = TimerCapsule.m_Visible ? TimerBoxRight : TargetX + TargetWidth;
	const float PanelWidth = std::min(MaxUnifiedWidth, IslandPanelWidth(SwapSliceActive, VoteVisible));
	const float UnifiedRight = StatusAnchorRight + RightSlotGap + RightSlotWidth + std::max(0.0f, PanelWidth - PlannedUnifiedWidth) * 0.5f;
	const float AvoidanceRight = ShowSpectatorSatellite ? UnifiedRight + SpectatorSatelliteRestGap + SpectatorSatelliteWidth : UnifiedRight;
	m_MediaIslandFrameCache.m_AvoidanceValid = true;
	m_MediaIslandFrameCache.m_AvoidanceRight = AvoidanceRight;
	return AvoidanceRight;
}

void CHud::UpdateIslandIdle(bool Unobstructed, bool MediaChanged)
{
	auto &State = m_MediaIslandAnimState;
	const int Dummy = g_Config.m_ClDummy;
	const int LocalId = GameClient()->m_aLocalIds[Dummy];
	const bool Playing = Client()->State() == IClient::STATE_ONLINE && !GameClient()->ReplaySessionStatus().ViewMode() && QmHudHasClientTarget(LocalId) &&
			     !GameClient()->m_Snap.m_SpecInfo.m_Active && GameClient()->m_Snap.m_aCharacters[LocalId].m_Active;
	const bool Eligible = Playing && Unobstructed && !GameClient()->m_Menus.IsActive() &&
			      !GameClient()->m_HudEditor.IsActive() && !GameClient()->m_Scoreboard.IsActive();
	bool Active = MediaChanged;
	const bool ServerAfk = Playing && GameClient()->m_aClients[LocalId].m_Afk;
	if(Playing)
	{
		const auto &Character = GameClient()->m_Snap.m_aCharacters[LocalId].m_Cur;
		const auto &Controls = GameClient()->m_Controls;
		const auto &InputData = Controls.m_aInputData[Dummy];
		const std::array<int, 14> aActivity = {LocalId, Character.m_X, Character.m_Y, Character.m_VelX, Character.m_VelY,
			InputData.m_Direction, InputData.m_Jump, InputData.m_Fire, InputData.m_Hook, InputData.m_WantedWeapon,
			InputData.m_NextWeapon, InputData.m_PrevWeapon, InputData.m_PlayerFlags, Controls.m_aShowHookColl[Dummy]};
		Active |= aActivity != State.m_aLastActivity || Controls.m_aMousePos[Dummy] != State.m_LastMouse ||
			  InputData.m_Direction || InputData.m_Jump || InputData.m_Hook || (InputData.m_Fire & 1);
		State.m_aLastActivity = aActivity;
		State.m_LastMouse = Controls.m_aMousePos[Dummy];
	}
	const float Dt = std::clamp(GameClient()->UiRuntimeV2()->FrameDt(), 0.0f, 0.1f);
	const bool Roll = Eligible && !Active && g_Config.m_QmUiMotionLevel > 0 && State.m_IdleEgg.NeedsRandom(Dt, ServerAfk);
	const float RandomRoll = Roll ? random_float() : 1.0f;
	const float RandomChoice = Roll ? random_float() : 0.0f;
	State.m_IdleEgg.Update(Eligible, Active, ServerAfk, Dt, g_Config.m_QmUiMotionLevel, RandomRoll, RandomChoice);
}

void CHud::RenderMediaIsland(bool ShowMessage)
{
	EnsureMediaIslandFrameCache();
	auto &AnimState = m_MediaIslandAnimState;
	const auto *pFinishSnapshot = GameClient()->m_FinishSummary.Snapshot();
	const bool ShowFinish = pFinishSnapshot && GameClient()->m_FinishSummary.Visible();
	const uint64_t FinishId = pFinishSnapshot ? pFinishSnapshot->m_Id : 0;
	if(!AnimState.m_LayoutInitialized || !FinishId)
	{
		AnimState.m_FinishSummaryMorph.Reset();
		AnimState.m_FinishSummaryProgress = 0.0f;
	}
	AnimState.m_FinishSummaryId = FinishId;
	const bool RenderFinish = pFinishSnapshot && (ShowFinish || AnimState.m_FinishSummaryMorph.Active());
	const int64_t Now = time_get();
	const CSystemMediaControls::SState &MediaState = m_MediaIslandFrameCache.m_MediaState;
	const bool HasMediaState = m_MediaIslandFrameCache.m_HasMediaState;
	const bool LyricsActive = m_MediaIslandFrameCache.m_LyricsActive;
	const bool ShowMapProgress = MapProgressSurface() == QmHudMapProgress::ESurface::ISLAND;
	if(!ShowMapProgress)
	{
		for(auto &Progress : m_aIslandMapProgress)
			Progress.Reset();
	}
	const int TickSpeed = Client()->GameTickSpeed();
	const int SwapDummy = g_Config.m_ClDummy;
	const auto &vSwaps = GameClient()->m_TClient.GetSwapCountdowns(SwapDummy);
	std::array<SHudMediaIslandCountdownInput, SHudMediaIslandAnimState::SATELLITE_LIVE_MAX_ITEMS> aCountdownInputs{};
	SHudMediaIslandSwapSelection Swaps;
	if(!vSwaps.empty())
		Swaps = QmHudMediaIslandCollectSwaps(vSwaps, SwapDummy, Client()->GameTick(SwapDummy), Client()->IntraGameTick(SwapDummy), TickSpeed, aCountdownInputs);
	int CountdownInputCount = Swaps.m_Count;

	auto &Slice = AnimState.m_SwapSlice;
	float CloseProgress = 0.0f;
	// Only roll the first row during the last ten seconds of either direction.
	SSwapCountdownInfo Request{};
	int RequestIndex = Swaps.m_IncomingIndex;
	if(RequestIndex < 0 && TickSpeed > 0)
	{
		const int Tick = Client()->GameTick(SwapDummy);
		for(size_t i = 0; i < vSwaps.size(); ++i)
		{
			if(!vSwaps[i].m_Outgoing)
				continue;
			const auto Candidate = QmHudMediaIslandVisibleSwap(vSwaps[i], SwapDummy, Tick, TickSpeed);
			if(Candidate && !Candidate->m_Completed && Candidate->m_EndTick - Tick <= 10 * TickSpeed &&
				(RequestIndex < 0 || vSwaps[i].m_StartTick < vSwaps[RequestIndex].m_StartTick))
				RequestIndex = static_cast<int>(i);
		}
	}
	if(RequestIndex >= 0 && BuildSwapCountdownInfo(*GameClient(), *Client(), SwapDummy, vSwaps[RequestIndex], Request))
	{
		Slice.m_Active = true;
		Slice.m_CloseStart = 0;
		Slice.m_Elapsed = Slice.m_WallClock.Advance(
			Request.m_InstanceId,
			Request.m_Lifecycle.m_EndTick,
			Client()->GameTick(Request.m_Dummy),
			Client()->IntraGameTick(Request.m_Dummy),
			TickSpeed,
			Now,
			time_freq());
		str_copy(Slice.m_aFromName, Request.m_aFromName);
		str_copy(Slice.m_aToName, Request.m_aToName);
		Slice.m_FromClientId = Request.m_FromClientId;
		Slice.m_ToClientId = Request.m_ToClientId;
	}
	else if(Slice.m_Active)
	{
		if(!Slice.m_CloseStart)
			Slice.m_CloseStart = Now;
		CloseProgress = std::clamp(static_cast<float>(static_cast<double>(Now - Slice.m_CloseStart) / (static_cast<double>(qm_island_swap::CLOSE_DURATION_SECONDS) * static_cast<double>(time_freq()))), 0.0f, 1.0f);
		if(CloseProgress >= 1.0f || g_Config.m_QmUiMotionLevel <= 0)
			Slice = {};
	}
	const bool SwapSliceActive = Slice.m_Active && !RenderFinish;

	const int Team = GameClient()->SwitchStateTeam();
	const int SwitchNow = Client()->GameTick(g_Config.m_ClDummy);
	if(g_Config.m_QmSwitchCountdown &&
		QmHudSwitchCountdownShowsMediaIsland(g_Config.m_QmSwitchCountdownMode) &&
		TickSpeed > 0 && m_SwitchCountdownTracker.TracksTeam(Team))
	{
		std::array<SHudMediaIslandCountdownInput, 255> aSwitchInputs{};
		int SwitchInputCount = 0;
		for(int Number = 1; Number < 256; ++Number)
		{
			const int64_t EndTick = m_SwitchCountdownTracker.m_aaEndTick[Team][Number];
			const int TouchTick = m_SwitchCountdownTracker.m_aaTouchTick[Team][Number];
			if(EndTick <= SwitchNow || TouchTick <= 0)
				continue;
			SHudMediaIslandCountdownInput &Input = aSwitchInputs[SwitchInputCount++];
			const int InstanceId = QmHudMediaIslandSwitchInstanceId(Team, Number);
			Input = {EHudMediaIslandCountdownType::SWITCH, InstanceId, TouchTick, EndTick, EndTick - TouchTick};
			Input.m_Progress = QmHudMediaIslandCountdownProgress(Input, SwitchNow);
		}
		QmHudSortMediaIslandCountdowns(aSwitchInputs.data(), SwitchInputCount);
		const int VisibleSwitchCount = std::min(SwitchInputCount, SWITCH_COUNTDOWN_MAX_LINES);
		const int FirstVisibleSwitch = QmHudMediaIslandVisibleSuffixStart(SwitchInputCount, VisibleSwitchCount);
		for(int i = FirstVisibleSwitch; i < SwitchInputCount && CountdownInputCount < (int)aCountdownInputs.size(); ++i)
			aCountdownInputs[CountdownInputCount++] = aSwitchInputs[i];
	}

	if(m_MediaIslandMuteState.m_Confirmed && Now < m_MediaIslandMuteState.m_EndTick && CountdownInputCount < (int)aCountdownInputs.size())
	{
		SHudMediaIslandCountdownInput &Input = aCountdownInputs[CountdownInputCount++];
		Input = {EHudMediaIslandCountdownType::MUTE, 0, m_MediaIslandMuteState.m_TriggerTick, m_MediaIslandMuteState.m_EndTick, m_MediaIslandMuteState.m_DurationTicks};
		Input.m_Progress = QmHudMediaIslandCountdownProgress(Input, Now);
	}
	else if(m_MediaIslandMuteState.m_Confirmed && Now >= m_MediaIslandMuteState.m_EndTick)
	{
		m_MediaIslandMuteState.Reset();
	}
	QmHudSortMediaIslandCountdowns(aCountdownInputs.data(), CountdownInputCount);

	const auto &FrozenInfo = m_MediaIslandFrameCache.m_FrozenTeam;
	char aFrozenSummaryBuf[64];
	const bool ShowFrozenSummary = BuildHudFrozenSummaryText(FrozenInfo, aFrozenSummaryBuf, sizeof(aFrozenSummaryBuf));

	const bool ShowLocalTime = ShouldRenderHudLocalTime(*GameClient());
	const SHudGameTimerInfo TimerInfo = g_Config.m_ClShowhudTimer ? BuildHudGameTimerInfo(*GameClient(), *Client(), TextRender(), m_Width) : SHudGameTimerInfo{};
	SHudTopTimerCapsuleInfo TimerCapsule = BuildHudTopTimerCapsuleInfo(TimerInfo);
	const bool ScoreboardExpanded = GameClient()->m_Scoreboard.IsActive();
	const int SpectatorCount = m_MediaIslandFrameCache.m_SpectatorCount;
	const bool ShowSpectator = SpectatorCount > 0;
	char aTeamBuf[32];
	const bool ShowTeam = BuildHudTeamText(*GameClient(), aTeamBuf, sizeof(aTeamBuf));
	const char *pLyricsIslandBuf = m_MediaIslandFrameCache.m_aLyrics;
	const ColorRGBA &LyricsIslandColor = m_MediaIslandFrameCache.m_LyricsColor;
	const bool ShowLyricsIslandLine = m_MediaIslandFrameCache.m_ShowLyrics || LyricsActive;

	const auto &Voting = GameClient()->m_Voting;
	const bool IslandTakesVote = Voting.GetVoteHudSurface() == EVoteHudSurface::ISLAND;
	const bool ShowIslandVote = IslandTakesVote && Voting.IsVoting() && !RenderFinish;
	auto &Vote = AnimState.m_Vote;
	CUiV2AnimationRuntime &AnimRuntime = GameClient()->UiRuntimeV2()->AnimRuntime();
	if(ShowIslandVote)
	{
		if(!AnimState.m_VoteActive || str_comp(AnimState.m_aVoteDescription, Voting.VoteDescription()) != 0)
		{
			for(const char *pNode : {"vote_alpha", "vote_yes", "vote_no"})
				SetUiPresentationStateValue(AnimRuntime, HudMediaIslandNodeKey(pNode), EUiAnimProperty::ALPHA, 0.0f);
		}
		AnimState.m_VoteActive = true;
		AnimState.m_VoteLastTick = Now;
		AnimState.m_VoteCloseElapsed = 0.0f;
		str_copy(AnimState.m_aVoteDescription, Voting.VoteDescription());
		str_copy(AnimState.m_aVoteReason, Voting.VoteReason());
		Vote.m_Yes = Voting.YesCount();
		Vote.m_No = Voting.NoCount();
		Vote.m_Total = Voting.TotalCount();
		Vote.m_TakenChoice = Voting.TakenChoice();
		Vote.m_SecondsLeft = std::max(0, Voting.SecondsLeft());
	}
	else if(AnimState.m_VoteActive)
	{
		AnimState.m_VoteCloseElapsed = static_cast<float>(Now - AnimState.m_VoteLastTick) / time_freq();
		if(!IslandTakesVote || RenderFinish || AnimState.m_VoteCloseElapsed >= 0.4f || g_Config.m_QmUiMotionLevel <= 0)
			AnimState.m_VoteActive = false;
	}
	if(AnimState.m_VoteActive)
	{
		const auto ResolveVote = [&](const char *pName, float Target) {
			if(g_Config.m_QmUiMotionLevel <= 0)
				return Target;
			return std::clamp(ResolveUiPresentationStateValue(AnimRuntime, HudMediaIslandNodeKey(pName), EUiAnimProperty::ALPHA, Target, {}, 2, 0.001f), 0.0f, 1.0f);
		};
		Vote.m_Alpha = ResolveVote("vote_alpha", ShowIslandVote ? 1.0f : 0.0f);
		Vote.m_Expanded = ScoreboardExpanded;
		const float Total = static_cast<float>(std::max(1, Vote.m_Total));
		Vote.m_AnimatedYes = ResolveVote("vote_yes", Vote.m_Yes / Total);
		Vote.m_AnimatedNo = ResolveVote("vote_no", Vote.m_No / Total);
	}

	const bool CompactVoteOnly = ShowIslandVote && !ScoreboardExpanded && (Vote.m_TakenChoice == 0 || ExRunAlerts::Offer.Pending());
	const bool ExpandedVoteOnly = ScoreboardExpanded && IslandTakesVote && AnimState.m_VoteActive && !RenderFinish;
	const bool VoteOnly = CompactVoteOnly || ExpandedVoteOnly;
	const bool ShowRoster = ShowFrozenRoster(FrozenInfo);

	const bool HasRace = TimerCapsule.m_Visible || ShowRoster || ShowFrozenSummary || ShowTeam || ShowLocalTime || ShowSpectator;
	if(!ShowMessage && !HasRace && !HasMediaState && !ShowLyricsIslandLine && !CountdownInputCount && !ShowMapProgress && !RenderFinish && !SwapSliceActive && !VoteOnly)
	{
		RelaxMediaIslandEntranceSprings(GameClient()->UiRuntimeV2()->AnimRuntime());
		m_MediaIslandAnimState.Reset();
		m_MediaIslandLastVisibleRectValid = false;
		return;
	}

	const char *pDisplayTitle = "";
	if(HasMediaState)
	{
		if(MediaState.m_aTitle[0] != '\0')
			pDisplayTitle = MediaState.m_aTitle;
		else if(MediaState.m_aArtist[0] != '\0')
			pDisplayTitle = MediaState.m_aArtist;
		else if(MediaState.m_aAlbum[0] != '\0')
			pDisplayTitle = MediaState.m_aAlbum;
	}

	char aSpectatorBuf[16];
	str_format(aSpectatorBuf, sizeof(aSpectatorBuf), "%d", std::max(0, SpectatorCount));

	char aTimeBuf[16];
	QmFormatLocalTime(aTimeBuf, sizeof(aTimeBuf), g_Config.m_QmShowLocalTimeSeconds != 0);
	if(aTimeBuf[0] == '\0')
		str_copy(aTimeBuf, "00:00", sizeof(aTimeBuf));

	const int Checkpoint = GetDisplayedCheckpoint(*GameClient());
	char aCheckpointBuf[16];
	aCheckpointBuf[0] = '\0';
	if(Checkpoint > 0)
		str_format(aCheckpointBuf, sizeof(aCheckpointBuf), "CP%d", Checkpoint);

	const int Conn = g_Config.m_ClDummy;
	const bool Preview = GameClient()->m_HudEditor.IsActive();
	const bool HasProgress = ShowMapProgress && (Preview || GameClient()->m_TClient.HasGoresMapProgress(Conn));
	const float Fraction = HasProgress ? m_aIslandMapProgress[Conn].Update(true,
		Preview ? 0.426f : GameClient()->m_TClient.GetGoresMapProgress(Conn),
		GameClient()->UiRuntimeV2()->FrameClock().m_RenderDt, Preview ? -1 : GameClient()->m_TClient.GetGoresMapProgressClientId(Conn)) : 0.0f;
	if(!HasProgress)
		m_aIslandMapProgress[Conn].Reset();

	constexpr float ClockFont = 6.1f;
	constexpr float SmallFont = 4.65f;
	constexpr float Gap = 2.9f;
	constexpr float Pad = 4.3f;
	const float IconSize = std::clamp(g_Config.m_QmFrozenHudTeeSize * 0.72f, 6.5f, 12.0f);
	const int Columns = ShowRoster ? std::min(FrozenInfo.m_NumInTeam, std::max(1, std::min(12, int(m_Width * 0.30f / IconSize)))) : 0;
	const int Rows = ShowRoster ? std::min(g_Config.m_QmFrozenMaxRows, 1 + (FrozenInfo.m_NumInTeam - 1) / Columns) : 0;
	const int Hidden = ShowRoster ? std::max(0, FrozenInfo.m_NumInTeam - Columns * Rows) : 0;
	char aExtra[16] = {};
	if(Hidden)
		str_format(aExtra, sizeof(aExtra), "+%d", Hidden);
	char aPercent[16] = {};
	if(HasProgress)
		str_format(aPercent, sizeof(aPercent), "%.1f%%", Fraction * 100.0f);
	const bool Recording = Client()->DemoRecorder(RECORDER_MANUAL)->IsRecording();
	const float TimeWidth = TimerCapsule.m_Visible ? TextRender()->TextWidth(ClockFont, TimerCapsule.m_aText) : 0.0f;
	const auto Slot = [&](const char *pText) {
		return pText[0] ? TextRender()->TextWidth(SmallFont, pText) + Gap : 0.0f;
	};
	const float TeamWidth = ShowRoster ? Columns * IconSize + Gap : 0.0f;
	const bool InlineCountdown = CountdownInputCount > 0 && CountdownInputCount <= (ScoreboardExpanded ? 3 : 5);
	const int CountdownColumns = std::min(CountdownInputCount, 5);
	const float CountdownStep = ScoreboardExpanded ? 24.0f : 10.0f;
	const float InlineWidth = InlineCountdown ? CountdownStep * CountdownInputCount + Gap : 0.0f;
	char aPace[32] = "";
	const auto Delta = GhostPace::Run.m_Delta;
	if(Delta && g_Config.m_ClRaceGhost && TimerCapsule.m_Visible && !GameClient()->m_Snap.m_SpecInfo.m_Active)
		str_format(aPace, sizeof(aPace), "%+.2fs", *Delta);
	const float RaceWidth = Slot(aPace) + InlineWidth + TimeWidth + (Recording ? 5.0f : 0.0f) +
		Slot(aCheckpointBuf) + (ScoreboardExpanded && !HasMediaState ? 0.0f : Slot(aPercent)) + TeamWidth + Slot(aExtra) + (ShowTeam ? Slot(aTeamBuf) : 0.0f) +
		(ShowFrozenSummary ? Slot(aFrozenSummaryBuf) : 0.0f) + (ShowLocalTime ? Slot(aTimeBuf) : 0.0f) +
		(ShowSpectator ? Slot(aSpectatorBuf) + 7.0f : 0.0f);
	const bool Lyric = ShowLyricsIslandLine && pLyricsIslandBuf[0];
	const bool Media = HasMediaState || Lyric;
	const char *pLine = Lyric ? pLyricsIslandBuf : pDisplayTitle;
	const float LineFont = 4.65f;
	const float LineWidth = Media ? std::clamp(TextRender()->TextWidth(LineFont, pLine) + 1.0f, 15.0f, std::clamp(m_Width * 0.52f - RaceWidth, 30.0f, 115.0f)) : 0.0f;
	const float RaceHeight = std::max(12.6f, Rows * IconSize + 4.0f);
	const float CompactWidth = Pad * 2 + RaceWidth + (Media ? 21.0f + LineWidth + (RaceWidth > 0 ? Gap * 2 : 0) : 0);
	const bool Expand = ScoreboardExpanded || (!VoteOnly && HasMediaState && g_Config.m_QmHudIslandAlwaysShowTrackDetails);
	const bool Motion = g_Config.m_QmUiMotionLevel > 0;
	SUiSpringConfig Fit;
	Fit.m_Stiffness = 150.0f;
	Fit.m_Damping = 21.0f;
	Fit.m_RestEpsilon = 0.015f;
	Fit.m_RestVelocity = 0.12f;
	const float Open = Motion ? std::clamp(ResolveUiPresentationStateValue(AnimRuntime, HudMediaIslandNodeKey("player_open"), EUiAnimProperty::ALPHA, Expand ? 1.0f : 0.0f, Fit, 3, 0.001f), 0.0f, 1.0f) : (Expand ? 1.0f : 0.0f);

	// An unanswered vote owns the collapsed header until the player chooses.
	const int MotionLevel = std::clamp(g_Config.m_QmUiMotionLevel, 0, 2);
	const float PanelWidth = ExpandedVoteOnly ? 157.0f : IslandPanelWidth(SwapSliceActive, VoteOnly);
	const float CountdownWidth = !InlineCountdown && CountdownInputCount ? CountdownStep * CountdownColumns + Pad * 2 : 0.0f;
	const bool LastBubble = ShowMessage && !RenderFinish && GameClient()->m_IslandMessages.Current().m_Kind == QmIslandMessages::EKind::LAST;
	const bool InlineMessage = ShowMessage && !RenderFinish && !LastBubble;
	const float MessageHeight = InlineMessage ? 13.0f : 0.0f;
	const float EventWidth = std::max({PanelWidth, CountdownWidth, InlineMessage ? 118.0f : 0.0f});
	const float TargetWidth = VoteOnly ? PanelWidth : std::max(EventWidth, Expand ? std::max(Media ? 122.0f : std::clamp(TextRender()->TextWidth(5.0f, Client()->GetCurrentMap()) + Pad * 2 + (HasProgress ? 42.0f : 6.0f), HasProgress ? 92.0f : 60.0f, 132.0f), RaceWidth + Pad * 2) : CompactWidth);
	const float MinimumWidth = VoteOnly ? 36.0f : std::max(36.0f, RaceWidth + Pad * 2 + (Media ? 28.0f : 0.0f));
	const float Width = Motion ? std::max(MinimumWidth, ResolveUiPresentationStateValue(AnimRuntime, HudMediaIslandNodeKey("player_width"), EUiAnimProperty::WIDTH, TargetWidth, Fit, 3, 0.01f)) : TargetWidth;
	const float ExtraHeight = Media ? 21.0f : (HasProgress ? 13.0f : 10.0f);
	const float CountdownHeight = CountdownWidth > 0 ? 11.0f * ((CountdownInputCount + CountdownColumns - 1) / CountdownColumns) : 0.0f;
	const float VoteHeight = VoteOnly ? (ScoreboardExpanded ? 16.0f : 12.6f) : 0.0f;
	const bool ShowPlayer = Media || RaceWidth > 0;
	if(!ShowMessage && !ShowPlayer && !RenderFinish && !SwapSliceActive && !CountdownInputCount && !VoteOnly)
	{
		m_MediaIslandLastVisibleRectValid = false;
		return;
	}
	const float FullPlayerHeight = (ShowPlayer || SwapSliceActive) ? RaceHeight + (Expand ? ExtraHeight : 0.0f) : 0.0f;
	const float TargetHeight = VoteOnly ? VoteHeight : std::max(12.6f, FullPlayerHeight + CountdownHeight + VoteHeight + MessageHeight);
	const float H = Motion ? std::max(12.6f, ResolveUiPresentationStateValue(AnimRuntime, HudMediaIslandNodeKey("event_height"), EUiAnimProperty::HEIGHT, TargetHeight, Fit, 3, 0.01f)) : TargetHeight;
	const float PlayerHeight = (ShowPlayer || SwapSliceActive) ? std::max(VoteOnly ? 0.0f : RaceHeight, H - CountdownHeight - VoteHeight - MessageHeight) : 0.0f;
	const CUIRect Bar{(m_Width - Width) * 0.5f, 3.0f, Width, H};
	const CUIRect Anchor = QmHudMediaIslandEditorTransformRect(Bar);
	CUIRect Visible = Bar;
	CUIRect FinishTargetRect{};
	const float FinishShadowPadding = std::max(m_Width / std::max(1, Graphics()->ScreenWidth()),
		m_Height / std::max(1, Graphics()->ScreenHeight())) * MEDIA_ISLAND_OUTER_SHADOW_PIXELS;
	if(RenderFinish)
	{
		const auto PreviewTransform = GameClient()->m_HudEditor.PreviewTransform(EHudEditorElement::MediaIsland, Anchor);
		FinishTargetRect = qm_finish_summary::ExpandedRect(m_Width, m_Height, Bar.y, PreviewTransform.m_TargetRect.w / Anchor.w, FinishShadowPadding);
		FinishTargetRect.x = Bar.x + (Bar.w - FinishTargetRect.w) * 0.5f;
		Visible.x = std::min(Bar.x, FinishTargetRect.x);
		Visible.w = std::max(Bar.w, FinishTargetRect.w);
		Visible.h = std::max(Bar.h, FinishTargetRect.y + FinishTargetRect.h - Bar.y);
	}
	const auto Scope = GameClient()->m_HudEditor.BeginTransform(EHudEditorElement::MediaIsland, Anchor, Visible, QmHudEditor::EHorizontalPlacement::TransformOrigin);
	const SRestoreHudTransform RestoreTransform{GameClient()->m_HudEditor, Scope};
	m_MediaIslandLastVisibleRect = Scope.m_VisibleRect;
	m_MediaIslandLastVisibleRectValid = true;
	m_MainIslandAnchor = QmLyricsHudAnchor(Bar, Anchor, Scope.m_TargetRect);
	m_MainIslandAnchorValid = true;
	const float Y = Bar.y + PlayerHeight - RaceHeight * 0.5f;
	const float Opacity = g_Config.m_QmHudIslandBgOpacity / 100.0f;
	const ColorRGBA Panel = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_QmHudIslandBgColor));
	const ColorRGBA Accent(0.65f, 0.72f, 1.0f, 1);
	const ColorRGBA Muted(0.72f, 0.74f, 0.81f, 1);
	const auto OldColor = TextRender()->GetTextColor();
	const float Radius = std::min(H * 0.5f, 6.3f + Open * 2.6f);

	AnimState.m_LayoutInitialized = true;
	if(RenderFinish)
	{
		float TransformedScreenX0, TransformedScreenY0, TransformedScreenX1, TransformedScreenY1;
		Graphics()->GetScreen(&TransformedScreenX0, &TransformedScreenY0, &TransformedScreenX1, &TransformedScreenY1);
		FinishTargetRect.x = std::clamp(FinishTargetRect.x, TransformedScreenX0 + FinishShadowPadding,
			std::max(TransformedScreenX0 + FinishShadowPadding, TransformedScreenX1 - FinishShadowPadding - FinishTargetRect.w));
		const auto FinishMorphPose = AnimState.m_FinishSummaryMorph.Update(FinishId, Now / static_cast<double>(time_freq()),
			ShowFinish, Bar, Radius, FinishTargetRect, MotionLevel);
		const bool RenderFinishActive = pFinishSnapshot && FinishMorphPose.m_Active;
		AnimState.m_FinishSummaryProgress = RenderFinishActive ? 1.0f : 0.0f;
		vec2 FinishVelocity{};
		const int FinishClientId = GameClient()->m_aLocalIds[g_Config.m_ClDummy];
		if(RenderFinishActive && FinishClientId >= 0 && FinishClientId < MAX_CLIENTS && !GameClient()->m_Snap.m_SpecInfo.m_Active &&
			GameClient()->m_Snap.m_aCharacters[FinishClientId].m_Active)
		{
			if(GameClient()->m_aClients[FinishClientId].m_IsPredictedLocal)
			{
				const auto &Player = GameClient()->m_aClients[FinishClientId];
				FinishVelocity = Player.m_Predicted.m_Pos - Player.m_PrevPredicted.m_Pos;
			}
			else
			{
				const auto &Character = GameClient()->m_Snap.m_aCharacters[FinishClientId];
				const int64_t Ticks = std::max<int64_t>(1, qm_race_timing::TickDifference(Client()->GameTick(g_Config.m_ClDummy), Client()->PrevGameTick(g_Config.m_ClDummy)));
				const float DeltaX = static_cast<float>(static_cast<int64_t>(Character.m_Cur.m_X) - Character.m_Prev.m_X);
				const float DeltaY = static_cast<float>(static_cast<int64_t>(Character.m_Cur.m_Y) - Character.m_Prev.m_Y);
				FinishVelocity = vec2(DeltaX, DeltaY) / static_cast<float>(Ticks);
			}
		}
		AnimState.m_FinishSummaryMotion.Update(RenderFinishActive ? pFinishSnapshot->m_Id : 0,
			Now / static_cast<double>(time_freq()), ShowFinish, FinishMorphPose.m_TiltBlend, FinishVelocity, MotionLevel);
		const bool UseFinish3DSurface = RenderFinishActive && Graphics()->IsRenderTargetSupported() && FinishMorphPose.m_HeightReached &&
						(!FinishMorphPose.m_Closing || FinishMorphPose.m_TiltBlend > 0.001f || FinishMorphPose.m_CardContentAlpha > 0.001f);
		const bool FinishFullyExpanded = ShowFinish && FinishMorphPose.m_HeightReached;
		if(RenderFinishActive)
		{
			const auto &Card = FinishMorphPose.m_Rect;
			m_MainIslandAnchor = QmLyricsHudAnchor(Card, Anchor, Scope.m_TargetRect);
			const float Black = FinishMorphPose.m_BlackMix;
			const ColorRGBA Background(Panel.r * (1 - Black), Panel.g * (1 - Black), Panel.b * (1 - Black), mix(Opacity, 1.0f, Black));
			if(!UseFinish3DSurface)
				DrawSmoothRoundedRect(Graphics(), Card.x, Card.y, Card.w, Card.h, FinishMorphPose.m_Radius, Background);
			const auto PrevFlags = TextRender()->GetRenderFlags();
			const auto PrevOutlineColor = TextRender()->GetTextOutlineColor();
			qm_finish_summary::SSurfaceStyle Style;
			Style.m_Alpha = UseFinish3DSurface ? 1.0f : FinishMorphPose.m_CardContentAlpha;
			Style.m_ContentAlpha = UseFinish3DSurface ? FinishMorphPose.m_CardContentAlpha : 1.0f;
			Style.m_TiltX = UseFinish3DSurface ? AnimState.m_FinishSummaryMotion.TiltX() * FinishMorphPose.m_TiltBlend : 0.0f;
			Style.m_TiltY = UseFinish3DSurface ? AnimState.m_FinishSummaryMotion.TiltY() * FinishMorphPose.m_TiltBlend : 0.0f;
			Style.m_Radius = FinishMorphPose.m_Radius;
			Style.m_DrawBackground = UseFinish3DSurface;
			Style.m_Closing = false;
			Style.m_MorphState.m_SeqTime = FinishMorphPose.m_SeqTime;
			Style.m_MorphState.m_WidthExpandStarted = FinishMorphPose.m_WidthExpandStarted;
			Style.m_MorphState.m_HeightReached = FinishMorphPose.m_HeightReached;
			Style.m_MorphState.m_BaseIslandHeight = Bar.h;
			Style.m_CoverTexture = GameClient()->m_FinishSummary.CoverTexture();
			Style.m_Backdrop = MediaIslandBlurBackdrop();
			Style.m_ScreenRect = {TransformedScreenX0, TransformedScreenY0, TransformedScreenX1 - TransformedScreenX0, TransformedScreenY1 - TransformedScreenY0};
			Style.m_BackgroundColor = Background;
			const bool ContentComplete = m_FinishSummarySurface.Render(*Graphics(), *TextRender(), *RenderTools(), FinishMorphPose.m_Rect,
				*pFinishSnapshot, GameClient()->m_FinishSummary.TeeRenderInfo(), AnimState.m_FinishSummaryContent, Style,
				Now / static_cast<double>(time_freq()), FinishFullyExpanded, MotionLevel);
			GameClient()->m_FinishSummary.SetExpanded(FinishFullyExpanded && ContentComplete);
			TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
			TextRender()->TextColor(OldColor);
			TextRender()->TextOutlineColor(PrevOutlineColor);
			TextRender()->SetRenderFlags(PrevFlags);
			return;
		}
	}
	// Use the same transformed pixel grid for the shell and the halo during expansion.
	float GlowX0, GlowY0, GlowX1, GlowY1;
	Graphics()->GetScreen(&GlowX0, &GlowY0, &GlowX1, &GlowY1);
	const float IslandPixel = std::min(std::abs(GlowX1 - GlowX0) / std::max(1, Graphics()->ScreenWidth()),
		std::abs(GlowY1 - GlowY0) / std::max(1, Graphics()->ScreenHeight()));
	SRoundedGlowParams Glow;
	Glow.m_PixelSize = IslandPixel;
	Glow.m_Radius = Radius;
	Glow.m_Spread = 2.6f;
	Glow.m_Falloff = 2.0f;
	Glow.m_Corners = Scope.m_Corners;
	DrawRoundedSurfaceGlow(Graphics(), Bar, Accent.WithAlpha(0.17f * Opacity), Glow);
	SRoundedSurfaceParams Shell;
	Shell.m_Radius = Radius;
	Shell.m_PixelSize = IslandPixel;
	Shell.m_BorderWidth = std::max(0.35f, IslandPixel);
	Shell.m_Corners = Scope.m_Corners;
	if(!DrawRoundedSurface(Graphics(), Bar, Panel.WithAlpha(Opacity * 0.95f), ColorRGBA(1, 1, 1, 0.18f * Opacity), Shell))
		DrawSmoothRoundedRect(Graphics(), Bar.x, Bar.y, Width, H, Radius, Panel.WithAlpha(Opacity), Scope.m_Corners);

	if(LastBubble && !ExpandedVoteOnly)
	{
		const auto &Message = GameClient()->m_IslandMessages.Current();
		const float Enter = MotionLevel ? std::clamp((time_get() - Message.m_Start) / (0.20f * time_freq()), 0.0f, 1.0f) : 1.0f;
		const float BubbleWidth = std::clamp(TextRender()->TextWidth(4.5f, g_Config.m_QmNotifyWhenLastText) + 22.0f, 34.0f, 120.0f);
		const float Offset = (VoteOnly ? 12.0f : 0.0f) + 2.0f - 6.0f * (1.0f - Enter) * (1.0f - Enter);
		const CUIRect Bubble{Bar.x + (Width - BubbleWidth) * 0.5f, Bar.y + Bar.h + Offset, BubbleWidth, 11.0f};
		QmRenderIslandMessage(*Graphics(), *TextRender(), *Ui(), {Bubble, 5.5f, 0.0f, Opacity}, false, Message, m_QqIcon);
		m_MessageSurfaceDrawn = true;
	}
	const auto DrawVote = [&](float RowY) {
		qm_island_vote::SVoteRenderInput Input = Vote;
		const auto &Binds = GameClient()->m_Binds;
		if(AnimState.m_VoteBindRevision != Binds.Revision())
		{
			Binds.GetKey("vote yes", AnimState.m_aVoteYesKey, sizeof(AnimState.m_aVoteYesKey));
			Binds.GetKey("vote no", AnimState.m_aVoteNoKey, sizeof(AnimState.m_aVoteNoKey));
			AnimState.m_VoteBindRevision = Binds.Revision();
		}
		Input.m_pYesKey = AnimState.m_aVoteYesKey;
		Input.m_pNoKey = AnimState.m_aVoteNoKey;
		Input.m_pDescription = AnimState.m_aVoteDescription;
		Input.m_pReason = AnimState.m_aVoteReason;
		Input.m_ShowTopDivider = RowY > Bar.y;
		Input.m_Scale = QmHudMediaIslandDesignScale;
		qm_island_vote::Render(*Graphics(), *TextRender(), {Bar.x, RowY, Width, VoteHeight}, Input);
		const auto &Offer = ExRunAlerts::Offer;
		if(Offer.Pending() && Voting.IsVoting())
		{
			char aKey[64], aPrompt[160];
			const CBindSlot Bound = QmLookupCommandBind(Binds, "ex_save_team");
			if(Bound.m_Key)
				Binds.GetKeyBindName(Bound.m_Key, Bound.m_ModifierMask, aKey, sizeof(aKey));
			else
				str_copy(aKey, Offer.m_DefaultKey ? "F6" : "Tab");
			str_format(aPrompt, sizeof(aPrompt), "%s   %s", aKey, Localize("Save team"));
			const float PromptWidth = TextRender()->TextWidth(4.5f, aPrompt) + 14.0f;
			const float Offset = (CompactVoteOnly ? 15.0f : 2.0f) + (LastBubble ? 13.0f : 0.0f);
			const CUIRect Prompt{Bar.x + (Width - PromptWidth) * 0.5f, Bar.y + Bar.h + Offset, PromptWidth, 11.0f};
			Prompt.Draw(ColorRGBA(0.03f, 0.06f, 0.10f, 0.96f * Vote.m_Alpha), IGraphics::CORNER_ALL, 5.5f);
			TextRender()->TextColor(ColorRGBA(0.45f, 1.0f, 0.8f, Vote.m_Alpha));
			Ui()->DoLabel(&Prompt, aPrompt, 4.5f, TEXTALIGN_MC);
			TextRender()->TextColor(TextRender()->DefaultTextColor());
		}
		if(CompactVoteOnly)
		{
			const vec2 Center(Bar.x + 8.0f, Bar.y + Bar.h * 0.5f);
			const auto Color = Vote.m_SecondsLeft <= 5 ? ColorRGBA(1.0f, 0.48f, 0.53f, 1.0f) : Accent;
			DrawMediaIslandArcGeometry(Graphics(), Center, 3.45f, 0.65f, 1.0f, Color.WithAlpha(0.18f * Vote.m_Alpha));
			DrawMediaIslandArcGeometry(Graphics(), Center, 3.45f, 0.65f, Voting.RemainingFraction(), Color.WithAlpha(Vote.m_Alpha));
		}
	};
	if(VoteOnly)
	{
		DrawVote(Bar.y);
		m_MessageSurfaceDrawn = true;
		return;
	}

	const auto Text = [&](float Left, float Center, float Size, float Available, const char *pValue, ColorRGBA Color) {
		if(Available < Size || !pValue[0] || Color.a <= 0.001f)
			return;
		CTextCursor Cursor;
		Cursor.m_FontSize = Size;
		Cursor.m_LineWidth = TextRender()->TextWidth(Size, pValue) <= Available ? -1.0f : Available;
		Cursor.m_Flags = TEXTFLAG_RENDER | TEXTFLAG_ELLIPSIS_AT_END;
		Cursor.SetPosition(vec2(Left, Center - Size * 0.5f));
		TextRender()->TextColor(Color);
		TextRender()->TextEx(&Cursor, pValue);
	};
	const float Left = Bar.x + Pad;
	const float Right = Bar.x + Width - Pad;
	const float Reveal = std::clamp((Open - 0.60f) * 2.5f, 0.0f, 1.0f);
	const float Closed = std::clamp(1.0f - Open * 3.0f, 0.0f, 1.0f);
	const float GapToRace = RaceWidth > 0 ? Gap * 2 : 0;
	const float Available = std::max(0.0f, Width - Pad * 2 - RaceWidth - 21.0f - GapToRace);
	const float BarsX = Right - 6.0f - (RaceWidth + GapToRace) * (1.0f - Open);
	const float Inline = Media ? Closed * std::clamp(Available / 12.0f, 0.0f, 1.0f) : 0;
	const auto DrawMedia = [&]() {
		if(Media && Width >= 30.0f)
		{
			const float Size = 8.15f + Open * 5.0f;
			const float Mid = Bar.y + mix(RaceHeight * 0.5f, 9.3f, Open);
			const CUIRect Art{Left, Mid - Size * 0.5f, Size, Size};
			if(!DrawIslandArt(Graphics(), MediaState.m_AlbumArt, Art))
			{
				DrawSmoothRoundedRect(Graphics(), Art.x, Art.y, Size, Size, Size * 0.27f, Accent.WithAlpha(0.22f));
				Ui()->DrawQmIconAt(Left + Size * 0.22f, Mid - Size * 0.28f, Size * 0.56f, EQmIcon::MUSIC, FontIcons::FONT_ICON_MUSIC, Accent);
			}
			const float TitleX = Left + Size + Gap;
			if(Inline > 0.01f && Available > LineFont)
			{
				if(Lyric && !SwapSliceActive)
					DrawIslandLyric(*Graphics(), *TextRender(), {TitleX, Mid - 3.2f, Available, 6.4f}, pLine, LineFont,
						LyricsIslandColor.WithMultipliedAlpha(Inline), GameClient()->m_LyricsPresentation.Frame().m_Progress);
				else
					Text(TitleX, Mid, LineFont, Available, pLine, ColorRGBA(1, 1, 1, Inline));
			}
			const float Seconds = static_cast<float>(double(Now % (time_freq() * 60)) / time_freq());
			for(int i = 0; i < 4; ++i)
			{
				const float Level = MediaState.m_Playing && Motion ? 0.3f + 0.7f * std::abs(std::sin(Seconds * (5.1f + i * 1.7f) + i * 1.3f) * std::cos(Seconds * (2.3f + i * 0.9f))) : 0.18f;
				const float Height = std::max(0.95f, Level * 5.3f);
				DrawSmoothRoundedRect(Graphics(), BarsX + i * 1.67f, Mid - Height * 0.5f, 0.97f, Height, 0.48f, Accent.WithAlpha(std::max(Inline, Reveal)));
			}
			if(Reveal > 0.0f)
			{
				const float TextWidth = Right - TitleX - 10.0f;
				const char *pMeta = Lyric && m_MediaIslandFrameCache.m_aLyricsTranslation[0] ? m_MediaIslandFrameCache.m_aLyricsTranslation : MediaState.m_aArtist;
				const bool HasMeta = pMeta[0] && str_comp(pLine, pMeta) != 0;
				const float TitleY = Mid - (HasMeta ? 2.6f : 0.0f);
				if(Lyric && !SwapSliceActive)
					DrawIslandLyric(*Graphics(), *TextRender(), {TitleX, TitleY - 3.3f, TextWidth, 6.6f}, pLine, 5.3f,
						LyricsIslandColor.WithMultipliedAlpha(Reveal), GameClient()->m_LyricsPresentation.Frame().m_Progress);
				else
					Text(TitleX, TitleY, 5.3f, TextWidth, pLine, ColorRGBA(1, 1, 1, Reveal));
				if(HasMeta)
					Text(TitleX, Mid + 3.0f, 4.2f, TextWidth, pMeta, Muted.WithAlpha(Reveal));
				if(MediaState.m_DurationMs > 0)
				{
					// SMTC often reports a position only on play, pause or seek. Use the same clock as browser lyrics.
					const int64_t Position = MediaState.m_Playing ?
						QmSpotify::ExtrapolatePositionMs(MediaState.m_PositionMs, MediaState.m_PositionUpdatedTick, time(), time_freq(), MediaState.m_PlaybackRate) :
						MediaState.m_PositionMs;
					const float Played = std::clamp(float(Position) / MediaState.m_DurationMs, 0.0f, 1.0f);
					RenderProgressBar({Left + 1, Bar.y + 18, Width - Pad * 2 - 2, 0.95f}, Played, Accent.WithAlpha(Reveal), IGraphics::CORNER_ALL);
				}
			}
		}
		else if(ShowPlayer && !Media && Reveal > 0)
		{
			const float PercentWidth = TextRender()->TextWidth(5.0f, aPercent);
			const float Span = Right - Left - 4;
			Text(Left + 2, Bar.y + 6.0f, 5.0f, Span - (HasProgress ? PercentWidth + 4 : 0), Client()->GetCurrentMap(), ColorRGBA(1, 1, 1, Reveal));
			if(HasProgress)
			{
				Text(Right - 2 - PercentWidth, Bar.y + 6.0f, 5.0f, PercentWidth + 1, aPercent, Accent.WithAlpha(Reveal));
				RenderProgressBar({Left + 2, Bar.y + 10.5f, Span, 1.5f}, Fraction, Accent.WithAlpha(Reveal), IGraphics::CORNER_ALL);
			}
		}
	};
	float RowY = Bar.y + PlayerHeight;
	const auto DrawCountdowns = [&](float X) {
		for(int i = 0; i < CountdownInputCount; ++i)
		{
			const auto &Item = aCountdownInputs[i];
			const int Column = i % CountdownColumns;
			const int Count = std::min(CountdownColumns, CountdownInputCount - i + Column);
			const float Start = InlineCountdown ? X + Gap : Bar.x + (Width - Count * CountdownStep) * 0.5f;
			const vec2 Center(Start + Column * CountdownStep + 5.0f, InlineCountdown ? Y : RowY + 5.5f + 11.0f * (i / CountdownColumns));
			const auto Color = MediaIslandCountdownColor(Item.m_Type);
			if(ScoreboardExpanded)
			{
				const bool Mute = Item.m_Type == EHudMediaIslandCountdownType::MUTE;
				const int64_t Current = Mute ? Now : Item.m_Type == EHudMediaIslandCountdownType::SWAP ? Client()->GameTick(SwapDummy) : SwitchNow;
				const int64_t Rate = Mute ? time_freq() : std::max(1, TickSpeed);
				const int Seconds = static_cast<int>(std::clamp<int64_t>((Item.m_EndTick - Current + Rate - 1) / Rate, 0, 5999));
				char aRemaining[16];
				if(Seconds >= 60)
					str_format(aRemaining, sizeof(aRemaining), "%d:%02d", Seconds / 60, Seconds % 60);
				else
					str_format(aRemaining, sizeof(aRemaining), "%d", Seconds);
				const float Font = Seconds >= 600 ? 3.2f : 3.8f;
				TextRender()->TextColor(Color);
				TextRender()->Text(Center.x + 10.6f - TextRender()->TextWidth(Font, aRemaining) * 0.5f, Center.y - Font * 0.5f, Font, aRemaining, -1.0f);
				TextRender()->TextColor(OldColor);
			}
			DrawMediaIslandArcGeometry(Graphics(), Center, 3.95f, 0.65f, 1.0f, Color.WithAlpha(0.2f));
			DrawMediaIslandArcGeometry(Graphics(), Center, 3.95f, 0.65f, Item.m_Progress, Color);
			const auto Icon = MediaIslandCountdownIcon(Item.m_Type, Item.m_Completed, Item.m_SwapOutgoing);
			Ui()->DrawQmIcon({Center.x - 2.3f, Center.y - 2.3f, 4.6f, 4.6f}, Icon, MediaIslandCountdownFontIcon(Icon), Color);
		}
	};
	const auto DrawRace = [&]() {
		float X = Bar.x + (Width - RaceWidth) * 0.5f;
		if(Media)
			X += (Right - RaceWidth - X) * (1.0f - Open);
		if(Inline > 0 && RaceWidth > 0)
			DrawSmoothRoundedRect(Graphics(), X - Gap, Y - 2.25f, 0.4f, 4.5f, 0.2f, Muted.WithAlpha(0.35f * Inline));
		const auto Label = [&](const char *pText, ColorRGBA Color) {
			if(!pText[0])
				return;
			TextRender()->TextColor(Color);
			TextRender()->Text(X + Gap, Y - SmallFont * 0.5f, SmallFont, pText, -1.0f);
			X += Slot(pText);
		};
		if(Recording)
		{
			DrawSmoothCircle(Graphics(), vec2(X + 1, Y), 1.25f, ColorRGBA(1, 0.32f, 0.35f, 1));
			X += 5.0f;
		}
		if(ShowRoster || ShowTeam || ShowFrozenSummary)
			X -= Gap;
		if(ShowTeam)
			Label(aTeamBuf, Muted);
		if(ShowRoster)
		{
			SHudFrozenTeeLayout Team{{X + Gap, Y - Rows * IconSize * 0.5f, TeamWidth - Gap, Rows * IconSize}, IconSize, Columns, Rows};
			RenderFrozenRoster(FrozenInfo, Team, 1.0f, true);
			X += TeamWidth;
			Label(aExtra, Muted);
		}
		if(ShowFrozenSummary)
			Label(aFrozenSummaryBuf, Accent);
		if(ShowRoster || ShowTeam || ShowFrozenSummary)
			X += Gap;
		if(TimerCapsule.m_Visible)
		{
			TextRender()->TextColor(TimerCapsule.m_IsCritical ? ColorRGBA(1, 0.38f, 0.34f, TimerCapsule.m_Alpha) : ColorRGBA(1, 1, 1, 1));
			TextRender()->Text(X, Y - ClockFont * 0.5f, ClockFont, TimerCapsule.m_aText, -1.0f);
			X += TimeWidth;
		}
		if(aPace[0])
			Label(aPace, *Delta <= 0 ? ColorRGBA(0.38f, 0.94f, 0.72f, 1) : ColorRGBA(1, 0.51f, 0.55f, 1));
		Label(aCheckpointBuf, Muted);
		if(Media || !Expand)
			Label(aPercent, Accent);
		if(ShowSpectator)
		{
			TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
			TextRender()->TextColor(Muted);
			TextRender()->Text(X + Gap, Y - SmallFont * 0.5f, SmallFont, FontIcons::FONT_ICON_EYE, -1.0f);
			TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
			X += 7.0f;
			Label(aSpectatorBuf, Muted);
		}
		if(ShowLocalTime)
			Label(aTimeBuf, Muted);
		TextRender()->TextColor(OldColor);
		if(InlineCountdown)
			DrawCountdowns(X);
	};

	// Expanded media has a race row of its own. Only the top row rolls away.
	const bool SeparateRace = Open > 0.99f;
	const auto DrawHeader = [&](float, float, float) {
		DrawMedia();
		if(!SeparateRace)
			DrawRace();
	};
	if(SwapSliceActive)
	{
		const CUIRect HeaderRect{Bar.x, Bar.y, Width, SeparateRace ? PlayerHeight - RaceHeight : PlayerHeight};
		const auto Tee = [&](int Id, const char *pName) -> const CTeeRenderInfo * {
			if(!QmHudHasClientTarget(Id) || !GameClient()->m_aClients[Id].m_Active || str_comp(GameClient()->m_aClients[Id].m_aName, pName) != 0)
				return nullptr;
			return &GameClient()->m_aClients[Id].m_RenderInfo;
		};
		qm_island_swap::SSwapRenderInput Input;
		Input.m_pRequesterName = Slice.m_aFromName;
		Input.m_pTargetName = Slice.m_aToName;
		Input.m_pRequesterTee = Tee(Slice.m_FromClientId, Slice.m_aFromName);
		Input.m_pTargetTee = Tee(Slice.m_ToClientId, Slice.m_aToName);
		Input.m_SecondsLeft = Request.m_Lifecycle.m_SecondsLeft;
		Input.m_ShowTime = ScoreboardExpanded;
		Input.m_ElapsedSeconds = Slice.m_Elapsed;
		Input.m_Closing = Slice.m_CloseStart != 0;
		Input.m_CloseProgress = CloseProgress;
		Input.m_Alpha = 1.0f;
		Input.m_MotionLevel = MotionLevel;
		qm_island_swap::RenderSliceRoll(*Graphics(), *TextRender(), *RenderTools(), HeaderRect, QmHudMediaIslandDesignScale, Input, DrawHeader);
	}
	else
		DrawHeader(1.0f, Bar.x, Bar.x + Width);
	if(SeparateRace)
		DrawRace();
	if(CountdownInputCount && !InlineCountdown)
	{
		DrawCountdowns(0.0f);
		RowY += CountdownHeight;
	}

	if(InlineMessage)
	{
		const CUIRect Row{Bar.x + 2.0f, RowY + 0.5f, Width - 4.0f, MessageHeight - 2.0f};
		const float Alpha = m_MessageMotion.Layout(Bar, m_Height).m_ContentAlpha;
		QmRenderIslandMessage(*Graphics(), *TextRender(), *Ui(), {Row, 5.0f, 0.0f, Alpha}, true, GameClient()->m_IslandMessages.Current(), m_QqIcon);
		m_MessageSurfaceDrawn = true;
	}
	TextRender()->TextColor(OldColor);
}

void CHud::RenderPlayerState(const int ClientId)
{
	CQmPlayerStateHudBounds VisibleBounds;
	const auto RenderStatusIcon = [&](int QuadOffset, float X, float Y) {
		Graphics()->RenderQuadContainerAsSprite(m_HudQuadContainerIndex, QuadOffset, X, Y);
		VisibleBounds.AddRect({X, Y, 12.0f, 12.0f});
	};
	Graphics()->SetColor(1.f, 1.f, 1.f, 1.f);
	const bool FastPracticeParticipant = GameClient()->m_FastPractice.IsPracticeParticipant(ClientId);

	// pCharacter contains the predicted character for local players or the last snap for players who are spectated
	CCharacterCore *pCharacter = &GameClient()->m_aClients[ClientId].m_Predicted;
	CNetObj_Character *pPlayer = &GameClient()->m_aClients[ClientId].m_RenderCur;
	int TotalJumpsToDisplay = 0;
	if(g_Config.m_ClShowhudJumpsIndicator)
	{
		int AvailableJumpsToDisplay;
		if(GameClient()->m_Snap.m_aCharacters[ClientId].m_HasExtendedDisplayInfo)
		{
			const bool Grounded = Collision()->IsOnGround(vec2(pPlayer->m_X, pPlayer->m_Y), CCharacterCore::PhysicalSize());
			int UsedJumps = pCharacter->m_JumpedTotal;
			if(pCharacter->m_Jumps > 1)
			{
				UsedJumps += !Grounded;
			}
			else if(pCharacter->m_Jumps == 1)
			{
				// If the player has only one jump, each jump is the last one
				UsedJumps = pPlayer->m_Jumped & 2;
			}
			else if(pCharacter->m_Jumps == -1)
			{
				// The player has only one ground jump
				UsedJumps = !Grounded;
			}

			if(pCharacter->m_EndlessJump && UsedJumps >= absolute(pCharacter->m_Jumps))
			{
				UsedJumps = absolute(pCharacter->m_Jumps) - 1;
			}

			int UnusedJumps = absolute(pCharacter->m_Jumps) - UsedJumps;
			if(!(pPlayer->m_Jumped & 2) && UnusedJumps <= 0)
			{
				// In some edge cases when the player just got another number of jumps, UnusedJumps is not correct
				UnusedJumps = 1;
			}
			TotalJumpsToDisplay = std::clamp(absolute(pCharacter->m_Jumps), 0, 10);
			AvailableJumpsToDisplay = std::clamp(UnusedJumps, 0, TotalJumpsToDisplay);
		}
		else
		{
			// 服务器下发的跳跃数可能越界，直接当绘制数量会越界读取 quad。
			TotalJumpsToDisplay = AvailableJumpsToDisplay = std::clamp(absolute(GameClient()->m_Snap.m_aCharacters[ClientId].m_ExtendedData.m_Jumps), 0, 10);
		}

		// render available and used jumps
		int JumpsOffsetY = ((GameClient()->m_GameInfo.m_HudHealthArmor && g_Config.m_ClShowhudHealthAmmo ? 24 : 0) +
				    (GameClient()->m_GameInfo.m_HudAmmo && g_Config.m_ClShowhudHealthAmmo ? 12 : 0));
		VisibleBounds.AddRect({5.0f, 29.0f + JumpsOffsetY, TotalJumpsToDisplay * 12.0f, 12.0f});
		if(JumpsOffsetY > 0)
		{
			Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudAirjump);
			Graphics()->RenderQuadContainerEx(m_HudQuadContainerIndex, m_AirjumpOffset, AvailableJumpsToDisplay, 0, JumpsOffsetY);
			Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudAirjumpEmpty);
			Graphics()->RenderQuadContainerEx(m_HudQuadContainerIndex, m_AirjumpEmptyOffset + AvailableJumpsToDisplay, TotalJumpsToDisplay - AvailableJumpsToDisplay, 0, JumpsOffsetY);
		}
		else
		{
			Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudAirjump);
			Graphics()->RenderQuadContainer(m_HudQuadContainerIndex, m_AirjumpOffset, AvailableJumpsToDisplay);
			Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudAirjumpEmpty);
			Graphics()->RenderQuadContainer(m_HudQuadContainerIndex, m_AirjumpEmptyOffset + AvailableJumpsToDisplay, TotalJumpsToDisplay - AvailableJumpsToDisplay);
		}
	}

	float x = 5 + 12;
	float y = (5 + 12 + (GameClient()->m_GameInfo.m_HudHealthArmor && g_Config.m_ClShowhudHealthAmmo ? 24 : 0) +
		   (GameClient()->m_GameInfo.m_HudAmmo && g_Config.m_ClShowhudHealthAmmo ? 12 : 0));

	// render weapons
	{
		constexpr float aWeaponWidth[NUM_WEAPONS] = {16, 12, 12, 12, 12, 12};
		constexpr float aWeaponInitialOffset[NUM_WEAPONS] = {-3, -4, -1, -1, -2, -4};
		std::array<qm_hud_weapon_bar::SWeaponTarget, NUM_WEAPONS> aWeaponTargets{};
		float WeaponLayoutX = x;
		bool InitialOffsetAdded = false;
		for(int Weapon = 0; Weapon < NUM_WEAPONS; ++Weapon)
		{
			if(!pCharacter->m_aWeapons[Weapon].m_Got)
				continue;
			if(!InitialOffsetAdded)
			{
				WeaponLayoutX += aWeaponInitialOffset[Weapon];
				InitialOffsetAdded = true;
			}
			aWeaponTargets[Weapon] = {true, WeaponLayoutX};
			WeaponLayoutX += aWeaponWidth[Weapon];
		}

		const float Dt = std::clamp(GameClient()->UiRuntimeV2()->FrameClock().m_RenderDt, 0.0f, qm_hud_weapon_bar::MAX_FRAME_DT);
		m_WeaponBarAnim.Update(ClientId, pPlayer->m_Weapon, aWeaponTargets, g_Config.m_QmUiMotionLevel, Dt);
		VisibleBounds.AddWeaponBar(m_WeaponBarAnim, y, m_aWeaponHudSize);
		const int ActiveWeapon = m_WeaponBarAnim.ActiveWeapon();
		const auto RenderWeapon = [&](int Weapon) {
			const auto &Slot = m_WeaponBarAnim.Slot(Weapon);
			if(Slot.m_Alpha <= 0.0f)
				return;
			Graphics()->SetColor(1.0f, 1.0f, 1.0f, Slot.m_Alpha);
			Graphics()->TextureSet(GameClient()->m_GameSkin.m_aSpritePickupWeapons[Weapon]);
			Graphics()->RenderQuadContainerAsSprite(m_HudQuadContainerIndex, m_aWeaponOffset[Weapon], Slot.m_PosX, y, Slot.m_Scale, Slot.m_Scale);
		};

		Graphics()->QuadsSetRotation(pi * 7 / 4);
		for(int Weapon = 0; Weapon < NUM_WEAPONS; ++Weapon)
		{
			if(Weapon != ActiveWeapon)
				RenderWeapon(Weapon);
		}
		if(ActiveWeapon >= 0)
			RenderWeapon(ActiveWeapon);
		Graphics()->QuadsSetRotation(0);
		Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
		x = WeaponLayoutX;

		if(pCharacter->m_aWeapons[WEAPON_NINJA].m_Got)
		{
			const int DurationTicks = g_pData->m_Weapons.m_Ninja.m_Duration * Client()->GameTickSpeed() / 1000;
			const int64_t EndTick = static_cast<int64_t>(pCharacter->m_Ninja.m_ActivationTick) + DurationTicks;
			const float NinjaProgress = QmHudNinjaProgress(EndTick, Client()->GameTick(g_Config.m_ClDummy), DurationTicks);
			if(NinjaProgress > 0.0f && GameClient()->m_Snap.m_aCharacters[ClientId].m_HasExtendedDisplayInfo)
			{
				RenderNinjaBarPos(x, y - 12, 6.f, 24.f, NinjaProgress);
				VisibleBounds.AddRect({x, y - 12.0f, 6.0f, 24.0f});
			}
		}
	}

	// render capabilities
	x = 5;
	y += 12;
	if(TotalJumpsToDisplay > 0)
	{
		y += 12;
	}
	bool HasCapabilities = false;
	if(pCharacter->m_EndlessJump)
	{
		HasCapabilities = true;
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudEndlessJump);
		RenderStatusIcon(m_EndlessJumpOffset, x, y);
		x += 12;
	}
	if(pCharacter->m_EndlessHook)
	{
		HasCapabilities = true;
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudEndlessHook);
		RenderStatusIcon(m_EndlessHookOffset, x, y);
		x += 12;
	}
	if(pCharacter->m_Jetpack)
	{
		HasCapabilities = true;
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudJetpack);
		RenderStatusIcon(m_JetpackOffset, x, y);
		x += 12;
	}
	if(pCharacter->m_HasTelegunGun && pCharacter->m_aWeapons[WEAPON_GUN].m_Got)
	{
		HasCapabilities = true;
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudTeleportGun);
		RenderStatusIcon(m_TeleportGunOffset, x, y);
		x += 12;
	}
	if(pCharacter->m_HasTelegunGrenade && pCharacter->m_aWeapons[WEAPON_GRENADE].m_Got)
	{
		HasCapabilities = true;
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudTeleportGrenade);
		RenderStatusIcon(m_TeleportGrenadeOffset, x, y);
		x += 12;
	}
	if(pCharacter->m_HasTelegunLaser && pCharacter->m_aWeapons[WEAPON_LASER].m_Got)
	{
		HasCapabilities = true;
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudTeleportLaser);
		RenderStatusIcon(m_TeleportLaserOffset, x, y);
	}

	// render prohibited capabilities
	x = 5;
	if(HasCapabilities)
	{
		y += 12;
	}
	bool HasProhibitedCapabilities = false;
	if(pCharacter->m_Solo)
	{
		HasProhibitedCapabilities = true;
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudSolo);
		RenderStatusIcon(m_SoloOffset, x, y);
		x += 12;
	}
	if(pCharacter->m_CollisionDisabled)
	{
		HasProhibitedCapabilities = true;
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudCollisionDisabled);
		RenderStatusIcon(m_CollisionDisabledOffset, x, y);
		x += 12;
	}
	if(pCharacter->m_HookHitDisabled)
	{
		HasProhibitedCapabilities = true;
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudHookHitDisabled);
		RenderStatusIcon(m_HookHitDisabledOffset, x, y);
		x += 12;
	}
	if(pCharacter->m_HammerHitDisabled)
	{
		HasProhibitedCapabilities = true;
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudHammerHitDisabled);
		RenderStatusIcon(m_HammerHitDisabledOffset, x, y);
		x += 12;
	}
	if((pCharacter->m_GrenadeHitDisabled && pCharacter->m_HasTelegunGun && pCharacter->m_aWeapons[WEAPON_GUN].m_Got))
	{
		HasProhibitedCapabilities = true;
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudGunHitDisabled);
		RenderStatusIcon(m_LaserHitDisabledOffset, x, y);
		x += 12;
	}
	if((pCharacter->m_ShotgunHitDisabled && pCharacter->m_aWeapons[WEAPON_SHOTGUN].m_Got))
	{
		HasProhibitedCapabilities = true;
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudShotgunHitDisabled);
		RenderStatusIcon(m_ShotgunHitDisabledOffset, x, y);
		x += 12;
	}
	if((pCharacter->m_GrenadeHitDisabled && pCharacter->m_aWeapons[WEAPON_GRENADE].m_Got))
	{
		HasProhibitedCapabilities = true;
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudGrenadeHitDisabled);
		RenderStatusIcon(m_GrenadeHitDisabledOffset, x, y);
		x += 12;
	}
	if((pCharacter->m_LaserHitDisabled && pCharacter->m_aWeapons[WEAPON_LASER].m_Got))
	{
		HasProhibitedCapabilities = true;
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudLaserHitDisabled);
		RenderStatusIcon(m_LaserHitDisabledOffset, x, y);
	}

	// render dummy actions and freeze state
	x = 5;
	if(HasProhibitedCapabilities)
	{
		y += 12;
	}
	if(GameClient()->m_Snap.m_aCharacters[ClientId].m_HasExtendedDisplayInfo && GameClient()->m_Snap.m_aCharacters[ClientId].m_ExtendedData.m_Flags & CHARACTERFLAG_LOCK_MODE)
	{
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudLockMode);
		RenderStatusIcon(m_LockModeOffset, x, y);
		x += 12;
	}
	if((GameClient()->m_Snap.m_aCharacters[ClientId].m_HasExtendedDisplayInfo && GameClient()->m_Snap.m_aCharacters[ClientId].m_ExtendedData.m_Flags & CHARACTERFLAG_PRACTICE_MODE) || FastPracticeParticipant)
	{
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudPracticeMode);
		RenderStatusIcon(m_PracticeModeOffset, x, y);
		x += 12;
	}
	if(GameClient()->m_Snap.m_aCharacters[ClientId].m_HasExtendedDisplayInfo && GameClient()->m_Snap.m_aCharacters[ClientId].m_ExtendedData.m_Flags & CHARACTERFLAG_TEAM0_MODE)
	{
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudTeam0Mode);
		RenderStatusIcon(m_Team0ModeOffset, x, y);
		x += 12;
	}
	if(pCharacter->m_DeepFrozen)
	{
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudDeepFrozen);
		RenderStatusIcon(m_DeepFrozenOffset, x, y);
		x += 12;
	}
	if(pCharacter->m_LiveFrozen)
	{
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudLiveFrozen);
		RenderStatusIcon(m_LiveFrozenOffset, x, y);
	}

	// 编辑边界按玩家状态的内容范围计算，武器栏使用稳态位置和尺寸。
	GameClient()->m_HudEditor.UpdateVisibleRect(EHudEditorElement::HudPlayerState, VisibleBounds.Rect());
}

void CHud::RenderNinjaBarPos(const float x, float y, const float Width, const float Height, float Progress, const float Alpha)
{
	Progress = std::clamp(Progress, 0.0f, 1.0f);

	// what percentage of the end pieces is used for the progress indicator and how much is the rest
	// half of the ends are used for the progress display
	const float RestPct = 0.5f;
	const float ProgPct = 0.5f;

	const float EndHeight = Width; // to keep the correct scale - the width of the sprite is as long as the height
	const float BarWidth = Width;
	const float WholeBarHeight = Height;
	const float MiddleBarHeight = WholeBarHeight - (EndHeight * 2.0f);
	const float EndProgressHeight = EndHeight * ProgPct;
	const float EndRestHeight = EndHeight * RestPct;
	const float ProgressBarHeight = WholeBarHeight - (EndProgressHeight * 2.0f);
	const float EndProgressProportion = EndProgressHeight / ProgressBarHeight;
	const float MiddleProgressProportion = MiddleBarHeight / ProgressBarHeight;

	// beginning piece
	float BeginningPieceProgress = 1;
	if(Progress <= 1)
	{
		if(Progress <= (EndProgressProportion + MiddleProgressProportion))
		{
			BeginningPieceProgress = 0;
		}
		else
		{
			BeginningPieceProgress = (Progress - EndProgressProportion - MiddleProgressProportion) / EndProgressProportion;
		}
	}
	// empty
	Graphics()->WrapClamp();
	Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudNinjaBarEmptyRight);
	Graphics()->QuadsBegin();
	Graphics()->SetColor(1.f, 1.f, 1.f, Alpha);
	// Subset: btm_r, top_r, top_m, btm_m | it is mirrored on the horizontal axe and rotated 90 degrees counterclockwise
	Graphics()->QuadsSetSubsetFree(1, 1, 1, 0, ProgPct - ProgPct * (1.0f - BeginningPieceProgress), 0, ProgPct - ProgPct * (1.0f - BeginningPieceProgress), 1);
	IGraphics::CQuadItem QuadEmptyBeginning(x, y, BarWidth, EndRestHeight + EndProgressHeight * (1.0f - BeginningPieceProgress));
	Graphics()->QuadsDrawTL(&QuadEmptyBeginning, 1);
	Graphics()->QuadsEnd();
	// full
	if(BeginningPieceProgress > 0.0f)
	{
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudNinjaBarFullLeft);
		Graphics()->QuadsBegin();
		Graphics()->SetColor(1.f, 1.f, 1.f, Alpha);
		// Subset: btm_m, top_m, top_r, btm_r | it is rotated 90 degrees clockwise
		Graphics()->QuadsSetSubsetFree(RestPct + ProgPct * (1.0f - BeginningPieceProgress), 1, RestPct + ProgPct * (1.0f - BeginningPieceProgress), 0, 1, 0, 1, 1);
		IGraphics::CQuadItem QuadFullBeginning(x, y + (EndRestHeight + EndProgressHeight * (1.0f - BeginningPieceProgress)), BarWidth, EndProgressHeight * BeginningPieceProgress);
		Graphics()->QuadsDrawTL(&QuadFullBeginning, 1);
		Graphics()->QuadsEnd();
	}

	// middle piece
	y += EndHeight;

	float MiddlePieceProgress = 1;
	if(Progress <= EndProgressProportion + MiddleProgressProportion)
	{
		if(Progress <= EndProgressProportion)
		{
			MiddlePieceProgress = 0;
		}
		else
		{
			MiddlePieceProgress = (Progress - EndProgressProportion) / MiddleProgressProportion;
		}
	}

	const float FullMiddleBarHeight = MiddleBarHeight * MiddlePieceProgress;
	const float EmptyMiddleBarHeight = MiddleBarHeight - FullMiddleBarHeight;

	// empty ninja bar
	if(EmptyMiddleBarHeight > 0.0f)
	{
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudNinjaBarEmpty);
		Graphics()->QuadsBegin();
		Graphics()->SetColor(1.f, 1.f, 1.f, Alpha);
		// select the middle portion of the sprite so we don't get edge bleeding
		if(EmptyMiddleBarHeight <= EndHeight)
		{
			// prevent pixel puree, select only a small slice
			// Subset: btm_r, top_r, top_m, btm_m | it is mirrored on the horizontal axe and rotated 90 degrees counterclockwise
			Graphics()->QuadsSetSubsetFree(1, 1, 1, 0, 1.0f - (EmptyMiddleBarHeight / EndHeight), 0, 1.0f - (EmptyMiddleBarHeight / EndHeight), 1);
		}
		else
		{
			// Subset: btm_r, top_r, top_l, btm_l | it is mirrored on the horizontal axe and rotated 90 degrees counterclockwise
			Graphics()->QuadsSetSubsetFree(1, 1, 1, 0, 0, 0, 0, 1);
		}
		IGraphics::CQuadItem QuadEmpty(x, y, BarWidth, EmptyMiddleBarHeight);
		Graphics()->QuadsDrawTL(&QuadEmpty, 1);
		Graphics()->QuadsEnd();
	}

	// full ninja bar
	Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudNinjaBarFull);
	Graphics()->QuadsBegin();
	Graphics()->SetColor(1.f, 1.f, 1.f, Alpha);
	// select the middle portion of the sprite so we don't get edge bleeding
	if(FullMiddleBarHeight <= EndHeight)
	{
		// prevent pixel puree, select only a small slice
		// Subset: btm_m, top_m, top_r, btm_r | it is rotated 90 degrees clockwise
		Graphics()->QuadsSetSubsetFree(1.0f - (FullMiddleBarHeight / EndHeight), 1, 1.0f - (FullMiddleBarHeight / EndHeight), 0, 1, 0, 1, 1);
	}
	else
	{
		// Subset: btm_l, top_l, top_r, btm_r | it is rotated 90 degrees clockwise
		Graphics()->QuadsSetSubsetFree(0, 1, 0, 0, 1, 0, 1, 1);
	}
	IGraphics::CQuadItem QuadFull(x, y + EmptyMiddleBarHeight, BarWidth, FullMiddleBarHeight);
	Graphics()->QuadsDrawTL(&QuadFull, 1);
	Graphics()->QuadsEnd();

	// ending piece
	y += MiddleBarHeight;
	float EndingPieceProgress = 1;
	if(Progress <= EndProgressProportion)
	{
		EndingPieceProgress = Progress / EndProgressProportion;
	}
	// empty
	if(EndingPieceProgress < 1.0f)
	{
		Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudNinjaBarEmptyRight);
		Graphics()->QuadsBegin();
		Graphics()->SetColor(1.f, 1.f, 1.f, Alpha);
		// Subset: btm_l, top_l, top_m, btm_m | it is rotated 90 degrees clockwise
		Graphics()->QuadsSetSubsetFree(0, 1, 0, 0, ProgPct - ProgPct * EndingPieceProgress, 0, ProgPct - ProgPct * EndingPieceProgress, 1);
		IGraphics::CQuadItem QuadEmptyEnding(x, y, BarWidth, EndProgressHeight * (1.0f - EndingPieceProgress));
		Graphics()->QuadsDrawTL(&QuadEmptyEnding, 1);
		Graphics()->QuadsEnd();
	}
	// full
	Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudNinjaBarFullLeft);
	Graphics()->QuadsBegin();
	Graphics()->SetColor(1.f, 1.f, 1.f, Alpha);
	// Subset: btm_m, top_m, top_l, btm_l | it is mirrored on the horizontal axe and rotated 90 degrees counterclockwise
	Graphics()->QuadsSetSubsetFree(RestPct + ProgPct * EndingPieceProgress, 1, RestPct + ProgPct * EndingPieceProgress, 0, 0, 0, 0, 1);
	IGraphics::CQuadItem QuadFullEnding(x, y + (EndProgressHeight * (1.0f - EndingPieceProgress)), BarWidth, EndRestHeight + EndProgressHeight * EndingPieceProgress);
	Graphics()->QuadsDrawTL(&QuadFullEnding, 1);
	Graphics()->QuadsEnd();

	Graphics()->QuadsSetSubset(0, 0, 1, 1);
	Graphics()->SetColor(1.f, 1.f, 1.f, 1.f);
	Graphics()->WrapNormal();
}

void CHud::RenderSpectatorCount()
{
	if(!g_Config.m_ClShowhudSpectatorCount)
	{
		return;
	}

	const bool Preview = GameClient()->m_HudEditor.IsActive();
	int Count = 0;
	if(Client()->IsSixup())
	{
		for(int i = 0; i < MAX_CLIENTS; i++)
		{
			if(i == GameClient()->m_aLocalIds[0] || (GameClient()->Client()->DummyConnected() && i == GameClient()->m_aLocalIds[1]))
				continue;

			if(Client()->m_TranslationContext.m_aClients[i].m_PlayerFlags7 & protocol7::PLAYERFLAG_WATCHING)
			{
				Count++;
			}
		}
	}
	else
	{
		const CNetObj_SpectatorCount *pSpectatorCount = GameClient()->m_Snap.m_pSpectatorCount;
		if(!pSpectatorCount)
		{
			m_LastSpectatorCountTick = Client()->GameTick(g_Config.m_ClDummy);
			return;
		}
		Count = pSpectatorCount->m_NumSpectators;
	}

	if(Count == 0 && !Preview)
	{
		m_LastSpectatorCountTick = Client()->GameTick(g_Config.m_ClDummy);
		return;
	}
	if(Count == 0 && Preview)
		Count = 8;

	// 1 second delay
	if(qm_race_timing::TickDifference(Client()->GameTick(g_Config.m_ClDummy), m_LastSpectatorCountTick) < Client()->GameTickSpeed())
		return;

	char aBuf[16];
	str_format(aBuf, sizeof(aBuf), "%d", Count);

	float StartX = 0.0f;
	float StartY = 0.0f;
	const float Fontsize = 5.0f;
	const float BoxHeight = 12.5f;
	const float IconWidth = Fontsize;
	const float TextWidth = TextRender()->TextWidth(Fontsize, aBuf);
	const float BoxWidth = IconWidth + 3.0f + TextWidth + 10.0f;

	const float TimeAnchorX = (m_Width / 7.0f) * 3.0f;
	char aTimeStr[16];
	QmFormatLocalTime(aTimeStr, sizeof(aTimeStr), g_Config.m_QmShowLocalTimeSeconds != 0);
	const float TimeWidth = std::round(TextRender()->TextBoundingBox(5.0f, aTimeStr).m_W);
	const float TimeLeft = TimeAnchorX - (TimeWidth + 15.0f);
	StartX = TimeLeft - 5.0f - BoxWidth;
	StartY = 0.0f;
	const auto HudEditorScope = GameClient()->m_HudEditor.BeginTransform(EHudEditorElement::SpectatorCount, {StartX, StartY, BoxWidth, BoxHeight});

	Graphics()->DrawRect(StartX, StartY, BoxWidth, BoxHeight, ui_token::color::SURFACE_GLASS, HudEditorScope.m_Corners, ui_token::radius::BASE);

	const float y = StartY + (BoxHeight - Fontsize) / 2.0f;
	float x = StartX + 5.0f;

	Ui()->DrawQmIconAt(x, y, Fontsize, EQmIcon::EYE, FontIcons::FONT_ICON_EYE, TextRender()->GetTextColor());
	x += IconWidth + 3.0f;
	TextRender()->Text(x, y, Fontsize, aBuf, -1.0f);
	GameClient()->m_HudEditor.EndTransform(HudEditorScope);
}

void CHud::RenderPlayerBelow()
{
	const auto &Snap = GameClient()->m_Snap;
	const int Id = Snap.m_LocalClientId;
	static float s_Progress = 0.0f;
	const bool Preview = GameClient()->m_HudEditor.IsActive();
	if(!Preview)
	{
		if(Snap.m_SpecInfo.m_Active || Id < 0 || Id >= MAX_CLIENTS || !Snap.m_aCharacters[Id].m_Active)
		{
			s_Progress = 0;
			return;
		}
		const auto Position = [&](int Index) {
			const auto &Char = Snap.m_aCharacters[Index];
			return mix(vec2(Char.m_Prev.m_X, Char.m_Prev.m_Y), vec2(Char.m_Cur.m_X, Char.m_Cur.m_Y), Client()->IntraGameTick(g_Config.m_ClDummy));
		};
		const vec2 Self = Position(Id);
		bool Below = false;
		for(int i = 0; i < MAX_CLIENTS; ++i)
		{
			if(i == Id || !Snap.m_aCharacters[i].m_Active)
				continue;
			const vec2 Other = Position(i);
			if(Other.y > Self.y && std::abs(Other.x - Self.x) < 0.01f * 32.0f)
			{
				Below = true;
				break;
			}
		}
		s_Progress = std::clamp(s_Progress + Client()->RenderFrameTime() * (Below ? 5.0f : -5.0f), 0.0f, 1.0f);
		if(!s_Progress)
			return;
	}
	const float Fade = Preview ? 1.0f : 1.0f - std::pow(1.0f - s_Progress, 3.0f);
	const char *pLabel = Localize("Player below");
	const float Width = TextRender()->TextWidth(7.0f, pLabel);
	const float X = (m_Width - Width) * 0.5f;
	float Bottom = m_Height - (ExDisplay::StatusBar ? ExDisplay::Height : 0);
	if(g_Config.m_QmInputOverlay && g_Config.m_QmInputOverlayPosY >= 65)
		Bottom = std::min(Bottom, m_Height * g_Config.m_QmInputOverlayPosY / 100.0f);
	const float Y = Bottom - 36.0f + 12.0f * (1 - Fade);
	const auto Scope = GameClient()->m_HudEditor.BeginTransform(EHudEditorElement::PlayerBelow, {X - 8.0f, Bottom - 36.0f, Width + 16.0f, 16.0f});
	Graphics()->DrawRect(X - 8, Y, Width + 16, 16, ColorRGBA(0.04f, 0.05f, 0.09f, 0.85f * Fade), IGraphics::CORNER_ALL, 8.0f);
	const auto Old = TextRender()->GetTextColor();
	TextRender()->TextColor(ColorRGBA(0.55f, 1.0f, 0.85f, Fade));
	TextRender()->Text(X, Y + 4.5f, 7, pLabel, -1);
	TextRender()->TextColor(Old);
	GameClient()->m_HudEditor.EndTransform(Scope);
}

void CHud::RenderStatusBar()
{
	const auto &Snap = GameClient()->m_Snap;
	const int Id = Snap.m_SpecInfo.m_Active ? Snap.m_SpecInfo.m_SpectatorId : Snap.m_LocalClientId;
	const bool Valid = Id >= 0 && Id < MAX_CLIENTS;
	bool Show[sizeof(ExDisplay::Fields) - 1] = {};
	for(char Code : ExDisplay::Scheme)
		if(const auto *pCode = std::strchr(ExDisplay::Fields, Code))
			Show[pCode - ExDisplay::Fields] = true;
	char aaField[std::size(Show)][128] = {};
	auto Append = [&](int Index, const char *pLabel, const char *pValue) {
		auto &aText = aaField[Index];
		if(ExDisplay::Labels && pLabel)
		{
			str_append(aText, pLabel);
			str_append(aText, " ");
		}
		str_append(aText, pValue);
	};
	char aBuf[64];
	if(Valid && Snap.m_aCharacters[Id].m_Active && (Show[0] || Show[1] || Show[2]))
	{
		const auto Info = GetMovementInformation(Id, g_Config.m_ClDummy);
		if(Show[0])
		{
			str_format(aBuf, sizeof(aBuf), "%.2f°", Info.m_Angle);
			Append(0, Localize("Angle"), aBuf);
		}
		if(Show[1])
		{
			str_format(aBuf, sizeof(aBuf), "%.2f, %.2f", Info.m_Pos.x, Info.m_Pos.y);
			Append(1, "XY", aBuf);
		}
		if(Show[2])
		{
			str_format(aBuf, sizeof(aBuf), "%.2f, %.2f", Info.m_Speed.x, Info.m_Speed.y);
			Append(2, Localize("Speed"), aBuf);
		}
	}
	if(Show[3] && Valid && Snap.m_apPlayerInfos[Id])
	{
		str_format(aBuf, sizeof(aBuf), "%d ms", Snap.m_apPlayerInfos[Id]->m_Latency);
		Append(3, Localize("Ping"), aBuf);
	}
	if(Show[4])
	{
		str_format(aBuf, sizeof(aBuf), "%d ms", Client()->GetPredictionTime());
		Append(4, Localize("Prediction"), aBuf);
	}
	if(Show[5])
	{
		static float s_Frame = Client()->RenderFrameTime();
		s_Frame = mix(s_Frame, Client()->RenderFrameTime(), 0.05f);
		str_format(aBuf, sizeof(aBuf), "%.0f", 1.0f / std::max(s_Frame, 0.000001f));
		Append(5, "FPS", aBuf);
	}
	if(Show[6] && GameClient()->m_Camera.m_Zoom > 0)
	{
		str_format(aBuf, sizeof(aBuf), "%.2f", 10 + std::log(GameClient()->m_Camera.m_Zoom) / std::log(std::cos(pi / 6)));
		Append(6, Localize("Zoom"), aBuf);
	}
	if(Show[7])
	{
		str_timestamp_format(aBuf, sizeof(aBuf), ExDisplay::Clock12 ? (ExDisplay::Seconds ? "%I:%M:%S %p" : "%I:%M %p") : (ExDisplay::Seconds ? "%H:%M:%S" : "%H:%M"));
		Append(7, nullptr, aBuf);
	}
	if(Show[8])
	{
		const auto Timer = BuildHudGameTimerInfo(*GameClient(), *Client(), TextRender(), m_Width);
		if(Timer.m_Visible)
			Append(8, nullptr, Timer.m_aText);
	}
	const float H = ExDisplay::Height;
	const auto Scope = GameClient()->m_HudEditor.BeginTransform(EHudEditorElement::StatusBar, {0.0f, m_Height - H, m_Width, H}, false);
	Graphics()->DrawRect(0, m_Height - H, m_Width, H, color_cast<ColorRGBA>(ColorHSLA(ExDisplay::Background, true)), 0, 0);
	const auto Old = TextRender()->GetTextColor();
	TextRender()->TextColor(color_cast<ColorRGBA>(ColorHSLA(ExDisplay::Foreground, true)));
	float Size = H * 0.75f;
	const char *apItems[ExDisplay::MaxItems];
	int Count = 0, Spaces = 0;
	float Width = 0;
	for(char Code : ExDisplay::Scheme)
	{
		if(Code == '_')
		{
			++Spaces;
			apItems[Count++] = nullptr;
		}
		else if(const auto *pCode = std::strchr(ExDisplay::Fields, Code))
		{
			const char *pText = aaField[pCode - ExDisplay::Fields];
			if(*pText)
			{
				apItems[Count++] = pText;
				Width += TextRender()->TextWidth(Size, pText);
			}
		}
	}
	const float Available = m_Width - 8.0f;
	const float Gap = std::min(H * 0.75f, Available * 0.25f / std::max(1, Count));
	const float Free = Available - Gap * std::max(0, Count - 1);
	if(Width > Free)
		Size *= Free / Width;
	const float Extra = std::max(0.0f, Free - Width) / (Spaces ? Spaces : std::max(1, Count - 1));
	float X = 4.0f;
	for(int i = 0; i < Count; ++i)
	{
		if(apItems[i])
		{
			TextRender()->Text(X, m_Height - (H + Size) * 0.5f, Size, apItems[i], -1);
			X += TextRender()->TextWidth(Size, apItems[i]);
		}
		if(!Spaces || !apItems[i])
			X += Extra;
		X += Gap;
	}
	TextRender()->TextColor(Old);
	GameClient()->m_HudEditor.EndTransform(Scope);
}

void CHud::RenderDummyActions()
{
	if(!g_Config.m_ClShowhudDummyActions || (GameClient()->m_Snap.m_pGameInfoObj->m_GameStateFlags & GAMESTATEFLAG_GAMEOVER) || !Client()->DummyConnected())
	{
		return;
	}

	// render small dummy actions hud
	const float BoxHeight = 29.0f;
	const float BoxWidth = 16.0f;

	float StartX = m_Width - BoxWidth;
	float StartY = 285.0f - BoxHeight - 4; // 距离显示下一个还有4个单位；

	if(g_Config.m_ClShowhudScore)
	{
		StartY -= 56;
	}

	const auto HudEditorScope = GameClient()->m_HudEditor.BeginTransform(EHudEditorElement::DummyActions, {StartX, StartY, BoxWidth, BoxHeight});

	Graphics()->DrawRect(StartX, StartY, BoxWidth, BoxHeight, ResolveConfiguredInterfaceSurface(), HudEditorScope.m_Corners, ui_token::radius::BASE);

	float y = StartY + 2;
	float x = StartX + 2;
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 0.4f);
	if(g_Config.m_ClDummyHammer)
	{
		Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	}
	Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudDummyHammer);
	Graphics()->RenderQuadContainerAsSprite(m_HudQuadContainerIndex, m_DummyHammerOffset, x, y);
	y += 13;
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 0.4f);
	if(g_Config.m_ClDummyCopyMoves)
	{
		Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	}
	Graphics()->TextureSet(GameClient()->m_HudSkin.m_SpriteHudDummyCopy);
	Graphics()->RenderQuadContainerAsSprite(m_HudQuadContainerIndex, m_DummyCopyOffset, x, y);
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	GameClient()->m_HudEditor.EndTransform(HudEditorScope);
}

inline int CHud::GetDigitsIndex(int Value, int Max)
{
	if(Value < 0)
	{
		Value *= -1;
	}
	int DigitsIndex = std::log10((Value ? Value : 1));
	if(DigitsIndex > Max)
	{
		DigitsIndex = Max;
	}
	if(DigitsIndex < 0)
	{
		DigitsIndex = 0;
	}
	return DigitsIndex;
}

inline float CHud::GetMovementInformationBoxHeight()
{
	if(GameClient()->m_Snap.m_SpecInfo.m_Active && (GameClient()->m_Snap.m_SpecInfo.m_SpectatorId == SPEC_FREEVIEW || GameClient()->m_aClients[GameClient()->m_Snap.m_SpecInfo.m_SpectatorId].m_SpecCharPresent))
		return g_Config.m_ClShowhudPlayerPosition ? 3.0f * MOVEMENT_INFORMATION_LINE_HEIGHT + 2.0f : 0.0f;
	float BoxHeight = 3.0f * MOVEMENT_INFORMATION_LINE_HEIGHT * (g_Config.m_ClShowhudPlayerPosition + g_Config.m_ClShowhudPlayerSpeed) + MOVEMENT_INFORMATION_LINE_HEIGHT * g_Config.m_ClShowhudPlayerAngle;
	if(g_Config.m_ClShowhudPlayerPosition || g_Config.m_ClShowhudPlayerSpeed || g_Config.m_ClShowhudPlayerAngle)
	{
		BoxHeight += 2.0f;
	}
	return BoxHeight;
}

void CHud::UpdateMovementInformationTextContainer(STextContainerIndex &TextContainer, float FontSize, float Value, float &PrevValue)
{
	Value = std::round(Value * 100.0f) / 100.0f; // Round to 2dp
	if(TextContainer.Valid() && PrevValue == Value)
		return;
	PrevValue = Value;

	char aBuf[128];
	str_format(aBuf, sizeof(aBuf), "%.2f", Value);

	CTextCursor Cursor;
	Cursor.m_FontSize = FontSize;
	TextRender()->RecreateTextContainer(TextContainer, &Cursor, aBuf);
}

void CHud::RenderMovementInformationTextContainer(STextContainerIndex &TextContainer, const ColorRGBA &Color, float X, float Y)
{
	if(TextContainer.Valid())
	{
		TextRender()->RenderTextContainer(TextContainer, Color, TextRender()->DefaultTextOutlineColor(), X - TextRender()->GetBoundingBoxTextContainer(TextContainer).m_W, Y);
	}
}

CHud::CMovementInformation CHud::GetMovementInformation(int ClientId, int Conn) const
{
	CMovementInformation Out;
	if(ClientId == SPEC_FREEVIEW)
	{
		Out.m_Pos = GameClient()->m_Camera.m_Center / 32.0f;
	}
	else if(GameClient()->m_aClients[ClientId].m_SpecCharPresent)
	{
		Out.m_Pos = GameClient()->m_aClients[ClientId].m_SpecChar / 32.0f;
	}
	else
	{
		const CNetObj_Character *pPrevChar = &GameClient()->m_Snap.m_aCharacters[ClientId].m_Prev;
		const CNetObj_Character *pCurChar = &GameClient()->m_Snap.m_aCharacters[ClientId].m_Cur;
		const float IntraTick = Client()->IntraGameTick(Conn);

		// To make the player position relative to blocks we need to divide by the block size
		Out.m_Pos = mix(vec2(pPrevChar->m_X, pPrevChar->m_Y), vec2(pCurChar->m_X, pCurChar->m_Y), IntraTick) / 32.0f;

		const vec2 Vel = mix(vec2(pPrevChar->m_VelX, pPrevChar->m_VelY), vec2(pCurChar->m_VelX, pCurChar->m_VelY), IntraTick);

		float VelspeedX = Vel.x / 256.0f * Client()->GameTickSpeed();
		if(Vel.x >= -1.0f && Vel.x <= 1.0f)
		{
			VelspeedX = 0.0f;
		}
		float VelspeedY = Vel.y / 256.0f * Client()->GameTickSpeed();
		if(Vel.y >= -128.0f && Vel.y <= 128.0f)
		{
			VelspeedY = 0.0f;
		}
		// We show the speed in Blocks per Second (Bps) and therefore have to divide by the block size
		Out.m_Speed.x = VelspeedX / 32.0f;
		float VelspeedLength = length(vec2(Vel.x, Vel.y) / 256.0f) * Client()->GameTickSpeed();
		// Todo: Use Velramp tuning of each individual player
		// Since these tuning parameters are almost never changed, the default values are sufficient in most cases
		float Ramp = VelocityRamp(VelspeedLength, GameClient()->m_aTuning[Conn].m_VelrampStart, GameClient()->m_aTuning[Conn].m_VelrampRange, GameClient()->m_aTuning[Conn].m_VelrampCurvature);
		Out.m_Speed.x *= Ramp;
		Out.m_Speed.y = VelspeedY / 32.0f;

		float Angle = GameClient()->m_Players.GetPlayerTargetAngle(pPrevChar, pCurChar, ClientId, IntraTick);
		if(Angle < 0.0f)
		{
			Angle += 2.0f * pi;
		}
		Out.m_Angle = Angle * 180.0f / pi;
	}
	return Out;
}

void CHud::RenderMovementInformation()
{

	const int ClientId = GameClient()->m_Snap.m_SpecInfo.m_Active ? GameClient()->m_Snap.m_SpecInfo.m_SpectatorId : GameClient()->m_Snap.m_LocalClientId;
	const bool FastPracticeParticipant = GameClient()->m_FastPractice.IsPracticeParticipant(ClientId);
	const bool PosOnly = ClientId == SPEC_FREEVIEW || (GameClient()->m_aClients[ClientId].m_SpecCharPresent);
	const bool ShowPosition = g_Config.m_ClShowhudPlayerPosition;
	const bool ShowSpeed = !PosOnly && (g_Config.m_ClShowhudPlayerSpeed || FastPracticeParticipant);
	const bool ShowAngle = !PosOnly && g_Config.m_ClShowhudPlayerAngle;
	const bool ShowMovementInfo = ShowPosition || ShowSpeed || ShowAngle;

	const float LineSpacer = 1.0f; // above and below each entry
	const float Fontsize = 6.0f;
	float MovementBoxHeight = ShowMovementInfo ? GetMovementInformationBoxHeight() : 0.0f;
	bool HasDummyInfo = false;
	CMovementInformation DummyInfo{};

	if(ShowMovementInfo && Client()->DummyConnected())
	{
		int DummyClientId = -1;

		if(GameClient()->m_Snap.m_SpecInfo.m_Active)
		{
			const int SpectId = GameClient()->m_Snap.m_SpecInfo.m_SpectatorId;

			if(SpectId == GameClient()->m_aLocalIds[0])
			{
				DummyClientId = GameClient()->m_aLocalIds[1];
			}
			else if(SpectId == GameClient()->m_aLocalIds[1])
			{
				DummyClientId = GameClient()->m_aLocalIds[0];
			}
			else
			{
				DummyClientId = GameClient()->m_aLocalIds[1 - (g_Config.m_ClDummy ? 1 : 0)];
			}
		}
		else
		{
			DummyClientId = GameClient()->m_aLocalIds[1 - (g_Config.m_ClDummy ? 1 : 0)];
		}

		if(DummyClientId >= 0 && DummyClientId < MAX_CLIENTS &&
			GameClient()->m_aClients[DummyClientId].m_Active && GameClient()->m_Snap.m_aCharacters[DummyClientId].m_Active)
		{
			DummyInfo = GetMovementInformation(
				DummyClientId,
				DummyClientId == GameClient()->m_aLocalIds[1]);
			HasDummyInfo = true;
		}
	}

	const bool ShowDummyPos = HasDummyInfo && ShowPosition && g_Config.m_QmShowhudDummyPosition;
	const bool ShowDummySpeed = HasDummyInfo && ShowSpeed && g_Config.m_QmShowhudDummySpeed;
	const bool ShowDummyAngle = HasDummyInfo && ShowAngle && g_Config.m_QmShowhudDummyAngle;

	if(ShowDummyPos)
		MovementBoxHeight += 2.0f * MOVEMENT_INFORMATION_LINE_HEIGHT;
	if(ShowDummySpeed)
		MovementBoxHeight += 2.0f * MOVEMENT_INFORMATION_LINE_HEIGHT;
	if(ShowDummyAngle)
		MovementBoxHeight += 1.0f * MOVEMENT_INFORMATION_LINE_HEIGHT;

	const float BoxWidth = 62.0f;
	const float BoxHeight = MovementBoxHeight;
	if(BoxHeight <= 0.0f)
		return;

	const bool ShowDummyActionsHud = g_Config.m_ClShowhudDummyActions &&
					 !(GameClient()->m_Snap.m_pGameInfoObj->m_GameStateFlags & GAMESTATEFLAG_GAMEOVER) &&
					 Client()->DummyConnected();
	const float DummyActionsReserveY = ShowDummyActionsHud ? (29.0f + 4.0f) : 0.0f;

	const float MaxStartX = std::max(0.0f, m_Width - BoxWidth);
	const float StartX = MaxStartX;
	float StartY = 285.0f - BoxHeight - 4.0f;
	if(g_Config.m_ClShowhudScore)
	{
		StartY -= 56.0f;
	}
	StartY -= DummyActionsReserveY;
	if(StartY < 0.0f)
		StartY = 0.0f;

	const auto HudEditorScope = GameClient()->m_HudEditor.BeginTransform(EHudEditorElement::MovementInfo, {StartX, StartY, BoxWidth, BoxHeight});

	Ui()->RenderGaussianBlur({StartX, StartY, BoxWidth, BoxHeight}, 1.0f, HudEditorScope.m_Corners, ui_token::radius::BASE);
	Graphics()->DrawRect(StartX, StartY, BoxWidth, BoxHeight, ColorRGBA(0.0f, 0.0f, 0.0f, 0.4f), HudEditorScope.m_Corners, ui_token::radius::BASE);

	const ITextRender::CScopedDrawCache MovementTextCache(*TextRender(), !GameClient()->m_HudEditor.IsActive());
	const bool HasMovementContent = ShowMovementInfo && MovementBoxHeight > 0.0f;
	if(HasMovementContent)
	{
		const CMovementInformation Info = GetMovementInformation(ClientId, g_Config.m_ClDummy);

		float y = StartY + LineSpacer * 2.0f;
		const float LeftX = StartX + 2.0f;
		const float RightX = StartX + BoxWidth - 2.0f;

		if(ShowPosition)
		{
			TextRender()->Text(LeftX, y, Fontsize, Localize("Position:"), -1.0f);
			y += MOVEMENT_INFORMATION_LINE_HEIGHT;

			TextRender()->Text(LeftX, y, Fontsize, "X:", -1.0f);
			UpdateMovementInformationTextContainer(m_aPlayerPositionContainers[0], Fontsize, Info.m_Pos.x, m_aPlayerPrevPosition[0]);

			ColorRGBA TextColor = TextRender()->DefaultTextColor();
			if(ShowDummyPos && fabsf(Info.m_Pos.x - DummyInfo.m_Pos.x) < 0.01f)
				TextColor = ColorRGBA(0.2f, 1.0f, 0.2f, 1.0f);

			RenderMovementInformationTextContainer(m_aPlayerPositionContainers[0], TextColor, RightX, y);
			y += MOVEMENT_INFORMATION_LINE_HEIGHT;

			TextRender()->Text(LeftX, y, Fontsize, "Y:", -1.0f);
			UpdateMovementInformationTextContainer(m_aPlayerPositionContainers[1], Fontsize, Info.m_Pos.y, m_aPlayerPrevPosition[1]);
			RenderMovementInformationTextContainer(m_aPlayerPositionContainers[1], TextRender()->DefaultTextColor(), RightX, y);
			y += MOVEMENT_INFORMATION_LINE_HEIGHT;

			if(ShowDummyPos)
			{
				char aBuf[32];

				TextRender()->Text(LeftX, y, Fontsize, "DX:", -1.0f);
				str_format(aBuf, sizeof(aBuf), "%.2f", DummyInfo.m_Pos.x);

				ColorRGBA DummyTextColor = TextRender()->DefaultTextColor();
				if(fabsf(Info.m_Pos.x - DummyInfo.m_Pos.x) < 0.01f)
					DummyTextColor = ColorRGBA(0.2f, 1.0f, 0.2f, 1.0f);

				TextRender()->TextColor(DummyTextColor);
				TextRender()->Text(RightX - TextRender()->TextWidth(Fontsize, aBuf), y, Fontsize, aBuf, -1.0f);
				TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
				y += MOVEMENT_INFORMATION_LINE_HEIGHT;

				TextRender()->Text(LeftX, y, Fontsize, "DY:", -1.0f);
				str_format(aBuf, sizeof(aBuf), "%.2f", DummyInfo.m_Pos.y);
				TextRender()->Text(RightX - TextRender()->TextWidth(Fontsize, aBuf), y, Fontsize, aBuf, -1.0f);
				y += MOVEMENT_INFORMATION_LINE_HEIGHT;
			}
		}

		if(!PosOnly)
		{
			if(ShowSpeed)
			{
				TextRender()->Text(LeftX, y, Fontsize, Localize("Speed:"), -1.0f);
				y += MOVEMENT_INFORMATION_LINE_HEIGHT;

				const char aaCoordinates[][4] = {"X:", "Y:"};
				for(int i = 0; i < 2; i++)
				{
					ColorRGBA Color(1.0f, 1.0f, 1.0f, 1.0f);
					if(m_aLastPlayerSpeedChange[i] == ESpeedChange::INCREASE)
						Color = ColorRGBA(0.0f, 1.0f, 0.0f, 1.0f);
					if(m_aLastPlayerSpeedChange[i] == ESpeedChange::DECREASE)
						Color = ColorRGBA(1.0f, 0.5f, 0.5f, 1.0f);
					TextRender()->Text(LeftX, y, Fontsize, aaCoordinates[i], -1.0f);
					UpdateMovementInformationTextContainer(m_aPlayerSpeedTextContainers[i], Fontsize, i == 0 ? Info.m_Speed.x : Info.m_Speed.y, m_aPlayerPrevSpeed[i]);
					RenderMovementInformationTextContainer(m_aPlayerSpeedTextContainers[i], Color, RightX, y);
					y += MOVEMENT_INFORMATION_LINE_HEIGHT;
				}

				if(ShowDummySpeed)
				{
					char aBuf[32];

					TextRender()->Text(LeftX, y, Fontsize, "DX:", -1.0f);
					str_format(aBuf, sizeof(aBuf), "%.2f", DummyInfo.m_Speed.x);
					TextRender()->Text(RightX - TextRender()->TextWidth(Fontsize, aBuf), y, Fontsize, aBuf, -1.0f);
					y += MOVEMENT_INFORMATION_LINE_HEIGHT;

					TextRender()->Text(LeftX, y, Fontsize, "DY:", -1.0f);
					str_format(aBuf, sizeof(aBuf), "%.2f", DummyInfo.m_Speed.y);
					TextRender()->Text(RightX - TextRender()->TextWidth(Fontsize, aBuf), y, Fontsize, aBuf, -1.0f);
					y += MOVEMENT_INFORMATION_LINE_HEIGHT;
				}

				TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
			}

			if(ShowAngle)
			{
				TextRender()->Text(LeftX, y, Fontsize, Localize("Angle:"), -1.0f);
				UpdateMovementInformationTextContainer(m_PlayerAngleTextContainerIndex, Fontsize, Info.m_Angle, m_PlayerPrevAngle);
				RenderMovementInformationTextContainer(m_PlayerAngleTextContainerIndex, TextRender()->DefaultTextColor(), RightX, y);
				y += MOVEMENT_INFORMATION_LINE_HEIGHT;

				if(ShowDummyAngle)
				{
					char aBuf[32];

					TextRender()->Text(LeftX, y, Fontsize, "DA:", -1.0f);
					str_format(aBuf, sizeof(aBuf), "%.2f", DummyInfo.m_Angle);
					TextRender()->Text(RightX - TextRender()->TextWidth(Fontsize, aBuf), y, Fontsize, aBuf, -1.0f);
					y += MOVEMENT_INFORMATION_LINE_HEIGHT;
				}
			}

		}
	}

	GameClient()->m_HudEditor.EndTransform(HudEditorScope);
}

void CHud::RenderProgressBar(const CUIRect &BarRect, float Progress, const ColorRGBA &FillColor, int Corners)
{
	Progress = std::clamp(Progress, 0.0f, 1.0f);
	const float BarRadius = BarRect.h * 0.5f;
	const ColorRGBA TrackColor = LerpColor(ColorRGBA(0.02f, 0.03f, 0.03f, 0.78f), FillColor.WithAlpha(0.26f), 0.32f);
	DrawSmoothRoundedRect(Graphics(), BarRect.x, BarRect.y, BarRect.w, BarRect.h, BarRadius, TrackColor, Corners);
	const float FillWidth = BarRect.w * Progress;
	if(FillWidth > 0.0f)
		DrawSmoothRoundedRect(Graphics(), BarRect.x, BarRect.y, FillWidth, BarRect.h, BarRadius, FillColor, Corners);
}

void CHud::RenderProgressBarWithTee(const CUIRect &BarRect, float Progress, const ColorRGBA &FillColor, bool AnimateTee, int Corners)
{
	RenderProgressBar(BarRect, Progress, FillColor, Corners);

	int TeeClientId = GameClient()->m_aLocalIds[g_Config.m_ClDummy ? 1 : 0];
	if(TeeClientId < 0 || TeeClientId >= MAX_CLIENTS)
		TeeClientId = GameClient()->m_Snap.m_LocalClientId;
	if(TeeClientId < 0 || TeeClientId >= MAX_CLIENTS)
		return;

	CTeeRenderInfo TeeInfo = GameClient()->m_aClients[TeeClientId].m_RenderInfo;
	TeeInfo.m_Size = std::clamp(BarRect.h * 1.7f, 14.0f, 30.0f);
	const float TeePadding = TeeInfo.m_Size * 0.28f;
	const float TeeX = std::clamp(BarRect.x + BarRect.w * Progress, BarRect.x + TeePadding, BarRect.x + BarRect.w - TeePadding);
	const float TeeAnchorY = BarRect.y + BarRect.h * 0.5f - std::clamp(BarRect.h * 0.15f, 1.0f, 3.0f);
	const CAnimState *pTeeState = CAnimState::GetIdle();
	CAnimState RunState;
	if(AnimateTee)
	{
		const float RunTime = std::fmod(time_get() / (float)time_freq() * 2.5f, 1.0f);
		RunState.Set(&g_pData->m_aAnimations[ANIM_BASE], 0.0f);
		RunState.Add(&g_pData->m_aAnimations[ANIM_RUN_RIGHT], RunTime, 1.0f);
		pTeeState = &RunState;
	}
	vec2 OffsetToMid;
	CRenderTools::GetRenderTeeOffsetToRenderedTee(pTeeState, &TeeInfo, OffsetToMid);
	DrawSmoothCircle(Graphics(), vec2(TeeX, TeeAnchorY), std::clamp(BarRect.h * 0.48f, 4.0f, 10.0f), FillColor.WithAlpha(0.22f));
	RenderTools()->RenderTee(pTeeState, &TeeInfo, EMOTE_NORMAL, vec2(1.0f, 0.0f), vec2(TeeX, TeeAnchorY + OffsetToMid.y));
}

void CHud::RenderMapProgressBar()
{
	const bool Preview = GameClient()->m_HudEditor.IsActive();
	if(MapProgressSurface() != QmHudMapProgress::ESurface::STANDALONE)
		return;

	const int DummyIndex = g_Config.m_ClDummy ? 1 : 0;
	const bool HasProgress = Preview || GameClient()->m_TClient.HasGoresMapProgress(DummyIndex);
	const float TargetProgress = Preview ? 0.426f : (HasProgress ? std::clamp(GameClient()->m_TClient.GetGoresMapProgress(DummyIndex), 0.0f, 1.0f) : 0.0f);
	const int ProgressClientId = Preview ? -1 : GameClient()->m_TClient.GetGoresMapProgressClientId(DummyIndex);
	auto &ProgressState = m_aMapProgress[DummyIndex];
	const bool ProgressWasInitialized = ProgressState.IsTracking(ProgressClientId);
	const float PreviousDisplayedProgress = ProgressState.Displayed();
	const float DisplayedProgress = ProgressState.Update(HasProgress, TargetProgress, GameClient()->UiRuntimeV2()->FrameClock().m_RenderDt, ProgressClientId);
	const bool ProgressIncreased = ProgressWasInitialized && DisplayedProgress > PreviousDisplayedProgress + 0.000001f;
	const ColorRGBA ConfiguredColor = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_QmPlayerStatsMapProgressColor, true));
	const ColorRGBA FillColor = ColorRGBA(ConfiguredColor.r, ConfiguredColor.g, ConfiguredColor.b, std::clamp(std::max(ConfiguredColor.a, 0.65f), 0.0f, 1.0f));
	const ColorRGBA TextColor = LerpColor(ColorRGBA(0.92f, 0.97f, 1.0f, 1.0f), FillColor.WithAlpha(1.0f), 0.72f);

	const float WidthRatio = std::clamp(g_Config.m_QmPlayerStatsMapProgressWidth / 100.0f, 0.10f, 0.80f);
	const float BarWidth = std::clamp(m_Width * WidthRatio, 80.0f, std::max(80.0f, m_Width - 12.0f));
	const float BarHeight = (float)g_Config.m_QmPlayerStatsMapProgressHeight;
	const float RawBarX = m_Width * (g_Config.m_QmPlayerStatsMapProgressPosX / 100.0f) - BarWidth * 0.5f;
	const float RawBarY = m_Height * (g_Config.m_QmPlayerStatsMapProgressPosY / 100.0f);
	const float BarX = std::round(std::clamp(RawBarX, 6.0f, std::max(6.0f, m_Width - BarWidth - 6.0f)));
	const float BarY = std::round(std::clamp(RawBarY, 6.0f, std::max(6.0f, m_Height - BarHeight - 6.0f)));

	char aProgressText[32];
	if(HasProgress)
		str_format(aProgressText, sizeof(aProgressText), "%.1f%%", DisplayedProgress * 100.0f);
	else
		str_copy(aProgressText, "--");

	const float TextSize = std::clamp(BarHeight * 0.72f, 6.0f, 16.0f);
	const float TextWidth = TextRender()->TextWidth(TextSize, aProgressText, -1, -1.0f);
	const float TextGap = std::clamp(BarHeight * 0.35f, 2.0f, 8.0f);
	const float TextX = std::round(BarX + BarWidth * 0.5f - TextWidth * 0.5f);
	const float TextY = std::round(std::clamp(BarY - TextSize - TextGap, 2.0f, std::max(2.0f, m_Height - TextSize - 2.0f)));
	const auto HudEditorScope = GameClient()->m_HudEditor.BeginTransform(EHudEditorElement::MapProgressBar, {BarX, TextY, BarWidth, BarY + BarHeight - TextY});

	RenderProgressBarWithTee({BarX, BarY, BarWidth, BarHeight}, DisplayedProgress, FillColor, ProgressIncreased, HudEditorScope.m_Corners);

	const unsigned int PrevTextFlags = TextRender()->GetRenderFlags();
	const ColorRGBA PrevTextColor = TextRender()->GetTextColor();
	const ColorRGBA PrevOutlineColor = TextRender()->GetTextOutlineColor();
	TextRender()->SetRenderFlags(ETextRenderFlags::TEXT_RENDER_FLAG_NO_PIXEL_ALIGNMENT);
	TextRender()->TextOutlineColor(0.0f, 0.0f, 0.0f, 0.45f);
	TextRender()->TextColor(TextColor);
	TextRender()->Text(TextX, TextY, TextSize, aProgressText, -1.0f);
	TextRender()->TextColor(PrevTextColor);
	TextRender()->TextOutlineColor(PrevOutlineColor);
	TextRender()->SetRenderFlags(PrevTextFlags);
	GameClient()->m_HudEditor.UpdateVisibleRect(EHudEditorElement::MapProgressBar, {BarX, TextY, BarWidth, BarY + BarHeight - TextY});

	GameClient()->m_HudEditor.EndTransform(HudEditorScope);
}

void CHud::RenderSpectatorHud()
{
	if(!g_Config.m_ClShowhudSpectator)
		return;

	// 禅模式开启时旁观提示条彻底不画（连带不触发背景毛玻璃捕获）：判断放在绘制入口，
	// 覆盖主 HUD 路径与旁观兜底路径两个调用点。HUD 编辑器预览时豁免，与地图进度条一致。
	if(!GameClient()->m_HudEditor.IsActive() && GetQmFocusModeDecisions().m_FocusActive)
		return;

	// TClient
	float AdjustedHeight = m_Height;
	// 手机：底部还有灵动岛和状态区，观战条往上抬、加高，别贴着屏幕边。
	// 高度给足，14 的卡片圆角才看得出来（太扁的条会被压成胶囊）。
	const float SpectatorHudHeight = QmUiMobilePlatform() ? 28.0f : 15.0f;
	float BoundsTop = AdjustedHeight - SpectatorHudHeight;
	float BoundsBottom = AdjustedHeight;
	const bool ShowAutoTag = !GameClient()->ReplaySessionStatus().ViewMode() && Client()->State() != IClient::STATE_DEMOPLAYBACK &&
				 GameClient()->m_Camera.SpectatingPlayer() &&
				 GameClient()->m_Camera.CanUseAutoSpecCamera() &&
				 g_Config.m_ClSpecAutoSync;
	if(ShowAutoTag)
	{
		BoundsTop = std::min(BoundsTop, m_Height - 12.0f);
		BoundsBottom = std::max(BoundsBottom, m_Height - 2.0f);
	}
	// draw the text
	char aBuf[128];
	if(GameClient()->ReplaySessionStatus().ViewMode())
	{
		const auto &Replay = GameClient()->m_RankGhost;
		if(Replay.ViewCameraMode() == CRankGhost::EViewCameraMode::ALL_MEMBERS)
			str_copy(aBuf, Localize("Multi-View"));
		else if(Replay.ViewCameraMode() == CRankGhost::EViewCameraMode::FREE)
			str_copy(aBuf, Localize("Free-View"));
		else
		{
			char aName[MAX_NAME_LENGTH] = "";
			Replay.ViewMemberName(Replay.ViewSelectedMember(), aName, sizeof(aName));
			str_format(aBuf, sizeof(aBuf), Localize("Following %s", "Spectating"), aName);
		}
	}
	else if(GameClient()->m_MultiView.IsActivated())
	{
		str_copy(aBuf, Localize("Multi-View"));
	}
	else if(GameClient()->m_Snap.m_SpecInfo.m_SpectatorId != SPEC_FREEVIEW)
	{
		const auto &Player = GameClient()->m_aClients[GameClient()->m_Snap.m_SpecInfo.m_SpectatorId];
		char aNameBuf[MAX_NAME_LENGTH];
		GameClient()->FormatStreamerName(Player.ClientId(), aNameBuf, sizeof(aNameBuf));
		const bool HideIdentity = GameClient()->ShouldHideStreamerIdentity(Player.ClientId());
		if(g_Config.m_ClShowIds && !HideIdentity)
			str_format(aBuf, sizeof(aBuf), Localize("Following %d: %s", "Spectating"), Player.ClientId(), aNameBuf);
		else
			str_format(aBuf, sizeof(aBuf), Localize("Following %s", "Spectating"), aNameBuf);
	}
	else
	{
		str_copy(aBuf, Localize("Free-View"));
	}
	const char *pAutoLabel = Localize("AUTO", "Spectating Camera Mode Icon");
	const float AutoLabelWidth = ShowAutoTag ? TextRender()->TextWidth(6.0f, pAutoLabel) : 0.0f;
	const float AutoTagWidth = ShowAutoTag ? 6.0f + AutoLabelWidth + 9.0f : 0.0f;
	const float SpectatorTextWidth = TextRender()->TextWidth(8.0f, aBuf);
	const auto Layout = QmSpectatorHudLayout(m_Width, SpectatorTextWidth, ShowAutoTag ? AutoTagWidth + 4.0f : 0.0f);
	const auto HudEditorScope = GameClient()->m_HudEditor.BeginTransform(EHudEditorElement::SpectatorHud, {Layout.m_Left, BoundsTop, Layout.m_Width, BoundsBottom - BoundsTop});
	const CUIRect BackgroundRect = {Layout.m_Left, AdjustedHeight - SpectatorHudHeight, Layout.m_Width, SpectatorHudHeight};
	ColorRGBA BackgroundColor = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_QmUiColor));
	BackgroundColor.a = std::clamp(g_Config.m_QmUiOpacity / 100.0f, 0.0f, 1.0f);
	// 手机：四角都要圆，跟计分板卡片同一档半径；编辑器里贴边时按编辑器给的角。
	const int SpectatorHudCorners = QmUiMobilePlatform() ? IGraphics::CORNER_ALL : HudEditorScope.m_Corners;
	Ui()->RenderGaussianBlur(BackgroundRect, 1.0f, SpectatorHudCorners, ui_token::radius::CARD);
	{
		SRoundedSurfaceParams SpectatorSurface;
		SpectatorSurface.m_Radius = ui_token::radius::CARD;
		SpectatorSurface.m_Corners = SpectatorHudCorners;
		DrawRoundedSurface(Ui(), BackgroundRect, BackgroundColor, ColorRGBA(0.0f, 0.0f, 0.0f, 0.0f), SpectatorSurface);
	}
	if(Layout.m_TextWidth > 0.0f)
	{
		const CUIRect Label{Layout.m_Left + 6.0f, BackgroundRect.y, Layout.m_TextWidth, BackgroundRect.h};
		QmDrawSpectatorHudLabel(*Ui(), Label, aBuf, SpectatorTextWidth);
	}

	// draw the camera info
	if(ShowAutoTag && AutoTagWidth + 4.0f <= m_Width)
	{
		bool AutoSpecCameraEnabled = GameClient()->m_Camera.m_AutoSpecCamera;
		const char *pLabelText = pAutoLabel;
		const float TextWidth = AutoLabelWidth;

		constexpr float RightMargin = 4.0f;
		constexpr float IconWidth = 6.0f;
		constexpr float Padding = 3.0f;
		const float TagWidth = IconWidth + TextWidth + Padding * 3.0f;
		const float TagX = m_Width - RightMargin - TagWidth;
		Graphics()->DrawRect(TagX, m_Height - 12.0f, TagWidth, 10.0f, ColorRGBA(1.0f, 1.0f, 1.0f, AutoSpecCameraEnabled ? 0.50f : 0.10f), IGraphics::CORNER_ALL, 2.5f);
		TextRender()->TextColor(1, 1, 1, AutoSpecCameraEnabled ? 1.0f : 0.65f);
		Ui()->DrawQmIconAt(TagX + Padding, m_Height - 10.0f, 6.0f, EQmIcon::CAMERA, FontIcons::FONT_ICON_CAMERA, TextRender()->GetTextColor());
		TextRender()->Text(TagX + Padding + IconWidth + Padding, m_Height - 10.0f, 6.0f, pLabelText, -1.0f);
		TextRender()->TextColor(1, 1, 1, 1);
	}

	GameClient()->m_HudEditor.EndTransform(HudEditorScope);
}

void CHud::RenderLocalTime(float x)
{
	if(!g_Config.m_ClShowLocalTimeAlways && !GameClient()->m_Scoreboard.IsActive())
	{
		m_LocalTimeV2AnimState.Reset();
		return;
	}

	const bool UseV2LocalTime = true;
	CUiV2AnimationRuntime *pAnimRuntime = nullptr;
	if(UseV2LocalTime)
		pAnimRuntime = &GameClient()->UiRuntimeV2()->AnimRuntime();
	else
		m_LocalTimeV2AnimState.Reset();

	char aTimeStr[16];
	QmFormatLocalTime(aTimeStr, sizeof(aTimeStr), g_Config.m_QmShowLocalTimeSeconds != 0);
	const float TextWidth = std::round(TextRender()->TextBoundingBox(5.0f, aTimeStr).m_W);

	if(!UseV2LocalTime)
	{
		const auto HudEditorScope = GameClient()->m_HudEditor.BeginTransform(EHudEditorElement::LocalTime, {x - (TextWidth + 15.0f), 0.0f, TextWidth + 10.0f, 12.5f});
		Graphics()->DrawRect(x - (TextWidth + 15.0f), 0.0f, TextWidth + 10.0f, 12.5f, ui_token::color::SURFACE_GLASS, HudEditorScope.m_Corners, ui_token::radius::BASE);
		TextRender()->Text(x - (TextWidth + 10.0f), (12.5f - 5.f) / 2.f, 5.0f, aTimeStr, -1.0f);
		GameClient()->m_HudEditor.EndTransform(HudEditorScope);
		return;
	}

	SUiLayoutBox TimeRootBox;
	TimeRootBox.m_X = x - (TextWidth + 15.0f);
	TimeRootBox.m_Y = 0.0f;
	TimeRootBox.m_W = TextWidth + 10.0f;
	TimeRootBox.m_H = 12.5f;

	CUiV2LayoutEngine LayoutEngine;
	SUiStyle TimeContainerStyle;
	TimeContainerStyle.m_Axis = EUiAxis::ROW;
	TimeContainerStyle.m_AlignItems = EUiAlign::START;
	TimeContainerStyle.m_JustifyContent = EUiAlign::START;
	TimeContainerStyle.m_Padding.m_Left = 5.0f;
	TimeContainerStyle.m_Padding.m_Right = 5.0f;
	TimeContainerStyle.m_Padding.m_Top = (12.5f - 5.0f) / 2.0f;
	TimeContainerStyle.m_Padding.m_Bottom = (12.5f - 5.0f) / 2.0f;

	std::vector<SUiLayoutChild> &vChildren = m_vLocalTimeLayoutChildrenScratch;
	if(vChildren.empty())
		vChildren.resize(1);
	vChildren[0] = SUiLayoutChild{};
	vChildren[0].m_Style.m_Width = SUiLength::Px(TextWidth);
	vChildren[0].m_Style.m_Height = SUiLength::Px(5.0f);
	LayoutEngine.ComputeChildren(TimeContainerStyle, TimeRootBox, vChildren);

	float BoxX = TimeRootBox.m_X;
	float BoxW = TimeRootBox.m_W;
	float TextX = vChildren[0].m_Box.m_X;
	const float TextY = vChildren[0].m_Box.m_Y;

	if(pAnimRuntime != nullptr)
	{
		const uint64_t BoxNode = HudLocalTimeNodeKey("box");
		const uint64_t TextNode = HudLocalTimeNodeKey("text");
		if(!m_LocalTimeV2AnimState.m_Initialized)
		{
			m_LocalTimeV2AnimState.m_TargetBoxX = BoxX;
			m_LocalTimeV2AnimState.m_TargetBoxW = BoxW;
			m_LocalTimeV2AnimState.m_TargetTextX = TextX;
			SetUiPresentationStateValue(*pAnimRuntime, BoxNode, EUiAnimProperty::POS_X, BoxX);
			SetUiPresentationStateValue(*pAnimRuntime, BoxNode, EUiAnimProperty::WIDTH, BoxW);
			SetUiPresentationStateValue(*pAnimRuntime, TextNode, EUiAnimProperty::POS_X, TextX);
			m_LocalTimeV2AnimState.m_Initialized = true;
		}

		BoxX = ResolveAnimatedLayoutValue(*pAnimRuntime, BoxNode, EUiAnimProperty::POS_X, BoxX, m_LocalTimeV2AnimState.m_TargetBoxX);
		BoxW = ResolveAnimatedLayoutValue(*pAnimRuntime, BoxNode, EUiAnimProperty::WIDTH, BoxW, m_LocalTimeV2AnimState.m_TargetBoxW);
		TextX = ResolveAnimatedLayoutValue(*pAnimRuntime, TextNode, EUiAnimProperty::POS_X, TextX, m_LocalTimeV2AnimState.m_TargetTextX);
	}

	const auto HudEditorScope = GameClient()->m_HudEditor.BeginTransform(EHudEditorElement::LocalTime, {BoxX, 0.0f, BoxW, 12.5f});
	Graphics()->DrawRect(BoxX, 0.0f, BoxW, 12.5f, ui_token::color::SURFACE_GLASS, HudEditorScope.m_Corners, ui_token::radius::BASE);
	TextRender()->Text(TextX, TextY, 5.0f, aTimeStr, -1.0f);
	GameClient()->m_HudEditor.EndTransform(HudEditorScope);

	// Graphics()->DrawRect(x - 30.0f, 0.0f, 25.0f, 12.5f, ColorRGBA(0.0f, 0.0f, 0.0f, 0.4f), IGraphics::CORNER_B, 3.75f);
	// TextRender()->Text(x - 25.0f, (12.5f - 5.f) / 2.f, 5.0f, aTimeStr, -1.0f);
}

void CHud::OnNewSnapshot()
{
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;
	if(!GameClient()->m_Snap.m_pGameInfoObj)
		return;

	int ClientId = -1;
	if(GameClient()->m_Snap.m_pLocalCharacter && !GameClient()->m_Snap.m_SpecInfo.m_Active && !(GameClient()->m_Snap.m_pGameInfoObj->m_GameStateFlags & GAMESTATEFLAG_GAMEOVER))
		ClientId = GameClient()->m_Snap.m_LocalClientId;
	else if(GameClient()->m_Snap.m_SpecInfo.m_Active)
		ClientId = GameClient()->m_Snap.m_SpecInfo.m_SpectatorId;

	if(ClientId < 0 || ClientId >= MAX_CLIENTS)
		return;

	const CNetObj_Character *pPrevChar = &GameClient()->m_Snap.m_aCharacters[ClientId].m_Prev;
	const CNetObj_Character *pCurChar = &GameClient()->m_Snap.m_aCharacters[ClientId].m_Cur;
	const float IntraTick = Client()->IntraGameTick(g_Config.m_ClDummy);
	CCharacter *pChar = GameClient()->m_PredictedWorld.GetCharacterById(ClientId);
	const uint32_t aSpeeds[] = {
		QmHudSnapshotSpeed(pPrevChar->m_VelX, pCurChar->m_VelX, IntraTick),
		pChar && pChar->IsGrounded() ? 0u : QmHudSnapshotSpeed(pPrevChar->m_VelY, pCurChar->m_VelY, IntraTick),
	};

	for(int i = 0; i < 2; i++)
	{
		const uint32_t AbsVel = aSpeeds[i];
		if(AbsVel > m_aPlayerSpeed[i])
		{
			m_aLastPlayerSpeedChange[i] = ESpeedChange::INCREASE;
		}
		if(AbsVel < m_aPlayerSpeed[i])
		{
			m_aLastPlayerSpeedChange[i] = ESpeedChange::DECREASE;
		}
		if(AbsVel < 2)
		{
			m_aLastPlayerSpeedChange[i] = ESpeedChange::NONE;
		}
		m_aPlayerSpeed[i] = AbsVel;
	}
}

static void RenderDrawingWheel(IGraphics *pGraphics, ITextRender *pText, vec2 Center, float Dt)
{
	const int Selected = DrawRoom::Selection();
	static float s_aFocus[6] = {};
	const ColorRGBA Ink(0.91f, 0.91f, 1.0f, 1);
	const float Pixel = qm_pie_menu_ui::PixelSize(pGraphics);
	const ColorRGBA aColors[] = {
		{0.46f, 0.32f, 0.65f, 0.96f}, {0.78f, 0.44f, 0.20f, 0.96f},
		{0.76f, 0.29f, 0.30f, 0.96f}, {0.30f, 0.49f, 0.68f, 0.96f},
		{0.27f, 0.57f, 0.41f, 0.96f}, {0.82f, 0.29f, 0.40f, 0.96f}};
	constexpr float Gap = 3.6f;
	qm_pie_menu_ui::DrawDisc(pGraphics, Center, 19.5f, ColorRGBA(0.15f, 0.13f, 0.19f, 0.90f));
	for(int i = 0; i < 6; ++i)
	{
		float &F = s_aFocus[i];
		F = mix(F, i == Selected ? 1.0f : 0.0f, 1 - std::exp(-26.0f * Dt));
		const float Angle = i * pi / 3;
		const float Start = i * 60.0f - 30.0f + Gap / 2;
		const auto C = aColors[i];
		const float Brightness = 0.92f + F * 0.30f;
		qm_pie_menu_ui::DrawSector(pGraphics, Center, 22.0f, 55 + 3 * F, Start, Start + 60 - Gap, Gap,
			ColorRGBA(C.r * Brightness, C.g * Brightness, C.b * Brightness, C.a));
		pGraphics->TextureClear();
		pGraphics->QuadsBegin();
		auto Dot = [&](vec2 P, float R, ColorRGBA Color) {
			pGraphics->SetColor(Color);
			pGraphics->DrawCircle(P.x, P.y, R, 16);
		};
		const vec2 Origin = Center + direction(Angle) * (38.0f + 1.5f * F);
		auto Line = [&](vec2 A, vec2 B, float Thickness = 1.45f) {
			A += Origin;
			B += Origin;
			const float Half = std::max(0.1f, (Thickness - Pixel) / 2);
			const vec2 Unit = normalize(vec2(A.y - B.y, B.x - A.x));
			const vec2 Normal = Unit * Half;
			const IGraphics::CFreeformItem Quad(A + Normal, B + Normal, A - Normal, B - Normal);
			pGraphics->SetColor(Ink);
			pGraphics->QuadsDrawFreeform(&Quad, 1);
			const IGraphics::CColorVertex aFringe[] = {{0, Ink}, {1, Ink}, {2, Ink.WithAlpha(0)}, {3, Ink.WithAlpha(0)}};
			pGraphics->SetColorVertex(aFringe, 4);
			for(float Sign : {-1.0f, 1.0f})
			{
				const auto In = Normal * Sign;
				const auto Out = Unit * ((Half + Pixel) * Sign);
				const IGraphics::CFreeformItem Edge(A + In, B + In, A + Out, B + Out);
				pGraphics->QuadsDrawFreeform(&Edge, 1);
			}
			Dot(A, Half, Ink);
			Dot(B, Half, Ink);
		};
		switch(i)
		{
		case 0:
			Line({-6, 6}, {-5, 2});
			Line({-6, 6}, {-2, 5});
			Line({-5, 2}, {3, -6});
			Line({-2, 5}, {6, -3});
			Line({3, -6}, {6, -3});
			Line({1, -4}, {4, -1});
			Line({-5, 2}, {-2, 5});
			break;
		case 1:
			Line({-5, 5}, {5, -5});
			Dot(Origin + vec2(-5, 5), 1.7f, Ink);
			Dot(Origin + vec2(5, -5), 1.7f, Ink);
			break;
		case 2:
			Line({-5, 5}, {5, -5}, 1.8f);
			Line({-2, -5}, {5, -5}, 1.8f);
			Line({5, 2}, {5, -5}, 1.8f);
			break;
		case 3:
			pGraphics->QuadsEnd();
			qm_pie_menu_ui::DrawSector(pGraphics, Origin, 5, 6.5f, 0, 360, 0, Ink);
			pGraphics->QuadsBegin();
			break;
		case 4:
			Line({-5, -5}, {5, -5});
			Line({5, -5}, {5, 5});
			Line({5, 5}, {-5, 5});
			Line({-5, 5}, {-5, -5});
			break;
		case 5:
			Line({-6, 2}, {2, -6});
			Line({2, -6}, {6, -2});
			Line({6, -2}, {-1, 5});
			Line({-6, 2}, {-3, 5});
			Line({-3, 5}, {6, 5});
			Line({-3, -1}, {1, 3});
			break;
		}
		pGraphics->QuadsEnd();
	}
	const char *pLabel = Localize(DrawRoom::Tools[Selected]);
	const float Font = std::min(6.5f, 228.0f / std::max(1.0f, pText->TextWidth(6, pLabel)));
	pText->Text(Center.x - pText->TextWidth(Font, pLabel) / 2, Center.y - Font / 2, Font, pLabel, -1);
}

void CHud::OnRender()
{
	// 计分板、隐藏 HUD 和提前返回的帧都不能沿用上帧的列表占位。
	m_FrozenHudRect = {};
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;

	if(!GameClient()->m_Snap.m_pGameInfoObj)
		return;

	// 合影超采样静帧：抓帧那一帧整块 HUD 都不画，成片只留世界与名字牌。
	// 开关是 IClient::PoseCaptureActive（只在抓帧的几帧为真），状态栏与聊天
	// 在各自组件的 OnRender 里用同一个开关收掉。
	if(Client()->PoseCaptureActive())
		return;

	m_Width = 300.0f * Graphics()->ScreenAspect();
	m_Height = 300.0f;
	Graphics()->MapScreen(0.0f, 0.0f, m_Width, m_Height);
	m_MainIslandAnchorValid = false;
	UpdateSwitchCountdownTracker();
	UpdateHookCountdownTracker();
	const bool ShowMediaIsland = HasVisibleMediaIsland();
	if(!ShowMediaIsland)
	{
		for(auto &Progress : m_aIslandMapProgress)
			Progress.Reset();
		RelaxMediaIslandEntranceSprings(GameClient()->UiRuntimeV2()->AnimRuntime());
		m_MediaIslandAnimState.Reset();
		m_MediaIslandLastVisibleRectValid = false;
	}

#if defined(CONF_VIDEORECORDER)
	const bool VideoRendering = IVideo::Current() != nullptr;
#else
	const bool VideoRendering = false;
#endif
	// 回放/导出走独立显示选项；其余情况沿用 cl_showhud / cl_video_showhud。
	const auto DisplaySettings = qm_demo_display::Resolve(g_Config, Client()->State() == IClient::STATE_DEMOPLAYBACK || GameClient()->ReplaySessionStatus().ViewMode(), VideoRendering);
	const bool MainHudVisible = DisplaySettings.m_Hud;
	const bool RenderDemoOnly = DisplaySettings.m_RenderDemoOnly;
	const bool FocusSpectatorHudVisible = !RenderDemoOnly && ShouldRenderFocusSpectatorHud(
									 GameClient()->m_Snap.m_SpecInfo.m_Active,
									 g_Config.m_ClShowhudSpectator != 0,
									 MainHudVisible,
									 GetQmFocusModeDecisions().m_HideHud);
	const bool LocalCharacterHudVisible = !GameClient()->ReplaySessionStatus().ViewMode() && GameClient()->m_Snap.m_pLocalCharacter &&
					      !GameClient()->m_Snap.m_SpecInfo.m_Active &&
					      !(GameClient()->m_Snap.m_pGameInfoObj->m_GameStateFlags & GAMESTATEFLAG_GAMEOVER);
	bool PlayerStateRendered = false;
	if(MainHudVisible)
	{
		if(LocalCharacterHudVisible)
		{
			if(g_Config.m_ClShowhudHealthAmmo)
			{
				float HudMainHeight = 0.0f;
				if(GameClient()->m_GameInfo.m_HudHealthArmor)
					HudMainHeight = std::max(HudMainHeight, 24.0f);
				if(GameClient()->m_GameInfo.m_HudAmmo)
					HudMainHeight = std::max(HudMainHeight, GameClient()->m_GameInfo.m_HudHealthArmor ? 36.0f : 12.0f);
				const auto HudMainScope = GameClient()->m_HudEditor.BeginTransform(EHudEditorElement::HudMain, {5.0f, 5.0f, 144.0f, std::max(HudMainHeight, 12.0f)});
				RenderAmmoHealthAndArmor(GameClient()->m_Snap.m_pLocalCharacter);
				GameClient()->m_HudEditor.EndTransform(HudMainScope);
			}
			if(GameClient()->m_Snap.m_aCharacters[GameClient()->m_Snap.m_LocalClientId].m_HasExtendedData && g_Config.m_ClShowhudDDRace && GameClient()->m_GameInfo.m_HudDDRace)
			{
				const auto HudPlayerStateScope = GameClient()->m_HudEditor.BeginTransform(EHudEditorElement::HudPlayerState, {0.0f, 5.0f, 180.0f, 110.0f});
				RenderPlayerState(GameClient()->m_Snap.m_LocalClientId);
				PlayerStateRendered = true;
				GameClient()->m_HudEditor.EndTransform(HudPlayerStateScope);
			}
			if(!ShowMediaIsland)
				RenderSpectatorCount();
			RenderMovementInformation();
		}
		else if(GameClient()->m_Snap.m_SpecInfo.m_Active || GameClient()->ReplaySessionStatus().ViewMode())
		{
			const int SpectatorId = !GameClient()->ReplaySessionStatus().ViewMode() && GameClient()->m_Snap.m_SpecInfo.m_Active ? GameClient()->m_Snap.m_SpecInfo.m_SpectatorId : SPEC_FREEVIEW;
			if(SpectatorId != SPEC_FREEVIEW && g_Config.m_ClShowhudHealthAmmo)
			{
				float HudMainHeight = 0.0f;
				if(GameClient()->m_GameInfo.m_HudHealthArmor)
					HudMainHeight = std::max(HudMainHeight, 24.0f);
				if(GameClient()->m_GameInfo.m_HudAmmo)
					HudMainHeight = std::max(HudMainHeight, GameClient()->m_GameInfo.m_HudHealthArmor ? 36.0f : 12.0f);
				const auto HudMainScope = GameClient()->m_HudEditor.BeginTransform(EHudEditorElement::HudMain, {5.0f, 5.0f, 144.0f, std::max(HudMainHeight, 12.0f)});
				RenderAmmoHealthAndArmor(&GameClient()->m_Snap.m_aCharacters[SpectatorId].m_Cur);
				GameClient()->m_HudEditor.EndTransform(HudMainScope);
			}
			if(SpectatorId != SPEC_FREEVIEW &&
				GameClient()->m_Snap.m_aCharacters[SpectatorId].m_HasExtendedData &&
				g_Config.m_ClShowhudDDRace &&
				(!GameClient()->m_MultiView.IsActivated() || GameClient()->m_MultiView.ShowHud()) &&
				GameClient()->m_GameInfo.m_HudDDRace)
			{
				const auto HudPlayerStateScope = GameClient()->m_HudEditor.BeginTransform(EHudEditorElement::HudPlayerState, {0.0f, 5.0f, 180.0f, 110.0f});
				RenderPlayerState(SpectatorId);
				PlayerStateRendered = true;
				GameClient()->m_HudEditor.EndTransform(HudPlayerStateScope);
			}
			RenderMovementInformation();
			RenderSpectatorHud();
		}

		RenderMapProgressBar();
		if(g_Config.m_ClShowhudTimer && !ShowMediaIsland)
			RenderGameTimer();
		RenderPauseNotification();
		RenderSuddenDeath();
		if(g_Config.m_ClShowhudScore)
			RenderScoreHud();
		if(ExDisplay::StatusBar)
			RenderStatusBar();
		if(ExDisplay::PlayerBelow)
			RenderPlayerBelow();
		RenderDummyActions();
		RenderWarmupTimer();
		RenderFrozenHud();
		RenderDummyMiniMap();
		RenderTextInfo();
		GameClient()->m_TClient.RenderCenterLines();
		RenderFollowSwitchCountdowns();
		RenderFollowHookCountdown();
		// 同一帧只读一次消息槽，让内嵌歌词、歌词附岛与通知同时切换。
		const auto &Message = GameClient()->m_IslandMessages.Current();
		const bool ShowMessage = Message.m_Kind != QmIslandMessages::EKind::NONE;
		m_MessageSurfaceDrawn = false;
		m_MessageMotion.Update(Message, time_get(), time_freq(), g_Config.m_QmUiMotionLevel);
		if(ShowMediaIsland)
			RenderMediaIsland(ShowMessage);
		else
			RenderLocalTime((m_Width / 7) * 3);
		RenderAttachedIslands(Message);
		if(LocalCharacterHudVisible || GameClient()->ReplaySessionStatus().ViewMode())
			RenderDDRaceEffects();
		if(Client()->State() != IClient::STATE_DEMOPLAYBACK)
			RenderConnectionWarning();
		RenderTeambalanceWarning();
		GameClient()->m_Voting.Render();
		if(g_Config.m_ClShowRecord)
			RenderRecord();
	}
	else if(FocusSpectatorHudVisible)
	{
		RenderSpectatorHud();
	}
	if(!PlayerStateRendered)
		m_WeaponBarAnim.Reset();
	if(!RenderDemoOnly)
	{
		if(!DrawRoom::Wheel)
			RenderCursor();
		else
		{
			Graphics()->MapScreen(0, 0, m_Width, m_Height);
			RenderDrawingWheel(Graphics(), TextRender(), vec2(m_Width / 2, m_Height / 2), Client()->RenderFrameTime());
			RenderTools()->RenderCursor(vec2(m_Width / 2 + DrawRoom::X, m_Height / 2 + DrawRoom::Y), 12.0f);
		}
	}
}

void CHud::OnMessage(int MsgType, void *pRawMsg)
{
	if(MsgType == NETMSGTYPE_SV_DDRACETIME || MsgType == NETMSGTYPE_SV_DDRACETIMELEGACY)
	{
		CNetMsg_Sv_DDRaceTime *pMsg = (CNetMsg_Sv_DDRaceTime *)pRawMsg;

		m_DDRaceTime = pMsg->m_Time;

		m_ShowFinishTime = pMsg->m_Finish != 0;

		if(!m_ShowFinishTime)
		{
			m_TimeCpDiff = (float)pMsg->m_Check / 100;
			m_TimeCpLastReceivedTick = Client()->GameTick(g_Config.m_ClDummy);
		}
		else
		{
			m_FinishTimeDiff = (float)pMsg->m_Check / 100;
			m_FinishTimeLastReceivedTick = Client()->GameTick(g_Config.m_ClDummy);
		}
	}
	else if(MsgType == NETMSGTYPE_SV_RECORD || MsgType == NETMSGTYPE_SV_RECORDLEGACY)
	{
		CNetMsg_Sv_Record *pMsg = (CNetMsg_Sv_Record *)pRawMsg;

		// NETMSGTYPE_SV_RACETIME on old race servers
		if(MsgType == NETMSGTYPE_SV_RECORDLEGACY && GameClient()->m_GameInfo.m_DDRaceRecordMessage)
		{
			m_DDRaceTime = pMsg->m_ServerTimeBest; // First value: m_Time

			m_FinishTimeLastReceivedTick = Client()->GameTick(g_Config.m_ClDummy);

			if(pMsg->m_PlayerTimeBest) // Second value: m_Check
			{
				m_TimeCpDiff = (float)pMsg->m_PlayerTimeBest / 100;
				m_TimeCpLastReceivedTick = Client()->GameTick(g_Config.m_ClDummy);
			}
		}
		else if(MsgType == NETMSGTYPE_SV_RECORD || GameClient()->m_GameInfo.m_RaceRecordMessage)
		{
			// ignore m_ServerTimeBest, it's handled by the game client
			m_aPlayerRecord[g_Config.m_ClDummy] = (float)pMsg->m_PlayerTimeBest / 100;
		}
	}
}

void CHud::RenderDDRaceEffects()
{
	// Rank 1 查看模式没有在线服务器的 SV_DDRACETIME/SV_RACEFINISH 实时消息；
	// 用回放时间线里的成绩消息驱动同一套原生 Finish / 检查点差值表现，
	// 停留 4 秒 + 淡出 2 秒也随独立播放头推进。
	CRankGhost::SViewState ViewState;
	if(GameClient()->m_RankGhost.GetViewState(ViewState))
	{
		const float FinishAge = std::max(0.0f, ViewState.m_CurSeconds - ViewState.m_FinishSeconds);
		const bool FinishVisible = ViewState.m_Finished && FinishAge < 6.0f;
		const bool CpDiffVisible = !FinishVisible && ViewState.m_HasCpDiff &&
					   ViewState.m_CpDiffAgeSeconds < 6.0f && g_Config.m_ClShowhudTimeCpDiff != 0;
		if(!FinishVisible && !CpDiffVisible)
			return;

		char aBuf[64];
		char aTime[32];
		float Alpha = 0.0f;
		// 检查点差值是单行小字（10），终点成绩是 12，带差值时再占一行
		float EffectHeight = 10.0f;
		if(FinishVisible)
		{
			str_time((int64_t)std::llround(ViewState.m_FinishSeconds * 100.0f), TIME_HOURS_CENTISECS, aTime, sizeof(aTime));
			str_format(aBuf, sizeof(aBuf), "Finish time: %s", aTime);
			// 与原生一致：差值行存在时整体高度按两行算，避开媒体岛
			EffectHeight = ViewState.m_HasFinishDiff ? 24.0f : 12.0f;
		}
		else
		{
			// 与原生检查点差值同一格式：负值绿色、正值红色、零白色
			if(ViewState.m_CpDiffSeconds < 0.0f)
			{
				str_time_float(-ViewState.m_CpDiffSeconds, TIME_HOURS_CENTISECS, aTime, sizeof(aTime));
				str_format(aBuf, sizeof(aBuf), "-%s", aTime);
			}
			else
			{
				str_time_float(ViewState.m_CpDiffSeconds, TIME_HOURS_CENTISECS, aTime, sizeof(aTime));
				str_format(aBuf, sizeof(aBuf), "+%s", aTime);
			}
		}
		Alpha = FinishVisible ? (FinishAge <= 4.0f ? 1.0f : (6.0f - FinishAge) / 2.0f) :
					(ViewState.m_CpDiffAgeSeconds <= 4.0f ? 1.0f : (6.0f - ViewState.m_CpDiffAgeSeconds) / 2.0f);

		if(FinishVisible)
			TextRender()->TextColor(1.0f, 1.0f, 1.0f, Alpha);
		else if(ViewState.m_CpDiffSeconds > 0.0f)
			TextRender()->TextColor(1.0f, 0.5f, 0.5f, Alpha); // red
		else if(ViewState.m_CpDiffSeconds < 0.0f)
			TextRender()->TextColor(0.5f, 1.0f, 0.5f, Alpha); // green
		else
			TextRender()->TextColor(1.0f, 1.0f, 1.0f, Alpha);

		const float MainFontSize = FinishVisible ? 12.0f : 10.0f;
		const float EffectWidth = TextRender()->TextWidth(MainFontSize, aBuf);
		const float EffectX = 150 * Graphics()->ScreenAspect() - EffectWidth / 2;
		const float EffectY = QmHudTopEffectY(20.0f, EffectHeight, EffectX, EffectX + EffectWidth, m_MediaIslandLastVisibleRect, m_MediaIslandLastVisibleRectValid);
		CTextCursor Cursor;
		Cursor.SetPosition(vec2(EffectX, EffectY));
		Cursor.m_FontSize = MainFontSize;
		TextRender()->RecreateTextContainer(m_DDRaceEffectsTextContainerIndex, &Cursor, aBuf);

		if(FinishVisible && ViewState.m_HasFinishDiff && m_DDRaceEffectsTextContainerIndex.Valid())
		{
			const float Diff = ViewState.m_FinishDiffSeconds;
			if(Diff < 0.0f)
			{
				str_time_float(-Diff, TIME_HOURS_CENTISECS, aTime, sizeof(aTime));
				str_format(aBuf, sizeof(aBuf), "-%s", aTime);
				TextRender()->TextColor(0.5f, 1.0f, 0.5f, Alpha); // green
			}
			else
			{
				str_time_float(Diff, TIME_HOURS_CENTISECS, aTime, sizeof(aTime));
				str_format(aBuf, sizeof(aBuf), "+%s", aTime);
				TextRender()->TextColor(1.0f, 0.5f, 0.5f, Alpha); // red
			}
			CTextCursor DiffCursor;
			DiffCursor.SetPosition(vec2(150 * Graphics()->ScreenAspect() - TextRender()->TextWidth(10, aBuf) / 2, EffectY + 14.0f));
			DiffCursor.m_FontSize = 10.0f;
			TextRender()->AppendTextContainer(m_DDRaceEffectsTextContainerIndex, &DiffCursor, aBuf);
		}

		if(m_DDRaceEffectsTextContainerIndex.Valid())
		{
			auto OutlineColor = TextRender()->DefaultTextOutlineColor();
			OutlineColor.a *= Alpha;
			TextRender()->RenderTextContainer(m_DDRaceEffectsTextContainerIndex, TextRender()->DefaultTextColor(), OutlineColor);
		}
		TextRender()->TextColor(TextRender()->DefaultTextColor());
		return;
	}

	if(m_DDRaceTime)
	{
		char aBuf[64];
		char aTime[32];
		const int CurrentTick = Client()->GameTick(g_Config.m_ClDummy);
		const int ReceivedTick = m_ShowFinishTime ? m_FinishTimeLastReceivedTick : m_TimeCpLastReceivedTick;
		const float Alpha = QmHudRaceEffectAlpha(CurrentTick, ReceivedTick, Client()->GameTickSpeed());
		if(m_ShowFinishTime && Alpha > 0.0f)
		{
			if(GameClient()->m_FinishSummary.Visible() || m_MediaIslandAnimState.m_FinishSummaryProgress > 0.001f)
				return;
			str_time(m_DDRaceTime, TIME_HOURS_CENTISECS, aTime, sizeof(aTime));
			str_format(aBuf, sizeof(aBuf), "Finish time: %s", aTime);

			TextRender()->TextColor(1, 1, 1, Alpha);
			const float EffectWidth = TextRender()->TextWidth(12, aBuf);
			const float EffectX = 150 * Graphics()->ScreenAspect() - EffectWidth / 2;
			const float EffectHeight = m_FinishTimeDiff != 0.0f ? 24.0f : 12.0f;
			const float EffectY = QmHudTopEffectY(20.0f, EffectHeight, EffectX, EffectX + EffectWidth, m_MediaIslandLastVisibleRect, m_MediaIslandLastVisibleRectValid);
			CTextCursor Cursor;
			Cursor.SetPosition(vec2(EffectX, EffectY));
			Cursor.m_FontSize = 12.0f;
			TextRender()->RecreateTextContainer(m_DDRaceEffectsTextContainerIndex, &Cursor, aBuf);
			if(m_FinishTimeDiff != 0.0f && m_DDRaceEffectsTextContainerIndex.Valid())
			{
				if(m_FinishTimeDiff < 0)
				{
					str_time_float(-m_FinishTimeDiff, TIME_HOURS_CENTISECS, aTime, sizeof(aTime));
					str_format(aBuf, sizeof(aBuf), "-%s", aTime);
					TextRender()->TextColor(0.5f, 1.0f, 0.5f, Alpha); // green
				}
				else
				{
					str_time_float(m_FinishTimeDiff, TIME_HOURS_CENTISECS, aTime, sizeof(aTime));
					str_format(aBuf, sizeof(aBuf), "+%s", aTime);
					TextRender()->TextColor(1.0f, 0.5f, 0.5f, Alpha); // red
				}
				CTextCursor DiffCursor;
				DiffCursor.SetPosition(vec2(150 * Graphics()->ScreenAspect() - TextRender()->TextWidth(10, aBuf) / 2, EffectY + 14.0f));
				DiffCursor.m_FontSize = 10.0f;
				TextRender()->AppendTextContainer(m_DDRaceEffectsTextContainerIndex, &DiffCursor, aBuf);
			}
			if(m_DDRaceEffectsTextContainerIndex.Valid())
			{
				auto OutlineColor = TextRender()->DefaultTextOutlineColor();
				OutlineColor.a *= Alpha;
				TextRender()->RenderTextContainer(m_DDRaceEffectsTextContainerIndex, TextRender()->DefaultTextColor(), OutlineColor);
			}
			TextRender()->TextColor(TextRender()->DefaultTextColor());
		}
		else if(g_Config.m_ClShowhudTimeCpDiff && !m_ShowFinishTime && Alpha > 0.0f)
		{
			if(m_TimeCpDiff < 0)
			{
				str_time_float(-m_TimeCpDiff, TIME_HOURS_CENTISECS, aTime, sizeof(aTime));
				str_format(aBuf, sizeof(aBuf), "-%s", aTime);
			}
			else
			{
				str_time_float(m_TimeCpDiff, TIME_HOURS_CENTISECS, aTime, sizeof(aTime));
				str_format(aBuf, sizeof(aBuf), "+%s", aTime);
			}

			if(m_TimeCpDiff > 0)
				TextRender()->TextColor(1.0f, 0.5f, 0.5f, Alpha); // red
			else if(m_TimeCpDiff < 0)
				TextRender()->TextColor(0.5f, 1.0f, 0.5f, Alpha); // green
			else if(!m_TimeCpDiff)
				TextRender()->TextColor(1, 1, 1, Alpha); // white

			const float EffectWidth = TextRender()->TextWidth(10, aBuf);
			const float EffectX = 150 * Graphics()->ScreenAspect() - EffectWidth / 2;
			const float EffectY = QmHudTopEffectY(20.0f, 10.0f, EffectX, EffectX + EffectWidth, m_MediaIslandLastVisibleRect, m_MediaIslandLastVisibleRectValid);
			CTextCursor Cursor;
			Cursor.SetPosition(vec2(EffectX, EffectY));
			Cursor.m_FontSize = 10.0f;
			TextRender()->RecreateTextContainer(m_DDRaceEffectsTextContainerIndex, &Cursor, aBuf);

			if(m_DDRaceEffectsTextContainerIndex.Valid())
			{
				auto OutlineColor = TextRender()->DefaultTextOutlineColor();
				OutlineColor.a *= Alpha;
				TextRender()->RenderTextContainer(m_DDRaceEffectsTextContainerIndex, TextRender()->DefaultTextColor(), OutlineColor);
			}
			TextRender()->TextColor(TextRender()->DefaultTextColor());
		}
	}
}

void CHud::RenderRecord()
{
	if(GameClient()->m_MapBestTimeSeconds != FinishTime::UNSET && GameClient()->m_MapBestTimeSeconds != FinishTime::NOT_FINISHED_MILLIS)
	{
		char aBuf[64];
		TextRender()->Text(5, 75, 6, Localize("Server best:"), -1.0f);
		char aTime[32];
		int64_t TimeCentiseconds = static_cast<int64_t>(GameClient()->m_MapBestTimeSeconds) * 100 + static_cast<int64_t>(GameClient()->m_MapBestTimeMillis) / 10;
		str_time(TimeCentiseconds, TIME_HOURS_CENTISECS, aTime, sizeof(aTime));
		str_format(aBuf, sizeof(aBuf), "%s%s", GameClient()->m_MapBestTimeSeconds > 3600 ? "" : "   ", aTime);
		TextRender()->Text(53, 75, 6, aBuf, -1.0f);
	}

	if(GameClient()->m_ReceivedDDNetPlayerFinishTimes)
	{
		const int LocalId = GameClient()->m_aLocalIds[g_Config.m_ClDummy];
		if(!QmHudHasClientTarget(LocalId))
			return;

		const auto &LocalClient = GameClient()->m_aClients[LocalId];
		const int PlayerTimeSeconds = LocalClient.m_FinishTimeSeconds;
		if(PlayerTimeSeconds != FinishTime::NOT_FINISHED_MILLIS)
		{
			char aBuf[64];
			TextRender()->Text(5, 82, 6, Localize("Personal best:"), -1.0f);
			char aTime[32];
			const int PlayerTimeMillis = LocalClient.m_FinishTimeMillis;
			int64_t TimeCentiseconds = static_cast<int64_t>(PlayerTimeSeconds) * 100 + static_cast<int64_t>(PlayerTimeMillis) / 10;
			str_time(TimeCentiseconds, TIME_HOURS_CENTISECS, aTime, sizeof(aTime));
			str_format(aBuf, sizeof(aBuf), "%s%s", PlayerTimeSeconds > 3600 ? "" : "   ", aTime);
			TextRender()->Text(53, 82, 6, aBuf, -1.0f);
		}
	}
	else
	{
		const float PlayerRecord = m_aPlayerRecord[g_Config.m_ClDummy];
		if(PlayerRecord > 0.0f)
		{
			char aBuf[64];
			TextRender()->Text(5, 82, 6, Localize("Personal best:"), -1.0f);
			char aTime[32];
			str_time_float(PlayerRecord, TIME_HOURS_CENTISECS, aTime, sizeof(aTime));
			str_format(aBuf, sizeof(aBuf), "%s%s", PlayerRecord > 3600 ? "" : "   ", aTime);
			TextRender()->Text(53, 82, 6, aBuf, -1.0f);
		}
	}
}

void CHud::RenderAttachedIslands(const QmIslandMessages::SMessage &Message)
{
	// 计时只跟着分支世界推进的 tick 走，不走墙钟：进入练习起算，
	// /r、传送、重开、死亡回退都不清零，显示的是整段练习会话的用时。
	const SHudPracticeIslandText Text = QmHudPracticeIslandText(
		GameClient()->m_FastPractice.Enabled(), g_Config.m_QmFastPracticeTimer != 0,
		GameClient()->m_FastPractice.PracticeRunCentiseconds(),
		Localize("Fast practice"), Localize("Available practice commands: "));
	const bool ShowMessage = Message.m_Kind != QmIslandMessages::EKind::NONE;
	if(Text.m_RowCount <= 0 && !ShowMessage)
		return;

	CUIRect Anchor = m_MainIslandAnchorValid ? m_MainIslandAnchor : CUIRect{m_Width * 0.5f - 52.5f, 5.0f, 105.0f, 11.2f};
	if(ShowMessage && !m_MessageSurfaceDrawn)
	{
		const auto Capsule = m_MessageMotion.Layout(Anchor, m_Height);
		QmRenderIslandMessage(*Graphics(), *TextRender(), *Ui(), Capsule, m_MessageSurfaceDrawn, Message, m_QqIcon);
		if(Capsule.m_Rect.h > 0.0f)
			Anchor = QmIslandPracticeAnchor(Anchor, {Anchor.x, Capsule.m_Rect.y, Anchor.w, Capsule.m_Rect.h});
	}
	if(Text.m_RowCount > 0)
		RenderPracticeIsland(Text, Anchor, true);
}

void CHud::RenderPracticeIsland(const SHudPracticeIslandText &Text, const CUIRect &Anchor, bool FollowWidth)
{
	constexpr float FontSize = 4.368f;
	constexpr float PaddingX = 4.9f;
	constexpr float RowHeight = 4.9f;
	constexpr float VerticalPadding = 1.75f;
	const float PanelHeight = VerticalPadding * 2.0f + RowHeight * Text.m_RowCount;

	const auto PreviousPreset = TextRender()->GetFontPreset();
	const auto PreviousFlags = TextRender()->GetRenderFlags();
	const auto PreviousOutline = TextRender()->GetTextOutlineColor();
	TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
	TextRender()->SetRenderFlags(0);
	TextRender()->TextOutlineColor(0.0f, 0.0f, 0.0f, 0.42f);

	const float RowsWidth = std::max(TextRender()->TextWidth(FontSize, Text.m_aPrimary),
		TextRender()->TextWidth(FontSize, Text.m_aSecondary));
	// 跟随主岛宽度时与歌词附岛同宽；关闭跟随时至少保留 105 单位，长译文按内容扩张。
	const float ContentWidth = std::max(FollowWidth ? Anchor.w : 105.0f, RowsWidth + PaddingX * 2.0f);
	const float PanelWidth = std::clamp(ContentWidth, 70.0f, std::max(70.0f, m_Width - 8.0f));
	const float PanelX = std::clamp(Anchor.x + (Anchor.w - PanelWidth) * 0.5f, 4.0f, std::max(4.0f, m_Width - 4.0f - PanelWidth));
	const float PanelY = QmIslandAttachmentY(Anchor, PanelHeight, m_Height);

	ColorRGBA Background = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_QmHudIslandBgColor));
	Background.a = std::clamp(g_Config.m_QmHudIslandBgOpacity / 100.0f, 0.0f, 1.0f);
	DrawSmoothRoundedRect(Graphics(), PanelX, PanelY, PanelWidth, PanelHeight,
		std::min(PanelHeight * 0.5f, 4.9f), Background);

	const char *apRows[] = {Text.m_aPrimary, Text.m_aSecondary};
	const CUIRect TextRect{PanelX + PaddingX, PanelY + VerticalPadding,
		std::max(0.0f, PanelWidth - PaddingX * 2.0f), std::max(0.0f, PanelHeight - VerticalPadding * 2.0f)};
	QmRenderLyricsRows(*Graphics(), *TextRender(), TextRect, apRows, Text.m_RowCount, FontSize,
		ui_token::color::ADAPTIVE_ON_DARK.WithAlpha(0.90f), 0.0f);

	TextRender()->SetFontPreset(PreviousPreset);
	TextRender()->SetRenderFlags(PreviousFlags);
	TextRender()->TextOutlineColor(PreviousOutline);
}
