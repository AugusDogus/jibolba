#include "gx_look.h"
#include "gx_scenery.h"
#include "gx_paint.h"
#include "host_clock.h"
#include "host_waits.h"
#include <aurora/aurora.h>
#include <aurora/gfx.h>
#include <aurora/gfx.hpp>
#include <dolphin/gx.h>
#include <dolphin/gx/GXAurora.h>
#include <dolphin/vi.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_thread.h>
#include <SDL3/SDL_video.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <thread>
#include <time.h>

// Work for Aurora's drawing thread, behind all that it has already.
namespace aurora::gfx::render_worker { void enqueue_work(std::function<void()> work); }

namespace {
bool sRunning, sStarting, sStopping, sPictureOpen;
bool sPrompt;           // Settings::prompt
std::thread::id sFirst;
GXRenderModeObj* sNextMode;
gx_main::Look sLook;
bool sLeavesOut;        // Settings::kWaitForList, and the list is through
gx_main::Settings::Pipelines sPipelines;
uint32_t sOfList;       // pipelines that were compiled by then
unsigned sLargest;      // anisotropy that Aurora has for GX_ANISO_4; GX_ANISO_2 is half of it

// A picture on its way back from the graphics card. One at a time.
struct Read {
    enum State { kAsked, kDone, kFailed };
    wgpu::Texture texture;
    wgpu::Buffer buffer;
    uint32_t width, height;
    std::atomic<State> state;
    uint32_t Row() const { return (width * 4 + 255) & ~255u; }     // WebGPU wants rows of a multiple of 256 bytes
} sRead;
aurora::gfx::EncoderTaskId sReadTask;

void CopyPicture(const aurora::gfx::EncoderTaskContext& c, const wgpu::CommandEncoder& commands, const void*, size_t, void*)
{
    wgpu::BufferDescriptor d;
    d.usage = wgpu::BufferUsage::MapRead | wgpu::BufferUsage::CopyDst;
    d.size = uint64_t(sRead.Row()) * sRead.height;
    sRead.buffer = c.device.CreateBuffer(&d);
    wgpu::TexelCopyTextureInfo from;
    from.texture = sRead.texture;
    wgpu::TexelCopyBufferInfo to;
    to.buffer = sRead.buffer;
    to.layout.bytesPerRow = sRead.Row();
    to.layout.rowsPerImage = sRead.height;
    wgpu::Extent3D size = { sRead.width, sRead.height, 1 };
    commands.CopyTextureToBuffer(&from, &to, &size);
}

void MapPicture(const aurora::gfx::EncoderTaskCompletionContext&, const void*, size_t, void*)
{
    sRead.buffer.MapAsync(wgpu::MapMode::Read, 0, sRead.buffer.GetSize(), wgpu::CallbackMode::AllowSpontaneous,
        [](wgpu::MapAsyncStatus status, wgpu::StringView) { sRead.state = status == wgpu::MapAsyncStatus::Success ? Read::kDone : Read::kFailed; });
}

// EndPictureAt: a task of the picture that has nothing to draw. Aurora calls it on its drawing thread when the graphics card has all commands of the picture. Then Aurora draws it into
// the window, and the wait comes before the very last step, the handing over (Gx__SurfacePresent): all that is done after it would make the picture late on a busy computer.
aurora::gfx::EncoderTaskId sTimer;
std::mutex sShownMutex;
std::vector<gx_main::Shown> sShown;
gx_main::Shown sTimes;                  // of the picture that is being shown, for the drawing thread alone
enum { kUntimed, kReady, kShown } sTimed;
void (*sBeforeShown)();
void NothingToDraw(const aurora::gfx::EncoderTaskContext&, const wgpu::CommandEncoder&, const void*, size_t, void*) {}
void TakeDueTime(const aurora::gfx::EncoderTaskCompletionContext&, const void* payload, size_t, void*)
{
    sTimes.due = *(const long long*)payload;
    sTimes.ready = host_clock::Now();
    sTimed = kReady;
}
void WaitForDueTime()
{
    if (sTimed != kReady) return;
    sTimed = kShown;
    host_clock::SleepUntil(sTimes.due);
    sTimes.woke = sTimes.shown = host_clock::Now();
}

// Pictures that Aurora's drawing thread has not finished. It takes two; BeginPicture waits here for the older one, because Aurora would ask every 0.1 ms.
constexpr int kMostPictures = 2;
std::mutex sDrawingMutex;
std::condition_variable sDrawn;
int sDrawing;
void CountPicture()
{
    { std::lock_guard lock(sDrawingMutex); sDrawing++; }
    aurora::gfx::render_worker::enqueue_work([] {
        WaitForDueTime();       // without a window, or if the window took no picture
        if (sTimed) {
            sTimed = kUntimed;
            std::lock_guard lock(sShownMutex);
            sShown.push_back(sTimes);
        }
        { std::lock_guard lock(sDrawingMutex); sDrawing--; }
        sDrawn.notify_one();
    });
}

// Aurora makes textures and reads the commands on the first thread, and the graphics driver may let it wait there. What this thread did not work of the time of a call was such a wait,
// if it was not one for a pipeline, which is counted by itself.
long long ThreadWork()
{
    timespec t;
    return clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t) ? 0 : t.tv_sec * 1000000000ll + t.tv_nsec;
}
struct DriverScope {
    const long long from = host_clock::Now(), work = ThreadWork(), pipeline = host_waits::gTime[host_waits::kPipeline];
    ~DriverScope()
    {
        if (!work || std::this_thread::get_id() != sFirst) return;
        const long long wait = host_clock::Now() - from - (ThreadWork() - work) - (host_waits::gTime[host_waits::kPipeline] - pipeline);
        if (wait > 0) host_waits::gTime[host_waits::kDriver] += wait;
    }
};

