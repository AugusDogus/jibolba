#include "file_dialog.h"
#include "window.h"
#include <aurora/aurora.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

namespace {
struct Picked { std::string path, problem; };
Uint32 sEvent;                      // brings a Picked to the first thread: the system may answer on another one
file_dialog::Answer sAnswer;        // 0: no window is open
std::string sTestPath;

void SDLCALL OnPicked(void*, const char* const* files, int)
{
    Picked* picked = new Picked;
    if (!files) picked->problem = SDL_GetError();
    else if (*files) picked->path = *files;
    SDL_Event event = {};
    event.type = sEvent;
    event.user.data1 = picked;
    if (SDL_PushEvent(&event)) return;
    fprintf(stderr, "The answer of the file window was lost: %s\n", SDL_GetError());
    delete picked;
}

void OnEvent(const SDL_Event& event)
{
    if (!sEvent || event.type != sEvent) return;
    Picked* picked = (Picked*)event.user.data1;
    file_dialog::Answer answer = sAnswer;
    sAnswer = 0;
    if (answer) answer(picked->path, picked->problem);
    delete picked;
}

#ifndef _WIN32
// Windows takes the path as it is.
std::string Url(const std::string& path)
{
    std::string url = "file://";
    for (unsigned char c : path) {
        char code[4];
        if (SDL_isalnum(c) || strchr("/._~-", c)) url += (char)c;
        else { snprintf(code, sizeof(code), "%%%02X", c); url += code; }
    }
    return url;
}
#endif
}

namespace file_dialog {
void Start()
{
    if (!aurora_get_window()) return;
    sEvent = SDL_RegisterEvents(1);
    window::OnEvent(OnEvent);
}

bool Pick(const char* kind, const char* endings, Answer answer)
{
    if (!sTestPath.empty()) { answer(sTestPath, ""); return true; }
    if (sAnswer) return false;
    if (!sEvent) { answer("", "there is no window"); return true; }
    sAnswer = answer;
    // The system reads them until it answers.
    static std::string name, ending;
    static SDL_DialogFileFilter filters[2];
    name = kind;
    ending = endings;
    filters[0] = { name.c_str(), ending.c_str() };
    filters[1] = { "All files", "*" };
#ifdef __ANDROID__
    const int first = 1;            // it knows no types for the endings of a console's files
#else
    const int first = 0;
#endif
    SDL_ShowOpenFileDialog(OnPicked, 0, aurora_get_window(), filters + first, 2 - first, 0, false);
    return true;
}

void AnswerWith(const std::string& path) { sTestPath = path; }

bool ShowFolder(const std::string& path)
{
    if (!sEvent) return false;
#ifdef _WIN32
    const std::string& what = path;
#else
    const std::string what = Url(path);
#endif
    if (SDL_OpenURL(what.c_str())) return true;
    fprintf(stderr, "The folder %s cannot be shown: %s\n", path.c_str(), SDL_GetError());
    return false;
}
}
