// The file of the player's memory card. The first time, the card of the older, translated app is copied; the older app keeps its own.
#include "app.h"
#include "sdk/card.h"
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>
#include <stdio.h>

namespace app {
std::string CardFile(const std::string& older)
{
    const std::string folder = Folders().player + "/card", file = folder + "/" + kCardFileName;
    if (!SDL_CreateDirectory(folder.c_str())) return file;              // Card__Insert says what is wrong with it
    if (older.empty() || SDL_GetPathInfo(file.c_str(), 0) || !SDL_GetPathInfo(older.c_str(), 0)) return file;
    const std::string fresh = file + ".new";                            // a copy that is cut off is no card
    if (SDL_CopyFile(older.c_str(), fresh.c_str()) && SDL_RenamePath(fresh.c_str(), file.c_str())) printf("The saved games of the older app were copied from %s\n", older.c_str());
    else Tell("The saved games of the older app cannot be copied from " + older + " to " + file + " (" + SDL_GetError() + "). They are still there. The game starts with an empty memory card.");
    return file;
}
}
