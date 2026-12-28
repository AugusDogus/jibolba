// The memory card library, for a card that is a file (card.h). All calls are done when they return: the messages of the game stay on the screen for a fixed time anyway.
#include "card.h"
#include "card_image.h"
#include "game/functions.h"
#include "host_waits.h"
#include "game/memory_card.h"
#include "port/sdk.h"
#include <chrono>
#include <condition_variable>
#include <errno.h>
#include <filesystem>
#include <mutex>
#include <stdio.h>
#include <string.h>
#include <system_error>
#include <thread>
#include <utility>
#ifdef _WIN32
#include <io.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace {
namespace fs = std::filesystem;
typedef std::vector<unsigned char> Bytes;

enum Result {                               // of the CARD library
    kReady = 0, kNoCard = -3, kNoFile = -4, kIoError = -5, kBroken = -6, kExists = -7, kNoEntry = -8, kNoSpace = -9, kLimit = -11, kNameTooLong = -12, kEncoding = -13, kFatal = -128
};
enum { kNewCardMegabits = 16 };             // 251 blocks; the three games need 30
const char kGame[] = "G2FE78";              // whose files the game sees: the first bytes of its disc

struct Status {                             // CARDStat
    char name[32];
    U32 length, time;
    char game[4], company[2];
    U8 bannerFormat, unused;
    U32 iconAddress;
    U16 iconFormat, iconSpeed;
    U32 commentAddress, offsets[12];
};

// Which contents of the file the card in memory is.
struct Stamp {
    fs::file_time_type time;
    uintmax_t size = 0;
    bool operator==(const Stamp& o) const { return time == o.time && size == o.size; }
};
struct Slot {
    bool inserted = false, mounted = false;
    fs::path path;
    CardImage card;                         // what the game sees
    CardImage::State state = CardImage::kGood;
    CardImage stored;                       // what the file has; without bytes while there is no file
    Stamp stamp;
    bool changed = false;                   // card is not yet in the file
} s;

std::string Text(const fs::path& path)
{
    const std::u8string text = path.u8string();
    return std::string(text.begin(), text.end());
}
Stamp StampOf(const fs::path& path)
{
    std::error_code error;
    Stamp stamp;
    stamp.time = fs::last_write_time(path, error);
    stamp.size = fs::file_size(path, error);
    return stamp;
}
FILE* Open(const fs::path& path, bool write)
{
#ifdef _WIN32
    return _wfopen(path.c_str(), write ? L"wb" : L"rb");
#else
    return fopen(path.c_str(), write ? "wb" : "rb");
#endif
}
// 0, or the errno.
int ReadFile(const fs::path& path, Bytes* out)
{
    enum { kLargest = (128 << 17) + 1 };    // a card has 16 MB at most; what is longer is none
    FILE* f = Open(path, false);
    if (!f) return errno;
    out->resize(kLargest);
    errno = 0;
    out->resize(fread(out->data(), 1, kLargest, f));
    int error = ferror(f) ? errno ? errno : EIO : 0;
    fclose(f);
    return error;
}
// Everything has reached the disk when this returns.
bool WriteFile(const fs::path& path, const Bytes& bytes)
{
    FILE* f = Open(path, true);
    if (!f) return false;
    bool good = fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size() && !fflush(f);
#ifdef _WIN32
    good = good && !_commit(_fileno(f));
#else
    good = good && !fsync(fileno(f));
#endif
    return !fclose(f) && good;
}
// So that the new name survives when the power fails. Not every file system can do it, and then nothing is lost but this.
void SyncFolder(const fs::path& path)
{
#ifndef _WIN32
    int folder = open(path.parent_path().empty() ? "." : path.parent_path().c_str(), O_RDONLY);
    if (folder < 0) return;
    fsync(folder);
    close(folder);
#endif
}
fs::path Beside(const fs::path& path, const char* ending) { fs::path p = path; p += ending; return p; }
fs::path Beside(const char* ending) { return Beside(s.path, ending); }

