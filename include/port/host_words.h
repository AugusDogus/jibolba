// What the game says about the console's own things: the memory card in slot A, the POWER button, the disc and the booklet. A host has none of them, so there
// the player reads what is true for him: his saved games are in a file, the save file, and the game's data in the image of the disc.
//
// Only the words differ, never the place, the time or the entries of a message; the pause menu alone has an order of its own (gHostPauseOrder). Every program but
// the player's shows the console's words, so that its pictures can be compared with the reference.
#ifndef PORT_HOST_WORDS_H
#define PORT_HOST_WORDS_H
#if __GNUC__ >= 3
extern "C" bool gHostWords;             // set before the game starts
#define HOST_WORDS(console, host) (gHostWords ? HostWords::host : console)
// The pause menu of the player's program begins with what one needs most and ends with the way out, and a Dinky game has no potions in it. The same buttons
// choose something else then, so a tape says which order it was recorded with (sdk/input_tape.h), and whoever plays it gets that one.
extern "C" bool gHostPauseOrder;        // set before the game starts, by Pad__Play for a tape
extern "C" bool gHostPauseOrderSeen;    // the pause menu was open with this order
namespace HostWords {
const char kFindingSaves[] = "Looking for your saved games.";
const char kReadingSaves[] = "Your saved games\nare being read.";
const char kLoading[] = "Your saved game\nis being loaded.";
// What was saved before stays whole if the program ends here, but the new save is lost.
const char kSaving[] = "Your game is being saved.\nPlease do not close the game until this is done.";
const char kDeleting[] = "The saved game\nis being deleted.\nPlease do not close the game until this is done.";

// To format is to begin a new file. The old one gets another name (CARDFormat).
const char kAskNewFile[] = "The save file cannot be read.\nDo you want to start a new one?";
const char kNewFileTitle[] = "New Save File?";
const char kNewFileEntry[] = "New Save File";
const char kConfirmNewFile[] = "The old save file is kept under another name. Do you want to start a new one without saved games?";
const char kMakingFileTitle[] = "New Save File";
const char kMakingFile[] = "The new save file\nis being made.\nPlease do not close the game until this is done.";
const char kFileMade[] = "The new save file is ready.";

const char kNoSaveFile[] = "The save file\ncannot be used.";
const char kNoSaveFileRetry[] = "The save file cannot be used.\nDo you wish to retry?";
const char kSaveFileError[] = "The save file cannot be read or written.";
const char kSaveFileGone[] = "The save file cannot be used any more.  The autosave function has been disabled.  To re-activate, save the game manually.";
const char kNoSavedGame[] = "There is no saved game of Tak 2: The Staff of Dreams.";
const char kSavedGameDamaged[] = "One of your saved games is damaged. It needs to be deleted.";
const char kSaveFailed[] = "Your game could not be saved. Its data may be damaged.";
// With the blocks of one game and of all three. A file is full only if it came from elsewhere, with saves of other games.
const char kNoRoomForMore[] = "There is not enough space in the save file. A new saved game needs %d blocks.  Existing games may be loaded and overwritten. "
                              "Up to %d blocks are needed to save 3 games.";
const char kNoRoom[] = "There is not enough space in the save file. A saved game needs %d blocks.  Up to %d blocks are needed to save 3 games.";
const char kQuit[] = "Quit Game";       // on the console this entry leads to its menu, where files can be deleted; here the program ends

// Leaving a level. A Dinky game that was chosen in the temple leads back to it.
const char kToMainMenu[] = "Main Menu";
const char kToTemple[] = "Dinky Temple";
const char kAskMainMenu[] = "Main Menu?";
const char kControls[] = "Controls";
const char kLosesProgress[] = "What you have not saved is lost.";

const char kDiscImage[] = "The disc image cannot be read any more. It is damaged or was changed, or its drive is gone. The game goes on when it is back.";
}
#else
#define HOST_WORDS(console, host) console
#endif
#endif
