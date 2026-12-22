// Frame persistence adapted from BestClient e1a4901. Blend the world before the HUD.
#include "motion_blur.h"
#include <engine/client.h>
#include <game/client/gameclient.h>

void CMotionBlur::OnShutdown()
{
	if(m_History.IsValid())
		Graphics()->DestroyRenderTarget(&m_History);
	m_LastFrame = 0;
}

void CMotionBlur::OnRender()
{
	auto *pGraphics = Graphics();
	const int Width = pGraphics->ScreenWidth();
	const int Height = pGraphics->ScreenHeight();
	if(GameClient()->m_Menus.IsActive() || !BcMotionBlurEnabled() || !pGraphics->IsBackbufferCaptureSupported() || !pGraphics->IsRenderTargetSupported() || Width <= 0 || Height <= 0 ||
		(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK))
	{
		OnShutdown();
		return;
	}
	if(Width != m_Width || Height != m_Height || !m_History.IsValid())
	{
		OnShutdown();
		m_Width = Width;
		m_Height = Height;
		m_History = pGraphics->CreateRenderTarget(Width, Height);
		if(!m_History.IsValid())
			return;
	}
	const bool HasFrame = m_LastFrame && time_get() - m_LastFrame < time_freq() / 5;
	const float FrameTime = BcMotionBlurAdvanceFrameTime(m_LastFrame);
	if(HasFrame)
	{
		const float Strength = g_Config.m_BcMotionBlurStrength / 95.0f;
		const bool Vulkan = str_comp_nocase(g_Config.m_GfxBackend, "Vulkan") == 0;
		constexpr float MaxPassAlpha = 0.85f;
		float RefAlpha60 = Strength * Strength * 0.58f;
		if(Vulkan)
		{
			const float Total = Strength * 4.0f;
			const int RefPasses = std::max(1, (int)std::ceil(Total / MaxPassAlpha));
			RefAlpha60 = 1.0f - std::pow(1.0f - Total / RefPasses, RefPasses);
		}

		// DrawRenderTarget rounds vertex alpha to 8 bits. A single Vulkan pass
		// can round to 255 and replace the entire new frame with history.
		const float Alpha = BcMotionBlurPersistence(RefAlpha60, FrameTime);
		int Passes = 1;
		IGraphics::SRenderTargetDrawParams Params;
		Params.m_Alpha = Alpha;
		if(Vulkan && Alpha > MaxPassAlpha)
		{
			Passes = (int)std::ceil(std::log1p(-Alpha) / std::log1p(-MaxPassAlpha));
			Params.m_Alpha = 1.0f - std::pow(1.0f - Alpha, 1.0f / Passes);
		}
		// Backbuffer capture already uses the default vertically flipped UVs.
		float Right, Bottom;
		pGraphics->GetScreen(&Params.m_X, &Params.m_Y, &Right, &Bottom);
		Params.m_W = Right - Params.m_X;
		Params.m_H = Bottom - Params.m_Y;
		pGraphics->BlendNormal();
		for(int Pass = 0; Pass < Passes; ++Pass)
			pGraphics->DrawRenderTarget(m_History, Params);
	}
	if(!pGraphics->CaptureBackbufferToRenderTarget(m_History))
		m_LastFrame = 0;
}
