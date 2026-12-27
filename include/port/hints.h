// The hints that depend on the player's device (src/options/hints.h), as the game's own code calls them. Without a device all of them leave the game as it is.
#ifndef PORT_HINTS_H
#define PORT_HINTS_H
#if __GNUC__ >= 3
struct DatabaseFile;
struct MenuItem;
struct Vec3f;
extern "C" {
void Hints__FindPictures(DatabaseFile* gadgets);    // the database with the pictures of the menus was loaded; it stays
void Hints__BeforePicture();                        // before the first command of a picture
// The corners of an item that shows the picture of a button: closer together if another picture is in its place, so that it is not stretched.
void Hints__FitCorners(const MenuItem* item, Vec3f* corners);
const char* Hints__StartText();                     // the text of the title screen, "Press START"
const char* Hints__Text(const char* text);          // a hint in which the name of the console's stick is that of the player's device. Valid until the next call
const char* Hints__WithoutSigns(const char* text);  // the text with spaces for the signs under the pictures of the buttons, if those are others. Valid until the next call
void Hints__UpdateMessage();                        // before the menus of the level are drawn
void Hints__DeleteMessage();                        // these menus go away
}
#endif
#endif
