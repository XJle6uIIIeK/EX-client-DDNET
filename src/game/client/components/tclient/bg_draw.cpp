#include "bg_draw.h"

#include <base/log.h>
#include <base/system.h>

#include <engine/client.h>
#include <engine/external/spt.h>
#include <engine/graphics.h>
#include <engine/shared/config.h>

#include <game/client/animstate.h>
#include <game/client/components/qmclient/bg_draw_persistence.h>
#include <game/client/components/qmclient/bg_draw_quad_containers.h>
#include <game/client/components/qmclient/bg_draw_state.h>
#include <game/client/components/tclient/bg_draw_file.h>
#include <game/client/gameclient.h>
#include <game/client/render.h>
#include <game/localization.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <new>
#include <stdexcept>
#include <vector>

constexpr float AUTO_SAVE_INTERVAL = 60.0f;

static float cross(vec2 A, vec2 B)
{
	return A.x * B.y - A.y * B.x;
}

static bool line_intersects(vec2 A, vec2 B, vec2 C, vec2 D)
{
	const vec2 R = B - A;
	const vec2 S = D - C;
	const vec2 Ac = C - A;
	const float Denom = cross(R, S);
	const float Num1 = cross(Ac, S);
	const float Num2 = cross(Ac, R);
	if(Denom == 0.0f)
		return false;
	float T = Num1 / Denom;
	float U = Num2 / Denom;
	return (T >= 0.0f && T <= 1.0f) && (U >= 0.0f && U <= 1.0f);
}

// NOLINTNEXTLINE(misc-use-internal-linkage)
class CPathContainer
{
private:
	std::vector<int> m_vQuadContainerIndexes;
	int m_QuadCount = 0;
	IGraphics &m_Graphics;
	void Clear()
	{
		QmBgDrawClearQuadContainers(m_Graphics, m_vQuadContainerIndexes, m_QuadCount);
	}
	void Upload()
	{
		if(!m_vQuadContainerIndexes.empty())
			m_Graphics.QuadContainerUpload(m_vQuadContainerIndexes.back());
	}
	void AddQuads(IGraphics::CFreeformItem *pFreeformItem, int Count, ColorRGBA Color)
	{
		QmBgDrawAppendQuads(m_Graphics, m_vQuadContainerIndexes, m_QuadCount, pFreeformItem, Count, Color);
	}
	void AddCircle(vec2 Pos, float Angle1, float Angle2, float Width, ColorRGBA Color)
	{
		std::array<IGraphics::CFreeformItem, QM_BG_DRAW_ARC_QUADS> aQuads;
		const int Count = QmBgDrawBuildArc(Pos, Angle1, Angle2, Width, aQuads);
		if(Count > 0)
			AddQuads(aQuads.data(), Count, Color);
	}

public:
	CPathContainer(IGraphics &Graphics) :
		m_Graphics(Graphics) {}
	void Update(const CBgDrawItemData &Data)
	{
		Clear();
		if(Data.size() == 0)
		{
			return;
		}
		size_t i = 0;
		auto SPTGetPt = [&](SPT_pt *pPt) {
			if(i >= Data.size())
				return false;
			pPt->color = {Data[i].r, Data[i].g, Data[i].b, Data[i].a};
			pPt->pos = {Data[i].x, Data[i].y};
			pPt->w = Data[i].w;
			i += 1;
			return true;
		};
		auto SPTAddQuad = [&](SPT_quad Quad, SPT_color Color) {
			IGraphics::CFreeformItem FreeformItem(
				Quad.a.x, Quad.a.y,
				Quad.b.x, Quad.b.y,
				Quad.d.x, Quad.d.y,
				Quad.c.x, Quad.c.y);
			AddQuads(&FreeformItem, 1, {Color.r, Color.g, Color.b, Color.a});
			return true;
		};
		auto SPTAddArc = [&](SPT_vec2 Pos, float A1, float A2, float R, SPT_color Color) {
			AddCircle({Pos.x, Pos.y}, A1, A2, R * 2.0f, {Color.r, Color.g, Color.b, Color.a});
			return true;
		};
		SPT_prims(SPTGetPt, SPTAddQuad, SPTAddArc);
		Upload();
	}
	void Render()
	{
		for(int QuadContainerIndex : m_vQuadContainerIndexes)
			m_Graphics.RenderQuadContainer(QuadContainerIndex, -1);
	}
	~CPathContainer()
	{
		Clear();
	}
};