AuroraBackend Interface(const char* name)
{
    const struct { const char* name; AuroraBackend backend; } all[] = { { "d3d12", BACKEND_D3D12 }, { "d3d11", BACKEND_D3D11 }, { "vulkan", BACKEND_VULKAN }, { "metal", BACKEND_METAL },
        { "opengles", BACKEND_OPENGLES } };
    for (auto& known : all) if (!strcmp(name, known.name)) return known.backend;
    return BACKEND_AUTO;
}

void Log(AuroraLogLevel level, const char* module, const char* message, unsigned int length)
{
    if (sStopping && level <= LOG_WARNING) return;      // that the graphics card is gone
    fprintf(stderr, "aurora: %s: %.*s\n", module, (int)length, message);
    if (level == LOG_FATAL) { fflush(stderr); abort(); }
}

AuroraInfo Initialize(const AuroraConfig& config)
{
#if defined(SDL_PLATFORM_LINUX)
    // Dawn has OpenGL ES only for windows of X11, and does not tell the driver whose windows it gets. A desktop with both says EGL_PLATFORM=wayland, or the driver guesses that,
    // and then it refuses a window of X11 or crashes.
    const char* set = getenv("EGL_PLATFORM");
    const std::string platform = set ? set : "";
    bool video = false, x11 = false;
    if (config.surface.type != AURORA_SURFACE_HEADLESS) {
        if (config.desiredBackend == BACKEND_OPENGLES) SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "x11,wayland", SDL_HINT_DEFAULT);
        video = SDL_InitSubSystem(SDL_INIT_VIDEO);          // Aurora starts it once more, and says so if it cannot
        x11 = video && !strcmp(SDL_GetCurrentVideoDriver(), "x11");
    }
    if (x11) setenv("EGL_PLATFORM", "x11", 1);
#endif
    sStarting = true;
    AuroraInfo info = aurora_initialize(0, nullptr, &config);
    sStarting = false;
#if defined(SDL_PLATFORM_LINUX)
    if (x11 && set) setenv("EGL_PLATFORM", platform.c_str(), 1);
    else if (x11) unsetenv("EGL_PLATFORM");
    if (video) SDL_QuitSubSystem(SDL_INIT_VIDEO);
#endif
    return info;
}
}

