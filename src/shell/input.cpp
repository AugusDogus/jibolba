#include "input.h"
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
const unsigned kAllControls = (1u << kControls) - 1;
struct Presses {
    unsigned down = 0;          // 1 << Control
    unsigned ignored = 0;       // down since before the end of a rest
    unsigned char left[kControls] = {};

    void Set(unsigned now)
    {
        for (int i = 0; i < kControls; i++) if ((now & ~down) >> i & 1) left[i] = kShortestPress;
        down = now;
        ignored &= now;
    }
    unsigned Read()
    {
        unsigned seen = down & ~ignored;
        for (int i = 0; i < kControls; i++) if (left[i]) { left[i]--; seen |= 1u << i; }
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

// ---- Keyboard and fingers ----

SDL_Scancode sKeys[kControls] = {
    SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_DOWN, SDL_SCANCODE_UP, SDL_SCANCODE_V, SDL_SCANCODE_E, SDL_SCANCODE_Q,
    SDL_SCANCODE_RETURN, SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_X, SDL_SCANCODE_C, SDL_SCANCODE_SPACE,
    SDL_SCANCODE_A, SDL_SCANCODE_D, SDL_SCANCODE_S, SDL_SCANCODE_W, SDL_SCANCODE_J, SDL_SCANCODE_L, SDL_SCANCODE_K, SDL_SCANCODE_I,
};
Presses sKeyboard, sFingers;
touch::Controller sTouch;
touch::Screen sScreen;
int sKeyboardPort = 0, sTouchPort = 0;
void (*sOnKey)(const char* key);
Control (*sOnEscape)();
unsigned sEscape;               // the button that Escape holds down
bool (*sIsStart)();
unsigned sKeyA;                 // the button that the key for A holds down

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
    if (plays && pad.port != kNoPort) sLast[pad.port] = kController;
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
    for (const auto& m : kModifiers) if (mod & m.bit && std::find(sKeys, sKeys + kControls, m.key) == sKeys + kControls) return true;
    return false;
}

void Played(int port, Device device)
{
    if (port == kNoPort) return;
    sLast[port] = device;
    sGone[port].lost = false;
}

// Ctrl and its like can be keys of the game too.
bool Catch(const SDL_KeyboardEvent& key)
{
    const bool alone = key.scancode >= SDL_SCANCODE_LCTRL && key.scancode <= SDL_SCANCODE_RGUI;
    if (!sOnKey || !key.down || key.repeat || key.scancode == SDL_SCANCODE_UNKNOWN || (!alone && IsShortcut(key.mod))) return false;
    auto function = sOnKey;
    sOnKey = 0;
    function(key.scancode == SDL_SCANCODE_ESCAPE ? "" : SDL_GetScancodeName(key.scancode));
    return true;
}

void OnKey(const SDL_KeyboardEvent& key)
{
    if (Catch(key)) return;
    if (key.scancode == SDL_SCANCODE_ESCAPE && sOnEscape && !key.repeat) {
        if (key.down) sEscape = 1u << sOnEscape();
        sKeyboard.Set(key.down ? sKeyboard.down | sEscape : sKeyboard.down & ~sEscape);
        return;
    }
    if (key.repeat || (key.down && IsShortcut(key.mod))) return;
    const int control = (int)(std::find(sKeys, sKeys + kControls, key.scancode) - sKeys);
    if (control == kControls || key.scancode == SDL_SCANCODE_UNKNOWN) return;
    unsigned pressed = 1u << control;
    if (control == kA) {
        if (key.down) sKeyA = 1u << (sIsStart && sIsStart() ? kStart : kA);
        pressed = sKeyA;
    }
    sKeyboard.Set(key.down ? sKeyboard.down | pressed : sKeyboard.down & ~pressed);
    if (key.down) Played(KeyboardPort(), kKeyboard);
}

void OnFinger(const SDL_TouchFingerEvent& finger, bool lifted)
{
    if (sTouchPort == kNoPort) return;
    if (lifted) sTouch.Lift((long long)finger.fingerID);
    else sTouch.Move((long long)finger.fingerID, finger.x * sScreen.width, finger.y * sScreen.height);
    sFingers.Set(sTouch.Buttons());
    if (!lifted) Played(sTouchPort, kTouch);
}

void LetGo()            // keys and fingers; SDL itself lets go of the controllers when the window loses them
{
    sKeyboard.Set(0);
    sTouch.LiftAll();
    sFingers.Set(0);
}

// ---- Reading ----

void Steer(int* toX, int* toY, float x, float y)        // of several sticks in a port the one that is farthest out counts
{
    const int newX = (int)std::lround(x * 100), newY = (int)std::lround(y * 100);
    if (newX * newX + newY * newY > *toX * *toX + *toY * *toY) { *toX = newX; *toY = newY; }
}

// Keys as a stick: all the way, and on the diagonals as far as a round stick goes.
void SteerByKeys(int* toX, int* toY, unsigned down, Control left)
{
    float x = (float)(down >> (left + 1) & 1) - (float)(down >> left & 1), y = (float)(down >> (left + 3) & 1) - (float)(down >> (left + 2) & 1);
    if (x != 0 && y != 0) { x *= 0.7071f; y *= 0.7071f; }
    Steer(toX, toY, x, y);
}

enum { kButtonMask = (1 << kButtons) - 1 };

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
    const unsigned keys = sKeyboard.Read(), fingers = sFingers.Read();
    if (sRests) return;
    if (const int port = KeyboardPort(); port != kNoPort) {
        Port& p = ports[port];
        press(port, keys);
        SteerByKeys(&p.stickX, &p.stickY, keys, kStickLeft);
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
    sFingers.Forget();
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

bool SetKey(Control control, const char* key)
{
    const SDL_Scancode code = SDL_GetScancodeFromName(key);
    if (code == SDL_SCANCODE_UNKNOWN) return false;
    sKeyboard.Set(0);
    std::replace(sKeys, sKeys + kControls, code, SDL_SCANCODE_UNKNOWN);
    sKeys[control] = code;
    return true;
}
void OnEscape(Control (*control)()) { sOnEscape = control; }
void OnKeyA(bool (*isStart)()) { sIsStart = isStart; }
void CatchKey(void (*function)(const char* key)) { sOnKey = function; }
std::string Key(Control control) { return SDL_GetScancodeName(sKeys[control]); }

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

std::string Name(int port, Control control)
{
    const Pad* pad;
    const Device device = Named(port, &pad);
    if (pad) return PadName(*pad, control);
    if (device == kTouch) {
        static const char* const kNames[kButtons] = { "Left", "Right", "Down", "Up", "Z", "R", "L", "A", "B", "X", "Y", "START" };
        return control < kButtons ? kNames[control] : "";
    }
    if (port != KeyboardPort()) return "";
    // the name on the player's own keyboard: the key W is Z on a French one
    const SDL_Keycode code = SDL_GetKeyFromScancode(sKeys[control], SDL_KMOD_NONE, false);
    const char* name = SDL_GetKeyName(code);
    return name && *name ? name : SDL_GetScancodeName(sKeys[control]);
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