class CBgDrawItem
{
private:
	CPathContainer m_PathContainer;
	CQmBgDrawStroke m_Stroke;

public:
	bool m_Killed = false, m_Erasing = false;
	float m_EraseTime = 0;
	int m_Life = 0, m_Tool = 0;
	uint32_t m_Number = 0;

	vec2 m_Anchor{};
	std::vector<vec2> m_vArrow;
	void Shape(const CBgDrawItemDataPoint &End, bool EqualSides)
	{
		const auto Start = Data().front();
		const vec2 A = m_Anchor, B = End.Pos();
		vec2 D = B - A;
		CBgDrawItemData Points;
		auto Push = [&](vec2 P) { Points.emplace_back(P, Start.w, Start.Color()); };
		if(m_Tool == 2)
		{
			// Keep the input polyline separate so smoothing never feeds back into the next frame.
			if(m_vArrow.empty())
				m_vArrow.push_back(A);
			if(distance(m_vArrow.back(), B) < 0.01f)
				return;
			const float Step = std::max(3.0f, Start.w * 0.8f);
			if(m_vArrow.size() > 1 && distance(m_vArrow[m_vArrow.size() - 2], m_vArrow.back()) < Step)
				m_vArrow.back() = B;
			else
				m_vArrow.push_back(B);
			// Bound the input history before fitting arcs.
			if(m_vArrow.size() > 255)
			{
				size_t Remove = 1;
				float Best = std::numeric_limits<float>::max();
				for(size_t i = 1; i + 1 < m_vArrow.size(); ++i)
				{
					const float Error = distance(m_vArrow[i], mix(m_vArrow[i-1], m_vArrow[i+1], 0.5f));
					if(Error < Best)
					{
						Best = Error;
						Remove = i;
					}
				}
				m_vArrow.erase(m_vArrow.begin() + Remove);
			}
			// Remove near-collinear samples so dense mouse events do not shrink the bend radius.
			std::vector<vec2> Path{A};
			const float Tolerance = std::clamp(Start.w * 0.8f, 6.0f, 10.0f);
			auto Simplify = [&](auto &&Self, size_t First, size_t Last) -> void {
				float MaxError = Tolerance;
				size_t Split = First;
				const vec2 From = m_vArrow[First], Span = m_vArrow[Last] - From;
				const float LenSq = dot(Span, Span);
				for(size_t i = First + 1; i < Last; ++i)
				{
					const vec2 Offset = m_vArrow[i] - From;
					const float T = LenSq > 0 ? std::clamp(dot(Offset, Span) / LenSq, 0.0f, 1.0f) : 0;
					const float Error = length(Offset - Span * T);
					if(Error > MaxError)
					{
						MaxError = Error;
						Split = i;
					}
				}
				if(Split != First)
				{
					Self(Self, First, Split);
					Self(Self, Split, Last);
				}
				else
					Path.push_back(m_vArrow[Last]);
			};
			// Ignore sub-tolerance movement at release so it cannot flip the arrowhead.
			Simplify(Simplify, 0, m_vArrow.size() - 1);
			const vec2 LastSample = m_vArrow[m_vArrow.size() - 2];
			const vec2 Previous = Path[Path.size() - 2];
			if(distance(Previous, LastSample) > 0.01f && distance(B, LastSample) > Tolerance &&
				(distance(B, Previous) < 0.01f || dot(normalize(B - Previous), normalize(B - LastSample)) < 0.98f))
				Path.insert(Path.end() - 1, LastSample);
			Push(A);
			const int MaxSteps = std::min(32, 1019 / std::max(1, int(Path.size()) - 2) - 1);
			for(size_t i = 1; i + 1 < Path.size(); ++i)
			{
				const vec2 P = Path[i], In = P - Path[i - 1], Out = Path[i + 1] - P;
				const float ShortSide = std::min(length(In), length(Out));
				if(ShortSide < 0.01f)
					continue;
				const vec2 U = normalize(In), V = normalize(Out);
				const float Turn = std::atan2(cross(U, V), dot(U, V));
				if(std::abs(Turn) < 0.02f || std::abs(Turn) > pi - 0.04f)
				{
					Push(P);
					continue;
				}
				// A circular fillet tangent to both legs, leaving room for the next bend.
				const float HalfTan = std::tan(std::abs(Turn) * 0.5f);
				const float Trim = std::min(ShortSide * 0.48f, (48.0f + Start.w * 2) * HalfTan);
				const vec2 Entry = P - U * Trim;
				const vec2 Radius = vec2(U.y, -U.x) * std::copysign(Trim / HalfTan, Turn);
				const int Steps = std::clamp(int(std::ceil(std::abs(Turn) * 10)), 2, MaxSteps);
				Push(Entry);
				for(int k = 1; k < Steps; ++k)
				{
					const float Angle = Turn * k / Steps;
					Push(Entry + Radius * (std::cos(Angle) - 1) + vec2(-Radius.y, Radius.x) * std::sin(Angle));
				}
				Push(P + V * Trim);
			}
			if(distance(Points.back().Pos(), B) > 0.001f)
				Push(B);
		}
		else
		{
			if(EqualSides && (m_Tool == 3 || m_Tool == 4))
			{
				const float Side = std::max(std::abs(D.x), std::abs(D.y));
				D = vec2(std::copysign(Side, D.x), std::copysign(Side, D.y));
			}
			if(length(D) < 0.01f)
				Push(A);
			else if(m_Tool == 1 || std::min(std::abs(D.x), std::abs(D.y)) < 0.01f)
			{
				Push(A);
				Push(A + D);
			}
			else if(m_Tool == 3)
			{
				const vec2 Center = A + D * 0.5f;
				for(int i = 0; i < 96; ++i)
				{
					const vec2 Unit = direction(i * pi / 48);
					Push(Center + vec2(Unit.x * D.x, Unit.y * D.y) * 0.5f);
				}
				Push(Points.front().Pos());
			}
			else
			{
				Push(A);
				Push(A + vec2(D.x, 0));
				Push(A + D);
				Push(A + vec2(0, D.y));
				Push(A);
			}
		}
		m_Stroke = CQmBgDrawStroke(Points);
		m_PathContainer.Update(Points);
	}

