#include "gx_main.h"
#include <aurora/aurora.h>
#include <aurora/gfx.h>
#include <aurora/gfx.hpp>
#include <dolphin/gx.h>
#include <dolphin/gx/GXAurora.h>
#include <dolphin/vi.h>
#include <SDL3/SDL_timer.h>
#include <chrono>
#include <mutex>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <thread>

namespace {
bool sRunning, sStopping;
AuroraReadbackStream sPictures;
GXRenderModeObj* sNextMode;
uint64_t sPicture;      // the number of the last picture that was asked for; a stream still has the one before until the new one is there

long long Now() { return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// EndPictureAt: a task of the picture that has nothing to draw. Aurora calls it on its drawing thread between the commands of the picture and handing it
// to the screen, which is the place to wait.
aurora::gfx::EncoderTaskId sTimer;
std::mutex sShownMutex;
std::vector<gx_main::Shown> sShown;
void NothingToDraw(const aurora::gfx::EncoderTaskContext&, const wgpu::CommandEncoder&, const void*, size_t, void*) {}
void WaitForDueTime(const aurora::gfx::EncoderTaskCompletionContext&, const void* payload, size_t, void*)
{
    gx_main::Shown times;
    times.due = *(const long long*)payload;
    times.ready = Now();
    if (times.due > times.ready) SDL_DelayPrecise(times.due - times.ready);
    times.shown = Now();
    std::lock_guard lock(sShownMutex);
    sShown.push_back(times);
}

void Log(AuroraLogLevel level, const char* module, const char* message, unsigned int length)
{
    if (sStopping && level <= LOG_WARNING) return;      // that the graphics card is gone
    fprintf(stderr, "aurora: %s: %.*s\n", module, (int)length, message);
    if (level == LOG_FATAL) { fflush(stderr); abort(); }
}
}

extern "C" void Aurora__VIConfigure(const GXRenderModeObj* mode);        // extern/CMakeLists.txt gives it this name, because src/sdk has a VIConfigure

namespace gx_main {

bool Start(const Settings& s)
{
    if (sRunning) return true;
    AuroraConfig config = {};
    config.appName = s.title;
    config.userPath = config.cachePath = s.folder;
    config.vsync = !s.headless;
    config.allowCpuAdapter = s.headless;        // for tests a picture may be drawn without a graphics card, slowly; a player is told that he has none
    config.emulateXfb = s.screen_copies;
    config.msaa = 1;
    config.maxTextureAnisotropy = 16;
    config.windowWidth = s.width;
    config.windowHeight = s.height;
    config.windowPosX = config.windowPosY = -1;     // where the system likes it
    config.startFullscreen = s.full_screen;
    config.logCallback = Log;
    config.logLevel = s.verbose ? LOG_INFO : LOG_WARNING;
    if (s.headless) {
        config.surface.type = AURORA_SURFACE_HEADLESS;
        config.surface.width = s.width;
        config.surface.height = s.height;
        config.surface.scale = 1;
    }
    AuroraInfo info = aurora_initialize(0, nullptr, &config);
    if (info.backend == BACKEND_NULL) {     // Aurora's last resort, it draws nothing
        fprintf(stderr, "No graphics card was found that Vulkan, Metal, Direct3D or OpenGL ES can use, so no picture can be drawn. A newer graphics driver may help.\n");
        aurora_shutdown();
        return false;
    }
    GXInit(nullptr, 0);
    AuroraSetViewportPolicy(AURORA_VIEWPORT_FIT);
    AuroraSetDrawsBlocking(s.wait_for_pipelines);
    sPictures = AuroraReadbackCreateStream();
    sTimer = aurora::gfx::register_encoder_task_type({ .label = "time of the picture", .callback = NothingToDraw, .afterSubmit = WaitForDueTime });
    aurora_update();
    return sRunning = true;
}

void Stop()
{
    if (!sRunning) return;
    aurora::gfx::synchronize();
    AuroraReadbackDestroyStream(sPictures);
    aurora::gfx::unregister_encoder_task_type(sTimer);
    sStopping = true;
    aurora_shutdown();
    sRunning = sStopping = false;
}

const char* Backend()
{
    switch (aurora_get_backend()) {
    case BACKEND_D3D11: return "D3D11";
    case BACKEND_D3D12: return "D3D12";
    case BACKEND_METAL: return "Metal";
    case BACKEND_VULKAN: return "Vulkan";
    case BACKEND_OPENGL: return "OpenGL";
    case BACKEND_OPENGLES: return "OpenGL ES";
    case BACKEND_WEBGPU: return "WebGPU";
    default: return "none";
    }
}

bool BeginPicture()
{
    if (sNextMode) Aurora__VIConfigure(sNextMode);      // here, because Aurora places the commands of a picture until it ends
    sNextMode = nullptr;
    return aurora_begin_frame();
}
void EndPicture() { aurora_end_frame(); }
void EndPictureAt(long long due)
{
    aurora::gfx::push_encoder_task(sTimer, &due, sizeof(due));
    aurora_end_frame();
}

void Blacken()
{
    const GXColor black = { 0, 0, 0, 255 };
    GXClear(GX_TRUE, GX_TRUE, GX_TRUE, black, 0xFFFFFF);
    GXCopyDisp(nullptr, GX_FALSE);
}

std::vector<Shown> TakeShown()
{
    std::lock_guard lock(sShownMutex);
    return std::move(sShown);
}

void WaitUntilDrawn() { aurora::gfx::synchronize(); }

bool EndPictureAndRead(Picture* out)
{
    u32 width = 0, height = 0;
    bool asked = AuroraReadbackCaptureColor(sPictures, ++sPicture, &width, &height);
    aurora_end_frame();
    if (!asked) return false;
    out->width = width;
    out->height = height;
    out->rgba.resize(size_t(width) * height * 4);
    AuroraReadbackDest dest = { sPicture, out->rgba.data(), u32(out->rgba.size()), GX_FALSE };
    // The answer comes with the events of the device. The drawing thread has nothing to do after synchronize, so they can be asked for here.
    auto end = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    aurora::gfx::synchronize();
    while (!AuroraReadbackGet(sPictures, &dest, 1)) {
        if (std::chrono::steady_clock::now() > end) return false;
        aurora::gfx::device().GetAdapter().GetInstance().ProcessEvents();
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }
    return true;
}

void Commands(const void* bytes, size_t length)
{
    if (length > 0x40000000) { fprintf(stderr, "gx_main: %zu bytes of commands for one picture are too many\n", length); abort(); }
    GXCallDisplayList(bytes, u32(length));
}

Counters LastPicture()
{
    const AuroraStats* s = aurora_get_stats();
    return { s->drawCallCount, s->mergedDrawCallCount, s->queuedPipelines, s->createdPipelines,
        s->lastVertSize, s->lastIndexSize, s->lastUniformSize, s->lastStorageSize, s->lastTextureUploadSize };
}
}

extern "C" void Gx__SetNextMode(GXRenderModeObj* mode) { sNextMode = mode; }

// SET_ARRAY of the game (port/types.h). Vertex data is in the order of the host everywhere.
extern "C" void Gx__SetArray(int attr, const void* data, unsigned size, int stride)
{
    GXSetArray((GXAttr)attr, data, size, (u8)stride, GX_TRUE);
}
