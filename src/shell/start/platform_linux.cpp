// Linux: the folders of the XDG rules, also inside an AppImage.
#include "platform.h"
#include <algorithm>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_process.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_timer.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

namespace {
std::string Base(const char* variable, const char* inHome)
{
    const char* set = getenv(variable);
    if (set && *set == '/') return set;
    const char* home = getenv("HOME");
    return home && *home ? std::string(home) + "/" + inHome : "";
}
std::string Under(const std::string& base, const char* name) { return base.empty() ? "" : base + "/" + name; }

constexpr char kWeight[] = "1000";      // of 100 that every app has

// The control group of this program, "/user.slice/.../app-jibolba-1234.scope"; "" without such groups.
std::string Group()
{
    std::string path;
    char line[1024];
    if (FILE* file = fopen("/proc/self/cgroup", "r")) {
        while (fgets(line, sizeof(line), file)) if (!strncmp(line, "0::/", 4)) path = std::string(line + 3, strcspn(line + 3, "\n"));
        fclose(file);
    }
    return path;
}
std::string Last(const std::string& path) { return path.substr(path.rfind('/') + 1); }

// All groups around this program that have its name.
bool Raise(const std::string& group)
{
    bool raised = false;
    for (size_t from = 0; from < group.size();) {
        const size_t end = std::min(group.find('/', from + 1), group.size());
        const std::string name = group.substr(from + 1, end - from - 1);
        from = end;
        if (name.rfind("app-", 0) || name.find("jibolba") == std::string::npos) continue;
        FILE* file = fopen(("/sys/fs/cgroup" + group.substr(0, end) + "/cpu.weight").c_str(), "r+");
        if (!file) continue;
        const bool written = fputs(kWeight, file) >= 0;
        raised |= !fclose(file) && written;
    }
    return raised;
}

// A new group beside this one, with this program alone in it.
bool AskForGroup(const std::string& group)
{
    const std::string pid = std::to_string(getpid()), name = "app-jibolba-" + pid + ".scope", slice = Last(group.substr(0, group.rfind('/')));
    if (slice.size() < 7 || slice.compare(slice.size() - 6, 6, ".slice")) return false;
    const char* words[] = { "busctl", "--user", "--timeout=2", "call", "org.freedesktop.systemd1", "/org/freedesktop/systemd1", "org.freedesktop.systemd1.Manager",
        "StartTransientUnit", "ssa(sv)a(sa(sv))", name.c_str(), "fail", "4", "PIDs", "au", "1", pid.c_str(), "Slice", "s", slice.c_str(), "CPUWeight", "t", kWeight,
        "Description", "s", "Jibolba", "0", nullptr };
    const SDL_PropertiesID how = SDL_CreateProperties();
    SDL_SetPointerProperty(how, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, words);
    for (const char* stream : { SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROP_PROCESS_CREATE_STDERR_NUMBER }) SDL_SetNumberProperty(how, stream, SDL_PROCESS_STDIO_NULL);
    SDL_Process* asked = SDL_CreateProcessWithProperties(how);
    SDL_DestroyProperties(how);
    if (!asked) return false;
    int code = -1;
    const bool ended = SDL_WaitProcess(asked, true, &code);
    SDL_DestroyProcess(asked);
    return ended && !code;
}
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

// Desktops with systemd start apps in control groups. Priorities then only count among the threads of one group, and between the groups the weights decide, which are all
// 100. A group that is there for this game alone ("app-jibolba-1234.scope", or a slice around it) gets more. Some launchers are a service and start all apps in their own
// group: then the game asks systemd for one, in the same slice, so that all limits of that still hold. Every other group, such as that of a terminal with all that
// runs in it, or one that somebody has made on purpose, stays as it is.
std::string GoBeforeOthers()
{
    std::string group = Group();
    const auto sentence = [&] { return "This game gets a processor before other apps (" + Last(group) + ")"; };
    if (Raise(group)) return sentence();
    const char* main = getenv("SYSTEMD_EXEC_PID");      // of a service. If that is this game, somebody has made the service for it
    const bool isGuest = group.size() > 8 && !group.compare(group.size() - 8, 8, ".service") && !(main && atoi(main) == getpid());
    if (isGuest && AskForGroup(group)) {
        for (int i = 0; i < 50 && Last(group).rfind("app-jibolba-", 0); i++) {      // systemd does it a little later
            SDL_Delay(5);
            group = Group();
        }
        if (!Last(group).rfind("app-jibolba-", 0)) return sentence();
    }
    return group.size() < 2 ? "" : "This game shares the processors evenly with other apps (" + Last(group) + ")";
}
}
