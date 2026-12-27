// The DVD library on a disc image. A read is done at once, its callback comes later.
#include "game/functions.h"
#include "game/files.h"
#include "dvd.h"
#include <map>
#include <stdio.h>
#include <stdlib.h>

static FILE* sDisc;
struct DiscFile { U32 offset, size; };
static std::map<std::string, int> sEntries;
static DiscFile sFiles[8192];
static U32 Big(const U8* p) { return p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static bool ReadDisc(void* to, U32 offset, U32 size) { return !fseek(sDisc, offset, SEEK_SET) && fread(to, 1, size, sDisc) == size; }
static std::string Lower(std::string s) { for (size_t i = 0; i < s.size(); i++) s[i] = s[i] == '\\' ? '/' : tolower(s[i]); return s; }
void Disc__Open(const char* path)
{
    sDisc = fopen(path, "rb");
    U8 head[8];
    if (!sDisc || !ReadDisc(head, 0x424, 8)) { fprintf(stderr, "The disc image %s cannot be read. Give the path of your own image of the game (.iso, USA, G2FE78).\n", path); exit(1); }
    U32 size = Big(head + 4);
    U8* table = (U8*)malloc(size);
    ReadDisc(table, Big(head), size);
    int count = Big(table + 8);
    const char* names = (const char*)table + count * 12;
    std::map<int, std::string> open;        // directories by the entry behind their last one
    std::string path_;
    struct Dir { int end; size_t length; } stack[32];
    int depth = 0;
    for (int i = 1; i < count; i++) {
        while (depth && stack[depth - 1].end <= i) { path_.resize(stack[--depth].length); }
        const U8* e = table + i * 12;
        std::string name = names + (Big(e) & 0xFFFFFF);
        if (e[0]) {
            Dir dir = { (int)Big(e + 8), path_.size() };
            stack[depth++] = dir;
            path_ += Lower(name) + "/";
        } else {
            sFiles[i].offset = Big(e + 4);
            sFiles[i].size = Big(e + 8);
            sEntries[path_ + Lower(name)] = i;
        }
    }
    free(table);
}
const std::vector<std::string>& Disc__Names()
{
    static std::vector<std::string> names;
    if (names.empty()) for (std::map<std::string, int>::iterator it = sEntries.begin(); it != sEntries.end(); ++it) names.push_back(it->first);
    return names;
}
std::vector<char> Disc__Read(const std::string& name)
{
    const DiscFile& f = sFiles[sEntries[name]];
    std::vector<char> data(f.size);
    ReadDisc(data.data(), f.offset, f.size);
    return data;
}
int gDiscReads;
long long gDiscBytes;
extern "C" {
int DVDConvertPathToEntrynum(const char* path)
{
    std::string p = Lower(path);
    size_t i = 0;
    while (p[i] == '/') i++;
    std::map<std::string, int>::iterator it = sEntries.find(p.substr(i));
    return it == sEntries.end() ? -1 : it->second;
}
int DVDFastOpen(int entry, void* to)
{
    DvdFileInfo* info = (DvdFileInfo*)to;
    info->start = sFiles[entry].offset;
    info->length = sFiles[entry].size;
    return 1;
}
int DVDOpen(const char* path, void* info) { int e = DVDConvertPathToEntrynum(path); return e != -1 && DVDFastOpen(e, info); }
int DVDClose(void*) { return 1; }
// The data is there at once, but the callback comes with a later question of the game for the state of the drive or for the time.
struct Pending { void (*callback)(int, DvdFileInfo*); int result; DvdFileInfo* info; };
static Pending sPending[64];
static int sPendingCount;
}
void Dvd__RunCallbacks()
{
    static int running;
    if (running || !sPendingCount) return;
    running = 1;
    Pending p = sPending[0];
    sPendingCount--;
    memmove(sPending, sPending + 1, sPendingCount * sizeof(Pending));
    p.callback(p.result, p.info);
    running = 0;
}
extern "C" {
int DVDReadAsyncPrio(void* file, void* buffer, unsigned size, unsigned offset, void (*callback)(int, DvdFileInfo*), int)
{
    DvdFileInfo* info = (DvdFileInfo*)file;
    gDiscReads++;
    gDiscBytes += size;
    fseek(sDisc, info->start + offset, SEEK_SET);
    size_t got = fread(buffer, 1, size, sDisc);
    Pending p = { callback, got == size ? (int)size : -1, info };
    sPending[sPendingCount++] = p;
    return 1;
}
int DVDGetCommandBlockStatus(void*) { Dvd__RunCallbacks(); return 0; }
int DVDGetDriveStatus() { Dvd__RunCallbacks(); return 0; }
}
