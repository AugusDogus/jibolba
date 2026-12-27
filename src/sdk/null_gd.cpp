// GD, which writes display lists. The stubs write nothing; the bytes that the game puts into a list by itself are there.
#include "null_call.h"
#include "game/gx.h"

NULL_FUNCTIONS_BEGIN
GDLObj** Gd__CurrentList()
{
    static GDLObj* list;
    return &list;
}
// This one is needed: the game goes on writing at `ptr`.
void GDInitGDLObj(void* to, void* start, int length)
{
    GDLObj* list = (GDLObj*)to;
    list->start = list->ptr = (char*)start;
    list->length = length;
    list->top = (char*)start + length;
}
void GDFlushCurrToMem() { NULL_CALL(); }
void GDPadCurr32() { NULL_CALL(); }
void GDOverflowed() { NULL_CALL(); }
void GDSetOverflowCallback(void (*callback)()) { NULL_CALL(callback); }

void GDSetVtxDescv(void* list) { NULL_CALL(list); }
void GDSetCurrentMtx(int positions, int t0, int t1, int t2, int t3, int t4, int t5, int t6, int t7) { NULL_CALL(positions, t0, t1, t2, t3, t4, t5, t6, t7); }
void GDSetCullMode(int mode) { NULL_CALL(mode); }
void GDSetGenMode(unsigned char texGens, unsigned char channels, unsigned char stages) { NULL_CALL(texGens, channels, stages); }

void GDSetTevColorCalc(int stage, int a, int b, int c, int d, int operation, int bias, int scale, unsigned char clamp, int to)
{
    NULL_CALL(stage, a, b, c, d, operation, bias, scale, clamp, to);
}
void GDSetTevAlphaCalcAndSwap(int stage, int a, int b, int c, int d, int operation, int bias, int scale, unsigned char clamp, int to, int rasSwap, int texSwap)
{
    NULL_CALL(stage, a, b, c, d, operation, bias, scale, clamp, to, rasSwap, texSwap);
}
void GDSetTevKonstantSel(int evenStage, int color0, int alpha0, int color1, int alpha1) { NULL_CALL(evenStage, color0, alpha0, color1, alpha1); }
void GDSetTevOrder(int evenStage, int coord0, int map0, int channel0, int coord1, int map1, int channel1)
{
    NULL_CALL(evenStage, coord0, map0, channel0, coord1, map1, channel1);
}

void GDSetTexCoordGen(int coord, int function, int source, unsigned char normalize, int postMatrix) { NULL_CALL(coord, function, source, normalize, postMatrix); }
void GDSetTexCoordScale2(int coord, unsigned short width, unsigned char biasS, unsigned char wrapS, unsigned short height, unsigned char biasT, unsigned char wrapT)
{
    NULL_CALL(coord, width, biasS, wrapS, height, biasT, wrapT);
}
void GDSetTexLookupMode(int map, int wrapS, int wrapT, int minFilter, int magFilter, float minLod, float maxLod, float lodBias, unsigned char biasClamp,
    unsigned char edgeLod, int anisotropy)
{
    NULL_CALL(map, wrapS, wrapT, minFilter, magFilter, minLod, maxLod, lodBias, biasClamp, edgeLod, anisotropy);
}
void GDSetTexImgAttr(int map, int width, int height, int format) { NULL_CALL(map, width, height, format); }
void GDSetTexImgPtr(int map, char* image) { NULL_CALL(map, image); }
void GDSetTexCached(int map, int tmemEven, int sizeEven, int tmemOdd, int sizeOdd) { NULL_CALL(map, tmemEven, sizeEven, tmemOdd, sizeOdd); }
void Gd__LoadTexture(int unit, const void* image, int width, int height, int format, int palette, int mipmaps, unsigned content)
{
    NULL_CALL(unit, image, width, height, format, palette, mipmaps, content);
}
void Gd__LoadPalette(int slot, const void* colors, int count, int format, unsigned content) { NULL_CALL(slot, colors, count, format, content); }
void GDSetTexTlut(int map, int tmem, int format) { NULL_CALL(map, tmem, format); }
void GDLoadTlut(char* palette, int tmem, int size) { NULL_CALL(palette, tmem, size); }
NULL_FUNCTIONS_END
