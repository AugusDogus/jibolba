// The memory card (src/sdk/card.cpp) without the game: what the CARD calls give, damaged and full cards, errors of the disk, and a program that is killed while it saves.
//   card_test FOLDER [CARD.raw ...]     writes into the folder, which has to be empty; the cards, made by other programs, are copied there first
//   card_test --empty CARD.raw          only makes an empty card of 2 MB
#include "game/functions.h"
#include "game/memory_card.h"
#include "sdk/card.h"
#include "sdk/card_image.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <signal.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;
typedef std::vector<unsigned char> Bytes;
static int sFaults;
static std::string sFolder;
#define CHECK(what) do { if (!(what)) { printf("BAD  line %d: %s\n", __LINE__, #what); sFaults++; } } while (0)

static std::string Path(const char* name) { return sFolder + "/" + name; }
static Bytes Load(const std::string& path)
{
    std::ifstream f(path, std::ios::binary);
    return Bytes(std::istreambuf_iterator<char>(f), {});
}
static void Store(const std::string& path, const Bytes& bytes) { std::ofstream(path, std::ios::binary).write((const char*)bytes.data(), bytes.size()); }
static CardImage Image(const std::string& path) { return CardImage(Load(path)); }

enum { kBlocks = 10, kSize = kBlocks * 0x2000 };
static char sWork[kSize], sRead[kSize];

// What the game does for a save: a new comment, then the data from the front to the back.
static int Save(const char* name, int value)
{
    CardFile file;
    int error = CARDMount(0, 0, 0);
    if (error) return error;
    error = CARDOpen(0, name, &file);
    if (error == -4) error = CARDCreate(0, name, kSize, &file);
    if (error) return error;
    memset(sWork, value, sizeof(sWork));
    error = CARDWrite(&file, sWork, 0x2000, 0);
    if (!error) error = CARDWrite(&file, sWork, kSize - 0x2000, 0x2000);
    CARDClose(&file);
    CARDUnmount(0);
    return error;
}
// The value of all bytes of a save, -1 if they differ, or the error.
static int Value(const char* name)
{
    CardFile file;
    int error = CARDMount(0, 0, 0);
    if (!error) error = CARDOpen(0, name, &file);
    if (!error) error = CARDRead(&file, sRead, kSize, 0);
    CARDUnmount(0);
    if (error) return error;
    for (char c : sRead) if (c != sRead[0]) return -1;
    return (unsigned char)sRead[0];
}
static int FreeBlocks() { int bytes = -1, files; CARDMount(0, 0, 0); CARDFreeBlocks(0, &bytes, &files); return bytes / 0x2000; }

static void NewCard()
{
    std::string path = Path("new.raw");
    int size = 0, sector = 0, files = 0, bytes = 0;
    CHECK(CARDProbe(0) == 0 && CARDProbeEx(0, &size, &sector) == -3 && CARDMount(0, 0, 0) == -3);
    CHECK(Card__Insert(path).empty());
    CHECK(CARDProbe(0) == 1 && CARDProbeEx(0, &size, &sector) == 0 && size == 16 && sector == 0x2000 && CARDProbe(1) == 0 && CARDMount(1, 0, 0) == -3);
    CardFile file;
    CHECK(CARDOpen(0, "Tak2a.sav", &file) == -3);                  // not mounted
    CHECK(CARDMount(0, 0, 0) == 0 && CARDCheck(0) == 0 && CARDFreeBlocks(0, &bytes, &files) == 0 && bytes == 251 * 0x2000 && files == 127);
    CHECK(CARDOpen(0, "Tak2a.sav", &file) == -4 && file.chan == -1 && CARDDelete(0, "Tak2a.sav") == -4);
    CHECK(!fs::exists(path));                                       // nothing was saved yet
    CHECK(Save("Tak2a.sav", 1) == 0 && Save("Tak2b.sav", 2) == 0 && Save("Tak2c.sav", 3) == 0 && Save("Tak2b.sav", 4) == 0);
    CHECK(Value("Tak2a.sav") == 1 && Value("Tak2b.sav") == 4 && Value("Tak2c.sav") == 3 && FreeBlocks() == 221);
    CHECK(CARDOpen(0, "Tak2a.sav", &file) == 0 && file.length == kSize);
    CHECK(CARDRead(&file, sRead, 0x200, kSize) == -11 && CARDRead(&file, sRead, 0x100, 0) == -128 && CARDWrite(&file, sWork, 0x2000, 0x200) == -128);
    CHECK(CARDCreate(0, "Tak2a.sav", 0x2000, &file) == -7 && CARDCreate(0, "123456789012345678901234567890123", 0x2000, &file) == -12);
    char status[0x6C];
    CHECK(CARDOpen(0, "Tak2a.sav", &file) == 0 && CARDGetStatus(0, file.fileNo, status) == 0 && !strcmp(status, "Tak2a.sav") && !memcmp(status + 0x28, "G2FE78", 6));
    *(U32*)(status + 0x38) = 0x20;
    CHECK(CARDSetStatus(0, file.fileNo, status) == 0);
    CARDUnmount(0);
    Card__Remove();
    CHECK(CARDProbe(0) == 0);
    // The same from the file, and another card in its place while it is in the slot.
    CHECK(Card__Insert(path).empty() && Value("Tak2a.sav") == 1 && Value("Tak2b.sav") == 4);
    CARDMount(0, 0, 0);
    CHECK(CARDOpen(0, "Tak2a.sav", &file) == 0 && CARDGetStatus(0, file.fileNo, status) == 0 && *(U32*)(status + 0x38) == 0x20 && CARDDelete(0, "Tak2a.sav") == 0);
    CHECK(Image(path).Check() == CardImage::kGood && Value("Tak2a.sav") == -4 && FreeBlocks() == 231);
    Store(path, CardImage::Formatted(4, 7).Bytes());
    CHECK(FreeBlocks() == 59 && Value("Tak2b.sav") == -4);
    fs::remove(path);
    CHECK(FreeBlocks() == 251 && Save("Tak2a.sav", 9) == 0 && Image(path).Check() == CardImage::kGood);
    Card__Remove();
}

