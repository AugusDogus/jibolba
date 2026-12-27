// Clearing without a copy (port/sdk.h).
#include <dolphin/gx.h>
#include <dolphin/gx/GXAurora.h>

extern "C" void Gx__Clear(int left, int top, int width, int height, int color, int depth, unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
    GXClearSubrect(color != 0, GX_TRUE, depth != 0, GXColor{ r, g, b, a }, 0xFFFFFF, left, top, width, height);
}
