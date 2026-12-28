// The controllers, the keyboard and the touch screen of src/shell/input.h, with devices that only exist in SDL. tests/input/check.sh starts it where it cannot see
// the devices of the computer.
//   input_test                                      everything but the game
//   input_test IMAGE TAPE LAST_RETRACE OUT DEVICE   plays the first controller of a tape on DEVICE: "controller", "third" (the last of three),
//                                                   "keyboard" or "touch", as events of SDL, and writes OUT/state.tsv and what the game got, OUT/tape.t2rec
//   input_test IMAGE TAPE LAST_RETRACE OUT two      the tape on a controller; behind it a game for two, in which only the second player moves, whose controller is
//                                                   pulled out, which pauses the game, and put back, and the first player goes on by START. OUT/players.tsv: retrace, ports without their
//                                                   controller, number of players, of each player the place and whether the motor runs, and whether the pause menu is open
#include "game/functions.h"
#include "game/engine.h"
#include "game/game_mgr.h"
#include "game/level.h"
#include "game/menu.h"
#include "game/world.h"
#include "sdk/dvd.h"
#include "sdk/os_thread.h"
#include "sdk/pad.h"
#include "sdk/vi.h"
#include "probe/unit_order.h"
#include "options/options.h"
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

static void TestKeyboard()
{
    SetKeyboardPort(0);
    Next(); EXPECT(Connected() == 1);
    EXPECT(Name(0, kA) == "Return" && Name(0, kStickUp) == "W" && Name(1, kA) == "" && Key(kStart) == "Space");
    EXPECT(StyleOf(0) == kKeyStyle && StyleOf(1) == kConsoleStyle && KeyboardPort() == 0);
    Key(SDL_SCANCODE_W, true); Key(SDL_SCANCODE_RETURN, true); Key(SDL_SCANCODE_J, true); Next();
    EXPECT(p[0].stickX == 0 && p[0].stickY == 100 && p[0].cX == -100 && p[0].buttons == 1u << kA && LastDevice(0) == kKeyboard);
    Key(SDL_SCANCODE_D, true); Next(); EXPECT(p[0].stickX == 71 && p[0].stickY == 71);
    Key(SDL_SCANCODE_A, true); Next(); EXPECT(p[0].stickX == 0 && p[0].stickY == 100);
    SDL_Event away = {};
    away.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    SDL_PushEvent(&away); Wait(); EXPECT(p[0].stickY == 0 && p[0].buttons == 0);
    Key(SDL_SCANCODE_RETURN, true, SDL_KMOD_LALT); Next(); EXPECT(p[0].buttons == 0);          // full screen
    Key(SDL_SCANCODE_RETURN, false); Next();

    // Given to player 4 it is player 1 until a controller plays there, or nobody could move through the menus.
    Connect(); options::Set("keyboard", "4"); Next(); EXPECT(Connected() == 1 && KeyboardPort() == 0);
    Key(SDL_SCANCODE_SPACE, true); Next(); EXPECT(p[0].buttons == 1u << kStart && p[3].buttons == 0); Key(SDL_SCANCODE_SPACE, false); Wait();
    {
        Virtual first;
        first.Plug(0x054c, 0x0ce6, "DualSense"); Next(); EXPECT(Connected() == 1);
        first.Button(SDL_GAMEPAD_BUTTON_SOUTH, true); Next(); EXPECT(Connected() == 9 && p[0].buttons == 1u << kA && Name(3, kA) == "Return" && Name(0, kA) == "Cross");
        first.Button(SDL_GAMEPAD_BUTTON_SOUTH, false); Wait();
        Key(SDL_SCANCODE_SPACE, true); Next(); EXPECT(p[3].buttons == 1u << kStart && p[0].buttons == 0 && LastDevice(3) == kKeyboard); Key(SDL_SCANCODE_SPACE, false); Wait();
        first.Unplug(); Next(); EXPECT(Connected() == 8 && Lost() == 1);          // player 4 does not become player 1 in the middle of a game
    }
    // with a controller in the same port
    options::Set("keyboard", "1");
    Key(SDL_SCANCODE_SPACE, true); Next(); EXPECT(Lost() == 0 && p[0].buttons == 1u << kStart); Key(SDL_SCANCODE_SPACE, false); Wait();
    Virtual v;
    v.Plug(0x045e, 0x02ea, "Xbox One Controller"); Next(); EXPECT(Connected() == 1);
    v.Button(SDL_GAMEPAD_BUTTON_SOUTH, true); v.Axis(SDL_GAMEPAD_AXIS_LEFTX, 0.3f); Key(SDL_SCANCODE_Q, true); Next();
    EXPECT(p[0].buttons == (1u << kA | 1u << kL) && p[0].stickX == 30);
    Key(SDL_SCANCODE_W, true); Next(); EXPECT(p[0].stickX == 0 && p[0].stickY == 100);
    v.Unplug(); Next(); EXPECT(Lost() == 0 && p[0].connected);         // he plays with the keys: nobody misses it
    v.Plug(0x045e, 0x02ea, "Xbox One Controller"); Next();
    v.Button(SDL_GAMEPAD_BUTTON_SOUTH, true); Next(); EXPECT(LastDevice(0) == kController);
    v.Unplug(); Next(); EXPECT(Lost() == 1 && p[0].connected);
    Key(SDL_SCANCODE_W, false); Key(SDL_SCANCODE_Q, false); Next();
    Key(SDL_SCANCODE_E, true); Next(); EXPECT(Lost() == 0); Key(SDL_SCANCODE_E, false); Wait();

    EXPECT(SetKey(kA, "Left Ctrl") && !SetKey(kB, "No such key") && input::Key(kA) == "Left Ctrl" && input::Key(kB) == "Backspace");
    Key(SDL_SCANCODE_LCTRL, true, SDL_KMOD_LCTRL); Key(SDL_SCANCODE_W, true, SDL_KMOD_LCTRL); Next(); EXPECT(Pressed(0, kA) && p[0].stickY == 100);
    Key(SDL_SCANCODE_LCTRL, false); Key(SDL_SCANCODE_W, false); Wait();
    EXPECT(SetKey(kB, "Left Ctrl") && input::Key(kA) == "" && Name(0, kA) == "" && SetKey(kA, "Return") && SetKey(kB, "Backspace"));

    static std::string caught;
    caught = "none";
    const auto keep = [](const char* key) { caught = key; };
    CatchKey(keep); Next(); EXPECT(caught == "none");
    Key(SDL_SCANCODE_RETURN, true, SDL_KMOD_LALT); Next(); EXPECT(caught == "none");            // a shortcut stays one
    Key(SDL_SCANCODE_W, true); Next(); EXPECT(caught == "W" && p[0].stickY == 0);
    Key(SDL_SCANCODE_W, false); Key(SDL_SCANCODE_W, true); Next(); EXPECT(p[0].stickY == 100);  // only one key
    Key(SDL_SCANCODE_W, false); Wait();
    CatchKey(keep); Key(SDL_SCANCODE_LCTRL, true, SDL_KMOD_LCTRL); Next(); EXPECT(caught == "Left Ctrl");
    CatchKey(keep); Key(SDL_SCANCODE_ESCAPE, true); Next(); EXPECT(caught == "");
    static Control escape = kB;
    Key(SDL_SCANCODE_ESCAPE, true); Next(); EXPECT(p[0].buttons == 0); Key(SDL_SCANCODE_ESCAPE, false); Wait();
    OnEscape([] { return escape; });
    Key(SDL_SCANCODE_ESCAPE, true); Next(); EXPECT(p[0].buttons == 1u << kB);
    escape = kStart; Next(); EXPECT(p[0].buttons == 1u << kB);
    Key(SDL_SCANCODE_ESCAPE, false); Wait(); EXPECT(p[0].buttons == 0);
    Key(SDL_SCANCODE_ESCAPE, true); Next(); EXPECT(p[0].buttons == 1u << kStart); Key(SDL_SCANCODE_ESCAPE, false); Wait();
    // on the title the key for A is START, and stays it until it goes up
    static bool isTitle;
    isTitle = true;
    OnKeyA([] { return isTitle; });
    Key(SDL_SCANCODE_RETURN, true); Next(); EXPECT(p[0].buttons == 1u << kStart);
    isTitle = false; Wait(); EXPECT(p[0].buttons == 1u << kStart);
    Key(SDL_SCANCODE_RETURN, false); Wait(); EXPECT(p[0].buttons == 0);
    Key(SDL_SCANCODE_RETURN, true); Next(); EXPECT(p[0].buttons == 1u << kA); Key(SDL_SCANCODE_RETURN, false); Wait(); EXPECT(p[0].buttons == 0);
    CatchKey(keep); CatchKey(0); Key(SDL_SCANCODE_W, true); Next(); EXPECT(caught == "" && p[0].stickY == 100);
    Key(SDL_SCANCODE_W, false); Wait();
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
    printf("finished\n");
    fflush(stdout);
    _exit(0);
}

