// GX, the graphics library: nothing is drawn. Stubs, but for the draw sync tokens and the size of a texture, whose results the game needs.
#include "null_call.h"
#include "game/gfx.h"
#include "game/gx.h"

// The video modes that the game chooses from, as the library has them.
#define SAMPLES { { 6, 6 }, { 6, 6 }, { 6, 6 }, { 6, 6 }, { 6, 6 }, { 6, 6 }, { 6, 6 }, { 6, 6 }, { 6, 6 }, { 6, 6 }, { 6, 6 }, { 6, 6 } }
#define FILTER { 8, 8, 10, 12, 10, 8, 8 }
extern "C" {
__attribute__((weak)) _GXRenderModeObj GXNtsc480IntDf = { 0, 640, 480, 480, 40, 0, 640, 480, 1, 0, 0, SAMPLES, FILTER };
__attribute__((weak)) _GXRenderModeObj GXPal528IntDf = { 4, 640, 528, 528, 40, 23, 640, 528, 1, 0, 0, SAMPLES, FILTER };
__attribute__((weak)) _GXRenderModeObj GXMpal480IntDf = { 8, 640, 480, 480, 40, 0, 640, 480, 1, 0, 0, SAMPLES, FILTER };
extern volatile GxPipe GXWGFifo[1];
__attribute__((weak)) volatile GxPipe GXWGFifo[1];      // what is written here is lost
}

NULL_FUNCTIONS_BEGIN
// The graphics chip reaches one token with each question for it.
static unsigned short sTokens[2];
void GXSetDrawSync(unsigned short token) { sTokens[0] = sTokens[1]; sTokens[1] = token; }
unsigned short GXReadDrawSync() { unsigned short token = sTokens[0]; sTokens[0] = sTokens[1]; return token; }
void GXSetDrawSyncCallback(void (*callback)(S16 token)) { NULL_CALL(callback); }

int GXGetTexBufferSize(unsigned short w, unsigned short h, int format, int, int)
{
    int bits = format == 0 || format == 8 || format == 14 ? 4 : format == 1 || format == 2 || format == 9 ? 8 : format == 6 ? 32 : 16;
    int tw = bits == 4 || bits == 8 ? 8 : 4, th = bits == 4 ? 8 : 4;
    return ((w + tw - 1) & ~(tw - 1)) * ((h + th - 1) & ~(th - 1)) * bits / 8;
}

// Start, FIFO and state of the chip: it is always idle and nothing is waiting.
void* GXInit(void* fifo, int size) { NULL_CALL(fifo, size); return 0; }
void GXFlush() { NULL_CALL(); }
void GXDrawDone() { NULL_CALL(); }
void GXPixModeSync() { NULL_CALL(); }
void GXAbortFrame() { NULL_CALL(); }
void GXGetFifoPtrs(void* fifo, void* read, void* write) { NULL_CALL(fifo, read, write); *(void**)read = *(void**)write = 0; }
void GXGetGPStatus(void* overHigh, void* underLow, void* readIdle, void* commandIdle, void* breakpoint)
{
    NULL_CALL(overHigh, underLow, readIdle, commandIdle, breakpoint);
    *(U8*)overHigh = *(U8*)underLow = *(U8*)breakpoint = 0;
    *(U8*)readIdle = *(U8*)commandIdle = 1;
}
void GXEnableBreakPt(char* at) { NULL_CALL(at); }
void GXDisableBreakPt() { NULL_CALL(); }
int GXGetOverflowCount() { NULL_CALL(); return 0; }
void GXResetOverflowCount() { NULL_CALL(); }
void GXSetGPMetric(int perf0, int perf1) { NULL_CALL(perf0, perf1); }
void GXReadXfRasMetric(void* xfWaitIn, void* xfWaitOut, void* rasBusy, void* clocks)
{
    NULL_CALL(xfWaitIn, xfWaitOut, rasBusy, clocks);
    *(U32*)xfWaitIn = *(U32*)xfWaitOut = *(U32*)rasBusy = *(U32*)clocks = 0;
}

