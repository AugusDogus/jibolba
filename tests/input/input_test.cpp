// The controllers, the keyboard and the touch screen of src/shell/input.h, with devices that only exist in SDL. tests/input/check.sh starts it where it cannot see
// the devices of the computer.
//   input_test                                      everything but the game
//   input_test IMAGE TAPE LAST_RETRACE OUT DEVICE   plays the first controller of a tape on DEVICE: "controller", "third" (the last of three),
//                                                   "keyboard", "mouse" (with the arrow keys) or "touch", as events of SDL, and writes OUT/state.tsv and what the game got, OUT/tape.t2rec
//   input_test IMAGE TAPE LAST_RETRACE OUT pointer  another way through the menus, by moving and clicking the mouse only; the tape is not used
//   input_test IMAGE TAPE LAST_RETRACE OUT two      the tape on a controller; behind it a game for two, in which only the second player moves, whose controller is
//                                                   pulled out, which pauses the game, and put back, and the first player goes on by START. OUT/players.tsv: retrace, ports without their
//                                                   controller, number of players, of each player the place and whether the motor runs, and whether the pause menu is open
#include "game/functions.h"
#include "game/engine.h"
#include "game/game_mgr.h"
#include "game/level.h"
#include "game/main_menu.h"
#include "game/menu.h"
#include "game/world.h"
#include "port/main_menu_ring.h"
#include "sdk/dvd.h"
#include "sdk/os_thread.h"
#include "sdk/pad.h"
#include "sdk/vi.h"
#include "probe/unit_order.h"
#include "options/options.h"
#include "shell/input.h"
#include "shell/shortcuts.h"
#include "tests/tape/state_line.h"
#include <SDL3/SDL.h>
#include <math.h>
#include <string>
#include <unistd.h>

extern "C" int Game__Main(int argc, char** argv);
using namespace input;

static int sBad;
#define EXPECT(condition) do { if (!(condition)) { printf("%s:%d: not so: %s\n", __FILE__, __LINE__, #condition); sBad++; } } while (0)

// ---- Devices ----

struct Virtual {
    SDL_JoystickID id = 0;
    SDL_Joystick* joystick = 0;
    int low = -1, high = -1, rumbles = 0;       // what the motors were told last, and how often

    void Plug(int vendor, int product, const char* name)
    {
        SDL_VirtualJoystickDesc d;
        SDL_INIT_INTERFACE(&d);
        d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        d.vendor_id = vendor;
        d.product_id = product;
        d.naxes = SDL_GAMEPAD_AXIS_COUNT;
        d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        d.name = name;
        d.userdata = this;
        d.Rumble = [](void* self, Uint16 low, Uint16 high) {
            Virtual& v = *(Virtual*)self;
            v.low = low;
            v.high = high;
            v.rumbles++;
            return true;
        };
        id = SDL_AttachVirtualJoystick(&d);
        joystick = SDL_OpenJoystick(id);
        if (!joystick) { printf("SDL cannot make a controller: %s\n", SDL_GetError()); _exit(2); }
        Axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -1);
        Axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -1);
    }
    void Unplug()
    {
        SDL_CloseJoystick(joystick);
        SDL_DetachVirtualJoystick(id);
        joystick = 0;
    }
    void Button(SDL_GamepadButton b, bool down) { SDL_SetJoystickVirtualButton(joystick, b, down); }
    void Axis(SDL_GamepadAxis a, float way) { SDL_SetJoystickVirtualAxis(joystick, a, (Sint16)lroundf(way * 32767)); }
};

static void Pump()
{
    SDL_UpdateJoysticks();
    SDL_Event e;
    while (SDL_PollEvent(&e)) OnEvent(e);
}
static void Key(SDL_Scancode code, bool down, SDL_Keymod mod = SDL_KMOD_NONE)
{
    SDL_Event e = {};
    e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    e.key.scancode = code;
    e.key.down = down;
    e.key.mod = mod;
    SDL_PushEvent(&e);
}
static void Finger(int id, SDL_EventType type, float x, float y)
{
    SDL_Event e = {};
    e.type = type;
    e.tfinger.fingerID = id;
    e.tfinger.x = x;
    e.tfinger.y = y;
    SDL_PushEvent(&e);
}
static void Init()
{
    // The real devices of the computer are not for a test: check.sh hides them, and this is for those who start it by hand.
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT, "0x045e/0x02ea,0x054c/0x0ce6,0x057e/0x2009,0x057e/0x0337,0x1234/0x5678");
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) { printf("SDL does not start: %s\n", SDL_GetError()); _exit(2); }
    int count = 0;
    SDL_free(SDL_GetJoysticks(&count));
    if (count) { printf("There are %d real controllers here. Start this by tests/input/check.sh, which hides them.\n", count); _exit(2); }
}

// ---- Without the game ----

static Port p[kPorts];
static bool Pressed(int port, Control c) { return p[port].buttons >> c & 1; }
static void Next() { Pump(); Read(p); }
static void Wait() { for (int i = 0; i < 5; i++) Next(); }      // longer than the shortest press
static unsigned Connected() { return p[0].connected | p[1].connected << 1 | p[2].connected << 2 | p[3].connected << 3; }

