// The start of the player's program (src/shell/start) without a window: settings file, folders, lock, and the way to the disc image with a player who
// answers from a list.
//   start_test IMAGE FOLDER [PACKED]     FOLDER must be empty; PACKED is the same disc as .rvz or another packed kind
#include "sdk/disc_image.h"
#include "sdk/dvd.h"
#include "shell/start/app.h"
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>
#include <deque>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

namespace {
int sBad, sChecks;
void Check(bool good, const char* what, int line)
{
    sChecks++;
    if (good) return;
    sBad++;
    printf("BAD  line %d: %s\n", line, what);
}
#define CHECK(condition) Check(condition, #condition, __LINE__)

std::string sFolder;
std::string Read(const std::string& path)
{
    size_t size;
    char* data = (char*)SDL_LoadFile(path.c_str(), &size);
    std::string text = data ? std::string(data, size) : "(no file)";
    SDL_free(data);
    return text;
}
void Write(const std::string& path, const std::string& text) { CHECK(SDL_SaveFile(path.c_str(), text.data(), text.size())); }
bool Has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }

void TestSettings()
{
    const std::string file = sFolder + "/a.conf", older = sFolder + "/older.conf";
    for (const std::string& key : Settings::Keys()) {
        Settings s;
        CHECK(Settings::IsAllowed(key, s.Standard(key)));
        CHECK(s.Get(key) == s.Standard(key));
    }
    {
        Settings s;
        s.Open(file);
        CHECK(Has(Read(file), "msaa = 4                # 1, 4: smooth edges\n"));
        std::string told;
        s.OnChange([&](const std::string& key, const std::string& value) { told += key + "=" + value + ";"; });
        CHECK(s.Set("msaa", "1") && s.Set("aspect", "16:9") && s.Set("disc", "/games/#1/Tak 2.rvz"));
        CHECK(!s.Set("msaa", "3") && !s.Set("no_such_key", "1") && !s.Set("disc", "/games/a #b.iso") && !s.Set("disc", "a\nb") && !s.Set("bloom", "2") && !s.Set("bloom", "0,5"));
        CHECK(told == "msaa=1;aspect=16:9;disc=/games/#1/Tak 2.rvz;");
        CHECK(Has(Read(file), "msaa = 1                # 1, 4: smooth edges\n"));
        CHECK(s.SetForThisRun("sound", "mono") && s.Get("sound") == "mono" && Has(Read(file), "sound = stereo "));
        CHECK(s.Set("sound", "mono") && Has(Read(file), "sound = mono "));
        int w = 0, h = 0;
        CHECK(s.Size("aspect", &w, &h) && w == 16 && h == 9 && s.Size("window", &w, &h) && w >= 640 && !s.Size("msaa", &w, &h));
        CHECK(s.Number("bloom") > 0.399 && s.Number("bloom") < 0.401 && s.Number("colour") > 0.599 && s.Number("colour") < 0.601);
        CHECK(s.Set("bloom", "off") && s.Number("bloom") == 0 && !s.IsOn("fullscreen"));
    }
    {
        Settings s;
        s.Open(file);
        CHECK(s.Get("msaa") == "1" && s.Get("disc") == "/games/#1/Tak 2.rvz" && s.Get("sound") == "mono");
    }
    // What a player writes: Windows' ends of lines, no comment, wrong values, unknown keys, a key twice.
    Write(file, "\xEF\xBB\xBF# mine\r\nmsaa=1\r\n  bloom  =  lots # of it\r\nwindow = 100x100\r\ncheats = on\r\nnonsense\r\nlighting = original\r\nlighting = pixel");
    {
        Settings s;
        s.Open(file);
        CHECK(s.Get("msaa") == "1" && s.Get("bloom") == s.Standard("bloom") && s.Get("window") == s.Standard("window") && s.Get("lighting") == "original");
        CHECK(s.Set("bloom", "0.2") && s.Set("movies", "off"));
        CHECK(Read(file) == "# mine\nmsaa=1\nbloom = 0.2      # of it\nwindow = 100x100\ncheats = on\nnonsense\nlighting = original\nlighting = pixel\nmovies = off\n");
    }
    Write(older, "# Tak 2: settings\ndisc = /old/tak2.iso\nresolution = 3   # x\nmsaa = 7\nkeyboard = 2\n");
    SDL_RemovePath(file.c_str());
    {
        Settings s;
        s.Open(file, older);
        CHECK(s.Get("disc") == "/old/tak2.iso" && s.Get("resolution") == "3" && s.Get("msaa") == s.Standard("msaa") && s.Get("keyboard") == "2");
        CHECK(!Has(Read(file), "Tak 2: settings") && s.Set("disc", "") && s.Get("disc").empty());
    }
    {
        Settings s;                                     // it already has a file: the older one does not count any more
        s.Open(file, older);
        CHECK(s.Get("disc").empty());
    }
    // Version 0.1 had a key for each button of the console. Its lines give place to the new ones, once; everything else stays.
    Write(file, "# mine\nmsaa = 1\nkey_a = Space           # jump\nkey_b = Left Shift\nkey_start = Return\nkey_walk_up = W\nkey_look_right = L\nshow_fps = on\n# the end\n");
    {
        Settings s;
        s.Open(file);
        const std::string text = Read(file);
        CHECK(!text.compare(0, 34, "# mine\nmsaa = 1\nmouse_speed = 0.5 ") && Has(text, "\nkey_view_right = L\nshow_fps = on\n# the end\n") && !Has(text, "key_a ") && !Has(text, "key_walk"));
        CHECK(s.Get("key_jump") == "Space" && s.Get("key_attack") == "Mouse Left" && s.Get("key_power") == "Left Shift" && s.Get("mouse_speed") == "0.5" && s.Get("mouse_invert") == "off");
        CHECK(s.Set("key_attack", "Wheel Up") && !s.Set("key_attack", "Mouse 6") && !s.Set("key_attack", "Escape"));
    }
    {
        Settings s;
        const std::string before = Read(file);
        s.Open(file);
        CHECK(Read(file) == before && s.Get("key_attack") == "Wheel Up" && s.Get("msaa") == "1");
    }
    SDL_RemovePath(file.c_str());
    Settings nowhere;
    nowhere.Open(sFolder + "/no such folder/a.conf");
    CHECK(nowhere.Set("msaa", "1") && nowhere.Get("msaa") == "1");
    SDL_RemovePath(file.c_str());
    SDL_RemovePath(older.c_str());
}

