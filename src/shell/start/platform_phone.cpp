// Android and iOS: every app has folders of its own, and one that the player reaches with the system's file manager.
#include "platform.h"
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_system.h>

namespace platform {
Folders PlayerFolders()
{
    char* own = SDL_GetPrefPath("", "jibolba");
    std::string folder = own ? own : "";
    SDL_free(own);
    if (!folder.empty() && folder.back() == '/') folder.pop_back();
    return { folder, folder, folder.empty() ? "" : folder + "/cache", folder };
}

std::vector<std::string> ImageFolders()
{
    std::vector<std::string> folders;
#ifdef __ANDROID__
    if (const char* folder = SDL_GetAndroidExternalStoragePath()) folders.push_back(std::string(folder) + "/");     // Android/data/APP/files
#else
    if (const char* folder = SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS)) folders.push_back(folder);                    // "On My iPhone" in Files
#endif
    return folders;
}

std::string OlderSettings() { return ""; }
std::string OlderCard() { return ""; }
std::string GoBeforeOthers() { return ""; }
std::vector<std::pair<std::string, std::string>> StandardSettings() { return { { "fullscreen", "on" } }; }
}
