#pragma once
// The start of the player's program, up to the moment in which the game can begin: the player's folders, the log, one instance, the settings and the disc image.
#include "platform.h"
#include "settings.h"
#include <string>
#include <vector>

namespace app {
// `arguments` are those of platform::Arguments. false: the program must end with this exit code. The player was told why. `rest` gets the options that are not of this file, in their order: the program
// looks at them, and says so with Tell if it does not know one either. With --headless among them nothing is ever asked or shown.
bool Start(const std::vector<std::string>& arguments, std::vector<std::string>* rest, int* exitCode);

Settings& PlayerSettings();
const platform::Folders& Folders();                 // they exist after Start

std::string OlderCard();                            // platform::OlderCard, but "" if the program was started with --folder
// The file of the player's memory card, in the folder `player`. If there is none yet and `older` is a card of the older app, it begins as a copy of that.
std::string CardFile(const std::string& older = OlderCard());

void Tell(const std::string& text);                 // an error in a message window, or on the terminal if there is one. Also goes to the log
[[noreturn]] void Restart();                        // the program from its beginning, as the console's reset
[[noreturn]] void End(int exitCode);                // leaves without destroying the game's global objects

// The questions to the player. The program asks with the system's own windows; a test can answer in his place.
struct Dialogs {
    int (*ask)(const std::string& text, const std::vector<std::string>& buttons);      // the number of the button; the last one if the window was closed; -1 if there is no window
    bool (*pickFile)(std::string* path, std::string* problem);     // false: nothing was picked; `problem` if the system has no file dialog
};
extern Dialogs gDialogs;

// The disc image: the one of the settings, else the first right one in a folder where the player may have put it, else the one that he picks, which is remembered.
bool FindDisc(const std::string& fromCommandLine, bool mayAsk);
}