// Puts a whole card into the place of the file. "", or why it could not be done; then the file is as it was.
std::string Replace(const fs::path& path, const Bytes& bytes)
{
    const fs::path fresh = Beside(path, ".new");
    std::error_code error;
    errno = 0;
    std::string why;
    if (!WriteFile(fresh, bytes)) why = strerror(errno);
    else if (fs::rename(fresh, path, error); error) why = error.message();
    if (why.empty()) SyncFolder(path);
    else fs::remove(fresh, error);
    return why;
}
void SayNotSaved(const fs::path& path, const std::string& why)
{
    fprintf(stderr, "The game was not saved: the memory card %s cannot be written (%s). The file still has everything that was saved before.\n", Text(path).c_str(), why.c_str());
}

// ---- The thread that writes (Card__WriteBehind) ----
constexpr std::chrono::milliseconds kPatience(33);
constexpr std::chrono::seconds kTryAgain(3);
struct Writer {
    std::mutex mutex;
    std::condition_variable news;
    bool on = false;
    fs::path path;
    Bytes bytes;                            // still to be written, or the last ones
    bool waits = false, writes = false;     // for the thread, and by it
    bool isLate = false;                    // the game went on without the answer
    std::string why;                        // of the last try; "" after a good one
    Stamp stamp;                            // of the file after it
    bool IsBusy() const { return waits || writes; }
} sWriter;

void WriteCards()
{
    Writer& w = sWriter;
    std::unique_lock lock(w.mutex);
    for (;;) {
        w.news.wait(lock, [&] { return w.waits; });
        w.waits = false;
        w.writes = true;
        const Bytes bytes = w.bytes;
        const fs::path path = w.path;
        lock.unlock();
        const std::string why = Replace(path, bytes);
        const Stamp stamp = why.empty() ? StampOf(path) : Stamp();
        lock.lock();
        w.writes = false;
        if (!why.empty() && w.isLate && w.why.empty()) SayNotSaved(path, why);
        w.why = why;
        w.stamp = stamp;
        w.news.notify_all();
        if (why.empty() || !w.isLate || w.waits) continue;
        w.news.wait_for(lock, kTryAgain, [&] { return w.waits; });
        w.waits |= !w.why.empty();          // Card__Finish may have done it meanwhile
    }
}

// Hands it to the thread. "": it is written, or will be.
std::string WriteBehind(const fs::path& path, const Bytes& bytes)
{
    Writer& w = sWriter;
    std::unique_lock lock(w.mutex);
    w.path = path;
    w.bytes = bytes;
    w.waits = true;
    w.isLate = false;
    w.why.clear();
    w.news.notify_all();
    if (w.news.wait_for(lock, kPatience, [&] { return !w.IsBusy(); })) return std::exchange(w.why, {});
    w.isLate = true;
    return "";
}

// Seconds since the start of the year 2000.
U32 Now()
{
    struct { S32 second, minute, hour, day, month, year, rest[4]; } date;
    OSTicksToCalendarTime(0, &date);        // the present date. The clock itself is not asked: each question moves it, and a card must not change the run
    using namespace std::chrono;
    sys_days day = year(date.year) / (date.month + 1) / date.day;
    return (U32)((day - sys_days(year(2000) / 1 / 1)).count() * 86400ll + date.hour * 3600 + date.minute * 60 + date.second);
}
unsigned long long NewCardTime() { return Now() * 40500000ull; }      // in ticks of the console's clock
void Use(CardImage card)
{
    s.card = std::move(card);
    s.state = s.card.Check();
}
// Puts the card of the memory into the place of the file. If that fails, the memory has what the file has again.
bool Store()
{
    if (!s.changed) return true;
    host_waits::Scope wait(host_waits::kCard);
    const std::string why = sWriter.on ? WriteBehind(s.path, s.card.Bytes()) : Replace(s.path, s.card.Bytes());
    s.changed = false;
    if (why.empty()) {
        s.stored = s.card;
        if (!sWriter.on) s.stamp = StampOf(s.path);
        return true;
    }
    SayNotSaved(s.path, why);
    if (s.stored.IsEmpty()) Use(CardImage::Formatted(kNewCardMegabits, NewCardTime()));
    else Use(s.stored);
    return false;
}
void Change() { s.changed = true; }

