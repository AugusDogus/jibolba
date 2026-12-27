#include "window.h"
#include <aurora/aurora.h>
#include <aurora/event.h>
#include <aurora/gfx.h>
#include <aurora/gfx.hpp>
#include <aurora/webgpu.hpp>
#include <SDL3/SDL.h>
#include <atomic>
#include <stdio.h>
#include <vector>

namespace {
SDL_Window* sWindow;                    // 0: headless
std::vector<void (*)(const SDL_Event&)> sOnEvent;
std::vector<void (*)(bool)> sOnRest;
void (*sOnQuit)();
void (*sOnFullScreen)(bool);
std::atomic<bool> sBackground;          // of a phone or a console
bool sAuroraPaused;
bool sResting;                          // as the others were told

// A picture without tearing needs a place where the next one can wait. "Mailbox" replaces the one that waits, so the drawing thread never stands still, not even
// when nobody takes pictures from a covered window. Without it the pictures queue up for the screen ("fifo").
void ChooseQueue()
{
    wgpu::Adapter adapter = aurora::gfx::device().GetAdapter();
    wgpu::Surface surface = aurora::webgpu::create_window_surface(adapter.GetInstance(), sWindow, "question");
    wgpu::SurfaceCapabilities can;
    aurora_enable_vsync(false);
    if (!surface || surface.GetCapabilities(adapter, &can) != wgpu::Status::Success || aurora::webgpu::select_present_mode(can) != wgpu::PresentMode::Mailbox)
        aurora_enable_vsync(true);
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
    if (!gx_main::Start(settings)) return false;
    sWindow = aurora_get_window();
    if (!sWindow) return true;
    ChooseQueue();
    SDL_AddEventWatch(Watch, nullptr);
    return true;
}

void Close()
{
    if (sWindow) SDL_RemoveEventWatch(Watch, nullptr);
    sWindow = nullptr;
    gx_main::Stop();
}

void SetFullScreen(bool on)
{
    if (sWindow && !SDL_SetWindowFullscreen(sWindow, on)) fprintf(stderr, "The window cannot %s full screen: %s\n", on ? "go to" : "leave", SDL_GetError());
}
bool IsFullScreen() { return sWindow && (SDL_GetWindowFlags(sWindow) & SDL_WINDOW_FULLSCREEN); }

void Update()
{
    for (const AuroraEvent* e = aurora_update(); e && e->type != AURORA_NONE; e++) {
        switch (e->type) {
        case AURORA_EXIT: if (sOnQuit) sOnQuit(); break;
        case AURORA_PAUSED: sAuroraPaused = true; break;
        case AURORA_UNPAUSED: sAuroraPaused = false; break;
        case AURORA_SDL_EVENT: Handle(e->sdl); break;
        default: break;
        }
    }
    TellRest();
}

bool IsResting() { return sWindow && (sBackground || sAuroraPaused || (SDL_GetWindowFlags(sWindow) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN))); }

void Rest()
{
    do {
        SDL_WaitEventTimeout(nullptr, 100);
        Update();
    } while (IsResting());
}

void OnEvent(void (*function)(const SDL_Event&)) { sOnEvent.push_back(function); }
void OnRest(void (*function)(bool)) { sOnRest.push_back(function); }
void OnQuit(void (*function)()) { sOnQuit = function; }
void OnFullScreen(void (*function)(bool)) { sOnFullScreen = function; }
}
