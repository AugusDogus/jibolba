#include "window.h"
#include "input.h"
#include "screen.h"
#include "stops.h"
#include <aurora/aurora.h>
#include <aurora/event.h>
#include <aurora/gfx.h>
#include <aurora/gfx.hpp>
#include <aurora/input.hpp>
#include <aurora/webgpu.hpp>
#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <deque>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#ifdef __linux__
#include <pthread.h>
#endif

namespace {
SDL_Window* sWindow;                    // 0: headless
std::vector<void (*)(const SDL_Event&)> sOnEvent;
std::vector<void (*)(bool)> sOnRest;
void (*sOnQuit)();
void (*sOnFullScreen)(bool);
std::atomic<bool> sBackground;          // of a phone or a console
bool sAuroraPaused;
bool sIsWayland;                        // it does not say "minimized", only "nothing of the window can be seen now"
float sShape;                           // of the window, once it is asked for; 0: done
bool sResting;                          // as the others were told
struct Action { int wait; std::string what; };         // milliseconds after the one before was done
std::deque<Action> sActions;
Uint64 sActed;

// A picture without tearing needs a place where the next one can wait. "Mailbox" replaces the one that waits, so the drawing thread never stands still, not even
// when nobody takes pictures from a covered window. Without it the pictures queue up for the screen ("fifo").
void ChooseQueue()
{
    wgpu::Adapter adapter = aurora::gfx::device().GetAdapter();
    aurora_enable_vsync(false);
    for (int i = 0; i < 2; i++) {       // the driver's answer may change while Dawn asks for it: a second try, as in gx_main::Start
        wgpu::Surface surface = aurora::webgpu::create_window_surface(adapter.GetInstance(), sWindow, "question");
        wgpu::SurfaceCapabilities can;
        if (!surface || surface.GetCapabilities(adapter, &can) != wgpu::Status::Success) continue;
        if (aurora::webgpu::select_present_mode(can) == wgpu::PresentMode::Mailbox) return;
        break;
    }
    aurora_enable_vsync(true);
}

// Windows and macOS take the icon out of the program's file or its folder, in the size that they need. On X11 and Wayland the window brings it along.
const uint8_t kIcon[] = {               // assets/icon.ico: a list of PNG files
#include "icon.inc"
};
void SetIcon()
{
    auto number = [](const uint8_t* at) { return at[0] | at[1] << 8 | at[2] << 16 | at[3] << 24; };
    for (const uint8_t* entry = kIcon + 6; entry < kIcon + 6 + 16 * kIcon[4]; entry += 16) {
        if (entry[0] != 128) continue;  // pixels; the desktop makes it smaller
        SDL_Surface* picture = SDL_LoadPNG_IO(SDL_IOFromConstMem(kIcon + number(entry + 12), number(entry + 8)), true);
        // Some Wayland desktops do not let a window do this. They take the icon of the entry in the menu, if there is one.
        if (picture && !SDL_SetWindowIcon(sWindow, picture)) SDL_ClearError();
        SDL_DestroySurface(picture);
    }
}

// Called at once, on any thread: a phone takes the graphics card away as soon as this returns.
bool SDLCALL Watch(void*, SDL_Event* event)
{
    switch (event->type) {
    case SDL_EVENT_WILL_ENTER_BACKGROUND:
        sBackground = true;
        gx_main::WaitUntilDrawn();
        break;
    case SDL_EVENT_DID_ENTER_FOREGROUND:
        sBackground = false;
        break;
    case SDL_EVENT_TERMINATING:
        if (sOnQuit) sOnQuit();
        break;
    }
    return true;
}

void Handle(const SDL_Event& event)
{
    if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat &&
        (event.key.scancode == SDL_SCANCODE_F11 || (event.key.scancode == SDL_SCANCODE_RETURN && (event.key.mod & SDL_KMOD_ALT)))) {
        bool on = !window::IsFullScreen();
        window::SetFullScreen(on);
        if (sOnFullScreen) sOnFullScreen(on);
        return;
    }
    for (auto function : sOnEvent) function(event);
}

void Push(Uint32 type, SDL_Scancode key = SDL_SCANCODE_UNKNOWN)
{
    SDL_Event event = {};
    event.type = type;
    event.window.windowID = SDL_GetWindowID(sWindow);
    if (key) { event.key.scancode = key; event.key.down = true; }
    SDL_PushEvent(&event);
}
bool Do(const std::string& what, bool now)
{
    int width, height;
    if (what == "full-screen") { if (now) Push(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_F11); }
    else if (what == "minimize") { if (now) SDL_MinimizeWindow(sWindow); }
    else if (what == "restore") { if (now) SDL_RestoreWindow(sWindow); }
    else if (what == "hide") { if (now) SDL_HideWindow(sWindow); }
    else if (what == "show") { if (now) SDL_ShowWindow(sWindow); }
    else if (what == "background") { if (now) Push(SDL_EVENT_WILL_ENTER_BACKGROUND); }
    else if (what == "foreground") { if (now) Push(SDL_EVENT_DID_ENTER_FOREGROUND); }
    else if (what == "close") { if (now) Push(SDL_EVENT_WINDOW_CLOSE_REQUESTED); }
    else if (what == "touch") {
        SDL_Event event = {};
        event.type = SDL_EVENT_FINGER_DOWN;
        event.tfinger.fingerID = 1;
        event.tfinger.windowID = SDL_GetWindowID(sWindow);
        event.tfinger.x = 0.2f;
        event.tfinger.y = 0.7f;
        if (now) SDL_PushEvent(&event);
    }
    else if (sscanf(what.c_str(), "%dx%d", &width, &height) == 2) { if (now) SDL_SetWindowSize(sWindow, width, height); }
    else return false;
    return true;
}
void DoActions()
{
    while (!sActions.empty() && SDL_GetTicks() >= sActed + sActions.front().wait) {
        std::string what = sActions.front().what;
        sActions.pop_front();
        Do(what, true);
        sActed = SDL_GetTicks();
        // Aurora waits for an event while the window is hidden, so there has to be one.
        if (!sActions.empty()) SDL_AddTimer(sActions.front().wait + 1, [](void*, SDL_TimerID, Uint32) -> Uint32 { Push(SDL_EVENT_USER); return 0; }, nullptr);
    }
}

