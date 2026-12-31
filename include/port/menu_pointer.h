// The pointer of a mouse in the menus (src/game/menus/menu_pointer.cpp). The console does not have one.
#ifndef PORT_MENU_POINTER_H
#define PORT_MENU_POINTER_H
#if __GNUC__ >= 3
#include "port/types.h"
struct AlchemyCardMenu;
struct ButtonHint;
struct ButtonHintBar;
struct MainMenuBase;
struct MenuItem;
struct MenuList;
struct PauseMenu;
struct TextItem;

// What the pointer has done since the last reading of the controllers.
struct PadPoint {
    enum { kMoved = 1, kClicked = 2, kHeld = 4 };       // kHeld: the button is still down
    S16 x, y;               // where it is, or where the click was, in sixteenths of the menus' units: 640 x 480 for the 4:3 screen, which is the middle of a wider picture
    U8 did;                 // 0: nothing
    U8 port;                // the player who has the mouse
    U8 isBeside;            // the place is outside the picture, in a black bar of the window, where nothing is to be pointed at
};

// Space inside each side of the list, shared by the blue bar and the mouse.
const float kMenuRowInset = 12.0f;

extern "C" {
// From sdk/pad.cpp: what has come together since the game took over the controllers the last time. Of a click and what came behind it the click counts.
extern PadPoint gPadPoint;

void MenuPointer__OnPicture();                          // the game has taken over the controllers
int MenuPointer__IsShown();                             // whether a menu that can be pointed at is open
int MenuPointer__IsLit(const TextItem* text);           // whether the pointer is at the button with this label

// A menu that can be pointed at calls Begin once in each picture, and the others only if that is not 0. `window` tells one menu from another: for a moment behind its opening the
// pointer does nothing, because a click was meant for what was there before, and the windows of the game still turn then.
int MenuPointer__Begin(const void* window, int player);
int MenuPointer__TakeClick();                           // whether there was a click that nobody has had yet
int MenuPointer__Holds();                               // whether the button is down since a click that has taken something
int MenuPointer__Place(F32* x, F32* y);                 // on the 4:3 screen; 0: it is beside the picture
// The place in an item as it was drawn last, from its upper left corner in its own units. 0: it was not drawn, or the pointer is beside the picture and does not pull something.
int MenuPointer__Find(MenuItem* item, F32* x, F32* y, int pulls = 0);
int MenuPointer__IsAt(MenuItem* item);

// For a menu with entries of its own: which one is to be lit now, of the one that is lit and the one under the pointer (or 0). *takes: it was clicked at. follows: also while the
// pointer rests, because the menu moves.
const void* MenuPointer__Weigh(const void* lit, const void* under, int follows, int* takes);
// Selects the entry that the pointer has moved to, or that was clicked at; the latter gives 1.
// On the original sound panel the controls extend the list to right. Other lists include the controls in their width.
int MenuPointer__Choose(MenuList* list, float right = 0.0f);
int MenuPointer__Press(MenuItem* icon, TextItem* label);        // whether there was a click at this button; its label is lit while the pointer is there
// The buttons at the foot of a window, but for the two that move the selection and choose. The result is the console's button (GadgetImage) that was clicked at, or 0.
int MenuPointer__PressHint(ButtonHint* hint);
int MenuPointer__PressHints(ButtonHintBar* hints);
// All of that for a window with a list. An entry that was clicked at is selected then, and the result is kGadgetSelect.
int MenuPointer__Poll(MenuList* list, int player);
int MenuPointer__PollAlchemy(AlchemyCardMenu* menu, int player);        // kGadgetSelect, kGadgetY, kGadgetX or 0; it has done the rest itself
int MenuPointer__PollWarp(PauseMenu* menu, int player);                 // kGadgetSelect, kGadgetBack, kGadgetStick for the next place, or 0
// The temple of the Dinky games, whose script is at this step. The pointer moves the choice to the figure at which it is. Where there is one thing after the other, two arrows
// are shown while somebody uses it. The result is as that of PollAlchemy.
int MenuPointer__PollTemple(int player, int step);
void MenuPointer__ShowTempleArrows(int step);           // in each picture, also while the temple takes no input
}
#endif
#endif
