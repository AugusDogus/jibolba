#include "input.h"
#include "key_names.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace input {
namespace {
enum { kNoPort = -1 };

// ---- What one device presses ----

// The game looks at the controllers for each of its pictures, that is at every second reading or less often. So a press lasts for some readings at least.
enum { kShortestPress = 3 };
enum { kSlowly = kControls, kPresses };     // the key for walking slowly is none of the console's
const unsigned kAllControls = (1u << kControls) - 1;
struct Presses {
    unsigned down = 0;          // 1 << Control
    unsigned ignored = 0;       // down since before the end of a rest
    unsigned char left[kPresses] = {};

    void Set(unsigned now)
    {
        for (int i = 0; i < kPresses; i++) if ((now & ~down) >> i & 1) left[i] = kShortestPress;
        down = now;
        ignored &= now;
    }
    unsigned Read()
    {
        unsigned seen = down & ~ignored;
        for (int i = 0; i < kPresses; i++) if (left[i]) { left[i]--; seen |= 1u << i; }
        return seen;
    }
    void Forget()
    {
        ignored = down;
        memset(left, 0, sizeof left);
    }
};

// ---- Controllers ----

// Every controller by the places of its buttons, which are those of the console's: A below, B on the left, X on the right, Y above. SDL gives a GameCube
// controller's buttons these places as well, and calls the clicks at the end of its triggers MISC3 and MISC4.
const struct { SDL_GamepadButton button; Control control; } kPadButtons[] = {
    { SDL_GAMEPAD_BUTTON_SOUTH, kA }, { SDL_GAMEPAD_BUTTON_WEST, kB }, { SDL_GAMEPAD_BUTTON_EAST, kX }, { SDL_GAMEPAD_BUTTON_NORTH, kY },
    { SDL_GAMEPAD_BUTTON_START, kStart }, { SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, kZ }, { SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, kL },
    { SDL_GAMEPAD_BUTTON_DPAD_LEFT, kLeft }, { SDL_GAMEPAD_BUTTON_DPAD_RIGHT, kRight }, { SDL_GAMEPAD_BUTTON_DPAD_DOWN, kDown }, { SDL_GAMEPAD_BUTTON_DPAD_UP, kUp },
};
const float kPull = 0.5f, kLetGo = 0.4f;    // a trigger presses L or R from half of its way on
const float kPlays = 0.5f;                  // a stick that is this far out is somebody playing, not an old spring

struct Pad {
    SDL_JoystickID id;
    SDL_Gamepad* gamepad;
    int port;
    bool clicks;                            // a GameCube controller: L and R are the clicks, not half of the way
    unsigned buttons = 0;                   // 1 << SDL_GamepadButton
    float axes[SDL_GAMEPAD_AXIS_COUNT] = {};
    Presses presses;
    bool pulledL = false, pulledR = false;
    bool rumbles = false;
    Uint64 rumbledAt = 0;
};
struct Gone { bool lost; SDL_GUID guid; std::string serial; };      // the controller that was pulled out of a port

std::vector<Pad> sPads;
Gone sGone[kPorts];
Device sLast[kPorts];
bool sStarted, sRests;

// ---- Keyboard, mouse and fingers ----

// A key: SDL's scancode, or behind those a place in kMouseNames.
enum { kNoKey = SDL_SCANCODE_UNKNOWN, kMouse = SDL_SCANCODE_COUNT, kMouseLeft = kMouse, kMouseRight = kMouse + 2 };
int sKeys[kActions] = {
    SDL_SCANCODE_SPACE, kMouseLeft, kMouseRight, SDL_SCANCODE_E, SDL_SCANCODE_LSHIFT, SDL_SCANCODE_Q, SDL_SCANCODE_F, SDL_SCANCODE_P, SDL_SCANCODE_LCTRL,
    SDL_SCANCODE_W, SDL_SCANCODE_S, SDL_SCANCODE_A, SDL_SCANCODE_D, SDL_SCANCODE_I, SDL_SCANCODE_K, SDL_SCANCODE_J, SDL_SCANCODE_L,
};
Presses sKeyboard, sWheel, sFingers;
struct Held { int key; unsigned pressed; };     // a key that is down, and what it has pressed
std::vector<Held> sHeld;
touch::Controller sTouch;
touch::Screen sScreen;
int sKeyboardPort = 0, sTouchPort = 0;
void (*sOnKey)(const char* key);
Place (*sPlace)();

Place PlaceNow() { return sPlace ? sPlace() : Place{ kFoot, kFoot, kB }; }
bool IsPlay(Where where) { return where >= kFoot; }

int KeyCalled(const char* name)
{
    for (int i = 0; i < kMouseKeys; i++) if (!strcmp(kMouseNames[i], name)) return kMouse + i;
    return SDL_GetScancodeFromName(name);
}
const char* NameOf(int key) { return key >= kMouse ? kMouseNames[key - kMouse] : SDL_GetScancodeName((SDL_Scancode)key); }

// ---- What an action presses ----

constexpr unsigned Bit(int control) { return 1u << control; }

unsigned Pressing(Action action, Where where)
{
    static const unsigned kUsual[kActions] = { Bit(kA), Bit(kB), Bit(kY), Bit(kX), Bit(kL), Bit(kR), Bit(kZ), Bit(kStart), Bit(kSlowly),
        Bit(kStickUp), Bit(kStickDown), Bit(kStickLeft), Bit(kStickRight), Bit(kCUp), Bit(kCDown), Bit(kCLeft), Bit(kCRight) };
    switch (where) {
    case kElsewhere: case kFoot: case kCannon: break;
    case kTitle: if (action == kJump) return Bit(kStart); break;                // all that does something there
    case kMenu: if (action == kCareful) return 0; break;
    case kRiver: if (action == kCareful) return Bit(kX); break;                 // ducks
    case kBoard:
        switch (action) {
        case kPower: return Bit(kZ);                                            // turbo
        case kWeapon: return Bit(kL);                                           // these two drift in the air
        case kUse: return Bit(kR);
        case kCareful: return Bit(kX);
        default: break;
        }
        break;
    case kCatapult:                                                             // it drives by buttons
        switch (action) {
        case kForward: return Bit(kStickUp) | Bit(kA);
        case kBack: return Bit(kStickDown) | Bit(kX);
        case kCareful: return Bit(kX);
        default: break;
        }
        break;
    case kFlea:
        if (action == kAttack) return Bit(kA);                                  // throws it, and lets it bite
        if (action == kThrow) return Bit(kZ);                                   // puts it away
        break;
    case kTelescope: if (action == kThrow) return Bit(kB); break;               // Y does not leave it
    }
    return kUsual[action];
}

// The key that is best named for a control in a place, kNoKey if there is none.
int KeyFor(Control control, Where where, Control back)
{
    static const int kArrows[] = { SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_DOWN, SDL_SCANCODE_UP };
    if (control <= kUp) return kArrows[control];
    if (where == kMenu) {
        if (control == kA) return SDL_SCANCODE_RETURN;
        if (control == back || (control == kB && back == kStart)) return SDL_SCANCODE_ESCAPE;       // B closes what START closes
        if (control == kY) return SDL_SCANCODE_DELETE;
    }
    if (control == kStart && where != kTitle) return SDL_SCANCODE_ESCAPE;
    if (where == kFlea && control == kA && sKeys[kAttack]) return sKeys[kAttack];
    if (where == kRiver && control == kX && sKeys[kCareful]) return sKeys[kCareful];
    if (where == kCatapult && control == kA && sKeys[kForward]) return sKeys[kForward];
    if (where == kCatapult && control == kX && sKeys[kBack]) return sKeys[kBack];
    for (int a = 0; a < kActions; a++) if (sKeys[a] && Pressing((Action)a, where) & Bit(control)) return sKeys[a];
    return control == kA || control == kStart ? SDL_SCANCODE_RETURN : kNoKey;
}

// What a key presses now.
unsigned PressingKey(int key)
{
    const Place place = PlaceNow();
    if (key >= SDL_SCANCODE_RIGHT && key <= SDL_SCANCODE_UP) {
        static const Control kArrows[] = { kRight, kLeft, kDown, kUp };         // in SDL's order
        return Bit(kArrows[key - SDL_SCANCODE_RIGHT]);
    }
    if (key == SDL_SCANCODE_ESCAPE) return Bit(place.now == kMenu || place.now == kTitle ? place.back : kStart);
    if (place.now == kMenu) {
        if (key == kMouseLeft) return place.goesOn ? Bit(kA) : 0;               // else it is a click at something
        if (key == kMouseRight || key == SDL_SCANCODE_BACKSPACE) return Bit(place.back);
        if (key == SDL_SCANCODE_DELETE) return Bit(kY);                         // deletes a saved game
    }
    if (key == kMouseLeft && place.now == kTitle) return Bit(kStart);
    if (place.now == kElsewhere) {              // any button ends a movie; the message about the memory card at the start is a menu
        if (key == kMouseLeft) return Bit(kA);
        if (key == kMouseRight) return Bit(kB);
    }
    const bool isReturn = key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_KP_ENTER;
    if (isReturn && place.now == kMenu) return Bit(kA);
    const int action = (int)(std::find(sKeys, sKeys + kActions, key) - sKeys);
    if (action != kActions) return Pressing((Action)action, place.now);
    return isReturn ? Bit(place.now == kTitle ? kStart : kA) : 0;
}

// ---- Mouse ----

const float kDegreesPerCount = 0.14f;       // at full speed
const float kUnitsPerDegree = 65536 / 360.0f;
float sMouseSpeed = 0.5f;
bool sInverted;
float sWayX, sWayY;                         // units of Port::lookX that no reading has had
bool sWantsPointer;                         // somebody has played, with whatever, since the window got the focus
bool sHeldFast, sCaught;                    // HoldsPointer and CatchesPointer at the last reading
// After a controller the mouse takes over when it has gone this far, in counts. A table that shakes moves it to and fro, which adds up to nothing. In play the way fades, half
// of it in a second, so that a push now and then does not add up either, but a slow hand does. In a menu one sees the pointer go, and nothing fades.
const float kTakesOver = 50, kTakesOverInMenu = 20;
const float kFadesIn = 1000 * SDL_NS_PER_MS;
float sPushX, sPushY;                       // since somebody has done something with the controller
Uint64 sPushedAt;                           // the last time
enum { kMostNotches = 4, kNotchEvery = 2 * kShortestPress, kZoomLasts = 6 };
const Uint64 kSameTurn = 250 * SDL_NS_PER_MS;        // by the clock and not by readings, which are fewer on a busy computer
int sNotches;                               // of the wheel, that a menu has not had; up is positive
int sWheelWait;                             // readings until a menu gets the next one
Uint64 sTurnedAt;                           // when the last notch came that was not for a menu

// ---- The pointer in menus ----

bool IsAfterController();
void Played(int port, Device device);

// It does not take the selection away from the keys because of a push against the table: behind a key it has to go this far.
const float kStirs = 6;
struct Spot { float x, y; };                // in the window
struct Pointer {
    Spot at, clickedAt, restsAt;
    bool moved, clicked, held, rests;
} sPointer;

bool IsPointing()
{
    const Place place = PlaceNow();
    return place.now == kMenu && !place.goesOn && !sOnKey;
}

void Point(Spot at, bool clicks)
{
    const bool goes = !clicks || at.x != sPointer.at.x || at.y != sPointer.at.y;
    sPointer.at = at;
    if (!IsPointing() || IsAfterController()) return;
    if (sPointer.rests && !clicks && std::hypot(at.x - sPointer.restsAt.x, at.y - sPointer.restsAt.y) < kStirs) return;
    sPointer.rests = false;
    sPointer.moved |= goes;
    Played(KeyboardPort(), kKeyboard);
    if (!clicks) return;
    sPointer.clicked = sPointer.held = true;
    sPointer.clickedAt = at;
}
void RestPointer()
{
    if (!sPointer.rests) sPointer.restsAt = sPointer.at;
    sPointer.rests = true;
}

void ReadPointer(Port* port)
{
    if (!IsPointing()) sPointer.moved = sPointer.clicked = sPointer.held = false;
    const bool does = sPointer.moved || sPointer.clicked || sPointer.held;
    if (port && does && sScreen.width > 0 && sScreen.height > 0) {
        // The picture is as large as the window lets it be, in its middle.
        const float shape = PlaceNow().shape, height = std::min(sScreen.height, sScreen.width / shape), units = 480 / height;
        const Spot at = sPointer.clicked ? sPointer.clickedAt : sPointer.at;
        const auto sixteenths = [](float v) { return (int)std::lround(std::clamp(v * 16, -32767.0f, 32767.0f)); };
        port->moved = sPointer.moved;
        port->clicked = sPointer.clicked;
        port->held = sPointer.held;
        const float right = at.x - sScreen.width / 2, down = at.y - sScreen.height / 2, kRounding = 0.5f;
        port->beside = std::abs(right) > height * shape / 2 + kRounding || std::abs(down) > height / 2 + kRounding;
        port->pointX = sixteenths(right * units + 320);
        port->pointY = sixteenths(down * units + 240);
    }
    sPointer.moved = sPointer.clicked = false;
}

void SetHeld()
{
    unsigned down = 0;
    for (const Held& h : sHeld) down |= h.pressed;
    sKeyboard.Set(down);
}

// Presses something for some readings.
void Tap(unsigned pressed, int readings)
{
    sWheel.Set(pressed);
    sWheel.Set(0);
    for (int i = 0; i < kPresses; i++) if (pressed >> i & 1) sWheel.left[i] = (unsigned char)readings;
}

// ---- Motors ----

const Uint64 kRumbleLasts = 1000, kRumbleAgain = 500;       // milliseconds: a motor stops by itself if nobody reads the controllers any more
unsigned sMotors;
float sRumble = 0.5f;

void Rumble(Pad& pad)
{
    const bool on = !sRests && sRumble > 0 && pad.port != kNoPort && sMotors >> pad.port & 1;
    const Uint64 now = SDL_GetTicks();
    if (on ? pad.rumbles && pad.rumbledAt && now - pad.rumbledAt < kRumbleAgain : !pad.rumbles) return;
    const Uint16 strength = on ? (Uint16)std::lround(sRumble * 65535) : 0;
    SDL_RumbleGamepad(pad.gamepad, strength, strength, on ? kRumbleLasts : 0);
    pad.rumbles = on;
    pad.rumbledAt = now;
}

// ---- Ports ----

Pad* Find(SDL_JoystickID id)
{
    for (Pad& p : sPads) if (p.id == id) return &p;
    return nullptr;
}
Pad* InPort(int port)
{
    for (Pad& p : sPads) if (p.port == port) return &p;
    return nullptr;
}

std::string Serial(SDL_Gamepad* gamepad)
{
    const char* s = SDL_GetGamepadSerial(gamepad);
    return s ? s : "";
}

void PutIn(Pad& pad, int port)
{
    pad.port = port;
    SDL_SetGamepadPlayerIndex(pad.gamepad, port);           // the lights on the controller
    if (port != kNoPort) sGone[port].lost = false;
}

int PortItHad(SDL_Gamepad* gamepad)
{
    const SDL_GUID guid = SDL_GetJoystickGUID(SDL_GetGamepadJoystick(gamepad));
    for (int i = 0; i < kPorts; i++)
        if (sGone[i].lost && !InPort(i) && !memcmp(&sGone[i].guid, &guid, sizeof guid) && sGone[i].serial == Serial(gamepad)) return i;
    return kNoPort;
}
int LowestFreePort()
{
    for (int i = 0; i < kPorts; i++) if (!InPort(i)) return i;
    return kNoPort;
}

void Update(Pad& pad)
{
    unsigned now = 0;
    for (const auto& b : kPadButtons) if (pad.buttons >> b.button & 1) now |= 1u << b.control;
    const float l = pad.axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER], r = pad.axes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER];
    pad.pulledL = pad.clicks ? pad.buttons >> SDL_GAMEPAD_BUTTON_MISC3 & 1 : l >= (pad.pulledL ? kLetGo : kPull);
    pad.pulledR = pad.clicks ? pad.buttons >> SDL_GAMEPAD_BUTTON_MISC4 & 1 : r >= (pad.pulledR ? kLetGo : kPull);
    now |= pad.pulledL << kL | pad.pulledR << kR;
    const bool pressed = now & ~pad.presses.down;
    if (pressed && pad.port == kNoPort) PutIn(pad, LowestFreePort());
    bool plays = pressed;
    for (int a = SDL_GAMEPAD_AXIS_LEFTX; a <= SDL_GAMEPAD_AXIS_RIGHTY; a++) plays |= std::fabs(pad.axes[a]) >= kPlays;
    pad.presses.Set(now);
    if (!plays || pad.port == kNoPort) return;
    sLast[pad.port] = kController;
    if (pad.port != KeyboardPort()) return;
    sWantsPointer = true;
    sPushX = sPushY = 0;
}

