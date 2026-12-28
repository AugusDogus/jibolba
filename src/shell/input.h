#pragma once
// Game controllers, keyboard and touch screen in the four ports of the console, and the rumble motors.
//
// The first port is player 1, the others are the other players of the Dinky Games. A controller takes the lowest port without one when a button on it is pressed for
// the first time, so it does not matter in which order they were connected, or whether more are lying about. One that was pulled out and comes back has its port at
// once. The keyboard and the touch screen play in the port that they are given, together with the controller there.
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
struct Port {
    bool connected;
    unsigned buttons;           // 1 << Control
    int stickX, stickY, cX, cY; // -100 to 100, as far as a stick of the console goes; up and right are positive
    int triggerL, triggerR;     // 0 to 255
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
bool SetKey(Control control, const char* key);      // SDL's name of a key on a US keyboard ("Return", "W", "Left Shift"). A key has one control. false: no such key
std::string Key(Control control);           // that name, "" if there is none
void CatchKey(void (*function)(const char* key));   // the next key goes there by its name, "" for Escape, and not into the game; 0: no longer
// What Escape presses: asked each time it goes down, since "back" and "pause" are two buttons of the console. Without a function it does nothing.
void OnEscape(Control (*control)());
// Whether the key for A presses START now, asked each time it goes down: on the title screen, where START is all that does something, Return is the key one tries.
void OnKeyA(bool (*isStart)());

// The ports whose controller was pulled out while somebody played with it, as bits, until one takes its place or he plays on by keyboard or touch. The game itself does
// not notice; options/hints.h pauses it and tells the player.
unsigned Lost();

// For hints
enum Device { kNobody, kKeyboard, kController, kTouch };
Device LastDevice(int port);                // with what somebody played in this port last
// What is written on it: "Cross", "Right Bumper", "Return". The names are those of LastDevice, and change with it; before anybody has played, those of a controller, if
// one is there, or of the keyboard. "" if there is no such button.
std::string Name(int port, Control control);

// Whose buttons Name names. The touch screen has the signs of the console, and so has a GameCube controller.
enum Style { kConsoleStyle, kKeyStyle, kXboxStyle, kPlayStationStyle, kNintendoStyle };
Style StyleOf(int port);

// The buttons on the screen, for whoever draws over the picture. Empty while the last player has not used his fingers.
std::vector<touch::Shape> TouchShapes();            // in the coordinates of the window
void ShowTouch(bool on);                            // before the first touch. Start does it on a phone
void SetTouchScreen(const touch::Screen& screen);   // Start and OnEvent do it with the size of the window
}