// Vertices
void GXSetVtxDesc(int attr, int type) { NULL_CALL(attr, type); }
void GXClearVtxDesc() { NULL_CALL(); }
void GXSetVtxAttrFmt(int format, int attr, int count, int type, int frac) { NULL_CALL(format, attr, count, type, frac); }
void GXSetArray(int attr, void* data, unsigned char stride) { NULL_CALL(attr, data, stride); }
void Gx__SetArray(int attr, const void* data, unsigned size, int stride) { NULL_CALL(attr, data, size, stride); }
void Gx__SetModelArray(int attr, const void* data, unsigned size, int stride, unsigned content) { NULL_CALL(attr, data, size, stride, content); }
void Gx__CallModelList(const void* list, unsigned size, unsigned content) { NULL_CALL(list, size, content); }
const HostBatch* Gx__BindSkin(const Model*, float) { return 0; }
const HostBatch* Gx__BindBanks(const Model*, const void*) { return 0; }
GxReplacement Gx__CastSkin(const Model*, const float*, int, float, float, bool) { return {}; }
void Gx__BeginWorld(int, unsigned, const float*, const SceneNode*, unsigned) {}
void Gx__WorldGone() {}
void Gx__WaterGrid(const VertexBuffer*, int, int, const float*) {}
void Gx__Material(int, TexBind*, const char*, bool) {}
void Gx__PaintTextures(void (*)(int, const HostPicture*), const U8*) {}
GxReplacement Gx__PlaceModel(const Model*, const float*, float, bool) { return {}; }
void Gx__Clear(int left, int top, int width, int height, int color, int depth, unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
    NULL_CALL(left, top, width, height, color, depth, r, g, b, a);
}
void GXInvalidateVtxCache() { NULL_CALL(); }
void GXBegin(int primitive, int format, unsigned short count) { NULL_CALL(primitive, format, count); }
void GXEnd() { NULL_CALL(); }
void GXCallDisplayList(void* list, int size) { NULL_CALL(list, size); }
void GXPosition1x16(unsigned short i) { NULL_CALL(i); }
void GXNormal1x16(unsigned short i) { NULL_CALL(i); }
void GXColor1x16(unsigned short i) { NULL_CALL(i); }
void GXTexCoord1x16(unsigned short i) { NULL_CALL(i); }
void GXTexCoord1x8(unsigned char i) { NULL_CALL(i); }
void GXPosition3f32(float x, float y, float z) { NULL_CALL(x, y, z); }
void GXColor4u8(unsigned char r, unsigned char g, unsigned char b, unsigned char a) { NULL_CALL(r, g, b, a); }
void Gx__ForgetCopy(const void* image) { NULL_CALL(image); }
void Gx__SetNextMode(const _GXRenderModeObj* mode) { NULL_CALL(mode); }
void Gx__EndPicture() { NULL_CALL(); }
void Gx__PictureDrawn() { NULL_CALL(); }
void Gx__SolidDrawn(const float* view, const float* projection, const GxSceneFog* fog, int again) { NULL_CALL(view, projection, fog, again); }
void Gx__SceneDrawn(const float* view, const float* projection) { NULL_CALL(view, projection); }
int Gx__Anisotropy(int games) { NULL_CALL(games); return games; }
void GXSetLineWidth(int width, int texOffsets) { NULL_CALL(width, texOffsets); }
void GXSetCullMode(int mode) { NULL_CALL(mode); }

// Matrices and view
void GXLoadPosMtxImm(F32 (*m)[4], int id) { NULL_CALL(m, id); }
void GXLoadNrmMtxImm(F32 (*m)[4], int id) { NULL_CALL(m, id); }
void GXLoadTexMtxImm(F32 (*m)[4], int id, int type) { NULL_CALL(m, id, type); }
void GXSetProjection(float* m, int type) { NULL_CALL(m, type); }
void GXSetViewport(float left, float top, float width, float height, float nearZ, float farZ) { NULL_CALL(left, top, width, height, nearZ, farZ); }
void GXSetScissor(unsigned left, unsigned top, unsigned width, unsigned height) { NULL_CALL(left, top, width, height); }