// Reads the file if it is another one than before: the player may have put a card from elsewhere into its place.
int Load()
{
    if (s.changed) return 0;
    if (sWriter.on && !s.card.IsEmpty()) {
        std::lock_guard lock(sWriter.mutex);
        if (sWriter.IsBusy() || !sWriter.why.empty()) return 0;     // what the game has is newer than the file
        if (sWriter.stamp.size) s.stamp = std::exchange(sWriter.stamp, {});
    }
    std::error_code error;
    if (!fs::exists(s.path, error)) {
        if (error) return error.value();
        if (s.card.IsEmpty() || !s.stored.IsEmpty()) Use(CardImage::Formatted(kNewCardMegabits, NewCardTime()));
        s.stored = CardImage();
        return 0;
    }
    Stamp now = StampOf(s.path);
    if (!s.stored.IsEmpty() && now == s.stamp) return 0;
    Bytes bytes;
    int result = ReadFile(s.path, &bytes);
    if (result) return result;
    if (bytes.empty()) bytes.resize(1);     // no card, but there is a file
    s.stored = CardImage(bytes);
    s.stamp = now;
    Use(CardImage(std::move(bytes)));
    return 0;
}

int StateResult() { return s.state == CardImage::kGood ? kReady : s.state == CardImage::kBroken ? kBroken : kEncoding; }
// What every call but the first ones has to ask.
int Usable(int slot)
{
    if (slot != 0 || !s.inserted || !s.mounted) return kNoCard;
    return StateResult();
}
int OpenFile(int number, int slot, void* file)
{
    CardFile f = { slot, number, 0, (S32)(s.card.Get(number).blocks * CardImage::kBlockSize), 0, 0 };
    *(CardFile*)file = f;
    return kReady;
}
int Place(const CardFile* f, int length, int offset, int unit)
{
    int usable = Usable(f->chan);
    if (usable) return usable;
    if (!s.card.Has(f->fileNo)) return kNoFile;
    if (length <= 0 || offset < 0 || length % unit || offset % unit) return kFatal;
    long long size = (long long)s.card.Get(f->fileNo).blocks * CardImage::kBlockSize;
    return (long long)offset + length > size ? kLimit : kReady;
}
}

std::string Card__Insert(const std::string& path)
{
    Card__Remove();
    s.path = fs::path(std::u8string(path.begin(), path.end()));
    std::error_code error;
    if (fs::is_symlink(s.path, error)) {                    // the file itself is replaced, not the link to it
        fs::path target = fs::weakly_canonical(s.path, error);
        if (!error) s.path = target;
    }
    auto refuse = [&](const std::string& why) {
        std::string text = "The memory card " + path + " cannot be used: " + why + " The game starts without a card, so nothing can be loaded or saved.";
        s = Slot();
        return text;
    };
    if (fs::is_directory(s.path, error)) return refuse("it is a folder.");
    fs::path folder = s.path.parent_path().empty() ? fs::path(".") : s.path.parent_path();
    if (!fs::is_directory(folder, error)) return refuse("there is no folder " + Text(folder) + ".");
    int result = Load();
    if (result) return refuse(std::string("the file cannot be read (") + strerror(result) + ").");
    // Better to hear it now than after an hour of play. A file that is write-protected is meant to stay as it is.
    fs::path trial = Beside(".new");
    FILE* f = Open(trial, true);
    int why = errno;
    if (f) { fclose(f); fs::remove(trial, error); }
    else return refuse("no file can be written in the folder " + Text(folder) + " (" + strerror(why) + ").");
    if (!s.stored.IsEmpty() && (fs::status(s.path, error).permissions() & fs::perms::owner_write) == fs::perms::none) return refuse("the file is write-protected.");
    s.inserted = true;
    return "";
}

void Card__Remove()
{
    if (s.inserted) Card__Finish();
    s = Slot();
}

void Card__WriteBehind()
{
    if (sWriter.on) return;
    sWriter.on = true;
    std::thread(WriteCards).detach();       // the program leaves by _exit, after Card__Finish
}

