// The Options menu: a page with the entries that lead to the others, and one page for each group of settings (option_table.h). Drawn like the game's own
// screen with sound and rumble (audio_options_menu_2.cpp), which is one of the pages.
#include "port/game_new.h"      // first: the menus lie in the game's heap
#include "game/functions.h"
#include "game/engine.h"
#include "game/level.h"
#include "game/main_menu.h"
#include "game/world.h"
#include "option_table.h"
#include "port/hints.h"
#include "port/menu_pointer.h"
#include "port/options.h"
#include <string.h>

using namespace options;

namespace {
enum { kMaxRows = kKeysOfRows, kBarSteps = 10 };
enum { kFrameLayer = 20000, kGadgetLayer = 0x6000 };        // as in the screen with sound and rumble
const int kDone = 0x80000001;

// Ids of the entries. Those of the settings are kFirstOption and the place in the table.
enum { kSoundEntry = 0x100, kDefaults, kRefuse, kFirstPage = 0x110, kFirstOption = 0x200 };

// Sizes on a screen of 640 x 480
const float kTitleHeight = 62, kHelpHeight = 24, kHintHeight = 40, kNoteHeight = 170;
const float kValueWidth = 172;                                                      // of a bar, or from arrow to arrow

// The border of a window is made of pieces of 128 units: at the sides they show a gap or stick out below unless the height suits them (WindowFrame::UpdateSprites).
// These do.
const float kNarrow = 448, kWide = 528;
const float kLow = 248, kLowMost = 308, kHigh = 376;
float FittingHeight(float height) { return height <= kLow ? kLow : height <= kLowMost ? height : kHigh; }

// The game's windows rock by 5 degrees and grow by a tenth (MenuPanel::SetIdleAnimation), and the border reaches up to 27 units over the edge of the window.
// With all of that a window of kHigh would leave the screen; with half of the movement it stays inside.
const float kHighMovement = 0.5f;
void Calm(UiAnimator& animator, float rest)
{
    for (UiKeyframe* key = animator.keys; key; key = key->next) key->value = rest + (key->value - rest) * kHighMovement;
}

void FitTallPage(MenuPanel& panel)
{
    if (panel.GetHeight() != kHigh) return;
    Calm(panel.frame.anims->rotation, 0.0f);
    Calm(panel.frame.anims->scale.x, 1.0f);
    Calm(panel.frame.anims->scale.y, 1.0f);
}

struct Colour { float r, g, b; };
const Colour kNormal = { 0.87f, 0.66f, 0.24f }, kSelected = { 1.0f, 0.95f, 0.79f };

void StyleRows(MenuList& list)
{
    list.SetSelectedColor(kSelected.r, kSelected.g, kSelected.b, 1.0f);
    list.SetSelectedScale(1.05f, 1.05f);
    list.ShowHighlight(1);
}

const char* const kPageNames[kPageCount] = { "Options", "Picture", "Look", "Controls", "Game", "Quit Game", "Action Keys", "Walking Keys", "Camera Keys", "" };

// What stands beside the label of a setting: two buttons, a text between arrows, or a bar.
struct ValueGadgets {
    MenuItem on, off;
    MenuItem less, more;
    TextItem text;
    MenuItem bar[kBarSteps];
};

// A level runs behind the menu, and this has to wait until none does.
bool HasToWait(int i) { return At(i).whilePlaying && !gGame->optionsFromMainMenu; }

struct OptionsMenu : MenuList {
    MenuList list;
    MenuItem banner;                // the picture "OPTIONS"
    TextItem help;
    ValueGadgets values[kMaxRows];
    int rows[kMaxRows];             // the settings, places in the table
    int rowCount;
    float valuesLeft;               // in the window
    Page page;
    bool fresh;                     // opened in this picture: the button that opened it is still down

