#include "game/functions.h"
#include "game/dinky_hud.h"
#include "game/engine.h"
#include "game/files.h"
#include "game/level.h"
#include "game/menu.h"
#include "game/texture.h"
#include "game/world.h"
#include "button_pictures.h"
#include "lost_message.h"
#include "port/hints.h"
#include "port/sdk.h"
#include "sdk/input_tape.h"
#include <ctype.h>
#include <math.h>
#include <string.h>

using namespace hints;

namespace {
Source sSource;

// The pictures of the console's buttons and sticks among the gadgets of the menus. A stick is four keys on a keyboard, up first; a controller has one as well.
struct Gadget {
    int image;
    Control control;
    bool isStick;
    int texture;            // 0: not loaded yet
    const HostPicture* picture;
};
Gadget sGadgets[] = { { kGadgetA, kA }, { kGadgetB, kB }, { kGadgetX, kX }, { kGadgetY, kY }, { kGadgetL, kL }, { kGadgetR, kR }, { kGadgetZ, kZ },
    { kGadgetStick, kUp, true }, { kGadgetControlStick, kStickUp, true } };
const void* sDatabase;

bool AreTwo() { return gWorld && (gLevels[gWorld->setup->level].flags & LEVEL_DINKY_GAME) && gGame->twoPlayers; }

// The one the hints are for: in a game for two whoever has opened the menu, else the first player.
int Reader() { return AreTwo() && gGame->menuDevice > 0 ? gGame->menuDevice : 0; }

const HostPicture* PictureFor(const Gadget& g, Family family, int player)
{
    if (family == kConsole || (g.isStick && family != kKeyboard)) return 0;
    if (!g.isStick) return PictureOf(family, sSource.name(player, g.control));
    std::string names[4];
    for (int i = 0; i < 4; i++) names[i] = sSource.name(player, Control(g.control + i));
    return PictureOfKeys(names);
}

// ---- A lost controller ----

std::string sShown;             // both lines of the message

unsigned LostPlayers() { return sSource.lost ? sSource.lost() & (AreTwo() ? 3 : 1) : 0; }

// The conditions under which PauseMenu::PollInput opens the menu on START, and no cutscene, which goes on without a player.
bool CanPause()
{
    if (!gWorld || !gWorld->hud || !gGame || gWorld->setup->state != SETUP_LEVEL || gWorld->setup->level == LEVEL_D_TMPL) return false;
    const PauseMenu& hud = *gWorld->hud;
    return !hud.messageOpen && !hud.pauseList.isOpen && !gDinkyModalShown && gTime.mode != Clock::kPaused && !Fade__IsActive(0) && !Fade__IsFadedOut(0)
        && !(gGame->cutscenePlayer->flags & (CUTSCENE_RUNNING | CUTSCENE_WAITS_FOR_SOUND));
}
}

namespace hints {
void Use(const Source& source) { sSource = source; }

void PressPause(PadState* pads)
{
    enum { kHeld = 4, kStartButton = 0x1000 };      // readings: the game looks at every second one or less often
    static unsigned done;                           // the players for whom START was pressed
    static int held, port;
    const unsigned lost = LostPlayers();
    done &= lost;
    if (!held && lost & ~done && CanPause()) {
        done = lost;
        held = kHeld;
        // Whoever presses START in a game for two has the menu, so not the one without a controller, if the other one has his.
        port = AreTwo() && lost == 1 ? 1 : 0;
        if (AreTwo() && pads[port].error) port ^= 1;
    }
    if (!held) return;
    held--;
    pads[port] = PadState();
    pads[port].button = kStartButton;
}

int PicturesShown()
{
    int count = 0;
    for (const Gadget& g : sGadgets) count += g.picture != 0;
    return count;
}
const char* Message() { return sShown.c_str(); }
}