float Way(Sint16 value) { return std::max(value / 32767.0f, -1.0f); }

void Add(SDL_JoystickID id)
{
    if (Find(id)) return;
    SDL_Gamepad* gamepad = SDL_OpenGamepad(id);
    if (!gamepad) {
        SDL_Log("The controller \"%s\" cannot be used: %s", SDL_GetGamepadNameForID(id), SDL_GetError());
        return;
    }
    sPads.push_back({ id, gamepad, kNoPort, SDL_GetGamepadType(gamepad) == SDL_GAMEPAD_TYPE_GAMECUBE });
    Pad& pad = sPads.back();
    PutIn(pad, PortItHad(gamepad));
    // What is held already, or stuck, is no press.
    for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; b++) if (SDL_GetGamepadButton(gamepad, (SDL_GamepadButton)b)) pad.buttons |= 1u << b;
    for (int a = 0; a < SDL_GAMEPAD_AXIS_COUNT; a++) pad.axes[a] = Way(SDL_GetGamepadAxis(gamepad, (SDL_GamepadAxis)a));
    pad.presses.down = kAllControls;
    Update(pad);
    pad.presses.Forget();
}

void Remove(SDL_JoystickID id)
{
    Pad* pad = Find(id);
    if (!pad) return;
    const int port = pad->port;
    if (port != kNoPort) sGone[port] = { true, SDL_GetJoystickGUID(SDL_GetGamepadJoystick(pad->gamepad)), Serial(pad->gamepad) };
    SDL_CloseGamepad(pad->gamepad);
    sPads.erase(sPads.begin() + (pad - sPads.data()));
}

