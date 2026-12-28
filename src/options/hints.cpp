#include "game/functions.h"
#include "game/avatar.h"
#include "game/dinky_hud.h"
#include "game/engine.h"
#include "game/files.h"
#include "game/gx.h"
#include "game/level.h"
#include "game/menu.h"
#include "game/texture.h"
#include "game/world.h"
#include "button_pictures.h"
#include "option_table.h"
#include "lost_message.h"
#include "port/hints.h"
#include "port/mouse_look.h"
#include "port/sdk.h"
#include "sdk/input_tape.h"
#include <ctype.h>
#include <math.h>
#include <string.h>

using namespace hints;

namespace {
Source sSource;

// The pictures of the console's buttons and sticks among the gadgets of the menus. A stick is four keys on a keyboard, up first; a controller has one as well.
struct Gadget {
    int image;
    Control control;
    bool isStick;
    int texture;            // the console's
};
Gadget sGadgets[] = { { kGadgetA, kA }, { kGadgetB, kB }, { kGadgetX, kX }, { kGadgetY, kY }, { kGadgetL, kL }, { kGadgetR, kR }, { kGadgetZ, kZ },
    { kGadgetStick, kUp, true }, { kGadgetControlStick, kStickUp, true } };
enum { kGadgets = sizeof(sGadgets) / sizeof(sGadgets[0]) };
const void* sDatabase;

// The textures that take their places: each gadget as a button of a menu and as one of the game, the mouse, and the keys of a page. picture 0: the console's is right.
struct Shown {
    int texture;
    const HostPicture* picture;
};
enum { kMouse = 2 * kGadgets, kFirstKey, kShown = kFirstKey + kKeysOfRows };
Shown sShown[kShown];
std::string sKeys[kKeysOfRows];

bool AreTwo() { return gWorld && (gLevels[gWorld->setup->level].flags & LEVEL_DINKY_GAME) && gGame->twoPlayers; }

// The sign that Jibolba has a hint, which has the console's X button in it. tiles 0: this program has not loaded it, or the disc has another one.
struct {
    int texture;
    const unsigned char* tiles;             // the console's picture
    std::string button;                     // whose picture is on it, "" for the console's
} sSign;

// The one the hints are for: in a game for two whoever has opened the menu, else the first player.
int Reader() { return AreTwo() && gGame->menuDevice > 0 ? gGame->menuDevice : 0; }

const HostPicture* PictureFor(const Gadget& g, Family family, int player, bool inPlay)
{
    if (family == kConsole || (g.isStick && family != kKeyboard)) return 0;
    if (!g.isStick) return PictureOf(family, sSource.name(player, g.control, inPlay));
    std::string names[4];
    for (int i = 0; i < 4; i++) names[i] = sSource.name(player, Control(g.control + i), inPlay);
    return PictureOfKeys(names);
}

// The gadget that an item shows, 0 for anything else.
const Gadget* GadgetOf(const MenuItem* item)
{
    if (!sDatabase || item->props.textures != sDatabase) return 0;
    for (const Gadget& g : sGadgets) if (g.image == (int)item->props.image) return &g;
    return 0;
}

const Shown& ShownFor(const Gadget* gadget, int use)
{
    if (use >= kKeyOfRow) return sShown[kFirstKey + use - kKeyOfRow];
    if (use == kLooksAround && sShown[kMouse].picture) return sShown[kMouse];
    return sShown[gadget - sGadgets + (use == kInMenu ? 0 : kGadgets)];
}

// As MenuItem::RebuildSprites finds the texture of an image that has one part. 0: there is none.
int TextureOf(DatabaseFile* pictures, int image)
{
    TextureSet* set = pictures ? (TextureSet*)dblFindSection(kChunkTextures, "1000", pictures, 0) : 0;
    if (!set && pictures) set = (TextureSet*)dblFindSection(kChunkTextures86, "1000", pictures, 0);
    if (!set || (set->partCount && image >= set->partCount)) return 0;
    const int index = set->partCount ? set->parts[image].texture : image;
    return index < (int)set->count ? TextureSet__GetTexture(set, index) : 0;
}

const unsigned char* SignTiles(int texture) { return (const unsigned char*)TexBind__GetImage(texture, 128, 64, GX_TF_RGBA8); }      // as PictureOfSign needs them

void ShowSign()
{
    if (!sSign.tiles || SignTiles(sSign.texture) != sSign.tiles) return;        // gone, until the next level loads it
    const Family family = sSource.family(0);
    const std::string name = family == kConsole ? "" : sSource.name(0, kX, true);
    const HostPicture* button = name.empty() ? 0 : PictureOf(family, name);
    sSign.button = button ? name : "";
    TexBind__SetPicture(sSign.texture, button ? PictureOfSign(button, sSign.tiles) : 0);
}

bool HasKeyboard() { return sSource.family && sSource.family(0) == kKeyboard; }

// "W, A, S and D", or "the Left Stick"
std::string Stick(Family family, Control up)
{
    if (family != kKeyboard) return "the " + sSource.name(0, up, true);
    std::string names;
    for (int i = 0; i < 4; i++) names += (i == 0 ? "" : i == 3 ? " and " : ", ") + sSource.name(0, Control(up + i), true);
    return names;
}

// Whom "Control Information" is for: its entries are the same for all controllers but the console's. Where the mouse turns the view does not change while that page is open.
enum ControlsReader { kHasConsoles, kHasController, kHasKeys, kHasKeysAndMouse };
ControlsReader sListedFor;

ControlsReader ReaderOfControls()
{
    if (!sSource.family || sSource.family(0) == kConsole) return kHasConsoles;
    return !HasKeyboard() ? kHasController : sSource.mouse() ? kHasKeysAndMouse : kHasKeys;
}

// In these two the stick aims, and so does the mouse.
bool AimsByStick() { return gWorld->setup->level == LEVEL_D_SKEE || gWorld->setup->level == LEVEL_D_FLEA; }

const char kLookHint[] = "Rotate the camera to look at the Dream Juju";       // Hints__Text says with what
const PauseMenu* sLesson;           // the menus that show it

// ---- While the player cannot act ----

// The game's own hint, if it names a button or the stick. What the game itself keeps on the screen for a press while the avatar stands still are no hints of its table:
// the lesson about looking around and the texts of the Dinky Temple, which open the box themselves, and message boxes.
struct GameHint {
    std::string text;           // "" if there is none
    bool isTimed;
    bool isNew;                 // not drawn yet
    bool isHidden;
    bool isOver;                // for the game's table, but the player has not seen all of it yet
    float missed;               // seconds
};
GameHint sHint;
float sOutOfControl;            // seconds

bool GameHasHint() { return gGame->hints.current || sHint.isOver; }

// A camera flight, a cutscene, a voice line that he stands and listens to, a script that holds him. His own animations take the controls away as well: that counts only if it
// is for longer, or the hint would flicker with each blow. In a pause the hint stays as it was.
bool IsHeld()
{
    const float kLonger = 0.5f;
    if (gTime.mode == Clock::kPaused) return false;
    if (gGame->cutscenePlayer->IsRunning()) return true;
    const CAvatar* player = gWorld->GetPlayer(0);
    // A hint can come together with the voice, one picture before he listens.
    if (player && (player->mode == AVATAR_MODE_INTERACT || sHint.isNew) && player->interactMode.state.active && player->interactMode.state.step == AVATAR_INTERACT_LISTEN) return true;
    return !CWorld__IsAnyPlayerControlled(gWorld) && (!gWorld->playerControl || gWorld->inputDisabled || sOutOfControl > kLonger);
}

bool NamesButton(const char* text) { return strpbrk(text, "^*+@{}[]") || strstr(text, "Control Stick"); }

void UpdateHeld()
{
    if (gTime.mode == Clock::kPaused) return;
    sOutOfControl = CWorld__IsAnyPlayerControlled(gWorld) ? 0 : sOutOfControl + gTime.dt;
    if (sHint.text.empty()) return;
    PauseMenu& hud = *gWorld->hud;
    const bool isHeld = IsHeld();
    sHint.isNew = false;
    if (isHeld) {
        // A cutscene closes the box too.
        if (!sHint.isHidden && (hud.hintBox.isOpen || gGame->cutscenePlayer->IsRunning())) {
            hud.CloseHintBox();
            sHint.isHidden = true;
        }
        if (sHint.isHidden && !sHint.isOver) sHint.missed += gTime.dt;
        return;
    }
    if (sHint.isHidden) {
        sHint.isHidden = false;
        PauseMenu__OpenHintBox(&hud, sHint.text.c_str());
    }
    if (!sHint.isOver) return;
    sHint.missed -= gTime.dt;
    if (sHint.missed > 0) return;
    hud.CloseHintBox();
    sHint = {};
}

// ---- The first steps ----

struct FirstSteps {
    enum { kNotYet, kWaits, kDone } state;      // kWaits: the player stands where he was when he got the controls for the first time
    Vec3f from;
    std::string text;                           // what the hint box shows of this, "" if nothing
};
FirstSteps sFirst;

// "" where the player's device has no names for these
std::string FirstStepsText()
{
    const Family family = sSource.family(0);
    if (sSource.name(0, kStickUp, true).empty()) return "";
    return "Use " + Stick(family, kStickUp) + " to walk and " + (Hints__HasMouse() ? "the mouse" : Stick(family, kLookUp)) + " to look";
}

// In the first level, until the player has walked for half a second. Shown past the game's own table of hints, whose hints go first: what that remembers is saved,
// and must not depend on the player's device.
void UpdateFirstSteps()
{
    if (sFirst.state == FirstSteps::kDone || !sSource.family || gWorld->setup->state != SETUP_LEVEL || gWorld->setup->level != LEVEL_ST1N1) return;
    PauseMenu& hud = *gWorld->hud;
    const CAvatar* player = gWorld->GetPlayer(0);
    const bool isShown = !sFirst.text.empty() && hud.hintBox.isOpen;        // then it follows the player's device in a pause too
    if (!player || (!isShown && (gTime.mode == Clock::kPaused || IsHeld() || !CWorld__IsAnyPlayerControlled(gWorld)))) return;
    if (sFirst.state == FirstSteps::kNotYet) {
        sFirst.state = FirstSteps::kWaits;
        sFirst.from = player->CActor::pos;
    }
    const float kFarEnough = 3.0f;
    const Vec3f way = player->CActor::pos - sFirst.from;
    const bool isDone = way.x * way.x + way.z * way.z > kFarEnough * kFarEnough;
    const bool isNameShown = hud.levelTitle.props.treeColor.a > 0;          // the level's name fades out in the same place, over the first five seconds
    if (GameHasHint()) sFirst.text.clear();
    else if (isShown && IsHeld()) hud.CloseHintBox();                       // comes again
    else if (isDone && !sFirst.text.empty()) hud.CloseHintBox();
    else if (const std::string text = FirstStepsText(); !isDone && !isNameShown && !text.empty() && (text != sFirst.text || !hud.hintBox.isOpen)) {
        sFirst.text = text;
        PauseMenu__OpenHintBox(&hud, text.c_str());
    }
    if (isDone) sFirst.state = FirstSteps::kDone;
}

// ---- Jibolba's hint ----

// The levels with a trigger that shows the sign and waits for the button; in the others he only speaks by himself.
bool JibolbaAnswers()
{
    switch (gWorld->setup->level) {
    case LEVEL_ST1D1: case LEVEL_ST1D2: case LEVEL_ST1D3: case LEVEL_ARENA: case LEVEL_PLNTRM1A: case LEVEL_PLNTRM1B: case LEVEL_ST2RAA: case LEVEL_ST2RAB:
    case LEVEL_ANMLTMPL: case LEVEL_ANMLPZZL: return true;
    default: return false;
    }
}

// The hint box says once which button the sign means. It is for a new player, so it comes again after the main menu, where another game can be chosen.
struct SignLine {
    static constexpr float kSeconds = 8, kEnough = 3;       // shown for so long, all in all; if the sign goes away after kEnough, that was it
    float left = kSeconds;
    bool isShown = false;
};
SignLine sSignLine;

// Past the game's own table of hints, as the first steps.
void UpdateSignLine()
{
    if (gWorld->setup->state != SETUP_LEVEL) { sSignLine = SignLine(); return; }
    PauseMenu& hud = *gWorld->hud;
    if (GameHasHint() || !hud.hintBox.isOpen) sSignLine.isShown = false;     // the game has its own hint, or has closed the box
    if (gTime.mode == Clock::kPaused) return;
    if (IsHeld()) {
        if (sSignLine.isShown) hud.CloseHintBox();
        return;
    }
    const bool isWanted = hud.helpIconShown && sSignLine.left > 0 && !sSign.button.empty();
    if (sSignLine.isShown && !isWanted) {
        hud.CloseHintBox();
        sSignLine.isShown = false;
        if (sSignLine.left < SignLine::kSeconds - SignLine::kEnough) sSignLine.left = 0;
    } else if (isWanted && !sSignLine.isShown && !GameHasHint() && !hud.hintBox.isOpen) {
        PauseMenu__OpenHintBox(&hud, "Press    @    for Jibolba's hint");
        sSignLine.isShown = true;
    }
    if (sSignLine.isShown) sSignLine.left -= gTime.dt;
}

// ---- A lost controller ----

std::string sMessage;           // both lines of the message

void DeleteMessage()
{
    lost_message::Delete();
    sMessage.clear();
}

unsigned LostPlayers() { return sSource.lost ? sSource.lost() & (AreTwo() ? 3 : 1) : 0; }

// The conditions under which PauseMenu::PollInput opens the menu on START, and no cutscene, which goes on without a player.
bool CanPause()
{
    if (!gWorld || !gWorld->hud || !gGame || gWorld->setup->state != SETUP_LEVEL || gWorld->setup->level == LEVEL_D_TMPL) return false;
    const PauseMenu& hud = *gWorld->hud;
    return !hud.messageOpen && !hud.pauseList.isOpen && !gDinkyModalShown && gTime.mode != Clock::kPaused && !Fade__IsActive(0) && !Fade__IsFadedOut(0)
        && !(gGame->cutscenePlayer->flags & (CUTSCENE_RUNNING | CUTSCENE_WAITS_FOR_SOUND));
}
}

