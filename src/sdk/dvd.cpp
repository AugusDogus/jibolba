// The DVD library on a disc image. A read is done at once, its callback comes later (dvd_callbacks.h).
//
// When the image cannot be read any more, the drive is one without a disc: the game shows its message for that, and the reads it has asked for wait. The image
// is looked for twice a second, and when it is back the reads are done and the game goes on.
#include "game/functions.h"
#include "game/files.h"
#include "ar.h"
#include "disc_ahead.h"
#include "disc_image.h"
#include "dvd.h"
#include "host_waits.h"
#include "os_thread.h"
#include "vi.h"
#include <algorithm>
#include <chrono>
#include <functional>
#include <list>
#include <map>
#include <mutex>
#include <stdio.h>
#include <stdlib.h>

int gDiscReads;
long long gDiscBytes;
long long gDiscTime, gDiscPiecesTime;
DiscStream gDiscStream;

namespace {
struct DiscFile { std::string name; U32 offset, size; bool directory; U32 ahead; };     // ahead: up to here it was read by disc_ahead
std::unique_ptr<DiscImage> sDisc;
std::mutex sDiscLock;                   // sound and movies may read on threads of their own
std::map<std::string, int> sEntries;    // by path, in lower case, with /
std::vector<DiscFile> sFiles;           // in the order of the disc's table
std::string sPath;                      // of the image
std::vector<U8> sHead;                  // its first bytes, to know it again

enum { kReady = 0, kNoDisc = 4 };       // DVD_STATE_END, DVD_STATE_NO_DISK
int sDriveStatus = kReady;
struct { U32 offset, size; } sLost;     // what could not be read: the disc is back when it can be
struct WaitingRead { const void* file; std::function<bool()> read; std::function<void()> cancel; };
std::list<WaitingRead> sWaitingReads;
int sQuestions;                         // for the state of a drive without a disc, since the last retrace

U32 Big(const U8* p) { return (U32)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
bool ReadDisc(void* to, U32 offset, U32 size)
{
    std::lock_guard<std::mutex> lock(sDiscLock);
    return sDisc && sDisc->Read(to, offset, size);
}
std::string Lower(std::string s)
{
    for (char& c : s) c = c == '\\' ? '/' : c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
    return s;
}

// The table of files: 12 bytes for each entry, then the names. A directory has the number of the entry behind its last one.
bool ReadTable(const std::vector<U8>& table, std::vector<DiscFile>* filesOut, std::map<std::string, int>* entriesOut)
{
    if (table.size() < 12) return false;
    U32 count = Big(&table[8]);
    if (!count || count > table.size() / 12) return false;
    std::vector<DiscFile> files(count);
    std::map<std::string, int> entries;
    struct Directory { U32 end; size_t length; };
    std::vector<Directory> open;
    std::string path;
    files[0].directory = true;
    for (U32 i = 1; i < count; i++) {
        while (!open.empty() && open.back().end <= i) { path.resize(open.back().length); open.pop_back(); }
        const U8* e = &table[i * 12];
        size_t name = count * 12 + (Big(e) & 0xFFFFFF);
        size_t end = name;
        while (end < table.size() && table[end]) end++;
        if (end >= table.size()) return false;
        DiscFile& file = files[i];
        file.name.assign((const char*)&table[name], end - name);
        file.offset = Big(e + 4);
        file.size = Big(e + 8);
        file.directory = e[0] != 0;
        if (file.directory) {
            if (file.size <= i || file.size > count) return false;
            open.push_back({ file.size, path.size() });
            path += Lower(file.name) + "/";
        } else {
            entries[path + Lower(file.name)] = i;
        }
    }
    filesOut->swap(files);
    entriesOut->swap(entries);
    return true;
}

// The name of a disc for the player, from its head.
std::string TitleOf(const U8* head)
{
    std::string id, title;
    for (int i = 0; i < 6; i++) id += head[i] > ' ' && head[i] < 0x7F ? (char)head[i] : '?';
    for (int i = 0x20; i < 0x60 && head[i]; i++) title += head[i] >= ' ' && head[i] < 0x7F ? (char)head[i] : '?';
    return title.empty() ? id : title + ", " + id;
}

// The port's part of a command block, in the 0x2C bytes that belong to the library.
struct BlockState { S32 entry; S32 state; S32 transferred; bool closed; };
static_assert(sizeof(BlockState) <= sizeof(DvdCommandBlock::unk_00));
BlockState& StateOf(void* block) { return *(BlockState*)((DvdCommandBlock*)block)->unk_00; }

const int kFatalError = -1;     // DVD_RESULT_FATAL_ERROR
const int kCanceled = -3;       // DVD_RESULT_CANCELED
const int kCallbackWaits = 2;

enum { kHeadSize = 0x440 };             // up to the table's place and size

// The bytes of the disc in this file, or 0 and what is wrong with it as a sentence for the player.
std::unique_ptr<DiscImage> OpenImage(const std::string& p, bool* packed, std::string* problem)
{
    std::unique_ptr<DiscImage> image = gOpenFile(p);
    U8 head[kHeadSize];
    if (!image || !image->Read(head, 0, 1)) { *problem = "The disc image " + p + " is not there or cannot be read."; return 0; }
    auto isDisc = [&] { return image->Read(head, 0, sizeof(head)) && Big(head + 0x1C) == 0xC2339F3D; };
    *packed = false;
    if (isDisc()) return image;
    std::string reason;
    if (gUnpackImage) image = gUnpackImage(std::move(image), &reason);
    *packed = true;
    if (gUnpackImage && image && isDisc()) return image;
    if (!reason.empty() && sDriveStatus == kReady) fprintf(stderr, "%s: %s\n", p.c_str(), reason.c_str());
    *problem = p + " is not a GameCube disc image, or it is damaged." + (gUnpackImage ? "" :
        " Files of the kinds .rvz, .ciso and .gcz have to be converted to .iso first, for example with Dolphin.");
    return 0;
}

// At each retrace. A drive that was away needs the image opened again.
void LookForDisc()
{
    enum { kRetracesBetween = 30 };
    sQuestions = 0;
    if (sDriveStatus == kReady || gRetraces % kRetracesBetween) return;
    std::vector<U8> lost(sLost.size);
    if (!ReadDisc(lost.data(), sLost.offset, sLost.size)) {
        std::string problem;
        bool packed;
        std::vector<U8> head(sHead.size());
        std::unique_ptr<DiscImage> image = OpenImage(sPath, &packed, &problem);
        if (!image || !image->Read(head.data(), 0, head.size()) || head != sHead || !image->Read(lost.data(), sLost.offset, sLost.size)) return;
        std::lock_guard<std::mutex> lock(sDiscLock);
        sDisc.swap(image);
    }
    fprintf(stderr, "The disc image can be read again.\n");
    sDriveStatus = kReady;
    while (!sWaitingReads.empty() && sWaitingReads.front().read()) sWaitingReads.pop_front();
}

void CancelWaitingReads(const void* file)
{
    for (auto at = sWaitingReads.begin(); at != sWaitingReads.end();) {
        if (at->file != file) { ++at; continue; }
        std::function<void()> cancel = std::move(at->cancel);
        sWaitingReads.erase(at);
        cancel();
        at = sWaitingReads.begin();     // the callback may have changed the list
    }
}

// Music, voices and movies are read piece by piece while they play.
void ReadAhead(DiscFile& file, U32 end)
{
    enum { kAhead = 512 << 10 };
    if (end < file.ahead && file.ahead - end <= kAhead) {
        if (file.ahead - end > kAhead / 2 || file.ahead == file.size) return;
    }
    else file.ahead = end;              // the first piece, or from somewhere else
    const U32 size = std::min<U32>(kAhead, file.size - file.ahead);
    disc_ahead::Want({ (long long)file.offset + file.ahead, size });
    file.ahead += size;
}

// A level has 13 MB: with the real clock retraces, sound and other threads have to come in between.
int ReadInPieces(int entry, unsigned offset, char* to, unsigned size)
{
    const unsigned kPiece = 512 << 10;
    unsigned done = 0;
    for (;;) {
        unsigned count = size - done < kPiece ? size - done : kPiece;
        int got = Disc__ReadFile(entry, offset + done, to + done, count);
        if (got < 0) return got;
        done += got;
        if (done == size || (unsigned)got < count) return done;
        Threads__Poll();
    }
}
}

std::string Disc__TryOpen(const char* path)
{
    const std::string p = path;
    std::string bad;
    bool packed;
    std::unique_ptr<DiscImage> image = OpenImage(p, &packed, &bad);
    if (!image) return bad;
    std::vector<U8> start(kHeadSize);
    const U8* head = start.data();
    if (!image->Read(start.data(), 0, start.size())) return "The disc image " + p + " cannot be read.";
    if (memcmp(head, "G2FE78", 6)) {
        bool region = !memcmp(head, "G2F", 3);
        return p + (region ? " is this game for another part of the world (" : " is another disc (") + TitleOf(head) + ").";
    }
    if (head[6] || head[7]) return p + " is another edition of the game (disc " + std::to_string(head[6] + 1) + ", revision " + std::to_string(head[7]) + "), which this app does not know.";

    const std::string cut = p + " is not complete. Copy it again.";
    std::vector<U8> table;
    std::vector<DiscFile> files;
    std::map<std::string, int> entries;
    U32 size = Big(head + 0x428);
    if (size <= 1 << 24) table.resize(size);
    if (!image->Read(table.data(), Big(head + 0x424), table.size()) || !ReadTable(table, &files, &entries)) return cut;
    // A copy that was cut short has the program and the table, which lie in front, but not all levels. The size of a packed image is only what it says of itself.
    long long end = 0;
    for (const DiscFile& file : files) if (!file.directory && (long long)file.offset + file.size > end) end = (long long)file.offset + file.size;
    U8 last;
    if (image->Size() < end || (packed && end && !image->Read(&last, end - 1, 1))) return cut;

    {
        std::lock_guard<std::mutex> lock(sDiscLock);
        sDisc.swap(image);
    }
    const std::string problem = Program__TakeFiles();
    if (!problem.empty()) {
        std::lock_guard<std::mutex> lock(sDiscLock);
        sDisc.swap(image);
        return p + problem;
    }
    sFiles.swap(files);
    sEntries.swap(entries);
    sPath = p;
    sHead.swap(start);
    sDriveStatus = kReady;
    return "";
}

void Disc__Open(const char* path)
{
    std::string problem = Disc__TryOpen(path);
    if (problem.empty()) return;
    fprintf(stderr, "%s\n", problem.c_str());
    exit(1);
}

void Disc__HideMovies()
{
    std::erase_if(sEntries, [](const auto& entry) { return entry.first.ends_with(".bik"); });
}
const std::string& Disc__Path() { return sPath; }
const std::vector<std::string>& Disc__Names()
{
    static std::vector<std::string> names;
    if (names.empty()) for (const auto& entry : sEntries) names.push_back(entry.first);
    return names;
}

int Disc__ReadFile(int entry, unsigned offset, void* to, unsigned size)
{
    if (entry <= 0 || (size_t)entry >= sFiles.size() || sFiles[entry].directory) return kFatalError;
    DiscFile& file = sFiles[entry];
    unsigned rest = offset < file.size ? file.size - offset : 0;
    if (size > rest) size = rest;
    const auto from = std::chrono::steady_clock::now();
    const bool good = ReadDisc(to, file.offset + offset, size);
    const long long took = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - from).count();
    enum { kStream = 256 << 10, kPieceOfLevel = 512 << 10, kLevel = 4 << 20 };
    gDiscTime += took;
    host_waits::gTime[host_waits::kDisc] += took;
    if (size < kPieceOfLevel) gDiscPiecesTime += took;
    if (good) {
        if (size < kStream && size < rest) ReadAhead(file, offset + size);
        else if (offset + size == file.size && file.size > kLevel) disc_ahead::Again();
        return size;
    }
    if (sDriveStatus == kReady) {
        fprintf(stderr, "The disc image cannot be read (file %s, %u bytes from %u). It is damaged or was changed, or its drive is gone. The game waits until it can be read again.\n",
            file.name.c_str(), size, offset);
        sLost = { file.offset + offset, size };
        sDriveStatus = kNoDisc;
    }
    return kFatalError;
}

