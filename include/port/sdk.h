// The functions of the console's libraries that game/functions.h and game/gx.h do not declare, for the host. Each is written once in
// src/sdk, with this header included, so that a difference is an error. The game's files keep their own declarations, which have to agree.
#ifndef PORT_SDK_H
#define PORT_SDK_H
#include "port/types.h"
#include "port/scene_fog.h"
#include "port/scenery.h"

struct DvdFileInfo;
struct PadState;
struct Model;
struct SceneNode;
struct VertexBuffer;
class TexBind;
struct _GXRenderModeObj;
extern "C" {
void ARInit(int* stack, int entries);
void CARDInit();
int CARDUnmount(int chan);
void DCInvalidateRange(void* start, unsigned size);
void DCStoreRange(void* start, unsigned size);
int DVDCancel(void* block);
int DVDCheckDisk();
int DVDClose(void* file);
int DVDConvertPathToEntrynum(const char* path);
int DVDGetCommandBlockStatus(void* block);
void DVDInit();
int DVDOpen(const char* path, void* file);
int DVDReadAsyncPrio(void* file, void* to, unsigned size, unsigned offset, void (*callback)(int result, DvdFileInfo* file), int priority);
void DVDSetAutoFatalMessaging(int on);
extern _GXRenderModeObj GXNtsc480IntDf, GXPal528IntDf, GXMpal480IntDf;
void GXDrawDone();
int GXGetTexBufferSize(unsigned short width, unsigned short height, int format, int mipmap, int maxLod);
void* GXInit(void* fifo, int size);
void GXInvalidateTexAll();
void GXLoadPosMtxImm(F32 (*m)[4], int id);
void GXLoadNrmMtxImm(F32 (*m)[4], int id);
void GXLoadTexMtxImm(F32 (*m)[4], int id, int type);
void OSCancelThread(void* thread);
int OSEnableInterrupts();
void* OSGetArenaHi();
void* OSGetArenaLo();
int OSGetResetButtonState();
void OSInit();
int OSReport(const char* format, ...);
void OSResetSystem(int reset, int resetCode, int forceMenu);
int OSResumeThread(void* thread);
void OSSetArenaLo(void* start);
int OSSuspendThread(void* thread);
void PADInit();
int PADRead(PadState* pads);
void PADReset(U32 mask);
unsigned VIGetTvFormat();
void VIInit();
void VISetNextFrameBuffer(void* buffer);
// GXSetArray with the length of the data in bytes, for SET_ARRAY.
void Gx__SetArray(int attr, const void* data, unsigned size, int stride);
// SET_ARRAY and GXCallDisplayList for models, whose data never change: a graphics library that can do so keeps them on the graphics card (docs/aurora.md). `content` is
// another number for each content, or 0. For the lists it also says which ones are drawn one after the other: those with the same number.
void Gx__SetModelArray(int attr, const void* data, unsigned size, int stride, unsigned content);
void Gx__CallModelList(const void* list, unsigned size, unsigned content);
// A curved version of a nearby skinned model. On success its three vertex
// arrays are bound and there is one list for each of the original batches.
struct HostBatch { const void* list; unsigned bytes; };
const HostBatch* Gx__BindSkin(const Model* model, float distance);
// Rounded mountain sides. A null entry still uses the model's own list.
const HostBatch* Gx__BindBanks(const Model* model, const void* colors);
// Position matrices in GX order, after pose interpolation and before loading the arrays.
// Records nearby shadows and any replacement attached to this skeleton.
GxReplacement Gx__CastSkin(const Model* model, const float* matrices, int count, float distance, float alpha, bool fog);
// A perspective view, and its rigid models after culling, for the optional scenery.
void Gx__BeginWorld(int level, unsigned frame, const float* camera, const SceneNode* tree, unsigned scene);
void Gx__WorldGone();
void Gx__WaterGrid(const VertexBuffer* vertices, int width, int height, const float* world);
// Clears a rectangle of the picture, like GXCopyDisp with its last argument, but without a copy: the colour, the depth or both.
void Gx__Clear(int left, int top, int width, int height, int color, int depth, unsigned char r, unsigned char g, unsigned char b, unsigned char a);
void GXEnd();
// The vertices behind GXBegin: indices and values that the console's program writes to the FIFO itself.
void GXPosition1x16(unsigned short index);
void GXNormal1x16(unsigned short index);
void GXColor1x16(unsigned short index);
void GXTexCoord1x16(unsigned short index);
void GXTexCoord1x8(unsigned char index);
void GXPosition3f32(float x, float y, float z);
void GXColor4u8(unsigned char r, unsigned char g, unsigned char b, unsigned char a);
// Pictures and palettes in a display list, with addresses of any width. `content` is another number for each content, never 0: equal numbers mean that the
// picture need not be read again. `palette` is a slot of Gd__LoadPalette, one for each texture unit.
void Gd__LoadTexture(int unit, const void* image, int width, int height, int format, int palette, int mipmaps, unsigned content);
void Gd__LoadPalette(int slot, const void* colors, int count, int format, unsigned content);
// The memory at `image` no longer holds what GXCopyTex put there.
void Gx__ForgetCopy(const void* image);
// Whether movies take their time. Without a decoder, or if the player wants none, each is over as soon as it begins.
int Bink__IsReady();
// graphics/texture_binds.cpp: the image of this texture was written over.
void TexBind__ImageChanged(int id);
// Before the first command of a picture: another picture for a texture, 0: its own again. The game goes on with the size of its own. RGBA of 8 bits, the top row
// first, each level behind the one before and half as wide and high. The structure and its pixels have to stay. `mask` has the alpha in all four channels, for
// textures whose alpha is a second image. Nothing finer than `firstLevel` is shown.
struct HostPicture { int width, height, levels; const void* pixels; const void* mask; float firstLevel; bool material; };
// A texture from the disc, or no longer one (name = 0). The host takes copies
// for its worker. Only the game thread can replace the picture in a live bind.
void Gx__Material(int id, TexBind* bind, const char* name, bool gauge = false);
void Gx__PaintTextures(void (*show)(int, const HostPicture*), const U8* used);
void TexBind__SetPicture(int id, const HostPicture* picture);
void TexBind__LevelChanged(int id);             // firstLevel of its picture is another one
// The dots of a texture with a palette of 256 colours and another one for the alpha, as RGBA of 8 bits from the top row on. 0: it is none of this size
int TexBind__ReadDots(int id, int width, int height, unsigned char* dots);
const char* TexBind__GetImage(int id, int width, int height, int format);       // the texture's own image, if it has this size and format (GX_TF_RGBA8), else 0
void EffectHandle__SetTexture(int id, int texture);     // graphics/screen_quads.cpp
// The mode for the pictures from the next one on. The structure is read when that one begins.
void Gx__SetNextMode(const _GXRenderModeObj* mode);
// The solid things of a view are drawn, and what is blended over them follows. again: more of them have come since the first call for this view.
// view and projection as for Gx__SceneDrawn.
void Gx__SolidDrawn(const float* view, const float* projection, const GxSceneFog* fog, int again);
void RenderState__GetFog(GxSceneFog* fog);      // graphics/render_states.cpp: the present one
// The scene of a view is complete; menus, texts and what else lies on the screen follow. view: left, top, width and height as shares of the screen; projection: the six
// numbers that GXSetProjection takes from a perspective matrix.
void Gx__SceneDrawn(const float* view, const float* projection);
// The anisotropy for a texture, given that of the game (GXAnisotropy). TexBind__CheckAnisotropy writes the lists of the textures
// again when the answer has changed.
int Gx__Anisotropy(int games);
void TexBind__CheckAnisotropy();        // graphics/texture_binds.cpp
// The game has drawn a picture to its end, and its retraces have passed.
void Gx__EndPicture();
// Nothing more is drawn for this picture, but its retraces have still to come. Not called where they come before the last command.
void Gx__PictureDrawn();
}
#endif
