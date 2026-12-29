// The logo of the title screen and of the main menu as a list, with four times the dots in the player's program (src/options/main_menu_logo.cpp). It is made of the
// console's while the title is shown, which takes some seconds; until then, and in the original look, one sees the console's.
#ifndef PORT_MAIN_MENU_LOGO_H
#define PORT_MAIN_MENU_LOGO_H
#if __GNUC__ >= 3
extern "C" {
extern bool gHostLogo;                      // set before the game starts, by a program that wants it
void MainMenuLogo__Use(void* textures);     // the logo's textures (titlescr.dbl) are loaded: begins to make it. 0: they go away
void MainMenuLogo__BeforePicture();         // before the first command of a picture: gives the texture its picture
void MainMenuLogo__SetMoving(int on);       // meanwhile it gets no sharper
int MainMenuLogo__IsSharp();                // it is the new one, all of it
void MainMenuLogo__Finish();                // for tests: waits until it is made
}
#endif
#endif