void Disc__StartReadingAhead()
{
    // The cutscenes and the first pieces of the voices: 25 and 80 MB. The game reads them at once when it needs them, in one retrace.
    enum { kOfVoice = 256 << 10 };
    std::vector<disc_ahead::Part> early;
    for (const auto& [name, entry] : sEntries) {
        const DiscFile& file = sFiles[entry];
        if (name.ends_with(".cut")) early.push_back({ file.offset, file.size });
        else if (name.ends_with(".dsp")) early.push_back({ file.offset, std::min<U32>(file.size, kOfVoice) });
    }
    std::sort(early.begin(), early.end(), [](const auto& a, const auto& b) { return a.offset < b.offset; });
    disc_ahead::Start([] {
        std::string problem;
        bool packed;
        return OpenImage(sPath, &packed, &problem);
    }, std::move(early));
}

bool Disc__IsGone() { return sDriveStatus != kReady; }

std::vector<char> Disc__Read(const std::string& name)
{
    auto it = sEntries.find(Lower(name));
    if (it == sEntries.end()) return {};
    std::vector<char> data(sFiles[it->second].size);
    if (Disc__ReadFile(it->second, 0, data.data(), data.size()) < 0) data.clear();
    return data;
}

// The head of main.dol: 18 places in the file, 18 addresses, 18 sizes.
std::vector<unsigned char> Disc__ReadProgram(unsigned address, unsigned size)
{
    U8 place[4], head[18 * 3 * 4];
    if (!ReadDisc(place, 0x420, 4) || !ReadDisc(head, Big(place), sizeof(head))) return {};
    for (int i = 0; i < 18; i++) {
        U32 start = Big(head + 72 + i * 4), length = Big(head + 144 + i * 4);
        if (address < start || address - start > length || size > length - (address - start)) continue;
        std::vector<unsigned char> data(size);
        if (!ReadDisc(data.data(), Big(place) + Big(head + i * 4) + (address - start), size)) return {};
        return data;
    }
    return {};
}

