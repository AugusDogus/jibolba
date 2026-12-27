// The few functions of the graphics library whose results the game uses. Nothing is drawn.
#include "game/functions.h"
#include "game/gx.h"

extern "C" {
// The graphics chip reaches one token with each question for it.
static unsigned short sTokens[2];
void GXSetDrawSync(unsigned short token) { sTokens[0] = sTokens[1]; sTokens[1] = token; }
unsigned short GXReadDrawSync() { unsigned short token = sTokens[0]; sTokens[0] = sTokens[1]; return token; }
int GXGetTexBufferSize(unsigned short w, unsigned short h, int format, int, int)
{
    int bits = format == 0 || format == 8 || format == 14 ? 4 : format == 1 || format == 2 || format == 9 ? 8 : format == 6 ? 32 : 16;
    int tw = bits == 4 || bits == 8 ? 8 : 4, th = bits == 4 ? 8 : 4;
    return ((w + tw - 1) & ~(tw - 1)) * ((h + th - 1) & ~(th - 1)) * bits / 8;
}
void GDInitGDLObj(void* to, void* start, int length)
{
    GDLObj* list = (GDLObj*)to;
    list->start = list->ptr = (char*)start;
    list->top = (char*)start + length;
}
}
