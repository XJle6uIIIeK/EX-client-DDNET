#include "trails.h"

#include <base/math.h>

#include <engine/graphics.h>
#include <engine/shared/config.h>

#include <generated/client_data.h>

#include <game/client/components/effects.h>
#include <game/client/components/qmclient/tee_trail_render.h>
#include <game/client/gameclient.h>

#include <algorithm>
#include <cmath>

void CTrails::OnReset()
{
	for(auto &State : m_aTrailStates)
		State.Reset();
	m_Clock.Reset();
	m_vHistory.clear();
	m_vFrameQuads.clear();
	std::fill(std::begin(m_aPositionSources), std::end(m_aPositionSources), -1);
	m_LastDummy = m_LastStyle = m_LastLength = -1;
}

void CTrails::OnNewSnapshot()
{
	// 快速死亡再出生可能发生在两帧渲染之间，因此在快照入口清理，而非只检查 OnRender。
	for(int ClientId = 0; ClientId < MAX_CLIENTS; ++ClientId)
		if(!GameClient()->m_Snap.m_aCharacters[ClientId].m_Active)
		{
			m_aTrailStates[ClientId].Reset();
			if(!m_vHistory.empty())
				m_vHistory[ClientId] = {};
		}
	for(int i = 0; i < Client()->SnapNumItems(IClient::SNAP_CURRENT); ++i)
	{
		const IClient::CSnapItem Item = Client()->SnapGetItem(IClient::SNAP_CURRENT, i);
		if(Item.m_Type == NETEVENTTYPE_DEATH)
		{
			const int ClientId = static_cast<const CNetEvent_Death *>(Item.m_pData)->m_ClientId;
			if(ClientId >= 0 && ClientId < MAX_CLIENTS)
			{
				m_aTrailStates[ClientId].Reset();
				if(!m_vHistory.empty())
					m_vHistory[ClientId] = {};
			}
		}
	}
}

