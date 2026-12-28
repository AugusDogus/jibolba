// Tests of the disc drive and the auxiliary memory.
//   disc_run IMAGE                     table of files, reads, callbacks, transfers, built-in files, damaged images
//   disc_run IMAGE --level LEVEL FILE [ARAM]
//                                      loads a level as level_run does, and writes the operations of both in the form of files.tsv of the reference;
//                                      ARAM is an image of the reference (loaded_LEVEL.aram) to compare the sounds of the level with
#include "game/functions.h"
#include "game/data/built_in_files.h"
#include "game/engine.h"
#include "game/files.h"
#include "game/game_mgr.h"
#include "game/level.h"
#include "game/sound.h"
#include "game/world.h"
#include "sdk/ar.h"
#include "sdk/dvd.h"
#include "sdk/vi.h"
#include "removable_image.h"
#include <filesystem>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <unistd.h>
#include <vector>

extern "C" S32 gSkipTitle;

namespace {
int sBad;
void Check(bool good, const char* what)
{
    if (good) return;
    sBad++;
    printf("BAD  %s\n", what);
}
#define CHECK(condition) Check(condition, #condition)

struct Heard { int calls, result; DvdFileInfo* file; };
Heard sHeard;
extern "C" void OnRead(int result, DvdFileInfo* file) { sHeard.calls++; sHeard.result = result; sHeard.file = file; }
int sOrder[8], sOrders;
extern "C" void OnReadThenAsk(int, DvdFileInfo*) { sOrder[sOrders++] = 1; DVDGetDriveStatus(); DVDGetDriveStatus(); sOrder[sOrders++] = 2; }
int sTransfers;
extern "C" void OnTransfer(AramRequest*) { sTransfers++; }
int sBlockResult = -9;
extern "C" void OnBlock(int result, DvdCommandBlock*) { sBlockResult = result; }

void TestDrive()
{
    DvdFileInfo file;
    static char data[0x8000];
    const std::string& first = Disc__Names()[0];
    std::vector<char> whole = Disc__Read("data_gcn/dbus/preload.dbu");
    int entry = DVDConvertPathToEntrynum("DATA_GCN/DBUS/Preload.dbu");
    CHECK(entry > 0);
    CHECK(DVDConvertPathToEntrynum("/data_gcn\\dbus\\PRELOAD.DBU") == entry);
    CHECK(DVDConvertPathToEntrynum("data_gcn/dbus") == -1 && DVDConvertPathToEntrynum("") == -1 && DVDConvertPathToEntrynum("no such file") == -1);
    CHECK(DVDConvertPathToEntrynum(first.c_str()) > 0);
    CHECK(!DVDFastOpen(-1, &file) && !DVDFastOpen(0, &file) && !DVDFastOpen(1 << 20, &file) && !DVDOpen("no such file", &file));
    CHECK(DVDFastOpen(entry, &file) && file.length == whole.size() && whole.size() > sizeof(data));

    // The data is there at once. The callback comes with the second question, and not a call earlier.
    CHECK(DVDReadAsyncPrio(&file, data, 0x4000, 0x20, OnRead, 2) == 1);
    CHECK(!memcmp(data, &whole[0x20], 0x4000));
    CHECK(DVDGetTransferredSize(&file) == 0x4000);
    CHECK(DVDGetDriveStatus() == 0 && sHeard.calls == 0);
    CHECK(DVDGetCommandBlockStatus(&file) == 0 && sHeard.calls == 1 && sHeard.result == 0x4000 && sHeard.file == &file);

    // At the end of the file only what is left is read.
    DVDReadAsyncPrio(&file, data, 0x40, file.length - 0x10, OnRead, 2);
    Callbacks__RunAll();
    CHECK(sHeard.calls == 2 && sHeard.result == 0x10);
    DVDReadAsyncPrio(&file, data, 0x40, file.length + 0x40, OnRead, 2);
    Callbacks__RunAll();
    CHECK(sHeard.calls == 3 && sHeard.result == 0);

    // Canceling calls the callback at once, and only that of this file.
    DvdFileInfo other;
    CHECK(DVDFastOpen(entry, &other));
    DVDReadAsyncPrio(&file, data, 0x20, 0, OnRead, 2);
    DVDReadAsyncPrio(&other, data, 0x20, 0, OnRead, 2);
    DVDCancel(&file);
    CHECK(sHeard.calls == 4 && sHeard.result == -3 && sHeard.file == &file);
    Callbacks__RunAll();
    CHECK(sHeard.calls == 5 && sHeard.result == 0x20 && sHeard.file == &other);

    // No callback comes within another one, or within an interrupt.
    DVDReadAsyncPrio(&file, data, 0x20, 0, OnReadThenAsk, 2);
    DVDReadAsyncPrio(&file, data, 0x20, 0, OnReadThenAsk, 2);
    { InterruptScope scope; for (int i = 0; i < 4; i++) DVDGetDriveStatus(); Callbacks__RunAll(); }
    CHECK(sOrders == 0);
    DVDGetDriveStatus();
    CHECK(sOrders == 4 && sOrder[0] == 1 && sOrder[1] == 2 && sOrder[2] == 1 && sOrder[3] == 2);

    // A closed file reads nothing.
    CHECK(DVDClose(&other) == 1 && DVDReadAsyncPrio(&other, data, 0x20, 0, OnRead, 2) == 0);

    // The audio stream: 1 until the decoder says that the end was played.
    DvdCommandBlock block;
    memset(&block, 0, sizeof(block));
    CHECK(DVDPrepareStreamAsync(&file, 0, 0x40, OnRead) == 1);
    CHECK(gDiscStream.prepared && gDiscStream.entry == entry && gDiscStream.offset == 0x40 && gDiscStream.length == file.length - 0x40 && !gDiscStream.stopAtEnd);
    DVDStopStreamAtEndAsync(&file.block, 0);
    CHECK(gDiscStream.stopAtEnd);
    DVDGetStreamErrorStatusAsync(&block, OnBlock);
    Callbacks__RunAll();
    CHECK(sHeard.calls == 6 && sHeard.result == 0 && sBlockResult == 1);
    gDiscStream.finished = true;
    DVDGetStreamErrorStatusAsync(&block, OnBlock);
    Callbacks__RunAll();
    CHECK(sBlockResult == 0);
    DVDCancelStreamAsync(&file.block, 0);
    CHECK(!gDiscStream.prepared);
}

void Retraces(int count) { while (count--) Retrace__Run(); }

void TestGone(const char* path)
{
    enum { kLook = 30, kEmptyDrive = 4 };       // retraces until the image is looked for; DVD_STATE_NO_DISK
    std::unique_ptr<DiscImage> (*open)(const std::string&) = gOpenFile;
    RemovableImage__Use();
    CHECK(Disc__TryOpen(path).empty());
    DVDInit();
    DvdFileInfo file, other;
    static char data[0x4000], good[0x4000];
    const int entry = DVDConvertPathToEntrynum("data_gcn/dbus/preload.dbu");
    DVDFastOpen(entry, &file);
    DVDFastOpen(entry, &other);
    CHECK(Disc__ReadFile(entry, 0x20, good, sizeof(good)) == sizeof(good));
    for (bool opensAgain : { false, true }) {
        const int calls = sHeard.calls;
        memset(data, 0, sizeof(data));
        // Whoever hears of it first, the drive says so: the music and the movies read with Disc__ReadFile.
        RemovableImage::sGone = true;
        CHECK(!Disc__IsGone() && Disc__ReadFile(entry, 0, data, 0x20) == -1 && Disc__IsGone() && DVDGetDriveStatus() == kEmptyDrive);
        // A read of the game has no result then. It waits, and neither questions nor retraces end it.
        CHECK(DVDReadAsyncPrio(&file, data, sizeof(data), 0x20, OnRead, 2) == 1);
        CHECK(DVDReadAsyncPrio(&other, data, 0x20, 0, OnRead, 2) == 1);
        Retraces(kLook * 2);
        CHECK(sHeard.calls == calls && DVDGetCommandBlockStatus(&file) == kEmptyDrive && DVDGetTransferredSize(&file) == 0);
        const long long before = gRetraces;
        for (int i = 0; i < 1000; i++) DVDGetDriveStatus();
        CHECK(gRetraces > before && sHeard.calls == calls);     // a program that only asks lets time pass
        // One that is cancelled ends at once.
        DVDCancel(&other);
        CHECK(sHeard.calls == calls + 1 && sHeard.result == -3 && sHeard.file == &other);
        DVDReadAsyncPrio(&other, data, 0x20, 0, OnRead, 2);
        DVDClose(&other);
        CHECK(sHeard.calls == calls + 2 && sHeard.result == -3);
        DVDFastOpen(entry, &other);
        if (opensAgain) {
            RemovableImage::sFirstGood = RemovableImage::sOpened + 1;     // as after a drive was pulled out and put in again
            RemovableImage::sIsAnother = true;
            RemovableImage::sGone = false;
            Retraces(kLook);
            CHECK(Disc__IsGone() && sHeard.calls == calls + 2);     // another image is in its place
            RemovableImage::sIsAnother = false;
        }
        RemovableImage::sGone = false;
        Retraces(kLook);
        CHECK(!Disc__IsGone() && DVDGetDriveStatus() == 0 && sHeard.calls == calls + 3 && sHeard.result == sizeof(data) && sHeard.file == &file);
        CHECK(!memcmp(data, good, sizeof(data)));
    }
    gOpenFile = open;
    CHECK(Disc__TryOpen(path).empty());
}

void TestAram()
{
    CHECK((size_t)ARGetBaseAddress() == 0x4000 && ARGetSize() == 0x1000000);
    ARQInit();
    char from[0x100], to[0x100];
    for (int i = 0; i < 0x100; i++) from[i] = i * 7;
    ARStartDMA(0, from, 0xFFFF00, 0x100);
    memset(to, 0, sizeof(to));
    ARStartDMA(1, to, 0xFFFF00, 0x100);
    CHECK(!memcmp(from, to, 0x100) && !memcmp(gAram + 0xFFFF00, from, 0x100));
    Callbacks__RunAll();

    // Two requests: the second one starts when the first is done.
    AramRequest requests[2];
    DvdFileInfo file;
    memset(gAram, 0, 0x200);
    DVDFastOpen(DVDConvertPathToEntrynum("data_gcn/dbus/preload.dbu"), &file);
    file.block.userData = &file;
    ARQPostRequest(&requests[0], &requests[0], 0, 1, from, 0, 0x100, OnTransfer);
    ARQPostRequest(&requests[1], &file, 0, 1, from, 0x100, 0x100, OnTransfer);
    CHECK(requests[1].owner == &file && gAram[1] == 7 && gAram[0x101] == 0 && sTransfers == 0);
    CHECK(ARGetDMAStatus() == 0 && sTransfers == 1 && gAram[0x101] == 7);
    DVDClose(&file);            // finishes what is under way for the user data of the file
    CHECK(sTransfers == 2);
    ARGetDMAStatus();
    CHECK(sTransfers == 2);
}

void TestProgram()
{
    CHECK(!memcmp(kKaravanDatabase, "CMP1", 4));
    CHECK(kSaveIcon[0] == 1);
    std::vector<unsigned char> logo = Disc__ReadProgram(0x803B0158, 0x3A00);        // LogoData
    CHECK(logo.size() == 0x3A00 && !memcmp(logo.data(), "BIKi", 4));
    CHECK(Disc__ReadProgram(0x80000000, 4).empty() && Disc__ReadProgram(0x803B0158, 0x7FFFFFFF).empty());
}

// The first bytes of the image with a change, as a file of the length of the image that takes no place.
std::string Damaged(const char* image, const std::string& path, long at, const char* bytes, int count, long length)
{
    FILE* in = fopen(image, "rb");
    FILE* out = fopen(path.c_str(), "wb");
    std::vector<char> start(0x500000);
    if (!in || !out || fread(start.data(), 1, start.size(), in) != start.size()) { printf("BAD  no copy of the image can be made as %s\n", path.c_str()); _exit(1); }
    if (bytes) memcpy(&start[at], bytes, count);
    fwrite(start.data(), 1, (size_t)length < start.size() ? length : start.size(), out);
    fclose(in);
    fclose(out);
    std::error_code error;
    std::filesystem::resize_file(path, length, error);
    if (error) sBad++;
    std::string problem = Disc__TryOpen(path.c_str());
    remove(path.c_str());
    return problem;
}

void TestDamaged(const char* image)
{
    const std::string folder = (std::filesystem::temp_directory_path() / ("disc_run." + std::to_string(getpid()))).string();
    FILE* f = fopen(image, "rb");
    fseek(f, 0, SEEK_END);
    long length = ftell(f);
    unsigned char place[12];
    fseek(f, 0x420, SEEK_SET);
    Check(fread(place, 1, 12, f) == 12, "the head of the image");
    fclose(f);
    long program = place[0] << 24 | place[1] << 16 | place[2] << 8 | place[3];
    long table = place[4] << 24 | place[5] << 16 | place[6] << 8 | place[7];
    CHECK(Damaged(image, folder, 0, 0, 0, length).empty());
    CHECK(Damaged(image, folder, 0, "GALE01", 6, length).find("another disc (Tak 2: The Staff of Dreams, GALE01)") != std::string::npos);
    CHECK(Damaged(image, folder, 0, "G2FP78", 6, length).find("another part of the world") != std::string::npos);
    CHECK(Damaged(image, folder, 7, "\1", 1, length).find("revision 1") != std::string::npos);
    CHECK(Damaged(image, folder, 0x1C, "\0\0\0\0", 4, length).find("not a GameCube disc") != std::string::npos);
    CHECK(Damaged(image, folder, 0, 0, 0, 100).find("not a GameCube disc") != std::string::npos);
    CHECK(Damaged(image, folder, 0, 0, 0, table + 100).find("not complete") != std::string::npos);
    CHECK(Damaged(image, folder, 0, 0, 0, length / 2).find("not complete") != std::string::npos);
    CHECK(Damaged(image, folder, table + 8, "\x7F\xFF\xFF\xFF", 4, length).find("not complete") != std::string::npos);     // number of files
    CHECK(Damaged(image, folder, table + 13, "\xFF\xFF\xFF", 3, length).find("not complete") != std::string::npos);        // place of a name
    CHECK(Damaged(image, folder, program + 0x38E700 + 0x100, "\0\0\0\0", 4, length).find("damaged or was changed") != std::string::npos);
    CHECK(Disc__TryOpen("/no/such/image").find("not there") != std::string::npos);
}

// The sounds lie behind the console's virtual memory, up to the buffers of the streams.
void TestSounds(const char* path)
{
    std::vector<unsigned char> theirs(kAramSize);
    FILE* f = fopen(path, "rb");
    if (!f || fread(theirs.data(), 1, kAramSize, f) != kAramSize) { printf("BAD  %s cannot be read\n", path); sBad++; return; }
    fclose(f);
    int from = gSoundDriver->aramSilence, to = gSoundDriver->aramTop, different = 0;
    for (int i = from; i < to; i++) different += gAram[i] != theirs[i];
    printf("%d bytes of sounds, %d differ\n", to - from, different);
    if (different) sBad++;
}
}

