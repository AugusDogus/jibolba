#pragma once
// Game controllers, keyboard with mouse, and touch screen in the four ports of the console, and the rumble motors.
//
// The first port is player 1, the others are the other players of the Dinky Games. A controller takes the lowest port without one when a button on it is pressed for
// the first time, so it does not matter in which order they were connected, or whether more are lying about. One that was pulled out and comes back has its port at
// once. The keyboard and the touch screen play in the port that they are given, together with the controller there. The mouse belongs to the keyboard.
//
// Everything here belongs to the first thread, on which the game runs as well. Nothing depends on a clock, so a tape of what Read gave is the same run again; only the
// motors look at the time. No header of the game is included here, nor its types: game_input.cpp hands this to the console's library.
#include <string>
#include <vector>
#include "input_touch.h"
union SDL_Event;

namespace input {
enum { kPorts = 4 };
// What a console's controller has. The first twelve are buttons.
enum Control {
    kLeft, kRight, kDown, kUp, kZ, kR, kL, kA, kB, kX, kY, kStart, kButtons,
    kStickLeft = kButtons, kStickRight, kStickDown, kStickUp, kCLeft, kCRight, kCDown, kCUp, kControls
};
// What the keys and the buttons of the mouse do. Which button of the console that is depends on where the player is; a key has one action, and an action one key.
enum Action {
    kJump, kAttack, kThrow, kUse, kPower, kWeapon, kReady, kPause,
    kCareful,                                   // walks slowly while it is held
    kForward, kBack, kGoLeft, kGoRight, kViewUp, kViewDown, kViewLeft, kViewRight, kActions
};
// Where the player is. The first three have a free pointer; in the others the mouse looks around.
enum Where { kElsewhere, kTitle, kMenu, kFoot, kRiver, kBoard, kCatapult, kFlea, kTelescope, kCannon };      // kElsewhere: logos, movies, loading
struct Place {
    Where now, play;                            // play: what it is when the menu closes
    Control back;                               // what leads back in this menu
    Control backInPlay = kB;                    // the same for play, where that is a menu itself
    bool goesOn = false;                        // a menu in which there is nothing to point at: any click goes on, and no pointer is shown
    float shape = 4 / 3.0f;                     // width : height of the picture, for the place of the pointer
    Control wheelUp = kUp, wheelDown = kDown;   // where the wheel goes in a menu: to the left and right where one thing is beside the other
};
struct Port {
    bool connected;
    unsigned buttons;           // 1 << Control
    int stickX, stickY, cX, cY; // -100 to 100, as far as a stick of the console goes; up and right are positive
    int triggerL, triggerR;     // 0 to 255
    int lookX, lookY;           // how far the mouse has turned the view since the last reading, 65536 for a full turn; right and up are positive
    // The pointer in a menu, since the last reading; where it is, or was at the click, in sixteenths of 1/480 of the height of the picture, from the upper left corner of
    // the 4:3 screen that is the middle of the picture
    bool moved, clicked, held;
    bool beside;                // that place is not in the picture, but in a black bar of the window
    int pointX, pointY;
};

// Behind the start of SDL (window::Open). Finds the controllers that are there already.
void Start();
void Stop();
void OnEvent(const SDL_Event& event);       // every event of SDL
void Read(Port* ports);                     // all four, once for each reading of the game: a press between two readings is seen for some readings, however short it was
void Connect();                             // from now on the game reads its controllers here, and its motors run here (game_input.cpp)

// true: the game stands still or somebody else has the controllers. Nothing is pressed for the game and no motor runs. Buttons that are still down at the end
// count only when they are pressed anew.
void Rest(bool on);

// Settings
void SetKeyboardPort(int port);             // 0 to 3, or -1: the keyboard does not play. At first 0
int KeyboardPort();                         // where it plays now: in the first port as long as nobody else has played there
void SetTouchPort(int port);                // the same for the touch screen
void SetRumble(float strength);             // 0 to 1, at first 0.5. The game has its own switch for each player
void SetMotors(unsigned ports);             // the motors that shall run from now on, bit 0 for the first port
void Swap(int port, int other);             // the controllers of two ports change places
// SDL's name of a key on a US keyboard ("Return", "W", "Left Shift") or one of key_names.h. false: no such key. An action that had the key loses it.
// Beside these keys, always: the arrows are the D-pad; Escape goes back in a menu and pauses the game; Return is A, and START on the title; in a menu the left button of
// the mouse is a click at what the pointer is at (Port::clicked), the right one and Backspace go back, Delete is Y, and the wheel goes up and down. While the wheel has no action it changes the weapon, and zooms the telescope.
bool SetKey(Action action, const char* key);
std::string Key(Action action);             // that name, "" if there is none
void CatchKey(void (*function)(const char* key));   // the next key goes there by its name, "" for Escape, and not into the game; 0: no longer
void OnPlace(Place (*place)());             // asked for each press, which stays what it was until the key goes up. Without a function the player is on foot
Where PlaceToPlay();                        // Place::play of now
void SetMouse(float speed, bool inverted);  // 0 to 1, at first 0.5: 0.07 degrees for each count of the mouse. inverted: away from the player looks down
// Whether the window keeps the pointer now, out of sight (window.cpp): while somebody plays, by keyboard and mouse or by controller. It is free in menus, without the focus
// until somebody plays on, and beside a controller if the mouse does not turn the view (SetMouse).
bool HoldsPointer();
bool CatchesPointer();                      // it does, and the mouse turns the view: not after a controller until the mouse has moved far enough, or clicks
bool HidesPointer();                        // it is free, but there is nothing to point at
bool ShowsPointer();                        // it can point at something, and nobody plays by controller: it stays in sight also while it rests, because a click counts where it is

// The ports whose controller was pulled out while somebody played with it, as bits, until one takes its place or he plays on by keyboard or touch. The game itself does
// not notice; options/hints.h pauses it and tells the player.
unsigned Lost();

// For hints
enum Device { kNobody, kKeyboard, kController, kTouch };
Device LastDevice(int port);                // with what somebody played in this port last
// What is written on it: "Cross", "Right Bumper", "Space", "Mouse Left". The names are those of LastDevice, and change with it; before anybody has played, those of a controller, if
// one is there, or of the keyboard. "" if there is no such button.
// us: for a key its name on a US keyboard, as Key gives it.
std::string Name(int port, Control control, bool us = false);
std::string NameIn(int port, Control control, Where where, bool us = false);    // the same for another place than that of now
std::string NameInPlay(int port, Control control, bool us = false);             // and for Place::play

// Whose buttons Name names. The touch screen has the signs of the console, and so has a GameCube controller.
enum Style { kConsoleStyle, kKeyStyle, kXboxStyle, kPlayStationStyle, kNintendoStyle };
Style StyleOf(int port);

// The buttons on the screen, for whoever draws over the picture. Empty while the last player has not used his fingers.
std::vector<touch::Shape> TouchShapes();            // in the coordinates of the window
void ShowTouch(bool on);                            // before the first touch. Start does it on a phone
void SetTouchScreen(const touch::Screen& screen);   // Start and OnEvent do it with the size of the window
}