namespace hints {
void Use(const Source& source) { sSource = source; }

void PressPause(PadState* pads)
{
    enum { kHeld = 4, kStartButton = 0x1000 };      // readings: the game looks at every second one or less often
    static unsigned done;                           // the players for whom START was pressed
    static int held, port;
    const unsigned lost = LostPlayers();
    done &= lost;
    if (!held && lost & ~done && CanPause()) {
        done = lost;
        held = kHeld;
        // Whoever presses START in a game for two has the menu, so not the one without a controller, if the other one has his.
        port = AreTwo() && lost == 1 ? 1 : 0;
        if (AreTwo() && pads[port].error) port ^= 1;
    }
    if (!held) return;
    held--;
    pads[port] = PadState();
    pads[port].button = kStartButton;
}

int PicturesShown()
{
    int count = 0;
    for (int i = 0; i < kGadgets; i++) count += sShown[kGadgets + i].picture != 0;
    return count;
}
const char* Message() { return sMessage.c_str(); }
const char* ButtonOnSign() { return sSign.button.c_str(); }
}

extern "C" {
void Hints__FindPictures(DatabaseFile* gadgets)
{
    sDatabase = gadgets;
    for (Gadget& g : sGadgets) g.texture = TextureOf(gadgets, g.image);
    if (!sSource.family && !options::PagesShown()) return;
    static char white[4 * 4 * 4] __attribute__((aligned(32)));
    for (Shown& s : sShown) {
        s.texture = TexBind__Alloc();
        TexBind__CreateFromPixels(s.texture, 4, 4, 4, white);
        TexBind__AddFlags(s.texture, kTexBind_Persistent);
    }
}

void Hints__FindSign(DatabaseFile* pictures)
{
    const int texture = TextureOf(pictures, kImageHelpIcon);
    sSign = { texture, SignTiles(texture), "" };
}

void Hints__BeforePicture()
{
    if (!sShown[0].texture) return;
    for (int row = 0; row < kKeysOfRows; row++) sShown[kFirstKey + row].picture = sKeys[row].empty() ? 0 : PictureOf(kKeyboard, sKeys[row]);
    if (sSource.family) {
        const int player = Reader();
        const Family family = sSource.family(player);
        for (int i = 0; i < 2 * kGadgets; i++) sShown[i].picture = PictureFor(sGadgets[i % kGadgets], family, player, i >= kGadgets);
        sShown[kMouse].picture = family == kKeyboard && sSource.mouse() ? PictureOf(kKeyboard, "Mouse") : 0;
        ShowSign();
    }
    for (const Shown& s : sShown) TexBind__SetPicture(s.texture, s.picture);
}

void Hints__SetKey(int row, const char* key) { if (row < kKeysOfRows) sKeys[row] = key; }

void Hints__ShowButton(MenuItem* item, Vec3f* corners)
{
    const Gadget* gadget = sShown[0].texture ? GadgetOf(item) : 0;
    if (!gadget) return;
    const Shown& shown = ShownFor(gadget, item->buttonUse);
    const int texture = shown.picture ? shown.texture : gadget->texture;        // changes when the player takes another device
    if (item->sprites.quads && item->sprites.count) EffectHandle__SetTexture(item->sprites.quads[0], texture);
    if (item->sprites.shadowQuads && item->sprites.shadowCount) EffectHandle__SetTexture(item->sprites.shadowQuads[0], texture);
    if (!shown.picture || !corners) return;
    const float width = (item->props.width ? item->props.width : item->props.imageWidth) * item->props.scale.x;     // as MenuItem::GetCorners
    const float height = (item->props.height ? item->props.height : item->props.imageHeight) * item->props.scale.y;
    if (!(width > 0) || !(height > 0)) return;
    // The images of L, R and Z are larger than the others, and "Control Information" makes them wide.
    const float size = fminf(sqrtf(width * height), 34.0f), partX = size / width, partY = size / height;
    const Vec3f from = corners[0], right = corners[1] - from, down = corners[3] - from;     // an item is a parallelogram
    const float left = 0.5f - partX * 0.5f, top = 0.5f - partY * 0.5f;
    corners[0] = from + right * left + down * top;
    corners[1] = corners[0] + right * partX;
    corners[2] = corners[1] + down * partY;
    corners[3] = corners[0] + down * partY;
}

const char* Hints__StartText()
{
    static std::string text;
    text = "Press START";
    if (!sSource.family || sSource.family(0) == kConsole) return text.c_str();
    std::string name = sSource.name(0, kStart, false);
    if (name.empty()) return text.c_str();
    if (name == "+") name = "Plus";
    for (char& c : name) c = (char)toupper((unsigned char)c);
    text = "Press " + name;
    return text.c_str();
}

const char* Hints__Text(const char* text)
{
    // Both turn the view, which a mouse does as well.
    static const struct { const char* words; Control stick; } kPhrases[] = { { "Use the Control Stick", kStickUp }, { "Rotate the camera", kLookUp } };
    static std::string changed;
    const Family family = sSource.family ? sSource.family(0) : kConsole;
    if (family == kConsole) return text;
    for (const auto& p : kPhrases) {
        const char* place = strstr(text, p.words);
        if (!place) continue;
        changed = std::string(text, place) + (Hints__HasMouse() ? "Move the mouse" : "Use " + Stick(family, p.stick)) + (place + strlen(p.words));
        return changed.c_str();
    }
    return text;
}

bool Hints__HasMouse() { return HasKeyboard() && sSource.mouse(); }

bool Hints__AreControlsOld() { return ReaderOfControls() != sListedFor; }

bool Hints__AddControls(MenuList* list, int walkId, int lookId, int powerId, int hintId)
{
    sListedFor = ReaderOfControls();
    if (!sSource.family || sSource.family(0) == kConsole) return false;
    const int before = list->entries.GetChildCount();
    if (JibolbaAnswers()) list->AddItem("Jibolba's Hint", hintId);
    if (!HasKeyboard()) return list->entries.GetChildCount() != before;
    if (!list->FindItem(walkId)) list->AddItem("Walk", walkId);
    MenuListEntry* power = list->FindItem(powerId);
    if (power && !strcmp(power->text.text.GetString(), "Juju")) power->text.SetText("Juju/Run");
    if (Hints__HasMouse() && !AimsByStick() && MouseLook__TurnsView(0)) list->AddItem("Look Around", lookId);
    return list->entries.GetChildCount() != before;
}

void Hints__ListControls(DinkyMenu* menu)
{
    // The gadgets in the order of the entries (gDinkyMenuPlaces); the others have no text.
    static const int kImages[13] = { 0, kGadgetControlStick, 0, 0, 0, kGadgetB, kGadgetY, kGadgetX, kGadgetA, kGadgetR, 0, kGadgetL, kGadgetZ };
    const float kRowHeight = 44, kIconSize = 34, kIconX = 200, kTextX = 232;
    if (!sSource.family || sSource.family(0) == kConsole) return;
    menu->controller->SetAlpha(0.0f);
    menu->controller->Draw();
    int count = 0, row = 0;
    for (const DinkyMenuEntry& e : menu->entries) count += e.item && e.text;
    for (int i = 0; i < 13; i++) {
        DinkyMenuEntry& e = menu->entries[i];
        if (!e.item || !e.text) continue;
        const float y = GetScreenHeightF() * 0.5f + kRowHeight * ((float)row++ - (float)(count - 1) * 0.5f);
        std::string line;
        for (const char* c = e.text; *c; c++) if (*c != '\n') line += *c; else if (!line.empty() && line.back() != '/') line += ' ';
        e.item->SetText(line.c_str());
        e.item->SetScale(1.0f, 1.0f);
        e.item->SetPivot(0.0f, 0.5f);
        e.item->SetJustify(0.0f);
        e.item->SetPos(kTextX, y);
        e.item->Draw();
        if (!kImages[i] || !e.icon) continue;
        e.icon->Init(gWorld->hud->textures, kImages[i], 0, 1, 1);
        e.icon->SetSize(kIconSize, kIconSize);
        e.icon->SetPivot(0.5f, 0.5f);
        e.icon->SetPos(kIconX, y);
        e.icon->SetLayer(0x3000);
        e.icon->buttonUse = i == 1 && AimsByStick() ? kLooksAround : kInPlay;
        e.icon->Draw();
    }
}

// Only shown, past the game's own table of hints: what that remembers is saved, and must not depend on the player's device.
void Hints__BeginLookLesson()
{
    if (!sSource.family || sSource.family(0) == kConsole || gGame->hints.current) return;
    sHint = {};
    PauseMenu__OpenHintBox(gWorld->hud, kLookHint);
    sLesson = gWorld->hud;
}
void Hints__EndLookLesson()
{
    if (sLesson && sLesson == gWorld->hud && !gGame->hints.current) gWorld->hud->CloseHintBox();
    sLesson = 0;
}

const char* Hints__WithoutSigns(const char* text)
{
    static std::string changed;
    if (!PicturesShown()) return text;
    changed = text;
    for (char& c : changed) if (strchr("^*+@{}[]", c)) c = ' ';
    return changed.c_str();
}

void Hints__OnOpened(const char* text, float seconds)
{
    sHint = {};
    if (!sSource.family || !NamesButton(text)) return;
    sHint.text = text;
    sHint.isTimed = seconds > 0;
    sHint.isNew = true;
}
void Hints__OnClosed(int isTimeUp)
{
    if (isTimeUp && sHint.isTimed && sHint.missed > 0) sHint.isOver = true;
    else sHint = {};
}

void Hints__UpdateMessage()
{
    UpdateHeld();
    UpdateFirstSteps();
    UpdateSignLine();
    const unsigned lost = LostPlayers();
    if (!lost) { DeleteMessage(); return; }
    const int player = lost & 1 ? 0 : 1;
    std::string title = "Controller disconnected";
    if (AreTwo()) title = lost == 3 ? "Both controllers disconnected" : player ? "Controller of player 2 disconnected" : "Controller of player 1 disconnected";
    const std::string text = sSource.keyboard(player) ? "Connect it again, or play on with the keyboard" : "Connect it again, or press a button on another one";
    if (sMessage == title + "\n" + text) return;
    sMessage = title + "\n" + text;
    lost_message::Show(title.c_str(), text.c_str());
}

void Hints__DeleteMessage()
{
    DeleteMessage();
    sFirst = {};
    sHint = {};
}
}