static void TestControllers()
{
    Virtual xbox, sony, nintendo, cube, fifth;
    SetKeyboardPort(-1);
    Next();
    EXPECT(Connected() == 0);
    xbox.Plug(0x045e, 0x02ea, "Xbox One Controller");
    Pump();
    Start();                                        // it was there before
    sony.Plug(0x054c, 0x0ce6, "DualSense");
    nintendo.Plug(0x057e, 0x2009, "Pro Controller");
    cube.Plug(0x057e, 0x0337, "GameCube Controller");
    fifth.Plug(0x1234, 0x5678, "Another");
    // the order in which they are used counts, a stick alone does not
    fifth.Axis(SDL_GAMEPAD_AXIS_LEFTX, 1); Next(); EXPECT(Connected() == 0 && Name(0, kA) == "A" && Name(1, kA) == "");
    fifth.Axis(SDL_GAMEPAD_AXIS_LEFTX, 0);
    Virtual* order[] = { &xbox, &sony, &nintendo, &cube, &fifth };
    for (int i = 0; i < 5; i++) {
        order[i]->Button(SDL_GAMEPAD_BUTTON_START, true); Next();
        if (i < kPorts) EXPECT(p[i].buttons == 1u << kStart);
        order[i]->Button(SDL_GAMEPAD_BUTTON_START, false); Wait();
    }
    EXPECT(Connected() == 15 && LastDevice(0) == kController);

    // places of the buttons
    const struct { SDL_GamepadButton button; Control control; } kSame[] = { { SDL_GAMEPAD_BUTTON_SOUTH, kA }, { SDL_GAMEPAD_BUTTON_START, kStart },
        { SDL_GAMEPAD_BUTTON_DPAD_UP, kUp }, { SDL_GAMEPAD_BUTTON_DPAD_LEFT, kLeft }, { SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, kZ }, { SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, kL },
        { SDL_GAMEPAD_BUTTON_WEST, kB }, { SDL_GAMEPAD_BUTTON_EAST, kX }, { SDL_GAMEPAD_BUTTON_NORTH, kY } };
    for (const auto& s : kSame) {
        xbox.Button(s.button, true);
        sony.Button(s.button, true);
        Next();
        EXPECT(p[0].buttons == 1u << s.control && p[1].buttons == 1u << s.control && p[2].buttons == 0);
        xbox.Button(s.button, false);
        sony.Button(s.button, false);
        Wait();
        EXPECT(p[0].buttons == 0 && p[1].buttons == 0);
    }
    // names
    EXPECT(StyleOf(0) == kXboxStyle && StyleOf(1) == kPlayStationStyle && StyleOf(2) == kNintendoStyle && StyleOf(3) == kConsoleStyle);
    EXPECT(Name(0, kB) == "X" && Name(0, kX) == "B" && Name(0, kZ) == "Right Bumper" && Name(0, kStart) == "Menu");
    EXPECT(Name(1, kB) == "Square" && Name(1, kX) == "Circle" && Name(1, kY) == "Triangle" && Name(1, kR) == "R2" && Name(1, kStickUp) == "Left Stick");
    EXPECT(Name(2, kStart) == "+" && Name(2, kL) == "ZL" && Name(2, kA) == "B" && Name(2, kB) == "Y");
    EXPECT(Name(3, kA) == "A" && Name(3, kB) == "B" && Name(3, kX) == "X" && Name(3, kY) == "Y" && Name(3, kL) == "L" && Name(3, kCUp) == "C Stick");

    // sticks and triggers
    xbox.Axis(SDL_GAMEPAD_AXIS_LEFTX, 1); xbox.Axis(SDL_GAMEPAD_AXIS_LEFTY, 0.5f); xbox.Axis(SDL_GAMEPAD_AXIS_RIGHTX, -1); xbox.Axis(SDL_GAMEPAD_AXIS_RIGHTY, -0.25f);
    xbox.Axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -0.2f);        // a virtual trigger goes from -1 to 1
    Next();
    EXPECT(p[0].stickX == 100 && p[0].stickY == -50 && p[0].cX == -100 && p[0].cY == 25 && !Pressed(0, kL) && abs(p[0].triggerL - 102) <= 1);
    xbox.Axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 0.1f); Next(); EXPECT(Pressed(0, kL) && p[0].triggerL == 255);
    xbox.Axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -0.1f); Wait(); EXPECT(Pressed(0, kL));                // a little back is not let go
    xbox.Axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -0.3f); Wait(); EXPECT(!Pressed(0, kL));
    cube.Axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 0.8f); Next(); EXPECT(!Pressed(3, kL) && p[3].triggerL > 200);
    cube.Button(SDL_GAMEPAD_BUTTON_MISC3, true); cube.Button(SDL_GAMEPAD_BUTTON_MISC4, true); Next(); EXPECT(Pressed(3, kL) && Pressed(3, kR));
    cube.Button(SDL_GAMEPAD_BUTTON_MISC3, false); cube.Button(SDL_GAMEPAD_BUTTON_MISC4, false); cube.Axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -1);
    for (int a = 0; a < 4; a++) xbox.Axis((SDL_GamepadAxis)a, 0);
    Wait();

    // a press between two readings
    sony.Button(SDL_GAMEPAD_BUTTON_SOUTH, true); Pump();
    sony.Button(SDL_GAMEPAD_BUTTON_SOUTH, false); Pump();
    Read(p); EXPECT(Pressed(1, kA)); Read(p); EXPECT(Pressed(1, kA)); Read(p); EXPECT(Pressed(1, kA)); Read(p); EXPECT(!Pressed(1, kA));

    // unplugged with a button down
    sony.Button(SDL_GAMEPAD_BUTTON_SOUTH, true); sony.Axis(SDL_GAMEPAD_AXIS_LEFTX, 1); Next();
    EXPECT(Pressed(1, kA) && Lost() == 0);
    sony.Unplug(); Next();
    EXPECT(Connected() == 13 && p[1].buttons == 0 && p[1].stickX == 0 && Lost() == 2);
    // the fifth takes the port when it is used
    fifth.Button(SDL_GAMEPAD_BUTTON_SOUTH, true); Next(); EXPECT(Connected() == 15 && p[1].buttons == 1u << kA && Lost() == 0); fifth.Button(SDL_GAMEPAD_BUTTON_SOUTH, false); Wait();
    // two gone, and each comes back to its port, in the other order
    nintendo.Unplug(); xbox.Unplug(); Next();
    EXPECT(Connected() == 10 && Lost() == 5);
    nintendo.Plug(0x057e, 0x2009, "Pro Controller"); Next(); EXPECT(Connected() == 14 && Lost() == 1);
    xbox.Plug(0x045e, 0x02ea, "Xbox One Controller"); Next(); EXPECT(Connected() == 15 && Lost() == 0);
    fifth.Unplug(); Next(); EXPECT(Connected() == 13 && Lost() == 2);
    // another one in its place, connected with a button down: that is no press yet
    sony.Plug(0x054c, 0x0ce6, "DualSense"); Next(); EXPECT(Connected() == 13);
    sony.Button(SDL_GAMEPAD_BUTTON_SOUTH, true); Next(); EXPECT(Connected() == 15 && Lost() == 0 && Name(1, kA) == "Cross"); sony.Button(SDL_GAMEPAD_BUTTON_SOUTH, false); Wait();
    Swap(0, 1); EXPECT(Name(0, kA) == "Cross"); Swap(1, 0); EXPECT(Name(0, kA) == "A");

    // motors
    SetMotors(1 | 4); EXPECT(xbox.low == 32768 && xbox.high == 32768 && nintendo.low == 32768 && sony.rumbles == 0);
    int before = xbox.rumbles;
    Read(p); EXPECT(xbox.rumbles == before);
    for (int i = 0; i < 2; i++) { SDL_Delay(600); Read(p); SDL_UpdateJoysticks(); EXPECT(xbox.low == 32768); }      // goes on as long as somebody reads
    SetRumble(1); EXPECT(xbox.low == 65535);
    SetRumble(0); EXPECT(xbox.low == 0 && nintendo.low == 0);
    SetRumble(0.5f); EXPECT(xbox.low == 32768);
    Rest(true); EXPECT(xbox.low == 0 && nintendo.low == 0);
    Rest(false); Read(p); EXPECT(xbox.low == 32768);
    SetMotors(4); EXPECT(xbox.low == 0 && nintendo.low == 32768);
    SDL_Delay(1200); SDL_UpdateJoysticks(); EXPECT(nintendo.low == 0);          // nobody reads
    SetMotors(0);

    // rest
    xbox.Button(SDL_GAMEPAD_BUTTON_SOUTH, true); xbox.Axis(SDL_GAMEPAD_AXIS_LEFTX, 1); Next(); EXPECT(Pressed(0, kA));
    Rest(true); Next(); EXPECT(p[0].connected && p[0].buttons == 0 && p[0].stickX == 0);
    xbox.Button(SDL_GAMEPAD_BUTTON_NORTH, true); Wait();
    Rest(false); Next(); EXPECT(p[0].buttons == 0 && p[0].stickX == 100);
    xbox.Button(SDL_GAMEPAD_BUTTON_SOUTH, false); Next();
    xbox.Button(SDL_GAMEPAD_BUTTON_SOUTH, true); Next(); EXPECT(p[0].buttons == 1u << kA);

    Stop();
    xbox.Unplug(); sony.Unplug(); nintendo.Unplug(); cube.Unplug();
    Next(); EXPECT(Connected() == 0);
    Start();
}

static Place sWhere;
static void Go(Where now, Control back = kB) { sWhere = { now, now >= kFoot ? now : kFoot, back }; }