// Aurora calls it in place of SDL_SetCurrentThreadPriority (extern/CMakeLists.txt) at the begin of each of its threads, first of all of the one that draws. The first
// thread gets it at the end of gx_main::Start: on Linux a thread hands its priority on to those that it starts, and compiling pipelines and the driver's own work need none.
extern "C" bool Gx__ThreadPriority(SDL_ThreadPriority priority)
{
    const bool mine = std::this_thread::get_id() == sFirst;
    return SDL_SetCurrentThreadPriority(sPrompt && !mine && priority == SDL_THREAD_PRIORITY_NORMAL ? SDL_THREAD_PRIORITY_HIGH : priority);
}
// Aurora calls these two around the wait for a pipeline (extern/timed_pipelines.h). Its threads for compiling and writing wait there for work, which is not meant.
extern "C" long long Gx__PipelineClock() { return host_clock::Now(); }
extern "C" void Gx__WaitedForPipeline(long long from) { if (std::this_thread::get_id() == sFirst) host_waits::gTime[host_waits::kPipeline] += host_clock::Now() - from; }
extern "C" bool Gx__ShowLater(SDL_Window*) { return true; }             // Aurora calls it in place of SDL_ShowWindow (extern/CMakeLists.txt): see gx_main::Show
// Aurora calls it in place of wgpuSurfaceGetCapabilities (extern/CMakeLists.txt), to choose an interface. Dawn says of every window that OpenGL ES can draw into it, and finds out
// at the first picture, where a failure ends the program. So this tries it at once, and after an error Aurora goes on to its next interface.
extern "C" WGPUStatus Gx__SurfaceCapabilities(WGPUSurface surface, WGPUAdapter adapter, WGPUSurfaceCapabilities* can)
{
    WGPUStatus status = wgpuSurfaceGetCapabilities(surface, adapter, can);
    wgpu::AdapterInfo info;
    if (!sStarting || status != WGPUStatus_Success || !can->formatCount || wgpu::Adapter(adapter).GetInfo(&info) != wgpu::Status::Success ||
        info.backendType != wgpu::BackendType::OpenGLES) return status;
    const std::string_view card = info.device;
    if (card.starts_with("llvmpipe") || card.starts_with("softpipe")) {     // Mesa without a graphics card. Dawn does not say so, or Aurora would refuse it by allowCpuAdapter
        fprintf(stderr, "OpenGL ES has no graphics card, the processor would draw (%.*s).\n", (int)card.size(), card.data());
        return WGPUStatus_Error;
    }
    wgpu::Surface window(surface);
    wgpu::Device device = aurora::gfx::device();
    wgpu::SurfaceConfiguration c;
    c.device = device;
    c.format = (wgpu::TextureFormat)can->formats[0];
    c.width = c.height = 16;
    window.Configure(&c);
    if (device.GetAdapter().GetInstance().WaitAny(device.GetLostFuture(), 0) == wgpu::WaitStatus::Success) return WGPUStatus_Error;      // Aurora has said why
    window.Unconfigure();
    return status;
}
extern "C" WGPUStatus Gx__SurfacePresent(WGPUSurface surface)           // Aurora calls it in place of wgpuSurfacePresent (extern/CMakeLists.txt)
{
    WaitForDueTime();
    if (sBeforeShown) sBeforeShown();
    const WGPUStatus status = wgpuSurfacePresent(surface);
    sTimes.shown = host_clock::Now();
    return status;
}
extern "C" void Aurora__VIConfigure(const GXRenderModeObj* mode);        // extern/CMakeLists.txt gives it this name, because src/sdk has a VIConfigure