int main(int argc, char** argv)
{
    const bool level = (argc == 5 || argc == 6) && !strcmp(argv[2], "--level");
    if (argc != 2 && !level) { fprintf(stderr, "usage: disc_run IMAGE [--level LEVEL FILE [ARAM]]\n"); return 2; }
    setvbuf(stdout, 0, _IONBF, 0);
    Disc__Open(argv[1]);
    if (!level) {
        TestDrive();
        TestGone(argv[1]);
        TestAram();
        TestProgram();
        TestDamaged(argv[1]);
        printf("%zu files on the disc, %d faults\n", Disc__Names().size(), sBad);
        _exit(sBad ? 1 : 0);
    }
    FILE* log = fopen(argv[4], "w");
    if (!log) { fprintf(stderr, "%s cannot be written.\n", argv[4]); return 1; }
    fprintf(log, "%s\n", DISC_LOG_HEAD);
    DiscLog__Open(log);
    gSkipTitle = 1;
    EngineBase__InitializeSystem(gEngine, 1, argv);
    gEngine->Init("");
    fprintf(log, "0\t0\tevent\t%s\t0\t0\t0\n", argv[3]);
    gLevelRequest.level = CGameMgr__FindLevel(gGame, argv[3]);
    gGame->setup.state = SETUP_LEVEL;
    gGame->SetMode(CGameMgr::kLevel);
    int ok = ((CWorld*)gGame->nextState)->Init();
    fclose(log);
    printf("level %s: %d\n", argv[3], ok);
    if (argc == 6) TestSounds(argv[5]);
    _exit(ok && !sBad ? 0 : 1);
}