static void TestKeyboard()
{
    SetKeyboardPort(0);
    Go(kFoot);
    OnPlace([] { return sWhere; });
    Next(); EXPECT(Connected() == 1);
    EXPECT(Name(0, kA) == "Space" && Name(0, kB) == "Mouse Left" && Name(0, kY) == "Mouse Right" && Name(0, kL) == "Left Shift" && Name(0, kStickUp) == "W" && Name(0, kUp) == "Up" && Name(1, kA) == "");
    EXPECT(Name(0, kStart) == "Escape" && Key(kPause) == "P" && Key(kAttack) == "Mouse Left" && Key(kCareful) == "Left Ctrl" && Name(0, kX, true) == "E");
    EXPECT(StyleOf(0) == kKeyStyle && StyleOf(1) == kConsoleStyle && KeyboardPort() == 0);
    Key(SDL_SCANCODE_W, true); Key(SDL_SCANCODE_SPACE, true); Key(SDL_SCANCODE_J, true); Next();
    EXPECT(p[0].stickX == 0 && p[0].stickY == 100 && p[0].cX == -100 && p[0].buttons == 1u << kA && LastDevice(0) == kKeyboard);
    Key(SDL_SCANCODE_D, true); Next(); EXPECT(p[0].stickX == 71 && p[0].stickY == 71);
    Key(SDL_SCANCODE_A, true); Next(); EXPECT(p[0].stickX == 0 && p[0].stickY == 100);
    // slowly
    Key(SDL_SCANCODE_LCTRL, true, SDL_KMOD_LCTRL); Next(); EXPECT(p[0].stickX == 0 && p[0].stickY == 50 && p[0].cX == -100);
    Key(SDL_SCANCODE_A, false, SDL_KMOD_LCTRL); Wait(); EXPECT(p[0].stickX == 41 && p[0].stickY == 41);
    Key(SDL_SCANCODE_LCTRL, false); Wait(); EXPECT(p[0].stickX == 71 && p[0].stickY == 71);
    SDL_Event away = {};
    away.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    SDL_PushEvent(&away); Wait(); EXPECT(p[0].stickY == 0 && p[0].buttons == 0);
    Key(SDL_SCANCODE_RETURN, true, SDL_KMOD_LALT); Next(); EXPECT(p[0].buttons == 0);          // full screen
    Key(SDL_SCANCODE_RETURN, false); Next();
    // two keys for one button: it is up when both are
    Key(SDL_SCANCODE_SPACE, true); Key(SDL_SCANCODE_RETURN, true); Wait(); EXPECT(p[0].buttons == 1u << kA);
    Key(SDL_SCANCODE_SPACE, false); Wait(); EXPECT(p[0].buttons == 1u << kA); Key(SDL_SCANCODE_RETURN, false); Wait(); EXPECT(p[0].buttons == 0);

    // Given to player 4 it is player 1 until a controller plays there, or nobody could move through the menus.
    Connect(); OnPlace([] { return sWhere; });
    options::Set("keyboard", "4"); Next(); EXPECT(Connected() == 1 && KeyboardPort() == 0);
    Key(SDL_SCANCODE_P, true); Next(); EXPECT(p[0].buttons == 1u << kStart && p[3].buttons == 0); Key(SDL_SCANCODE_P, false); Wait();
    {
        Virtual first;
        first.Plug(0x054c, 0x0ce6, "DualSense"); Next(); EXPECT(Connected() == 1);
        first.Button(SDL_GAMEPAD_BUTTON_SOUTH, true); Next(); EXPECT(Connected() == 9 && p[0].buttons == 1u << kA && Name(3, kA) == "Space" && Name(0, kA) == "Cross");
        first.Button(SDL_GAMEPAD_BUTTON_SOUTH, false); Wait();
        Key(SDL_SCANCODE_P, true); Next(); EXPECT(p[3].buttons == 1u << kStart && p[0].buttons == 0 && LastDevice(3) == kKeyboard); Key(SDL_SCANCODE_P, false); Wait();
        first.Unplug(); Next(); EXPECT(Connected() == 8 && Lost() == 1);          // player 4 does not become player 1 in the middle of a game
    }
    // with a controller in the same port
    options::Set("keyboard", "1");
    Key(SDL_SCANCODE_P, true); Next(); EXPECT(Lost() == 0 && p[0].buttons == 1u << kStart); Key(SDL_SCANCODE_P, false); Wait();
    Virtual v;
    v.Plug(0x045e, 0x02ea, "Xbox One Controller"); Next(); EXPECT(Connected() == 1);
    v.Button(SDL_GAMEPAD_BUTTON_SOUTH, true); v.Axis(SDL_GAMEPAD_AXIS_LEFTX, 0.3f); Key(SDL_SCANCODE_LSHIFT, true); Next();
    EXPECT(p[0].buttons == (1u << kA | 1u << kL) && p[0].stickX == 30);
    Key(SDL_SCANCODE_W, true); Next(); EXPECT(p[0].stickX == 0 && p[0].stickY == 100);
    v.Unplug(); Next(); EXPECT(Lost() == 0 && p[0].connected);         // he plays with the keys: nobody misses it
    v.Plug(0x045e, 0x02ea, "Xbox One Controller"); Next();
    v.Button(SDL_GAMEPAD_BUTTON_SOUTH, true); Next(); EXPECT(LastDevice(0) == kController);
    v.Unplug(); Next(); EXPECT(Lost() == 1 && p[0].connected);
    Key(SDL_SCANCODE_W, false); Key(SDL_SCANCODE_LSHIFT, false); Next();
    Key(SDL_SCANCODE_E, true); Next(); EXPECT(Lost() == 0); Key(SDL_SCANCODE_E, false); Wait();

    EXPECT(SetKey(kJump, "Right Ctrl") && !SetKey(kAttack, "No such key") && input::Key(kJump) == "Right Ctrl" && input::Key(kAttack) == "Mouse Left");
    Key(SDL_SCANCODE_RCTRL, true, SDL_KMOD_RCTRL); Key(SDL_SCANCODE_W, true, SDL_KMOD_RCTRL); Next(); EXPECT(Pressed(0, kA) && p[0].stickY == 100);
    Key(SDL_SCANCODE_RCTRL, false); Key(SDL_SCANCODE_W, false); Wait();
    EXPECT(SetKey(kAttack, "Right Ctrl") && input::Key(kJump) == "" && Name(0, kA) == "Return" && SetKey(kJump, "Mouse 5") && input::Key(kJump) == "Mouse 5" && SetKey(kJump, "Space") && SetKey(kAttack, "Mouse Left"));

    static std::string caught;
    caught = "none";
    const auto keep = [](const char* key) { caught = key; };
    CatchKey(keep); Next(); EXPECT(caught == "none");
    Key(SDL_SCANCODE_RETURN, true, SDL_KMOD_LALT); Next(); EXPECT(caught == "none");            // a shortcut stays one
    Key(SDL_SCANCODE_W, true); Next(); EXPECT(caught == "W" && p[0].stickY == 0);
    Key(SDL_SCANCODE_W, false); Key(SDL_SCANCODE_W, true); Next(); EXPECT(p[0].stickY == 100);  // only one key
    Key(SDL_SCANCODE_W, false); Wait();
    CatchKey(keep); Key(SDL_SCANCODE_LCTRL, true, SDL_KMOD_LCTRL); Next(); EXPECT(caught == "Left Ctrl"); Key(SDL_SCANCODE_LCTRL, false);
    CatchKey(keep); Key(SDL_SCANCODE_ESCAPE, true); Next(); EXPECT(caught == "" && p[0].buttons == 0); Key(SDL_SCANCODE_ESCAPE, false); Wait();
    CatchKey(keep); CatchKey(0); Key(SDL_SCANCODE_W, true); Next(); EXPECT(caught == "" && p[0].stickY == 100);
    Key(SDL_SCANCODE_W, false); Wait();

    // What a key presses goes by the place where it went down.
    const struct { Where where; Control back; SDL_Scancode key; unsigned pressed; } kPlaces[] = {
        { kFoot, kB, SDL_SCANCODE_ESCAPE, 1u << kStart }, { kMenu, kB, SDL_SCANCODE_ESCAPE, 1u << kB }, { kMenu, kStart, SDL_SCANCODE_ESCAPE, 1u << kStart }, { kMenu, kY, SDL_SCANCODE_ESCAPE, 1u << kY },
        { kMenu, kY, SDL_SCANCODE_BACKSPACE, 1u << kY }, { kMenu, kB, SDL_SCANCODE_DELETE, 1u << kY }, { kMenu, kB, SDL_SCANCODE_RETURN, 1u << kA }, { kMenu, kB, SDL_SCANCODE_SPACE, 1u << kA },
        { kMenu, kB, SDL_SCANCODE_UP, 1u << kUp }, { kMenu, kB, SDL_SCANCODE_E, 1u << kX }, { kMenu, kB, SDL_SCANCODE_LCTRL, 0 },
        { kTitle, kB, SDL_SCANCODE_RETURN, 1u << kStart }, { kTitle, kB, SDL_SCANCODE_KP_ENTER, 1u << kStart }, { kTitle, kB, SDL_SCANCODE_SPACE, 1u << kStart }, { kElsewhere, kB, SDL_SCANCODE_ESCAPE, 1u << kStart },
        { kRiver, kB, SDL_SCANCODE_LCTRL, 1u << kX }, { kRiver, kB, SDL_SCANCODE_E, 1u << kX }, { kRiver, kB, SDL_SCANCODE_LSHIFT, 1u << kL },
        { kBoard, kB, SDL_SCANCODE_LSHIFT, 1u << kZ }, { kBoard, kB, SDL_SCANCODE_Q, 1u << kL }, { kBoard, kB, SDL_SCANCODE_E, 1u << kR }, { kBoard, kB, SDL_SCANCODE_SPACE, 1u << kA },
        { kCatapult, kB, SDL_SCANCODE_W, 1u << kA }, { kCatapult, kB, SDL_SCANCODE_S, 1u << kX }, { kFlea, kB, SDL_SCANCODE_SPACE, 1u << kA },
    };
    for (const auto& k : kPlaces) {
        Go(k.where, k.back);
        Key(k.key, true); Next();
        if (p[0].buttons != k.pressed) { printf("in place %d the key %s presses %x and not %x\n", k.where, SDL_GetScancodeName(k.key), p[0].buttons, k.pressed); sBad++; }
        Go(kFoot); Wait(); EXPECT(p[0].buttons == k.pressed);
        Key(k.key, false); Wait(); EXPECT(p[0].buttons == 0);
    }
    // Aiming, W looks up, which is the stick pulled back, also when it was down before; the stick of a controller is as on the console.
    Key(SDL_SCANCODE_W, true); Next(); EXPECT(p[0].stickY == 100);
    for (Where aims : { kFlea, kCannon, kTelescope }) { Go(aims); Next(); EXPECT(p[0].stickY == -100 && p[0].stickX == 0); }
    Key(SDL_SCANCODE_D, true); Next(); EXPECT(p[0].stickY == -71 && p[0].stickX == 71); Key(SDL_SCANCODE_D, false);
    Key(SDL_SCANCODE_S, true); Wait(); EXPECT(p[0].stickY == 0); Key(SDL_SCANCODE_W, false); Wait(); EXPECT(p[0].stickY == 100); Go(kFoot); Next(); EXPECT(p[0].stickY == -100); Key(SDL_SCANCODE_S, false); Wait();
    {
        Virtual v;
        v.Plug(0x045e, 0x02ea, "Xbox One Controller"); Next(); v.Button(SDL_GAMEPAD_BUTTON_SOUTH, true); Next(); v.Button(SDL_GAMEPAD_BUTTON_SOUTH, false); v.Axis(SDL_GAMEPAD_AXIS_LEFTY, -1);
        for (Where where : { kFoot, kFlea, kTelescope }) { Go(where); Wait(); EXPECT(p[0].stickY == 100); }
        v.Unplug(); Next();
    }
    // and the names go by the same table
    Go(kMenu); EXPECT(Name(0, kA) == "Return" && Name(0, kB) == "Escape" && Name(0, kY) == "Delete" && NameIn(0, kB, kFoot) == "Mouse Left" && PlaceToPlay() == kFoot);
    Go(kMenu, kY); EXPECT(Name(0, kY) == "Escape"); Go(kMenu, kStart); EXPECT(Name(0, kB) == "Escape" && Name(0, kStart) == "Escape");
    Go(kTitle); EXPECT(Name(0, kStart) == "Space");
    EXPECT(NameIn(0, kA, kCatapult) == "W" && NameIn(0, kA, kFlea) == "Mouse Left" && NameIn(0, kX, kRiver) == "Left Ctrl" && NameIn(0, kL, kBoard) == "Q" && NameIn(0, kZ, kBoard) == "Left Shift");
    Go(kFoot);
}