	void Retract(float Dt)
	{
		m_EraseTime += Dt;
		const float Left = 1 - m_EraseTime / 0.42f;
		if(Left <= 0)
		{
			m_Killed = true;
			return;
		}
		const auto &Points = Data();
		if(Points.empty())
			return;
		float Total = 0;
		for(size_t i = 1; i < Points.size(); ++i)
			Total += distance(Points[i-1].Pos(), Points[i].Pos());
		float Skip = Total * (1 - Left);
		CBgDrawItemData Visible;
		if(Total == 0)
		{
			Visible.push_back(Points.front());
			Visible.front().w *= Left;
		}
		for(size_t i = 1; i < Points.size(); ++i)
		{
			const vec2 A = Points[i - 1].Pos(), B = Points[i].Pos();
			const float Span = distance(A, B);
			if(Skip >= Span)
			{
				Skip -= Span;
				continue;
			}
			Visible.emplace_back(mix(A, B, Skip / Span), Points[i].w, Points[i].Color());
			Visible.insert(Visible.end(), Points.begin() + i, Points.end());
			break;
		}
		m_PathContainer.Update(Visible);
	}
	float m_SecondsAge = 0.0f;

	const CBgDrawItemData &Data() const { return m_Stroke.Data(); }
	vec2 Min() const { return m_Stroke.Min(); }
	vec2 Max() const { return m_Stroke.Max(); }

