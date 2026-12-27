#ifndef GAME_CLIENT_COMPONENTS_EXCLIENT_SPONSOR_CHAT_RENDER_H
#define GAME_CLIENT_COMPONENTS_EXCLIENT_SPONSOR_CHAT_RENDER_H

#include "sponsor_chat_style.h"

#include <engine/textrender.h>

class IGraphics;

void ExSponsorChatAddPlatinumSplits(CTextCursor &Cursor, const char *pText, float Alpha);
void ExRenderSponsorChatText(IGraphics *pGraphics, ITextRender *pTextRender, const STextContainerIndex &Index, EExSponsorChatStyle Style, float Alpha, float X, float Y, float FontSize, const SExSponsorChatSweep &SweepState, double TimeSeconds);

#endif
