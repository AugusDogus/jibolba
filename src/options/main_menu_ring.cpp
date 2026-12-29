// The main menu with six equal places: when it is there, whose pictures it has, and where its parts lie. The game's side is MainMenu (src/game/menus/main_menu*.cpp).
#include "game/functions.h"
#include "game/gfx.h"
#include "hints.h"
#include "port/main_menu_ring.h"
#include "port/sdk.h"
#include "ring_pictures.h"
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>

bool gHostMainMenu;
bool gHostMainMenuSeen;

namespace {
// The images of frontend.dbl that the pictures are made of, and in whose place they are shown.
enum { kImages = 9, kLeftHalf = 0, kRightHalf = 1, kRing = 2 };
const int kStoneImages[ring::kRows][2] = { { 7, 8 }, { 5, 6 }, { 3, 4 } };          // blue, purple, red; normal and lit
const unsigned kExpected = 0x31FFEF55;         // of the dots of all but the ring, on the disc that this port is for

struct Shown {                                  // stays where it is as long as a picture may still be drawn from it
    ring::Pictures pictures;
    HostPicture host[kImages];
};

int sTextures[kImages];                         // 0: no main menu is loaded
bool sFits;
bool sIsAttached, sHasChanged;
std::unique_ptr<Shown> sShown, sLast;           // now, and before a change of the picture's shape

struct Work {                                   // for the thread
    std::mutex mutex;
    std::condition_variable news;
    std::shared_ptr<const ring::Console> console;
    std::unique_ptr<Shown> made;
    int width;                                  // that is being made, 0: nothing
};
Work& TheWork() { static Work* work = new Work(); return *work; }           // the program leaves by _exit, while the thread may still be at work

HostPicture Host(const ring::Picture& p) { return { p.width, p.height, p.levels, p.dots.data(), p.dots.data() }; }

void Make(std::shared_ptr<const ring::Console> console, int width)
{
    auto shown = std::make_unique<Shown>();
    shown->pictures = ring::Make(*console, width);
    const ring::Pictures& p = shown->pictures;
    shown->host[kLeftHalf] = Host(p.wall);
    shown->host[kRightHalf] = Host(p.frame);
    for (int row = 0; row < ring::kRows; row++) for (int lit = 0; lit < 2; lit++) shown->host[kStoneImages[row][lit]] = Host(p.stones[row][lit]);
    Work& work = TheWork();
    { std::lock_guard lock(work.mutex); work.made = std::move(shown); }
    work.news.notify_one();
}

// Begins to make the pictures for the present shape, if there are none and nothing else is being made.
void Begin()
{
    Work& work = TheWork();
    std::lock_guard lock(work.mutex);
    if (work.width || !work.console || (sShown && sShown->pictures.width == PICTURE_WIDTH)) return;
    work.width = PICTURE_WIDTH;
    std::thread(Make, work.console, work.width).detach();
}

void Take(bool waits)
{
    Work& work = TheWork();
    std::unique_lock lock(work.mutex);
    if (!work.width || (sShown && !sIsAttached)) return;        // no other ones before these were drawn, because the ones before them are given up then
    if (waits) work.news.wait(lock, [&] { return work.made != 0; });
    if (!work.made) return;
    sLast = std::move(sShown);
    sShown = std::move(work.made);
    work.width = 0;
    sIsAttached = false;
    sHasChanged = true;
}

// The console's pictures as numbers. false: this disc has others
bool Read(ring::Console* console)
{
    using namespace ring;
    unsigned sum = 2166136261u;                 // FNV-1a
    std::vector<unsigned char> bytes;
    const auto read = [&](int image, int width, int height, const auto& to) {
        bytes.resize((size_t)width * height * 4);
        if (!TexBind__ReadDots(sTextures[image], width, height, bytes.data())) return false;
        for (unsigned char b : bytes) sum = (sum ^ b) * 16777619u;
        for (int i = 0; i < width * height; i++) to(i) = { bytes[4 * i] / 255.0f, bytes[4 * i + 1] / 255.0f, bytes[4 * i + 2] / 255.0f, bytes[4 * i + 3] / 255.0f };
        return true;
    };
    console->painting.resize(kPaintingWidth * kPaintingHeight);
    constexpr int kHalf = kPaintingWidth / 2;
    for (int half = 0; half < 2; half++) if (!read(half, kHalf, kPaintingHeight, [&](int i) -> ring::Dot& { return console->painting[i / kHalf * kPaintingWidth + half * kHalf + i % kHalf]; })) return false;
    std::vector<ring::Dot>* const stones[kRows] = { console->blue, console->purple, console->red };
    for (int row = 0; row < kRows; row++) for (int lit = 0; lit < 2; lit++) {
        std::vector<ring::Dot>& stone = stones[row][lit];
        stone.resize(kStoneWidth * kStoneHeight);
        if (!read(kStoneImages[row][lit], kStoneWidth, kStoneHeight, [&](int i) -> ring::Dot& { return stone[i]; })) return false;
    }
    return sum == kExpected;
}

RingPlace PlaceOf(const ring::Area& a) { return { a.left, a.top, a.width, a.height }; }
ring::Row RowOf(int entry) { return ring::Row(entry / 2); }
bool IsRight(int entry) { return entry & 1; }
}

