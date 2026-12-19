#include <engine/shared/config.h>
#include <engine/shared/datafile.h>
#include <engine/shared/map.h>
#include <engine/storage.h>

#include <game/map/map_renderer.h>
#include <game/map/qm_entity_procedural.h>
#include <game/map/render_layer.h>

#include <gtest/gtest.h>
#include <test/support/icon_benchmark_graphics.h>
#include <test/test.h>

#include <algorithm>
#include <array>
#include <map>
#include <memory>
#include <unordered_map>
#include <vector>

namespace
{
	class CEntityPassGraphics : public CIconBenchmarkGraphics
	{
		std::unordered_map<int, size_t> m_AttributeCounts;

	public:
		struct SDraw
		{
			ColorRGBA m_Color;
			unsigned m_NumIndices;
		};
		std::vector<SDraw> m_vDraws;
		int m_ProceduralQuads = 0;
		float m_MaxProceduralQuadWidth = 0.0f;
		float m_EnamelBatchStyle = 0.0f;
		bool m_ProceduralBatch = false;
		bool m_TileBuffering = true;
		float m_ViewScale = 1.0f;
		float m_ViewX = 0.0f;
		int m_LegacyTeleQuads = 0;
		int m_AtlasPasses = 0;
		int m_AtlasIndex = 0;
		std::vector<std::pair<int, float>> m_vAtlasTiles;
		int m_GeometryBatches = 0;
		int m_GeometryCircles = 0;
		uint32_t m_BufferedBorderTiles = 0;
		int m_SpawnPixels = 0;
		std::vector<CQuadItem> m_vFlatQuads;
		std::vector<SRoundedRectSdfParams> m_vTeleRects;
		std::vector<CFreeformItem> m_vTeleBorders;
		std::vector<ColorRGBA> m_vFreeformColors;
		std::multimap<float, ColorRGBA> m_GradientColorsByX;
		bool m_CaptureGradient = false;
		std::array<CColorVertex, 4> m_aVertexColors{};
		bool m_HasGradientVertexColors = false;
		std::vector<unsigned char> m_vProceduralEdges;
		std::vector<unsigned char> m_vProceduralCorners;
		ColorRGBA m_FreeformColor;
		bool m_InTriangles = false;
		std::vector<char> m_vSurfaceCommands;

		CTextureHandle MakeTexture() { return CreateTextureHandle(m_NextId++); }
		bool IsTileBufferingEnabled() override { return m_TileBuffering; }
		bool HasRoundedRectSdf() override { return true; }
		void RenderRoundedRectSdf(const SRoundedRectSdfParams &Rect) override { m_vTeleRects.push_back(Rect); }
		bool IsQuadBufferingEnabled() override { return true; }
		bool HasTextureArraysSupport() const override { return true; }
		bool HasProceduralEntityBatch() override { return m_ProceduralBatch; }
		void BlendNone() override {}
		void BlendNormal() override {}
		void WrapClamp() override {}
		void WrapNormal() override {}
		void TextureSet(CTextureHandle) override {}
		void ClipDisable() override {}
		void MapScreen(float, float, float, float) override {}
		void GetScreen(float *pX0, float *pY0, float *pX1, float *pY1) const override
		{
			*pX0 = m_ViewX;
			*pY0 = 0.0f;
			*pX1 = m_ViewX + 192.0f * m_ViewScale;
			*pY1 = 32.0f * m_ViewScale;
		}

