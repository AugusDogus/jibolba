// The Options menu of the port (src/options), as the game's own menus call it. On the console "Options" is the screen with sound and rumble; here that
// screen is one of several pages.
#ifndef PORT_OPTIONS_H
#define PORT_OPTIONS_H
#if __GNUC__ >= 3
struct AudioOptionsMenu;
extern "C" {
int OptionsMenu__HasPages();        // the player's menus, with a row for the pointer
void OptionsMenu__PlaceSound(AudioOptionsMenu* menu, int players);
int OptionsMenu__Open();            // "Options" was chosen; 0: there are no pages, open the screen with sound and rumble
int OptionsMenu__Return();          // that screen has closed; 0: go back to where "Options" was chosen
void OptionsMenu__Delete();         // the menus of the level go away
// The question before the program ends. Only a program with these pages that can be ended ("quit" is provided) has it, so "Quit Game" is not in the main menu of the others.
int OptionsMenu__CanQuit();
int OptionsMenu__AskToQuit();       // from the title screen or the main menu, to which "No" leads back; 0: this program does not ask
int OptionsMenu__IsAsking();        // on the title screen
void TitleScreen__ShowLogo(int on); // from menus/title_screen.cpp: the question takes its place
int TitleScreen__AsksToQuit();      // looks for the press that asks; whether the question is open
}
#endif
#endif
