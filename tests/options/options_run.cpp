// Plays a script of button presses through the Options menu, draws without a window, and compares the settings with what the script expects.
//   options_run IMAGE SCRIPT OUT [--size WIDTH HEIGHT] [--cache FOLDER] [--only KEY,KEY,...] [--card FILE] [--set KEY=VALUE]
// This program has the words of the player's and provides every setting, or those behind --only: it notes what it is told to carry out and to keep. OUT must exist and gets NAME.ppm for
// each picture and tape.t2rec, the buttons as a tape. Exit code 0: everything was as expected.
//
// The script has a command in each line, # begins a comment:
//   wait N            so many retraces
//   press BUTTON [N]  A B X Y START UP DOWN LEFT RIGHT, so many times
//   walk N            the control stick is held up for so many retraces
//   mouse ON          the mouse moves to the right, and that turns the view of the level by as much, or not at all: on, off
//   info ON           "Controls" of the pause menu is open, and an entry has the picture of the mouse as what turns the view: on, off
//   in_menu NAME KEY  this button of the console is this key in the menu that is open, _ for a space
//   in_play NAME KEY  the same for the pictures that say what it does when the player goes on
//   point LABEL       the pointer of the mouse goes to the text that reads so and is on the screen, _ for a space; point X Y: to this place on a screen of 640 x 480
//   click LABEL       the same, with a click there; click X Y; click alone: without a move, where the pointer rests
//   shape N           the picture is N times as wide as it is high
//   hold ON           the button stays down after the click: on, off
//   selected LABEL    this entry is selected in the menu that is open
//   hover LABEL       also checks that the pointer is inside its visible bar, behind the text
//   character N       the first player of a Dinky Game has this one, by its row in gDinkyCharacters
//   ingredients N     so many of each of the three for the potions
//   warp              the menu of a shrine
//   text ON TEXT      whether this text can be read somewhere in the menus: on, off
//   logo HOW          the logo of the title screen and the list is the console's, or the one with more dots, all of it: plain, sharp
//   logo_made         waits until that one is made
//   to LABEL          moves down to the entry with this label, _ for a space
//   level NAME        goes to this level
//   shot NAME         writes the next picture, with a cross where the pointer is, if there was one
//   key NAME          this key of the keyboard is pressed, _ for a space; - for Escape.
//   listens ON        whether the menu waits for a key: on, off
//   page NAME         this page is open: menu picture look controls game quit button_keys stick_keys, note (what an action says), sound (the game's own screen), pause (the pause menu), none
//   inside N          for so many retraces the border of the open page never leaves the screen; its movement begins again after 360
//   is KEY VALUE      the setting has this value, _ for a space, and it was carried out
//   kept KEY VALUE    this value was the last one to be kept; - for none
//   set KEY VALUE     as if a key of the keyboard changed the setting, _ for a space
//   device NAME       the player holds this from now on: keyboard (with a mouse, and the keys that are set), xbox, playstation, nintendo, console
//   lost PORTS        the controllers of these players are pulled out, as bits
//   pictures N        so many pictures of the console's buttons are replaced
//   hint N [SECONDS]  the game shows this one of its hints (level/hint_table.cpp), 0 takes it away
//   held HOW          the player cannot act: flight (as while a camera flies), voice (he stands and listens to a line), scene (a cutscene of the first day), lesson (he
//                     is asked to look around), off (the end of a flight or a lesson; the others end by themselves)
//   help ON           the sign that Jibolba has a hint is on the screen: on, off
//   sign NAME         this button is on that sign, _ for a space; - for the console's own
//   reads TEXT        the hint box is open and reads so, _ for a space; - for closed
//   message TEXT      the first line of the message about a lost controller, _ for a space; - for none
//   done NAME         this action was chosen, since the last such line; nothing
//   say TITLE TEXT    an action says this, _ for a space; without a TEXT it takes that away again
//   says ON           whether it is still there, or the player has gone back: on, off
#include "game/functions.h"
#include "game/avatar.h"
#include "game/engine.h"
#include "game/game_mgr.h"
#include "game/level.h"
#include "game/main_menu.h"
#include "game/sound.h"
#include "game/world.h"
#include "options/hints.h"
#include "options/option_table.h"
#include "port/hints.h"
#include "port/host_words.h"
#include "port/main_menu_logo.h"
#include "port/main_menu_ring.h"
#include "port/main_menu_wheel.h"
#include "port/menu_pointer.h"
#include "port/mouse_look.h"
#include "port/options.h"
#include "probe/unit_order.h"
#include "sdk/card.h"
#include "sdk/dvd.h"
#include "sdk/gx_main.h"
#include "sdk/os_thread.h"
#include "sdk/pad.h"
#include "sdk/vi.h"
#include "shell/game_hints.h"
#include "shell/input.h"
#include <algorithm>
#include <fstream>
#include <map>
#include <math.h>
#include <sstream>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <unistd.h>
#include <vector>