// As high as the window is now, unless the screen is too narrow for that.
void TakeShape()
{
    float shape = sShape;
    sShape = 0;
    int width, height;
    SDL_Rect room;
    if (!sWindow || window::IsFullScreen() || (SDL_GetWindowFlags(sWindow) & SDL_WINDOW_MAXIMIZED) || !SDL_GetWindowSize(sWindow, &width, &height)) return;
    int wanted = (int)(height * shape + 0.5f);
    if (SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(sWindow), &room) && wanted > room.w) {
        wanted = room.w;
        height = (int)(wanted / shape + 0.5f);
    }
    if (wanted != width) SDL_SetWindowSize(sWindow, wanted, height);
}

void TellRest()
{
    if (window::IsResting() == sResting) return;
    sResting = !sResting;
    for (auto function : sOnRest) function(sResting);
}
}

namespace window {

bool Open(const gx_main::Settings& settings)
{
    // Xlib ends the program with exit() when the X server is gone. The destructors of the game's objects and of the graphics library would wait for each other then.
    atexit([] { _Exit(1); });
    if (!gx_main::Start(settings)) return false;
#ifdef __linux__
    pthread_setname_np(pthread_self(), "jibolba");      // the name of the first thread is that of the program for `killall` and the system's monitor; Aurora has made it "Main thread"
#endif
    sWindow = aurora_get_window();
    if (!sWindow) return true;
    ChooseQueue();
    sIsWayland = !strcmp(SDL_GetCurrentVideoDriver(), "wayland");
    if (sIsWayland || !strcmp(SDL_GetCurrentVideoDriver(), "x11")) SetIcon();
    gx_main::Show();
    screen::Watch(sWindow);
    gx_main::BeforeShown([] {
        stops::WatchDrawing();
        screen::BeforePicture();
    });
    SDL_AddEventWatch(Watch, nullptr);
    // While the mouse turns the view the pointer belongs to the game. Where there is nothing to point at it is out of sight, in a menu it is always seen, and
    // elsewhere for two seconds after its last move.
    (void)aurora::input::register_layer({ .label = "the game", .onEvent = [](const aurora::input::InputEvent&, void*) { return aurora::input::EventResult::Pass; },
        .pointerMode = [](void*) { return input::CatchesPointer() ? aurora::input::PointerMode::Relative : input::HidesPointer() ? aurora::input::PointerMode::Hidden
            : input::ShowsPointer() ? aurora::input::PointerMode::Visible : aurora::input::PointerMode::AutoHide; } });
    return true;
}

void Close()
{
    if (sWindow) {
        SDL_RemoveEventWatch(Watch, nullptr);
        screen::Watch(nullptr);
    }
    sWindow = nullptr;
    gx_main::Stop();
}

void SetFullScreen(bool on)
{
    if (sWindow && !SDL_SetWindowFullscreen(sWindow, on)) fprintf(stderr, "The window cannot %s full screen: %s\n", on ? "go to" : "leave", SDL_GetError());
}
void SetShape(float aspect) { sShape = aspect; }
bool IsFullScreen() { return sWindow && (SDL_GetWindowFlags(sWindow) & SDL_WINDOW_FULLSCREEN); }

bool Act(const std::string& what)
{
    int wait = 0;
    for (size_t at = 0; at < what.size(); ) {
        size_t end = std::min(what.find('+', at), what.size());
        std::string word = what.substr(at, end - at);
        if (word.find_first_not_of("0123456789") == std::string::npos) wait = atoi(word.c_str());
        else if (!Do(word, false)) return false;
        else { sActions.push_back({ wait, word }); wait = 0; }
        at = end + 1;
    }
    return true;
}

void Update()
{
    DoActions();
    for (const AuroraEvent* e = aurora_update(); e && e->type != AURORA_NONE; e++) {
        switch (e->type) {
        case AURORA_EXIT: if (sOnQuit) sOnQuit(); break;
        case AURORA_PAUSED: sAuroraPaused = true; break;
        case AURORA_UNPAUSED: sAuroraPaused = false; break;
        case AURORA_SDL_EVENT: Handle(e->sdl); break;
        default: break;
        }
    }
    if (sShape) TakeShape();
    TellRest();
}

bool IsResting()
{
    if (!sWindow) return false;
    SDL_WindowFlags gone = SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN;
    if (sIsWayland) gone |= SDL_WINDOW_OCCLUDED;
    return sBackground || sAuroraPaused || (SDL_GetWindowFlags(sWindow) & gone);
}

void Rest()
{
    do {
        SDL_WaitEventTimeout(nullptr, sActions.empty() ? 100 : 10);
        Update();
    } while (IsResting());
}

void OnEvent(void (*function)(const SDL_Event&)) { sOnEvent.push_back(function); }
void OnRest(void (*function)(bool)) { sOnRest.push_back(function); }
void OnQuit(void (*function)()) { sOnQuit = function; }
void OnFullScreen(void (*function)(bool)) { sOnFullScreen = function; }
}