void CTrails::RenderTeeTrails()
{
	if(GameClient()->IsRenderingDummyMiniMap())
		return;
	if(!g_Config.m_QmTeeTrail)
	{
		OnReset();
		return;
	}
	const int Style = qm_tee_trail::ResolveStyle(g_Config.m_QmTeeTrailStyle);
	if(m_LastStyle != Style || m_LastLength != g_Config.m_QmTeeTrailLength)
		OnReset();
	const bool DummyChanged = m_LastDummy >= 0 && m_LastDummy != g_Config.m_ClDummy;
	m_LastDummy = g_Config.m_ClDummy;
	m_LastStyle = Style;
	m_LastLength = g_Config.m_QmTeeTrailLength;
	if(Style == qm_tee_trail::STYLE_ORIGINAL)
	{
		if(DummyChanged)
			m_vHistory.clear();
		RenderTClientTrails();
		return;
	}

	float X0, Y0, X1, Y1;
	Graphics()->GetScreen(&X0, &Y0, &X1, &Y1);
	const float PixelSize = std::max(0.025f, (X1 - X0) / std::max(1, Graphics()->ScreenWidth()));
	const bool ZoomAllowed = GameClient()->m_Camera.ZoomAllowed();
	// 两条连接的快照时钟有偏差；切换帧只计入真实帧间隔，Demo 仍跟随游戏时间。
	const double GameTime = double(Client()->PrevGameTick(g_Config.m_ClDummy)) + Client()->IntraGameTickSincePrev(g_Config.m_ClDummy);
	const double Time = m_Clock.Update(GameTime, double(Client()->RenderFrameTime()) * Client()->GameTickSpeed(), DummyChanged);
	const auto Prepare = [&](std::vector<qm_tee_trail::SQuad> &vFrame) {
		for(int ClientId = 0; ClientId < MAX_CLIENTS; ++ClientId)
		{
			auto &State = m_aTrailStates[ClientId];
			const bool Local = GameClient()->IsLocalClientId(ClientId);
			if(!GameClient()->m_Snap.m_aCharacters[ClientId].m_Active || (!Local && (!g_Config.m_QmTeeTrailOthers || !ZoomAllowed)))
			{
				State.Reset();
				continue;
			}
			const auto &Data = GameClient()->m_aClients[ClientId];
			const auto &Snapshot = GameClient()->m_Snap.m_aCharacters[ClientId];
			const float Intra = std::clamp(Data.m_IsPredicted ? Client()->PredIntraGameTick(g_Config.m_ClDummy) : Client()->IntraGameTick(g_Config.m_ClDummy), 0.0f, 1.0f);
			const vec2 Velocity = mix(vec2(Data.m_RenderPrev.m_VelX, Data.m_RenderPrev.m_VelY), vec2(Data.m_RenderCur.m_VelX, Data.m_RenderCur.m_VelY), Intra) / 256.0f;
			const float Speed = length(Velocity);
			const float MovementBudget = Data.m_RenderCur.m_Weapon == WEAPON_NINJA ? std::max(Speed, float(g_pData->m_Weapons.m_Ninja.m_Velocity)) : Speed;
			const bool UnpredictedInFreeze = g_Config.m_QmUnpredOthersInFreeze && Client()->m_IsLocalFrozen;
			// 与 UpdateRenderedCharacters 的 ghost 分支对齐，显隐变化也会切换位置来源。
			const bool SwappedGhostPosition = Data.m_IsPredicted && !Data.m_IsPredictedLocal && !UnpredictedInFreeze &&
							  g_Config.m_QmShowOthersGhosts && g_Config.m_QmSwapGhosts && !(Data.m_FreezeEnd > 0 && g_Config.m_QmHideFrozenGhosts);
			const int Source = int(Data.m_IsPredicted) | (g_Config.m_QmRemoveAnti << 1) | (int(UnpredictedInFreeze) << 2) |
					   (g_Config.m_QmSwapGhosts << 3) | (int(GameClient()->m_TClient.IsFastInputActive()) << 4) | (int(SwappedGhostPosition) << 5);
			const bool SourceChanged = m_aPositionSources[ClientId] != Source;
			m_aPositionSources[ClientId] = Source;
			// 拦截传送端点的插值窗口，否则远端 Tee 会在几帧内沿传送直线留下假轨迹。
			const float RenderJump = distance(vec2(Data.m_RenderPrev.m_X, Data.m_RenderPrev.m_Y), vec2(Data.m_RenderCur.m_X, Data.m_RenderCur.m_Y));
			const float ServerJump = distance(vec2(Snapshot.m_Prev.m_X, Snapshot.m_Prev.m_Y), vec2(Snapshot.m_Cur.m_X, Snapshot.m_Cur.m_Y));
			const float ServerSpeed = std::max(length(vec2(Snapshot.m_Prev.m_VelX, Snapshot.m_Prev.m_VelY)), length(vec2(Snapshot.m_Cur.m_VelX, Snapshot.m_Cur.m_VelY))) / 256.0f;
			const int TickGap = std::max(1, Client()->GameTick(g_Config.m_ClDummy) - Client()->PrevGameTick(g_Config.m_ClDummy));
			const float ServerMovementBudget = Snapshot.m_Cur.m_Weapon == WEAPON_NINJA ? std::max(ServerSpeed, float(g_pData->m_Weapons.m_Ninja.m_Velocity)) : ServerSpeed;
			if(RenderJump > 48.0f + MovementBudget * (Data.m_IsPredicted ? 1 : TickGap) * 2.5f || ServerJump > 48.0f + ServerMovementBudget * TickGap * 2.5f)
			{
				State.Reset();
				continue;
			}
			// 此组件位于 players 之前；只采样最终 m_RenderPos 一次，预测 ghost 不进入此入口。
			// Ninja 冲刺等移动的核心速度可能为零；通过已检查的端点位移补足视觉速度。
			const float VisualSpeed = std::max(Speed, RenderJump / (Data.m_IsPredicted ? 1.0f : float(TickGap)));
			const auto UpdateMode = DummyChanged ? qm_tee_trail::EUpdateMode::KEEP_HISTORY : SourceChanged ? qm_tee_trail::EUpdateMode::RESET :
															 qm_tee_trail::EUpdateMode::NORMAL;
			State.Update(Data.m_RenderPos, Time, VisualSpeed, qm_tee_trail::Lifetime(Style, m_LastLength, VisualSpeed), UpdateMode);
			State.Export(m_vTrail);
			if(m_vTrail.size() < 2)
				continue;
			float MinX = m_vTrail[0].m_Pos.x, MaxX = MinX, MinY = m_vTrail[0].m_Pos.y, MaxY = MinY;
			float Alpha = g_Config.m_QmTeeTrailAlpha / 100.0f;
			if(GameClient()->IsOtherTeam(ClientId))
				Alpha *= g_Config.m_ClShowOthersAlpha / 100.0f;
			if(Alpha <= 0)
				continue;
			for(const auto &Part : m_vTrail)
			{
				MinX = std::min(MinX, Part.m_Pos.x);
				MaxX = std::max(MaxX, Part.m_Pos.x);
				MinY = std::min(MinY, Part.m_Pos.y);
				MaxY = std::max(MaxY, Part.m_Pos.y);
			}
			// 连同存活的尾部一起裁剪，头部出屏时不截掉仍在屏幕内的拖尾。
			// 采样与老化仍然每帧执行，只有不可见轨迹的配色和几何构建被跳过。
			const float Margin = g_Config.m_QmTeeTrailWidth * 3.0f + 360.0f;
			if(MaxX < X0 - Margin || MinX > X1 + Margin || MaxY < Y0 - Margin || MinY > Y1 + Margin)
				continue;
			for(auto &Part : m_vTrail)
			{
				switch(g_Config.m_QmTeeTrailColorMode)
				{
				case COLORMODE_TEE:
					Part.m_Col = Data.m_RenderInfo.m_CustomColoredSkin ? Data.m_RenderInfo.m_ColorBody : Data.m_RenderInfo.m_BloodColor;
					break;
				case COLORMODE_RAINBOW:
					Part.m_Col = color_cast<ColorRGBA>(ColorHSLA(float(std::fmod(Part.m_Time / (std::max(5, m_LastLength) * 2.0) + ClientId * 0.37, 1.0)), 1.0f, 0.5f));
					break;
				case COLORMODE_SPEED:
					Part.m_Col = color_cast<ColorRGBA>(ColorHSLA(0.66f * (1 - std::clamp(Part.m_Speed / 30.0f, 0.0f, 1.0f)), 1.0f, 0.55f));
					break;
				case COLORMODE_RANDOM:
				{
					const unsigned Seed = unsigned(ClientId) * 0x45d9f3bu + unsigned(Part.m_Tick) * 0x119de1f3u;
					Part.m_Col = color_cast<ColorRGBA>(ColorHSLA((Seed & 0xffff) / 65535.0f, 1.0f, 0.55f));
					break;
				}
				default:
					Part.m_Col = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_QmTeeTrailColor));
					break;
				}
				Part.m_Col.a = Alpha;
			}
			// 第一条可见拖尾直接生成到帧缓存，其他角色仍各自排列主体和发光层。
			const bool First = vFrame.empty();
			qm_tee_trail::BuildEffect(m_vTrail, Style, g_Config.m_QmTeeTrailStyleColors != 0, Time, g_Config.m_QmTeeTrailWidth, ClientId * 131 + 17, First ? vFrame : m_vQuads, PixelSize, g_Config.m_QmTeeTrailTaper != 0, g_Config.m_QmTeeTrailFade != 0, &m_PixelNoiseCache);
			if(!First)
				vFrame.insert(vFrame.end(), m_vQuads.begin(), m_vQuads.end());
		}
	};
	const auto Draw = [&](const std::vector<qm_tee_trail::SQuad> &vFrame) {
		qm_tee_trail::DrawFrame(*Graphics(), vFrame);
	};
	qm_tee_trail::RenderFrame(m_vFrameQuads, Prepare, Draw);
}

