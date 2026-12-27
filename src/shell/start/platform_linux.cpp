// Linux: the folders of the XDG rules, also inside an AppImage.
#include "platform.h"
#include <SDL3/SDL_filesystem.h>
#include <stdlib.h>

namespace {
std::string Base(const char* variable, const char* inHome)
{
    const char* set = getenv(variable);
    if (set && *set == '/') return set;
    const char* home = getenv("HOME");
    return home && *home ? std::string(home) + "/" + inHome : "";
}
std::string Under(const std::string& base, const char* name) { return base.empty() ? "" : base + "/" + name; }
}

namespace platform {
Folders PlayerFolders()
{
    const std::string data = Under(Base("XDG_DATA_HOME", ".local/share"), "jibolba");
    return { Under(Base("XDG_CONFIG_HOME", ".config"), "jibolba"), data, Under(Base("XDG_CACHE_HOME", ".cache"), "jibolba"), data };
}

std::vector<std::string> ImageFolders()
{
    std::vector<std::string> folders;
    if (const char* image = getenv("APPIMAGE")) {       // the program itself then lies in a folder that is made for this run
        const std::string file = image;
        folders.push_back(file.substr(0, file.rfind('/') + 1));
    }
    if (const char* base = SDL_GetBasePath()) folders.push_back(base);
    return folders;
}

std::string OlderSettings() { return Under(Base("XDG_CONFIG_HOME", ".config"), "tak2/tak2.conf"); }
std::string OlderCard() { return Under(Base("XDG_DATA_HOME", ".local/share"), "tak2/card/MemoryCardA.USA.raw"); }
std::vector<std::pair<std::string, std::string>> StandardSettings() { return {}; }
}