extern "C" {
void Hints__FindPictures(DatabaseFile* gadgets)
{
    sDatabase = gadgets;
    TextureSet* set = gadgets ? (TextureSet*)dblFindSection(kChunkTextures, "1000", gadgets, 0) : 0;
    if (!set && gadgets) set = (TextureSet*)dblFindSection(kChunkTextures86, "1000", gadgets, 0);
    for (Gadget& g : sGadgets) {
        // As MenuItem::RebuildSprites finds the texture of an image; each of these has one part.
        const int index = set && set->partCount ? set->parts[g.image].texture : g.image;
        g.texture = set && index < (int)set->count ? TextureSet__GetTexture(set, index) : 0;
    }
}

void Hints__BeforePicture()
{
    if (!sSource.family) return;
    const int player = Reader();
    const Family family = sSource.family(player);
    for (Gadget& g : sGadgets) {
        if (!g.texture) continue;
        g.picture = PictureFor(g, family, player);
        TexBind__SetPicture(g.texture, g.picture);
    }
}

void Hints__FitCorners(const MenuItem* item, Vec3f* corners)
{
    if (!sDatabase || item->props.textures != sDatabase) return;
    const Gadget* gadget = 0;
    for (const Gadget& g : sGadgets) if (g.image == (int)item->props.image && g.picture) gadget = &g;
    if (!gadget) return;
    const float width = (item->props.width ? item->props.width : item->props.imageWidth) * item->props.scale.x;     // as MenuItem::GetCorners
    const float height = (item->props.height ? item->props.height : item->props.imageHeight) * item->props.scale.y;
    if (!(width > 0) || !(height > 0)) return;
    // The images of L, R and Z are larger than the others, and "Control Information" makes them wide.
    const float size = fminf(fminf(width, height), 34.0f), partX = size / width, partY = size / height;
    const Vec3f from = corners[0], right = corners[1] - from, down = corners[3] - from;     // an item is a parallelogram
    const float left = 0.5f - partX * 0.5f, top = 0.5f - partY * 0.5f;
    corners[0] = from + right * left + down * top;
    corners[1] = corners[0] + right * partX;
    corners[2] = corners[1] + down * partY;
    corners[3] = corners[0] + down * partY;
}

const char* Hints__StartText()
{
    static std::string text;
    text = "Press START";
    if (!sSource.family || sSource.family(0) == kConsole) return text.c_str();
    std::string name = sSource.name(0, kStart);
    if (name.empty()) return text.c_str();
    if (name == "+") name = "Plus";
    for (char& c : name) c = (char)toupper((unsigned char)c);
    text = "Press " + name;
    return text.c_str();
}

const char* Hints__Text(const char* text)
{
    static std::string changed;
    const char kStick[] = "the Control Stick";
    const char* place = strstr(text, kStick);
    if (!place || !sSource.family) return text;
    const Family family = sSource.family(0);
    if (family == kConsole) return text;
    std::string name;
    if (family == kKeyboard) for (int i = 0; i < 4; i++) name += (i == 0 ? "" : i == 3 ? " and " : ", ") + sSource.name(0, Control(kStickUp + i));
    else name = "the " + sSource.name(0, kStickUp);
    changed = std::string(text, place) + name + (place + sizeof(kStick) - 1);
    return changed.c_str();
}

const char* Hints__WithoutSigns(const char* text)
{
    static std::string changed;
    if (!PicturesShown()) return text;
    changed = text;
    for (char& c : changed) if (strchr("^*+@{}[]", c)) c = ' ';
    return changed.c_str();
}

void Hints__UpdateMessage()
{
    const unsigned lost = LostPlayers();
    if (!lost) { Hints__DeleteMessage(); return; }
    const int player = lost & 1 ? 0 : 1;
    std::string title = "Controller disconnected";
    if (AreTwo()) title = lost == 3 ? "Both controllers disconnected" : player ? "Controller of player 2 disconnected" : "Controller of player 1 disconnected";
    const std::string text = sSource.keyboard(player) ? "Connect it again, or play on with the keyboard" : "Connect it again, or press a button on another one";
    if (sShown == title + "\n" + text) return;
    sShown = title + "\n" + text;
    lost_message::Show(title.c_str(), text.c_str());
}

void Hints__DeleteMessage()
{
    lost_message::Delete();
    sShown.clear();
}
}
