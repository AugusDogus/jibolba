// The settings: the table, their values, and the parts of the port that carry them out.
#include "option_table.h"
#include <stdlib.h>
#include <string.h>

namespace options {
namespace {
const Choice kMenus[] = { { "ring", "Ring" }, { "list", "List" }, {} };
const Choice kOnOff[] = { { "on" }, { "off" }, {} };
const Choice kShapes[] = { { "4:3", "4:3" }, { "16:10", "16:10" }, { "16:9", "16:9" }, { "21:9", "21:9" }, {} };
const Choice kResolutions[] = { { "1", "Original" }, { "2", "2x" }, { "3", "3x" }, { "4", "4x" }, { "6", "6x" }, { "8", "8x" }, { "window", "Best Fit" }, {} };
const Choice kRates[] = { { "30", "30" }, { "60", "60" }, {} };
const Choice kEdges[] = { { "4" }, { "1" }, {} };
const Choice kFilters[] = { { "0", "Off" }, { "2", "2x" }, { "4", "4x" }, { "8", "8x" }, { "16", "16x" }, {} };
const Choice kStyles[] = { { "original", "Original" }, { "enhanced", "Enhanced" }, { "own", "My Own" }, {} };
const Choice kLightings[] = { { "pixel" }, { "original" }, {} };
const Choice kColours[] = { { "off", "Original" }, { "natural", "Natural" }, { "vivid", "Vivid" }, { "warm", "Warm" }, {} };
const Choice kPlayers[] = { { "1", "Player 1" }, { "2", "Player 2" }, { "3", "Player 3" }, { "4", "Player 4" }, {} };

const char kKeyHelp[] = "Select, then press a key or a mouse button";

// The keys and values are those of the older app, so that its settings files go on to work.
const Option kOptions[] = {
    { kPicturePage, kSwitch, "fullscreen", "Full Screen", "Jungle from edge to edge", "off", kOnOff },
    { kPicturePage, kChoice, "aspect", "Picture Shape", "Wide shows more to the left and right", "4:3", kShapes },
    { kPicturePage, kChoice, "resolution", "Resolution", "More dots, clearer picture", "window", kResolutions },
    { kPicturePage, kChoice, "framerate", "Frame Rate", "60 is smoother, 30 is the original", "60", kRates },
    { kPicturePage, kSwitch, "msaa", "Smooth Edges", "No more jaggies", "4", kEdges },
    { kPicturePage, kChoice, "anisotropy", "Sharp Ground", "Keeps the ground crisp far away", "16", kFilters },
    { kPicturePage, kChoice, "main_menu", "Main Menu", "How the first menu looks", "ring", kMenus },
    { kPicturePage, kSwitch, "show_fps", "Show Frame Rate", "Counts the pictures in a corner", "off", kOnOff },

    { kLookPage, kChoice, "style", "Style", "Original looks like it did in 2004", "enhanced", kStyles },
    { kLookPage, kSwitch, "lighting", "Fine Lighting", "Smoother light on everybody", "pixel", kLightings },
    { kLookPage, kSwitch, "specular", "Highlights", "Makes shiny things shine", "off", kOnOff, "lighting" },
    { kLookPage, kBar, "occlusion", "Deep Shadows", "Darker nooks and crannies", "0.6" },
    { kLookPage, kBar, "bloom", "Glow", "More magic around bright things", "0.4" },
    { kLookPage, kChoice, "colour", "Colors", "Pick a mood", "natural:0.6", kColours },
    { kLookPage, kBar, "sharpening", "Sharpness", "Crisper lines", "0.3" },
    { kLookPage, kSwitch, "remaster", "Remaster", "New scenery, textures and light", "off", kOnOff },

    { kControlsPage, kBar, "rumble", "Rumble Power", "How hard the controller shakes", "0.5" },
    { kControlsPage, kChoice, "keyboard", "Keyboard", "Who gets the keyboard?", "1", kPlayers },
    { kControlsPage, kBar, "mouse_speed", "Mouse Speed", "How far the mouse turns the view", "0.5" },
    { kControlsPage, kSwitch, "mouse_invert", "Invert Mouse", "Push the mouse away to look down", "off", kOnOff },
    { kControlsPage, kLink, "button_keys", "Action Keys", "Keys for jumping, fighting and more", "", 0, 0, kButtonKeysPage },
    { kControlsPage, kLink, "stick_keys", "Walking Keys", "Keys for getting around", "", 0, 0, kStickKeysPage },
    { kControlsPage, kLink, "view_keys", "Camera Keys", "For looking around without a mouse", "", 0, 0, kViewKeysPage },

    // What the actions do is what "Controls" of the pause menu says. The names of the keys are those of SDL, and of key_names.h for the mouse.
    { kButtonKeysPage, kKey, "key_jump", "Jump", kKeyHelp, "Space" },
    { kButtonKeysPage, kKey, "key_attack", "Attack", kKeyHelp, "Mouse Left" },
    { kButtonKeysPage, kKey, "key_throw", "Throw/Special", kKeyHelp, "Mouse Right" },
    { kButtonKeysPage, kKey, "key_use", "Use", kKeyHelp, "E" },
    { kButtonKeysPage, kKey, "key_power", "Juju/Run", kKeyHelp, "Left Shift" },
    { kButtonKeysPage, kKey, "key_weapon", "Change Weapon", kKeyHelp, "Q" },
    { kButtonKeysPage, kKey, "key_ready", "Ready Jibolba", kKeyHelp, "F" },
    { kButtonKeysPage, kKey, "key_pause", "Pause", kKeyHelp, "P" },

    { kStickKeysPage, kKey, "key_forward", "Forward", kKeyHelp, "W" },
    { kStickKeysPage, kKey, "key_back", "Back", kKeyHelp, "S" },
    { kStickKeysPage, kKey, "key_left", "Left", kKeyHelp, "A" },
    { kStickKeysPage, kKey, "key_right", "Right", kKeyHelp, "D" },
    { kStickKeysPage, kKey, "key_careful", "Careful", kKeyHelp, "Left Ctrl" },

    { kViewKeysPage, kKey, "key_view_up", "Camera Up", kKeyHelp, "I" },
    { kViewKeysPage, kKey, "key_view_down", "Camera Down", kKeyHelp, "K" },
    { kViewKeysPage, kKey, "key_view_left", "Camera Left", kKeyHelp, "J" },
    { kViewKeysPage, kKey, "key_view_right", "Camera Right", kKeyHelp, "L" },

    { kGamePage, kSwitch, "movies", "Movies", "Off skips every movie", "on", kOnOff },
    { kGamePage, kAction, "import_save", "Import a Saved Game", "Adds a game from a .gci file", "", 0, 0, kMenuPage, "Only from the main menu" },
    { kGamePage, kAction, "save_folder", "Show Saved Games", "Opens the folder that they are in", "" },
    { kQuitPage, kAction, "quit", "Yes", "What you have not saved is lost", "" },
};
enum { kCount = sizeof(kOptions) / sizeof(kOptions[0]) };

// What the style "original" sets, keys and values. "Enhanced" is the default of each of them, "My Own" any other mixture.
const Choice kOriginal[] = { { "resolution", "1" }, { "anisotropy", "0" }, { "lighting", "original" }, { "specular", "off" }, { "occlusion", "off" }, { "bloom", "off" },
    { "colour", "off" }, { "sharpening", "off" }, { "remaster", "off" }, {} };

struct State {
    std::string value, kept, initial, own;      // own: what it was in the last mixture that was "My Own"
    void (*apply)(const char*);
    When when;
    bool loaded;
};
void (*sKeep)(const char*, const char*);
void (*sListen)(bool);
int sListensFor = -1;
bool sPagesShown, sHasOwn;
Note sNote;
bool sNoteIsNew, sSaying;

State* States()
{
    static State* states;
    if (!states) {
        states = new State[kCount]();
        for (int i = 0; i < kCount; i++) states[i].value = states[i].kept = states[i].initial = kOptions[i].initial;
    }
    return states;
}

bool IsKey(int i, const char* key) { return !strcmp(kOptions[i].key, key); }
int Find(const char* key)
{
    for (int i = 0; i < kCount; i++) if (IsKey(i, key)) return i;
    return -1;
}

// ---- Values ----

bool IsNumber(const char* text, double from, double to)
{
    char* end;
    double v = strtod(text, &end);
    return end != text && !*end && v >= from && v <= to;
}

// The value of "colour" is a choice with its strength, "natural:0.6". The menu leaves the strength as it is.
bool HasStrength(int i) { return IsKey(i, "colour"); }
std::string WithStrength(int i, const char* name)
{
    if (!strcmp(name, "off")) return name;
    for (const std::string* v : { &States()[i].value, &States()[i].kept, &States()[i].initial })
        if (v->find(':') != std::string::npos) return name + v->substr(v->find(':'));
    return std::string(name) + ":0.6";
}

// -1 for a value that the settings file may have but the menu does not offer
int ChoiceIndex(int i, const std::string& value)
{
    std::string name = HasStrength(i) ? value.substr(0, value.find(':')) : value;
    for (int k = 0; kOptions[i].choices[k].value; k++) if (name == kOptions[i].choices[k].value) return k;
    return -1;
}
int ChoiceCount(int i)
{
    int n = 0;
    while (kOptions[i].choices[n].value) n++;
    return n;
}

// These keys always move through the menus or belong to the program, so that nobody can lock himself out.
bool IsReserved(const std::string& key)
{
    for (const char* name : { "Up", "Down", "Left", "Right", "Escape", "F9", "F11" }) if (key == name) return true;
    return false;
}

bool IsAllowed(int i, const std::string& value)
{
    size_t colon = value.find(':');
    switch (kOptions[i].kind) {
    case kSwitch: return ChoiceIndex(i, value) >= 0;
    case kBar: return value == "off" || IsNumber(value.c_str(), 0.01, 1);
    case kChoice:
        if (HasStrength(i)) return value == "off" || (ChoiceIndex(i, value) > 0 && colon != std::string::npos && IsNumber(value.c_str() + colon + 1, 0.01, 1));
        if (IsKey(i, "aspect")) return colon != std::string::npos && IsNumber(value.substr(0, colon).c_str(), 1, 100) && IsNumber(value.c_str() + colon + 1, 1, 100);
        if (IsKey(i, "resolution") && IsNumber(value.c_str(), 1, 8)) return true;
        return ChoiceIndex(i, value) >= 0;
    case kKey: return !value.empty() && !IsReserved(value);
    case kLink: case kAction: break;
    }
    return false;
}

bool HasValue(int i) { return kOptions[i].kind != kLink && kOptions[i].kind != kAction && !IsKey(i, "style"); }

void Change(int i, const std::string& value)
{
    State& s = States()[i];
    if (s.value == value) return;
    s.value = value;
    if (s.apply) s.apply(s.value.c_str());
}

void KeepOne(int i)
{
    State& s = States()[i];
    if (s.kept == s.value) return;
    s.kept = s.value;
    if (sKeep) sKeep(kOptions[i].key, s.value.c_str());
}

// ---- The style: several settings at once ----

enum StyleIndex { kStyleOriginal, kStyleEnhanced, kStyleOwn };
bool IsStyle(int i) { return IsKey(i, "style"); }

// Calls f(i, value of the original) for each setting that belongs to the style here.
template <class F> void ForStyle(F f)
{
    for (const Choice* c = kOriginal; c->value; c++) {
        int i = Find(c->value);
        if (States()[i].apply && States()[i].when == kAtOnce) f(i, c->label);
    }
}

int StyleNow()
{
    bool original = true, enhanced = true;
    ForStyle([&](int i, const char* value) {
        original &= States()[i].value == value;
        enhanced &= States()[i].value == States()[i].initial;
    });
    return original ? kStyleOriginal : enhanced ? kStyleEnhanced : kStyleOwn;
}

void ChangeStyle(int style)
{
    if (StyleNow() == kStyleOwn) {
        ForStyle([](int i, const char*) { States()[i].own = States()[i].value; });
        sHasOwn = true;
    }
    ForStyle([&](int i, const char* value) { Change(i, style == kStyleOriginal ? value : style == kStyleEnhanced ? States()[i].initial : States()[i].own); });
}

// ---- Moving through the values ----

int Index(int i)
{
    if (IsStyle(i)) return StyleNow();
    return kOptions[i].kind == kBar ? BarSteps(i) : ChoiceIndex(i, States()[i].value);
}

// The place of the value `by` places further, -1: there is none.
int Target(int i, int by, bool around)
{
    if (kOptions[i].kind != kBar && !kOptions[i].choices) return -1;
    int count = kOptions[i].kind == kBar ? 11 : IsStyle(i) && !sHasOwn && StyleNow() != kStyleOwn ? int(kStyleOwn) : ChoiceCount(i);
    int from = Index(i), to = from + by;
    if (from < 0) to = by > 0 ? 0 : count - 1;
    if (around) to = (to + count) % count;
    return to < count ? to : -1;
}

bool Move(int i, int by, bool around)
{
    int to = Target(i, by, around);
    if (to < 0) return false;
    if (IsStyle(i)) ChangeStyle(to);
    else if (kOptions[i].kind == kBar) Change(i, !to ? "off" : to == 10 ? "1.0" : "0." + std::to_string(to));
    else Change(i, HasStrength(i) ? WithStrength(i, kOptions[i].choices[to].value) : kOptions[i].choices[to].value);
    return true;
}
}

// ---- For the parts of the port ----

void Provide(const char* key, void (*apply)(const char* value), When when)
{
    int i = Find(key);
    if (i < 0 || IsStyle(i)) return;        // the style only changes other settings
    State& s = States()[i];
    s.apply = apply;
    s.when = when;
    if (apply && HasValue(i)) apply(s.value.c_str());
}

const char* Get(const char* key)
{
    int i = Find(key);
    if (i < 0) return "";
    return IsStyle(i) ? kStyles[StyleNow()].value : States()[i].value.c_str();
}

bool Load(const char* key, const char* value)
{
    int i = Find(key);
    if (i < 0 || !HasValue(i) || !IsAllowed(i, value)) return false;
    Change(i, value);
    States()[i].kept = value;
    States()[i].loaded = true;
    return true;
}

bool SetDefault(const char* key, const char* value)
{
    int i = Find(key);
    if (i < 0 || !HasValue(i) || !IsAllowed(i, value)) return false;
    State& s = States()[i];
    s.initial = value;
    if (!s.loaded) {
        Change(i, value);
        s.kept = value;
    }
    return true;
}

bool Set(const char* key, const char* value)
{
    int i = Find(key);
    if (i >= 0 && IsStyle(i)) {
        int style = ChoiceIndex(i, value);
        if (style < 0 || (style == kStyleOwn && !sHasOwn)) return false;
        ChangeStyle(style);
        ForStyle([](int k, const char*) { KeepOne(k); });
        return true;
    }
    if (i < 0 || !IsAllowed(i, value)) return false;
    Change(i, value);
    KeepOne(i);
    return true;
}

void Step(const char* key, int by)
{
    int i = Find(key);
    if (i < 0 || !Move(i, by, true)) return;
    if (IsStyle(i)) ForStyle([](int k, const char*) { KeepOne(k); });
    else KeepOne(i);
}

void ProvideKeys(void (*listen)(bool on)) { sListen = listen; }

void Key(const char* name)
{
    const int i = sListensFor;
    sListensFor = -1;
    if (i < 0 || !IsAllowed(i, name)) return;
    const std::string old = States()[i].value;
    for (int k = 0; k < kCount; k++) if (k != i && kOptions[k].kind == kKey && States()[k].value == name) Change(k, old);
    Change(i, name);
}

void OnKeep(void (*keep)(const char* key, const char* value)) { sKeep = keep; }
void ShowPages() { sPagesShown = true; }

void Say(const std::string& title, const std::string& text)
{
    sNote = { title, text };
    sNoteIsNew = true;
    sSaying = !text.empty();
}
bool IsSaying() { return sSaying; }

// ---- For the menu ----

// As players call them
static const char* KeyLabel(const std::string& key)
{
    static const Choice kLabels[] = { { "Mouse Left", "Left Click" }, { "Mouse Right", "Right Click" }, { "Mouse Middle", "Middle Click" }, { "Return", "Enter" } };
    for (const Choice& c : kLabels) if (key == c.value) return c.label;
    return key.c_str();
}

int Count() { return kCount; }
const Option& At(int i) { return kOptions[i]; }
bool PagesShown() { return sPagesShown; }

bool IsProvided(int i)
{
    if (kOptions[i].kind == kLink) return sListen && HasSettings(kOptions[i].to);
    if (!IsStyle(i)) return States()[i].apply;
    bool any = false;
    ForStyle([&](int, const char*) { any = true; });
    return any;
}

bool IsUsable(int i) { return IsProvided(i) && (!kOptions[i].needs || IsOn(Find(kOptions[i].needs))); }
bool ShowsAtNextStart(int i) { return States()[i].when == kAtNextStart; }

bool HasSettings(Page page)
{
    for (int i = 0; i < kCount; i++) if (kOptions[i].page == page && IsProvided(i)) return true;
    return false;
}

const char* ValueLabel(int i)
{
    if (kOptions[i].kind == kKey) return i == sListensFor ? "Press a Key" : KeyLabel(States()[i].value);
    int k = Index(i);
    return k < 0 ? States()[i].value.c_str() : kOptions[i].choices[k].label;
}

bool IsOn(int i) { return ChoiceIndex(i, States()[i].value) == 0; }

int BarSteps(int i)
{
    const std::string& value = States()[i].value;
    if (value == "off") return 0;
    int steps = int(strtod(value.c_str(), 0) * 10 + 0.5);
    return steps < 1 ? 1 : steps;
}

bool CanMove(int i, int by) { return Target(i, by, false) >= 0; }
bool Try(int i, int by, bool around) { return Move(i, by, around); }

void ListenForKey(int i)
{
    if (kOptions[i].kind != kKey || !sListen) return;
    sListensFor = i;
    sListen(true);
}

void StopListening()
{
    if (sListensFor < 0) return;
    sListensFor = -1;
    sListen(false);
}

int ListensFor() { return sListensFor; }

void TryDefaults(Page page)
{
    for (int i = 0; i < kCount; i++) if (kOptions[i].page == page && HasValue(i) && IsProvided(i)) Change(i, States()[i].initial);
}

void Keep()
{
    for (int i = 0; i < kCount; i++) if (HasValue(i)) KeepOne(i);
}

void Forget()
{
    for (int i = 0; i < kCount; i++) if (HasValue(i)) Change(i, States()[i].kept);
}

const Note& LastNote() { return sNote; }
bool TakeNote()
{
    const bool isNew = sNoteIsNew;
    sNoteIsNew = false;
    return isNew;
}
void DropNote() { sNoteIsNew = sSaying = false; }

void Act(int i)
{
    if (kOptions[i].kind == kAction && States()[i].apply) States()[i].apply("");
}
}