extern "C" {
void MainMenuRing__Prepare(void* textures)
{
    for (int i = 0; i < kImages; i++) sTextures[i] = textures && gHostMainMenu ? hints::TextureOf((DatabaseFile*)textures, i) : 0;
    sFits = sIsAttached = false;
    if (!textures || !gHostMainMenu) return;
    auto console = std::make_shared<ring::Console>();
    sFits = Read(console.get());
    if (!sFits) return;
    { std::lock_guard lock(TheWork().mutex); TheWork().console = console; }
    sHasChanged = true;
    Begin();
}

void MainMenuRing__BeforePicture()
{
    if (!sFits || !sShown || sIsAttached) return;
    for (int i = 0; i < kImages; i++) if (i != kRing) TexBind__SetPicture(sTextures[i], &sShown->host[i]);
    sIsAttached = true;
}

int MainMenuRing__IsOn() { return sFits; }

void MainMenuRing__Finish()
{
    gHostMainMenuSeen = true;
    if (!sShown) Take(true);
}

int MainMenuRing__Update()
{
    if (!sFits) return 0;
    Take(false);
    Begin();
    static int width;
    const bool has = sShown && (sHasChanged || width != PICTURE_WIDTH);
    if (has) sHasChanged = false;
    width = PICTURE_WIDTH;
    return has;
}
int MainMenuRing__IsWideEnough() { return sShown->pictures.width >= PICTURE_WIDTH; }

RingPlace MainMenuRing__WallPlace() { return PlaceOf(sShown->pictures.wall.area); }
RingPlace MainMenuRing__FramePlace() { return PlaceOf(sShown->pictures.frame.area); }
RingPlace MainMenuRing__StonePlace(int entry)
{
    RingPlace place = PlaceOf(sShown->pictures.stones[RowOf(entry)][0].area);
    if (IsRight(entry)) place.left = 2 * ring::kAxis - place.left - place.width;
    return place;
}

F32 MainMenuRing__StoneEnd(int entry)
{
    const float end = ring::EndOfStone(RowOf(entry));
    return IsRight(entry) ? 2 * ring::kAxis - end : end;
}

Vec2f MainMenuRing__TextPlace(int entry)
{
    // The two short words in the middle have the stone up to the frame for themselves. In a wide picture they stand a little further out.
    const float beside = fminf((sShown->pictures.width - ring::kNarrowest) * 0.5f, 107.0f);
    static const float kDown[ring::kRows] = { 71, 222, 373 };
    const float x = RowOf(entry) == ring::kMiddle ? 66 - 22 * beside / 107 : 113;
    Vec2f place;
    place.Set(IsRight(entry) ? 2 * ring::kAxis - x : x, kDown[RowOf(entry)]);
    return place;
}

int MainMenuRing__IsAt(int entry, F32 x, F32 y) { return ring::IsAtStone(RowOf(entry), IsRight(entry), x, y); }

int MainMenuRing__Neighbour(int entry, int right, int down)
{
    const int column = (entry & 1) + right, row = entry / 2 + down;
    return column < 0 || column > 1 || row < 0 || row >= ring::kRows ? -1 : row * 2 + column;
}
}
