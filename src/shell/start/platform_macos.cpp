// macOS: the folders in the player's Library, and the app as a bundle.
#include "platform.h"
#include <SDL3/SDL_filesystem.h>
#include <stdlib.h>

static std::string InLibrary(const char* name)
{
    const char* home = getenv("HOME");
    return home && *home ? std::string(home) + "/Library/" + name : "";
}

namespace platform {
Folders PlayerFolders()
{
    const std::string support = InLibrary("Application Support/Jibolba");
    return { support, support, InLibrary("Caches/Jibolba"), InLibrary("Logs/Jibolba") };
}

std::vector<std::string> ImageFolders()
{
    std::vector<std::string> folders;
    if (const char* base = SDL_GetBasePath()) {         // Jibolba.app/Contents/Resources/ within a bundle; the player sees only the bundle
        std::string folder = base;
        size_t bundle = folder.rfind(".app/Contents/");
        if (bundle != std::string::npos) folder.resize(folder.rfind('/', bundle) + 1);
        folders.push_back(folder);
    }
    return folders;
}

std::string OlderSettings() { return InLibrary("Application Support/Tak2 Port/tak2.conf"); }
std::string OlderCard() { return InLibrary("Application Support/Tak2 Port/card/MemoryCardA.USA.raw"); }

std::string GoBeforeOthers() { return ""; }
// A window that fits on every MacBook's screen. All pixels of a Retina screen are too many for an Intel Mac in full screen.
std::vector<std::pair<std::string, std::string>> StandardSettings() { return { { "window", "960x720" }, { "resolution", "2" } }; }
}
