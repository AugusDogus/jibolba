// What dvd.cpp does not have of DVD, and the auxiliary memory: no stream can be prepared, and the memory keeps nothing.
#include "null_call.h"
#include "game/files.h"
#include "game/sound.h"

NULL_FUNCTIONS_BEGIN
void DVDInit() { NULL_CALL(); }
void DVDSetAutoFatalMessaging(int on) { NULL_CALL(on); }
int DVDCheckDisk() { NULL_CALL(); return 0; }
int DVDCancel(void* block) { NULL_CALL(block); return 0; }
int DVDGetTransferredSize(void* file) { NULL_CALL(file); return 0; }
int DVDPrepareStreamAsync(DvdFileInfo* file, unsigned length, unsigned offset, void (*callback)(int result, DvdFileInfo* file)) { NULL_CALL(file, length, offset, callback); return 0; }
void DVDCancelStreamAsync(DvdCommandBlock* block, void* callback) { NULL_CALL(block, callback); }
void DVDStopStreamAtEndAsync(DvdCommandBlock* block, void* callback) { NULL_CALL(block, callback); }
int DVDGetStreamErrorStatusAsync(DvdCommandBlock* block, void (*callback)(int result, DvdCommandBlock* block)) { NULL_CALL(block, callback); return 0; }

void ARInit(int* stack, int entries) { NULL_CALL(stack, entries); }
int ARGetSize() { NULL_CALL(); return 0; }
void ARStartDMA(int type, void* ram, int aram, int length) { NULL_CALL(type, ram, aram, length); }
int ARGetDMAStatus() { NULL_CALL(); return 0; }
void ARQInit() { NULL_CALL(); }
void ARQPostRequest(AramRequest* request, void* owner, int type, int priority, void* source, int dest, int length, void (*callback)(AramRequest* request))
{
    NULL_CALL(request, owner, type, priority, source, dest, length, callback);
}
NULL_FUNCTIONS_END
