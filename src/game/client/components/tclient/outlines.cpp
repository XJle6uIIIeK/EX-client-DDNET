#include "outlines.h"

#include <base/log.h>

#include <engine/graphics.h>
#include <engine/shared/config.h>

#include <game/client/animstate.h>
#include <game/client/components/tclient/qm_outline_viewport.h>
#include <game/client/gameclient.h>
#include <game/client/render.h>
#include <game/map/qm_entity_neighbors.h>
#include <game/map/qm_outline_gradient_render.h>
#include <game/map/qm_outline_palette.h>
#include <game/map/render_screen.h>
#include <game/mapitems.h>

#include <array>
#include <iterator>
#include <limits>
#include <unordered_map>

// The order of this is the order of priority for outlines
enum
{
	OUTLINE_NONE = 0,
	OUTLINE_UNFREEZE,
	OUTLINE_DEEPUNFREEZE,
	OUTLINE_FREEZE,
	OUTLINE_DEEPFREEZE,
	OUTLINE_TELE,
	OUTLINE_KILL,
	OUTLINE_NOHOOK,
	OUTLINE_SOLID,
};

// NOLINTNEXTLINE(misc-use-internal-linkage)
enum class OutlineLayer
{
	GAME,
	FRONT,
	TELE
};

// NOLINTNEXTLINE(misc-use-internal-linkage)
class COutLineLayer
{
private:
	CMapItemLayerTilemap *GetLayer(CGameClient *pThis) const
	{
		switch(m_Type)
		{
		case OutlineLayer::GAME:
			return pThis->Layers()->GameLayer();
		case OutlineLayer::FRONT:
			return pThis->Layers()->FrontLayer();
		case OutlineLayer::TELE:
			return pThis->Layers()->TeleLayer();
		default:
			return nullptr;
		}
	}
	int GetLayerData(CGameClient *pThis) const
	{
		switch(m_Type)
		{
		case OutlineLayer::GAME:
			return pThis->Layers()->GameLayer()->m_Data;
		case OutlineLayer::FRONT:
			return pThis->Layers()->FrontLayer()->m_Front;
		case OutlineLayer::TELE:
			return pThis->Layers()->TeleLayer()->m_Tele;
		default:
			return -1;
		}
	}

public:
	const OutlineLayer m_Type;
	void GetMeta(CGameClient *pThis, ivec2 &Size) const
	{
		Size = {0, 0};
		const auto *pLayer = GetLayer(pThis);
		if(!pLayer)
			return;
		const size_t TileSize = m_Type == OutlineLayer::TELE ? sizeof(CTeleTile) : sizeof(CTile);
		const int DataSize = pThis->Layers()->Map()->GetDataSize(GetLayerData(pThis));
		if(DataSize <= 0 || (size_t)DataSize < (size_t)pLayer->m_Width * (size_t)pLayer->m_Height * TileSize)
			return;
		Size = {pLayer->m_Width, pLayer->m_Height};
	}
	CMapLoadTask SetData(CGameClient *pThis, int *pData, const ivec2 &Size) const
	{
		const auto *pLayer = GetLayer(pThis);
		if(!pLayer)
			co_return;
		const auto *pTiles = (CTile *)pThis->Layers()->Map()->GetData(GetLayerData(pThis));
		if(!pTiles)
			co_return;
		CMapLoadSliceBudget SliceBudget;
		for(int y = 0; y < pLayer->m_Height; ++y)
		{
			for(int x = 0; x < pLayer->m_Width; ++x)
			{
				if(x % 256 == 0 && SliceBudget.Expired())
					co_await std::suspend_always{};
				const int Index = y * pLayer->m_Width + x;
				const int IndexOut = y * Size.x + x;
				if(m_Type == OutlineLayer::TELE)
				{
					const auto &Tile = ((CTeleTile *)pTiles)[Index];
					if(Tile.m_Number != 0 && Tile.m_Type != 0)
						pData[IndexOut] = OUTLINE_TELE;
				}
				else
				{
					const auto Tile = pTiles[Index].m_Index;
					if(Tile == TILE_SOLID)
						pData[IndexOut] = OUTLINE_SOLID;
					else if(Tile == TILE_NOHOOK)
						pData[IndexOut] = OUTLINE_NOHOOK;
					else if(Tile == TILE_DFREEZE)
						pData[IndexOut] = OUTLINE_DEEPFREEZE;
					else if(Tile == TILE_FREEZE || Tile == TILE_LFREEZE)
						pData[IndexOut] = OUTLINE_FREEZE;
					else if(Tile == TILE_DUNFREEZE)
						pData[IndexOut] = OUTLINE_DEEPUNFREEZE;
					else if(Tile == TILE_UNFREEZE || Tile == TILE_LUNFREEZE)
						pData[IndexOut] = OUTLINE_UNFREEZE;
					else if(Tile == TILE_DEATH)
						pData[IndexOut] = OUTLINE_KILL;
				}
			}
		}
	}
};

