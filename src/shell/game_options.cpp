// The settings of the Options menu in the player's program.
#include "game/functions.h"
#include "game/level.h"
#include "game/menu.h"
#include "game/world.h"
#include "input.h"
#include "options/options.h"
#include "player_options.h"
#include "sdk/os_system.h"
#include "sdk/os_thread.h"
#include "shortcuts.h"
#include "start/app.h"
#include "window.h"
#include <stdio.h>
#include <math.h>
#include <stdlib.h>

extern "C" void Gfx__SetPictureShape(float aspect);        // game/graphics/video.cpp

namespace {
template <input::Control control> void SetKeyOf(const char* key) { input::SetKey(control, key); }

// Escape goes one step back: START where the game pauses or goes on, B in every other menu.
input::Control Escape()
{
    if (!gWorld || !gWorld->hud) return input::kStart;              // logos and movies
    const PauseMenu& hud = *gWorld->hud;
    const bool inLevel = gWorld->setup->state == SETUP_LEVEL;
    return inLevel && (hud.pauseList.isOpen || !hud.messageOpen) ? input::kStart : input::kB;
}

void ProvideInput()
{
    options::Provide("rumble", [](const char* strength) { input::SetRumble(atof(strength)); });     // 0 for "off"
    options::Provide("key_a", SetKeyOf<input::kA>);
    options::Provide("key_b", SetKeyOf<input::kB>);
    options::Provide("key_x", SetKeyOf<input::kX>);
    options::Provide("key_y", SetKeyOf<input::kY>);
    options::Provide("key_l", SetKeyOf<input::kL>);
    options::Provide("key_r", SetKeyOf<input::kR>);
    options::Provide("key_z", SetKeyOf<input::kZ>);
    options::Provide("key_start", SetKeyOf<input::kStart>);
    options::Provide("key_walk_up", SetKeyOf<input::kStickUp>);
    options::Provide("key_walk_down", SetKeyOf<input::kStickDown>);
    options::Provide("key_walk_left", SetKeyOf<input::kStickLeft>);
    options::Provide("key_walk_right", SetKeyOf<input::kStickRight>);
    options::Provide("key_look_up", SetKeyOf<input::kCUp>);
    options::Provide("key_look_down", SetKeyOf<input::kCDown>);
    options::Provide("key_look_left", SetKeyOf<input::kCLeft>);
    options::Provide("key_look_right", SetKeyOf<input::kCRight>);
    input::OnEscape(Escape);
    input::OnKeyA([] { return gWorld && gWorld->setup->state == SETUP_TITLE; });
    options::ProvideKeys([](bool on) { input::CatchKey(on ? options::Key : 0); });
}

bool sFullScreen;
void (*sQuit)();
}

void PlayerOptions__Start(void (*quit)())
{
    Settings& settings = app::PlayerSettings();
    for (const std::string& key : Settings::Keys()) {
        options::SetDefault(key.c_str(), settings.Standard(key).c_str());
        options::Load(key.c_str(), settings.Get(key).c_str());          // the store has a few that are not in the menu
    }
    options::OnKeep([](const char* key, const char* value) { app::PlayerSettings().Set(key, value); });

    ProvideInput();
    // The window belongs to the stack of the host; the menu is on one of the game.
    sFullScreen = window::IsFullScreen();
    options::Provide("fullscreen", [](const char* value) {
        const bool on = value[1] == 'n';
        if (on == sFullScreen) return;
        sFullScreen = on;
        Threads__OnHostStack([] { window::SetFullScreen(sFullScreen); });
    });
    window::OnFullScreen([](bool on) {
        sFullScreen = on;                                               // it is done already
        options::Set("fullscreen", on ? "on" : "off");
    });
    options::Provide("aspect", [](const char* shape) {
        float across, down;
        if (sscanf(shape, "%f:%f", &across, &down) != 2 || !(across > 0) || !(down > 0)) return;
        Gfx__SetPictureShape(across / down);
        window::SetShape(fmaxf(across / down, 4 / 3.0f));
    });
    sQuit = quit;
    options::Provide("quit", [](const char*) { Threads__OnHostStack(sQuit); });
    // The game's own screen changes this one.
    gStereo = settings.Get("sound") == "stereo";
    gOnStereo = [](bool stereo) { app::PlayerSettings().Set("sound", stereo ? "stereo" : "mono"); };
    window::OnEvent(Shortcuts__OnEvent);
    options::ShowPages();
}
