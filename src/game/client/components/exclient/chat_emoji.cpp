#include "chat_emoji.h"

#include "chat_emoji_render.h"

#include <engine/engine.h>

#include <game/client/gameclient.h>

void CExChatEmoji::EnsureTextureLoaded(EExChatEmoji Emoji) const
{
	if(!ExChatEmojiIsKnown(Emoji))
		return;
	if(m_LoadState.Request(Emoji))
		StartNextLoad();
}

void CExChatEmoji::StartNextLoad() const
{
	m_LoadState.TryStart([&](EExChatEmoji Emoji) { return ExCreateChatEmojiLoadJob(Storage(), Emoji); },
		[&](const std::shared_ptr<CExChatEmojiLoadJob> &pJob) { return Engine() && Engine()->TryAddJob(pJob); });
}

void CExChatEmoji::OnUpdate()
{
	m_LoadState.Poll([&] { return GameClient()->GpuUploadLimiter()->CanUpload(); },
		[&](CImageInfo &Image, EExChatEmoji Emoji) {
			const auto Texture = Graphics()->LoadTextureRawMove(Image, 0, ExChatEmojiTexturePath(Emoji));
			if(!Texture.IsValid())
				return false;
			m_aTextures[static_cast<size_t>(Emoji) - 1] = Texture;
			GameClient()->GpuUploadLimiter()->OnUploaded();
			return true;
		});
	StartNextLoad();
}

void CExChatEmoji::OnShutdown()
{
	m_LoadState.Clear();
	for(IGraphics::CTextureHandle &Texture : m_aTextures)
	{
		if(Texture.IsValid())
			Graphics()->UnloadTexture(&Texture);
	}
}

bool CExChatEmoji::CanRender(EExChatEmoji Emoji) const
{
	if(!ExChatEmojiIsKnown(Emoji))
		return false;
	EnsureTextureLoaded(Emoji);
	const std::size_t TextureIndex = static_cast<std::size_t>(Emoji) - 1;
	return ExChatEmojiShouldRenderImage(Emoji, m_aTextures[TextureIndex].IsValid());
}

uint32_t CExChatEmoji::ReadyMask(uint32_t Requested) const
{
	if(Requested == 0)
		return 0;
	uint32_t Ready = 0;
	for(const auto &Definition : EX_CHAT_EMOJI_DEFINITIONS)
	{
		const uint32_t Bit = ExChatEmojiBit(Definition.m_Emoji);
		if((Requested & Bit) && CanRender(Definition.m_Emoji))
			Ready |= Bit;
	}
	return Ready;
}

void CExChatEmoji::Render(EExChatEmoji Emoji, float X, float Y, float Width, float Height, float Alpha) const
{
	if(!CanRender(Emoji))
		return;

	const std::size_t TextureIndex = static_cast<std::size_t>(Emoji) - 1;
	ExRenderChatEmoji(*Graphics(), m_aTextures[TextureIndex], X, Y, Width, Height, Alpha);
}