// ---- Events ----

// The keys that go with shortcuts of the window and the system, as Alt and Return, are not for the game, unless the game has the modifier itself.
bool IsShortcut(SDL_Keymod mod)
{
    static const struct { SDL_Keymod bit; SDL_Scancode key; } kModifiers[] = {
        { SDL_KMOD_LCTRL, SDL_SCANCODE_LCTRL }, { SDL_KMOD_RCTRL, SDL_SCANCODE_RCTRL }, { SDL_KMOD_LALT, SDL_SCANCODE_LALT }, { SDL_KMOD_RALT, SDL_SCANCODE_RALT },
        { SDL_KMOD_LGUI, SDL_SCANCODE_LGUI }, { SDL_KMOD_RGUI, SDL_SCANCODE_RGUI },
    };
    for (const auto& m : kModifiers) if (mod & m.bit && std::find(sKeys, sKeys + kActions, m.key) == sKeys + kActions) return true;
    return false;
}

void Played(int port, Device device)
{
    if (port == kNoPort) return;
    sLast[port] = device;
    sGone[port].lost = false;
}

bool Catch(int key)
{
    if (!sOnKey) return false;
    auto function = sOnKey;
    sOnKey = 0;
    function(key == SDL_SCANCODE_ESCAPE ? "" : NameOf(key));
    return true;
}

