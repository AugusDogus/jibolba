#include "screen.h"
#include <SDL3/SDL_loadso.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_video.h>
#include <atomic>
#include <mutex>
#include <stdint.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#include <dwmapi.h>
#endif

namespace {
screen::Refresh sLast;
bool sIsNew;
screen::Counts sCounts;

#ifdef SDL_PLATFORM_LINUX
// The protocol "presentation time" of Wayland. The library is the one that SDL has loaded; what is declared here are the parts of its interface that never change.
extern "C" {
struct wl_interface;
struct wl_message { const char *name, *signature; const wl_interface** types; };
struct wl_interface { const char* name; int version, requests; const wl_message* request; int events; const wl_message* event; };
}
struct Library {
    void* (*create_queue)(void* display);
    void* (*create_wrapper)(void* proxy);
    void (*wrapper_destroy)(void* wrapper);
    void (*set_queue)(void* proxy, void* queue);
    void* (*construct)(void* proxy, uint32_t request, const wl_interface* interface, ...);
    int (*add_listener)(void* proxy, void (**functions)(), void* data);
    void (*destroy)(void* proxy);
    int (*roundtrip)(void* display, void* queue);
    int (*dispatch)(void* display, void* queue);
    const wl_interface* registry;
} sWayland;

const wl_interface* sNoTypes[7];
const wl_message kFeedbackEvents[] = { { "sync_output", "o", sNoTypes }, { "presented", "uuuuuuu", sNoTypes }, { "discarded", "", sNoTypes } };
const wl_interface kFeedback = { "wp_presentation_feedback", 1, 0, 0, 3, kFeedbackEvents };
const wl_interface* sFeedbackTypes[] = { 0, &kFeedback };
const wl_message kPresentationRequests[] = { { "destroy", "", sNoTypes }, { "feedback", "on", sFeedbackTypes } }, kPresentationEvents[] = { { "clock_id", "u", sNoTypes } };
const wl_interface kPresentation = { "wp_presentation", 1, 2, kPresentationRequests, 1, kPresentationEvents };

void *sDisplay, *sQueue, *sPresentation;
std::atomic<void*> sSurface;
uint32_t sClock;

template <class F> void (*Plain(F function))() { return (void (*)())function; }

void OnSync(void*, void*, void*) {}
void OnPresented(void*, void* feedback, uint32_t high, uint32_t low, uint32_t nanoseconds, uint32_t refresh, uint32_t, uint32_t, uint32_t)
{
    sLast = { ((long long)high << 32 | low) * 1000000000 + nanoseconds, refresh };
    sIsNew = true;
    sCounts.seen++;
    sWayland.destroy(feedback);
}
void OnDiscarded(void*, void* feedback)
{
    sCounts.unseen++;
    sWayland.destroy(feedback);
}
void (*sFeedbackListener[])() = { Plain(OnSync), Plain(OnPresented), Plain(OnDiscarded) };

void OnClock(void*, void*, uint32_t clock) { sClock = clock; }
void (*sPresentationListener[])() = { Plain(OnClock) };

void OnGlobal(void*, void* registry, uint32_t name, const char* interface, uint32_t)
{
    if (sPresentation || strcmp(interface, kPresentation.name)) return;
    sPresentation = sWayland.construct(registry, 0, &kPresentation, name, kPresentation.name, 1u, (void*)0);
    if (sPresentation) sWayland.add_listener(sPresentation, sPresentationListener, 0);
}
void OnGlobalRemove(void*, void*, uint32_t) {}
void (*sRegistryListener[])() = { Plain(OnGlobal), Plain(OnGlobalRemove) };

bool Load()
{
    SDL_SharedObject* library = SDL_LoadObject("libwayland-client.so.0");
    if (!library) return false;
    bool all = true;
    auto load = [&](auto& function, const char* name) { all &= (function = (std::remove_reference_t<decltype(function)>)SDL_LoadFunction(library, name)) != 0; };
    load(sWayland.create_queue, "wl_display_create_queue");
    load(sWayland.create_wrapper, "wl_proxy_create_wrapper");
    load(sWayland.wrapper_destroy, "wl_proxy_wrapper_destroy");
    load(sWayland.set_queue, "wl_proxy_set_queue");
    load(sWayland.construct, "wl_proxy_marshal_constructor");
    load(sWayland.add_listener, "wl_proxy_add_listener");
    load(sWayland.destroy, "wl_proxy_destroy");
    load(sWayland.roundtrip, "wl_display_roundtrip_queue");
    load(sWayland.dispatch, "wl_display_dispatch_queue_pending");
    load(sWayland.registry, "wl_registry_interface");
    return all;
}

void Start(SDL_Window* window)
{
    const SDL_PropertiesID properties = SDL_GetWindowProperties(window);
    sDisplay = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, 0);
    void* surface = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, 0);
    if (!sDisplay || !surface || !Load()) return;
    sQueue = sWayland.create_queue(sDisplay);
    void* wrapper = sWayland.create_wrapper(sDisplay);
    if (!sQueue || !wrapper) return;
    sWayland.set_queue(wrapper, sQueue);
    void* registry = sWayland.construct(wrapper, 1, sWayland.registry, (void*)0);
    sWayland.wrapper_destroy(wrapper);
    if (!registry) return;
    sWayland.add_listener(registry, sRegistryListener, 0);
    sWayland.roundtrip(sDisplay, sQueue);
    sWayland.roundtrip(sDisplay, sQueue);
    const uint32_t kMonotonic = 1;      // the steady clock of C++
    if (sPresentation && sClock == kMonotonic) sSurface = surface;
}
void Ask() { if (sSurface) sWayland.dispatch(sDisplay, sQueue); }

#elif defined(_WIN32)
HRESULT (WINAPI* sTiming)(HWND, DWM_TIMING_INFO*);

void Start(SDL_Window*)
{
    if (SDL_SharedObject* library = SDL_LoadObject("dwmapi.dll")) sTiming = (decltype(sTiming))SDL_LoadFunction(library, "DwmGetCompositionTimingInfo");
}
void Ask()
{
    DWM_TIMING_INFO now = {};
    now.cbSize = sizeof(now);
    LARGE_INTEGER frequency;
    if (!sTiming || FAILED(sTiming(0, &now)) || !now.qpcRefreshPeriod || !QueryPerformanceFrequency(&frequency)) return;
    auto nanoseconds = [&](unsigned long long count) { return (long long)(count / frequency.QuadPart * 1000000000 + count % frequency.QuadPart * 1000000000 / frequency.QuadPart); };
    const long long time = nanoseconds(now.qpcVBlank);
    if (time == sLast.time) return;
    sLast = { time, nanoseconds(now.qpcRefreshPeriod) };
    sIsNew = true;
}

#else
void Start(SDL_Window*) {}
void Ask() {}
#endif
}

namespace screen {

void Watch(SDL_Window* window)
{
    if (window) Start(window);
#ifdef SDL_PLATFORM_LINUX
    else sSurface = 0;
#endif
}

void BeforePicture()
{
#ifdef SDL_PLATFORM_LINUX
    void* surface = sSurface;
    if (!surface) return;
    if (void* feedback = sWayland.construct(sPresentation, 1, &kFeedback, surface, (void*)0)) sWayland.add_listener(feedback, sFeedbackListener, 0);
#endif
}

bool Last(Refresh* out)
{
    Ask();
    if (!sIsNew) return false;
    sIsNew = false;
    *out = sLast;
    return true;
}

Counts Read() { return sCounts; }
}