// ---- Mouse ----

static void Click(int button, bool down, SDL_MouseID which = 1)
{
    SDL_Event e = {};
    e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    e.button.button = (Uint8)button;
    e.button.down = down;
    e.button.which = which;
    SDL_PushEvent(&e);
}
static void Move(float x, float y, SDL_MouseID which = 1, int after = 1000)     // milliseconds after the motion before
{
    static Uint64 time;
    SDL_Event e = {};
    e.motion.timestamp = time += after * SDL_NS_PER_MS;
    e.type = SDL_EVENT_MOUSE_MOTION;
    e.motion.xrel = x;
    e.motion.yrel = y;
    e.motion.which = which;
    SDL_PushEvent(&e);
}
static Uint64 sWheelTime = SDL_NS_PER_SECOND;
static void Turn(int notches, int after = 1000)     // milliseconds after the notch before
{
    SDL_Event e = {};
    e.wheel.timestamp = sWheelTime += after * SDL_NS_PER_MS;
    e.type = SDL_EVENT_MOUSE_WHEEL;
    e.wheel.integer_y = notches;
    e.wheel.y = (float)notches;
    e.wheel.which = 1;
    SDL_PushEvent(&e);
}
static void Tell(Uint32 type)
{
    SDL_Event e = {};
    e.type = type;
    SDL_PushEvent(&e);
}
// How often a button goes down in so many readings
static int Count(Control c, int readings)
{
    int count = 0;
    bool before = Pressed(0, c);
    for (int i = 0; i < readings; i++) {
        Next();
        count += Pressed(0, c) && !before;
        before = Pressed(0, c);
    }
    return count;
}