void CTrails::OnRender()
{
	if(GameClient()->ReplaySessionStatus().ViewMode())
	{
		OnReset();
		return;
	}
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
	{
		OnReset();
		return;
	}

	if(!GameClient()->m_Snap.m_pGameInfoObj)
	{
		OnReset();
		return;
	}

	RenderTeeTrails();
}

// Adapted from TaterClient-ddnet 087d4ae, components/tclient/trails.cpp.
namespace
{
class CTClientTrailPart
{
public:
	vec2 m_Pos = vec2(0.0f, 0.0f);
	vec2 m_UnmovedPos = vec2(0.0f, 0.0f);
	ColorRGBA m_Col;
	float m_Width = 0.0f;
	vec2 m_Normal = vec2(0.0f, 0.0f);
	vec2 m_Top = vec2(0.0f, 0.0f);
	vec2 m_Bot = vec2(0.0f, 0.0f);
	bool m_Flip = false;
	float m_Progress = 1.0f;
	int m_Tick = -1;

	bool operator==(const CTClientTrailPart &Other) const
	{
		return m_Pos == Other.m_Pos;
	}
};
}

bool CTrails::ShouldPredictPlayer(int ClientId)
{
	return GameClient()->Predict() && GameClient()->m_aClients[ClientId].m_IsPredicted &&
		GameClient()->m_PredictedWorld.GetCharacterById(ClientId) != nullptr;
}

