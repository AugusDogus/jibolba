// The loader gives us the name and a copy of the top level of a static map.
// Only the game thread owns the table and calls TexBind__SetPicture. A worker
// sees neither texture ids nor game pointers, even if a level changes mid-job.
#include "gx_paint.h"
#include "gx_finish.h"
#include "gx_main.h"
#include "port/between.h"
#include "port/sdk.h"
#include "game/gx.h"
#include "game/texture.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <condition_variable>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

namespace {
using NameBuffer = std::array<char, 32>;
std::array<NameBuffer, 3001> sNames;  // 30 blocks beginning at texture 1

struct Art {
    gx_finish::Source source;
    bool requested = false;
    std::atomic<bool> ready = false;
    gx_finish::Image image;
    HostPicture picture{};

    void Make()
    {
        image = gx_finish::Paint(source);
        picture = {image.width, image.height, image.levels, image.pixels.data(),
                   source.split ? image.mask.data() : image.pixels.data(), 0, source.surface != gx_finish::Surface::Gauge};
        ready = true;
    }
};

class Painter {
    std::mutex mutex;
    std::condition_variable work;
    std::deque<std::weak_ptr<Art>> queue;
    bool stop = false;
    std::thread worker;

    void Run()
    {
        for (;;) {
            std::unique_lock lock(mutex);
            work.wait(lock, [this] { return stop || !queue.empty(); });
            if (stop) return;
            const auto art = queue.front().lock();
            queue.pop_front();
            lock.unlock();
            if (art) art->Make();
        }
    }

public:
    ~Painter() { Close(); }
    void Request(const std::shared_ptr<Art>& art)
    {
        std::lock_guard lock(mutex);
        if (!worker.joinable()) {
            stop = false;
            worker = std::thread(&Painter::Run, this);
        }
        if (art->source.surface == gx_finish::Surface::Portrait) queue.emplace_front(art);
        else queue.emplace_back(art);
        work.notify_one();
    }

    // An in-flight painting owns its source and can finish. The rest can
    // be requested afresh if a later picture still needs them.
    void CancelQueued()
    {
        std::lock_guard lock(mutex);
        for (auto& job : queue) if (auto art = job.lock()) art->requested = false;
        queue.clear();
    }

    void Close()
    {
        if (!worker.joinable()) return;
        {
            std::lock_guard lock(mutex);
            queue.clear();
            stop = true;
            work.notify_one();
        }
        worker.join();
    }
};

struct Binding {
    std::shared_ptr<Art> art;
    bool shown = false;
};
std::map<int, Binding> sLive;
Painter sSurfaces, sPortraits;
bool sHeadless, sWasOn, sSkipped;

// A new area often loads the same portrait or tile again. Keep a bounded
// collection in memory, evicting only paintings without a live binding.
constexpr size_t kLimit = 160u << 20;
size_t sBytes;
std::vector<std::shared_ptr<Art>> sCache;

std::shared_ptr<Art> Reuse(gx_finish::Source src)
{
    for (auto& entry : sCache) if (entry->source == src) return entry;
    const size_t needed = src.Bytes();
    while (sBytes + needed > kLimit) {
        auto it = std::find_if(sCache.begin(), sCache.end(), [](auto& a) { return a.use_count() == 1; });
        if (it == sCache.end()) return {};
        sBytes -= (*it)->source.Bytes();
        sCache.erase(it);
    }
    auto art = std::make_shared<Art>();
    art->source = std::move(src);
    sCache.push_back(art);
    sBytes += needed;
    return art;
}
}

namespace gx_paint {
void Start(bool headless) { sHeadless = headless; }
void CancelQueued()
{
    sSurfaces.CancelQueued();
    sPortraits.CancelQueued();
}
void Forget()
{
    sSurfaces.Close();
    sPortraits.Close();
    sCache.clear();
    sLive.clear();
    sBytes = 0;
    sNames = {};
    sWasOn = sSkipped = false;
}

std::string_view Name(int id)
{
    if (id <= 0 || size_t(id) >= sNames.size()) return {};
    const auto& n = sNames[id];
    return {n.data(), size_t(std::find(n.begin(), n.end(), '\0') - n.begin())};
}
}