extern "C" int Game__Main(int argc, char** argv);
extern "C" const char* kHintTexts[];
extern "C" MemoryCardMenu* gMemoryCardMenus;

namespace {
struct Command { int line; std::string name, a, b; };
std::vector<Command> sScript;
size_t sNext;
std::string sOut, sShot;
int sWait, sWalks, sPresses, sPhase, sButton, sPictures, sWrong, sChecks;
bool sIsDown;
int sMoves;                 // of the mouse, that are still to come, and one more
float sHeading;             // of the view before them
const float kTurn = 4;      // degrees for each
InputTape sTape;
std::map<std::string, std::string> sApplied, sKept;
bool sListens, sWatches;
float sOutside;
hints::Family sFamily;
unsigned sLost;

[[noreturn]] void Fail(const std::string& why) { fprintf(stderr, "options_run: %s\n", why.c_str()); _exit(2); }

std::string WithSpaces(std::string word)
{
    std::replace(word.begin(), word.end(), '_', ' ');
    return word;
}

const std::map<std::string, int> kButtons = { { "LEFT", 1 }, { "RIGHT", 2 }, { "DOWN", 4 }, { "UP", 8 }, { "A", 0x100 }, { "B", 0x200 }, { "X", 0x400 }, { "Y", 0x800 }, { "START", 0x1000 } };
const std::map<std::string, int> kPageNames = { { "menu", options::kMenuPage }, { "picture", options::kPicturePage }, { "look", options::kLookPage }, { "controls", options::kControlsPage },
    { "game", options::kGamePage }, { "quit", options::kQuitPage }, { "button_keys", options::kButtonKeysPage }, { "stick_keys", options::kStickKeysPage }, { "view_keys", options::kViewKeysPage }, { "note", options::kNotePage } };

const std::map<std::string, hints::Family> kFamilies = { { "keyboard", hints::kKeyboard }, { "xbox", hints::kXbox }, { "playstation", hints::kPlayStation }, { "nintendo", hints::kNintendo },
    { "console", hints::kConsole } };

const std::map<std::string, hints::Control> kHintNames = { { "A", hints::kA }, { "B", hints::kB }, { "X", hints::kX }, { "Y", hints::kY } };

// The keyboard is the real one (shell/input.h), with the keys that the pages have set.
std::string ButtonName(int player, hints::Control control, bool inPlay)
{
    if (sFamily == hints::kKeyboard) return GameHints__Name(player, control, inPlay);
    static const char* const kNames[][hints::kControls] = { {}, {},
        { "A", "X", "B", "Y", "Left Trigger", "Right Trigger", "Right Bumper", "Menu", "", "", "", "", "Left Stick" }, { "Cross", "Square", "Circle", "Triangle", "L2", "R2", "R1", "Options", "", "", "", "", "Left Stick" },
        { "B", "Y", "A", "X", "ZL", "ZR", "R", "+", "", "", "", "", "Left Stick" } };
    const char* name = kNames[sFamily][control];
    return name ? name : control >= hints::kLookUp ? "Right Stick" : "";
}

void ReadScript(const char* path)
{
    std::ifstream in(path);
    if (!in) Fail(std::string("there is no script ") + path);
    std::string text;
    for (int line = 1; std::getline(in, text); line++) {
        std::istringstream words(text.substr(0, text.find('#')));
        Command c = { line };
        if (words >> c.name) { words >> c.a >> c.b; sScript.push_back(c); }
    }
}

void Check(const Command& c, const std::string& found)
{
    sChecks++;
    const std::string& expected = c.b.empty() || c.name == "text" ? c.a : c.b;
    if (WithSpaces(found) == WithSpaces(expected)) return;
    printf("wrong: line %d, retrace %lld: %s %s %s, but it is \"%s\"\n", c.line, gRetraces, c.name.c_str(), c.a.c_str(), c.b.c_str(), found.c_str());
    sWrong++;
}

std::string ShownPage()
{
    if (!gWorld || !gWorld->hud) return "none";
    std::string found;
    auto add = [&](const std::string& name) { found += (found.empty() ? "" : "+") + name; };
    for (const auto& page : kPageNames) if (options::OpenPage() == page.second) add(page.first);
    if (gWorld->hud->audioOptions.IsOpen()) add("sound");
    if (gWorld->hud->pauseList.IsOpen()) add("pause");
    return found.empty() ? "none" : found;
}

MenuList* OpenList()
{
    if (MenuList* list = options::OpenList()) return list;
    for (MemoryCardMenu* menu = gMemoryCardMenus; menu; menu = menu->nextMenu) {
        if (menu->confirmList.IsOpen()) return &menu->confirmList;
        if (menu->games.IsOpen()) return &menu->games.games;
        if (menu->errorList.IsOpen()) return &menu->errorList;
    }
    if (!gWorld || !gWorld->hud) return nullptr;
    PauseMenu& hud = *gWorld->hud;
    if (hud.audioOptions.IsOpen()) return &hud.audioOptions.list;
    if (hud.optionsList.IsOpen()) return &hud.optionsList;
    if (hud.pauseList.IsOpen()) return &hud.pauseList;
    return nullptr;
}

bool OverHighlight()
{
    MenuList* list = OpenList();
    if (!list || !list->selected) return false;
    MenuItem& bar = list->highlight;
    float x, y;
    return bar.sprites.count && bar.GetAccumulatedLayer() < list->selected->text.GetAccumulatedLayer() && MenuPointer__Find(&bar, &x, &y)
        && x >= 0 && x < bar.GetWidth() && y >= 0 && y < bar.GetHeight();
}

std::string Selected()
{
    if (MenuList* list = OpenList()) return list->selected ? list->selected->text.text.GetString() : "";
    if (!gWorld || !gWorld->hud) return "";
    if (gWorld->mainMenu && gWorld->mainMenu->IsVisible() && gWorld->mainMenu->list.GetSelected()) return gWorld->mainMenu->list.GetSelected()->label.text.GetString();
    return "";
}

// Of the view, in degrees
float Heading()
{
    const CAvatar* player = gWorld ? gWorld->GetPlayer(0) : 0;
    return player && player->camera ? atan2f(-player->camera->rot.m[6], -player->camera->rot.m[8]) * (180.0f / kPi) : 0.0f;
}

std::string InfoHasMouse()
{
    if (!gWorld || !gWorld->hud || !gWorld->hud->controlInfo.isOpen) return "closed";
    for (MenuListEntry* e = (MenuListEntry*)gWorld->hud->controlInfo.list.entries.GetFirstChild(); e; e = (MenuListEntry*)e->GetNext()) if (e->icons[0].buttonUse == kLooksAround) return e->icons[0].props.treeColor.a > 0 ? "on" : "hidden";
    return "off";
}

// The action that was carried out last
std::string TakeAction()
{
    for (int i = 0; i < options::Count(); i++) {
        const std::string key = options::At(i).key;
        if (options::At(i).kind == options::kAction && sApplied.erase(key)) return key;
    }
    return "nothing";
}

// How far the border of the open page has left the screen, in units of 640 x 480. Its pieces at the corners have two points that reach furthest out of the
// window: one 27 units above (or below) and 3 beside the corner, one 13 above and 17 beside it. Measured in pictures.
float Outside()
{
    MenuPanel* panel = options::OpenPanel();
    if (!panel && gWorld && gWorld->hud && gWorld->hud->audioOptions.IsOpen()) panel = &gWorld->hud->audioOptions;
    if (!panel) return 0;
    WindowFrame& frame = panel->frame;
    const float width = GetScreenWidthF(), height = GetScreenHeightF();
    float most = 0;
    Vec3f c[4];                 // clockwise from the upper left one
    frame.GetCorners(&frame.props.matrix, c);
    for (int i = 0; i < 4; i++) {
        const Vec3f &here = c[i], &beside = c[i ^ 1], &across = c[3 - i];
        const float reach[2][2] = { { 3, 27 }, { 17, 13 } };
        for (const float* r : reach) {
            const float u = r[0] / frame.props.width, v = r[1] / frame.props.height;
            const float x = here.x + (here.x - beside.x) * u + (here.x - across.x) * v, y = here.y + (here.y - beside.y) * u + (here.y - across.y) * v;
            most = std::max({ most, -x, -y, x - width, y - height });
        }
    }
    return most;
}

// ---- The pointer ----

extern "C" void Gfx__SetPictureShape(float aspect);        // game/graphics/video.cpp
PadPoint sPoint;
bool sHoldsButton, sIsPointing;

template <class F> void ForAllTexts(MenuItem* item, F function)
{
    static const TextItem kText;
    if (!item || item->props.treeColor.a == 0) return;
    if (*(void* const*)item == *(void* const*)&kText && item->props.visible && item->props.color.a > 0 && ((TextItem*)item)->text.GetLength()) function((TextItem*)item);
    for (MenuItem* child = item->firstChild; child; child = child->next) ForAllTexts(child, function);
}
// The text with these words in the menus that are open, the last one that was drawn, which lies in front of the others
TextItem* FindText(const std::string& words)
{
    TextItem* found = 0;
    int layer = -1;
    const auto look = [&](TextItem* text) {
        if (words != text->text.GetString() || text->GetAccumulatedLayer() < layer) return;
        found = text;
        layer = text->GetAccumulatedLayer();
    };
    for (MemoryCardMenu* menu = gMemoryCardMenus; menu; menu = menu->nextMenu) ForAllTexts(menu, look);
    if (!gWorld || !gWorld->hud) return found;
    ForAllTexts(gWorld->hud, look);
    if (gWorld->mainMenu && gWorld->mainMenu->IsVisible()) {
        ForAllTexts(&gWorld->mainMenu->list, look);
        ForAllTexts(&gWorld->mainMenu->hints, look);
    }
    if (DinkyTemple* temple = gGame->dinkyTemple; temple && gWorld->setup->level == LEVEL_D_TMPL)
        for (MenuItem* item : { temple->backText, temple->nextText, temple->helpText, temple->gameName, temple->modeTexts[0], temple->modeTexts[1] }) ForAllTexts(item, look);
    return found;
}
void PointAt(const Command& c, U8 did)
{
    float x = (float)atof(c.a.c_str()), y = (float)atof(c.b.c_str());
    if (c.a.empty()) {
        x = sPoint.x / 16.0f;
        y = sPoint.y / 16.0f;
        did &= ~PadPoint::kMoved;
    } else if (c.b.empty()) {
        TextItem* text = FindText(WithSpaces(c.a));
        if (!text) { Check(c, "nothing that reads so"); return; }
        TextBounds b;
        text->GetTextBounds(&b);
        const float left = (b.left + b.right) / 2, top = (b.top + b.bottom) / 2;
        const F32 (*m)[4] = text->props.matrix.m;
        x = left * m[0][0] + top * m[1][0] + m[3][0];
        y = left * m[0][1] + top * m[1][1] + m[3][1];
    }
    sPoint = { (S16)lroundf(x * 16), (S16)lroundf(y * 16), did, 0, fabsf(x - 320) > 320 * WIDENING || fabsf(y - 240) > 240 };
    sIsPointing = true;
    printf("%lld: the pointer %s %.0f %.0f\n", gRetraces, did & PadPoint::kClicked ? "clicks at" : "goes to", x, y);
}
void ReadPoint(PadPoint* point)
{
    if (sHoldsButton) sPoint.did |= PadPoint::kHeld;
    *point = sPoint;
    sPoint.did = 0;
}

// The 4:3 screen is the middle of the picture.
void DrawPointer(gx_main::Picture& picture)
{
    const int width = (int)picture.width, height = (int)picture.height;
    const float unit = (float)height / 480;
    const int x = (int)lroundf((sPoint.x / 16.0f - 320) * unit) + width / 2, y = (int)lroundf(sPoint.y / 16.0f * unit), size = (int)(8 * unit);
    for (int i = -size; i <= size; i++) for (int k = -1; k <= 1; k++) for (const auto& [px, py] : { std::pair(x + i, y + k), std::pair(x + k, y + i) }) {
        if (px < 0 || py < 0 || px >= width || py >= height) continue;
        uint8_t* at = &picture.rgba[(size_t)(py * width + px) * 4];
        at[0] = 255;
        at[1] = at[2] = k ? 0 : 255;
    }
}

// Runs the commands up to the next one that takes time.
void RunScript()
{
    enum { kDown = 4, kUp = 8 };        // the game looks at the buttons in every second retrace
    sIsDown = false;
    if (sPresses) {
        sIsDown = sPhase < kDown;
        if (++sPhase == kDown + kUp) { sPhase = 0; sPresses--; }
        return;
    }
    if (sWatches) sOutside = std::max(sOutside, Outside());
    if (sWalks) sWalks--;
    if (sWait) { sWait--; return; }
    while (!sPresses && !sWait && sShot.empty() && sNext < sScript.size()) {
        static int moves;
        const Command& c = sScript[sNext++];
        if (c.name == "to") {
            const std::string label = WithSpaces(c.a);
            if (label == Selected()) { moves = 0; continue; }
            if (++moves > 20) { Check(c, Selected()); moves = 0; continue; }
            sButton = kButtons.at("DOWN");
            sPresses = 1;
            sNext--;
            return;
        }
        const auto button = kButtons.find(c.a);
        if (c.name == "wait") sWait = atoi(c.a.c_str());
        else if (c.name == "walk") sWait = sWalks = atoi(c.a.c_str());
        else if (c.name == "point" || c.name == "click") {
            PointAt(c, c.name == "click" ? PadPoint::kMoved | PadPoint::kClicked : PadPoint::kMoved);
            sWait = 4;                  // until the game has taken it, and shown it
        }
        else if ((c.name == "ingredients" || c.name == "warp") && (!gWorld || !gWorld->GetPlayer(0))) Check(c, "no level");
        else if (c.name == "ingredients") for (int i = 15; i <= 17; i++) gWorld->GetPlayer(0)->inventory->slots[i].amount = (float)atoi(c.a.c_str());
        else if (c.name == "warp") PauseMenu__OpenWarpDialog(gWorld->hud, 0);
        else if (c.name == "shape") { Gfx__SetPictureShape((float)atof(c.a.c_str())); sWait = 4; }
        else if (c.name == "hold") sHoldsButton = c.a == "on";
        else if (c.name == "selected") Check(c, Selected());
        else if (c.name == "hover") Check(c, OverHighlight() ? Selected() : "outside the highlight");
        else if (c.name == "character") Check(c, std::to_string(gGame->dinkyTemple->characters[0]));
        else if (c.name == "text") Check(c, FindText(WithSpaces(c.b)) ? "on" : "off");
        else if (c.name == "press" && button != kButtons.end()) { sButton = button->second; sPresses = c.b.empty() ? 1 : atoi(c.b.c_str()); }
        else if (c.name == "inside") {
            sWatches = !sWatches;
            if (sWatches) {
                sOutside = 0;
                sWait = atoi(c.a.c_str());
                sNext--;
                return;
            }
            sChecks++;
            if (sOutside > 0) { printf("wrong: line %d, retrace %lld: the border of the page \"%s\" was %.1f units outside the screen\n", c.line, gRetraces, ShownPage().c_str(), sOutside); sWrong++; }
        }
        else if (c.name == "shot") sShot = c.a;
        else if (c.name == "logo") Check(c, MainMenuLogo__IsSharp() ? "sharp" : "plain");
        else if (c.name == "logo_made") MainMenuLogo__Finish();
        else if (c.name == "page") Check(c, ShownPage());
        else if (c.name == "is") { Check(c, options::Get(c.a.c_str())); if (sApplied.count(c.a)) Check(c, sApplied[c.a]); }
        else if (c.name == "kept") Check(c, sKept.count(c.a) ? sKept[c.a] : "-");
        else if (c.name == "set") options::Set(c.a.c_str(), WithSpaces(c.b).c_str());
        else if (c.name == "listens") Check(c, sListens ? "on" : "off");
        else if (c.name == "key") { if (sListens) { sListens = false; options::Key(c.a == "-" ? "" : WithSpaces(c.a).c_str()); } }
        else if (c.name == "mouse") {
            enum { kReadings = 10, kSettles = 10 };
            if (!sMoves) {
                sMoves = kReadings + 1;             // that many readings turn it, and one more shows that they are over
                sHeading = Heading();
                sWait = kReadings + kSettles;
                sNext--;
                return;
            }
            sMoves = 0;
            const float turned = remainderf(sHeading - Heading(), 360.0f);
            Check(c, fabsf(turned - kReadings * kTurn) < 10 ? "on" : fabsf(turned) < 10 ? "off" : std::to_string(turned) + " degrees");
        }
        else if ((c.name == "in_menu" || c.name == "in_play") && kHintNames.count(c.a)) Check(c, GameHints__Name(0, kHintNames.at(c.a), c.name == "in_play"));
        else if (c.name == "info") Check(c, InfoHasMouse());
        else if (c.name == "device" && kFamilies.count(c.a)) sFamily = kFamilies.at(c.a);
        else if (c.name == "lost") sLost = atoi(c.a.c_str());
        else if (c.name == "hint") {
            HintTable__Clear(&gGame->hints);
            if (atoi(c.a.c_str())) HintTable__ShowCustom(&gGame->hints, (float)atof(c.b.c_str()), kHintTexts[atoi(c.a.c_str())], 1);     // locked, or the avatar takes it away
        }
        else if (c.name == "held" && gWorld && gWorld->GetPlayer(0) && c.a == "flight") Camera__DisableUserInputMaster();
        else if (c.name == "held" && gWorld && gWorld->GetPlayer(0) && c.a == "lesson") { Camera__DisableUserInput(); Camera__EnableCamInput(); }
        else if (c.name == "held" && gWorld && gWorld->GetPlayer(0) && c.a == "off") { Camera__EnableUserInputMaster(); Camera__EnableUserInput(); }
        else if (c.name == "held" && gWorld && gWorld->GetPlayer(0) && c.a == "scene") CutscenePlayer__Play(gGame->cutscenePlayer, "honey", 0, 0, 1);
        else if (c.name == "held" && gWorld && gWorld->GetPlayer(0) && c.a == "voice") {
            VoiceOverDB__Play(&gVoiceOver, "DY1_1120", 1);
            AvatarInteractState__Start(&gWorld->GetPlayer(0)->interactMode.state, AVATAR_INTERACT_LISTEN);
        }
        else if (c.name == "help") { if (c.a == "on") gWorld->hud->ShowHelpIcon(); else gWorld->hud->HideHelpIcon(); }
        else if (c.name == "sign") Check(c, *hints::ButtonOnSign() ? hints::ButtonOnSign() : "-");
        else if (c.name == "reads") {
            const char* text = gWorld && gWorld->hud && gWorld->hud->hintBox.isOpen ? gWorld->hud->hintBox.message.text.GetString() : "-";
            Check(c, text ? text : "");
        }
        else if (c.name == "pictures") Check(c, std::to_string(hints::PicturesShown()));
        else if (c.name == "message") {
            std::string message = hints::Message();
            message = message.empty() ? "-" : message.substr(0, message.find('\n'));
            Check(c, message);
        }
        else if (c.name == "done") Check(c, TakeAction());
        else if (c.name == "say") options::Say(WithSpaces(c.a), WithSpaces(c.b));
        else if (c.name == "says") Check(c, options::IsSaying() ? "on" : "off");
        else if (c.name == "level") {
            int level = CGameMgr__FindLevel(gGame, c.a.c_str());
            if (level < 0 || !gWorld) Fail("the game cannot go to the level " + c.a);
            SaveGame__CancelRestore(gGame->saveGame, level);
            CWorld__StartVolumeFade(gWorld, 1, 0.75f);
            gWorld->setup->state = SETUP_LEVEL;     // as the main menu does it; otherwise START does not pause
            CWorld__ChangeLevel(gWorld, level, 0);
        } else Fail("line " + std::to_string(c.line) + " of the script is not understood");
    }
    if (sNext == sScript.size() && !sPresses && !sWait && sShot.empty()) {
        std::string error = sTape.Save((sOut + "/tape.t2rec").c_str());
        if (!error.empty()) Fail(error);
        printf("%d of %d checks good, %d pictures, %lld retraces\n", sChecks - sWrong, sChecks, sPictures, gRetraces);
        fflush(stdout);
        _exit(sWrong != 0);
    }
}

void OnRetrace()
{
    if (gGame) gGame->idleTime = 0;         // the title screen starts no movies by itself
    RunScript();
}

void ReadPads(PadState* pads)
{
    Pads__SetIdle(pads);
    if (sIsDown) pads[0].button = sButton;
    if (sWalks) pads[0].stickY = 100;
    hints::PressPause(pads);
}

void ReadLooks(PadLook* looks)
{
    for (int i = 0; i < 4; i++) looks[i] = { 0, 0 };
    if (sMoves <= 1) return;
    sMoves--;
    looks[0].right = (S16)(kTurn * 65536 / 360);
}

void OnEndPicture()
{
    if (sShot.empty()) gx_main::EndPicture();
    else {
        gx_main::Picture picture;
        if (!gx_main::EndPictureAndRead(&picture)) Fail("a picture could not be read");
        if (sIsPointing) DrawPointer(picture);
        const std::string name = sOut + "/" + sShot + ".ppm";
        FILE* out = fopen(name.c_str(), "wb");
        if (!out) Fail(name + " cannot be written. The folder has to be there.");
        fprintf(out, "P6\n%u %u\n255\n", picture.width, picture.height);
        for (size_t i = 0; i < picture.rgba.size(); i += 4) fwrite(&picture.rgba[i], 1, 3, out);
        fclose(out);
        sShot.clear();
        sPictures++;
    }
    if (!gx_main::BeginPicture()) Fail("a picture was not begun");
}

// One function for each setting, as an Apply has no argument to tell them apart. Smooth edges stand for what shows only after a new start.
template <int N> void Carry(const char* value)
{
    static const char* const kKeys[input::kActions] = { "key_jump", "key_attack", "key_throw", "key_use", "key_power", "key_weapon", "key_ready", "key_pause", "key_careful",
        "key_forward", "key_back", "key_left", "key_right", "key_view_up", "key_view_down", "key_view_left", "key_view_right" };
    const std::string key = options::At(N).key;
    sApplied[key] = value;
    if (key == "main_menu") MainMenuWheel__Want(!strcmp(value, "list"));
    for (int a = 0; a < input::kActions; a++) if (key == kKeys[a]) input::SetKey((input::Action)a, value);
}
template <int... N> void ProvideAll(const std::string& only, std::integer_sequence<int, N...>)
{
    ([&] { if (N < options::Count() && (only.empty() || only.find("," + std::string(options::At(N).key) + ",") != std::string::npos)) options::Provide(options::At(N).key, Carry<N>, !strcmp(options::At(N).key, "msaa") ? options::kAtNextStart : options::kAtOnce); }(), ...);
}
}