static void FullCard()
{
    std::string path = Path("full.raw");
    Store(path, CardImage::Formatted(4, 1).Bytes());
    CHECK(Card__Insert(path).empty());
    for (int i = 0; i < 5; i++) CHECK(Save(("f" + std::to_string(i)).c_str(), i) == 0);
    CHECK(FreeBlocks() == 9 && Save("f5", 5) == -9 && FreeBlocks() == 9);
    CARDMount(0, 0, 0);
    CHECK(CARDDelete(0, "f1") == 0 && CARDDelete(0, "f3") == 0);
    CardFile file;
    CHECK(CARDCreate(0, "large", 29 * 0x2000, &file) == 0);        // in three pieces
    for (int i = 0; i < 29; i++) { memset(sWork, 50 + i, 0x2000); CHECK(CARDWrite(&file, sWork, 0x2000, i * 0x2000) == 0); }
    for (int i = 0; i < 29; i++) CHECK(CARDRead(&file, sRead, 0x2000, i * 0x2000) == 0 && sRead[0] == 50 + i && sRead[0x1FFF] == 50 + i);
    CHECK(FreeBlocks() == 0 && Value("f0") == 0 && Value("f2") == 2 && Value("f4") == 4 && Image(path).Check() == CardImage::kGood);
    Card__Remove();
    Store(path, CardImage::Formatted(16, 1).Bytes());
    CHECK(Card__Insert(path).empty() && CARDMount(0, 0, 0) == 0);
    for (int i = 0; i < 127; i++) CHECK(CARDCreate(0, ("n" + std::to_string(i)).c_str(), 0x2000, &file) == 0);
    CHECK(CARDCreate(0, "more", 0x2000, &file) == -8);
    Card__Remove();
    CHECK(Image(path).Check() == CardImage::kGood);
}

