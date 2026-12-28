#pragma once
// The table of the settings, for the pages of the Options menu (options_menu.cpp).
#include "options.h"

struct MenuPanel;

namespace options {
// kMenuPage: the entries that lead to the others up to kQuitPage, the question before leaving. The three behind it are opened from kControlsPage; kNotePage has what an
// action of kGamePage says (options::Say).
enum Page { kMenuPage, kPicturePage, kLookPage, kControlsPage, kGamePage, kQuitPage, kButtonKeysPage, kStickKeysPage, kViewKeysPage, kNotePage, kPageCount };

enum Kind {
    kSwitch,        // two values, the first is "on"
    kChoice,        // one of several, in the order of the table
    kBar,           // off or 0.1 to 1.0, in ten steps
    kKey,           // a key of the keyboard or the mouse
    kLink,          // leads to another page; is there if that has settings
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
    Page to;                    // of a link
    const char* whilePlaying;   // of an action that has to wait until no level runs: the line that says so in place of `help`; 0: it can always be done
};

int Count();
const Option& At(int i);
bool IsProvided(int i);
bool IsUsable(int i);               // provided, and the switch it needs is on
bool ShowsAtNextStart(int i);
bool HasSettings(Page page);        // whether anything on it is provided
const char* ValueLabel(int i);      // of a choice or a key
bool IsOn(int i);                   // of a switch
int BarSteps(int i);                // of a bar, 0 to 10

// The menu tries values, which are carried out at once, and keeps or forgets all of them when it is left.
bool Try(int i, int by, bool around);       // the next value in this direction; false: there is none. around: behind the last comes the first
bool CanMove(int i, int by);          // whether there is one
void ListenForKey(int i);           // the next key of the keyboard is tried for this; a key that another setting has changes places with it
void StopListening();
int ListensFor();                   // -1: nothing
void TryDefaults(Page page);
void Keep();
void Forget();
void Act(int i);
bool PagesShown();
int OpenPage();             // the page that is open now, -1: none
const char* SelectedLabel();        // of the entry that is selected on it; "": no page is open
MenuPanel* OpenPanel();     // the window of this page, 0: none

struct Note { std::string title, text; };
const Note& LastNote();
bool TakeNote();            // whether there has been a new one since the last call
void DropNote();            // the player has gone back
}