std::string Card__Finish()
{
    if (s.inserted) Store();
    if (!sWriter.on) return "";
    Writer& w = sWriter;
    std::unique_lock lock(w.mutex);
    w.news.wait(lock, [&] { return !w.IsBusy(); });
    if (w.why.empty()) return "";
    w.why = Replace(w.path, w.bytes);
    if (w.why.empty()) {
        w.stamp = StampOf(w.path);
        return "";
    }
    return "Your last save could not be written to " + Text(w.path) + " (" + w.why + "). The file still has everything that was saved before.";
}

std::string Card__Import(const std::string& gciPath)
{
    Bytes bytes;
    int error = ReadFile(fs::path(std::u8string(gciPath.begin(), gciPath.end())), &bytes);
    std::string wrong = error ? std::string("It cannot be read: ") + strerror(error) + "." : Card__ImportBytes(bytes);
    return wrong.empty() ? "" : "The file " + gciPath + " was not copied to the memory card. " + wrong;
}

std::string Card__ImportBytes(const Bytes& gci)
{
    if (!s.inserted) return "There is no save file that it could go into.";
    if (Load() || s.state != CardImage::kGood) return "Your save file is damaged. Load Game in the main menu offers to start a new one.";
    if (gci.size() >= 6 && memcmp(gci.data(), kGame, 6)) return "It is a save of another game, or of another country's version of this one.";
    if (gci.size() % CardImage::kBlockSize == 64) {         // a whole one. kSaveFileNames of the game: Tak2a.sav is its "Game 1"
        const std::string name((const char*)&gci[8], strnlen((const char*)&gci[8], 32));
        const int number = name.size() == 9 && !name.compare(0, 4, "Tak2") && !name.compare(5, 4, ".sav") ? name[4] - 'a' + 1 : 0;
        if (number < 1 || number > 3) return "It is none of the three games that Load Game shows.";
        if (s.card.Find(name, kGame) >= 0) return "Your save file already has a Game " + std::to_string(number) + ". Delete that one first, under Load Game in the main menu.";
    }
    std::string wrong = s.card.AddGci(gci);
    if (!wrong.empty()) return wrong;
    Change();
    return Store() ? "" : "The save file cannot be written.";
}

