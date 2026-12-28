// What becomes of a quad of the screen in a picture wider than 4:3: one of kQuadWideFlags (game/effect.h), or 0 if it stays in the 4:3 screen in the middle.
// PLACE_QUAD is for one quad, by its id, PLACE_ITEM for all quads of a MenuItem, without its children. The console has neither.
#ifndef PORT_PICTURE_PLACE_H
#define PORT_PICTURE_PLACE_H
#if __GNUC__ >= 3
#include "game/effect.h"
extern "C" void EffectHandle__SetWideFlags(int id, int flags);
#define PLACE_QUAD(id, flags) EffectHandle__SetWideFlags(id, flags)
#define PLACE_ITEM(item, flags) ((item).wideFlags = (flags))
#else
#define PLACE_QUAD(id, flags) ((void)0)
#define PLACE_ITEM(item, flags) ((void)0)
#endif
#endif