static void Damaged()
{
    std::string path = Path("damaged.raw");
    fs::remove(path);
    CHECK(Card__Insert(path).empty() && Save("Tak2a.sav", 7) == 0 && Save("Tak2b.sav", 8) == 0);
    Card__Remove();
    const Bytes good = Load(path);
    auto with = [&](std::initializer_list<int> places) { Bytes b = good; for (int at : places) b[at] ^= 0x10; Store(path, b); std::string text = Card__Insert(path); CHECK(text.empty()); return CARDMount(0, 0, 0); };
    enum { kDirectory = 0x2000, kTable = 0x6000, kBlock = 0x2000 };
    CHECK(with({ kDirectory + 9 }) == 0 && Value("Tak2a.sav") == 7);            // one copy of each
    CHECK(with({ kDirectory + kBlock + 9 }) == 0 && Value("Tak2a.sav") == 7);
    CHECK(with({ kTable + 20, kDirectory + 9 }) == 0 && Value("Tak2b.sav") == 8);
    CHECK(with({ kTable + kBlock + 20 }) == 0 && Value("Tak2b.sav") == 8 && Save("Tak2c.sav", 9) == 0 && Value("Tak2a.sav") == 7);
    CHECK(with({ kDirectory + 9, kDirectory + kBlock + 9 }) == -6);
    CardFile file;
    CHECK(CARDCheck(0) == -6 && CARDOpen(0, "Tak2a.sav", &file) == -6 && CARDCreate(0, "x", 0x2000, &file) == -6);
    CHECK(with({ kTable + 20, kTable + kBlock + 20 }) == -6);
    CHECK(with({ 0x30 }) == -6);
    // Formatting keeps what was there.
    Bytes before = Load(path);
    CHECK(CARDFormat(0) == 0 && CARDCheck(0) == 0 && FreeBlocks() == 251 && Load(path + ".before-format") == before);
    CHECK(with({ 0x30 }) == -6 && CARDFormat(0) == 0 && fs::exists(path + ".before-format-2") && Save("Tak2a.sav", 3) == 0);
    Card__Remove();
    for (size_t size : { (size_t)0, (size_t)100, good.size() / 2, good.size() - 1, good.size() * 9 }) {
        Bytes b = good;
        b.resize(size);
        Store(path, b);
        CHECK(Card__Insert(path).empty() && CARDMount(0, 0, 0) == -6 && CARDProbe(0) == 1);
    }
    Bytes b = good;
    b[0x25] = 1;                                    // Japanese letters; the head is summed up again: one more in the sum, one less in the other
    auto add = [&](int at, int n) { int v = (b[at] << 8 | b[at + 1]) + n; b[at] = v >> 8; b[at + 1] = v; };
    add(0x1FC, 1);
    add(0x1FE, -1);
    Store(path, b);
    CHECK(Card__Insert(path).empty() && CARDMount(0, 0, 0) == -13);
    Card__Remove();
    // Anything in the tables, with sums that are right: no access may leave the card.
    srand(3);
    int kept = 0;
    for (int round = 0; round < 1000; round++) {
        b = good;
        for (int i = 0; i < 1 + round % 4; i++) {
            int block = 1 + rand() % 4, at = rand() % 0x1FFA;
            if (rand() % 2) at = block < 3 ? rand() % 192 : 4 + rand() % 60;
            b[block * kBlock + at] = rand() % 3 ? rand() : 0xFF;
        }
        for (int block = 1; block < 5; block++) {
            unsigned char* p = &b[block * kBlock];
            unsigned from = block < 3 ? 0 : 4, sum = 0, inverse = 0;
            for (unsigned i = from; i < from + 0x1FFC; i += 2) { unsigned v = p[i] << 8 | p[i + 1]; sum += v; inverse += v ^ 0xFFFF; }
            sum &= 0xFFFF; inverse &= 0xFFFF;
            if (sum == 0xFFFF) sum = 0;
            if (inverse == 0xFFFF) inverse = 0;
            unsigned char* q = block < 3 ? p + 0x1FFC : p;
            q[0] = sum >> 8; q[1] = sum; q[2] = inverse >> 8; q[3] = inverse;
        }
        CardImage image(b);
        if (image.Check() != CardImage::kGood) continue;
        kept++;
        for (int i = 0; i < CardImage::kFiles; i++) if (image.Has(i)) { Bytes all(image.Get(i).blocks * kBlock); image.Read(i, all.data(), all.size(), 0); }
        CardEntry entry = { "new", "G2FE78", 0, 4, 0, 0, 0, 0, 0, 12 };
        int number = image.Create(entry);
        if (number >= 0) image.Delete(number);
        CHECK(image.Check() == CardImage::kGood);
    }
    printf("1000 spoiled tables, %d of them still a card\n", kept);
}

static void Import()
{
    std::string path = Path("import.raw"), gci = Path("save.gci");
    CHECK(Card__Insert(path).empty() && Save("Tak2b.sav", 5) == 0);
    Bytes card = Load(path), file;
    Card__Remove();
    int entry = !memcmp(&card[0x2000 + 8], "Tak2b.sav", 9) ? 0x2000 : 0x4000;
    file.assign(&card[entry], &card[entry + 64]);
    for (int i = 0; i < kSize; i++) file.push_back(6);
    Store(gci, file);
    std::string text = Card__Import(gci);
    CHECK(!text.empty());                                           // no card
    CHECK(Card__Insert(path).empty());
    text = Card__Import(gci);
    CHECK(text.find("already has") != std::string::npos && Value("Tak2b.sav") == 5);
    CARDMount(0, 0, 0);
    CHECK(CARDDelete(0, "Tak2b.sav") == 0 && Card__Import(gci).empty() && Value("Tak2b.sav") == 6);
    Bytes other = file;
    other[3] = 'P';
    Store(gci, other);
    CHECK(Card__Import(gci).find("another") != std::string::npos);
    other = file;
    other[8 + 4] = 'd';                                             // the game would never show it
    CHECK(Card__ImportBytes(other).find("none of the three") != std::string::npos && Value("Tak2d.sav") == -4);
    other = file;
    other.resize(other.size() - 1);
    other[8] = 'X';
    Store(gci, other);
    CHECK(Card__Import(gci).find("missing") != std::string::npos && !Card__Import(Path("nothing.gci")).empty());
    Card__Remove();
    CHECK(Image(path).Check() == CardImage::kGood);
}