// ---- The player ----
struct Answer { const char* asked; int button; std::string file, problem; };      // what the question has to contain; what is picked after button 0
std::deque<Answer> sAnswers;
int Ask(const std::string& text, const std::vector<std::string>& buttons)
{
    if (sAnswers.empty() || !Has(text, sAnswers.front().asked)) {
        printf("BAD  not expected: %s [%s]\n", text.c_str(), buttons.front().c_str());
        sBad++;
        return (int)buttons.size() - 1;
    }
    sChecks++;
    const int button = sAnswers.front().button;
    if (button || buttons.size() == 1) sAnswers.pop_front();
    return button;
}
bool Pick(std::string* path, std::string* problem)
{
    *path = sAnswers.front().file;
    *problem = sAnswers.front().problem;
    sAnswers.pop_front();
    return !path->empty();
}
bool Find(const std::deque<Answer>& answers, const std::string& fromCommandLine = "")
{
    sAnswers = answers;
    bool found = app::FindDisc(fromCommandLine, true);
    CHECK(sAnswers.empty());
    return found;
}

void TestDisc(const std::string& image, const std::string& packed)
{
    Settings& s = app::PlayerSettings();
    const std::string wrong = sFolder + "/other.iso", beside = app::Folders().player + "/Tak2.ISO";
    std::string head(0x440, '\0');
    head.replace(0, 6, "GALE01");
    head.replace(0x1C, 4, "\xC2\x33\x9F\x3D");
    head.replace(0x20, 9, "Some Game");
    Write(wrong, head);

    CHECK(s.Get("disc") == image);                      // Start got it from the command line
    CHECK(Find({}));
    CHECK(s.Set("disc", ""));
    CHECK(!Find({ { "needs your own disc image", 1 } }) && s.Get("disc").empty());
    CHECK(!Find({ { "needs your own disc image", 0 }, { "needs your own disc image", 1 } }));       // the dialog was closed without a file
    CHECK(Find({ { "needs your own disc image", 0, wrong }, { "is another disc (Some Game, GALE01)", 0, sFolder }, { "is not there or cannot be read", 0, image } }) && s.Get("disc") == image);
    CHECK(Find({}));
    CHECK(s.Set("disc", sFolder + "/gone.iso"));
    CHECK(Find({ { "gone.iso is not there", 0, image } }) && s.Get("disc") == image);
    CHECK(s.Set("disc", ""));
    CHECK(!Find({ { "needs your own", 0, "", "no portal" }, { "Put it into this folder", 0 } }));
    CHECK(!Find({ { "is another disc", 0 } }, wrong) && s.Get("disc").empty());

    // An image in the folder where the app looks: a wrong one is named, a right one is used without a question and without being written down.
    const std::string bad = app::Folders().player + "/a.iso";
    Write(bad, "nothing");
    CHECK(!Find({ { "a.iso is not a GameCube disc image", 1 } }));
#ifndef _WIN32
    CHECK(!symlink(image.c_str(), beside.c_str()));
    CHECK(Find({}) && s.Get("disc").empty());
    SDL_RemovePath(beside.c_str());
#endif
    SDL_RemovePath(bad.c_str());

    SDL_RemovePath(wrong.c_str());
    if (packed.empty()) return;
    CHECK(Find({ { "needs your own", 0, packed } }) && s.Get("disc") == packed);
}

// ---- Packed images ----
unsigned long long HashOfFiles(int every)
{
    unsigned long long h = 1469598103934665603ull;
    for (size_t i = 0; i < Disc__Names().size(); i += every) {
        const std::vector<char> data = Disc__Read(Disc__Names()[i]);
        h = (h ^ data.size()) * 1099511628211ull;
        for (size_t k = 0; k + 8 <= data.size(); k += 8) {
            unsigned long long word;
            memcpy(&word, &data[k], 8);
            h = (h ^ word) * 1099511628211ull;
            h ^= h >> 29;
        }
    }
    return h;
}

