// The main menu with six equal places: when it is there, whose pictures it has, and where its parts lie. The game's side is MainMenu (src/game/menus/main_menu*.cpp).
#include "game/functions.h"
#include "game/gfx.h"
#include "hints.h"
#include "picture_maker.h"
#include "port/main_menu_ring.h"
#include "port/main_menu_wheel.h"
#include "ring_pictures.h"

bool gHostMainMenu;
bool gHostMainMenuSeen;

namespace {
// The images of frontend.dbl that the pictures are made of, and in whose place they are shown.
enum { kImages = 9, kLeftHalf = 0, kRightHalf = 1, kRing = 2 };
const int kStoneImages[ring::kRows][2] = { { 7, 8 }, { 5, 6 }, { 3, 4 } };          // blue, purple, red; normal and lit
const unsigned kExpected = 0x31FFEF55;         // of the dots of all but the ring, on the disc that this port is for

int sTextures[kImages];                         // 0: no main menu is loaded
bool sFits, sHasChanged;

std::vector<HostPicture> List(const ring::Pictures& p)     // of all images but the ring
{
    std::vector<HostPicture> list(kImages);
    list[kLeftHalf] = Host(p.wall);
    list[kRightHalf] = Host(p.frame);
    for (int row = 0; row < ring::kRows; row++) for (int lit = 0; lit < 2; lit++) list[kStoneImages[row][lit]] = Host(p.stones[row][lit]);
    list.erase(list.begin() + kRing);
    return list;
}
typedef PictureMaker<ring::Console, ring::Pictures> RingMaker;
RingMaker& Maker() { static auto* maker = new RingMaker(ring::Make, List); return *maker; }         // the program leaves by _exit, while its thread may still be at work
const ring::Pictures& Now() { return *Maker().Now(); }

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
    sFits = false;
    Maker().Use(0, {});
    if (!textures || !gHostMainMenu) return;
    auto console = std::make_shared<ring::Console>();
    sFits = Read(console.get());
    if (!sFits) return;
    std::vector<int> shownIn;
    for (int i = 0; i < kImages; i++) if (i != kRing) shownIn.push_back(sTextures[i]);
    Maker().Use(console, shownIn);
    sHasChanged = true;
    if (!MainMenuWheel__IsShown()) Maker().Begin();
}

void MainMenuRing__BeforePicture()
{
    // Both menus have the same textures.
    if (MainMenuWheel__IsShown()) Maker().Detach();
    MainMenuWheel__BeforePicture();
    if (!MainMenuWheel__IsShown()) Maker().Attach();
}

int MainMenuRing__IsOn() { return sFits && !MainMenuWheel__IsShown(); }

void MainMenuRing__Finish()
{
    gHostMainMenuSeen = true;
    Maker().Begin();
    if (!Maker().Now()) sHasChanged |= Maker().Take(true);
}

int MainMenuRing__Update()
{
    if (sFits && !MainMenuWheel__IsWanted()) Maker().Begin();
    if (!MainMenuRing__IsOn()) return 0;
    sHasChanged |= Maker().Take(false);
    static int width;
    const bool has = Maker().Now() && (sHasChanged || width != PICTURE_WIDTH);
    if (has) sHasChanged = false;
    width = PICTURE_WIDTH;
    return has;
}
int MainMenuRing__IsWideEnough() { return Now().width >= PICTURE_WIDTH; }

RingPlace MainMenuRing__WallPlace() { return PlaceOf(Now().wall.area); }
RingPlace MainMenuRing__FramePlace() { return PlaceOf(Now().frame.area); }
RingPlace MainMenuRing__StonePlace(int entry)
{
    RingPlace place = PlaceOf(Now().stones[RowOf(entry)][0].area);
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
    const float beside = fminf((Now().width - ring::kNarrowest) * 0.5f, 107.0f);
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