	void PenUp()
	{
		if(m_Tool == 2 && Data().size() >= 2)
		{
			auto Points = Data();
			float Length = 0;
			for(size_t i = 1; i < Points.size(); ++i)
				Length += distance(Points[i - 1].Pos(), Points[i].Pos());
			const auto Tip = Points.back();
			const vec2 Tangent = Tip.Pos() - Points[Points.size() - 2].Pos();
			if(length(Tangent) > 0.001f)
			{
				const vec2 Head = normalize(Tangent) * std::min(Length * 0.38f, Tip.w * 4 + 14);
				const vec2 Wing(-Head.y * 0.55f, Head.x * 0.55f);
				Points.emplace_back(Tip.Pos() - Head + Wing, Tip.w, Tip.Color());
				Points.push_back(Tip);
				Points.emplace_back(Tip.Pos() - Head - Wing, Tip.w, Tip.Color());
				m_Stroke = CQmBgDrawStroke(Points);
				m_PathContainer.Update(Points);
			}
		}
		m_Stroke.PenUp();
	}
	bool MoveTo(const CBgDrawItemDataPoint &Point)
	{
		if(!m_Stroke.MoveTo(Point))
			return false;
		m_PathContainer.Update(Data());
		return true;
	}
	bool PointIntersect(const vec2 Pos, const float Radius) const
	{
		const auto &vData = Data();
		if(vData.empty())
			return true;
		if(vData.size() == 1)
			return distance(vData[0].Pos(), Pos) < vData[0].w + Radius;
		vec2 C, D = vData[0].Pos();
		for(auto It = std::next(vData.begin()); It != vData.end(); ++It)
		{
			const CBgDrawItemDataPoint &Point = *It;
			C = D;
			D = Point.Pos();
			vec2 Closest;
			if(!closest_point_on_line(C, D, Pos, Closest))
				continue;
			if(distance(Closest, Pos) < Radius + Point.w)
				return true;
		}
		return false;
	}
	bool LineIntersect(const vec2 A, const vec2 B) const
	{
		const auto &vData = Data();
		if(vData.empty())
			return true;
		if(vData.size() == 1)
		{
			vec2 P = vData[0].Pos();
			vec2 Closest;
			if(!closest_point_on_line(A, B, P, Closest))
				return false;
			return distance(Closest, P) < vData[0].w;
		}
		vec2 C, D = vData[0].Pos();
		for(auto It = std::next(vData.begin()); It != vData.end(); ++It)
		{
			const CBgDrawItemDataPoint &Point = *It;
			C = D;
			D = Point.Pos();
			if(line_intersects(A, B, C, D))
				return true;
		}
		return false;
	}
	void Render()
	{
		m_PathContainer.Render();
	}

	CBgDrawItem() = delete;
	CBgDrawItem(CGameClient &This, const CBgDrawItemDataPoint &Point) :
		m_PathContainer(*This.Graphics()), m_Stroke(Point), m_Anchor(Point.Pos())
	{
		m_PathContainer.Update(Data());
	}
	CBgDrawItem(CGameClient &This, const CBgDrawItemData &Data) :
		m_PathContainer(*This.Graphics()), m_Stroke(Data)
	{
		m_PathContainer.Update(this->Data());
	}
};

#include "draw_session.h"

static void DoInput(CBgDraw &This, CBgDraw::InputMode Mode, int Value)
{
	CBgDraw::InputMode &Input = This.m_aInputData[g_Config.m_ClDummy];
	if(Value > 0)
		Input = Mode;
	else if(Input == Mode)
		Input = CBgDraw::InputMode::NONE;
}

void CBgDraw::ConBgDraw(IConsole::IResult *pResult, void *pUserData)
{
	DoInput(*(CBgDraw *)pUserData, InputMode::DRAW, pResult->GetInteger(0));
}

void CBgDraw::ConBgDrawErase(IConsole::IResult *pResult, void *pUserData)
{
	DoInput(*(CBgDraw *)pUserData, InputMode::ERASE, pResult->GetInteger(0));
}

void CBgDraw::ConBgDrawReset(IConsole::IResult *pResult, void *pUserData)
{
	CBgDraw *pThis = (CBgDraw *)pUserData;
	if(DrawRoom::Panel.m_Host)
		DrawRoom::Panel.m_Action = DrawRoom::Action::CLEAR;
	else if(!DrawRoom::Panel.m_Owner)
		pThis->Reset();
}

void CBgDraw::ConBgDrawSave(IConsole::IResult *pResult, void *pUserData)
{
	CBgDraw *pThis = (CBgDraw *)pUserData;
	pThis->Save(pResult->GetString(0), true);
}

void CBgDraw::ConBgDrawLoad(IConsole::IResult *pResult, void *pUserData)
{
	CBgDraw *pThis = (CBgDraw *)pUserData;
	pThis->Load(pResult->GetString(0), true);
}

static void BgDrawFilename(CGameClient &This, const char *pFilename, char (&aFilename)[IO_MAX_PATH_LENGTH])
{
	if(pFilename && pFilename[0] != '\0')
	{
		if(str_endswith_nocase(pFilename, ".csv"))
			str_format(aFilename, sizeof(aFilename), "bgdraw/%s", pFilename);
		else
			str_format(aFilename, sizeof(aFilename), "bgdraw/%s.csv", pFilename);
	}
	else
	{
		SHA256_DIGEST Sha256 = This.Map()->Sha256();
		char aSha256[SHA256_MAXSTRSIZE];
		sha256_str(Sha256, aSha256, sizeof(aSha256));
		str_format(aFilename, sizeof(aFilename), "bgdraw/%s_%s.csv", This.Client()->GetCurrentMap(), aSha256);
	}
}