// Light and colour channels. A GXLightObj is only handed on to GXLoadLightObjImm, so it stays as it is.
void GXInitLightAttn(void* light, float a0, float a1, float a2, float k0, float k1, float k2) { NULL_CALL(light, a0, a1, a2, k0, k1, k2); }
void GXInitLightDistAttn(void* light, float distance, float brightness, int function) { NULL_CALL(light, distance, brightness, function); }
void GXInitLightPos(void* light, float x, float y, float z) { NULL_CALL(light, x, y, z); }
void GXInitLightColor(void* light, Color color) { NULL_CALL(light, color); }
void GXLoadLightObjImm(void* light, unsigned id) { NULL_CALL(light, id); }
void GXSetChanAmbColor(int channel, Color color) { NULL_CALL(channel, color); }
void GXSetChanMatColor(int channel, Color color) { NULL_CALL(channel, color); }
void GXSetChanCtrl(int channel, int enable, int ambient, int material, int lights, int diffuse, int attenuation)
{
    NULL_CALL(channel, enable, ambient, material, lights, diffuse, attenuation);
}

// Textures and combiner
void GXInvalidateTexAll() { NULL_CALL(); }
void GXSetTexCoordScaleManually(int coord, int enable, int width, int height) { NULL_CALL(coord, enable, width, height); }
void GXSetTevOrder(int stage, int coord, int map, int channel) { NULL_CALL(stage, coord, map, channel); }
void GXSetTevColor(int id, Color color) { NULL_CALL(id, color); }
void GXSetTevKColor(int id, Color color) { NULL_CALL(id, color); }
void GXSetAlphaCompare(int compare0, unsigned char reference0, int operation, int compare1, unsigned char reference1)
{
    NULL_CALL(compare0, reference0, operation, compare1, reference1);
}

// Pixels
void GXSetFog(int type, float start, float end, float nearZ, float farZ, Color color) { NULL_CALL(type, start, end, nearZ, farZ, color); }
void GXSetBlendMode(int type, int source, int destination, int operation) { NULL_CALL(type, source, destination, operation); }
void GXSetColorUpdate(int on) { NULL_CALL(on); }
void GXSetZMode(int compare, int function, int update) { NULL_CALL(compare, function, update); }
void GXSetZCompLoc(int beforeTexture) { NULL_CALL(beforeTexture); }
void GXSetPixelFmt(int pixelFormat, int zFormat) { NULL_CALL(pixelFormat, zFormat); }

// Copies
void GXSetDispCopySrc(unsigned short left, unsigned short top, unsigned short width, unsigned short height) { NULL_CALL(left, top, width, height); }
void GXSetTexCopySrc(int left, int top, int width, int height) { NULL_CALL(left, top, width, height); }
void GXSetDispCopyDst(unsigned short width, unsigned short height) { NULL_CALL(width, height); }
void GXSetTexCopyDst(int width, int height, int format, int mipmap) { NULL_CALL(width, height, format, mipmap); }
void GXSetCopyClamp(int clamp) { NULL_CALL(clamp); }
unsigned GXSetDispCopyYScale(float scale) { NULL_CALL(scale); return 0; }       // the number of lines, which the game does not use
void GXSetCopyClear(Color color, unsigned z) { NULL_CALL(color, z); }
void GXSetCopyFilter(unsigned char antialias, void* samples, int filterLines, void* filter) { NULL_CALL(antialias, samples, filterLines, filter); }
void GXCopyDisp(char* to, int clear) { NULL_CALL(to, clear); }
void GXCopyTex(void* to, int clear) { NULL_CALL(to, clear); }
NULL_FUNCTIONS_END
