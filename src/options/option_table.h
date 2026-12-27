#pragma once
// The table of the settings, for the pages of the Options menu (options_menu.cpp).
#include "options.h"

namespace options {
enum Page { kMenuPage, kPicturePage, kLookPage, kControlsPage, kGamePage, kQuitPage, kPageCount };      // kMenuPage: the entries that lead to the others; kQuitPage: the question before leaving

enum Kind {
    kSwitch,        // two values, the first is "on"
    kChoice,        // one of several, in the order of the table
    kBar,           // off or 0.1 to 1.0, in ten steps
    kAction         // something that is done when it is chosen
};
struct Choice {
    const char* value;
    const char* label;
};
struct Option {
    Page page;
    Kind kind;
    const char* key;
    const char* label;
    const char* help;           // one line below the entries
    const char* initial;
    const Choice* choices;      // up to one without a value
    const char* needs;          // key of a switch that must be on for this to show, or 0
};

int Count();
const Option& At(int i);
bool IsProvided(int i);
bool IsUsable(int i);               // provided, and the switch it needs is on
bool ShowsAtNextStart(int i);
const char* ValueLabel(int i);      // of a choice
bool IsOn(int i);                   // of a switch
int BarSteps(int i);                // of a bar, 0 to 10

// The menu tries values, which are carried out at once, and keeps or forgets all of them when it is left.
bool Try(int i, int by, bool around);       // the next value in this direction; false: there is none. around: behind the last comes the first
bool CanMove(int i, int by);          // whether there is one
void TryDefaults(Page page);
void Keep();
void Forget();
void Act(int i);
bool PagesShown();
int OpenPage();             // the page that is open now, -1: none
}