		int CreateBufferContainer(SBufferContainerInfo *pInfo) override
		{
			const int Container = CIconBenchmarkGraphics::CreateBufferContainer(pInfo);
			m_AttributeCounts.emplace(Container, pInfo->m_vAttributes.size());
			return Container;
		}
		void RenderTileLayer(int, const ColorRGBA &Color, char **, unsigned int *pDrawCounts, size_t NumOffsets) override
		{
			unsigned NumIndices = 0;
			for(size_t i = 0; i < NumOffsets; ++i)
				NumIndices += pDrawCounts[i];
			if(NumIndices > 0)
				m_vDraws.push_back({Color, NumIndices});
		}
		void RenderBorderTiles(int, const ColorRGBA &, char *, const vec2 &, const vec2 &, uint32_t DrawNum) override
		{
			m_BufferedBorderTiles += DrawNum;
		}
		void RenderProceduralEntityBatch(const SProceduralEntityBatchParams &Params, const GL_SVertex *pVertices, int NumQuads) override
		{
			m_vSurfaceCommands.push_back('F');
			m_EnamelBatchStyle = Params.m_Params0.w;
			m_ProceduralQuads += NumQuads;
			for(int Quad = 0; Quad < NumQuads; ++Quad)
			{
				m_MaxProceduralQuadWidth = std::max(m_MaxProceduralQuadWidth, pVertices[Quad * 4 + 1].m_Pos.x - pVertices[Quad * 4].m_Pos.x);
				m_vProceduralEdges.push_back(pVertices[Quad * 4].m_Color.b);
				m_vProceduralCorners.push_back(pVertices[Quad * 4].m_Color.r & 15u);
			}
		}
		void QuadsBegin() override { ++m_GeometryBatches; }
		void QuadsEnd() override {}
		void DrawCircle(float, float, float, int) override { ++m_GeometryCircles; }
		void QuadsDrawTL(const CQuadItem *pItems, int Count) override
		{
			m_SpawnPixels += Count;
			m_vFlatQuads.insert(m_vFlatQuads.end(), pItems, pItems + Count);
		}
		void QuadsSetSubset(float, float, float, float) override {}
		void SetColor(ColorRGBA Color) override
		{
			m_FreeformColor = Color;
			m_HasGradientVertexColors = false;
		}
		void QuadsDrawFreeform(const CFreeformItem *pItems, int Count) override
		{
			m_vSurfaceCommands.insert(m_vSurfaceCommands.end(), Count, m_InTriangles ? 'F' : 'B');
			m_vTeleBorders.insert(m_vTeleBorders.end(), pItems, pItems + Count);
			m_vFreeformColors.insert(m_vFreeformColors.end(), Count, m_FreeformColor);
			if(m_CaptureGradient && m_HasGradientVertexColors)
			{
				for(int i = 0; i < Count; ++i)
				{
					const float aX[] = {pItems[i].m_X0, pItems[i].m_X1, pItems[i].m_X2, pItems[i].m_X3};
					for(size_t Corner = 0; Corner < std::size(aX); ++Corner)
					{
						const auto &Vertex = m_aVertexColors[Corner];
						m_GradientColorsByX.emplace(aX[Corner], ColorRGBA(Vertex.m_R, Vertex.m_G, Vertex.m_B, Vertex.m_A));
					}
				}
			}
		}
		void QuadsTex3DBegin() override { ++m_AtlasPasses; }
		void QuadsTex3DEnd() override {}
		void QuadsTex3DDrawTL(const CQuadItem *, int Count) override
		{
			m_LegacyTeleQuads += Count;
			m_vAtlasTiles.insert(m_vAtlasTiles.end(), Count, {m_AtlasIndex, m_FreeformColor.a});
		}
		void TrianglesBegin() override { m_InTriangles = true; }
		void TrianglesEnd() override { m_InTriangles = false; }
		void QuadsSetSubsetFree(float, float, float, float, float, float, float, float, int Index) override
		{
			m_AtlasIndex = Index;
		}
		void SetColorVertex(const CColorVertex *pColors, size_t Num) override
		{
			m_HasGradientVertexColors = Num == m_aVertexColors.size();
			if(m_HasGradientVertexColors)
			{
				for(size_t i = 0; i < Num; ++i)
					m_aVertexColors[pColors[i].m_Index] = pColors[i];
			}
		}
	};

	class CEntityPassImages : public IMapImages
	{
	public:
		int m_EntityTextureRequests = 0;
		IGraphics::CTextureHandle Get(int) const override { return {}; }
		int Num() const override { return 0; }
		IGraphics::CTextureHandle GetEntities(EMapImageEntityLayerType) override
		{
			++m_EntityTextureRequests;
			return {};
		}
		IGraphics::CTextureHandle GetSpeedupArrow() override { return {}; }
		IGraphics::CTextureHandle GetTuneColors() override { return {}; }
		IGraphics::CTextureHandle GetOverlayBottom() override { return {}; }
		IGraphics::CTextureHandle GetOverlayTop() override { return {}; }
		IGraphics::CTextureHandle GetOverlayCenter() override { return {}; }
	};

	class CEntityPassEnvelopeEval : public IEnvelopeEval
	{
		void EnvelopeEval(int, int, ColorRGBA &, size_t) const override {}
	};