static void TestMouse()
{
    // A new window: the pointer is free until the first key or click, and that click is no blow.
    Tell(SDL_EVENT_WINDOW_FOCUS_LOST); Go(kFoot); Next(); EXPECT(!CatchesPointer());
    Move(100, 100); Next(); EXPECT(p[0].lookX == 0 && p[0].lookY == 0 && !CatchesPointer());
    Click(SDL_BUTTON_LEFT, true); Next(); EXPECT(p[0].buttons == 0 && CatchesPointer()); Click(SDL_BUTTON_LEFT, false); Wait();
    Click(SDL_BUTTON_LEFT, true); Next(); EXPECT(p[0].buttons == 1u << kB); Click(SDL_BUTTON_LEFT, false); Wait();
    Click(SDL_BUTTON_RIGHT, true); Next(); EXPECT(p[0].buttons == 1u << kY); Click(SDL_BUTTON_RIGHT, false); Wait(); EXPECT(p[0].buttons == 0);
    // the way: right and up are positive, nothing is lost, and nothing comes twice
    SetMouse(0.5f, false);
    Move(100, -50); Next(); EXPECT(p[0].lookX == 1274 && p[0].lookY == 637);        // 7 and 3.5 degrees
    Next(); EXPECT(p[0].lookX == 0 && p[0].lookY == 0);
    int sum = 0;
    for (int i = 0; i < 1000; i++) { Move(-1, 0); Next(); sum += p[0].lookX; }
    EXPECT(abs(sum + 12743) <= 2);
    Move(3, 0); Move(4, 0); Next(); EXPECT(abs(p[0].lookX - 89) <= 1);
    SetMouse(1, true); Next(); Move(0, -100); Next(); EXPECT(abs(p[0].lookY + 2549) <= 1);
    SetMouse(0, false); Move(100, 100); Next(); EXPECT(p[0].lookX == 0 && p[0].lookY == 0);
    SetMouse(0.5f, false);
    // fingers and pens send events of a mouse as well
    Move(100, 0, SDL_TOUCH_MOUSEID); Click(SDL_BUTTON_LEFT, true, SDL_TOUCH_MOUSEID); Move(100, 0, SDL_PEN_MOUSEID); Next(); EXPECT(p[0].lookX == 0 && p[0].buttons == 0);

    // the wheel: one turn of it, whatever its notches, is another weapon
    Turn(1); Turn(1, 40); EXPECT(Count(kR, 9) == 1); Turn(1, 200); Turn(-1, 200); EXPECT(Count(kR, 9) == 0); Turn(-2, 300); EXPECT(Count(kR, 9) == 1);
    Go(kTelescope); Turn(1); Next(); EXPECT(p[0].cY == 100); for (int i = 0; i < 8; i++) Next(); EXPECT(p[0].cY == 0); Turn(-1); Next(); EXPECT(p[0].cY == -100); for (int i = 0; i < 20; i++) Next();
    Go(kFoot); EXPECT(SetKey(kReady, "Wheel Up")); Turn(1); EXPECT(Count(kZ, 20) == 1); Turn(-1); EXPECT(Count(kR, 20) == 1); EXPECT(SetKey(kReady, "F"));

    // a menu: a free pointer, clicks that choose and go back, the wheel entry by entry
    Move(50, 0); Go(kMenu); Next(); EXPECT(!CatchesPointer() && p[0].lookX == 0);
    Move(50, 0); Next(); EXPECT(p[0].lookX == 0);
    SetTouchScreen({ 640, 480 });
    Click(SDL_BUTTON_LEFT, true); Next(); EXPECT(p[0].buttons == 0 && p[0].clicked); Click(SDL_BUTTON_LEFT, false); Wait();
    Click(SDL_BUTTON_RIGHT, true); Next(); EXPECT(p[0].buttons == 1u << kB && !p[0].clicked); Click(SDL_BUTTON_RIGHT, false); Wait();
    Turn(-1); Turn(-2); EXPECT(Count(kDown, 30) == 3); Turn(2); EXPECT(Count(kUp, 30) == 2 && !Pressed(0, kUp)); Turn(100); EXPECT(Count(kUp, 60) == 4);
    // the click that closes it stays what it was, and the pointer is caught again at once
    Click(SDL_BUTTON_RIGHT, true); Next(); Go(kFoot); Move(100, 0); Next(); EXPECT(p[0].buttons == 1u << kB && CatchesPointer() && p[0].lookX == 0);
    Move(100, 0); Click(SDL_BUTTON_RIGHT, false); Next(); EXPECT(p[0].lookX == 1274); Wait();
    Go(kElsewhere); Next(); EXPECT(CatchesPointer()); Go(kTitle); Next(); EXPECT(!CatchesPointer()); Go(kElsewhere); Next(); EXPECT(!CatchesPointer()); Go(kFoot); Next(); EXPECT(CatchesPointer());

    // the window goes away with a button down
    Click(SDL_BUTTON_LEFT, true); Move(10, 0); Next(); EXPECT(Pressed(0, kB));
    Move(100, 0); Tell(SDL_EVENT_WINDOW_FOCUS_LOST); Next(); EXPECT(p[0].lookX == 0 && !CatchesPointer()); Wait(); EXPECT(p[0].buttons == 0);
    Tell(SDL_EVENT_WINDOW_FOCUS_GAINED); Move(100, 0); Next(); EXPECT(p[0].lookX == 0 && !CatchesPointer());
    Click(SDL_BUTTON_LEFT, false); Key(SDL_SCANCODE_W, true); Next(); EXPECT(p[0].stickY == 100 && CatchesPointer()); Key(SDL_SCANCODE_W, false); Wait();
    Rest(true); EXPECT(!CatchesPointer()); Move(100, 0); Next(); Rest(false); Next(); EXPECT(p[0].lookX == 0 && CatchesPointer());

    // who plays by controller has the view for himself until he moves the mouse, on a table that does not only shake
    Virtual v;
    const auto press = [&v] { v.Button(SDL_GAMEPAD_BUTTON_SOUTH, true); Next(); v.Button(SDL_GAMEPAD_BUTTON_SOUTH, false); Wait(); };
    v.Plug(0x045e, 0x02ea, "Xbox One Controller"); Next(); v.Button(SDL_GAMEPAD_BUTTON_SOUTH, true); Next(); EXPECT(!CatchesPointer());
    v.Button(SDL_GAMEPAD_BUTTON_SOUTH, false); Wait();
    // The window keeps the pointer all the while: a free one comes to the edge of the screen, or leaves the window unseen, and what pushes it on never gets here.
    EXPECT(HoldsPointer() && !HidesPointer() && !ShowsPointer());
    Go(kElsewhere); Next(); EXPECT(HoldsPointer()); Go(kMenu); Next(); EXPECT(!HoldsPointer()); Go(kElsewhere); Next(); EXPECT(!HoldsPointer() && HidesPointer()); Go(kFoot); Next(); EXPECT(HoldsPointer());
    for (int i = 0; i < 200; i++) { Move(i % 2 ? 30 : -30, i % 3 ? 5 : -10, 1, 8); Next(); }
    EXPECT(p[0].lookX == 0 && !CatchesPointer() && LastDevice(0) == kController);
    for (int i = 0; i < 20; i++) Move(20, 0);       // now and then a push
    Next(); EXPECT(LastDevice(0) == kController);
    for (int i = 0; i < 10; i++) { Move(20, 0, 1, 8); v.Axis(SDL_GAMEPAD_AXIS_LEFTX, i % 2 ? 1 : 0.9f); Next(); EXPECT(LastDevice(0) == kController); }     // the hand is at the stick
    v.Axis(SDL_GAMEPAD_AXIS_LEFTX, 0); Wait(); Move(1, 0);
    for (int i = 0; i < 6; i++) Move(6, 8, 1, 8);
    Next(); EXPECT(LastDevice(0) == kKeyboard && CatchesPointer() && Name(0, kA) == "Space");
    Move(100, 0, 1, 8); Next(); EXPECT(p[0].lookX == 1274);
    // a slow hand does it as well; until then there is no pointer over the level
    press(); for (int i = 0; i < 10; i++) Move(4, 0, 1, 50);
    Next(); EXPECT(LastDevice(0) == kController && HoldsPointer()); for (int i = 0; i < 10; i++) Move(4, 0, 1, 50); Next(); EXPECT(LastDevice(0) == kKeyboard && CatchesPointer());
    // in a menu too, sooner and however slowly, but not on a table that shakes
    Go(kMenu); press(); for (int i = 0; i < 200; i++) { Move(i % 2 ? 9 : -9, i % 3 ? 2 : -4, 1, 8); Next(); } EXPECT(LastDevice(0) == kController && !HoldsPointer() && !HidesPointer() && !ShowsPointer());
    press(); for (int i = 0; i < 18; i++) Move(1, 0); Next(); EXPECT(LastDevice(0) == kController); Move(3, 0); Next(); EXPECT(LastDevice(0) == kKeyboard && ShowsPointer()); Go(kFoot);
    // not while the mouse turns nothing, nor in a window that has just come back
    press(); SetMouse(0, false); Move(60, 0); Next(); EXPECT(LastDevice(0) == kController && !HoldsPointer()); SetMouse(0.5f, false);
    Tell(SDL_EVENT_WINDOW_FOCUS_LOST); Tell(SDL_EVENT_WINDOW_FOCUS_GAINED); Move(60, 0); Next(); EXPECT(LastDevice(0) == kController && !HoldsPointer());
    // a click is a blow at once
    press(); Click(SDL_BUTTON_LEFT, true); Next(); EXPECT(p[0].buttons == 1u << kB && CatchesPointer()); Click(SDL_BUTTON_LEFT, false); Wait();
    v.Unplug(); Next();

    static std::string caught;
    const auto keep = [](const char* key) { caught = key; };
    CatchKey(keep); Click(SDL_BUTTON_X1, true); Next(); EXPECT(caught == "Mouse 4" && p[0].buttons == 0); Click(SDL_BUTTON_X1, false);
    CatchKey(keep); Turn(-1); Next(); EXPECT(caught == "Wheel Down"); Wait();
}

