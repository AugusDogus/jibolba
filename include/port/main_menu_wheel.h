// The other main menu of the player's program, for who has set main_menu = list: the wheel of stones stands at the left edge, its six entries are a list beside it,
// and the logo of the title screen stays at the right. src/options/wheel_menu.cpp is the menu, main_menu_wheel.cpp has its textures.
#ifndef PORT_MAIN_MENU_WHEEL_H
#define PORT_MAIN_MENU_WHEEL_H
#if __GNUC__ >= 3
#include "port/types.h"
struct MainMenu;
struct MainMenuItem;

enum { kWheelEntries = 6 };
struct WheelPlace { F32 left, top, width, height; };    // from the left edge of the picture on, whatever its shape is; a screen is 480 high
struct WheelPlaces {
    WheelPlace wheel, frame, logo;
    F32 middleX, middleY, crystal;                      // of the wheel, and how wide the ring with the crystal is
    F32 push;                                           // so much further out is the entry that is lit
    struct { WheelPlace stone; F32 textX, textY, angle; } entries[kWheelEntries];      // the text begins there, textY is its middle; the angle is that of the crystal
};
// The images of frontend.dbl that show the pictures of this menu. A stone has the normal one in its upper half and the lit one in the lower half.
enum WheelImage { kWheelImage = 0, kWheelFrameImage = 1, kWheelCrystalImage = 2, kWheelFirstStoneImage = 3 };

extern "C" {
// ---- main_menu_wheel.cpp ----
void MainMenuWheel__Want(int on);               // the setting
int MainMenuWheel__IsSet();
void MainMenuWheel__Prepare(void* textures);    // the textures of the main menu (frontend.dbl) are loaded; 0: they go away
void MainMenuWheel__BeforePicture();            // before the first command of a picture
int MainMenuWheel__IsWanted();                  // the player wants it, and the textures of this disc are those that its pictures can be made of
void MainMenuWheel__Show(int on);               // the textures are to show the pictures of this menu, or no longer: from the next picture on, or as soon as they are made
int MainMenuWheel__IsReady();                   // they do. Until then nothing of them may be drawn
void MainMenuWheel__GetPlaces(WheelPlaces* places);     // for the pictures that are shown, or are to be
int MainMenuWheel__IsShown();                   // they are to show them, so nobody else may use them
void* MainMenuWheel__LogoTextures();
int MainMenuWheel__IsAtStone(int entry, int isLit, F32 x, F32 y);      // from the left edge of the picture

// ---- wheel_menu.cpp ----
MainMenu* MainMenuWheel__New();                 // a main menu that can be both
int MainMenuWheel__IsOpen();                    // the main menu was set up as this one
int MainMenuWheel__IsAt(const MainMenuItem* item, F32 x, F32 y);        // whether the stone of this entry is seen there on the 4:3 screen
}
#endif
#endif
