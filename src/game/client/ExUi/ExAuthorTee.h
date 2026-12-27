#ifndef GAME_CLIENT_EXUI_EXAUTHORTEE_H
#define GAME_CLIENT_EXUI_EXAUTHORTEE_H

#include <base/vmath.h>

namespace ExSponsorAuthors
{
	struct STeePresentation;
}

class CAnimState;
class CRenderTools;
struct CTeeRenderInfo;
class CUi;
class CUIRect;

namespace ExAuthorTee
{
	void Render(CUi *pUi, CRenderTools *pRenderTools, const CAnimState *pAnim, const CTeeRenderInfo &SkinInfo, int Emote, bool Cute, vec2 Position, const CUIRect &Bounds, const ExSponsorAuthors::STeePresentation &Presentation);
}

#endif