static float sShape = 4 / 3.0f;
static bool sGoesOn, sSideways;
static void MoveTo(float x, float y)
{
    SDL_Event e = {};
    e.type = SDL_EVENT_MOUSE_MOTION;
    e.motion.which = 1;
    e.motion.x = x;
    e.motion.y = y;
    SDL_PushEvent(&e);
}
static void ClickAt(float x, float y, bool down = true)
{
    SDL_Event e = {};
    e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    e.button.which = 1;
    e.button.button = SDL_BUTTON_LEFT;
    e.button.down = down;
    e.button.x = x;
    e.button.y = y;
    SDL_PushEvent(&e);
}
static bool IsAt(float x, float y) { return fabsf(p[0].pointX / 16.0f - x) < 0.1f && fabsf(p[0].pointY / 16.0f - y) < 0.1f; }

static void TestPointer()
{
    OnPlace([] {
        Place place = sWhere;
        place.goesOn = sGoesOn;
        place.shape = sShape;
        if (sSideways) { place.wheelUp = kLeft; place.wheelDown = kRight; }
        return place;
    });
    Go(kMenu); Next(); EXPECT(!p[0].moved && !p[0].clicked && !p[0].held && ShowsPointer() && !HidesPointer());
    // where it is on the 4:3 screen, in windows of every shape and size, with bars at the sides or above and below, and in wide pictures
    const struct { float width, height, shape, x, y, atX, atY; bool beside; } kPlaces[] = {
        { 640, 480, 4 / 3.0f, 100, 50, 100, 50 }, { 1280, 960, 4 / 3.0f, 100, 50, 50, 25 }, { 320, 240, 4 / 3.0f, 100, 50, 200, 100 },
        { 1920, 1080, 4 / 3.0f, 240, 0, 0, 0 }, { 1920, 1080, 4 / 3.0f, 1680, 1080, 640, 480 }, { 1920, 1080, 4 / 3.0f, 0, 540, -106.67f, 240, true }, { 1920, 1080, 4 / 3.0f, 1700, 540, 648.89f, 240, true },
        { 1920, 1080, 16 / 9.0f, 960, 540, 320, 240 }, { 1920, 1080, 16 / 9.0f, 240, 270, 0, 120 }, { 1920, 1080, 16 / 9.0f, 0, 0, -106.67f, 0 },
        { 1000, 1000, 4 / 3.0f, 500, 125, 320, 0 }, { 1000, 1000, 4 / 3.0f, 1000, 875, 640, 480 }, { 1000, 1000, 4 / 3.0f, 500, 100, 320, -16, true }, { 1000, 1000, 4 / 3.0f, 500, 900, 320, 496, true },
        { 2100, 900, 16 / 9.0f, 260, 450, -101.33f, 240 }, { 2100, 900, 16 / 9.0f, 240, 450, -112, 240, true }, { 2100, 1200, 21 / 9.0f, 1050, 150, 320, 0 }, { 2100, 1200, 21 / 9.0f, 2100, 1050, 880, 480 },
    };
    for (const auto& place : kPlaces) {
        SetTouchScreen({ place.width, place.height });
        sShape = place.shape;
        MoveTo(place.x, place.y); Next(); EXPECT(p[0].moved && !p[0].clicked && p[0].buttons == 0 && IsAt(place.atX, place.atY) && p[0].beside == place.beside);
        Next(); EXPECT(!p[0].moved);
        ClickAt(place.x, place.y); Next(); EXPECT(!p[0].moved && p[0].clicked && p[0].held && p[0].buttons == 0 && IsAt(place.atX, place.atY) && p[0].beside == place.beside);
        Next(); EXPECT(!p[0].clicked && p[0].held); ClickAt(place.x, place.y, false); Next(); EXPECT(!p[0].held);
    }
    SetTouchScreen({ 640, 480 });
    sShape = 4 / 3.0f;
    // a click counts where it was, whatever came behind it, and however short it was; one at another place has moved the pointer
    ClickAt(100, 100); ClickAt(100, 100, false); MoveTo(300, 300); Next(); EXPECT(p[0].moved && p[0].clicked && !p[0].held && IsAt(100, 100)); Next(); EXPECT(!p[0].clicked);
    // behind a key a push against the table is nothing, a movement is
    MoveTo(200, 200); Next(); EXPECT(p[0].moved); Key(SDL_SCANCODE_DOWN, true); Next(); Key(SDL_SCANCODE_DOWN, false); Wait();
    for (int i = 0; i < 50; i++) { MoveTo(200.0f + i % 4, 200); Next(); EXPECT(!p[0].moved); }
    MoveTo(210, 200); Next(); EXPECT(p[0].moved && IsAt(210, 200)); MoveTo(211, 200); Next(); EXPECT(p[0].moved);
    Turn(-1); Next(); MoveTo(212, 200); Next(); EXPECT(!p[0].moved); ClickAt(212, 200); Next(); EXPECT(p[0].clicked); ClickAt(212, 200, false); Wait();
    // where one thing is beside the other the wheel goes sideways
    sSideways = true; Turn(-1); EXPECT(Count(kRight, 30) == 1); Turn(1); EXPECT(Count(kLeft, 30) == 1); sSideways = false;
    // a page that only wants to be read: any click goes on
    sGoesOn = true; Next(); EXPECT(HidesPointer() && !ShowsPointer()); MoveTo(300, 300); Next(); EXPECT(!p[0].moved);
    ClickAt(300, 300); Next(); EXPECT(p[0].buttons == 1u << kA && !p[0].clicked); ClickAt(300, 300, false); Wait(); sGoesOn = false;
    // a click in play is none in the menu that opens then, and the other way round
    Go(kFoot); Wait(); ClickAt(10, 10); Next(); EXPECT(Pressed(0, kB)); Go(kMenu); Next(); EXPECT(!p[0].clicked && !p[0].held); ClickAt(10, 10, false); Wait();
    ClickAt(10, 10); Pump(); Go(kFoot); Next(); EXPECT(!p[0].clicked && p[0].buttons == 0); ClickAt(10, 10, false); Wait();
    // a key for an action is listened for: the click is that key
    Go(kMenu); CatchKey([](const char*) {}); MoveTo(100, 100); Next(); EXPECT(!p[0].moved); ClickAt(100, 100); Next(); EXPECT(!p[0].clicked); ClickAt(100, 100, false); Wait();
    Go(kFoot);
    SetTouchScreen({});
}

// F9 changes between the original look and what the player had.
static void TestShortcut()
{
    static std::string light;
    options::Provide("lighting", [](const char* value) { light = value; });
    options::Provide("bloom", [](const char*) {});
    SDL_Event e = {};
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.scancode = SDL_SCANCODE_F9;
    e.key.down = true;
    Shortcuts__OnEvent(e); EXPECT(light == "original" && !strcmp(options::Get("bloom"), "off"));
    Shortcuts__OnEvent(e); EXPECT(light == "pixel" && !strcmp(options::Get("style"), "enhanced"));
    options::Set("bloom", "0.9");
    Shortcuts__OnEvent(e); EXPECT(!strcmp(options::Get("style"), "original"));
    Shortcuts__OnEvent(e); EXPECT(!strcmp(options::Get("style"), "own") && !strcmp(options::Get("bloom"), "0.9"));
}