std::unique_ptr<DiscImage> (*sOpen)(const std::string&);
long long sSpoiled = -1, sLength = -1;          // one byte that is another, and where the file ends
unsigned char sBits;
struct SpoiledFile : DiscImage {
    std::unique_ptr<DiscImage> file;
    long long Size() override { return sLength >= 0 ? sLength : file->Size(); }
    bool Read(void* to, long long offset, size_t size) override
    {
        if (offset + (long long)size > Size() || !file->Read(to, offset, size)) return false;
        if (sSpoiled >= offset && sSpoiled < offset + (long long)size) ((unsigned char*)to)[sSpoiled - offset] ^= sBits;
        return true;
    }
};
std::unique_ptr<DiscImage> OpenSpoiled(const std::string& path)
{
    std::unique_ptr<DiscImage> file = sOpen(path);
    if (!file) return file;
    SpoiledFile* spoiled = new SpoiledFile;
    spoiled->file = std::move(file);
    return std::unique_ptr<DiscImage>(spoiled);
}

// A damaged packed image may be refused, and what cannot be unpacked is no file, but nothing may crash.
void TestPacked(const std::string& image, const std::string& packed, int rounds)
{
    CHECK(Disc__TryOpen(image.c_str()).empty());
    const unsigned long long begin = SDL_GetTicks(), files = HashOfFiles(1), middle = SDL_GetTicks();
    CHECK(Disc__TryOpen(packed.c_str()).empty() && HashOfFiles(1) == files);
    printf("all files of the disc: %llu ms, packed %llu ms\n", middle - begin, (unsigned long long)SDL_GetTicks() - middle);

    sOpen = gOpenFile;
    const long long length = sOpen(packed)->Size();
    gOpenFile = OpenSpoiled;
    for (long long end : { 100ll, 5000ll, length / 2, length - (1 << 20) }) {
        sLength = end;
        const std::string problem = Disc__TryOpen(packed.c_str());
        printf("cut at %lld: %s\n", end, problem.c_str());
        CHECK(!problem.empty());
    }
    sLength = -1;
    unsigned seed = 1;
    auto next = [&] { seed = seed * 1103515245u + 12345u; return seed >> 8 & 0xFFFF; };
    int refused = 0;
    for (int i = 0; i < rounds; i++) {
        sSpoiled = i % 2 ? next() % 0x400 : (((long long)next() << 16 | next()) % (i % 4 ? length : 1 << 20));
        sBits = 1 << next() % 8;
        if (Disc__TryOpen(packed.c_str()).empty()) HashOfFiles(400);
        else refused++;
    }
    printf("%d of %d damaged images refused\n", refused, rounds);
    sSpoiled = -1;
    gOpenFile = sOpen;
}

// The first memory card is a copy of the older app's; later that one does not count any more.
void TestCard()
{
    const std::string older = sFolder + "/older.raw", file = app::Folders().player + "/card/MemoryCardA.USA.raw";
    CHECK(app::OlderCard().empty());                    // the program was started with --folder
    CHECK(app::CardFile() == file && !SDL_GetPathInfo(file.c_str(), 0) && app::CardFile(older) == file && !SDL_GetPathInfo(file.c_str(), 0));
    Write(older, "the older card");
    CHECK(app::CardFile(older) == file && Read(file) == "the older card" && Read(older) == "the older card" && !SDL_GetPathInfo((file + ".new").c_str(), 0));
    Write(older, "changed");
    CHECK(app::CardFile(older) == file && Read(file) == "the older card");
}
}

int main(int argc, char** argv)
{
    setvbuf(stdout, 0, _IONBF, 0);
    std::vector<std::string> given = platform::Arguments(argc, argv);
    if (given.size() != 2 && given.size() != 3) { fprintf(stderr, "usage: start_test IMAGE FOLDER [PACKED]\n"); return 2; }
    const std::string image = given[0];
    sFolder = given[1];
    app::gDialogs = { Ask, Pick };
    TestSettings();

    // Start reads the command line itself, and on Windows that is the one of this program. So the test tells it what it would find there.
    const std::string folder = sFolder + "/player";
    std::vector<std::string> rest;
    int code = -1;
    CHECK(app::Start({ "--verbose", "--folder", folder, "--disc", image, "--set", "sound=mono", "--tape", "x" }, &rest, &code) && code == 0);
    CHECK(rest == (std::vector<std::string>{ "--tape", "x" }));
    CHECK(app::PlayerSettings().Get("sound") == "mono" && Has(Read(folder + "/settings.conf"), "sound = stereo"));
    CHECK(SDL_GetPathInfo((folder + "/cache").c_str(), 0));
    CHECK(!platform::LockFile(folder + "/lock"));        // a second handle is like a second program
    TestCard();
    TestDisc(image, given.size() == 3 ? given[2] : "");
    if (given.size() == 3) TestPacked(image, given[2], 200);
    printf("%d checks, %d faults\n", sChecks, sBad);
    app::End(sBad ? 1 : 0);
}