void Press(int key, bool down)
{
    std::erase_if(sHeld, [key](const Held& h) { return h.key == key; });
    if (down) {
        const unsigned pressed = PressingKey(key);
        if (!pressed) return;
        sHeld.push_back({ key, pressed });
        Played(KeyboardPort(), kKeyboard);
    }
    SetHeld();
}

void OnKey(const SDL_KeyboardEvent& key)
{
    if (key.repeat || key.scancode == SDL_SCANCODE_UNKNOWN) return;
    // Ctrl and its like can be keys of the game too.
    const bool alone = key.scancode >= SDL_SCANCODE_LCTRL && key.scancode <= SDL_SCANCODE_RGUI;
    if (key.down) {
        if ((!alone || !sOnKey) && IsShortcut(key.mod)) return;
        if (Catch(key.scancode)) return;
        sWantsPointer = true;
        RestPointer();
    }
    Press(key.scancode, key.down);
}

// Whether somebody has played with a controller where the mouse belongs, in the window as it is now.
bool IsAfterController() { return sStarted && !sRests && sWantsPointer && KeyboardPort() != kNoPort && sLast[KeyboardPort()] == kController; }

// A finger or a pen on a screen sends events of a mouse as well.
bool IsMouse(SDL_MouseID which) { return which != SDL_TOUCH_MOUSEID && which != SDL_PEN_MOUSEID && KeyboardPort() != kNoPort; }