    OptionsMenu();
    void Show(Page p, int select);
    void PlaceValues(float x, float top, float rowHeight);
    void ShowValues();
    void Change(int by, bool around);
    void Close();
    void PollPointer(int player);
    bool PointAtValue(int n, bool isClick);
    virtual void Update();
    virtual void PollInput();
    virtual void OnUp();
    virtual void OnDown();
    virtual void OnLeft();
    virtual void OnRight();
    virtual void OnSelect();
    virtual void OnCancel();
};

// Two, so that the page that is left can shrink while the next one comes.
struct Menus {
    OptionsMenu menus[2];
    int current;
    int entries[kPageCount];        // the entry of each page that led to another one last
    bool isOnlyQuestion;            // "Quit?" was not opened from the first page
};
Menus* sMenus;

void ShowPage(Page page, int select = 0)
{
    sMenus->current ^= 1;
    sMenus->menus[sMenus->current].Show(page, select);
    Sfx__Play2D("menu_entry", 1.0f, 0, 0.0f);
}

OptionsMenu::OptionsMenu()
{
    frame.AddChild(&list);
    frame.AddChild(&banner);
    frame.AddChild(&help);
    for (ValueGadgets& v : values) {
        frame.AddChild(&v.on);
        frame.AddChild(&v.off);
        frame.AddChild(&v.less);
        frame.AddChild(&v.more);
        frame.AddChild(&v.text);
        for (MenuItem& step : v.bar) frame.AddChild(&step);
    }
    rowCount = 0;
}

// Builds the page and opens it. select: id of the entry that is selected first, 0: the first one
void OptionsMenu::Show(Page p, int select)
{
    page = p;
    fresh = true;
    textures = gWorld->hud->textures;
    const bool isNote = page == kNotePage, isList = page == kMenuPage || page == kQuitPage || isNote;     // entries in the middle, without values

    Init(textures, kGadgetPanel, 0, 1, 1);
    SetColor(1.0f, 1.0f, 1.0f, 0.0f);
    SetMargins(0.0f, 0.0f, 0.0f, kHintHeight);
    SetTitle(isNote ? LastNote().title.c_str() : page == kMenuPage ? "" : page == kQuitPage ? "Quit?" : kPageNames[page]);
    SetTitleStyle(48.0f, -4.0f, 0.5f);
    SetTitleShadow(1, 0xFF, 2, 2);
    SetTitleColor(0.82f, 0.48f, 0.14f, 1.0f);
    backFrame.SetColor(1.0f, 1.0f, 1.0f, 1.0f);

    list.Reset();
    list.SetEntryShadow(1, 0xFF, 2, 2);
    list.SetEntryPivot(isList ? 0.5f : 1.0f);
    list.SetEntryColor(kNormal.r, kNormal.g, kNormal.b, 1.0f);
    rowCount = 0;
    if (page == kMenuPage) {
        list.AddItem("Sound and Rumble", kSoundEntry);
        const int last = gGame->optionsFromMainMenu ? kGamePage : kQuitPage;       // the main menu has "Quit Game" itself
        for (int k = kPicturePage; k <= last; k++) if (HasSettings(Page(k))) list.AddItem(kPageNames[k], kFirstPage + k);
    } else if (isNote) {
        list.AddItem("Back", kRefuse);
    } else {
        for (int i = 0; i < Count() && rowCount < kMaxRows; i++) {
            if (At(i).page != page || !IsProvided(i)) continue;
            list.AddItem(At(i).label, kFirstOption + i);
            if (At(i).kind == kAction || At(i).kind == kLink) list.FindItem(kFirstOption + i)->centerLabel = true;
            if (At(i).kind == kKey) {           // the picture that the hints of the game show for it
                list.SetItemIcons(kFirstOption + i, textures, kGadgetA, -1);
                list.FindItem(kFirstOption + i)->icons[0].buttonUse = kKeyOfRow + rowCount;
            }
            rows[rowCount++] = i;
        }
        if (page == kQuitPage) list.AddItem("No", kRefuse);
        else list.AddItem("Default", kDefaults);
    }
    if (page != kQuitPage && !isNote) list.AddItem("Done", kDone);
    if (!isList) {
        list.FindItem(kDefaults)->centerLabel = true;
        list.FindItem(kDone)->centerLabel = true;
    }

    const int entries = list.entries.GetChildCount();
    const float above = kTitleHeight + (isNote ? kNoteHeight : 0.0f);
    const float around = above + (page == kMenuPage || isNote ? 0.0f : kHelpHeight) + kHintHeight;        // the first page has no help
    const float width = isList && !isNote ? kNarrow : kWide, height = FittingHeight(around + 32.0f * entries);
    float rowHeight = 32.0f;
    if (rowHeight * entries > height - around) rowHeight = (height - around) / entries;
    const float listHeight = rowHeight * entries, listTop = above + (height - around - listHeight) * 0.5f;
    SetSize(width, height);
    SetScreenPos(0.5f, 0.5f);

    // Include the controls in the row. Only the text stops just short of the middle.
    const float listWidth = isList ? width * 0.8f : width - 48.0f;
    list.SetEntryStyle(rowHeight, -4.0f, 0.0f);
    list.SetSize(listWidth, listHeight + 10.0f);        // with its margins and a little for the rounding
    list.SetMargins(16.0f, isList ? 16.0f : listWidth * 0.5f + 4.0f, 4.0f, 4.0f);
    list.SetPos(width * 0.5f, listTop + listHeight * 0.5f);
    StyleRows(list);

    banner.Init(textures, kGadgetAudioTitle, 0, 1, 1);
    banner.SetScale(0.8f, 0.8f);
    banner.SetPivot(0.5f, 0.0f);
    banner.SetPos(width * 0.5f, 0.0f);
    banner.SetColor(1.0f, 1.0f, 1.0f, 1.0f);
    banner.SetLayer(kGadgetLayer);
    if (page != kMenuPage) banner.HideSelf();

    help.Reset();
    help.SetText("");
    help.SetTextStyle(24.0f, -4.0f, 0.5f, 0.0f, 0.0f);
    help.SetPivot(0.5f, 0.5f);
    help.SetPos(width * 0.5f, height - kHintHeight - kHelpHeight * 0.5f);
    help.SetLineGap(0.0f);
    help.SetMaxSize(0.0f, 0.0f);
    if (isNote) {
        help.SetTextStyle(28.0f, -4.0f, 0.5f, width - 48.0f, 0.0f);
        help.SetPos(width * 0.5f, kTitleHeight + kNoteHeight * 0.5f);
        help.SetLineGap(-6.0f);
        help.SetMaxSize(0.0f, kNoteHeight);
    }
    help.SetColor(1.0f, 1.0f, 1.0f, 1.0f);
    help.SetShadow(1, 0xFF, 2, 2);
    help.SetLayer(kGadgetLayer);

    hints.SetHint(0, "Move", textures, kGadgetStick);
    hints.SetHint(1, "Select", textures, kGadgetSelect);
    hints.SetHint(2, isList ? "Back" : "Cancel", textures, kGadgetBack);
    hints.SetLabelStyles(32.0f, -4.0f, 0.0f);
    hints.SetScale(1.0f, 1.0f);
    hints.SetStacked(1);
    const float middle = width * 0.5f;
    hints.SetHintOffset(0, middle - 210.0f, 3.0f);
    hints.SetHintOffset(1, middle - 65.0f, 3.0f);
    hints.SetHintOffset(2, middle + (isList ? 62.0f : 75.0f), 3.0f);

    valuesLeft = width * 0.5f + 18.0f;
    PlaceValues(valuesLeft, listTop, rowHeight);
    if (page == kQuitPage) select = kRefuse;
    if (select) list.SelectItem(select);
    if (!list.selected) list.SelectFirst();
    ShowValues();
    frame.SetLayer(kFrameLayer);
    Open(0.75f, 0);
    SetIdleAnimation(1);
    FitTallPage(*this);
}

void Place(MenuItem& item, void* textures, int image, float x, float y)
{
    item.Init(textures, image, 0, 1, 1);
    item.UseImageSize();
    item.SetPivot(0.0f, 0.5f);
    item.SetPos(x, y);
    item.SetColor(1.0f, 1.0f, 1.0f, 1.0f);
    item.SetLayer(kGadgetLayer);
}

// Gives each setting of the page what it needs and takes the pictures of an earlier page away.
void OptionsMenu::PlaceValues(float x, float top, float rowHeight)
{
    for (int n = 0; n < kMaxRows; n++) {
        ValueGadgets& v = values[n];
        for (MenuItem* item : { &v.on, &v.off, &v.less, &v.more, (MenuItem*)&v.text }) item->Clear();
        for (MenuItem& step : v.bar) step.Clear();
        if (n >= rowCount) continue;
        const float y = top + rowHeight * (n + 0.5f);
        switch (At(rows[n]).kind) {
        case kSwitch:
            Place(v.on, textures, kGadgetRumbleBoxOn, x, y);
            Place(v.off, textures, kGadgetRumbleLabelOff, x + 90.0f, y);
            break;
        case kChoice: case kKey:
            Place(v.less, textures, kGadgetArrowLeft, x, y);
            Place(v.more, textures, kGadgetArrowRight, x + kValueWidth, y);
            v.more.SetPivot(1.0f, 0.5f);
            v.less.SetScale(0.6f, 0.6f);
            v.more.SetScale(0.6f, 0.6f);
            v.text.Reset();
            v.text.SetTextStyle(rowHeight, -4.0f, 0.5f, 0.0f, 0.0f);
            v.text.SetPivot(0.5f, 0.5f);
            v.text.SetPos(x + kValueWidth * 0.5f, y);
            v.text.SetShadow(1, 0xFF, 2, 2);
            v.text.SetMaxSize(kValueWidth, 0.0f);
            v.text.SetLayer(kGadgetLayer);
            break;
        case kBar:
            for (int k = 0; k < kBarSteps; k++) {
                Place(v.bar[k], textures, kGadgetBarOn, 0.0f, y);
                v.bar[k].SetPos(x + v.bar[k].GetWidth() * k, y);
            }
            break;
        case kLink: case kAction: break;
        }
    }
}

void Write(TextItem& item, const char* text)
{
    const char* old = item.text.GetString();
    if (strcmp(old ? old : "", text)) item.SetText(text);
}

// The list gives its entries their full colour again with each picture, but not while their alpha moves. So that of a faint one moves, from kFaint to kFaint.
const float kFaint = 0.35f;
void SetFaint(TextItem& label, bool faint)
{
    UiAnimator& alpha = label.anims->color.a;           // MenuList::AddItem has made it
    if (faint == (alpha.IsRunning() != 0)) return;
    alpha.Stop();
    alpha.ClearKeys();
    if (!faint) return;
    alpha.SetKey(0.0f, kFaint);
    alpha.SetKey(1.0f, kFaint);
    alpha.Restart(1);
}

// Draws the values that hold now, also when a key or another part of the port has changed one.
void OptionsMenu::ShowValues()
{
    const int selectedId = list.GetSelectedId();
    const char* line = "";
    for (int n = 0; n < rowCount; n++) {
        const int i = rows[n];
        const bool isSelected = selectedId == kFirstOption + i, usable = IsUsable(i) && !HasToWait(i);
        const float alpha = usable ? 1.0f : kFaint;
        const Colour& c = isSelected ? kSelected : kNormal;
        ValueGadgets& v = values[n];
        if (MenuListEntry* entry = list.FindItem(kFirstOption + i)) SetFaint(entry->text, !usable);
        if (isSelected) line = HasToWait(i) ? At(i).whilePlaying : ShowsAtNextStart(i) ? "Shows the next time you start the game" : At(i).help;
        switch (At(i).kind) {
        case kSwitch:
            v.on.SetImage(IsOn(i) ? kGadgetRumbleBoxOn : kGadgetRumbleBoxOff, 0, 1, 1);
            v.off.SetImage(IsOn(i) ? kGadgetRumbleLabelOn : kGadgetRumbleLabelOff, 0, 1, 1);
            v.on.SetAlpha(alpha);
            v.off.SetAlpha(alpha);
            break;
        case kKey: Hints__SetKey(n, Get(At(i).key));      // fall through
        case kChoice:
            Write(v.text, ValueLabel(i));
            v.text.SetColor(c.r, c.g, c.b, alpha);
            v.less.SetColor(c.r, c.g, c.b, alpha);
            v.more.SetColor(c.r, c.g, c.b, alpha);
            if (isSelected && CanMove(i, -1)) v.less.ShowSelf(); else v.less.HideSelf();
            if (isSelected && CanMove(i, 1)) v.more.ShowSelf(); else v.more.HideSelf();
            break;
        case kBar:
            for (int k = 0; k < kBarSteps; k++) {
                v.bar[k].SetImage(k < BarSteps(i) ? kGadgetBarOn : kGadgetBarOff, 0, 1, 1);
                v.bar[k].SetAlpha(alpha);
            }
            break;
        case kLink: case kAction: break;
        }
    }
    if (page == kNotePage) line = LastNote().text.c_str();
    if (page == kQuitPage) line = gGame->optionsFromMainMenu ? "" : At(rows[0]).help;
    Write(help, line);
}

void OptionsMenu::Update()
{
    if (!IsOpen()) return;
    if (!fresh) PollInput();
    fresh = false;
    if (IsOpen() && TakeNote()) {
        if (IsSaying()) {
            Transition(0.2f, 0);
            ShowPage(kNotePage);
        } else if (page == kNotePage) {
            Close();
        }
    }
    if (IsOpen()) ShowValues();
}

// In a mini game for two only the player who opened the menu can use it.
void OptionsMenu::PollInput()
{
    const int level = gWorld->setup->level;
    const bool forTwo = (gLevels[level].flags & LEVEL_DINKY_GAME) && gGame->twoPlayers;
    const int pads = forTwo && level != LEVEL_D_TMPL ? 2 : 1;
    for (int i = 0; i < pads && IsOpen(); i++) {
        if ((forTwo && gGame->menuDevice != i) || !gInput->HasDevice(i) || !gInput->GetPlayerDevice(i)) continue;
        // Whoever takes the controller does not want the key any more. A press means what it always means, so a tape, on which no key is, goes the same way.
        if (MenuInput__UpPressed(i) || MenuInput__DownPressed(i) || MenuInput__CancelPressed(i) || MenuInput__SelectPressed(i)) StopListening();
        if (MenuInput__UpPressed(i)) {
            Sfx__Play2D("menu_up", 1.0f, 0, 2.0f);
            OnUp();
        }
        if (MenuInput__DownPressed(i)) {
            Sfx__Play2D("menu_down", 1.0f, 0, 0.0f);
            OnDown();
        }
        if (MenuInput__LeftPressed(i)) OnLeft();
        if (MenuInput__RightPressed(i)) OnRight();
        if (MenuInput__CancelPressed(i)) OnCancel();
        else if (MenuInput__SelectPressed(i)) OnSelect();
        PollPointer(i);
    }
}

void OptionsMenu::PollPointer(int player)
{
    if (!IsOpen() || !MenuPointer__Begin(this, player)) return;
    if (MenuPointer__PressHints(&hints) == kGadgetBack) {
        StopListening();
        OnCancel();
        return;
    }
    const bool isClick = MenuPointer__Choose(&list);
    if (isClick) StopListening();
    for (int n = 0; n < rowCount; n++) if (list.GetSelectedId() == kFirstOption + rows[n] && PointAtValue(n, isClick)) return;
    if (isClick) OnSelect();
}

// Changes the value of a row to what the pointer is at. false: that is no part of the value, or a click there does what the button for "Select" does.
bool OptionsMenu::PointAtValue(int n, bool isClick)
{
    const int i = rows[n];
    ValueGadgets& v = values[n];
    F32 x, y;
    if (!MenuPointer__Find(&frame, &x, &y, 1)) return false;
    x -= valuesLeft;
    switch (At(i).kind) {
    case kSwitch: {
        const bool atOn = MenuPointer__IsAt(&v.on), atOff = MenuPointer__IsAt(&v.off);
        if (!isClick || (!atOn && !atOff)) return false;
        if (IsOn(i) != atOn) Change(atOn ? -1 : 1, false);
        return true;
    }
    case kChoice: {
        const float arrow = v.less.GetWidth() * v.less.props.scale.x + 6.0f;
        if (!isClick || (x >= arrow && x <= kValueWidth - arrow) || x < 0.0f || x > kValueWidth) return false;
        Change(x < arrow ? -1 : 1, false);
        return true;
    }
    case kBar: {
        const float step = v.bar[0].GetWidth();
        if ((!isClick && !MenuPointer__Holds()) || x < 0.0f || x >= step * kBarSteps) return false;
        int steps = ToS32(x / step) + 1;
        if (isClick && steps == 1 && BarSteps(i) == 1) steps = 0;       // the only way to "off"
        if (!isClick && !BarSteps(i) && steps == 1) return true;        // and not back while the button of that click is still down
        const int by = steps - BarSteps(i);
        if (by && !IsUsable(i)) { if (isClick) Change(by, false); return true; }
        for (int k = 1; k < by || k < -by; k++) Try(i, by < 0 ? -1 : 1, false);
        if (by) Change(by < 0 ? -1 : 1, false);
        return true;
    }
    case kKey: case kLink: case kAction: return false;
    }
    return false;
}

void OptionsMenu::OnUp() { list.OnUp(); }
void OptionsMenu::OnDown() { list.OnDown(); }
void OptionsMenu::OnLeft() { Change(-1, false); }
void OptionsMenu::OnRight() { Change(1, false); }

// Of two buttons the left one is "on", as in the screen with sound and rumble.
void OptionsMenu::Change(int by, bool around)
{
    const int i = list.GetSelectedId() - kFirstOption;
    if (i < 0 || i >= Count() || (At(i).kind != kSwitch && At(i).kind != kChoice && At(i).kind != kBar)) return;
    if (!IsUsable(i)) Sfx__Play2D("menu_error", 1.0f, 0, 2.0f);
    else if (Try(i, by, around)) Sfx__Play2D(by < 0 ? "menu_left" : "menu_right", 1.0f, 0, 2.0f);
}

void OptionsMenu::OnSelect()
{
    const int id = list.GetSelectedId();
    switch (id) {
    case kSoundEntry:
        sMenus->entries[page] = id;
        Transition(0.2f, 0);
        gWorld->hud->audioOptions.Setup();
        Sfx__Play2D("menu_entry", 1.0f, 0, 0.0f);
        break;
    case kDefaults:
        TryDefaults(page);
        break;
    case kDone:
        Keep();
        Close();
        break;
    case kRefuse:
        Close();
        break;
    default:
        if (page == kMenuPage) {
            sMenus->entries[page] = id;
            Transition(0.2f, 0);
            ShowPage(Page(id - kFirstPage));
        } else if (page == kQuitPage) {
            Act(id - kFirstOption);
        } else switch (At(id - kFirstOption).kind) {
        case kLink:
            Keep();
            sMenus->entries[page] = id;
            Transition(0.2f, 0);
            ShowPage(At(id - kFirstOption).to);
            break;
        case kKey:
            ListenForKey(id - kFirstOption);
            Sfx__Play2D("menu_entry", 1.0f, 0, 0.0f);
            break;
        case kSwitch: case kChoice: Change(1, true); break;
        case kAction:
            if (HasToWait(id - kFirstOption)) {
                Sfx__Play2D("menu_error", 1.0f, 0, 2.0f);
                break;
            }
            Keep();                         // what it says takes the place of this page
            sMenus->entries[page] = id;
            Act(id - kFirstOption);
            break;
        case kBar: break;
        }
        break;
    }
}

// The values from before the page was opened come back.
void OptionsMenu::OnCancel()
{
    Forget();
    Close();
}

// From a page to the first one, from there to where "Options" was chosen.
void OptionsMenu::Close()
{
    Transition(0.2f, 0);
    if (sMenus->isOnlyQuestion && gWorld->setup->state == SETUP_TITLE) {
        InputDevice__ClearPresses(gInput->GetPlayerDevice(0));
        gInput->ResetPlayers();                     // whoever presses START first plays
        TitleScreen__ShowLogo(1);
    } else if (page != kMenuPage && !sMenus->isOnlyQuestion) {
        const Page from = page == kButtonKeysPage || page == kStickKeysPage || page == kViewKeysPage ? kControlsPage : page == kNotePage ? kGamePage : kMenuPage;
        DropNote();
        ShowPage(from, sMenus->entries[from]);
    } else if (gGame->optionsFromMainMenu) {
        gGame->menuScreen = kScreenMain;
        gWorld->mainMenu->Setup();
        if (sMenus->isOnlyQuestion) {       // after "No" the light stays on "Quit Game"
            gWorld->mainMenu->list.MarkUnchanged();
            gWorld->mainMenu->list.selected = gWorld->mainMenu->list.GetItem(5);
            gWorld->mainMenu->SelectionChanged();
        }
    } else {
        gWorld->hud->OpenPauseList();
    }
}
}

