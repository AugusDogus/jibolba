// The settings of the Options menu in the player's program.
#include "game/functions.h"
#include "game/level.h"
#include "game/menu.h"
#include "game/world.h"
#include "input.h"
#include "options/options.h"
#include "player_options.h"
#include "port/main_menu_wheel.h"
#include "sdk/os_system.h"
#include "sdk/os_thread.h"
#include "shortcuts.h"
#include "start/app.h"
#include "window.h"
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

extern "C" void Gfx__SetPictureShape(float aspect);        // game/graphics/video.cpp

namespace {
template <input::Action action> void SetKeyOf(const char* key) { input::SetKey(action, key); }

void SetMouse(const char*)      // two settings for one function
{
    input::SetMouse((float)atof(options::Get("mouse_speed")), !strcmp(options::Get("mouse_invert"), "on"));
}

void ProvideInput()
{
    options::Provide("rumble", [](const char* strength) { input::SetRumble(atof(strength)); });     // 0 for "off"
    options::Provide("mouse_speed", SetMouse);
    options::Provide("mouse_invert", SetMouse);
    options::Provide("key_jump", SetKeyOf<input::kJump>);
    options::Provide("key_attack", SetKeyOf<input::kAttack>);
    options::Provide("key_throw", SetKeyOf<input::kThrow>);
    options::Provide("key_use", SetKeyOf<input::kUse>);
    options::Provide("key_power", SetKeyOf<input::kPower>);
    options::Provide("key_weapon", SetKeyOf<input::kWeapon>);
    options::Provide("key_ready", SetKeyOf<input::kReady>);
    options::Provide("key_pause", SetKeyOf<input::kPause>);
    options::Provide("key_careful", SetKeyOf<input::kCareful>);
    options::Provide("key_forward", SetKeyOf<input::kForward>);
    options::Provide("key_back", SetKeyOf<input::kBack>);
    options::Provide("key_left", SetKeyOf<input::kGoLeft>);
    options::Provide("key_right", SetKeyOf<input::kGoRight>);
    options::Provide("key_view_up", SetKeyOf<input::kViewUp>);
    options::Provide("key_view_down", SetKeyOf<input::kViewDown>);
    options::Provide("key_view_left", SetKeyOf<input::kViewLeft>);
    options::Provide("key_view_right", SetKeyOf<input::kViewRight>);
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
    options::Provide("main_menu", [](const char* value) { MainMenuWheel__Want(!strcmp(value, "list")); });
    sQuit = quit;
    options::Provide("quit", [](const char*) { Threads__OnHostStack(sQuit); });
    // The game's own screen changes this one.
    gStereo = settings.Get("sound") == "stereo";
    gOnStereo = [](bool stereo) { app::PlayerSettings().Set("sound", stereo ? "stereo" : "mono"); };
    window::OnEvent(Shortcuts__OnEvent);
    options::ShowPages();
}