void OnMouseButton(const SDL_MouseButtonEvent& button)
{
    if (!IsMouse(button.which) || button.button < 1 || button.button > kMouseButtons) return;
    const int key = kMouse + button.button - 1;
    if (key == kMouseLeft && !button.down) sPointer.held = false;
    if (button.down) {
        if (Catch(key)) return;
        if (key == kMouseLeft && IsPointing()) {
            sWantsPointer = true;
            Played(KeyboardPort(), kKeyboard);
            Point({ button.x, button.y }, true);
            return;
        }
        // A click that only gives the pointer back to the game is no blow.
        const bool isFree = IsPlay(PlaceNow().now) && !CatchesPointer() && !IsAfterController();
        sWantsPointer = true;
        if (isFree) { Played(KeyboardPort(), kKeyboard); return; }
    }
    Press(key, button.down);
}

void OnWheel(const SDL_MouseWheelEvent& wheel)
{
    const int notches = wheel.integer_y;            // a trackpad moves in small parts of one
    if (!IsMouse(wheel.which) || !notches || Catch(kMouse + (notches > 0 ? kWheelUp : kWheelDown))) return;
    const Where where = PlaceNow().now;
    if (where == kMenu) {
        RestPointer();
        if (notches > 0 != sNotches > 0) sNotches = 0;
        sNotches = std::clamp(sNotches + notches, -(int)kMostNotches, (int)kMostNotches);
        return;
    }
    if (!CatchesPointer()) return;
    const int action = (int)(std::find(sKeys, sKeys + kActions, kMouse + (notches > 0 ? kWheelUp : kWheelDown)) - sKeys);
    if (action == kActions && where == kTelescope) { Tap(Bit(notches > 0 ? kCUp : kCDown), kZoomLasts); return; }
    // One turn of the wheel has several notches, and there are only two weapons.
    if (wheel.timestamp - sTurnedAt >= kSameTurn) Tap(Pressing(action == kActions ? kWeapon : (Action)action, where), kShortestPress);
    sTurnedAt = wheel.timestamp;
}

void OnMotion(const SDL_MouseMotionEvent& motion)
{
    if (!IsMouse(motion.which)) return;
    if (IsAfterController() && (sMouseSpeed > 0 || !IsPlay(PlaceNow().now))) {
        const bool isMenu = PlaceNow().now == kMenu;
        const float left = isMenu ? 1 : std::exp2(-(float)(motion.timestamp - sPushedAt) / kFadesIn);
        sPushedAt = motion.timestamp;
        sPushX = sPushX * left + motion.xrel;
        sPushY = sPushY * left + motion.yrel;
        if (std::hypot(sPushX, sPushY) >= (isMenu ? kTakesOverInMenu : kTakesOver)) {
            Played(KeyboardPort(), kKeyboard);
            sPointer.rests = false;
        }
    }
    if (!sCaught) Point({ motion.x, motion.y }, false);
    if (!sCaught) return;
    const float units = kDegreesPerCount * kUnitsPerDegree * sMouseSpeed;
    sWayX += motion.xrel * units;
    sWayY += motion.yrel * (sInverted ? units : -units);
}

void OnFinger(const SDL_TouchFingerEvent& finger, bool lifted)
{
    if (sTouchPort == kNoPort) return;
    if (lifted) sTouch.Lift((long long)finger.fingerID);
    else sTouch.Move((long long)finger.fingerID, finger.x * sScreen.width, finger.y * sScreen.height);
    sFingers.Set(sTouch.Buttons());
    if (!lifted) Played(sTouchPort, kTouch);
}

void ForgetMouse()
{
    sWayX = sWayY = 0;
    sNotches = sWheelWait = 0;
    sPointer.moved = sPointer.clicked = sPointer.held = false;
}
void LetGo()            // keys, mouse and fingers; SDL itself lets go of the controllers when the window loses them
{
    sHeld.clear();
    SetHeld();
    ForgetMouse();
    sWantsPointer = false;
    sTouch.LiftAll();
    sFingers.Set(0);
}

// ---- Reading ----

void Steer(int* toX, int* toY, float x, float y)        // of several sticks in a port the one that is farthest out counts
{
    const int newX = (int)std::lround(x * 100), newY = (int)std::lround(y * 100);
    if (newX * newX + newY * newY > *toX * *toX + *toY * *toY) { *toX = newX; *toY = newY; }
}

// Keys as a stick: all the way, and on the diagonals as far as a round stick goes. Slowly is half of the speed: the game takes no notice of the first 19 of 100 and
// of the last 22, on each axis (InputDevicePad::SetResponse).
void SteerByKeys(int* toX, int* toY, unsigned down, Control left)
{
    const bool slowly = left == kStickLeft && down >> kSlowly & 1;
    float x = (float)(down >> (left + 1) & 1) - (float)(down >> left & 1), y = (float)(down >> (left + 3) & 1) - (float)(down >> (left + 2) & 1);
    const float way = x != 0 && y != 0 ? (slowly ? 0.41f : 0.7071f) : slowly ? 0.5f : 1.0f;
    x *= way;
    y *= way;
    Steer(toX, toY, x, y);
}

