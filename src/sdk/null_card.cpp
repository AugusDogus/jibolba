// CARD: both slots are empty.
#include "null_call.h"

enum { kNoCard = -3 };      // CARD_RESULT_NOCARD

NULL_FUNCTIONS_BEGIN
void CARDInit() { NULL_CALL(); }
int CARDProbe(int slot) { NULL_CALL(slot); return 0; }
int CARDProbeEx(int slot, int* size, int* sectorSize) { NULL_CALL(slot, size, sectorSize); return kNoCard; }
int CARDMount(int slot, char* work, int onRemoved) { NULL_CALL(slot, work, onRemoved); return kNoCard; }
int CARDUnmount(int slot) { NULL_CALL(slot); return kNoCard; }
int CARDCheck(int slot) { NULL_CALL(slot); return kNoCard; }
int CARDFormat(int slot) { NULL_CALL(slot); return kNoCard; }
int CARDGetMemSize(int slot, void* megabits) { NULL_CALL(slot, megabits); return kNoCard; }
int CARDFreeBlocks(int slot, int* bytes, int* files) { NULL_CALL(slot, bytes, files); return kNoCard; }
int CARDOpen(int slot, const char* name, void* file) { NULL_CALL(slot, name, file); return kNoCard; }
void CARDClose(void* file) { NULL_CALL(file); }
int CARDCreate(int slot, const char* name, unsigned size, void* file) { NULL_CALL(slot, name, size, file); return kNoCard; }
int CARDDelete(int slot, const char* name) { NULL_CALL(slot, name); return kNoCard; }
int CARDRead(void* file, void* to, int length, int offset) { NULL_CALL(file, to, length, offset); return kNoCard; }
int CARDWrite(void* file, void* from, int length, int offset) { NULL_CALL(file, from, length, offset); return kNoCard; }
int CARDGetStatus(int slot, int file, void* status) { NULL_CALL(slot, file, status); return kNoCard; }
int CARDSetStatus(int slot, int file, void* status) { NULL_CALL(slot, file, status); return kNoCard; }
NULL_FUNCTIONS_END
