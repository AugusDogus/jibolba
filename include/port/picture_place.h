// What becomes of a quad of the screen in a picture wider than 4:3: one of kQuadWideFlags (game/effect.h), or 0 if it stays in the 4:3 screen in the middle.
// PLACE_QUAD is for one quad, by its id, PLACE_ITEM for all quads of a MenuItem, without its children, and PLACE_QUAD_OF gives a quad to its item,
// as the item or as its shadow. The console has none.
#ifndef PORT_PICTURE_PLACE_H
#define PORT_PICTURE_PLACE_H
#if __GNUC__ >= 3
#include "game/effect.h"
extern "C" void EffectHandle__SetWideFlags(int id, int flags);
extern "C" void EffectHandle__SetItem(int id, const MenuItem* item, int isShadow);
#define PLACE_QUAD(id, flags) EffectHandle__SetWideFlags(id, flags)
#define PLACE_ITEM(item, flags) ((item).wideFlags = (flags))
#define PLACE_QUAD_OF(item, id, isShadow) EffectHandle__SetItem(id, item, isShadow)
#else
#define PLACE_QUAD(id, flags) ((void)0)
#define PLACE_ITEM(item, flags) ((void)0)
#define PLACE_QUAD_OF(item, id, isShadow) ((void)0)
#endif
#endif