// The order of this determines order of priority into the one map (tele + freeze = tele)
static constexpr COutLineLayer OUTLINE_LAYERS[] = {{OutlineLayer::TELE}, {OutlineLayer::GAME}, {OutlineLayer::FRONT}};
static constexpr size_t MAX_OUTLINE_MAP_TILES = 4096 * 4096;

void COutlines::ClearGeometry()
{
	for(auto &View : m_aViews)
	{
		if(View.m_Container != -1)
			Graphics()->DeleteQuadContainer(View.m_Container);
		View = {};
	}
}

void COutlines::OnInit()
{
	if(g_Config.m_QmOutlineAlphaMigrated)
		return;
	for(int i = 0; i < (int)qm_outline::EType::COUNT; ++i)
	{
		const auto Palette = qm_outline::PaletteConfig(static_cast<qm_outline::EType>(i));
		for(auto *pColor : Palette.m_apColors)
			if((*pColor & 0xff000000u) == 0)
				*pColor |= 0xff000000u;
	}
	g_Config.m_QmOutlineAlphaMigrated = 1;
}

void COutlines::OnMapLoad()
{
	ClearGeometry();
	m_MapPreparation.Reset();
	m_Regions = {};
	m_OutlineIndex = {};
	m_MapDataSize = {0, 0};
	std::vector<int>().swap(m_vMapData);
}

CMapLoadTask COutlines::PrepareMap()
{
	// 图层集合固定，保留原筛选及覆盖顺序。
	std::array<const COutLineLayer *, std::size(OUTLINE_LAYERS)> apValidLayers{};
	size_t NumValidLayers = 0;
	size_t NumTiles = 0;
	if(!QmPrepareOutlineMapCache(m_MapDataSize, m_vMapData, [&] {
		   for(const auto &Layer : OUTLINE_LAYERS)
		   {
			   ivec2 LayerSize;
			   Layer.GetMeta(GameClient(), LayerSize);
			   if(LayerSize.x <= 0 || LayerSize.y <= 0)
				   continue;
			   m_MapDataSize.x = std::max(m_MapDataSize.x, LayerSize.x);
			   m_MapDataSize.y = std::max(m_MapDataSize.y, LayerSize.y);
			   apValidLayers[NumValidLayers++] = &Layer;
		   }
		   if(m_MapDataSize.x <= 0 || m_MapDataSize.y <= 0)
			   return;

		   const size_t MapWidth = (size_t)m_MapDataSize.x;
		   const size_t MapHeight = (size_t)m_MapDataSize.y;
		   if(MapWidth > std::numeric_limits<size_t>::max() / MapHeight)
		   {
			   log_warn("outlines", "Map size overflow for outline cache: %dx%d", m_MapDataSize.x, m_MapDataSize.y);
			   m_MapDataSize = {0, 0};
			   return;
		   }
		   NumTiles = MapWidth * MapHeight;
		   if(NumTiles > MAX_OUTLINE_MAP_TILES)
		   {
			   log_warn("outlines", "Map too large for outline cache: %dx%d", m_MapDataSize.x, m_MapDataSize.y);
			   m_MapDataSize = {0, 0};
			   NumTiles = 0;
			   return;
		   }

		   m_vMapData.reserve(NumTiles);
	   }))
		co_return;
	CMapLoadSliceBudget SliceBudget;
	while(m_vMapData.size() < NumTiles)
	{
		if(SliceBudget.Expired())
			co_await std::suspend_always{};
		m_vMapData.resize(std::min(NumTiles, m_vMapData.size() + 4096), OUTLINE_NONE);
	}
	for(size_t Index = 0; Index < NumValidLayers && NumTiles > 0; ++Index)
		co_await apValidLayers[Index]->SetData(GameClient(), m_vMapData.data(), m_MapDataSize);
}

