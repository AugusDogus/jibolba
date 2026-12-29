// The main menu of the player's program (src/options/main_menu_ring.cpp): six entries with equal places around the ring, "Quit Game" among them. The console's has five.
#ifndef PORT_MAIN_MENU_RING_H
#define PORT_MAIN_MENU_RING_H
#if __GNUC__ >= 3
#include "math/vec.h"
#include "port/types.h"
extern "C" {
// The buttons go another way through this menu, so a tape says which one it was recorded with (sdk/input_tape.h), and whoever plays it gets that one.
extern bool gHostMainMenu;              // set before the game starts, by a program that can be ended (OptionsMenu__CanQuit), or by Pad__Play for a tape
extern bool gHostMainMenuSeen;          // it was open

// The entries from the upper left one on, line by line: the left one of a row has an even number.
enum RingEntry { kRingNewAdventure, kRingLoadGame, kRingOptions, kRingExtras, kRingDinkyGames, kRingQuitGame, kRingEntries };
struct RingPlace { F32 left, top, width, height; };     // on the 4:3 screen of the menus

// The textures of the main menu (frontend.dbl) are loaded: begins to make the pictures of this menu from them, on a thread of its own. 0: they go away.
void MainMenuRing__Prepare(void* textures);
void MainMenuRing__BeforePicture();     // before the first command of a picture: gives the textures their pictures
int MainMenuRing__IsOn();               // whether the main menu is this one: also that the textures are those that its pictures can be made of
void MainMenuRing__Finish();            // the menu opens: waits for the pictures if they are not ready
int MainMenuRing__Update();             // in each picture. 1: the pictures or the shape of the whole picture have changed, and with them their places
int MainMenuRing__IsWideEnough();       // 0: for a moment the whole picture is wider than what they are made for, until those for this shape are ready
RingPlace MainMenuRing__WallPlace();    // in place of the left half of the background
RingPlace MainMenuRing__FramePlace();   // in place of the right one, in front of the stones
RingPlace MainMenuRing__StonePlace(int entry);
F32 MainMenuRing__StoneEnd(int entry);  // at the ring
Vec2f MainMenuRing__TextPlace(int entry);               // the middle of the text
int MainMenuRing__IsAt(int entry, F32 x, F32 y);        // whether its stone is seen there
int MainMenuRing__Neighbour(int entry, int right, int down);    // where a button leads, or -1
}
#endif
#endif
