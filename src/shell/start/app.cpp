#include "app.h"
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_stdinc.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

namespace {
Settings sSettings;
platform::Folders sFolders;
std::vector<std::string> sArguments;
bool sTerminal, sHeadless, sOwnFolder;

const char kHelp[] =
    "jibolba [FILE] [OPTIONS]: Tak 2: The Staff of Dreams. The game asks for your disc image (.iso, .rvz) if it does not find one beside itself.\n"
    "  FILE, --disc FILE    use this disc image from now on\n"
    "  --set KEY=VALUE      another value of a setting, for this run only; the settings file explains the keys\n"
    "  --import-save FILE   copy a saved game out of a .gci file (Dolphin, card readers) onto the memory card\n"
    "  --folder FOLDER      settings, saves, log and cache lie there and not in your home folder\n"
    "  --mute               no sound\n"
    "  --verbose            print the log here and not into its file\n"
    "src/shell/main.cpp has the options for tests.\n";

bool ReadOptions(std::string* disc, std::string* folder, bool* verbose, std::vector<std::string>* values, std::vector<std::string>* rest, std::string* problem)
{
    for (size_t i = 0; i < sArguments.size(); i++) {
        const std::string& a = sArguments[i];
        if (a == "--verbose") { *verbose = true; continue; }
        if (!a.compare(0, 5, "-psn_")) continue;        // older macOS versions add it to a double click
        if (!i && !a.empty() && a[0] != '-') { *disc = a; continue; }        // a file that was dropped on the program
        if (a != "--disc" && a != "--set" && a != "--folder") { rest->push_back(a); continue; }
        if (++i == sArguments.size()) { *problem = "Something is missing behind the option " + a + "."; return false; }
        const std::string& value = sArguments[i];
        if (a == "--disc") *disc = value;
        else if (a == "--set") values->push_back(value);
        else *folder = value;
    }
    return true;
}

// A path that still means the same when the program is started from somewhere else.
std::string Whole(const std::string& path)
{
    if (path.empty() || path[0] == '/' || path[0] == '\\' || path.find(':') != std::string::npos) return path;
    char* here = SDL_GetCurrentDirectory();
    std::string whole = (here ? here : "") + path;
    SDL_free(here);
    return whole;
}

bool LockForUs(const std::string& file)
{
    for (int i = 0; ; i++) {                    // after Restart the program before may still be on its way out
        if (platform::LockFile(file)) return true;
        if (i == 20) return false;
        SDL_Delay(100);
    }
}

int TellCrash(const std::string& log)
{
    app::Tell("The game has stopped because of an error. What you have saved is kept.\n\nThis file says what happened; please send it along if you report the error:\n" + log);
    return 1;
}
}

namespace app {
Settings& PlayerSettings() { return sSettings; }
const platform::Folders& Folders() { return sFolders; }
std::string OlderCard() { return sOwnFolder ? "" : platform::OlderCard(); }

void Tell(const std::string& text)
{
    fprintf(stderr, "Jibolba: %s\n", text.c_str());
    fflush(stderr);
    if (!sTerminal && !sHeadless) gDialogs.ask(text, { "OK" });
}

void End(int exitCode)
{
    fflush(stdout);
    fflush(stderr);
    _exit(exitCode);
}

void Restart()
{
    fprintf(stderr, "Jibolba: the game was reset.\n");
    fflush(stdout);
    platform::StartAgain(sArguments);
    End(0);
}

bool Start(const std::vector<std::string>& arguments, std::vector<std::string>* rest, int* exitCode)
{
    *exitCode = 0;
    sArguments = arguments;
    if (sArguments.size() == 2 && sArguments[0] == "--crashed") { *exitCode = TellCrash(sArguments[1]); return false; }
    sTerminal = platform::HasTerminal();
    for (const std::string& a : sArguments) {
        if (a == "--help" || a == "-h") { fputs(kHelp, stdout); return false; }
        if (a == "--headless") sHeadless = true;
    }

    *exitCode = 2;
    std::string disc, folder, problem;
    std::vector<std::string> values;
    bool verbose = false;
    if (!ReadOptions(&disc, &folder, &verbose, &values, rest, &problem)) { Tell(problem); return false; }

    *exitCode = 1;
    if (folder.empty()) sFolders = platform::PlayerFolders();
    else {
        sOwnFolder = true;
        folder = Whole(folder);
        sFolders = { folder, folder, folder + "/cache", folder };
    }
    for (const std::string* f : { &sFolders.settings, &sFolders.player, &sFolders.cache, &sFolders.log }) {
        if (!f->empty() && SDL_CreateDirectory(f->c_str())) continue;
        Tell(f->empty() ? "The game cannot start: this system names no folder for saves and settings." :
            "The game cannot start: the folder " + *f + " for saves and settings cannot be made (" + SDL_GetError() + ").");
        return false;
    }
    if (!LockForUs(sFolders.player + "/lock")) {         // two games on one memory card would overwrite each other's saves
        Tell("The game is already running.");
        return false;
    }

    const std::string log = sFolders.log + "/jibolba.log";
    if (!verbose) {
        SDL_RenamePath(log.c_str(), (sFolders.log + "/jibolba.before.log").c_str());       // who starts again after an error still has its log
        if (!platform::PrintInto(log)) fprintf(stderr, "Jibolba: the log %s cannot be written; the game starts without one.\n", log.c_str());
    }
    fprintf(stderr, "Jibolba, %s\n", platform::TimeAndSystem().c_str());
    if (const std::string how = platform::GoBeforeOthers(); !how.empty()) fprintf(stderr, "%s\n", how.c_str());
#if !__has_feature(address_sanitizer)       // that has a report of its own
    platform::OnCrash(sTerminal || sHeadless ? std::vector<std::string>() : std::vector<std::string>{ "--crashed", log });
#endif

    sSettings.Open(sFolders.settings + "/settings.conf", folder.empty() ? platform::OlderSettings() : "");
    for (const std::string& value : values) {
        size_t equals = value.find('=');
        if (equals != std::string::npos && sSettings.SetForThisRun(value.substr(0, equals), value.substr(equals + 1))) continue;
        Tell("The option --set " + value + " is not understood: the key is not known, or the value is not allowed. " + sSettings.Path() + " explains them.");
        *exitCode = 2;
        return false;
    }
    if (!FindDisc(Whole(disc), !sHeadless)) return false;
    *exitCode = 0;
    return true;
}
}