bool CBgDraw::Save(const char *pFilename, bool Verbose)
{
	if(DrawRoom::Panel.m_Owner)
		return false;
	if(!m_MapActive)
		return false;

	if(!m_Dirty)
	{
		if(Verbose)
			GameClient()->Echo(Localize("No changes since last save"));
		return false;
	}
	char aFilename[IO_MAX_PATH_LENGTH];
	BgDrawFilename(*GameClient(), pFilename, aFilename);
	const auto Result = qm_bg_draw_persistence::Save(Storage(), aFilename, *m_pvItems);
	if(Result.m_Success)
		m_Dirty = false;
	char aMsg[256];
	if(Result.m_FolderFailed)
		GameClient()->Echo(Localize("Failed to create bgdraw folder"));
	else if(Result.m_WriteFailed)
	{
		str_format(aMsg, sizeof(aMsg), Localize("Writing item %d failed"), Result.m_Written);
		GameClient()->Echo(aMsg);
	}
	else if(!Result.m_Success)
	{
		str_format(aMsg, sizeof(aMsg), "%s: %s", Localize("Error"), aFilename);
		GameClient()->Echo(aMsg);
	}
	if((Result.m_Success && Verbose) || Result.m_WriteFailed)
	{
		str_format(aMsg, sizeof(aMsg), Localize("Written %d items"), Result.m_Written);
		GameClient()->Echo(aMsg);
	}
	return Result.m_Success;
}

bool CBgDraw::Load(const char *pFilename, bool Verbose)
{
	if(DrawRoom::Panel.m_Owner)
		return false;
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return false;
	int ItemsLoaded = 0;
	int ItemsDiscarded = 0;
	try
	{
		char aFilename[IO_MAX_PATH_LENGTH];
		BgDrawFilename(*GameClient(), pFilename, aFilename);
		qm_bg_draw_persistence::SLoadedData Loaded;
		if(!qm_bg_draw_persistence::Read(Storage(), aFilename, g_Config.m_QmBgDrawMaxItems, Loaded))
			return false;
		m_Dirty |= QmBgDrawAppendLoaded(*m_pvItems, m_apActiveItems, DrawRoom::Panel.m_Owner ? 128 : g_Config.m_QmBgDrawMaxItems, Loaded.m_Queue, [&](auto &Candidate, const auto &Data) {
			Candidate.emplace_back(*GameClient(), Data);
		});
		ItemsLoaded = Loaded.m_Loaded;
		ItemsDiscarded = Loaded.m_Discarded;
	}
	catch(const std::bad_alloc &)
	{
		return false;
	}
	catch(const std::length_error &)
	{
		return false;
	}
	if(Verbose)
	{
		char aInfo[256];
		if(ItemsDiscarded == 0)
			str_format(aInfo, sizeof(aInfo), Localize("Loaded %d items"), ItemsLoaded);
		else
			str_format(aInfo, sizeof(aInfo), Localize("Loaded %d items (discarded %d items)"), ItemsLoaded - ItemsDiscarded, ItemsDiscarded);
		GameClient()->Echo(aInfo);
	}

	return true;
}

template<typename... T>
CBgDrawItem *CBgDraw::AddItem(T &&...Aargs)
{
	return QmBgDrawAddItem(*m_pvItems, m_apActiveItems, DrawRoom::Panel.m_Owner ? 128 : g_Config.m_QmBgDrawMaxItems, m_Dirty, std::forward<T>(Aargs)...);
}

void CBgDraw::MakeSpaceFor(int Count)
{
	if(QmBgDrawMakeSpace(*m_pvItems, m_apActiveItems, DrawRoom::Panel.m_Owner ? 128 : g_Config.m_QmBgDrawMaxItems, Count))
		m_Dirty = true;
}

