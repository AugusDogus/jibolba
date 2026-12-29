// When the sharp logo (logo_picture.h) is made, and when it is shown (port/main_menu_logo.h).
#include "game/functions.h"
#include "game/engine.h"
#include "hints.h"
#include "logo_picture.h"
#include "options.h"
#include "picture_maker.h"
#include "port/main_menu_logo.h"

bool gHostLogo;

namespace {
// It is made once, and stays as long as the program runs. The program leaves by _exit, while the thread may still be at work.
struct Logo {
    std::mutex mutex;
    std::condition_variable news;
    bool isBegun = false, isMade = false;       // isMade: from then on nobody writes to the two below but the thread of the game
    painting::Picture picture;
    HostPicture host;
};
Logo& TheLogo() { static auto* logo = new Logo; return *logo; }

const float kFadeTime = 0.5f;
int sTexture;                                   // 0: not loaded, or none that it can be made of
bool sIsAttached, sWasPlain, sIsMoving;

void Begin()
{
    Logo& logo = TheLogo();
    if (logo.isBegun) return;
    std::vector<unsigned char> bytes(logo::kWidth * logo::kHeight * 4);
    if (!TexBind__ReadDots(sTexture, logo::kWidth, logo::kHeight, bytes.data())) { sTexture = 0; return; }
    std::vector<painting::Dot> console(logo::kWidth * logo::kHeight);
    for (size_t i = 0; i < console.size(); i++) console[i] = { bytes[4 * i] / 255.0f, bytes[4 * i + 1] / 255.0f, bytes[4 * i + 2] / 255.0f, bytes[4 * i + 3] / 255.0f };
    logo.isBegun = true;
    std::thread([&logo, console = std::move(console)] {
        painting::Picture picture = logo::Make(console);
        {
            std::lock_guard lock(logo.mutex);
            logo.picture = std::move(picture);
            logo.host = Host(logo.picture);
            logo.isMade = true;
        }
        logo.news.notify_all();
    }).detach();
}

bool IsMade()
{
    std::lock_guard lock(TheLogo().mutex);
    return TheLogo().isMade;
}
bool IsWanted() { return sTexture && gHostLogo && strcmp(options::Get("style"), "original"); }
}

extern "C" {
void MainMenuLogo__Use(void* textures)
{
    const int texture = textures && gHostLogo ? hints::TextureOf((DatabaseFile*)textures, 0) : 0;
    if (texture == sTexture) return;
    sTexture = texture;
    sIsAttached = sWasPlain = sIsMoving = false;
    if (IsWanted()) Begin();
}

void MainMenuLogo__BeforePicture()
{
    if (!sTexture) return;
    if (!IsWanted()) {
        if (sIsAttached) TexBind__SetPicture(sTexture, 0);
        sIsAttached = sWasPlain = false;
        return;
    }
    Begin();
    if (!IsMade()) { sWasPlain = true; return; }
    if (sIsMoving) return;
    HostPicture& host = TheLogo().host;
    if (!sIsAttached) {
        // Its second smaller level has as many dots as the console's. When a player has seen that one, the sharp one comes out of it.
        host.firstLevel = sWasPlain ? host.levels - 1 : 0;
        TexBind__SetPicture(sTexture, &host);
        sIsAttached = true;
    } else if (host.firstLevel > 0) {
        host.firstLevel = std::max(host.firstLevel - gTime.delta * 0.001f / kFadeTime * (host.levels - 1), 0.0f);
        TexBind__LevelChanged(sTexture);
    }
}

void MainMenuLogo__SetMoving(int on) { sIsMoving = on; }

int MainMenuLogo__IsSharp() { return sIsAttached && TheLogo().host.firstLevel == 0; }

void MainMenuLogo__Finish()
{
    Logo& logo = TheLogo();
    if (!logo.isBegun) return;
    std::unique_lock lock(logo.mutex);
    logo.news.wait(lock, [&] { return logo.isMade; });
}
}