int main(int argc, char** argv)
{
    UnitOrder__Check();
    setvbuf(stdout, 0, _IOLBF, 0);
    if (argc < 4) Fail("usage: options_run IMAGE SCRIPT OUT [--size WIDTH HEIGHT] [--cache FOLDER] [--only KEY,KEY,...] [--card FILE] [--set KEY=VALUE]");
    ReadScript(argv[2]);
    sOut = argv[3];
    std::string only;
    std::vector<std::string> set;
    gx_main::Settings settings;
    settings.headless = true;
    settings.pipelines = gx_main::Settings::kWait;
    for (int i = 4; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&] { if (++i == argc) Fail("a value is missing behind " + a); return argv[i]; };
        if (a == "--size") { settings.width = atoi(next()); settings.height = atoi(next()); }
        else if (a == "--cache") settings.folder = next();
        else if (a == "--card") { if (const std::string error = Card__Insert(next()); !error.empty()) Fail(error); }
        else if (a == "--set") set.push_back(next());
        else if (a == "--only") only = "," + std::string(next()) + ",";
        else Fail("unknown option " + a);
    }
    input::Connect();
    options::Provide("keyboard", 0);        // that comes from here too, or not, as --only says
    options::OnKeep([](const char* key, const char* value) { sKept[key] = value; });
    ProvideAll(only, std::make_integer_sequence<int, 64>());
    for (const std::string& s : set) if (const size_t is = s.find('='); is == s.npos || !options::Load(s.substr(0, is).c_str(), s.substr(is + 1).c_str())) Fail("there is no such setting: " + s);
    options::ProvideKeys([](bool on) { sListens = on; });
    options::ShowPages();
    gHostWords = gHostPauseOrder = gHostLogo = true;
    gHostMainMenu = OptionsMenu__CanQuit();
    hints::Use({ [](int) { return sFamily; }, ButtonName, [] { return sLost; }, [](int) { return sFamily == hints::kKeyboard; }, [] { return strcmp(options::Get("mouse_speed"), "off") != 0; } });
    gPadSource = ReadPads;
    gLookSource = ReadLooks;
    gPointSource = ReadPoint;
    Pad__Record(&sTape);
    Disc__Open(argv[1]);
    Disc__HideMovies();
    if (!gx_main::Start(settings) || !gx_main::BeginPicture()) return 1;
    gx_main::OnEndPicture(OnEndPicture);
    Retrace__On(kRetraceTest, OnRetrace);
    Threads__Run([] {
        static char name[] = "tak2";
        char* arguments[] = { name, 0 };
        Game__Main(1, arguments);
    });
    Fail("the game has left its main or asked for a reset, before the end of the script");
}