// Who aims by the console's stick pushes it down to look up. Whoever has a mouse as well looks up with W, as he does with the mouse.
bool Aims(Where where) { return where == kFlea || where == kTelescope || where == kCannon; }
unsigned UpsideDown(unsigned keys)
{
    const unsigned both = Bit(kStickUp) | Bit(kStickDown), now = keys & both;
    return now && now != both ? keys ^ both : keys;
}

enum { kButtonMask = (1 << kButtons) - 1 };

// Whole units; the rest stays for the next time.
int Take(float* way)
{
    const int whole = (int)*way;
    *way -= (float)whole;
    return whole;
}

// Before the keys are read: whose the pointer is, and what is left of the wheel.
void ReadMouse(Port* port)
{
    const bool catches = CatchesPointer();
    if (!catches || !sCaught) sWayX = sWayY = 0;            // what moved the free pointer does not turn the view
    sCaught = catches;
    sHeldFast = HoldsPointer();
    if (sWheelWait) sWheelWait--;
    const Place place = PlaceNow();
    if (place.now != kMenu) sNotches = 0;
    else if (sNotches && !sWheelWait) {
        Tap(Bit(place.sideways ? (sNotches > 0 ? kLeft : kRight) : sNotches > 0 ? kUp : kDown), kShortestPress);
        sNotches += sNotches > 0 ? -1 : 1;
        sWheelWait = kNotchEvery;
    }
    ReadPointer(port);
    if (!port) return;
    port->lookX = Take(&sWayX);
    port->lookY = Take(&sWayY);
}

// The size of the window for the buttons on the screen, in its own coordinates, which are those of the fingers.
void MeasureWindow(SDL_Window* window)
{
#if defined(SDL_PLATFORM_ANDROID) || defined(SDL_PLATFORM_IOS)
    const float kDots = 160;                // dots per inch of a screen whose scale is 1
#else
    const float kDots = 96;
#endif
    int width, height;
    SDL_Rect safe;
    if (!window || !SDL_GetWindowSize(window, &width, &height) || !SDL_GetWindowSafeArea(window, &safe)) return;
    SetTouchScreen({ (float)width, (float)height, (float)safe.x, (float)safe.y, (float)(width - safe.x - safe.w), (float)(height - safe.y - safe.h),
        kDots * SDL_GetWindowDisplayScale(window) / SDL_GetWindowPixelDensity(window) });
}
}

void Start()
{
    if (sStarted) return;
    sStarted = true;
    int windows = 0;
    SDL_Window** window = SDL_GetWindows(&windows);
    if (windows) MeasureWindow(window[0]);
    SDL_free(window);
    if (windows && SDL_HasScreenKeyboardSupport() && !SDL_HasKeyboard()) ShowTouch(true);      // a phone
    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    for (int i = 0; ids && i < count; i++) Add(ids[i]);
    SDL_free(ids);
}

void Stop()
{
    sMotors = 0;
    for (Pad& p : sPads) { Rumble(p); SDL_CloseGamepad(p.gamepad); }
    sPads.clear();
    LetGo();
    for (int i = 0; i < kPorts; i++) { sGone[i].lost = false; sLast[i] = kNobody; }
    sStarted = false;
}

void OnEvent(const SDL_Event& e)
{
    switch (e.type) {
    case SDL_EVENT_GAMEPAD_ADDED: if (sStarted) Add(e.gdevice.which); break;
    case SDL_EVENT_GAMEPAD_REMOVED: Remove(e.gdevice.which); break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
        if (Pad* pad = Find(e.gbutton.which)) {
            const unsigned bit = 1u << e.gbutton.button;
            pad->buttons = e.gbutton.down ? pad->buttons | bit : pad->buttons & ~bit;
            Update(*pad);
        }
        break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        if (Pad* pad = Find(e.gaxis.which); pad && e.gaxis.axis < SDL_GAMEPAD_AXIS_COUNT) {
            pad->axes[e.gaxis.axis] = Way(e.gaxis.value);
            Update(*pad);
        }
        break;
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP: OnKey(e.key); break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP: OnMouseButton(e.button); break;
    case SDL_EVENT_MOUSE_WHEEL: OnWheel(e.wheel); break;
    case SDL_EVENT_MOUSE_MOTION: OnMotion(e.motion); break;
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION: OnFinger(e.tfinger, false); break;
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED: OnFinger(e.tfinger, true); break;
    case SDL_EVENT_WINDOW_RESIZED:
    case SDL_EVENT_WINDOW_SAFE_AREA_CHANGED:
    case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED: MeasureWindow(SDL_GetWindowFromEvent(&e)); break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
    case SDL_EVENT_DID_ENTER_BACKGROUND: LetGo(); break;
    }
}

