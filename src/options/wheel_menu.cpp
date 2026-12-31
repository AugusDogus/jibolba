// The main menu as a list (port/main_menu_wheel.h): where everything stands, how it opens and closes, and how it changes places with the other screens of the main
// menu. It is a MainMenu that goes its own way on the first screen while the player wants it, and is the console's otherwise.
#include "port/game_new.h"      // first: the menu lies in the game's heap
#include "game/functions.h"
#include "game/engine.h"
#include "game/game_mgr.h"
#include "game/gfx.h"
#include "game/level.h"
#include "game/main_menu.h"
#include "game/world.h"
#include "port/main_menu_logo.h"
#include "port/main_menu_ring.h"
#include "port/main_menu_wheel.h"
#include "port/options.h"

namespace {
enum { kSparkFirst = 0xC, kSparkLast = 0x25 };
// Layers: a quad lies as high as its item and all parents of it together, with 100 for each. The icon of an entry is the fifth, its label the sixth.
enum { kDarkLayer = -2, kLogoLayer = -1, kWheelLayer = 0, kStoneLayer = 2, kFrameLayer = 480, kCrystalLayer = 484, kSparksLayer = 482 };

const float kWheelTime = 0.35f;                 // to come in from the left edge
const float kStoneTime = 0.3f, kStoneAfter = 0.06f, kStonesFrom = 0.15f, kStoneWay = 46.0f;
const float kStonesTime = kStonesFrom + kStoneAfter * (kWheelEntries - 1) + kStoneTime;
const float kLeavesFaster = 3.0f;
const float kLogoTime = 0.6f, kFadeTime = 0.25f, kTurnTime = 0.5f, kPushTime = 0.12f;
const float kTextHeight = 36.0f, kLitTextHeight = 40.0f;
const float kHintHeight = 30.0f, kHintMiddle = 452.0f, kHintMargin = 24.0f, kHintGap = 20.0f;

float Limited(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }
float Smooth(float v) { v = Limited(v); return v * v * (3.0f - 2.0f * v); }
float Slowing(float v) { v = 1.0f - Limited(v); return 1.0f - v * v * v; }
void Go(float* value, int up, float step) { *value = Limited(*value + (up ? step : -step)); }
float Mix(float a, float b, float part) { return a + (b - a) * part; }
float LeftEdge() { return (640 - PICTURE_WIDTH) * 0.5f; }       // of the picture, on the 4:3 screen of the menus

struct WheelMenu;
WheelMenu* sMenu;

struct WheelMenu : MainMenu {
    MenuItem dark, logo, wheel, frame, crystal, sparks;
    MainMenuList leaving;                       // the entries of the screen before, which fade, or go back under the frame if they are the stones
    ButtonHintBar leavingHints;                 // and its hints
    S32 stonesLeave;                            // the entries in "leaving" are the stones
    WheelPlaces places;
    S32 isWheel;                                // this menu was opened the last time, not another screen
    S32 hasOpened;                              // since the level began: before that the title stood here
    F32 wheelIn, wallIn, leavingIn, logoIn, logoMoved;          // how far each is, 0 to 1
    F32 readyIn;                                // 0 until the pictures are made. Only what is seen depends on it, never what a button or a click does
    F32 stonesFor;                              // seconds since the stones began to come out, up to kStonesTime
    F32 out[kWheelEntries];                     // how far an entry is out because it is lit, 0 to 1
    F32 angle, turnsFrom, turnedFor;            // of the crystal
    S32 turnsTo;                                // to this entry

    WheelMenu()
    {
        isWheel = hasOpened = stonesLeave = 0;
        readyIn = wheelIn = leavingIn = logoIn = stonesFor = angle = turnsFrom = 0.0f;
        wallIn = logoMoved = turnedFor = 1.0f;
        turnsTo = 0;
        for (float& v : out) v = 0.0f;
        sMenu = this;
    }
    virtual ~WheelMenu() { if (sMenu == this) sMenu = 0; }

    virtual void Setup();
    virtual void Update();
    virtual void OnUp();
    virtual void OnDown();
    virtual void OnLeft() { if (!isWheel) MainMenu::OnLeft(); }
    virtual void OnRight() { if (!isWheel) MainMenu::OnRight(); }
    virtual void OnShow();
    virtual void OnHide();
    virtual void OnItemSelected() { if (isWheel) PlaceEntries(&list); else MainMenu::OnItemSelected(); }
    virtual void OnItemDeselected() { if (!isWheel) MainMenu::OnItemDeselected(); }