void COutlines::OnRender()
{
	if(!g_Config.m_QmOutline || (Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK))
	{
		if(m_MapPreparation.HasWork() || m_aViews.front().m_Container != -1)
			OnMapLoad();
		return;
	}
	if(!g_Config.m_ClOverlayEntities && g_Config.m_QmOutlineEntities)
		return;
	if(!Layers()->Map() || !m_MapPreparation.Advance(Graphics()->ScreenRefreshRate(), [this] { return PrepareMap(); }) || m_vMapData.empty())
		return;

	const float Scale = 32.0f;

	float ScreenX0, ScreenY0, ScreenX1, ScreenY1;
	Graphics()->GetScreen(&ScreenX0, &ScreenY0, &ScreenX1, &ScreenY1);
	auto Range = QmCalcOutlineTileRange(vec2(ScreenX0, ScreenY0), vec2(ScreenX1, ScreenY1), ivec2(Graphics()->ScreenWidth(), Graphics()->ScreenHeight()));
	if(g_Config.m_BcEntitiesRounding > 0)
	{
		if(m_Regions.m_vTypes.empty())
		{
			m_Regions.Load(Layers());
			m_OutlineIndex.Build(m_Regions);
		}
		// Indexed contours visit only boundaries, so distant zoom can use the full viewport.
		const auto Full = MapRenderScreen::TileRange(ScreenX0, ScreenY0, ScreenX1, ScreenY1, Scale, MapRenderScreen::ETileRangeMode::IMMEDIATE);
		if(Full && !m_Regions.m_vTypes.empty())
			Range = SQmOutlineTileRange{{Full->m_X0, Full->m_Y0}, {Full->m_X1, Full->m_Y1}};
	}
	if(!Range)
		return;

	// 配置与颜色只随帧变化，不随 tile 变化。
	struct COutlineConfig
	{
		int m_Enable;
		int m_Width;
		unsigned int m_Color;
	};
	const COutlineConfig aConfigs[] = {
		{0, 0, 0},
		{g_Config.m_QmOutlineUnfreeze, g_Config.m_QmOutlineWidthUnfreeze, g_Config.m_QmOutlineColorUnfreeze},
		{g_Config.m_QmOutlineDeepUnfreeze, g_Config.m_QmOutlineWidthDeepUnfreeze, g_Config.m_QmOutlineColorDeepUnfreeze},
		{g_Config.m_QmOutlineFreeze, g_Config.m_QmOutlineWidthFreeze, g_Config.m_QmOutlineColorFreeze},
		{g_Config.m_QmOutlineDeepFreeze, g_Config.m_QmOutlineWidthDeepFreeze, g_Config.m_QmOutlineColorDeepFreeze},
		{g_Config.m_QmOutlineTele, g_Config.m_QmOutlineWidthTele, g_Config.m_QmOutlineColorTele},
		{g_Config.m_QmOutlineKill, g_Config.m_QmOutlineWidthKill, g_Config.m_QmOutlineColorKill},
		{g_Config.m_QmOutlineNoHook, g_Config.m_QmOutlineWidthNoHook, g_Config.m_QmOutlineColorNoHook},
		{g_Config.m_QmOutlineSolid, g_Config.m_QmOutlineWidthSolid, g_Config.m_QmOutlineColorSolid},
	};
	using qm_outline::EType;
	const EType aTypes[] = {EType::COUNT, EType::UNFREEZE, EType::DEEP_UNFREEZE, EType::FREEZE, EType::DEEP_FREEZE, EType::TELE, EType::KILL, EType::NOHOOK, EType::SOLID};

	ColorRGBA aColors[OUTLINE_SOLID + 1];
	for(int Type = OUTLINE_NONE; Type <= OUTLINE_SOLID; ++Type)
	{
		// Per-tile opacity is multiplied by the global and wall sliders.
		aColors[Type] = color_cast<ColorRGBA>(ColorHSLA(aConfigs[Type].m_Color, true));
		aColors[Type].a *= g_Config.m_QmOutlineAlpha / 100.0f;
	}
	aColors[OUTLINE_SOLID].a *= g_Config.m_QmOutlineSolidAlpha / 100.0f;
	aColors[OUTLINE_NOHOOK].a *= g_Config.m_QmOutlineSolidAlpha / 100.0f;

	std::array<bool, OUTLINE_SOLID + 1> aEnabled{};
	for(int Type = OUTLINE_UNFREEZE; Type <= OUTLINE_SOLID; ++Type)
	{
		aEnabled[Type] = aConfigs[Type].m_Enable && aConfigs[Type].m_Width > 0 && aColors[Type].a > 0.0f;
	}
	const auto Enabled = [&](int Type, int X, int Y) {
		if(Type <= OUTLINE_SOLID)
			return aEnabled[Type];
		static bool s_InvalidOutlineTypeWarned = false;
		if(!s_InvalidOutlineTypeWarned)
		{
			s_InvalidOutlineTypeWarned = true;
			log_warn("outlines", "Invalid outline type %d at %d,%d on %dx%d map", Type, X, Y, m_MapDataSize.x, m_MapDataSize.y);
		}
		return false;
	};

	SQmOutlineDrawKey Key;
	static_assert(OUTLINE_SOLID == std::tuple_size_v<decltype(Key.m_aStyles)>);
	Key.m_Rounding = g_Config.m_BcEntitiesRounding;
	if(Key.m_Rounding > 0)
	{
		Key.m_RoundingMode = g_Config.m_BcEntitiesRoundingMode;
		const float PixelsPerUnit = Graphics()->ScreenWidth() / std::max(1.0f, ScreenX1 - ScreenX0);
		// Detail normally starts at 2. Level 1 keeps the same arcs with coarser interior sampling.
		Key.m_RoundingSteps = Scale * PixelsPerUnit < 12.0f ? 1 : RoundedTiles::Detail(Key.m_Rounding * 0.16f, PixelsPerUnit);
	}
	Key.m_Begin = Range->m_Begin;
	Key.m_End = Range->m_End;
	Key.m_Alpha = g_Config.m_QmOutlineAlpha;
	Key.m_SolidAlpha = g_Config.m_QmOutlineSolidAlpha;
	for(int Type = OUTLINE_UNFREEZE; Type <= OUTLINE_SOLID; ++Type)
	{
		if(!aEnabled[Type])
			continue;
		auto &Style = Key.m_aStyles[Type - 1];
		Style.m_Width = aConfigs[Type].m_Width;
		const auto Palette = qm_outline::PaletteConfig(aTypes[Type]);
		Style.m_Count = 1;
		for(int i = 0; i < Style.m_Count; ++i)
			Style.m_aColors[i] = *Palette.m_apColors[i];
	}

	Graphics()->TextureClear();
	// Retain the last few world-space windows across zoom transitions. A
	// smaller viewport may reuse a larger one only at matching detail/style.
	const bool Buffered = Graphics()->IsQuadContainerBufferingEnabled();
	const ivec2 Size = Key.m_End - Key.m_Begin;
	const int Margin = std::clamp(Size.x / 5, 8, 4096);
	const auto Matches = [&](const CView &View) {
		if(View.m_Quads < 0)
			return false;
		if(Key.m_Rounding == 0)
			return View.m_Key == Key;
		const auto &Cached = View.m_Key;
		if(Cached.m_Begin.x > Key.m_Begin.x || Cached.m_Begin.y > Key.m_Begin.y ||
			Cached.m_End.x < Key.m_End.x || Cached.m_End.y < Key.m_End.y)
			return false;
		const ivec2 Extra = Cached.m_End - Cached.m_Begin - Size;
		if((Extra.x > 5 * Margin || Extra.y > 5 * Margin) &&
			!(Key.m_RoundingSteps == 1 && Size.x >= m_MapDataSize.x / 2 && Size.y >= m_MapDataSize.y / 2))
			return false;
		auto Candidate = Key;
		Candidate.m_Begin = Cached.m_Begin;
		Candidate.m_End = Cached.m_End;
		return Candidate == Cached;
	};
	if(Buffered)
	{
		const auto It = std::find_if(m_aViews.begin(), m_aViews.end(), Matches);
		if(It != m_aViews.end())
		{
			std::rotate(m_aViews.begin(), It, It + 1);
			const auto &View = m_aViews.front();
			if(View.m_Quads > 0)
				Graphics()->RenderQuadContainer(View.m_Container, 0, View.m_Quads, false);
			return;
		}
	}
	// Reuse world-space geometry during pans and shrink the window after zooming in.
	if(Key.m_Rounding > 0 && !m_Regions.m_vTypes.empty() && Buffered)
	{
		// Once most of the map is visible, the same indexed boundary cells
		// cover the whole zoom range. Outside strips cost one stretched cell.
		constexpr int Border = 16384;
		if(Key.m_RoundingSteps == 1 && Size.x >= m_MapDataSize.x / 2 && Size.y >= m_MapDataSize.y / 2 &&
			m_MapDataSize.x < std::numeric_limits<int>::max() - 2 * Border && m_MapDataSize.y < std::numeric_limits<int>::max() - 2 * Border &&
			Key.m_Begin.x >= -Border && Key.m_Begin.y >= -Border &&
			Key.m_End.x <= m_MapDataSize.x + Border && Key.m_End.y <= m_MapDataSize.y + Border)
		{
			Key.m_Begin = ivec2(-Border, -Border);
			Key.m_End = m_MapDataSize + ivec2(Border, Border);
		}
		else
		{
			const int Limit = std::numeric_limits<int>::max() - Margin;
			if(Key.m_Begin.x >= -Limit && Key.m_Begin.y >= -Limit && Key.m_End.x <= Limit && Key.m_End.y <= Limit &&
				Size.x <= Limit - Margin && Size.y <= Limit - Margin)
			{
				Key.m_Begin -= ivec2(Margin, Margin);
				Key.m_End += ivec2(Margin, Margin);
			}
		}
	}

	const bool SameView = Key == m_aViews.front().m_Key;
	if(Buffered && Key.m_Rounding > 0 && m_aViews.front().m_Quads >= 0)
		std::rotate(m_aViews.begin(), m_aViews.end() - 1, m_aViews.end());
	auto &Current = m_aViews.front();
	Current.m_Key = Key;
	Current.m_Quads = -1;

	const auto Draw = [&](bool Cache) {
		int Quads = 0;
		const auto Append = [&](const auto *pItems, int Count) {
			if(Quads >= 0)
				Quads = Graphics()->QuadContainerAddQuads(Current.m_Container, pItems, Count) < 0 ? -1 : Quads + Count;
		};
		if(Key.m_Rounding > 0 && !m_Regions.m_vTypes.empty())
		{
			// Share the fill silhouette, but retain EXclient's separate nohook and deep-freeze styles.
			// Meshes depend only on topology, width and rounding, never on map or camera.
			static thread_local std::unordered_map<uint64_t, std::vector<std::array<vec2, 4>>> s_Shapes;
			static thread_local std::array<int, 2> s_Rounding{};
			const std::array<int, 2> Rounding{Key.m_Rounding, Key.m_RoundingMode};
			if(s_Rounding != Rounding || s_Shapes.size() > 4096)
			{
				s_Shapes.clear();
				s_Rounding = Rounding;
			}
			std::vector<IGraphics::CFreeformItem> vItems;
			m_OutlineIndex.Visit(Key.m_Begin.x, Key.m_Begin.y, Key.m_End.x, Key.m_End.y,
				[&](const CEntityOutlineIndex::CCell &Cell, vec2 Position, vec2 Stretch) {
					const int X = std::clamp(Cell.m_Position.x, 0, m_MapDataSize.x - 1);
					const int Y = std::clamp(Cell.m_Position.y, 0, m_MapDataSize.y - 1);
					const int Type = m_vMapData[Y * m_MapDataSize.x + X];
					if(!Enabled(Type, X, Y))
						return;
					const int Width = aConfigs[Type].m_Width;
					auto [It, Inserted] = s_Shapes.try_emplace(Cell.Key() | (uint64_t(Width) << 24) | (uint64_t(Key.m_RoundingSteps) << 32));
					if(Inserted)
					{
						auto Shape = RoundedTiles::Build(Cell.m_Mask, Key.m_Rounding * 0.16f, Key.m_RoundingMode, Key.m_RoundingSteps, Cell.m_Blockers, Cell.m_Transition);
						RoundedTiles::RemoveLowerPriorityEdges(Shape, Cell.m_HigherMask);
						const auto Triangles = RoundedTiles::Outline(Shape, Width, Key.m_RoundingSteps);
						// Pack consecutive triangles sharing a diagonal into a single freeform quad.
						for(size_t i = 0; i < Triangles.size(); ++i)
						{
							const auto &T = Triangles[i];
							vec2 Fourth = T[2];
							if(i + 1 < Triangles.size() && T[0] == Triangles[i + 1][0] && T[2] == Triangles[i + 1][1])
								Fourth = Triangles[++i][2];
							It->second.push_back({T[0], T[1], Fourth, T[2]});
						}
					}
					vItems.clear();
					for(const auto &Q : It->second)
						vItems.emplace_back(Position + Q[0] * Stretch, Position + Q[1] * Stretch, Position + Q[2] * Stretch, Position + Q[3] * Stretch);
					if(vItems.empty())
						return;
					Graphics()->SetColor(aColors[Type]);
					if(Cache)
						Append(vItems.data(), (int)vItems.size());
					else
						Graphics()->QuadsDrawFreeform(vItems.data(), (int)vItems.size());
				});
			return Quads;
		}
		for(int y = Range->m_Begin.y; y < Range->m_End.y; y++)
		{
			QmVisitOutlineRow(m_vMapData, m_MapDataSize.x, m_MapDataSize.y, y, Range->m_Begin.x, Range->m_End.x, Enabled, [&](int x, int Type, int Neighbors) {
				const COutlineConfig &Config = aConfigs[Type];
				const ColorRGBA &OutlineColor = aColors[Type];
				bool aNeighbors[8];
				for(int i = 0; i < 8; ++i)
					aNeighbors[i] = (Neighbors & (1 << i)) != 0;
				// Figure out edges
				IGraphics::CQuadItem aQuads[8];
				int NumQuads = 0;
				// Lone corners first
				if(!aNeighbors[0] && aNeighbors[1] && aNeighbors[3])
					aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale, y * Scale, Config.m_Width, Config.m_Width);
				if(!aNeighbors[2] && aNeighbors[1] && aNeighbors[4])
					aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale + Scale - Config.m_Width, y * Scale, Config.m_Width, Config.m_Width);
				if(!aNeighbors[5] && aNeighbors[3] && aNeighbors[6])
					aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale, y * Scale + Scale - Config.m_Width, Config.m_Width, Config.m_Width);
				if(!aNeighbors[7] && aNeighbors[6] && aNeighbors[4])
					aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale + Scale - Config.m_Width, y * Scale + Scale - Config.m_Width, Config.m_Width, Config.m_Width);
				// Top
				if(!aNeighbors[1])
					aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale, y * Scale, Scale, Config.m_Width);
				// Bottom
				if(!aNeighbors[6])
					aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale, y * Scale + Scale - Config.m_Width, Scale, Config.m_Width);
				// Left
				if(!aNeighbors[3])
				{
					if(aNeighbors[1] && aNeighbors[6])
						aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale, y * Scale, Config.m_Width, Scale);
					else if(aNeighbors[6])
						aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale, y * Scale + Config.m_Width, Config.m_Width, Scale - Config.m_Width);
					else if(aNeighbors[1])
						aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale, y * Scale, Config.m_Width, Scale - Config.m_Width);
					else
						aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale, y * Scale + Config.m_Width, Config.m_Width, Scale - Config.m_Width * 2.0f);
				}
				// Right
				if(!aNeighbors[4])
				{
					if(aNeighbors[1] && aNeighbors[6])
						aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale + Scale - Config.m_Width, y * Scale, Config.m_Width, Scale);
					else if(aNeighbors[6])
						aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale + Scale - Config.m_Width, y * Scale + Config.m_Width, Config.m_Width, Scale - Config.m_Width);
					else if(aNeighbors[1])
						aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale + Scale - Config.m_Width, y * Scale, Config.m_Width, Scale - Config.m_Width);
					else
						aQuads[NumQuads++] = IGraphics::CQuadItem(x * Scale + Scale - Config.m_Width, y * Scale + Config.m_Width, Config.m_Width, Scale - Config.m_Width * 2.0f);
				}
				if(NumQuads <= 0)
					return;

				Graphics()->SetColor(OutlineColor);
				if(Cache)
					Append(aQuads, NumQuads);
				else
					Graphics()->QuadsDrawTL(aQuads, NumQuads);
			});
		}

		return Quads;
	};

	// Upload padded rounded geometry once, even when the camera is moving.
	Graphics()->QuadsBegin();
	if((SameView || Key.m_Rounding > 0) && Buffered)
	{
		try
		{
			if(Current.m_Container == -1)
				Current.m_Container = Graphics()->CreateQuadContainer(false);
			else
				Graphics()->QuadContainerReset(Current.m_Container);
			if(Current.m_Container >= 0)
			{
				Current.m_Quads = Draw(true);
				if(Current.m_Quads > 0)
					Graphics()->QuadContainerUpload(Current.m_Container);
			}
			// Keep at most 200k extra quads besides the active view. Release
			// obsolete styles as well, including when rounding is disabled.
			int Remaining = 200000;
			for(size_t i = 1; i < m_aViews.size(); ++i)
			{
				auto &Old = m_aViews[i];
				if(Old.m_Container < 0)
					continue;
				if(Old.m_Quads > Remaining || Old.m_Key.m_Rounding != Key.m_Rounding ||
					Old.m_Key.m_RoundingMode != Key.m_RoundingMode || Old.m_Key.m_aStyles != Key.m_aStyles ||
					Old.m_Key.m_Alpha != Key.m_Alpha || Old.m_Key.m_SolidAlpha != Key.m_SolidAlpha)
				{
					Graphics()->DeleteQuadContainer(Old.m_Container);
					Old = {};
				}
				else
					Remaining -= Old.m_Quads;
			}
		}
		catch(const std::bad_alloc &)
		{
			ClearGeometry();
		}
		catch(const std::length_error &)
		{
			ClearGeometry();
		}
	}
	if(Current.m_Quads < 0)
		Draw(false);
	Graphics()->QuadsEnd();
	if(Current.m_Quads > 0)
		Graphics()->RenderQuadContainer(Current.m_Container, 0, Current.m_Quads, false);
}