void Read(Port* ports)
{
    for (int i = 0; i < kPorts; i++) {
        ports[i] = {};
        ports[i].connected = InPort(i) || i == KeyboardPort() || (i == sTouchPort && sLast[i] == kTouch);
    }
    auto press = [ports](int port, unsigned seen) { if (port != kNoPort) ports[port].buttons |= seen & kButtonMask; };
    for (Pad& pad : sPads) {
        Rumble(pad);
        const unsigned seen = pad.presses.Read();
        if (sRests || pad.port == kNoPort) continue;
        Port& p = ports[pad.port];
        press(pad.port, seen);
        Steer(&p.stickX, &p.stickY, pad.axes[SDL_GAMEPAD_AXIS_LEFTX], -pad.axes[SDL_GAMEPAD_AXIS_LEFTY]);
        Steer(&p.cX, &p.cY, pad.axes[SDL_GAMEPAD_AXIS_RIGHTX], -pad.axes[SDL_GAMEPAD_AXIS_RIGHTY]);
        p.triggerL = (int)std::lround(std::max(pad.axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER], 0.0f) * 255);
        p.triggerR = (int)std::lround(std::max(pad.axes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER], 0.0f) * 255);
    }
    ReadMouse(sRests || KeyboardPort() == kNoPort ? nullptr : &ports[KeyboardPort()]);
    const unsigned keys = sKeyboard.Read() | sWheel.Read(), fingers = sFingers.Read();
    if (sRests) return;
    if (const int port = KeyboardPort(); port != kNoPort) {
        Port& p = ports[port];
        press(port, keys);
        SteerByKeys(&p.stickX, &p.stickY, Aims(PlaceNow().now) ? UpsideDown(keys) : keys, kStickLeft);
        SteerByKeys(&p.cX, &p.cY, keys, kCLeft);
    }
    if (sTouchPort != kNoPort) {
        Port& p = ports[sTouchPort];
        float x, y;
        press(sTouchPort, fingers);
        sTouch.Stick(false, &x, &y);
        Steer(&p.stickX, &p.stickY, x, y);
        sTouch.Stick(true, &x, &y);
        Steer(&p.cX, &p.cY, x, y);
    }
    for (int i = 0; i < kPorts; i++) {          // on the console the button is at the end of the trigger's way
        if (ports[i].buttons >> kL & 1) ports[i].triggerL = 255;
        if (ports[i].buttons >> kR & 1) ports[i].triggerR = 255;
    }
}

void Rest(bool on)
{
    if (sRests == on) return;
    sRests = on;
    for (Pad& p : sPads) { p.presses.Forget(); Rumble(p); }
    sKeyboard.Forget();
    sWheel.Forget();
    sFingers.Forget();
    ForgetMouse();
}

void SetKeyboardPort(int port) { sKeyboardPort = port >= 0 && port < kPorts ? port : kNoPort; }
int KeyboardPort()
{
    // Whoever has only the keyboard is player 1, whatever is set: the menus listen to him alone.
    const bool taken = InPort(0) || sGone[0].lost || (sTouchPort == 0 && sLast[0] == kTouch);
    return sKeyboardPort == kNoPort || taken ? sKeyboardPort : 0;
}
void SetTouchPort(int port) { sTouchPort = port >= 0 && port < kPorts ? port : kNoPort; }
void SetRumble(float strength)
{
    sRumble = std::clamp(strength, 0.0f, 1.0f);
    for (Pad& p : sPads) {
        p.rumbledAt = 0;        // a motor that runs gets the new strength at once
        Rumble(p);
    }
}
void SetMotors(unsigned ports)
{
    sMotors = ports;
    for (Pad& p : sPads) Rumble(p);
}

void Swap(int port, int other)
{
    Pad *a = InPort(port), *b = InPort(other);
    if (a) PutIn(*a, other);
    if (b) PutIn(*b, port);
}

bool SetKey(Action action, const char* key)
{
    const int code = KeyCalled(key);
    if (code == kNoKey) return false;
    sHeld.clear();
    SetHeld();
    std::replace(sKeys, sKeys + kActions, code, (int)kNoKey);
    sKeys[action] = code;
    return true;
}
std::string Key(Action action) { return NameOf(sKeys[action]); }
void CatchKey(void (*function)(const char* key)) { sOnKey = function; }
void OnPlace(Place (*place)()) { sPlace = place; }
Where PlaceToPlay() { return PlaceNow().play; }
void SetMouse(float speed, bool inverted)
{
    sMouseSpeed = std::clamp(speed, 0.0f, 1.0f);
    sInverted = inverted;
}

bool HoldsPointer()
{
    const int port = KeyboardPort();
    if (!sStarted || sRests || !sWantsPointer || port == kNoPort) return false;
    // After a controller too: a free pointer that nobody sees would leave the window, or come to its edge, behind which its motion no longer arrives here.
    if (sLast[port] != kKeyboard && !(sLast[port] == kController && sMouseSpeed > 0)) return false;
    const Where where = PlaceNow().now;
    return where == kElsewhere ? sHeldFast : IsPlay(where);     // between two levels it stays as it is, so that the pointer does not flicker
}

bool CatchesPointer() { return HoldsPointer() && sLast[KeyboardPort()] == kKeyboard; }

bool HidesPointer()
{
    if (!sStarted || sRests || !sWantsPointer || HoldsPointer()) return false;
    const Place place = PlaceNow();
    return place.now == kElsewhere || (place.now == kMenu && place.goesOn);
}

bool ShowsPointer()
{
    const int port = KeyboardPort();
    return sStarted && !sRests && port != kNoPort && (sLast[port] == kKeyboard || sLast[port] == kNobody) && IsPointing();
}

unsigned Lost()
{
    unsigned ports = 0;
    for (int i = 0; i < kPorts; i++) ports |= (unsigned)(sGone[i].lost && sLast[i] == kController) << i;
    return ports;
}