static const touch::Shape* ShapeOf(const std::vector<touch::Shape>& all, const char* label)
{
    for (const touch::Shape& s : all) if (!strcmp(s.label, label)) return &s;
    return 0;
}
static void TestTouch()
{
    SetKeyboardPort(-1);
    EXPECT(TouchShapes().empty());
    // a wall, a tablet, two phones, one of them with a camera on the left, and one in no known size
    const touch::Screen screens[] = { { 1920, 1080, 0, 0, 0, 0, 30 }, { 2048, 1536, 0, 0, 0, 0, 264 }, { 2400, 1080, 100, 0, 0, 40, 400 }, { 1334, 750, 0, 0, 0, 0, 326 }, { 960, 720 } };
    for (const touch::Screen& s : screens) {
        SetTouchScreen(s);
        ShowTouch(true);
        std::vector<touch::Shape> all = TouchShapes();
        EXPECT(all.size() == 12);
        for (size_t i = 0; i < all.size(); i++) {
            const touch::Shape& a = all[i];
            EXPECT(a.x - a.radius >= s.left && a.x + a.radius <= s.width - s.right && a.y - a.radius >= s.top && a.y + a.radius <= s.height - s.bottom);
            for (size_t j = 0; j < i; j++) if (hypotf(a.x - all[j].x, a.y - all[j].y) < a.radius + all[j].radius) { printf("%s and %s overlap on %gx%g\n", a.label, all[j].label, s.width, s.height); sBad++; }
        }
    }
    const touch::Screen s = screens[2];
    SetTouchScreen(s);
    ShowTouch(false); EXPECT(TouchShapes().empty()); Next(); EXPECT(Connected() == 0);
    ShowTouch(true); Next(); EXPECT(Connected() == 1 && Name(0, kStart) == "START" && StyleOf(0) == kConsoleStyle);
    // the stick is where the finger comes down
    Finger(1, SDL_EVENT_FINGER_DOWN, 0.2f, 0.7f); Next(); EXPECT(p[0].stickX == 0 && p[0].stickY == 0 && TouchShapes().size() == 14);
    Finger(1, SDL_EVENT_FINGER_MOTION, 0.2f, 0.2f); Next(); EXPECT(p[0].stickX == 0 && p[0].stickY == 100);
    Finger(1, SDL_EVENT_FINGER_MOTION, 0.2f + 64 / s.width, 0.7f); Next(); EXPECT(p[0].stickX == 50 && p[0].stickY == 0);
    // buttons with other fingers, sliding from A to B
    std::vector<touch::Shape> all = TouchShapes();
    const touch::Shape *a = ShapeOf(all, "A"), *b = ShapeOf(all, "B");
    Finger(2, SDL_EVENT_FINGER_DOWN, a->x / s.width, a->y / s.height); Next(); EXPECT(p[0].buttons == 1u << kA && p[0].stickX == 50 && ShapeOf(TouchShapes(), "A") != 0);
    Finger(2, SDL_EVENT_FINGER_MOTION, b->x / s.width, b->y / s.height); Wait(); EXPECT(p[0].buttons == 1u << kB);
    Finger(3, SDL_EVENT_FINGER_DOWN, 0.6f, 0.5f); Finger(3, SDL_EVENT_FINGER_MOTION, 0.5f, 0.5f); Next(); EXPECT(p[0].cX == -100 && p[0].cY == 0 && p[0].stickX == 50);
    Finger(1, SDL_EVENT_FINGER_UP, 0, 0); Finger(2, SDL_EVENT_FINGER_CANCELED, 0, 0); Finger(3, SDL_EVENT_FINGER_UP, 0, 0); Wait();
    EXPECT(p[0].buttons == 0 && p[0].stickX == 0 && p[0].cX == 0);
    // a controller takes the buttons off the screen
    Virtual v;
    v.Plug(0x045e, 0x02ea, "Xbox One Controller"); Next(); v.Button(SDL_GAMEPAD_BUTTON_SOUTH, true); Next(); EXPECT(TouchShapes().empty() && LastDevice(0) == kController);
    v.Unplug(); Wait();
    EXPECT(Connected() == 0 && Lost() == 1);
}

// ---- With the game ----

