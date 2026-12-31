#pragma once
// Pictures of the menus that are made of the console's while the program runs: on a thread of its own, for the present shape of the picture, and then shown in the
// place of textures of the game. `Console` is what they are made of, `Pictures` what comes of it, with the member `width`.
#include "game/functions.h"
#include "game/gfx.h"
#include "painting.h"
#include "port/sdk.h"
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

inline HostPicture Host(const painting::Picture& p) { return { p.width, p.height, p.levels, p.dots.data(), p.dots.data() }; }

template <class Console, class Pictures> class PictureMaker {
public:
    struct Shown {                              // stays where it is as long as a picture may still be drawn from it
        Pictures pictures;
        std::vector<HostPicture> host;          // one for each texture
    };
    typedef Pictures (*Make)(const Console& console, int width);
    typedef std::vector<HostPicture> (*List)(const Pictures& pictures);

    PictureMaker(Make make, List list) : make_(make), list_(list) {}
    PictureMaker(const PictureMaker&) = delete;

    // What to make them of, and in whose place they are shown. Without textures they are shown nowhere.
    void Use(std::shared_ptr<const Console> console, std::vector<int> textures)
    {
        textures_ = std::move(textures);
        isAttached_ = false;
        if (!console) return;
        std::lock_guard lock(mutex_);
        console_ = std::move(console);
    }
    bool IsAttached() const { return isAttached_; }
    bool IsUsed() const { return !textures_.empty(); }
    const Console& Source() const { return *console_; }

    // Begins to make them for the present shape, if there are none and nothing else is being made.
    void Begin()
    {
        std::lock_guard lock(mutex_);
        if (making_ || !console_ || (shown_ && shown_->pictures.width == PICTURE_WIDTH)) return;
        making_ = PICTURE_WIDTH;
        std::thread([this, console = console_, width = making_] {
            auto shown = std::make_unique<Shown>();
            shown->pictures = make_(*console, width);
            shown->host = list_(shown->pictures);
            { std::lock_guard lock(mutex_); made_ = std::move(shown); }
            news_.notify_one();
        }).detach();
    }

    // Takes what has been made. 1: there is something new, so the places have changed
    bool Take(bool waits)
    {
        std::unique_lock lock(mutex_);
        if (!making_ || (shown_ && !isAttached_ && !waits)) return false;       // no other ones before these were drawn, because the ones before them are given up then
        if (waits) news_.wait(lock, [&] { return made_ != 0; });
        if (!made_) return false;
        last_ = std::move(shown_);
        shown_ = std::move(made_);
        making_ = 0;
        isAttached_ = false;
        return true;
    }
    const Pictures* Now() const { return shown_ ? &shown_->pictures : 0; }

    // Before the first command of a picture
    void Attach()
    {
        if (!shown_ || isAttached_ || textures_.empty()) return;
        for (size_t i = 0; i < textures_.size(); i++) TexBind__SetPicture(textures_[i], &shown_->host[i]);
        isAttached_ = true;
    }
    void Detach()
    {
        if (!isAttached_) return;
        for (int texture : textures_) TexBind__SetPicture(texture, 0);
        isAttached_ = false;
    }

private:
    const Make make_;
    const List list_;
    std::vector<int> textures_;
    bool isAttached_ = false;
    std::unique_ptr<Shown> shown_, last_;       // now, and before a change of the picture's shape
    std::mutex mutex_;                          // for what the thread has a part in
    std::condition_variable news_;
    std::shared_ptr<const Console> console_;
    std::unique_ptr<Shown> made_;
    int making_ = 0;                            // the width, 0: nothing
};
