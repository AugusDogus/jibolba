#pragma once
// What differs from system to system at the start of the program and at its end. Each system has one file for it: platform_linux.cpp, platform_macos.cpp,
// platform_windows.cpp, platform_phone.cpp (Android and iOS); platform_posix.cpp is shared by all but Windows. A new system needs these functions and no more.
// Files, dialogs and windows are the same everywhere through SDL. All paths and texts are UTF-8.
#include <string>
#include <utility>
#include <vector>

namespace platform {
struct Folders {
    std::string settings;       // the settings file
    std::string player;         // what the player must not lose: the memory card
    std::string cache;          // what can be made again: compiled pipelines
    std::string log;
};
Folders PlayerFolders();                        // where this system keeps such things; "" where it has no place
std::vector<std::string> ImageFolders();        // where the player may have put the disc image: beside the app, or a folder that he can reach on a phone. Each ends with a slash
std::string OlderSettings();                    // the settings file of the older, translated app, or ""
std::string OlderCard();                        // the file of its memory card, or ""
std::vector<std::pair<std::string, std::string>> StandardSettings();    // settings that begin with another value than elsewhere (settings.cpp)
std::vector<std::string> Arguments(int argc, char** argv);              // of the command line, without the program's name

bool HasTerminal();                             // somebody reads what the program prints
bool PrintInto(const std::string& file);        // from now on stdout and stderr go to the end of this file
bool LockFile(const std::string& file);         // false: another program has locked it. The lock holds as long as this program runs
// What a thread did, in nanoseconds since its start; -1 where the system does not say.
struct ThreadTimes {
    long long ran = -1, waited = -1;            // on a processor, and for one although it had work
    long long pages = -1;                       // of memory that it had to wait for, because they were on a drive or swapped out; only of the thread that asks
};
int ThisThread();                               // a number for TimesOf, on any thread. It stays valid
ThreadTimes TimesOf(int thread);
double Load();                                  // how many threads want a processor, of all programs, in the last minute; -1 where the system does not say
// The whole program gets a processor before others, where the priority of its threads is not enough for that. What came of it, for the log; "" where there is nothing to do.
std::string GoBeforeOthers();
std::string TimeAndSystem();                    // for the first line of the log

// When the program dies, the place goes to stderr, and it is started once more with `arguments`, to tell the player: a program that has died cannot open
// a window itself. Where a program cannot start another one, the system says it in its own way.
void OnCrash(const std::vector<std::string>& arguments);
// Starts the program anew in the place of this one. Returns only if that cannot be done.
void StartAgain(const std::vector<std::string>& arguments);
}