void CBgDraw::OnConsoleInit()
{
	Console()->Register("+bg_draw_wheel", "", CFGFLAG_CLIENT, [](IConsole::IResult *pResult, void *) {
		if(pResult->GetInteger(0))
		{
			if(!DrawRoom::Wheel && ((DrawRoom::X == 0 && DrawRoom::Y == 0) || DrawRoom::Selection() != DrawRoom::Tool))
			{
				const vec2 Cursor = direction(DrawRoom::Tool * pi / 3) * 39.0f;
				DrawRoom::X = Cursor.x;
				DrawRoom::Y = Cursor.y;
			}
			DrawRoom::Wheel = true;
		}
		else if(DrawRoom::Wheel)
		{
			DrawRoom::Tool = DrawRoom::Selection();
			DrawRoom::Wheel = false;
		}
	}, this, "Hold to select a drawing tool");
	Console()->Register("bg_draw_tool", "i[tool]", CFGFLAG_CLIENT, [](IConsole::IResult *pResult, void *) {
		DrawRoom::Tool = std::clamp(pResult->GetInteger(0), 0, 5);
	}, this, "0 pencil, 1 line, 2 arrow, 3 circle, 4 square, 5 eraser");
	Console()->Register("+bg_draw", "", CFGFLAG_CLIENT, ConBgDraw, this, "Draw on the in game background");
	Console()->Register("+bg_draw_erase", "", CFGFLAG_CLIENT, ConBgDrawErase, this, "Erase items on the in game background");
	Console()->Register("bg_draw_reset", "", CFGFLAG_CLIENT, ConBgDrawReset, this, "Reset all drawings on the background");
	Console()->Register("bg_draw_save", "?r[filename]", CFGFLAG_CLIENT, ConBgDrawSave, this, "Save drawings to a given csv file (defaults to map name)");
	Console()->Register("bg_draw_load", "?r[filename]", CFGFLAG_CLIENT, ConBgDrawLoad, this, "Load drawings from a given csv file (defaults to map name)");
}

void CBgDraw::OnRender()
{
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		return;

	Graphics()->TextureClear();

	float Delta = GameClient()->UiRuntimeV2()->FrameClock().m_RenderDt;

	if(GameClient()->m_Menus.IsActive())
		DrawRoom::Wheel = false;
	if(Client()->State() == IClient::STATE_ONLINE)
		DrawRoom::Session.Tick(*GameClient(), *m_pvItems, m_Dirty, [&] {
			m_apActiveItems.fill(nullptr);
			m_aLastPos.fill(std::nullopt);
			m_aInputData.fill(InputMode::NONE);
		});
	m_NextAutoSave -= Delta;
	if(m_NextAutoSave < 0)
	{
		if(g_Config.m_QmBgDrawAutoSaveLoad)
			Save(nullptr, false);
		m_NextAutoSave = AUTO_SAVE_INTERVAL;
	}

	for(int Dummy = 0; Dummy < NUM_DUMMIES; ++Dummy)
	{
		const bool CanDraw = !DrawRoom::Panel.m_Owner || DrawRoom::Panel.m_Draw;
		InputMode Input = CanDraw && !DrawRoom::Wheel && !GameClient()->m_Menus.IsActive() ? m_aInputData[Dummy] : InputMode::NONE;
		if(Input == InputMode::DRAW && DrawRoom::Tool == 5)
			Input = InputMode::ERASE;
		CBgDrawItem *&ActiveItem = m_apActiveItems[Dummy];
		const vec2 Pos = QmBgDrawWorldPosition(GameClient()->m_Controls.m_aTargetPos[Dummy], GameClient()->m_Camera.m_Center,
			GameClient()->m_Camera.m_Zoom, GameClient()->m_Snap.m_SpecInfo.m_Active && Dummy == g_Config.m_ClDummy);
		if(Input == InputMode::DRAW)
		{
			const auto Point = QmBgDrawMakePoint(Pos, GameClient()->m_Camera.m_Zoom, g_Config.m_QmBgDrawWidth,
				color_cast<ColorRGBA>(ColorHSLA(g_Config.m_QmBgDrawColor)));
			if(QmBgDrawPointIsFinite(Point))
			{
				if(!ActiveItem)
				{
					ActiveItem = AddItem(*GameClient(), Point);
					if(ActiveItem)
						ActiveItem->m_Tool = DrawRoom::Tool;
				}
				else if(ActiveItem->m_Tool)
					ActiveItem->Shape(Point, GameClient()->Input()->KeyIsPressed(KEY_LSHIFT) || GameClient()->Input()->KeyIsPressed(KEY_RSHIFT));
				else
					m_Dirty |= ActiveItem->MoveTo(Point);
			}
		}
		else if(ActiveItem != nullptr)
		{
			ActiveItem->PenUp();
			if(DrawRoom::Panel.m_Owner)
				DrawRoom::Session.Commit(*ActiveItem);
			ActiveItem = nullptr;
		}
		std::optional<vec2> &LastPos = m_aLastPos[Dummy];
		if(Input == InputMode::ERASE)
		{
			if(LastPos.has_value())
			{
				for(CBgDrawItem &Item : *m_pvItems)
					if(Item.LineIntersect(*LastPos, Pos))
						DrawRoom::Session.Erase(Item);
			}
			else
			{
				for(CBgDrawItem &Item : *m_pvItems)
					if(Item.PointIntersect(Pos, 2.0f))
						DrawRoom::Session.Erase(Item);
			}
			LastPos = Pos;
		}
		else
		{
			LastPos = std::nullopt;
		}
	}
	// Remove extra items
	MakeSpaceFor(0);
	// Update age of items, delete old items, render items
	float ScreenX0, ScreenY0, ScreenX1, ScreenY1;
	Graphics()->GetScreen(&ScreenX0, &ScreenY0, &ScreenX1, &ScreenY1);
	for(CBgDrawItem &Item : *m_pvItems)
	{
		// If this item is currently active
		if(std::any_of(std::begin(m_apActiveItems), std::end(m_apActiveItems), [&](const CBgDrawItem *pActiveItem) {
			   return pActiveItem == &Item;
		   }))
		{
			Item.m_SecondsAge = 0.0f;
		}
		else
		{
			Item.m_SecondsAge += Delta;
			const int Life = DrawRoom::Panel.m_Owner ? Item.m_Life : g_Config.m_QmBgDrawFadeTime;
			if(Life > 0 && Item.m_SecondsAge > Life)
				Item.m_Erasing = true;
			if(Item.m_Erasing)
				Item.Retract(Delta);
		}
		const bool InRangeX = Item.Min().x < ScreenX1 && Item.Max().x > ScreenX0;
		const bool InRangeY = Item.Min().y < ScreenY1 && Item.Max().y > ScreenY0;
		if(!Item.m_Killed && InRangeX && InRangeY)
			Item.Render();
	}
	for(CBgDrawItem *&ActiveItem : m_apActiveItems)
	{
		if(ActiveItem != nullptr && ActiveItem->m_Killed)
			ActiveItem = nullptr;
	}
	// Remove killed items
	if(m_pvItems->remove_if([&](CBgDrawItem &Item) { return Item.m_Killed; }))
		m_Dirty = true;
	Graphics()->SetColor(ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f));
}