    void Open();
    int GivesWay() { return !isWheel && !visible && gGame->menuScreen == kScreenMain && MainMenuWheel__IsWanted(); }      // the ring to the wheel
    int IsLeaving() { return leavingIn > 0.0f || (stonesLeave && stonesFor > 0.0f); }
    void Keep(int areStones);
    void DropKept();
    void ClearWall();
    void ShowWall(float part);
    void Advance(float seconds);
    void Place();
    void PlaceEntries(MainMenuList* stones);
    void PlaceEntry(MainMenuItem* item, int i, int isLit);
    void PlaceHints();
};

void PutAt(MenuItem* item, const WheelPlace& place, float right)
{
    item->SetPos(place.left + right, place.top);
    item->SetSize(place.width, place.height);
}

// The entries that are there now go on in a list of their own, and the hints in a copy, from where they are.
void WheelMenu::Keep(int areStones)
{
    leaving.DeleteItems();
    leaving.CopyProperties(&list);
    while (list.firstChild) leaving.AddChild(list.firstChild);
    leaving.selected = list.selected;
    list.selected = list.previous = 0;
    stonesLeave = areStones;
    leavingIn = areStones ? logoIn : wallIn;

    leavingHints.CopyProperties(&hints);
    leavingHints.SetStacked(hints.stacked);
    for (int i = 0; i < ButtonHintBar::kHints; i++) {
        const ButtonHint& from = hints.hints[i];
        ButtonHint& to = leavingHints.hints[i];
        to.CopyProperties(&from);
        to.on = from.on;
        to.imageOn = from.imageOn;
        to.imageOff = from.imageOff;
        to.hintScale = from.hintScale;
        to.icon.CopyProperties(&from.icon);
        to.label.CopyText(&from.label);
        to.label.style = from.label.style;
    }
    leavingHints.Show();                        // the screen before may have hidden its own
}

void WheelMenu::DropKept()
{
    leaving.DeleteItems();
    leavingHints.ReleaseTreeSprites();
    stonesLeave = 0;
    leavingIn = 0.0f;
}

// What the other screens have behind their entries
void WheelMenu::ClearWall()
{
    MenuItem* const parts[] = { &backgroundLeft, &backgroundRight, &extrasTop, &extrasTopBar, &panel, &cursor };
    for (MenuItem* part : parts) part->Clear();
}

void WheelMenu::ShowWall(float part)
{
    MenuItem* const parts[] = { &backgroundLeft, &backgroundRight, &extrasTop, &extrasTopBar, &panel, &cursor };
    for (MenuItem* item : parts) {
        item->SetTreeColor(1.0f, 1.0f, 1.0f, part);
        item->Draw();
    }
}

void WheelMenu::Setup()
{
    const int was = isWheel, isFirstScreen = gGame->menuScreen == kScreenMain;
    isWheel = isFirstScreen && MainMenuWheel__IsWanted();
    if (!isWheel && !was) {                     // from one of the other screens to the next, as on the console
        if (isFirstScreen) MainMenuWheel__Show(0);
        MainMenu::Setup();
        hasOpened = 1;
        return;
    }
    // The ring and the wheel are shown by the same textures, so none of the one may be seen any more when the other one comes.
    if (isFirstScreen && !was) {
        if (backgroundLeft.props.textures && backgroundLeft.props.image == 0) wallIn = 0.0f;
        MainMenuWheel__Show(1);
    }
    if (!hasOpened) wallIn = 0.0f;
    if (isFirstScreen && !isWheel) {
        wheelIn = stonesFor = logoIn = 0.0f;
        MainMenuWheel__Show(0);
    }
    if (!was || !isFirstScreen) Keep(was);
    if (!stonesLeave && wallIn == 0.0f) DropKept();
    if (isWheel) Open();
    else {
        list.SetTreeColor(1.0f, 1.0f, 1.0f, 1.0f);
        MainMenu::Setup();
        wallIn = 0.0f;
        ShowWall(0.0f);
    }
    hasOpened = 1;
}

// As MainMenu::Setup does it for the first screen
void WheelMenu::Open()
{
    gHostMainMenuSeen = true;
    gMainMenuChoicePending = 0;
    gMainMenuChoiceDelay = 0.5f;
    gLevelRequest.previous = gLevelRequest.next = -1;
    gLevelRequest.dinkyLevel = LEVEL_D_TMPL;
    DeleteItems();
    list.SetSize(0.0f, 0.0f);
    list.SetPivot(0.0f, 0.0f);
    list.SetPos(0.0f, 0.0f);
    list.SetTreeColor(1.0f, 1.0f, 1.0f, 1.0f);
    AddItem("New Adventure", kNewAdventure);
    AddItem("Load Game", kLoadGame);
    AddItem("Dinky Games", kDinkyGames);
    AddItem("Extras", kExtras);
    AddItem("Options", kOptions);
    AddItem("Quit Game", kQuit);

    void* const textures = GetTextures();
    dark.Init(textures, kNoImage, 0, 1, 1);
    dark.SetLayer(kDarkLayer);
    logo.Init(MainMenuWheel__LogoTextures(), 0, 0, 1, 1);
    logo.SetLayer(kLogoLayer);
    MainMenuLogo__Use(MainMenuWheel__LogoTextures());
    wheel.Init(textures, kWheelImage, 0, 1, 1);
    wheel.SetLayer(kWheelLayer);
    frame.Init(textures, kWheelFrameImage, 0, 1, 1);
    frame.SetLayer(kFrameLayer);
    crystal.Init(textures, kWheelCrystalImage, 0, 1, 1);
    crystal.SetLayer(kCrystalLayer);
    crystal.SetPivot(0.5f, 0.5f);
    sparks.Init(textures, kSparkFirst, 0, 1, 1);
    sparks.SetLayer(kSparksLayer);
    sparks.SetPivot(0.5f, 0.5f);
    sparks.SetUVRect(1.0f, 0.0f, 0.0f, 1.0f);
    if (!sparks.anims) sparks.EnsureAnimSet(0);
    sparks.anims->image.ClearKeys();
    sparks.anims->image.SetKey(0.0f, (float)kSparkFirst);
    sparks.anims->image.SetKey(2.0f, (float)kSparkLast);
    sparks.anims->image.Restart(1);
    int i = 0;
    for (MainMenuItem* item = list.GetItem(0); item; item = item->GetNextItem(), i++) {
        item->icon.Init(textures, kWheelFirstStoneImage + i, 0, 1, 1);
        item->label.SetMaxSize(1000.0f, 100.0f);
        item->label.SetPivot(0.0f, 0.5f);
        item->label.SetShadow(1, 0xFF, 2, 2);
        item->place.SetLayer(kStoneLayer * (i + 1));        // each over the one above it
        out[i] = 0.0f;
    }

    Show();
    inputDelay = 3;
    void* const gadgets = (void*)dblLoad("shell\\gadgets.dbl", 0, 0);
    hints.ClearTree();
    hints.Init(textures, kNoImage, 0, 1, 1);
    hints.SetSize(640.0f, 100.0f);
    hints.SetPos(0.0f, 380.0f);
    hints.SetColor(0.0f, 0.0f, 0.0f, 0.0f);
    hints.SetHint(0, "Move", gadgets, kGadgetStick);
    hints.SetHint(1, "Select", gadgets, kGadgetSelect);
    hints.SetStacked(1);
    hints.SetLabelStyles(kHintHeight, -5.0f, 0.5f);
    for (int k = 0; k < 2; k++) hints.SetHintScale(k, 1.0f, 1.0f);

    if (!hasOpened) {                           // the logo goes on from where it stood on the title screen
        logoIn = 1.0f;
        logoMoved = 0.0f;
    }
    if (MainMenuWheel__IsReady()) readyIn = 1.0f;
    turnsTo = 0;
    MainMenuWheel__GetPlaces(&places);
    turnsFrom = angle = places.entries[0].angle - (hasOpened ? 0.0f : 60.0f);
    turnedFor = hasOpened ? kTurnTime : 0.0f;
    out[0] = 1.0f;
    Place();
}

void WheelMenu::OnUp()
{
    if (!isWheel) { MainMenu::OnUp(); return; }
    list.OnUp();
    SelectionChanged();
}

void WheelMenu::OnDown()
{
    if (!isWheel) { MainMenu::OnDown(); return; }
    list.OnDown();
    SelectionChanged();
}

void WheelMenu::OnShow()
{
    if (isWheel) hints.Show();
    else MainMenu::OnShow();
}

void WheelMenu::OnHide()
{
    if (!isWheel) MainMenu::OnHide();
}

void WheelMenu::Advance(float seconds)
{
    const int isOpen = isWheel && visible;
    // When the player changes the setting in the Options menu, what stands behind that goes away: the other menu needs its textures.
    Go(&wheelIn, isWheel && (visible || MainMenuWheel__IsWanted()), seconds / kWheelTime);
    Go(&wallIn, !isWheel && !GivesWay(), seconds / kFadeTime);
    Go(&leavingIn, 0, seconds / kFadeTime);
    if (!MainMenuWheel__IsReady()) readyIn = 0.0f;
    else Go(&readyIn, 1, seconds / kFadeTime);
    Go(&logoIn, isOpen, seconds / kFadeTime);
    if (isOpen) {
        Go(&logoMoved, 1, seconds / kLogoTime);
        stonesFor = fminf(stonesFor + seconds, kStonesTime);
    } else {
        stonesFor = fmaxf(stonesFor - seconds * kLeavesFaster, 0.0f);
        if (logoIn == 0.0f) logoMoved = 1.0f;
    }
    MainMenuLogo__SetMoving(logoMoved < 1.0f);
    if (!isWheel) return;
    const int lit = list.GetItemIndex(list.GetSelected());
    for (int i = 0; i < kWheelEntries; i++) Go(&out[i], i == lit, seconds / kPushTime);
    if (lit != turnsTo) {
        turnsTo = lit;
        turnsFrom = angle;
        turnedFor = 0.0f;
    }
    turnedFor = fminf(turnedFor + seconds, kTurnTime);
    angle = Mix(turnsFrom, places.entries[lit].angle, Smooth(turnedFor / kTurnTime));
}

void WheelMenu::PlaceEntry(MainMenuItem* item, int i, int isLit)
{
    const auto& entry = places.entries[i];
    const float in = Limited((stonesFor - kStonesFrom - kStoneAfter * i) / kStoneTime), part = Smooth(out[i]);
    const float right = LeftEdge() - (1.0f - Slowing(in)) * kStoneWay + places.push * part;
    PutAt(&item->icon, entry.stone, right - (isLit ? places.push : 0.0f));        // the picture of the lit one is that much further out by itself
    item->icon.SetUVRect(0.0f, isLit ? 0.5f : 0.0f, 1.0f, isLit ? 1.0f : 0.5f);
    item->place.SetTreeColor(1.0f, 1.0f, 1.0f, Smooth(in));
    CTextItem__SetTextStyle(&item->label, Mix(kTextHeight, kLitTextHeight, part), -5.0f, 0.0f, 0.0f, 0.0f);
    item->label.SetPos(entry.textX + right - item->icon.props.pos.x, entry.textY - entry.stone.top);
    if (isLit) item->label.SetColor(1.0f, 1.0f, 1.0f, 1.0f);
    else item->label.SetColor(0.643f, 0.651f, 0.929f, 1.0f);
}

void WheelMenu::PlaceEntries(MainMenuList* stones)
{
    stones->SetTreeColor(1.0f, 1.0f, 1.0f, readyIn);
    MainMenuItem* const lit = stones->GetSelected();
    int i = 0;
    for (MainMenuItem* item = stones->GetItem(0); item && i < kWheelEntries; item = item->GetNextItem(), i++) PlaceEntry(item, i, item == lit);
}

// At the lower right corner, one beside the other. Their pictures and so their widths change when the player takes another device.
void WheelMenu::PlaceHints()
{
    float right = 640.0f - LeftEdge() - kHintMargin, high = 0.0f;
    for (int i = 0; i < 2; i++) high = fmaxf(high, hints.hints[i].GetHeight());
    for (int i = 1; i >= 0; i--) {
        const float width = hints.hints[i].GetWidth();
        right -= width;
        hints.SetHintOffset(i, right + 0.5f * width * hints.hints[i].label.GetJustify() - 3.0f, kHintMiddle - hints.props.pos.y - high * 0.5f);     // without what ButtonHintBar::UpdateSprites adds
        right -= kHintGap;
    }
    hints.SetTreeColor(1.0f, 1.0f, 1.0f, logoIn);
}

void WheelMenu::Place()
{
    const float left = LeftEdge(), right = left - (1.0f - Slowing(wheelIn)) * (places.wheel.width + 10.0f);
    PutAt(&wheel, places.wheel, right);
    PutAt(&frame, places.frame, right);
    MenuItem* const parts[] = { &wheel, &frame, &crystal, &sparks };
    for (MenuItem* part : parts) part->SetTreeColor(1.0f, 1.0f, 1.0f, readyIn);
    const float x = places.middleX + right, y = places.middleY, size = places.crystal / 230.4f, turn = (angle + 39.0f) * kPI / 180.0f, away = 28.0f * size;
    crystal.SetPos(x, y);
    crystal.SetSize(places.crystal, places.crystal);
    crystal.SetRotation(angle + 121.0f);        // in the picture it stands at -121 degrees
    sparks.SetPos(x + away * sinf(turn), y - away * cosf(turn));
    sparks.SetSize(320.0f * size, 273.0f * size);
    sparks.SetRotation(angle + 39.0f);

    const WheelPlace title = { 320.0f - 307.2f, 192.0f - 153.6f, 614.4f, 307.2f };        // TitleScreen::ShowTitle
    const float moved = Smooth(logoMoved);
    const WheelPlace at = { Mix(title.left, places.logo.left + left, moved), Mix(title.top, places.logo.top, moved), Mix(title.width, places.logo.width, moved), Mix(title.height, places.logo.height, moved) };
    PutAt(&logo, at, 0.0f);
    logo.SetTreeColor(1.0f, 1.0f, 1.0f, Smooth(logoIn));

    // The hints are white, and behind them there can be the sky or the water.
    dark.SetPos(0.0f, 400.0f);
    dark.SetSize(640.0f, 80.0f);
    dark.SetColor(0.0f, 0.0f, 0.0f, Smooth(logoIn));
    for (int i = 0; i < 4; i++) dark.SetCornerColor(i, 1.0f, 1.0f, 1.0f, i < 2 ? 0.0f : 0.6f);

    if (stonesLeave) PlaceEntries(&leaving);
    if (!isWheel) return;
    PlaceEntries(&list);
    PlaceHints();
}

void WheelMenu::Update()
{
    const int isSeen = isWheel || wheelIn > 0.0f || wallIn < 1.0f || IsLeaving() || logoIn > 0.0f || GivesWay();
    if (isSeen) {
        Advance(gTime.delta * 0.001f);
        if (isWheel || wheelIn > 0.0f) MainMenuWheel__GetPlaces(&places);
        Place();
    }
    MainMenu::Update();                         // reads the input, and may set up another screen
    if (!isSeen) return;
    MenuItem* const parts[] = { &dark, &logo, &wheel, &frame, &crystal, &sparks };
    for (MenuItem* part : parts) part->Draw();
    if (wheelIn == 0.0f && !isWheel) for (MenuItem* part : parts) part->ReleaseSprites();
    if (IsLeaving()) {
        if (!stonesLeave) leaving.SetTreeColor(1.0f, 1.0f, 1.0f, leavingIn);
        leaving.Draw();
        leavingHints.SetTreeColor(1.0f, 1.0f, 1.0f, leavingIn);
        leavingHints.Draw();
    } else DropKept();
    if (!isWheel) {
        list.SetTreeColor(1.0f, 1.0f, 1.0f, wallIn);
        hints.SetTreeColor(1.0f, 1.0f, 1.0f, wallIn);
    }
    if (isWheel && wallIn == 0.0f) ClearWall();
    else ShowWall(wallIn);
}
}

extern "C" {
MainMenu* MainMenuWheel__New() { return new WheelMenu; }
int MainMenuWheel__IsOpen() { return sMenu && sMenu->isWheel; }
int MainMenuWheel__IsAt(const MainMenuItem* item, F32 x, F32 y)
{
    const int entry = sMenu->list.GetItemIndex((MainMenuItem*)item);
    // The lit picture already sticks out further. Its position compensates for that while it moves.
    const float shift = item->icon.props.pos.x - sMenu->places.entries[entry].stone.left - LeftEdge() + (item == sMenu->list.selected ? sMenu->places.push : 0.0f);
    return MainMenuWheel__IsAtStone(entry, shift, x - LeftEdge(), y);
}
}