	class MapEntityOverlayAlphaIntegration : public ::testing::Test
	{
	protected:
		CEntityPassGraphics m_Graphics;
		CEntityPassImages m_Images;
		CTestInfo m_Info;
		std::unique_ptr<IStorage> m_pStorage;
		CMap m_Map;
		CRenderMap m_RenderMap;
		CEntityPassEnvelopeEval m_EnvEval;
		std::shared_ptr<CEnvelopeManager> m_pEnvelopes;
		CMapItemLayerTilemap m_Item{};
		std::unique_ptr<CRenderLayerEntityGame> m_pLayer;
		std::unique_ptr<CRenderLayerEntityTele> m_pTeleLayer;

		void SetUp() override
		{
			m_pStorage = m_Info.CreateTestStorage();
			ASSERT_NE(m_pStorage, nullptr);
		}

		void Prepare(bool Walls = false, bool Spawns = false)
		{
			CDataFileWriter Writer;
			ASSERT_TRUE(Writer.Open(m_pStorage.get(), "entity-overlay-alpha.map"));
			CTile aTiles[6] = {};
			if(Spawns)
			{
				aTiles[0].m_Index = ENTITY_OFFSET + ENTITY_SPAWN;
				aTiles[1].m_Index = ENTITY_OFFSET + ENTITY_SPAWN_BLUE;
			}
			else if(Walls)
			{
				aTiles[0].m_Index = TILE_THROUGH;
				aTiles[1].m_Index = TILE_SOLID;
				aTiles[2].m_Index = TILE_NOHOOK;
				aTiles[3].m_Index = TILE_STOP;
				aTiles[5].m_Index = TILE_SOLID;
			}
			else
			{
				aTiles[0].m_Index = TILE_FREEZE;
				aTiles[1].m_Index = TILE_DEATH;
			}
			const int Width = Walls ? 6 : 2;
			const int DataIndex = Writer.AddData(Width * sizeof(CTile), aTiles);
			ASSERT_GE(DataIndex, 0);
			ASSERT_TRUE(Writer.Finish());
			ASSERT_TRUE(m_Map.GetReader()->Open(m_pStorage.get(), "entity-overlay-alpha.map", IStorage::TYPE_SAVE));

			m_Item.m_Width = Width;
			m_Item.m_Height = 1;
			m_Item.m_Image = -1;
			m_Item.m_Color = CColor(255, 255, 255, 255);
			m_Item.m_ColorEnv = -1;
			m_Item.m_Flags = TILESLAYERFLAG_GAME;
			m_Item.m_Data = DataIndex;
			m_pEnvelopes = std::make_shared<CEnvelopeManager>(&m_EnvEval, &m_Map);
			m_RenderMap.Init(&m_Graphics, nullptr);
			m_pLayer = std::make_unique<CRenderLayerEntityGame>(0, 0, TILESLAYERFLAG_GAME, &m_Item);
			m_pLayer->OnInit(&m_Graphics, nullptr, &m_RenderMap, m_pEnvelopes, &m_Map, &m_Images, true);
			ASSERT_TRUE(m_pLayer->IsValid());
			m_pLayer->Prepare().Finish();
		}

		void TearDown() override
		{
			if(m_pLayer)
				m_pLayer->Unload();
			if(m_pTeleLayer)
				m_pTeleLayer->Unload();
		}

		void PrepareTele(bool Buffering)
		{
			CDataFileWriter Writer;
			ASSERT_TRUE(Writer.Open(m_pStorage.get(), "tele-overlay.map"));
			CTeleTile aTiles[] = {{7, TILE_TELEIN}, {7, TILE_TELECHECK}, {0, TILE_TELECHECKIN}, {0, 0}, {0, 0}};
			const int DataIndex = Writer.AddData(sizeof(aTiles), aTiles);
			ASSERT_GE(DataIndex, 0);
			ASSERT_TRUE(Writer.Finish());
			ASSERT_TRUE(m_Map.GetReader()->Open(m_pStorage.get(), "tele-overlay.map", IStorage::TYPE_SAVE));
			m_Item.m_Width = std::size(aTiles);
			m_Item.m_Height = 1;
			m_Item.m_Tele = DataIndex;
			m_Item.m_Flags = TILESLAYERFLAG_TELE;
			m_pEnvelopes = std::make_shared<CEnvelopeManager>(&m_EnvEval, &m_Map);
			m_RenderMap.Init(&m_Graphics, nullptr);
			m_Graphics.m_TileBuffering = Buffering;
			m_pTeleLayer = std::make_unique<CRenderLayerEntityTele>(0, 0, TILESLAYERFLAG_TELE, &m_Item);
			m_pTeleLayer->OnInit(&m_Graphics, nullptr, &m_RenderMap, m_pEnvelopes, &m_Map, &m_Images, Buffering);
			ASSERT_TRUE(m_pTeleLayer->IsValid());
			m_pTeleLayer->Prepare().Finish();
			m_Images.m_EntityTextureRequests = 0;
		}