extern "C" void Gx__Material(int id, TexBind* bind, const char* name, bool gauge)
{
    if (id <= 0 || size_t(id) >= sNames.size()) return;
    if (auto it = sLive.find(id); it != sLive.end()) {
        if (bind->picture == &it->second.art->picture) bind->picture = nullptr;
        sLive.erase(it);
    }
    auto& n = sNames[id];
    n = {};
    if (!name) return;
    const std::string_view path(name, std::find(name, name + 32, '\0') - name);
    const auto file = path.substr(path.find_last_of("/\\") + 1);
    std::transform(file.begin(), file.end(), n.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? c + 'a' - 'A' : c; });
    const auto label = gx_paint::Name(id);
    const auto kind = gauge ? gx_finish::Surface::Gauge : gx_finish::Classify(label);
    const int w = bind->width, h = bind->height;
    if (kind == gx_finish::Surface::Plain || !bind->image || w < 8 || h < 8 || w > 512 || h > 512 ||
        !std::has_single_bit(unsigned(w)) || !std::has_single_bit(unsigned(h))) return;
    using gx_finish::Format;
    const bool split = bind->state & kTexBind_SecondImage;
    gx_finish::Source src{kind, w, h, Format::RGBA8, split};
    if (bind->flags & kTexBind_Palette) {
        if (!bind->tlut || bind->tlutFormat[0] != (split ? GX_TL_RGB565 : GX_TL_RGB5A3)) return;
        if (bind->gxFormat[0] == GX_TF_C4) src.format = Format::C4;
        else if (bind->gxFormat[0] == GX_TF_C8) src.format = Format::C8;
        else return;
        if (bind->tlutSize != (src.format == Format::C4 ? 32 : 512)) return;
        src.palette.assign(bind->tlut, bind->tlut + bind->tlutSize * (split ? 2 : 1));
    } else if (bind->gxFormat[0] == GX_TF_CMPR) {
        src.format = Format::CMPR;
        if (split) {
            if (bind->gxFormat[1] != GX_TF_I8 || bind->imageSize != w*h/2) return;
            const auto* mask = bind->image + bind->imageSize;
            src.palette.assign(mask, mask+w*h);
        }
    } else if (bind->gxFormat[0] != GX_TF_RGBA8 || split) return;
    if (bind->imageSize <= 0 || bind->imageSize > 4*w*h) return;
    src.indices.assign(bind->image, bind->image + bind->imageSize);
    if (!src.Valid()) return;
    if (auto art = Reuse(std::move(src))) sLive[id] = {std::move(art)};
}

extern "C" void Gx__PaintTextures(void (*show)(int, const HostPicture*), const U8* used)
{
    // A recording at 60 Hz is drawn later. With neither a recording nor
    // an open picture the tape is fast-forwarding. Binds from those
    // frames don't reach the card. Counting them as uploads lets all the
    // replacements arrive at once in the first picture after the skip.
    const bool skipped = sSkipped;
    sSkipped = !gBetweenOn && !gx_main::PictureOpen();
    if (sSkipped) return;
    const bool on = gx_main::CurrentLook().remaster;
    if (!on && !sWasOn) return;
    if (!on) gx_paint::CancelQueued();
    sWasOn = on;
    unsigned uploads = 0;
    size_t bytes = 0;
    for (auto& [id, binding] : sLive) {
        Art& art = *binding.art;
        if (!on) {
            if (binding.shown) show(id, nullptr);
            binding.shown = false;
            continue;
        }
        if (!art.requested) {
            art.requested = true;
            // Captures must be independent of how fast another thread works.
            if (sHeadless) art.Make();
            else {
                (art.source.Enlarge() ? sPortraits : sSurfaces).Request(binding.art);
            }
        }
        // Aurora copies a texture when a list first uses it, not when we
        // rewrite the list. Attaching every painting behind a loading screen
        // would still put the entire level's copies into its opening frame.
        if (skipped || binding.shown || !used[id] || !art.ready || uploads >= 3) continue;
        const size_t size = art.image.pixels.size() + art.image.mask.size();
        if (uploads && bytes + size > 3u << 20) continue;
        show(id, &art.picture);
        binding.shown = true;
        bytes += size;
        ++uploads;
    }
}