void CTrails::RenderTClientTrails()
{
	m_vHistory.resize(MAX_CLIENTS);
	std::vector<CTClientTrailPart> vTrail;
	vTrail.reserve(g_Config.m_QmTeeTrailLength + 2);
	Graphics()->TextureClear();

	for(int ClientId = 0; ClientId < MAX_CLIENTS; ClientId++)
	{
		const bool Local = GameClient()->IsLocalClientId(ClientId);

		const bool ZoomAllowed = GameClient()->m_Camera.ZoomAllowed();
		if(!g_Config.m_QmTeeTrailOthers && !Local)
			continue;

		if(!Local && !ZoomAllowed)
			continue;

		if(!GameClient()->m_Snap.m_aCharacters[ClientId].m_Active)
			continue;

		const auto &TeeInfo = GameClient()->m_aClients[ClientId].m_RenderInfo;

		const bool PredictPlayer = ShouldPredictPlayer(ClientId);
		int StartTick;
		const int GameTick = Client()->GameTick(g_Config.m_ClDummy);
		const int PredTick = Client()->PredGameTick(g_Config.m_ClDummy);
		if(GameTick < 0)
			continue;
		float IntraTick;
		if(PredictPlayer)
		{
			StartTick = PredTick;
			IntraTick = Client()->PredIntraGameTick(g_Config.m_ClDummy);
			if(g_Config.m_QmRemoveAnti)
			{
				StartTick = GameClient()->m_SmoothTick;
				IntraTick = GameClient()->m_SmoothIntraTick;
			}
			if(g_Config.m_QmUnpredOthersInFreeze && !Local && Client()->m_IsLocalFrozen)
			{
				StartTick = GameTick;
			}
		}
		else
		{
			StartTick = GameTick;
			IntraTick = Client()->IntraGameTick(g_Config.m_ClDummy);
		}

		const vec2 CurServerPos = vec2(GameClient()->m_Snap.m_aCharacters[ClientId].m_Cur.m_X, GameClient()->m_Snap.m_aCharacters[ClientId].m_Cur.m_Y);
		const vec2 PrevServerPos = vec2(GameClient()->m_Snap.m_aCharacters[ClientId].m_Prev.m_X, GameClient()->m_Snap.m_aCharacters[ClientId].m_Prev.m_Y);
		m_vHistory[ClientId][GameTick % 200] = {
			mix(PrevServerPos, CurServerPos, IntraTick),
			GameTick,
		};


		IGraphics::CLineItem LineItem;
		bool LineMode = g_Config.m_QmTeeTrailWidth == 0;

		float Alpha = g_Config.m_QmTeeTrailAlpha / 100.0f;
		// Taken from players.cpp
		if(GameClient()->IsOtherTeam(ClientId))
			Alpha *= g_Config.m_ClShowOthersAlpha / 100.0f;

		int TrailLength = g_Config.m_QmTeeTrailLength;
		float Width = g_Config.m_QmTeeTrailWidth;


		vTrail.clear();

		if(!PredictPlayer)
			TrailLength += 2;
		bool TrailFull = false;
		// Fill trail list with initial positions
		for(int i = 0; i < TrailLength; i++)
		{
			CTClientTrailPart Part;
			if(StartTick < i)
				break;
			int PosTick = StartTick - i;
			if(PredictPlayer)
			{
				if(GameClient()->m_aClients[ClientId].m_aPredTick[PosTick % 200] != PosTick)
					continue;
				Part.m_Pos = GameClient()->m_aClients[ClientId].m_aPredPos[PosTick % 200];
				if(i == TrailLength - 1)
					TrailFull = true;
			}
			else
			{
				if(m_vHistory[ClientId][PosTick % 200].m_Tick != PosTick)
					continue;
				Part.m_Pos = m_vHistory[ClientId][PosTick % 200].m_Pos;
				if(i == TrailLength - 2 || i == TrailLength - 3)
					TrailFull = true;
			}
			Part.m_UnmovedPos = Part.m_Pos;
			Part.m_Tick = PosTick;
			vTrail.push_back(Part);
		}

		// Trim the ends if intratick is too big
		int TrimTicks = (int)IntraTick;
		for(int i = 0; i < TrimTicks; i++)
			if((int)vTrail.size() > 0)
				vTrail.pop_back();

		// Stuff breaks if we have less than 3 points because we cannot calculate an angle between segments to preserve constant width
		if((int)vTrail.size() < 3)
			continue;

		if(PredictPlayer)
			vTrail.at(0).m_Pos = GameClient()->m_aClients[ClientId].m_RenderPos;
		else
			vTrail.at(0).m_Pos = mix(PrevServerPos, CurServerPos, IntraTick);

		if(TrailFull)
			vTrail.at(vTrail.size() - 1).m_Pos = mix(vTrail.at(vTrail.size() - 1).m_Pos, vTrail.at(vTrail.size() - 2).m_Pos, std::fmod(IntraTick, 1.0f));

		// Set progress
		for(int i = 0; i < (int)vTrail.size(); i++)
		{
			float Size = float(vTrail.size() - 1 + TrimTicks);
			CTClientTrailPart &Part = vTrail.at(i);
			if(i == 0)
				Part.m_Progress = 0.0f;
			else if(i == (int)vTrail.size() - 1)
				Part.m_Progress = 1.0f;
			else
				Part.m_Progress = ((float)i + IntraTick - 1.0f) / (Size - 1.0f);

			switch(g_Config.m_QmTeeTrailColorMode)
			{
			case COLORMODE_SOLID:
				Part.m_Col = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_QmTeeTrailColor));
				break;
			case COLORMODE_TEE:
				if(TeeInfo.m_CustomColoredSkin)
					Part.m_Col = TeeInfo.m_ColorBody;
				else
					Part.m_Col = TeeInfo.m_BloodColor;
				break;
			case COLORMODE_RAINBOW:
			{
				float Cycle = (1.0f / TrailLength) * 0.5f;
				float Hue = std::fmod(((Part.m_Tick + 6361 * ClientId) % 1000000) * Cycle, 1.0f);
				Part.m_Col = color_cast<ColorRGBA>(ColorHSLA(Hue, 1.0f, 0.5f));
				break;
			}
			case COLORMODE_SPEED:
			{
				float Speed = 0.0f;
				if(vTrail.size() > 3)
				{
					if(i < 2)
						Speed = distance(vTrail.at(i + 2).m_UnmovedPos, Part.m_UnmovedPos) / std::abs(vTrail.at(i + 2).m_Tick - Part.m_Tick);
					else
						Speed = distance(Part.m_UnmovedPos, vTrail.at(i - 2).m_UnmovedPos) / std::abs(Part.m_Tick - vTrail.at(i - 2).m_Tick);
				}
				Part.m_Col = color_cast<ColorRGBA>(ColorHSLA(65280u * (unsigned(std::min(Speed * Speed / 12.5f, 65535.0f)) + 1u)).UnclampLighting(ColorHSLA::DARKEST_LGT));
				break;
			}
			case COLORMODE_RANDOM:
			default:
				Part.m_Col = color_cast<ColorRGBA>(ColorHSLA(((unsigned(ClientId) * 0x45d9f3bu + unsigned(Part.m_Tick) * 0x119de1f3u) & 0xffff) / 65535.0f, 1.0f, 0.55f));
				break;
			}

			Part.m_Col.a = Alpha;
			if(g_Config.m_QmTeeTrailFade)
				Part.m_Col.a *= 1.0 - Part.m_Progress;

			Part.m_Width = Width;
			if(g_Config.m_QmTeeTrailTaper)
				Part.m_Width = Width * (1.0 - Part.m_Progress);
		}

		// Remove duplicate elements (those with same Pos)
		auto NewEnd = std::unique(vTrail.begin(), vTrail.end());
		vTrail.erase(NewEnd, vTrail.end());

		if((int)vTrail.size() < 3)
			continue;

		// Calculate the widths
		for(int i = 0; i < (int)vTrail.size(); i++)
		{
			CTClientTrailPart &Part = vTrail.at(i);
			vec2 PrevPos;
			vec2 Pos = vTrail.at(i).m_Pos;
			vec2 NextPos;

			if(i == 0)
			{
				vec2 Direction = normalize(vTrail.at(i + 1).m_Pos - Pos);
				PrevPos = Pos - Direction;
			}
			else
				PrevPos = vTrail.at(i - 1).m_Pos;

			if(i == (int)vTrail.size() - 1)
			{
				vec2 Direction = normalize(Pos - vTrail.at(i - 1).m_Pos);
				NextPos = Pos + Direction;
			}
			else
				NextPos = vTrail.at(i + 1).m_Pos;

			vec2 NextDirection = normalize(NextPos - Pos);
			vec2 PrevDirection = normalize(Pos - PrevPos);

			vec2 Normal = vec2(-PrevDirection.y, PrevDirection.x);
			Part.m_Normal = Normal;
			vec2 Tangent = normalize(NextDirection + PrevDirection);
			if(Tangent == vec2(0.0f, 0.0f))
				Tangent = Normal;

			vec2 PerpVec = vec2(-Tangent.y, Tangent.x);
			Width = Part.m_Width;
			float ScaledWidth = Width / std::max(0.001f, dot(Normal, PerpVec));
			float TopScaled = ScaledWidth;
			float BotScaled = ScaledWidth;
			if(dot(PrevDirection, Tangent) > 0.0f)
				TopScaled = std::min(Width * 3.0f, TopScaled);
			else
				BotScaled = std::min(Width * 3.0f, BotScaled);

			vec2 Top = Pos + PerpVec * TopScaled;
			vec2 Bot = Pos - PerpVec * BotScaled;
			Part.m_Top = Top;
			Part.m_Bot = Bot;

			// Bevel Cap
			if(dot(PrevDirection, NextDirection) < -0.25f)
			{
				Top = Pos + Tangent * Width;
				Bot = Pos - Tangent * Width;

				float Det = PrevDirection.x * NextDirection.y - PrevDirection.y * NextDirection.x;
				if(Det >= 0.0f)
				{
					Part.m_Top = Top;
					Part.m_Bot = Bot;
					if(i > 0)
						vTrail.at(i).m_Flip = true;
				}
				else // <-Left Direction
				{
					Part.m_Top = Bot;
					Part.m_Bot = Top;
					if(i > 0)
						vTrail.at(i).m_Flip = true;
				}
			}
		}

		if(LineMode)
			Graphics()->LinesBegin();
		else
			Graphics()->QuadsBegin();

		// Draw the trail
		for(int i = 0; i < (int)vTrail.size() - 1; i++)
		{
			const CTClientTrailPart &Part = vTrail.at(i);
			const CTClientTrailPart &NextPart = vTrail.at(i + 1);
			const float Dist = distance(Part.m_UnmovedPos, NextPart.m_UnmovedPos);

			const float MaxDiff = 120.0f;
			if(i > 0)
			{
				const CTClientTrailPart &PrevPart = vTrail.at(i - 1);
				float PrevDist = distance(PrevPart.m_UnmovedPos, Part.m_UnmovedPos);
				if(std::abs(Dist - PrevDist) > MaxDiff)
					continue;
			}
			if(i < (int)vTrail.size() - 2)
			{
				const CTClientTrailPart &NextNextPart = vTrail.at(i + 2);
				float NextDist = distance(NextPart.m_UnmovedPos, NextNextPart.m_UnmovedPos);
				if(std::abs(Dist - NextDist) > MaxDiff)
					continue;
			}

			if(LineMode)
			{
				Graphics()->SetColor(Part.m_Col);
				LineItem = IGraphics::CLineItem(Part.m_Pos.x, Part.m_Pos.y, NextPart.m_Pos.x, NextPart.m_Pos.y);
				Graphics()->LinesDraw(&LineItem, 1);
			}
			else
			{
				vec2 Top, Bot;
				if(Part.m_Flip)
				{
					Top = Part.m_Bot;
					Bot = Part.m_Top;
				}
				else
				{
					Top = Part.m_Top;
					Bot = Part.m_Bot;
				}

				Graphics()->SetColor4(NextPart.m_Col, NextPart.m_Col, Part.m_Col, Part.m_Col);
				IGraphics::CFreeformItem FreeformItem(NextPart.m_Top, NextPart.m_Bot, Top, Bot);

				Graphics()->QuadsDrawFreeform(&FreeformItem, 1);
			}
		}
		if(LineMode)
			Graphics()->LinesEnd();
		else
			Graphics()->QuadsEnd();
	}
}
