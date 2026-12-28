#pragma once
// The settings that a player finds in the game's Options menu: which there are, their values, and who carries them out. The table is in options.cpp, the pages
// that show it are options_menu.cpp.
//
// A part of the port (window, picture, controllers, ...) says with Provide which settings it carries out. A setting that nobody provides is not in the menu, and a
// page without settings neither, so a system without a window simply has no "Full Screen". Until ShowPages is called, Options opens the game's own screen with
// sound and rumble directly, as on the console; programs that are compared with the console leave it at that.
//
// Keys and values are those of the settings file ("fullscreen", "on"). A value is always one that the table allows. Nothing here may change the course of the game.
#include <string>

namespace options {
enum When { kAtOnce, kAtNextStart };        // when a new value shows; the menu tells the player of the second

// `apply` gets the value that holds now, and each later one. It is called on the thread of the game, in the middle of a picture: what has to happen elsewhere or
// between two pictures only notes the value. For something that is done and not set ("quit") it is called with "" when the player has chosen it.
void Provide(const char* key, void (*apply)(const char* value), When when = kAtOnce);

const char* Get(const char* key);                       // the value that holds now; "" if there is no such setting
// The three below give false, and change nothing, if there is no such setting or it cannot have this value.
bool Load(const char* key, const char* value);          // from the settings file
bool SetDefault(const char* key, const char* value);    // where a system needs another default than the table; also the value, unless one was loaded before
bool Set(const char* key, const char* value);           // the player wants it without the menu, for instance with a key: carried out and kept
void Step(const char* key, int by);                     // the same with the next value (1) or the one before (-1); behind the last comes the first

// Called with each value that is to be kept: the place to write the settings file.
void OnKeep(void (*keep)(const char* key, const char* value));

// For the keys of the keyboard: `listen` waits for the next one, which must not reach the game, and gives its name to `Key`; with false it waits no longer.
// Escape ends the waiting without a key: "".
void ProvideKeys(void (*listen)(bool on));
void Key(const char* name);

// An action that has something to say, at once or later, says it on a page of its own: the note, which stays until the player goes back or another one takes its
// place. An empty text takes it away. May be called at any time; the menu shows it with its next picture, and nothing happens if none is open.
void Say(const std::string& title, const std::string& text);
bool IsSaying();                                        // false once the player has gone back: then he does not wait for an answer any more

void ShowPages();                                       // from now on Options opens the menu with all pages
}
