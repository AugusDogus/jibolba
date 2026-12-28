#include "save_options.h"
#include "file_dialog.h"
#include "options/options.h"
#include "sdk/card.h"
#include "sdk/os_thread.h"
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_iostream.h>
#include <stdio.h>
#include <vector>

namespace {
std::string sCardFile;

// The game's font has only the letters of ASCII.
std::string Printable(const std::string& text)
{
    std::string shown;
    for (unsigned char c : text) {
        if (c >= ' ' && c < 0x7F) shown += (char)c;
        else if (c >= 0xC0) shown += '?';           // the first byte of another letter; those behind it are left out
    }
    return shown;
}

// SDL also reads what a phone gives in place of a path.
std::string Import(const std::string& path)
{
    enum { kLargest = (128 << 17) + 64 };           // no save is larger than the largest card
    SDL_IOStream* file = SDL_IOFromFile(path.c_str(), "rb");
    if (!file) return std::string("The file cannot be read: ") + SDL_GetError();
    std::vector<unsigned char> bytes(kLargest + 1);
    size_t size = 0;
    while (size < bytes.size()) {
        const size_t got = SDL_ReadIO(file, &bytes[size], bytes.size() - size);
        if (!got) break;
        size += got;
    }
    const bool good = SDL_GetIOStatus(file) != SDL_IO_STATUS_ERROR;
    SDL_CloseIO(file);
    if (!good) return std::string("The file cannot be read: ") + SDL_GetError();
    bytes.resize(size);
    return Card__ImportBytes(bytes);
}

void OnPicked(const std::string& path, const std::string& problem)
{
    if (!options::IsSaying()) return;               // he has gone back in the menu, and perhaps on to a level
    if (!problem.empty()) {
        fprintf(stderr, "No file window can be opened: %s\n", problem.c_str());
        options::Say("No File Window", "This system has no window to pick a file. Close the game and start it with\n--import-save FILE.gci");
        return;
    }
    if (path.empty()) { options::Say("", ""); return; }
    const std::string why = Import(path);
    if (why.empty()) printf("A saved game was added from %s\n", path.c_str());
    else fprintf(stderr, "The file %s was not added to the saved games. %s\n", path.c_str(), why.c_str());
    options::Say(why.empty() ? "Import Done" : "Not Imported", why.empty() ? "The saved game was added.\nYou find it under Load Game." : Printable(why));
}

void PickSave()
{
    options::Say("Pick a File", "Another window has opened. Pick the .gci file with your saved game there.");
    file_dialog::Pick("Saved games", "gci", OnPicked);
}

void ShowSaves()
{
    if (sCardFile.empty()) { options::Say("Saved Games", "There is no save file in this run."); return; }
    file_dialog::ShowFolder(sCardFile.substr(0, sCardFile.find_last_of("/\\") + 1));
    options::Say("Saved Games", "All of them are in this file:\n" + Printable(sCardFile));
}
}

void SaveOptions__Start(const std::string& cardFile)
{
    sCardFile = cardFile;
    options::Provide("import_save", [](const char*) { Threads__OnHostStack(PickSave); });
    options::Provide("save_folder", [](const char*) { Threads__OnHostStack(ShowSaves); });
}