		std::vector<ColorRGBA> Draw(int OverlayPercent, bool RenderBorder = false)
		{
			m_Graphics.m_vDraws.clear();
			m_Graphics.m_ProceduralQuads = 0;
			CRenderLayerParams Params{};
			Params.m_RenderType = RENDERTYPE_FOREGROUND;
			Params.m_EntityOverlayVal = OverlayPercent;
			Params.m_RenderText = false;
			Params.m_RenderTileBorder = RenderBorder;
			EXPECT_TRUE(m_pLayer->DoRender(Params));
			m_pLayer->Render(Params);

			std::vector<ColorRGBA> vColors;
			vColors.reserve(m_Graphics.m_vDraws.size());
			for(const auto &Draw : m_Graphics.m_vDraws)
				vColors.push_back(Draw.m_Color);
			return vColors;
		}
	};
} // namespace

TEST_F(MapEntityOverlayAlphaIntegration, WallsUseAtlasAtGlobalOpacity)
{
	m_Graphics.m_ProceduralBatch = true;
	ASSERT_NO_FATAL_FAILURE(Prepare(true));
	auto vColors = Draw(50);
	ASSERT_EQ(vColors.size(), 1u);
	EXPECT_FLOAT_EQ(vColors[0].a, 0.5f);
	EXPECT_EQ(m_Graphics.m_vDraws.front().m_NumIndices, 30u);
	EXPECT_EQ(m_Graphics.m_ProceduralQuads, 0);
	vColors = Draw(100);
	ASSERT_EQ(vColors.size(), 1u);
	EXPECT_FLOAT_EQ(vColors[0].a, 1.0f);
}

TEST_F(MapEntityOverlayAlphaIntegration, SpawnsUseAtlas)
{
	ASSERT_NO_FATAL_FAILURE(Prepare(false, true));
	Draw(100);
	ASSERT_EQ(m_Graphics.m_vDraws.size(), 1u);
	EXPECT_EQ(m_Graphics.m_vDraws.front().m_NumIndices, 12u);
	EXPECT_EQ(m_Graphics.m_ProceduralQuads, 0);
}

TEST_F(MapEntityOverlayAlphaIntegration, ImmediateAtlasUsesGlobalOpacity)
{
	m_Graphics.m_TileBuffering = false;
	ASSERT_NO_FATAL_FAILURE(Prepare());
	Draw(50);
	EXPECT_EQ(m_Graphics.m_AtlasPasses, 2);
	EXPECT_EQ(m_Graphics.m_vAtlasTiles, (std::vector<std::pair<int, float>>{{TILE_FREEZE, 0.5f}, {TILE_DEATH, 0.5f}}));
}

TEST_F(MapEntityOverlayAlphaIntegration, BufferedTeleAndCheckpointUseSameTexture)
{
	ASSERT_NO_FATAL_FAILURE(PrepareTele(true));
	CRenderLayerParams Params{};
	Params.m_EntityOverlayVal = 80;
	Params.m_RenderText = false;
	m_pTeleLayer->Render(Params);
	ASSERT_EQ(m_Graphics.m_vDraws.size(), 1u);
	EXPECT_EQ(m_Graphics.m_vDraws.front().m_NumIndices, 18u);
	EXPECT_FLOAT_EQ(m_Graphics.m_vDraws.front().m_Color.a, 0.8f);
	EXPECT_TRUE(m_Graphics.m_vTeleRects.empty());
}

TEST_F(MapEntityOverlayAlphaIntegration, ImmediateTeleAndCheckpointUseSameTexture)
{
	ASSERT_NO_FATAL_FAILURE(PrepareTele(false));
	CRenderLayerParams Params{};
	Params.m_EntityOverlayVal = 80;
	Params.m_RenderText = false;
	m_pTeleLayer->Render(Params);
	EXPECT_EQ(m_Graphics.m_LegacyTeleQuads, 3);
	EXPECT_TRUE(m_Graphics.m_vTeleRects.empty());
}
