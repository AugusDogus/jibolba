// The textures of the main menu as a list (port/main_menu_wheel.h): what they are made of, when they are made and when they are shown.
#include "game/functions.h"
#include "hints.h"
#include "picture_maker.h"
#include "port/main_menu_wheel.h"
#include "wheel_pictures.h"
#include <algorithm>
#include <iterator>

namespace {
using painting::Dot;
static_assert((int)kWheelEntries == (int)wheel::kEntries);

// In whose place the pictures are shown: the images of frontend.dbl up to the last stone, and the logo, which is the only image of titlescr.dbl.
enum { kFrontImages = kWheelFirstStoneImage + kWheelEntries, kLogo = kFrontImages, kImages };
const unsigned kExpected = 0xAA7704B8;                   // the sum of the dots that they are made of, on the disc that this port is for

std::vector<HostPicture> List(const wheel::Pictures& p)
{
    std::vector<HostPicture> list = { Host(p.wheel), Host(p.frame), Host(p.crystal) };
    for (const painting::Picture& stone : p.stones) list.push_back(Host(stone));
    list.push_back(Host(p.logo));
    return list;
}
typedef PictureMaker<wheel::Console, wheel::Pictures> WheelMaker;
WheelMaker& Maker() { static auto* maker = new WheelMaker(wheel::Make, List); return *maker; }      // the program leaves by _exit, while its thread may still be at work

bool sIsWanted, sIsShown, sIsOther;             // sIsOther: this disc has other textures
void* sFrontend;                                // frontend.dbl, 0: no main menu is loaded

// The console's pictures as numbers. false: this disc has others
bool Read(const std::vector<int>& textures, wheel::Console* console)
{
    unsigned sum = 2166136261u;                 // FNV-1a
    std::vector<unsigned char> bytes;
    const auto read = [&](int image, int width, int height, std::vector<Dot>& to, int rowLength = 0, int first = 0) {
        if (!rowLength) rowLength = width;
        bytes.resize((size_t)width * height * 4);
        if (!TexBind__ReadDots(textures[image], width, height, bytes.data())) return false;
        for (unsigned char b : bytes) sum = (sum ^ b) * 16777619u;
        to.resize((size_t)rowLength * height);
        for (int i = 0; i < width * height; i++) to[(size_t)(i / width) * rowLength + first + i % width] = { bytes[4 * i] / 255.0f, bytes[4 * i + 1] / 255.0f, bytes[4 * i + 2] / 255.0f, bytes[4 * i + 3] / 255.0f };
        return true;
    };
    constexpr int kHalf = wheel::kPaintingSize / 2;
    for (int half = 0; half < 2; half++) if (!read(half, kHalf, wheel::kPaintingSize, console->painting, wheel::kPaintingSize, half * kHalf)) return false;
    if (!read(kWheelCrystalImage, wheel::kCrystalSize, wheel::kCrystalSize, console->crystal)) return false;
    static const int kStones[3][2] = { { 7, 8 }, { 5, 6 }, { 3, 4 } };      // blue, purple, red; normal and lit
    for (int colour = 0; colour < 3; colour++) for (int lit = 0; lit < 2; lit++) if (!read(kStones[colour][lit], wheel::kStoneWidth, wheel::kStoneHeight, console->stones[colour][lit])) return false;
    if (!read(kLogo, wheel::kLogoWidth, wheel::kLogoHeight, console->logo)) return false;
    if (sum != kExpected) printf("The main menu as a list needs other textures than this disc has (%08X), so the ring stays.\n", sum);
    return sum == kExpected;
}

// Begins to make the pictures if there is a main menu, the player wants this one, and they are not there for the present shape.
void Begin()
{
    if (!sFrontend || !sIsWanted || sIsOther) return;
    if (!Maker().IsUsed()) {
        std::vector<int> textures;
        for (int i = 0; i < kFrontImages; i++) textures.push_back(hints::TextureOf((DatabaseFile*)sFrontend, i));
        textures.push_back(hints::TextureOf((DatabaseFile*)MainMenuWheel__LogoTextures(), 0));
        auto console = std::make_shared<wheel::Console>();
        if (!Read(textures, console.get())) { sIsOther = true; return; }
        Maker().Use(console, textures);
    }
    Maker().Begin();
}

WheelPlace PlaceOf(const painting::Area& a) { return { a.left, a.top, a.width, a.height }; }
}

extern "C" {
void* MainMenuWheel__LogoTextures() { return (void*)dblLoad("shell\\titlescr.dbl", 0, 0); }

void MainMenuWheel__Want(int on)
{
    sIsWanted = on;
    Begin();
}

int MainMenuWheel__IsSet() { return sIsWanted; }

void MainMenuWheel__Prepare(void* textures)
{
    sFrontend = textures;
    Maker().Use(0, {});
    sIsShown = sIsWanted;                       // the logo of the title screen is the same one
    Begin();
}

int MainMenuWheel__IsWanted() { return sIsWanted && Maker().IsUsed(); }

int MainMenuWheel__IsShown() { return sIsShown && Maker().IsUsed(); }

void MainMenuWheel__Show(int on)
{
    sIsShown = on;
    if (on) Begin();
}

int MainMenuWheel__IsReady() { return sIsShown && Maker().IsAttached(); }

void MainMenuWheel__BeforePicture()
{
    if (!Maker().IsUsed()) return;
    if (!sIsShown) { Maker().Detach(); return; }
    Begin();
    Maker().Take(false);
    Maker().Attach();
}

void MainMenuWheel__GetPlaces(WheelPlaces* places)
{
    const wheel::Pictures* now = Maker().Now();
    const int width = now ? now->width : PICTURE_WIDTH;
    const wheel::Place middle = wheel::MiddleOfWheel(width);
    if (now) {
        places->wheel = PlaceOf(now->wheel.area);
        places->frame = PlaceOf(now->frame.area);
    }
    places->logo = PlaceOf(wheel::LogoArea(PICTURE_WIDTH));
    places->middleX = middle.x;
    places->middleY = middle.y;
    places->crystal = wheel::kCrystalWidth;
    places->push = wheel::kPush;
    for (int i = 0; i < kWheelEntries; i++) {
        const wheel::Place text = wheel::TextPlace(i, width);
        places->entries[i] = { PlaceOf(wheel::StoneArea(i, width)), text.x, text.y, wheel::AngleTo(i, width) };
    }
}

int MainMenuWheel__IsAtStone(int entry, int isLit, F32 x, F32 y)
{
    return wheel::IsAtStone(entry, isLit, x, y, PICTURE_WIDTH);     // not from the pictures: when a thread has made them must not decide what a click does
}
}