namespace gx_main {

bool Start(const Settings& s)
{
    if (sRunning) return true;
    sPrompt = s.prompt;
    sFirst = std::this_thread::get_id();
    AuroraConfig config = {};
    config.appName = s.title;
    config.userPath = config.cachePath = s.folder;
    // Aurora tries this one and then all in its order, so its first choice gets a second try. Dawn asks the driver twice for the formats of the window, and a busy system
    // may change them in between (VK_INCOMPLETE). Without a second try the next interface would be taken, on Linux OpenGL ES.
    config.desiredBackend = Interface(s.graphics);
    size_t interfaces;
    const AuroraBackend* all = aurora_get_available_backends(&interfaces);
    if (config.desiredBackend == BACKEND_AUTO && interfaces) config.desiredBackend = all[0];
    config.vsync = !s.headless;
    // The first thread reads the commands of a picture itself: a millisecond of work. A thread for it would have to be waited for, and on a busy computer it waits for a processor.
    config.gxProcessingMode = GX_PROCESSING_DRAIN;
    config.allowCpuAdapter = s.headless;        // for tests a picture may be drawn without a graphics card, slowly; a player is told that he has none
    config.emulateXfb = s.screen_copies;
    config.msaa = s.msaa;
    config.maxTextureAnisotropy = sLargest = s.look.anisotropy ? s.look.anisotropy : 16;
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
    AuroraInfo info = Initialize(config);
    if (info.backend == BACKEND_NULL) {     // Aurora's last resort, it draws nothing
        fprintf(stderr, "No graphics card was found that Vulkan, Metal, Direct3D or OpenGL ES can use, so no picture can be drawn. A newer graphics driver may help.\n");
        aurora_shutdown();
        return false;
    }
    GXInit(nullptr, 0);
    AuroraSetViewportPolicy(AURORA_VIEWPORT_FIT);
    sPipelines = s.pipelines;
    sLeavesOut = false;
    sTimer = aurora::gfx::register_encoder_task_type({ .label = "time of the picture", .callback = NothingToDraw, .afterSubmit = TakeDueTime });
    aurora::gfx::EncoderTaskDescriptor read;
    read.label = "Read a picture";
    read.callback = CopyPicture;
    read.afterSubmit = MapPicture;
    sReadTask = aurora::gfx::register_encoder_task_type(read);
    gx_look::Start();
    if (s.look.remaster) gx_look::Remaster();
    gx_paint::Start(s.headless);
    sLook = s.look;
    VISetFrameBufferScale(sLook.resolution);
    if (sPrompt) SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_HIGH);
    if (!info.window) aurora_update();      // it would wait for an event while the window is hidden
    return sRunning = true;
}

void Show()
{
    if (!aurora_get_window()) return;
    if (!SDL_ShowWindow(aurora_get_window())) fprintf(stderr, "The window cannot be shown: %s\n", SDL_GetError());
    if (BeginPicture()) {
        Blacken();
        EndPicture();
        WaitUntilDrawn();
    }
    aurora_update();        // the first one looks for controllers, which takes a while
}

void Stop()
{
    if (!sRunning) return;
    aurora::gfx::synchronize();
    aurora::gfx::unregister_encoder_task_type(sTimer);
    aurora::gfx::unregister_encoder_task_type(sReadTask);
    gx_look::Forget();
    gx_scenery::Forget();
    gx_paint::Forget();
    sStopping = true;
    aurora_shutdown();
    sRunning = sStopping = sPictureOpen = false;
}