const struct { unsigned bit; Control control; SDL_GamepadButton button; SDL_Scancode key; const char* label; } kButtonTable[] = {
    { 0x001, kLeft, SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_SCANCODE_LEFT, "<" }, { 0x002, kRight, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_SCANCODE_RIGHT, ">" },
    { 0x004, kDown, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_SCANCODE_DOWN, "v" }, { 0x008, kUp, SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_SCANCODE_UP, "^" },
    { 0x010, kZ, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_SCANCODE_V, "Z" }, { 0x040, kL, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_SCANCODE_Q, "L" },
    { 0x100, kA, SDL_GAMEPAD_BUTTON_SOUTH, SDL_SCANCODE_RETURN, "A" }, { 0x200, kB, SDL_GAMEPAD_BUTTON_WEST, SDL_SCANCODE_BACKSPACE, "B" },
    { 0x400, kX, SDL_GAMEPAD_BUTTON_EAST, SDL_SCANCODE_X, "X" }, { 0x800, kY, SDL_GAMEPAD_BUTTON_NORTH, SDL_SCANCODE_C, "Y" },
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

// The record of the tape for this retrace, as events.
void Act()
{
    static unsigned before;
    PadState pads[InputTape::kPorts];
    sRun.tape.Read((U32)gRetraces, pads);
    const unsigned now = pads[0].button;
    for (const auto& b : kButtonTable) {
        if (!((now ^ before) & b.bit)) continue;
        const bool down = now & b.bit;
        if (sRun.device == "keyboard") Key(b.key, down);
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
    TestShortcut();
    TestTouch();
    printf(sBad ? "input: %d things are not so\n" : "input: good\n", sBad);
    fflush(stdout);
    _exit(sBad != 0);
}