const char* Disc__NameOf(const void* file)
{
    int entry = file ? StateOf((void*)file).entry : 0;
    return entry > 0 && (size_t)entry < sFiles.size() ? sFiles[entry].name.c_str() : "?";
}

extern "C" {
void DVDInit()
{
    static bool done;
    if (!done) {
        Retrace__On(kRetraceDisc, LookForDisc);
        Retrace__On(kRetraceDisc, Callbacks__RunAll);
    }
    done = true;
}
void DVDSetAutoFatalMessaging(int) {}
int DVDCheckDisk() { return 1; }            // the right disc is always in the drive

int DVDConvertPathToEntrynum(const char* path)
{
    std::string p = Lower(path);
    size_t start = p.find_first_not_of('/');
    auto it = sEntries.find(start == std::string::npos ? "" : p.substr(start));
    return it == sEntries.end() ? -1 : it->second;
}

int DVDFastOpen(int entry, void* to)
{
    if (entry <= 0 || (size_t)entry >= sFiles.size() || sFiles[entry].directory) return 0;
    DvdFileInfo* info = (DvdFileInfo*)to;
    StateOf(info) = BlockState();
    StateOf(info).entry = entry;
    info->start = sFiles[entry].offset;
    info->length = sFiles[entry].size;
    info->callback = 0;
    DiscLog__Write("open", sFiles[entry].name.c_str(), 0, info->length, entry);
    return 1;
}

int DVDOpen(const char* path, void* file) { return DVDFastOpen(DVDConvertPathToEntrynum(path), file); }

// The end of an AxStream waits for its transfer to the auxiliary memory without calling anything (while (buffers[i].uploading) {}), so nothing would
// ever end it. It closes the file first: that is the moment to finish the transfer. Its callback then asks for the next part of the closed file,
// whose buffer is about to be freed; a closed file reads nothing.
int DVDClose(void* file)
{
    CancelWaitingReads(file);
    StateOf(file).closed = true;
    Aram__Finish(((DvdFileInfo*)file)->block.userData);
    return 1;
}

int DVDReadAsyncPrio(void* file, void* to, unsigned size, unsigned offset, void (*callback)(int, DvdFileInfo*), int)
{
    DvdFileInfo* info = (DvdFileInfo*)file;
    if (StateOf(file).closed) return 0;
    auto end = [=](int result) { if (callback) callback(result, info); };
    // false: the disc is not there
    auto read = [=] {
        BlockState& state = StateOf(file);
        int got = Disc__IsGone() ? kFatalError : ReadInPieces(state.entry, offset, (char*)to, size);
        const bool wait = got < 0 && Disc__IsGone();
        state.state = wait ? kNoDisc : got < 0 ? kFatalError : 0;
        state.transferred = got < 0 ? 0 : got;
        if (wait) return false;
        DiscLog__Write("read", Disc__NameOf(file), offset, size, got);
        gDiscReads++;
        if (got > 0) gDiscBytes += got;
        if (callback) Callbacks__Add(CallbackSource::kDisc, file, got, kCallbackWaits, end);
        return true;
    };
    if (!read()) sWaitingReads.push_back({ file, read, [=] { InterruptScope scope; end(kCanceled); } });
    return 1;
}

int DVDCancel(void* block)
{
    DiscLog__Write("cancel", Disc__NameOf(block), 0, 0, 0);
    Callbacks__Cancel(block, kCanceled);
    CancelWaitingReads(block);
    return 0;
}

int DVDGetCommandBlockStatus(void* block)
{
    WaitingCall call;
    return StateOf(block).state;
}

int DVDGetDriveStatus()
{
    WaitingCall call;
    Threads__Poll();
    // The game waits for a read by asking again and again. In the counted clock no retrace would ever come in between, and the disc could not come back.
    enum { kMostQuestions = 100 };
    if (sDriveStatus != kReady && !InterruptScope::IsActive() && ++sQuestions > kMostQuestions) gWaitForRetrace();
    return sDriveStatus;
}

int DVDGetTransferredSize(void* file) { return StateOf(file).transferred; }

// ---- The audio stream ----
int DVDPrepareStreamAsync(DvdFileInfo* file, unsigned length, unsigned offset, void (*callback)(int, DvdFileInfo*))
{
    DiscLog__Write("stream", Disc__NameOf(file), offset, length, 0);
    if (!length) length = offset < file->length ? file->length - offset : 0;
    DiscStream stream = { gDiscStream.serial + 1, StateOf(file).entry, offset, length, true, false, false };
    gDiscStream = stream;
    if (callback) Callbacks__Add(CallbackSource::kDisc, file, 0, kCallbackWaits, [=](int result) { callback(result, file); });
    return 1;
}

static void AddBlockCallback(DvdCommandBlock* block, int result, void (*callback)(int, DvdCommandBlock*))
{
    if (callback) Callbacks__Add(CallbackSource::kDisc, block, result, kCallbackWaits, [=](int r) { callback(r, block); });
}

void DVDCancelStreamAsync(DvdCommandBlock* block, void* callback)
{
    DiscLog__Write("stream_cancel", Disc__NameOf(block), 0, 0, 0);
    gDiscStream.prepared = false;
    AddBlockCallback(block, 0, (void (*)(int, DvdCommandBlock*))callback);
}

void DVDStopStreamAtEndAsync(DvdCommandBlock* block, void* callback)
{
    DiscLog__Write("stream_end", Disc__NameOf(block), 0, 0, 0);
    gDiscStream.stopAtEnd = true;
    AddBlockCallback(block, 0, (void (*)(int, DvdCommandBlock*))callback);
}

// 1 while the stream plays, 0 when it has ended.
int DVDGetStreamErrorStatusAsync(DvdCommandBlock* block, void (*callback)(int, DvdCommandBlock*))
{
    AddBlockCallback(block, gDiscStream.prepared && !gDiscStream.finished, callback);
    return 1;
}
}