void CBgDraw::Reset()
{
	m_aInputData.fill(InputMode::NONE);
	m_aLastPos.fill(std::nullopt);
	m_apActiveItems.fill(nullptr);
	m_Dirty |= !m_pvItems->empty();
	m_pvItems->clear();
}

void CBgDraw::OnMapLoad()
{
}

void CBgDraw::OnStateChange(int NewState, int OldState)
{
	DrawRoom::Wheel = false;
	DrawRoom::Session.Close(*m_pvItems, m_Dirty);
	DrawRoom::Session.m_Offers.clear();
	if(OldState == IClient::STATE_ONLINE || OldState == IClient::STATE_DEMOPLAYBACK)
	{
		if(g_Config.m_QmBgDrawAutoSaveLoad > 0)
			Save(nullptr, true);
	}
	Reset();
	m_Dirty = false;
	m_MapActive = NewState == IClient::STATE_ONLINE || NewState == IClient::STATE_DEMOPLAYBACK;
	m_NextAutoSave = AUTO_SAVE_INTERVAL;
	if(NewState == IClient::STATE_ONLINE || NewState == IClient::STATE_DEMOPLAYBACK)
	{
		if(g_Config.m_QmBgDrawAutoSaveLoad > 0)
			Load(nullptr, false);
	}
}

void CBgDraw::OnShutdown()
{
	DrawRoom::Wheel = false;
	DrawRoom::Session.Close(*m_pvItems, m_Dirty);
	DrawRoom::Session.m_Offers.clear();
	Reset();
	m_MapActive = false;
}

CBgDraw::CBgDraw() :
	m_pvItems(new std::list<CBgDrawItem>())
{
}

CBgDraw::~CBgDraw()
{
	delete m_pvItems;
}