std::string Card()
{
    wgpu::AdapterInfo info;
    if (aurora::gfx::device().GetAdapter().GetInfo(&info) != wgpu::Status::Success) return "a graphics card without a name";
    return std::string(std::string_view(info.device)) + ", " + std::string(std::string_view(info.description));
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

Look OriginalLook()
{
    Look l;
    l.light_by_pixel = l.highlights = false;
    l.anisotropy = 0;
    l.occlusion = l.bloom = l.sharpening = l.colour_strength = 0;
    l.resolution = 1;
    return l;
}

void SetLook(const Look& look)
{
    if (sRunning && look.remaster && !sLook.remaster) gx_look::Remaster();
    sLook = look;
}
const Look& CurrentLook() { return sLook; }
bool PictureOpen() { return sPictureOpen; }

bool BeginPicture()
{
    if (sNextMode) Aurora__VIConfigure(sNextMode);      // here, because Aurora places the commands of a picture until it ends
    sNextMode = nullptr;
    VISetFrameBufferScale(sLook.resolution);
    host_waits::Scope wait(host_waits::kDrawing);
    {
        std::unique_lock lock(sDrawingMutex);
        sDrawn.wait(lock, [] { return sDrawing < kMostPictures; });
    }
    if (!aurora_begin_frame()) return false;
    sPictureOpen = true;
    constexpr uint32_t kList = 100;     // without a list everything is new, and the first pictures would have holes
    if (sPipelines == Settings::kWaitForList && !sLeavesOut && !aurora_get_stats()->queuedPipelines && aurora_get_stats()->createdPipelines > kList) {
        sLeavesOut = true;
        sOfList = aurora_get_stats()->createdPipelines;
    }
    AuroraSetDrawsBlocking(!sLeavesOut);
    gx_lighting::Load(sLook.light_by_pixel, sLook.highlights, sLook.remaster);      // each time, because the game's GXInit takes it away
    return true;
}
void EndPicture()
{
    sPictureOpen = false;
    {
        DriverScope scope;
        aurora_end_frame();
    }
    CountPicture();
    // Aurora ends the program without a word when a picture does not fit (extern/picture_room.h), so say it before.
    static bool said;
    const uint32_t room = 8 << 20, nearly = room / 8 * 7;
    const AuroraStats* s = aurora_get_stats();
    if (said || (s->lastVertSize < nearly && s->lastIndexSize < nearly && s->lastStorageSize < nearly && s->lastUniformSize < nearly)) return;
    said = true;
    fprintf(stderr, "gx_main: a picture has %u bytes of vertices, %u of indices, %u of uniforms and %u of arrays (limit %u each). A picture above the limit ends the program. See extern/picture_room.h\n",
        s->lastVertSize, s->lastIndexSize, s->lastUniformSize, s->lastStorageSize, room);
}
bool EndPictureAt(long long due)
{
    bool waits = aurora::gfx::push_encoder_task(sTimer, &due, sizeof(due));
    EndPicture();
    return waits;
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

void BeforeShown(void (*function)()) { sBeforeShown = function; }

void WaitUntilDrawn() { aurora::gfx::synchronize(); }

bool EndPictureAndRead(Picture* out)
{
    sPictureOpen = false;
    aurora::gfx::ResolvedTargets now;       // one sample for each pixel; Aurora's own way to read pictures knows no more than one sample
    bool asked = aurora::gfx::resolve_pass({}, now) && now.color;
    if (asked) {
        sRead.texture = now.colorTexture;
        sRead.width = now.width;
        sRead.height = now.height;
        sRead.state = Read::kAsked;
        asked = aurora::gfx::push_encoder_task(sReadTask, nullptr, 0);
    }
    aurora_end_frame();
    if (!asked) return false;
    // The answer comes with the events of the device. The drawing thread has nothing to do after synchronize, so they can be asked for here.
    auto end = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    aurora::gfx::synchronize();
    while (sRead.state == Read::kAsked) {
        if (std::chrono::steady_clock::now() > end) return false;
        aurora::gfx::device().GetAdapter().GetInstance().ProcessEvents();
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }
    if (sRead.state != Read::kDone) return false;
    const uint8_t* from = (const uint8_t*)sRead.buffer.GetConstMappedRange();
    out->width = sRead.width;
    out->height = sRead.height;
    out->rgba.resize(size_t(sRead.width) * sRead.height * 4);
    for (uint32_t y = 0; y < sRead.height; y++) memcpy(&out->rgba[size_t(y) * sRead.width * 4], from + size_t(y) * sRead.Row(), sRead.width * 4);
    if (now.colorFormat == wgpu::TextureFormat::BGRA8Unorm) for (size_t i = 0; i < out->rgba.size(); i += 4) std::swap(out->rgba[i], out->rgba[i + 2]);
    sRead.buffer = nullptr;
    sRead.texture = nullptr;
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
        s->lastVertSize, s->lastIndexSize, s->lastUniformSize, s->lastStorageSize, s->lastTextureUploadSize, sLeavesOut ? s->createdPipelines - sOfList : 0,
        gx_lighting::Changed(), gx_lighting::Unknown() };
}
}

extern "C" void Gx__SetNextMode(GXRenderModeObj* mode) { sNextMode = mode; }

// SET_ARRAY of the game (port/types.h). Vertex data is in the order of the host everywhere.
extern "C" void Gx__SetArray(int attr, const void* data, unsigned size, int stride)
{
    GXSetArray((GXAttr)attr, data, size, (u8)stride, GX_TRUE);
}

extern "C" int Gx__Anisotropy(int games)
{
    if (sLook.anisotropy < 2) return games;
    return sLook.anisotropy <= sLargest / 2 ? GX_ANISO_2 : GX_ANISO_4;
}