static void Refused()
{
    CHECK(Card__Insert(sFolder).find("folder") != std::string::npos && Card__Insert(Path("no/card.raw")).find("no folder") != std::string::npos && CARDProbe(0) == 0);
#ifndef _WIN32
    if (!geteuid()) return;
    std::string path = Path("closed.raw");
    Store(path, CardImage::Formatted(4, 1).Bytes());
    fs::permissions(path, fs::perms::none);
    CHECK(Card__Insert(path).find("cannot be read") != std::string::npos && CARDProbe(0) == 0);
    fs::permissions(path, fs::perms::owner_read);
    CHECK(Card__Insert(path).find("write-protected") != std::string::npos);
    fs::create_directory(Path("closed"));
    fs::permissions(Path("closed"), fs::perms::owner_read | fs::perms::owner_exec);
    CHECK(Card__Insert(Path("closed/card.raw")).find("no file can be written") != std::string::npos);
    fs::permissions(Path("closed"), fs::perms::owner_all);
#endif
}

#ifndef _WIN32
// The disk is full: the game hears of it, the old saves stay, and the next save works when there is room again.
static void NoRoom()
{
    std::string path = Path("room.raw");
    CHECK(Card__Insert(path).empty() && Save("Tak2a.sav", 1) == 0);
    Bytes before = Load(path);
    signal(SIGXFSZ, SIG_IGN);
    rlimit old, small;
    getrlimit(RLIMIT_FSIZE, &old);
    small = old;
    small.rlim_cur = 1 << 20;
    setrlimit(RLIMIT_FSIZE, &small);
    CHECK(Save("Tak2a.sav", 2) == -5 && Save("Tak2b.sav", 3) == -5);
    CARDMount(0, 0, 0);
    CHECK(CARDDelete(0, "Tak2a.sav") == -5);
    setrlimit(RLIMIT_FSIZE, &old);
    CHECK(Load(path) == before && !fs::exists(path + ".new") && Value("Tak2a.sav") == 1 && Value("Tak2b.sav") == -4);
    CHECK(Save("Tak2b.sav", 3) == 0 && Value("Tak2b.sav") == 3 && Value("Tak2a.sav") == 1);
    Card__Remove();
}

// As for a player, whose saves another thread writes. A pipe in the place of the new file, whose reader goes away after the first bytes, is a drive that does nothing for a while and
// then fails: the game goes on, and the save is written with the next try.
static void Behind()
{
    std::string path = Path("behind.raw");
    CHECK(Card__Insert(path).empty());
    Card__WriteBehind();
    CHECK(Save("Tak2a.sav", 1) == 0 && Save("Tak2b.sav", 2) == 0 && Save("Tak2a.sav", 3) == 0 && Value("Tak2a.sav") == 3 && Value("Tak2b.sav") == 2);
    CHECK(Card__Finish().empty() && Image(path).Check() == CardImage::kGood);
    Store(path, CardImage::Formatted(4, 7).Bytes());                // another card in its place
    CHECK(FreeBlocks() == 59 && Value("Tak2b.sav") == -4 && Save("Tak2a.sav", 1) == 0 && Card__Finish().empty());
    const Bytes before = Load(path);
    signal(SIGXFSZ, SIG_IGN);
    rlimit old, small;
    getrlimit(RLIMIT_FSIZE, &old);
    small = old;
    small.rlim_cur = 1 << 16;
    setrlimit(RLIMIT_FSIZE, &small);
    const int full = Save("Tak2a.sav", 2);
    setrlimit(RLIMIT_FSIZE, &old);
    CHECK((full == -5 && Value("Tak2a.sav") == 1) || full == 0);    // 0: a busy computer, and the answer came too late
    CHECK(Card__Finish().empty() && (full == 0 || Load(path) == before));
    CHECK(!mkfifo((path + ".new").c_str(), 0600));
    const auto from = std::chrono::steady_clock::now();
    CHECK(Save("Tak2a.sav", 4) == 0 && Value("Tak2a.sav") == 4);
    CHECK(std::chrono::steady_clock::now() - from < std::chrono::seconds(1));
    signal(SIGPIPE, SIG_IGN);
    if (FILE* f = fopen((path + ".new").c_str(), "rb")) { CHECK(fgetc(f) != EOF); fclose(f); }      // not to the end: macOS can fsync a pipe, and it would become the card
    CHECK(Card__Finish().empty() && Value("Tak2a.sav") == 4 && Image(path).Check() == CardImage::kGood && Load(path) != before && !fs::exists(path + ".new"));
    Card__Remove();
    CHECK(Card__Insert(path).empty() && Value("Tak2a.sav") == 4);
    Card__Remove();
}

