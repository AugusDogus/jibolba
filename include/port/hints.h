// The hints that depend on the player's device (src/options/hints.h), as the game's own code calls them. Without a device all of them leave the game as it is.
#ifndef PORT_HINTS_H
#define PORT_HINTS_H
#if __GNUC__ >= 3
struct DatabaseFile;
struct MenuItem;
struct MenuList;
struct DinkyMenu;
struct Vec3f;

// What the picture of a button in a menu stands for (MenuItem::buttonUse). One button of the console can be two keys: B is Escape in a menu and an attack in the level.
enum ButtonUse {
    kInMenu,                // what it does in the menus: the rows at the foot of a window
    kInPlay,                // what it does when the player goes on
    kLooksAround,           // the mouse, if that is what turns the view
    kKeyOfRow, kKeysOfRows = 8      // the key that Hints__SetKey has given to this row of a page
};
extern "C" {
void Hints__FindPictures(DatabaseFile* gadgets);    // the database with the pictures of the menus was loaded; it stays
void Hints__FindSign(DatabaseFile* pictures);       // the database with the pictures of the level's display was loaded: one of them, that Jibolba has a hint, shows a button
void Hints__BeforePicture();                        // before the first command of a picture
// An item that shows the picture of a button gets that of the player's device instead, and its corners come closer together, so that it is not stretched.
void Hints__ShowButton(MenuItem* item, Vec3f* corners);
void Hints__SetKey(int row, const char* key);       // a key by its name in the settings
const char* Hints__StartText();                     // the text of the title screen, "Press START"
const char* Hints__Text(const char* text);          // a hint in which the name of the console's stick is that of the player's device. Valid until the next call
const char* Hints__WithoutSigns(const char* text);  // the text with spaces for the signs under the pictures of the buttons, if those are others. Valid until the next call
// The page "Control Information", which the player's program calls "Controls": Jibolba's hint, and what else a player with keyboard and mouse needs. True if there is more than before.
bool Hints__AddControls(MenuList* list, int walkId, int lookId, int powerId, int hintId);
bool Hints__AreControlsOld();                       // the player has taken another device since then, for which the list would be another one
void Hints__ListControls(DinkyMenu* menu);          // the page with the console's controller becomes a list of the player's own buttons
bool Hints__HasMouse();                             // whether the first player looks around with the mouse
// The Dream Juju asks the player to rotate the C stick, and waits until he has. Whoever has no C stick reads what he has to do.
void Hints__BeginLookLesson();
void Hints__EndLookLesson();
// The game's table of hints has opened the hint box, or closed it: because its time was up, or because it is not true any more. While the player cannot act, a hint that
// names a button is hidden, and he reads it afterwards for as long as he has missed it. The table goes on as if it were shown.
void Hints__OnOpened(const char* text, float seconds);
void Hints__OnClosed(int isTimeUp);
void Hints__UpdateMessage();                        // before the menus of the level are drawn
void Hints__DeleteMessage();                        // these menus go away
}
#endif
#endif
