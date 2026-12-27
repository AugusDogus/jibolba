// The Options menu of the port (src/options), as the game's own menus call it. On the console "Options" is the screen with sound and rumble; here that
// screen is one of several pages.
#ifndef PORT_OPTIONS_H
#define PORT_OPTIONS_H
#if __GNUC__ >= 3
extern "C" {
int OptionsMenu__Open();            // "Options" was chosen; 0: there are no pages, open the screen with sound and rumble
int OptionsMenu__Return();          // that screen has closed; 0: go back to where "Options" was chosen
void OptionsMenu__Delete();         // the menus of the level go away
}
#endif
#endif
