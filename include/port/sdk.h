// The functions of the console's libraries that game/functions.h and game/gx.h do not declare, for the PC. Each is written once in the port's
// src/sdk, with this header included, so that a difference is an error. The game's files keep their own declarations, which have to agree.
#ifndef PORT_SDK_H
#define PORT_SDK_H
#include "port/types.h"

struct DvdFileInfo;
struct PadState;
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
void GXEnd();
}
#endif