// ---- Names ----

Device LastDevice(int port) { return sLast[port]; }

static Style PadStyle(const Pad& pad)
{
    if (pad.clicks) return kConsoleStyle;
    switch (SDL_GetGamepadType(pad.gamepad)) {
    case SDL_GAMEPAD_TYPE_PS3: case SDL_GAMEPAD_TYPE_PS4: case SDL_GAMEPAD_TYPE_PS5: return kPlayStationStyle;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT: return kNintendoStyle;
    default: return kXboxStyle;         // SDL gives a controller that it does not know these letters
    }
}

static std::string PadName(const Pad& pad, Control control)
{
    const SDL_GamepadType type = SDL_GetGamepadType(pad.gamepad);
    const bool sony = PadStyle(pad) == kPlayStationStyle, nintendo = PadStyle(pad) == kNintendoStyle;
    for (const auto& b : kPadButtons) {
        if (b.control != control) continue;
        switch (SDL_GetGamepadButtonLabel(pad.gamepad, b.button)) {
        case SDL_GAMEPAD_BUTTON_LABEL_A: return "A";
        case SDL_GAMEPAD_BUTTON_LABEL_B: return "B";
        case SDL_GAMEPAD_BUTTON_LABEL_X: return "X";
        case SDL_GAMEPAD_BUTTON_LABEL_Y: return "Y";
        case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return "Cross";
        case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return "Circle";
        case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return "Square";
        case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: return "Triangle";
        default: break;
        }
    }
    switch (control) {
    case kLeft: return "D-Pad Left";
    case kRight: return "D-Pad Right";
    case kDown: return "D-Pad Down";
    case kUp: return "D-Pad Up";
    case kStart: return type == SDL_GAMEPAD_TYPE_XBOXONE ? "Menu" : type == SDL_GAMEPAD_TYPE_PS4 || type == SDL_GAMEPAD_TYPE_PS5 ? "Options" : nintendo ? "+" : "Start";
    case kL: return pad.clicks ? "L" : sony ? "L2" : nintendo ? "ZL" : "Left Trigger";
    case kR: return pad.clicks ? "R" : sony ? "R2" : nintendo ? "ZR" : "Right Trigger";
    case kZ: return pad.clicks ? "Z" : sony ? "R1" : nintendo ? "R" : "Right Bumper";
    case kStickLeft: case kStickRight: case kStickDown: case kStickUp: return pad.clicks ? "Control Stick" : "Left Stick";
    case kCLeft: case kCRight: case kCDown: case kCUp: return pad.clicks ? "C Stick" : "Right Stick";
    default: return "";
    }
}

// The device that the names in a port are for. *pad: the controller, 0 for the others.
static Device Named(int port, const Pad** pad)
{
    *pad = InPort(port);
    const Device device = sLast[port] == kController && !*pad ? kNobody : sLast[port];
    if (!*pad && device == kNobody && port == LowestFreePort()) for (const Pad& p : sPads) if (p.port == kNoPort) { *pad = &p; break; }    // the next who presses something
    if (device == kController || (device == kNobody && *pad)) return kController;
    *pad = 0;
    return device == kNobody && port == KeyboardPort() ? kKeyboard : device;
}

Style StyleOf(int port)
{
    const Pad* pad;
    const Device device = Named(port, &pad);
    return pad ? PadStyle(*pad) : device == kKeyboard ? kKeyStyle : kConsoleStyle;
}

static std::string NameAt(int port, Control control, Where where, Control back, bool us)
{
    const Pad* pad;
    const Device device = Named(port, &pad);
    if (pad) return PadName(*pad, control);
    if (device == kTouch) {
        static const char* const kNames[kButtons] = { "Left", "Right", "Down", "Up", "Z", "R", "L", "A", "B", "X", "Y", "START" };
        return control < kButtons ? kNames[control] : "";
    }
    if (port != KeyboardPort()) return "";
    const int key = KeyFor(control, where, back);
    if (key >= kMouse || us) return NameOf(key);
    // the name on the player's own keyboard: the key W is Z on a French one
    const char* name = SDL_GetKeyName(SDL_GetKeyFromScancode((SDL_Scancode)key, SDL_KMOD_NONE, false));
    return name && *name ? name : NameOf(key);
}
std::string Name(int port, Control control, bool us)
{
    const Place place = PlaceNow();
    return NameAt(port, control, place.now, place.back, us);
}
std::string NameIn(int port, Control control, Where where, bool us) { return NameAt(port, control, where, kB, us); }
std::string NameInPlay(int port, Control control, bool us)
{
    const Place place = PlaceNow();
    return NameAt(port, control, place.play, place.backInPlay, us);
}

// ---- Buttons on the screen ----

void SetTouchScreen(const touch::Screen& screen)
{
    sScreen = screen;
    sTouch.SetScreen(screen);
    sFingers.Set(0);
}
void ShowTouch(bool on)
{
    if (sTouchPort == kNoPort) return;
    if (on) sLast[sTouchPort] = kTouch;
    else if (sLast[sTouchPort] == kTouch) sLast[sTouchPort] = kNobody;
}
std::vector<touch::Shape> TouchShapes()
{
    if (sTouchPort == kNoPort || sLast[sTouchPort] != kTouch) return {};
    return sTouch.Shapes();
}
}
