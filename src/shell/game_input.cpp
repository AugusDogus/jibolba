// The ports of input.h behind the game's PADRead.
#include "game/functions.h"
#include "game/actor_types.h"
#include "game/avatar.h"
#include "game/avatar_modes.h"
#include "game/gfx.h"
#include "game/dinky_hud.h"
#include "game/level.h"
#include "game/main_menu.h"
#include "game/menu.h"
#include "game/world.h"
#include "game_hints.h"
#include "input.h"
#include "options/hints.h"
#include "options/options.h"
#include "port/main_menu_ring.h"
#include "port/menu_pointer.h"
#include "port/options.h"
#include "sdk/bink.h"
#include "sdk/pad.h"
#include <algorithm>
#include <stdlib.h>

namespace {
// input::Control counts the buttons in the order of the bits in PadState::button, which leaves out bit 7.
unsigned PadButtons(unsigned buttons)
{
    static_assert(input::kLeft == 0 && input::kL == 6 && input::kA == 7 && input::kStart == 11);
    return (buttons & 0x7F) | (buttons & 0xF80) << 1;
}

using namespace input;

int sLooks[kPorts][2];          // of the last reading
PadPoint sPoint;

// Where a player on foot, or on something else, is.
Where PlayingAt(const CAvatar* avatar)
{
    if (!avatar) return kFoot;
    switch (avatar->mode) {
    case AVATAR_MODE_BOARD: return kBoard;
    case AVATAR_MODE_FLOAT: return kRiver;
    case AVATAR_MODE_MOUNT: {
        AvatarModeMount* mount = (AvatarModeMount*)(AvatarMode*)avatar->modes[AVATAR_MODE_MOUNT];
        if (AvatarModeMount__IsCatapult(mount)) return kCatapult;
        const CSimple* mover = AvatarModeMount__GetMover(mount);
        return mover && mover->actorType == ACTOR_POWERCANNON ? kCannon : kFoot;
    }
    case AVATAR_MODE_ROAM: {
        const AvatarModeRoam& roam = *(AvatarModeRoam*)(AvatarMode*)avatar->modes[AVATAR_MODE_ROAM];
        const AvatarRoamState* state = roam.state;
        return state == &roam.flea ? kFlea : state == &roam.look ? kTelescope : kFoot;
    }
    default: return kFoot;
    }
}

// Where he will be when the menu closes. These levels are only about one thing, and begin before he has it.
Where PlayingAfter(Where play, int level)
{
    if (level == LEVEL_D_TMPL) return kMenu;        // all of it is one
    if (play != kFoot) return play;
    return level == LEVEL_D_FLEA ? kFlea : level == LEVEL_D_PULT || level == LEVEL_ST1N4 ? kCatapult : kFoot;
}

Place Sideways(Place place)
{
    place.wheelUp = kLeft;
    place.wheelDown = kRight;
    return place;
}

Place FindMenu()
{
    if (!Movies__Progress().path.empty()) return { kElsewhere, kElsewhere, kB };        // the main menu shows some as well
    if (!gWorld || !gWorld->hud) {
        return { MenuPointer__IsShown() ? kMenu : kElsewhere, kElsewhere, kB };         // the message about the saved games at the start
    }
    PauseMenu& hud = *gWorld->hud;
    const GameSetup& setup = *gWorld->setup;
    if (setup.state == SETUP_TITLE && !OptionsMenu__IsAsking()) return { kTitle, kTitle, kB };
    if (setup.state != SETUP_LEVEL || setup.level == LEVEL_INTRO) {       // also while the main menu fades on the way into a level, or its hints would name other keys
        Place place = { kMenu, kMenu, kB };
        if (gGame->menuScreen == kScreenMain && gWorld->mainMenu && gWorld->mainMenu->IsVisible() && MainMenuRing__IsOn()) {
            // The wheel goes round the ring, to each of the six entries: down with the hands of a clock. By RingEntry
            static const Control kOn[kRingEntries] = { kRight, kDown, kUp, kDown, kUp, kLeft }, kBack[kRingEntries] = { kDown, kLeft, kDown, kUp, kRight, kUp };
            const int entry = gWorld->mainMenu->list.GetItemIndex(gWorld->mainMenu->list.GetSelected());
            place.wheelDown = kOn[entry];
            place.wheelUp = kBack[entry];
        }
        return place;
    }
    const int port = KeyboardPort();
    const Where now = PlayingAt(gWorld->GetPlayer(port > 0 && (U32)port < setup.numPlayers ? port : 0)), play = PlayingAfter(now, setup.level);
    const bool isTemple = setup.level == LEVEL_D_TMPL;
    const Control backInPlay = isTemple ? kY : kB;
    if (hud.alchemy.IsOpen()) {
        Place place = { .now = kMenu, .play = play, .back = kY };
        return hud.alchemy.mixing ? place : Sideways(place);
    }
    if (hud.pauseList.isOpen) return { kMenu, play, kStart };
    // Whatever takes A or B in place of the player on the screen. What is only shown for a while does not.
    if (hud.messageOpen || hud.warpDialog.isOpen) return { kMenu, play, kB, backInPlay };
    if (hud.continueBox.isOpen || gDinkyModalShown) return { .now = kMenu, .play = play, .back = kB, .backInPlay = backInPlay, .goesOn = true };       // a page that tells something before a game
    if (isTemple) return Sideways({ .now = kMenu, .play = play, .back = backInPlay, .backInPlay = backInPlay });
    return { now, gDinkyMenu && gDinkyMenu->back ? play : now, kB };         // the page before a Dinky Game says what the buttons will do
}
Place FindPlace()
{
    Place place = FindMenu();
    place.shape = (float)PICTURE_WIDTH / (float)gDisplay.height;
    return place;
}
}

void input::Connect()
{
    static_assert((int)input::kPorts == (int)InputTape::kPorts);
    gPadSource = [](PadState* pads) {
        Port ports[kPorts];
        Read(ports);
        sPoint = PadPoint();
        for (int i = 0; i < kPorts; i++) {
            const Port& p = ports[i];
            sLooks[i][0] = p.lookX;
            sLooks[i][1] = p.lookY;
            if (const int did = p.moved * PadPoint::kMoved | p.clicked * PadPoint::kClicked | p.held * PadPoint::kHeld)
                sPoint = { (S16)p.pointX, (S16)p.pointY, (U8)did, (U8)i, p.beside };
            pads[i] = PadState();
            if (!p.connected) { pads[i].error = -1; continue; }
            pads[i].button = PadButtons(p.buttons);
            pads[i].stickX = p.stickX;
            pads[i].stickY = p.stickY;
            pads[i].cStickX = p.cX;
            pads[i].cStickY = p.cY;
            pads[i].triggerL = p.triggerL;
            pads[i].triggerR = p.triggerR;
        }
        hints::PressPause(pads);
    };
    gLookSource = [](PadLook* looks) {
        auto limited = [](int units) { return (S16)std::clamp(units, -0x7FFF, 0x7FFF); };       // half a turn in a retrace
        for (int i = 0; i < kPorts; i++) looks[i] = { limited(sLooks[i][0]), limited(sLooks[i][1]) };
    };
    gPointSource = [](PadPoint* point) { *point = sPoint; };
    gPadMotors = SetMotors;
    OnPlace(FindPlace);
    GameHints__Start();
    options::Provide("keyboard", [](const char* player) { SetKeyboardPort(atoi(player) - 1); });
}