namespace {
struct Run {
    InputTape tape, got;
    int last;
    std::string out, device;
    Virtual pads[4];
    FILE* state;
} sRun;

void End()
{
    fclose(sRun.state);
    const std::string error = sRun.got.Save((sRun.out + "/tape.t2rec").c_str());
    if (!error.empty()) { printf("%s\n", error.c_str()); _exit(2); }
    if (!sBad) printf("finished\n");
    fflush(stdout);
    _exit(sBad != 0);
}

const struct { unsigned bit; Control control; SDL_GamepadButton button; SDL_Scancode key; const char* label; } kButtonTable[] = {
    { 0x001, kLeft, SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_SCANCODE_LEFT, "<" }, { 0x002, kRight, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_SCANCODE_RIGHT, ">" },
    { 0x004, kDown, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_SCANCODE_DOWN, "v" }, { 0x008, kUp, SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_SCANCODE_UP, "^" },
    { 0x010, kZ, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_SCANCODE_F, "Z" }, { 0x040, kL, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_SCANCODE_LSHIFT, "L" },
    { 0x100, kA, SDL_GAMEPAD_BUTTON_SOUTH, SDL_SCANCODE_RETURN, "A" }, { 0x200, kB, SDL_GAMEPAD_BUTTON_WEST, SDL_SCANCODE_BACKSPACE, "B" },
    { 0x400, kX, SDL_GAMEPAD_BUTTON_EAST, SDL_SCANCODE_E, "X" }, { 0x800, kY, SDL_GAMEPAD_BUTTON_NORTH, SDL_SCANCODE_DELETE, "Y" },
    { 0x1000, kStart, SDL_GAMEPAD_BUTTON_START, SDL_SCANCODE_SPACE, "START" },
};

// Behind the tape: a game for two, d_Frenzy. The second controller alone presses A until both can walk, then goes right. It is pulled out and put back, and the game shakes it for half a second.
enum { kTwoAt = 3100, kWalks = 1500, kPulled = 1560, kBack = 1680, kGoesOn = 1690, kShakes = 1740 };
void ActForTwo(int n)
{
    static FILE* out;
    Virtual& second = sRun.pads[1];
    if (n == 0) {
        gGame->twoPlayers = 1;
        gWorld->setup->state = SETUP_LEVEL;             // as the main menu does it; otherwise START does not pause
        CWorld__ChangeLevel(gWorld, CGameMgr__FindLevel(gGame, "d_Frenzy"), 0);
        out = fopen((sRun.out + "/players.tsv").c_str(), "w");
    }
    if (n < kWalks) second.Button(SDL_GAMEPAD_BUTTON_SOUTH, n % 60 < 5);
    if (n == kWalks) { second.Button(SDL_GAMEPAD_BUTTON_SOUTH, false); second.Axis(SDL_GAMEPAD_AXIS_LEFTX, 1); }
    if (n == kPulled) second.Unplug();
    if (n == kBack) second.Plug(0x054c, 0x0ce6, "Controller");
    if (n == kBack + 2) second.Axis(SDL_GAMEPAD_AXIS_LEFTX, -1);
    if (n == kGoesOn || n == kGoesOn + 5) sRun.pads[0].Button(SDL_GAMEPAD_BUTTON_START, n == kGoesOn);
    if (n == kShakes) gInput->GetPlayerDevice(1)->StartRumbleFor(500, 200, 0);
    fprintf(out, "%d\t%u\t%d", n, Lost(), gWorld ? (int)gWorld->numPlayers : -1);
    for (int i = 0; i < 2; i++) {
        const bool there = gWorld && (int)gWorld->numPlayers > i && gWorld->players[i];
        const Vec3f at = there ? gWorld->players[i]->CActor::pos : Vec3f();
        fprintf(out, "\t%.1f\t%.1f\t%.1f\t%d", at.x, at.y, at.z, sRun.pads[i].low > 0);
    }
    fprintf(out, "\t%d\n", gWorld && gWorld->hud && gWorld->hud->pauseList.isOpen);
    if (gRetraces == sRun.last - 1) fclose(out);
}

// Through the menus with the mouse alone, in a window of 1000 x 500, which has bars at the sides. Places are those of the 4:3 screen.
const char* Selected()
{
    if (gWorld && gWorld->mainMenu && gWorld->mainMenu->IsVisible()) return gWorld->mainMenu->list.GetSelected()->label.text.GetString();
    if (!gWorld || !gWorld->hud || !gWorld->hud->audioOptions.IsOpen()) return "";
    return gWorld->hud->audioOptions.list.selected->text.text.GetString();
}
const struct { int retrace; float x, y; bool clicks; const char* selected; } kPointerWay[] = {      // selected: 20 retraces later. The main menu is the one of the player's program
    { 560, 320, 290, true, 0 },             // "Continue Without Save"
    { 805, 320, 240, true, 0 },             // the title
    { 910, 320, 200, true, "New Adventure" },   // beside everything
    { 940, 97, 222, false, "Options" }, { 970, 503, 69, false, "Load Game" }, { 1000, 551, 222, true, 0 },       // "Extras"
    { 1100, 360, 370, false, "Credits" }, { 1130, 556, 420, true, 0 },      // "Cancel"
    { 1230, 97, 222, true, 0 }, { 1320, 130, 210, false, "Music Volume" }, { 1350, 320, 20, true, "Music Volume" }, { 1380, 497, 431, true, 0 },       // "Cancel"
    { 1480, 97, 69, false, "New Adventure" }, { 1505, 97, 222, false, "Options" },
    { 1530, -60, 69, true, "Options" }, { 1560, 700, 69, false, "Options" },    // in the bars, where a wide picture would have more of "New Adventure" and "Load Game"
    { 1780, 113, 373, true, 0 },            // "Dinky Games"
    { 2580, 432, 220, true, 0 },            // two players
};
const struct { int retrace, notches; const char* selected; } kWheelWay[] = {        // the wheel goes round the ring, one entry with each notch
    { 1590, -1, "New Adventure" }, { 1610, -1, "Load Game" }, { 1630, -1, "Extras" }, { 1650, -1, "Quit Game" }, { 1670, -1, "Dinky Games" }, { 1690, 1, "Quit Game" },
    { 1710, 3, "New Adventure" }, { 1750, 2, "Dinky Games" },
};
void ActWithPointer()
{
    const auto to = [](void (*what)(float, float), float x, float y) { what((x - 320) * 500 / 480 + 500, y * 500 / 480); };
    for (const auto& step : kPointerWay) {
        if (gRetraces == step.retrace) to(step.clicks ? [](float x, float y) { ClickAt(x, y); } : MoveTo, step.x, step.y);
        if (gRetraces == step.retrace + 3 && step.clicks) to([](float x, float y) { ClickAt(x, y, false); }, step.x, step.y);
        if (gRetraces == step.retrace + 20 && step.selected && strcmp(Selected(), step.selected)) { printf("retrace %d: \"%s\" is selected and not \"%s\"\n", step.retrace, Selected(), step.selected); sBad++; }
    }
    for (const auto& step : kWheelWay) {
        const int after = abs(step.notches) * 10 + 8;
        if (gRetraces == step.retrace) Turn(step.notches);
        if (gRetraces == step.retrace + after && strcmp(Selected(), step.selected)) { printf("retrace %d: the wheel leads to \"%s\" and not to \"%s\"\n", step.retrace, Selected(), step.selected); sBad++; }
    }
    if (gRetraces == 2560 && (!gWorld || gWorld->setup->level != LEVEL_D_TMPL || gGame->twoPlayers)) { printf("this is not the start of the temple\n"); sBad++; }
    if (gRetraces == 2680 && !gGame->twoPlayers) { printf("a click at the figure on the right has not chosen two players\n"); sBad++; }
}

// The record of the tape for this retrace, as events.
void Act()
{
    if (sRun.device == "pointer") {
        ActWithPointer();
        Pump();
        return;
    }
    static unsigned before;
    PadState pads[InputTape::kPorts];
    sRun.tape.Read((U32)gRetraces, pads);
    const unsigned now = pads[0].button;
    for (const auto& b : kButtonTable) {
        if (!((now ^ before) & b.bit)) continue;
        const bool down = now & b.bit;
        // Where this tape stays the left button of the mouse is START on the title, and the right one goes back. What it does in the menus no controller can do: "pointer"
        const int click = sRun.device != "mouse" ? 0 : b.control == kStart ? SDL_BUTTON_LEFT : b.control == kB ? SDL_BUTTON_RIGHT : 0;
        if (click) Click(click, down);
        else if (sRun.device == "keyboard" || sRun.device == "mouse") Key(b.key, down);
        else if (sRun.device == "touch") {
            const touch::Shape s = *ShapeOf(TouchShapes(), b.label);
            Finger((int)b.bit, down ? SDL_EVENT_FINGER_DOWN : SDL_EVENT_FINGER_UP, s.x / 1334, s.y / 750);
        } else sRun.pads[sRun.device == "third" ? 2 : 0].Button(b.button, down);
    }
    before = now;
    if (sRun.device == "two" && gRetraces >= kTwoAt) ActForTwo((int)gRetraces - kTwoAt);
    Pump();
}

void Play(char** a)
{
    const std::string error = sRun.tape.Load(a[2]);
    if (!error.empty()) { printf("%s\n", error.c_str()); _exit(2); }
    sRun.last = atoi(a[3]);
    sRun.out = a[4];
    sRun.device = a[5];
    const int count = sRun.device == "third" ? 3 : sRun.device == "two" ? 2 : sRun.device == "controller" ? 1 : 0;
    for (int i = 0; i < count; i++) sRun.pads[i].Plug(i == 1 ? 0x054c : 0x045e, i == 1 ? 0x0ce6 : 0x02ea, "Controller");
    Start();
    Connect();
    if (sRun.device == "pointer") {
        SetTouchScreen({ 1000, 500 });
        gHostMainMenu = true;
    }
    if (sRun.device == "touch") {
        SetKeyboardPort(-1);
        SetTouchScreen({ 1334, 750, 0, 0, 0, 0, 326 });
        ShowTouch(true);
    }
    Pad__Record(&sRun.got);
    sRun.state = fopen((sRun.out + "/state.tsv").c_str(), "w");
    if (!sRun.state) { printf("%s/state.tsv cannot be written. The folder has to be there.\n", a[4]); _exit(2); }
    fprintf(sRun.state, "%s\n", STATE_LINE_HEAD);
    Disc__Open(a[1]);
    Disc__HideMovies();
    Retrace__On(kRetraceTest, [] {
        StateLine__Write(sRun.state);
        if (gGame) gGame->idleTime = 0;         // the title screen starts no movies by itself
        if (gRetraces == sRun.last) End();
        Act();
    });
    Threads__Run([] {
        static char name[] = "tak2";
        char* arguments[] = { name, 0 };
        Game__Main(1, arguments);
    });
    printf("the game has left its main before the last retrace\n");
    _exit(2);
}
}

int main(int argc, char** argv)
{
    UnitOrder__Check();
    Init();
    if (argc == 6) Play(argv);
    TestControllers();
    TestKeyboard();
    TestMouse();
    TestPointer();
    TestShortcut();
    TestTouch();
    printf(sBad ? "input: %d things are not so\n" : "input: good\n", sBad);
    fflush(stdout);
    _exit(sBad != 0);
}