extern "C" {
void CARDInit() {}

int CARDProbe(int slot) { return slot == 0 && s.inserted; }
int CARDProbeEx(int slot, int* megabits, int* sectorSize)
{
    if (!CARDProbe(slot)) return kNoCard;
    if (megabits) *megabits = s.card.Megabits();
    if (sectorSize) *sectorSize = CardImage::kBlockSize;
    return kReady;
}
int CARDMount(int slot, char*, int)
{
    if (!CARDProbe(slot)) return kNoCard;
    int error = Load();
    if (error) {
        fprintf(stderr, "The memory card %s cannot be read any more (%s).\n", Text(s.path).c_str(), strerror(error));
        s.mounted = false;
        return kIoError;
    }
    s.mounted = true;
    return StateResult();
}
int CARDUnmount(int slot)
{
    if (!CARDProbe(slot) || !s.mounted) return kNoCard;
    Store();
    s.mounted = false;
    return kReady;
}
int CARDCheck(int slot) { return Usable(slot); }
// What was in the file before is kept beside it under another name: it may be something else than a card, or a card that a tool can still save.
int CARDFormat(int slot)
{
    if (!CARDProbe(slot) || !s.mounted) return kNoCard;
    std::error_code error;
    if (fs::exists(s.path, error)) {
        fs::path kept;
        for (int i = 1; i == 1 || fs::exists(kept, error); i++) kept = Beside(i == 1 ? ".before-format" : (".before-format-" + std::to_string(i)).c_str());
        fs::copy_file(s.path, kept, error);
        if (error) {
            fprintf(stderr, "The memory card %s was not formatted: its old contents cannot be kept as %s (%s).\n", Text(s.path).c_str(), Text(kept).c_str(), error.message().c_str());
            return kIoError;
        }
    }
    Use(CardImage::Formatted(kNewCardMegabits, NewCardTime()));
    Change();
    return Store() ? kReady : kIoError;
}
int CARDGetMemSize(int slot, void* megabits)
{
    if (!CARDProbe(slot)) return kNoCard;
    *(U16*)megabits = s.card.Megabits();
    return kReady;
}
int CARDFreeBlocks(int slot, int* bytes, int* files)
{
    int usable = Usable(slot);
    if (usable) return usable;
    if (bytes) *bytes = s.card.FreeBlocks() * CardImage::kBlockSize;
    if (files) *files = s.card.FreeFiles();
    return kReady;
}

int CARDOpen(int slot, const char* name, void* file)
{
    ((CardFile*)file)->chan = -1;
    int usable = Usable(slot);
    if (usable) return usable;
    int number = s.card.Find(name, kGame);
    return number < 0 ? (int)kNoFile : OpenFile(number, slot, file);
}
void CARDClose(void* file) { ((CardFile*)file)->chan = -1; }
int CARDCreate(int slot, const char* name, unsigned size, void* file)
{
    int usable = Usable(slot);
    if (usable) return usable;
    if (strlen(name) > 32) return kNameTooLong;
    if (!size || size % CardImage::kBlockSize) return kFatal;
    if (s.card.Find(name, kGame) >= 0) return kExists;
    if (!s.card.FreeFiles()) return kNoEntry;
    CardEntry entry = { name, kGame, 0, 4, Now(), 0xFFFFFFFF, 0xFFFFFFFF, 0, 1, size / CardImage::kBlockSize };     // 4: may be copied and moved
    int number = s.card.Create(entry);
    if (number < 0) return kNoSpace;
    Change();
    return OpenFile(number, slot, file);
}
int CARDDelete(int slot, const char* name)
{
    int usable = Usable(slot);
    if (usable) return usable;
    int number = s.card.Find(name, kGame);
    if (number < 0) return kNoFile;
    s.card.Delete(number);
    Change();
    return Store() ? kReady : kIoError;
}

int CARDRead(void* file, void* to, int length, int offset)
{
    const CardFile* f = (const CardFile*)file;
    int result = Place(f, length, offset, 0x200);
    if (!result) s.card.Read(f->fileNo, to, length, offset);
    return result;
}
// The game writes a save from the front to the back, and looks at the results of these calls only, not at those of closing. So with the end of the file the whole save
// goes to the disk. What does not reach the end is stored when the card is let go.
int CARDWrite(void* file, void* from, int length, int offset)
{
    const CardFile* f = (const CardFile*)file;
    int result = Place(f, length, offset, CardImage::kBlockSize);
    if (result) return result;
    s.card.Write(f->fileNo, from, length, offset);
    CardEntry entry = s.card.Get(f->fileNo);
    entry.time = Now();
    s.card.Set(f->fileNo, entry);
    Change();
    if ((unsigned)(offset + length) < entry.blocks * CardImage::kBlockSize) return kReady;
    return Store() ? kReady : kIoError;
}

// The places of the banner and the icons in the file are left out: only the console's own menu asks for them.
int CARDGetStatus(int slot, int file, void* status)
{
    int usable = Usable(slot);
    if (usable) return usable;
    if (!s.card.Has(file)) return kNoFile;
    CardEntry e = s.card.Get(file);
    Status* to = (Status*)status;
    memset(to, 0, sizeof(*to));
    memcpy(to->name, e.name.data(), e.name.size());
    to->length = e.blocks * CardImage::kBlockSize;
    to->time = e.time;
    memcpy(to->game, e.game.data(), 4);
    memcpy(to->company, e.game.data() + 4, 2);
    to->bannerFormat = e.bannerFormat;
    to->iconAddress = e.iconAddress;
    to->iconFormat = e.iconFormat;
    to->iconSpeed = e.iconSpeed;
    to->commentAddress = e.commentAddress;
    memset(to->offsets, 0xFF, sizeof(to->offsets));
    return kReady;
}
int CARDSetStatus(int slot, int file, void* status)
{
    int usable = Usable(slot);
    if (usable) return usable;
    if (!s.card.Has(file)) return kNoFile;
    const Status* from = (const Status*)status;
    CardEntry e = s.card.Get(file);
    e.bannerFormat = from->bannerFormat;
    e.iconAddress = from->iconAddress;
    e.iconFormat = from->iconFormat;
    e.iconSpeed = from->iconSpeed;
    e.commentAddress = from->commentAddress;
    e.time = Now();
    s.card.Set(file, e);
    Change();
    return kReady;
}
}
