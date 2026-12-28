// Where the disc image comes from, and the questions to the player about it.
#include "app.h"
#include "packed_image.h"
#include "sdk/dvd.h"
#include <SDL3/SDL_dialog.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_messagebox.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>
#include <algorithm>
#include <atomic>
#include <stdio.h>

namespace {
struct SdlFile : DiscImage {
    SDL_IOStream* file;
    explicit SdlFile(SDL_IOStream* f) : file(f) {}
    ~SdlFile() override { SDL_CloseIO(file); }
    long long Size() override { return SDL_GetIOSize(file); }
    bool Read(void* to, long long offset, size_t size) override
    {
        if (SDL_SeekIO(file, offset, SDL_IO_SEEK_SET) != offset) return false;
        for (size_t done = 0; done < size; ) {
            size_t got = SDL_ReadIO(file, (char*)to + done, size - done);
            if (!got) return false;
            done += got;
        }
        return true;
    }
};
std::unique_ptr<DiscImage> OpenWithSdl(const std::string& path)
{
    SDL_IOStream* file = SDL_IOFromFile(path.c_str(), "rb");
    return std::unique_ptr<DiscImage>(file ? new SdlFile(file) : 0);
}

int AskWithWindow(const std::string& text, const std::vector<std::string>& buttons)
{
    std::vector<SDL_MessageBoxButtonData> data;
    for (size_t i = 0; i < buttons.size(); i++) data.push_back({ 0, (int)i, buttons[i].c_str() });
    data.front().flags = SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT;
    data.back().flags |= SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT;
    SDL_MessageBoxData box = { SDL_MESSAGEBOX_INFORMATION | SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT, 0, "Jibolba", text.c_str(), (int)data.size(), data.data(), 0 };
    int button = -1;
    if (!SDL_ShowMessageBox(&box, &button)) {
        fprintf(stderr, "Jibolba: no message window can be opened (%s).\n", SDL_GetError());
        return -1;
    }
    return button < 0 ? (int)buttons.size() - 1 : button;
}

struct Picked {
    std::atomic<bool> done{ false };
    std::string path, problem;
};
void SDLCALL OnPicked(void* to, const char* const* files, int)
{
    Picked* picked = (Picked*)to;
    if (!files) picked->problem = SDL_GetError();
    else if (*files) picked->path = *files;
    picked->done = true;
}
bool PickWithWindow(std::string* path, std::string* problem)
{
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) { *problem = SDL_GetError(); return false; }
#ifdef __ANDROID__
    static const SDL_DialogFileFilter filters[] = { { "All files", "*" } };         // Android knows no type for .iso and .rvz
#else
    static const SDL_DialogFileFilter filters[] = { { "Disc images", "iso;gcm;rvz;wia;ciso;gcz;tgc" }, { "All files", "*" } };
#endif
    static Picked picked;           // the answer may come from another thread
    picked.path.clear();
    picked.problem.clear();
    picked.done = false;
    SDL_ShowOpenFileDialog(OnPicked, &picked, 0, filters, SDL_arraysize(filters), 0, false);
    while (!picked.done) {
        SDL_PumpEvents();
        if (SDL_HasEvent(SDL_EVENT_QUIT)) { fflush(stderr); _Exit(0); }     // a signal, or the system is shut down: nobody will answer
        SDL_Delay(10);
    }
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    *path = picked.path;
    *problem = picked.problem;
    return !path->empty();
}

bool EndsLikeImage(const std::string& name)
{
    size_t dot = name.rfind('.');
    if (dot == std::string::npos || name[0] == '.') return false;       // macOS writes ._NAME beside files on foreign drives
    for (const char* ending : { ".iso", ".gcm", ".rvz", ".wia", ".ciso", ".gcz", ".tgc" }) if (!SDL_strcasecmp(name.c_str() + dot, ending)) return true;
    return false;
}
SDL_EnumerationResult SDLCALL AddImage(void* to, const char* folder, const char* name)
{
    if (EndsLikeImage(name)) ((std::vector<std::string>*)to)->push_back(std::string(folder) + name);
    return SDL_ENUM_CONTINUE;
}

// The first right image in the folders where the player may have put it; `problem` says what is wrong with another one that lies there.
std::string FindBeside(std::string* problem)
{
    std::vector<std::string> folders = platform::ImageFolders();
    folders.push_back(app::Folders().player + "/");
    for (const std::string& folder : folders) {
        std::vector<std::string> images;
        SDL_EnumerateDirectory(folder.c_str(), AddImage, &images);
        std::sort(images.begin(), images.end());
        for (const std::string& image : images) {
            std::string why = Disc__TryOpen(image.c_str());
            if (why.empty()) return image;
            fprintf(stderr, "Jibolba: %s\n", why.c_str());
            if (problem->empty()) *problem = why;
        }
    }
    return "";
}
bool Use(const std::string& image)
{
    fprintf(stderr, "Jibolba: disc image %s\n", image.c_str());
    return true;
}
}

namespace app {
Dialogs gDialogs = { AskWithWindow, PickWithWindow };

bool FindDisc(const std::string& fromCommandLine, bool mayAsk)
{
    gOpenFile = OpenWithSdl;
#ifdef JIBOLBA_NOD
    gUnpackImage = PackedImage__Open;
#endif
    const std::string needed = "The game needs your own disc image of Tak 2: The Staff of Dreams for the GameCube, USA (G2FE78), as an .iso" + std::string(gUnpackImage ? " or .rvz" : "") + " file.";
    Settings& settings = PlayerSettings();
    if (!fromCommandLine.empty()) {
        std::string problem = Disc__TryOpen(fromCommandLine.c_str());
        if (!problem.empty()) { Tell(problem + "\n\n" + needed); return false; }
        settings.Set("disc", fromCommandLine);
        return Use(fromCommandLine);
    }

    std::string problem;
    const std::string known = settings.Get("disc");
    if (!known.empty()) {
        problem = Disc__TryOpen(known.c_str());
        if (problem.empty()) return Use(known);
        fprintf(stderr, "Jibolba: %s\n", problem.c_str());
    }
    std::string beside = FindBeside(&problem);
    if (!beside.empty()) return Use(beside);

    const std::string place = platform::ImageFolders().empty() ? "" : platform::ImageFolders().front();
    const std::string byHand = needed + "\n\nPut it into this folder and start the game again:\n" + place;
    if (!mayAsk) { Tell((problem.empty() ? "" : problem + "\n\n") + byHand); return false; }
    std::string text = (problem.empty() ? "" : problem + "\n\n") + needed + "\n\nChoose it now; the game remembers where it is. Or put it beside the app and start again.";
    for (;;) {
        int answer = gDialogs.ask(text, { "Choose the file", "Quit" });
        if (answer) {
            if (answer < 0) fprintf(stderr, "Jibolba: %s\n", byHand.c_str());
            return false;
        }
        std::string image, why;
        if (!gDialogs.pickFile(&image, &why)) {
            if (why.empty()) continue;              // he has changed his mind
            fprintf(stderr, "Jibolba: no file dialog can be opened (%s).\n", why.c_str());
            Tell("This system has no window to choose a file.\n\n" + byHand);
            return false;
        }
        problem = Disc__TryOpen(image.c_str());
        if (problem.empty()) {
            settings.Set("disc", image);
            return Use(image);
        }
        fprintf(stderr, "Jibolba: %s\n", problem.c_str());
        text = problem + "\n\n" + needed;
    }
}
}