static OptionsMenu* OpenMenu()
{
    if (sMenus) for (OptionsMenu& menu : sMenus->menus) if (menu.IsOpen()) return &menu;
    return 0;
}
MenuPanel* options::OpenPanel() { return OpenMenu(); }
int options::OpenPage() { return OpenMenu() ? OpenMenu()->page : -1; }
MenuList* options::OpenList() { return OpenMenu() ? &OpenMenu()->list : 0; }

static void MakeMenus()
{
    if (!sMenus) {
        printf("The Options menu has:");
        for (int i = 0; i < Count(); i++) if (IsProvided(i)) printf(" %s", At(i).key);
        printf("\n");
        sMenus = new Menus();
        for (OptionsMenu& menu : sMenus->menus) gWorld->hud->AddChild(&menu);
    }
    memset(sMenus->entries, 0, sizeof(sMenus->entries));
    sMenus->isOnlyQuestion = false;
}

extern "C" {
int OptionsMenu__Open()
{
    if (!PagesShown()) return 0;
    MakeMenus();
    sMenus->current ^= 1;
    sMenus->menus[sMenus->current].Show(kMenuPage, 0);
    return 1;
}

int OptionsMenu__HasPages() { return PagesShown(); }

// Sound and Rumble has one row per player. Give the list the width of the controls and centre each one on its label.
// LayoutBars sets the offsets again whenever a volume changes, so keep the alignment in the position.
void OptionsMenu__PlaceSound(AudioOptionsMenu* menu, int players)
{
    if (players == 2) menu->SetHeight(kHigh);
    FitTallPage(*menu);
    MenuList& list = menu->list;
    const float top = menu->frame.title.lineHeight;
    list.SetSize(menu->GetWidth() - 24.0f, menu->GetHeight() - top - menu->marginBottom);
    list.SetMargins(32.0f, list.GetWidth() * 0.5f + 8.0f, 4.0f, 4.0f);
    list.SetPos(menu->GetWidth() * 0.5f, top + list.GetHeight() * 0.5f);
    StyleRows(list);

    const float first = list.props.pos.y - (list.entries.GetChildCount() - 1) * 0.5f * list.entryHeight;
    const auto align = [&](MenuItem& item, int row) {
        item.SetPivot(0.0f, 0.5f);
        item.SetPos(0.0f, first + row * list.entryHeight - item.props.offset.y);
    };
    align(menu->stereo, 0);
    align(menu->mono, 0);
    for (int i = 0; i < AudioOptionsMenu::kBars; i++) {
        align(menu->soundOn[i], 1);
        align(menu->soundOff[i], 1);
        align(menu->musicOn[i], 2);
        align(menu->musicOff[i], 2);
    }
    for (int j = 0; j < players; j++) {
        align(menu->rumbleBoxes[j], 3 + j);
        align(menu->rumbleLabels[j], 3 + j);
    }
}

int OptionsMenu__CanQuit() { return PagesShown() && HasSettings(kQuitPage); }
int OptionsMenu__AskToQuit()
{
    if (!OptionsMenu__CanQuit()) return 0;
    MakeMenus();
    sMenus->isOnlyQuestion = true;
    gGame->optionsFromMainMenu = 1;
    ShowPage(kQuitPage);
    return 1;
}
int OptionsMenu__IsAsking() { return OpenMenu() && sMenus->isOnlyQuestion && gWorld->setup->state == SETUP_TITLE; }

int OptionsMenu__Return()
{
    if (!PagesShown() || !sMenus) return 0;
    ShowPage(kMenuPage, sMenus->entries[kMenuPage]);
    return 1;
}

void OptionsMenu__Delete()
{
    StopListening();
    DropNote();
    delete sMenus;
    sMenus = 0;
}
}