// A child saves without a pause and is killed at any moment. The file always is a whole card with whole saves, and never older than what the child had finished.
static void Killed(int rounds)
{
    std::string path = Path("killed.raw");
    CHECK(Card__Insert(path).empty() && Save("Tak2a.sav", 0) == 0);
    Card__Remove();
    int cut = 0, saves = 0;
    for (int round = 0; round < rounds; round++) {
        int pipes[2];
        if (pipe(pipes)) { CHECK(!"pipe"); return; }
        pid_t child = fork();
        if (!child) {
            close(pipes[0]);
            Card__Insert(path);
            for (int i = 1;; i = i % 200 + 1) {
                if (Save("Tak2a.sav", i)) _exit(1);
                unsigned char done = i;
                if (write(pipes[1], &done, 1) != 1) _exit(1);
            }
        }
        close(pipes[1]);
        usleep(1000 + rand() % 200000);
        kill(child, SIGKILL);
        int status;
        waitpid(child, &status, 0);
        CHECK(WIFSIGNALED(status));
        int last = 0;
        unsigned char done;
        while (read(pipes[0], &done, 1) == 1) { last = done; saves++; }
        close(pipes[0]);
        cut += fs::exists(path + ".new");
        CHECK(Image(path).Check() == CardImage::kGood && Card__Insert(path).empty());
        int value = Value("Tak2a.sav");
        CHECK(value >= 0 && (!last || value == last || value == last % 200 + 1));
        CHECK(!fs::exists(path + ".new"));
        Card__Remove();
    }
    printf("killed %d times, %d saves were finished, %d were cut off while the file was written\n", rounds, saves, cut);
}
#endif

static void OtherCard(const std::string& from)
{
    std::string path = Path("other.raw");
    fs::copy_file(from, path, fs::copy_options::overwrite_existing);
    fs::permissions(path, fs::perms::owner_all);
    CHECK(Card__Insert(path).empty());
    int state = CARDMount(0, 0, 0);
    CardImage before = Image(path);
    double ms = 0;
    if (state == 0 && before.Check() == CardImage::kGood) {
        auto start = std::chrono::steady_clock::now();
        CHECK(Save("Tak2c.sav", 77) == 0);
        ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        CHECK(Value("Tak2c.sav") == 77);
        CardImage after = Image(path);
        CHECK(after.Check() == CardImage::kGood);
        for (int i = 0; i < CardImage::kFiles; i++) {
            if (!before.Has(i) || before.Get(i).name == "Tak2c.sav") continue;
            CardEntry e = before.Get(i);
            Bytes a(e.blocks * 0x2000), b(a.size());
            before.Read(i, a.data(), a.size(), 0);
            int number = after.Find(e.name, e.game);
            CHECK(number >= 0);
            if (number >= 0) after.Read(number, b.data(), b.size(), 0);
            CHECK(a == b);
        }
    }
    printf("%s: state %d, %d megabits, %d blocks are free, a save took %.0f ms\n", fs::path(from).filename().string().c_str(), state, before.Megabits(), state ? 0 : before.FreeBlocks(), ms);
    Card__Remove();
}

int main(int argc, char** argv)
{
    if (argc < 2) { fprintf(stderr, "usage: card_test FOLDER [CARD.raw ...]\n       card_test --empty CARD.raw\n"); return 2; }
    if (argc == 3 && !strcmp(argv[1], "--empty")) { Store(argv[2], CardImage::Formatted(16, 0).Bytes()); fflush(0); _exit(0); }
    setvbuf(stdout, 0, _IOLBF, 0);
    sFolder = argv[1];
    NewCard();
    FullCard();
    Damaged();
    Import();
    Refused();
#ifndef _WIN32
    NoRoom();
    Killed(50);
    Behind();       // the last: it stays so
#endif
    for (int i = 2; i < argc; i++) OtherCard(argv[i]);
    printf("card: %d faults\n", sFaults);
    fflush(stdout);
    _exit(sFaults != 0);
}
