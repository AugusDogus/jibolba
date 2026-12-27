// Opens the menus and the displays of a level one after the other, moves through them and draws them, without a window. What the random input of
// level_run does not reach: pause menu, options, controls, alchemy cards, warp dialog, hints, memory card messages, main menu, the displays of the
// Dinky games, the debug menu, and widgets that no level shows. The sanitizers judge; the checks here are for values that they cannot see.
//   menu_run IMAGE LEVEL [--heap-fill BYTE]
#include "port/game_new.h"      // first: objects made here are deleted by the game
#include "game/functions.h"
#include "game/avatar.h"
#include "game/dinky_hud.h"
#include "game/engine.h"
#include "game/events.h"
#include "game/files.h"
#include "game/game_mgr.h"
#include "game/level.h"
#include "game/main_menu.h"
#include "game/save.h"
#include "game/world.h"
#include "data/heap.h"
#include "probe/unit_order.h"
#include "sdk/dvd.h"
#include "sdk/os_thread.h"
#include "sdk/pad.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern "C" {
extern S32 gSkipTitle;
extern S32 gFinalFightRunning;
extern const char* kHintTexts[HintTable::kNumHints];
extern void* gProgressMeterTextures;
extern void* gSplitScreenBorderTextures;
extern void* gDinkyMenuTextures;
extern void* gControllerTextures;
extern void* gDinkyHudTextures;
extern DinkyMenu* gDinkyMenu;
void AlchemyCard__MarkFound(int card);
void MemoryCardMenu__OnResult(int result, void* arg);
}

namespace {
int sFailures = 0;
#define CHECK(condition) do { if (!(condition)) { printf("wrong: %s, line %d\n", #condition, __LINE__); sFailures++; } } while (0)

void Step(const char* name) { printf("-- %s\n", name); }

enum { kOurWorld = 12345 };       // in a member that nothing reads: the next world may lie at the same address
PadState sPad;          // the controller in the first port

// Pictures in which the buttons are held at first and let go then.
void Frames(int n, int buttons = 0, int stickX = 0, int stickY = 0)
{
    PadState& pad = sPad;
    for (int i = 0; i < n; i++) {
        pad.button = i < 2 ? buttons : 0;
        pad.stickX = i < 2 ? stickX : 0;
        pad.stickY = i < 2 ? stickY : 0;
        gEngine->RunFrame();
        if (!gWorld || gWorld->unk_3900 != kOurWorld) { printf("wrong: the level has ended, and with it everything that is open\n"); _exit(1); }
    }
}

enum { kPadA = 0x100, kPadB = 0x200, kPadX = 0x400, kPadY = 0x800, kPadStart = 0x1000 };

void Pads()
{
    Step("pause menu by the pad");
    Frames(40);
    Frames(20, kPadStart);
    printf("   open: %d\n", gWorld->hud->pauseList.IsOpen());
    for (int i = 0; i < 8; i++) Frames(6, 0, 0, i & 1 ? 100 : -100);
    Frames(20, kPadStart);
    gWorld->hud->OnResult(0x100);
    Frames(20);
}

void Pause()
{
    PauseMenu* hud = gWorld->hud;
    Step("pause menu and its questions");
    for (int ended = 0; ended < 2; ended++) {
        hud->levelEnded = ended;
        hud->BuildPauseMenu();
        hud->OpenPauseList();
        Frames(10);
        for (int i = 0; i < 8; i++) { hud->pauseList.OnDown(); Frames(2); }
        for (int i = 0; i < 8; i++) { hud->pauseList.OnUp(); Frames(2); }
        hud->ClosePauseList();
        Frames(20);
    }
    hud->levelEnded = 0;
    static const int kQuestions[] = { 0x17E, 0x17C, 0x110, 0x112, 0x104, 0x101, 0x115 };     // each asks something, 0x106 is "No"
    for (int id : kQuestions) {
        hud->OnResult(id);
        Frames(8);
        CHECK(hud->optionsList.IsOpen());
        hud->OnResult(0x106);
        Frames(8);
        hud->ClosePauseList();
    }
    hud->OpenMessage("Title", "A text that is longer than one line of the box and has to be broken somewhere.", "One", "Two", 0x16E, 0x16E,
        PauseMenu__ResultCallback, 0, 0);
    Frames(30);
    hud->OnResult(0x16E);
    hud->ShowAutosaveDisabled();
    Frames(10);
    hud->messageBox.Init(hud->textures, 9, 0, 1, 1);
    hud->messageBox.Open(0.1f, 0);
    hud->messageBox.SetMessage(GetDiscErrorText(16));
    Frames(20);
    hud->messageBox.Transition(0.1f, 0);
    hud->OnResult(0x100);
    Frames(20);

    Step("display of the level");
    for (int force = 0; force < 2; force++) { hud->ShowHealth(force); Frames(5); }
    hud->holdTime = 0.2f;
    for (int i = 0; i < 20; i++) { hud->UpdateStatusUnlessCutscene(); Frames(1); }
    hud->HideStatusDisplay();
    hud->ShowHelpIcon(); Frames(20); hud->HideHelpIcon();
    hud->ShowObjectiveCompleted(); hud->ShowBonusUnlocked(); Frames(30);
    hud->FadeTint(0.1f, 1.0f, 0.0f, 0.0f, 0.5f); Frames(10); hud->FadeTint(0.1f, 0.0f, 0.0f, 0.0f, 0.0f); Frames(10);
    ScrollingBanner__Start(&gWorld->banner);
    Frames(10);
    gWorld->banner.showTime = 0.0f; Frames(30);
    gWorld->banner.hideTime = 0.0f; Frames(30);
    ScrollingBanner__Stop(&gWorld->banner);
}

void Options()
{
    PauseMenu* hud = gWorld->hud;
    Step("options and controls");
    for (int leave = 0; leave < 2; leave++) {
        hud->BuildPauseMenu();
        hud->OnResult(0x10D);
        AudioOptionsMenu& options = hud->audioOptions;
        CHECK(options.IsOpen());
        Frames(30);
        for (int i = 0; i < 8; i++) {
            for (int k = 0; k < 12; k++) options.OnLeft();
            Frames(2);
            for (int k = 0; k < 12; k++) options.OnRight();
            Frames(2);
            options.OnDown();
        }
        CHECK(options.soundVolume == 1.0f && options.musicVolume == 1.0f);
        options.list.SelectItem(0x106);
        options.OnSelect();
        CHECK(options.soundVolume == 0.7f);
        Frames(5);
        options.list.SelectItem(0x80000001);
        if (leave) options.OnCancel(); else options.OnSelect();
        Frames(20);
        CHECK(!options.IsOpen());
        hud->ClosePauseList();
    }
    hud->controlInfo.LoadTextures("shell\\gadgets.dbl");
    int level = gWorld->setup->level;
    for (int i = 0; i <= LEVEL_FINAL; i++) {            // every level has its own list
        gWorld->setup->level = i;
        hud->controlInfo.Setup();
        hud->controlInfo.Draw();
        MenuItem__DrawQueued();
        hud->controlInfo.OnCancel();
    }
    gWorld->setup->level = level;
    hud->controlInfo.Setup();
    Frames(30);
    hud->controlInfo.OnCancel();
    hud->ClosePauseList();
    hud->OnResult(0x100);
    Frames(20);
}

// Hears of the things that a mixed card unlocks; the event carries the name.
struct UnlockListener : EventHandler {
    int heard = 0;
    void HandleEvent(int id, void* data, CActor*) override
    {
        if ((id & 0xFFFF) != 0x150) return;
        CHECK(strncmp((const char*)data, "Unlockable", 10) == 0);
        heard++;
    }
};

void Alchemy()
{
    Step("alchemy cards");
    CHECK(!gWorld->hud->alchemy.messageShown && gWorld->hud->alchemy.messageTime == 0.0f);      // never opened yet
    CWorld__ShowAlchemyCards(gWorld, 1);
    AlchemyCardMenu& cards = gWorld->hud->alchemy;
    CHECK(cards.IsOpen());
    CAvatar* player = gWorld->GetPlayer(0);
    Frames(20);
    for (int i = 0; i < 32; i++) { cards.OnRight(); Frames(1); }
    for (int i = 0; i < 32; i++) { cards.OnLeft(); Frames(1); }
    cards.OnHelp(); Frames(10); cards.OnHelp();
    cards.OnRight(); cards.OnSelect(); Frames(3); cards.DismissMessage();       // not found yet
    for (int i = 0; i < 30; i++) AlchemyCard__MarkFound(i);
    cards.Setup();
    cards.Open();
    cards.OnRight(); cards.OnSelect(); Frames(3); cards.DismissMessage();       // not enough
    for (int item = 15; item < 18; item++) player->inventory->slots[item].amount = 9000.0f;
    CHECK(cards.GetOwnedCount(0) == 9000 && cards.GetOwnedCount(2) == 9000 && cards.CanMix(0));
    cards.selection = 0; cards.FindSelectedCard(); cards.Refresh();
    cards.OnSelect();                                                           // by hand
    CHECK(cards.mixing);
    for (int i = 0; i < 3; i++) { for (int k = 0; k < 9; k++) cards.OnUp(); cards.OnDown(); cards.OnRight(); Frames(1); }
    CHECK(cards.amounts[0] == 8 && cards.amounts[1] == 8 && cards.amounts[2] == 8);
    cards.OnSelect(); Frames(3); cards.OnBack(); cards.OnBack();
    cards.amounts[0] = 8; cards.amounts[1] = 2; cards.amounts[2] = 5;            // the second card
    cards.MixAmounts(); Frames(3); cards.DismissMessage();
    cards.MixAmounts(); Frames(3); cards.DismissMessage();                      // is mixed now
    UnlockListener listener;
    CEventDispatcher__Register(&gEvents, &listener, EVENT_TO_AVATARS);
    for (int i = 0; i < 30; i++) {
        cards.selection = 1; cards.FindSelectedCard(); cards.MixSelectedCard();
        cards.NumberCards(); Frames(1); cards.DismissMessage();
    }
    CEventDispatcher__Unregister(&gEvents, &listener);
    CHECK(listener.heard == 3);
    cards.UpdateMixedCards();
    cards.CountMessageDown(10.0f);
    int onePlayer, twoPlayers;
    CHECK(DinkyTemple__IsLevelUnlocked(LEVEL_D_FLEA, &onePlayer, &twoPlayers) && onePlayer);
    CHECK(DinkyTemple__IsCharacterUnlocked(1) && DinkyTemple__IsCharacterUnlocked(7));
    CHECK(CPersistentData__GetInt(&gGame->persistentData, "UnlockableParticle"));
    CWorld__ShowAlchemyCards(gWorld, 0);
    gWorld->hud->messageOpen = 0;
    CWorld__SetPaused(gWorld, 0, 0, 1);
    Frames(20);
}

void HintsAndWarps()
{
    PauseMenu* hud = gWorld->hud;
    Step("hints");
    for (int i = 0; i < HintTable::kNumHints; i++) {
        if (!kHintTexts[i]) continue;
        PauseMenu__OpenHintBox(hud, kHintTexts[i]);
        Frames(3);
    }
    PauseMenu__OpenHintBox(hud, "^ * + @ { } [ ] buttons");
    CHECK(hud->hintBox.FindItem(0)->icons[0].props.image == kGadgetY && hud->hintBox.FindItem(3)->icons[0].props.image == kGadgetX);
    Frames(5);
    char text[200];
    memset(text, 'a', sizeof(text)); text[60] = ' '; text[120] = '+'; text[199] = 0;
    PauseMenu__OpenHintBox(hud, text);          // a button behind the place that the console has for the text
    Frames(5);
    hud->CloseHintBox();
    Frames(5);

    Step("warp dialog");
    PauseMenu__OpenWarpDialog(hud, 0);
    Frames(10);
    hud->CloseWarpDialog();
    static const char* const kKeys[] = { "shrine1", "shrine2", "shrine3" };
    for (int i = 0; i < 3; i++) PersistentData__SetValue(&gGame->persistentData, "warp", kKeys[i], LEVEL_ST1D1 + i, WARP_SHRINE);
    PauseMenu__OpenWarpDialog(hud, 0);
    CHECK(hud->warpCount >= 3 && hud->warps[2]);
    for (int i = 0; i < 4; i++) Frames(6, 0, 0, -100);
    hud->CloseWarpDialog();
    Frames(20);
}

void Cards()
{
    Step("memory card messages");
    MemoryCardMenu* menus[3] = { new LoadGameMenu, new SaveGameMenu, new MemoryCardBootCheck };
    for (int m = 0; m < 3; m++) {
        MemoryCardMenu* menu = menus[m];
        menu->Setup();
        for (int adventure = 0; adventure < 2; adventure++) {
            gWorld->isNewAdventure = adventure;
            for (int status = -1; status < 16; status++) {
                menu->ShowCardStatus(status);
                for (int i = 0; i < 6; i++) { menu->errorList.OnDown(); menu->Draw(); Frames(1); }
            }
        }
        gWorld->isNewAdventure = 0;
        menu->ShowAccessing(); menu->Draw(); Frames(3);
        menu->ShowStatus("Title", "Text"); menu->Draw(); Frames(3);
        menu->errorList.Transition(0.0f, 0);
        menu->AskFormat(); menu->Draw(); Frames(3); menu->confirmList.Transition(0.0f, 0);
        menu->AskDelete(); menu->Draw(); Frames(3); menu->confirmList.Transition(0.0f, 0);
        menu->games.Setup(m != 1, 0);           // saving never offers "New Game"
        menu->games.SetTitle("Games");
        for (int i = 0; i < 5; i++) {
            menu->games.games.OnDown();
            menu->DescribeGame();
            menu->Draw(); Frames(2);
            Frames(1, kPadY); menu->Draw(); Frames(3);      // asks whether to delete the game, or does nothing for "New Game"
        }
    }
    Step("memory card tasks");              // without a card
    for (int m = 0; m < 3; m++) {
        MemoryCardMenu* menu = menus[m];
        for (MenuPanel* panel : { (MenuPanel*)&menu->games, (MenuPanel*)&menu->confirmList, (MenuPanel*)&menu->errorList }) panel->Transition(0.0f, 0);
        gWorld->autosaving = 0;             // as CWorld__OpenSaveMenu does
        menu->StartFirstAction();
        CHECK(menu->task != 0);
        for (int i = 0; i < 300 && !menu->errorList.IsOpen(); i++) { menu->Draw(); Frames(1); }
        CHECK(menu->errorList.IsOpen() && strstr(menu->errorList.message.GetText(), "No Memory Card"));
        for (int i = 0; i < 10; i++) { menu->Draw(); Frames(1); }
        CHECK(!menu->task);
    }
    MemoryCardBootCheck* boot = (MemoryCardBootCheck*)menus[2];
    MemoryCardMenu__OnResult(kContinueWithoutSave, boot);
    for (int i = 0; i < 60 && !boot->done; i++) { boot->Draw(); Frames(1); }
    CHECK(boot->done);
    for (int m = 0; m < 3; m++) delete menus[m];
    Frames(5);
}

// The elements of the display that the level did not make itself.
struct OwnElements {
    DinkyHudElement* before[10];
    OwnElements() { memcpy(before, gDinkyHudElements, sizeof(before)); }
    ~OwnElements() { for (int i = 0; i < 10; i++) if (gDinkyHudElements[i] && gDinkyHudElements[i] != before[i]) DinkyHud__Remove(i); }
};

void Dinky()
{
    void* meters = (void*)dblLoad("worlds\\d_phnx\\meters.dbl", 0, 0);
    if (!meters) return;                // only the Dinky games have it
    Step("displays of the Dinky games");
    for (int i = 0; i < 20 && gDinkyStartUpMenuShown; i++) Frames(6, kPadA);
    CHECK(!gDinkyStartUpMenuShown);
    if (!gDinkyHudTextures) gDinkyHudTextures = meters;
    if (!gProgressMeterTextures) gProgressMeterTextures = meters;
    if (!gSplitScreenBorderTextures) gSplitScreenBorderTextures = meters;
    {
        OwnElements own;
        new DinkyCountDown(1, 0);
        DinkyTimeLimit* limit = new DinkyTimeLimit(5, 1);
        DinkyTime* time = new DinkyTime(0);
        new DinkyMessage("Message", 320, 220, 0xFF1010FF, 2.0f, 0.5f);
        Frames(100);
        CHECK(fabsf(limit->GetTime() + time->GetTime() - 6.0f) < 0.01f);
        limit->time = 0.9f;             // rings the bell; the end itself would make the script of the level clear the display
        limit->Update();
        CHECK(strcmp(limit->text->GetText(), "Time: 00:00") == 0);
        limit->time = 125.5f;
        limit->Update();
        CHECK(strcmp(limit->text->GetText(), "Time: 02:05") == 0);
        Frames(100);
        CWorld__SetPaused(gWorld, 0, 0, 1);
    }
    {
        OwnElements own;
        new DinkyScore(0, 32, 32, 1.0f, 0xFF7F00FF, 100);
        DinkyScoreWithIcon* icon = new DinkyScoreWithIcon(1, 55, 40, 1.0f, 0x00FF00FF);
        icon->textures = meters;
        icon->MakeIcon(0);
        DinkyLap* lap = new DinkyLap(32, 190, 0xFF7F00FF, 3, 1.0f);
        DinkyGoingWrongWay* wrongWay = new DinkyGoingWrongWay(320, 120, 0xFF2020FF, 1.5f);
        for (int i = 0; i < 200; i++) {
            if (i % 20 == 0) { gDinkyScores[0] += 10.0f; gDinkyScores[1] += 1.0f; }
            DinkyLap__SetLap(lap, i / 50);
            DinkyGoingWrongWay__SetWrongWay(wrongWay, i < 100, 0.05f);
            Frames(1);
        }
        CHECK(strcmp(lap->text->GetText(), "Lap: 3 / 3") == 0);
        icon->pulseTime = gTime.dt * 0.5f;      // a pulse that has just ended has a brightness below 0
        icon->Update();
    }
    gDinkyScores[0] = gDinkyScores[1] = 0.0f;

    DinkyProgressMeters* progress = new DinkyProgressMeters;
    DinkySplitScreenBorder* border = new DinkySplitScreenBorder;
    for (int i = 0; i < 10; i++) { progress->progress[0] = i * 0.1f; progress->Update(); border->Update(); Frames(1); }
    border->Hide();
    delete progress;
    delete border;

    if (!gDinkyMenuTextures) gDinkyMenuTextures = (void*)dblLoad("fluff\\dinkymenus_GCN.dbl", 0, 0);
    if (!gControllerTextures) gControllerTextures = (void*)dblLoad("fluff\\gcCtrl_FrogDerby.dbl", 0, 0);
    for (int menu = 3; menu < 26; menu++) {
        while (DinkyMenu__ShowNextPage(menu)) Frames(1);
        CHECK(DinkyMenu__IsOpen());
        DinkyMenu__Close();
    }
    { OwnElements own; new DinkyStartUpMenu(5, 1); for (int i = 0; i < 8; i++) Frames(6, kPadA); }
    CWorld__SetPaused(gWorld, 0, 0, 1);

    Step("meters");
    int level = gWorld->setup->level;
    static const int kFights[] = { LEVEL_D_PHNX, LEVEL_D_DART, LEVEL_D_FRENZY };
    for (int fight : kFights) {
        gWorld->setup->level = fight;
        DinkMeters* fightMeters = new DinkMeters;
        fightMeters->textures = meters;
        DinkMeters__CreateFight(fightMeters);
        DinkMeters__SetUpWinnerTexts(fightMeters);
        for (int i = 0; i < 12; i++) { fightMeters->meters[i % 2].value = i < 8 ? 1.0f : 0.0f; DinkMeters__UpdateFight(fightMeters); }
        if (fight == LEVEL_D_PHNX) for (int i = 0; i < 5; i++) DinkMeters__SetCells(fightMeters, i % 5, i % 3, i & 1);
        for (int i = 0; i < 3; i++) DinkMeters__ShowWinner(fightMeters, 1 + (i & 1));
        gWorld->setup->level = level; Frames(2); gWorld->setup->level = fight;
        delete fightMeters;
    }
    gWorld->setup->level = level;
    HudMeter* bar = new HudMeter;
    bar->textures = meters;
    bar->Setup(0, 300.0f, 20.0f, 1.0f, 1.0f);
    for (int i = 0; i < 20; i++) { bar->value = i < 10 ? 1.0f : 0.0f; bar->Update(); }
    delete bar;
    ItemDisplay__LoadMeterSprites("fluff\\snowsprites_GCN.dbl");
    for (int player = 0; player < 2; player++) {
        BoardMeter__Create(player);
        CatapultBar__Create(player);
        for (int i = 0; i <= 10; i++) {
            if (player < (int)gWorld->numPlayers) { BoardMeter__Update(i * 0.1f, player, 0.0f, 0.0f); CatapultBar__Update(i * 0.1f, player, 0.0f, 0.0f); }
            Frames(1);
        }
        BoardMeter__Destroy(player);
        CatapultBar__Destroy(player);
    }
    CAvatar* tak = gWorld->GetPlayer(0);
    for (int icon = -1; icon < 0x19; icon++) {
        ItemDisplay__ShowIcon(tak, 0, icon, icon + 2, icon & 1);
        if (icon >= 0) ItemDisplay__ShowPicture(tak, 0, icon, 3, "Message", icon & 1);
        Frames(2);
    }
    Frames(120);
    ItemDisplay__ShowIcon(tak, 0, -1, 0, 0);
}

void Main()
{
    Step("title and main menu");
    PauseMenu* hud = gWorld->hud;
    Frames(20);
    if (hud->titleScreen) {
        hud->titleScreen->ShowTitle(); Frames(10);
        hud->titleScreen->HideTitle(); Frames(30);
        MenuPage* page = hud->titleScreen;
        page->ShowMessage("Message", 0.5f, 0.5f); Frames(5); page->HideMessage();
        page->SetupCaption(); page->ShowCaption("Caption", 0.5f, 1.0f, 1.0f, 1.0f, 1.0f); Frames(40);
        page->SetupMeter(0); page->SetMeterIcon(0); page->SetMeter(0.5f); Frames(10);
        for (int i = 1; i < 4; i++) { page->SetupIcon(i, 0); page->SetIcon(i - 1, 0, i); }
        Frames(5);
    }
    if (!gWorld->mainMenu) CWorld__SetupMainMenu(gWorld);
    MainMenu* menu = gWorld->mainMenu;
    CHECK(menu != 0);
    if (!menu) return;
    gWorld->setup->state = SETUP_MAIN_MENU;
    for (int unlocked = 0; unlocked < 2; unlocked++) {
        gGame->unlockExtras = unlocked;
        for (int screen = 0; screen <= kScreenArtAndMusic; screen++) {
            gGame->menuScreen = screen;
            menu->Setup();
            CHECK(menu->list.CountChildren() >= 3 || screen == kScreenExtras);
            Frames(12);
            for (int i = 0; i < 6; i++) { menu->OnDown(); Frames(1); if (screen == kScreenArtAndMusic) for (int k = 0; k < 35; k++) { menu->OnRight(); } Frames(1); }
            for (int i = 0; i < 6; i++) { menu->OnUp(); Frames(1); menu->OnLeft(); Frames(1); menu->OnRight(); Frames(1); }
            menu->Hide();
            Frames(15);
        }
    }
    gGame->unlockExtras = 0;
    gGame->menuScreen = kScreenArtAndMusic;
    menu->Setup();
    menu->OnCancel();
    CHECK(gGame->menuScreen == kScreenExtras);
    gGame->menuScreen = kScreenMain;
    menu->Setup();
    Frames(20);
}

int sValue = 0;
void SetValue(int arg) { sValue = arg; }
void Count() { sValue++; }
void Callback(int a, int b) { sValue = a * 100 + b; }

void DebugMenus()
{
    Step("debug menu and overlay");
    DebugOverlay* overlay = new DebugOverlay;
    overlay->Setup();
    overlay->showCamera = 0;
    gWorld->showHeap = 0;
    overlay->ToggleAll();
    for (int i = 0; i < 3; i++) { overlay->SetLogLine(i, "log"); overlay->Draw(); Frames(1); }
    CHECK(strncmp(overlay->statLines[2].GetText(), "Strips/Plys/APPS/PPS:", 21) == 0 && strlen(overlay->statLines[2].GetText()) < 60);
    gWorld->showHeap = 1;
    overlay->Draw(); Frames(1);
    gWorld->showHeap = 0;
    overlay->ToggleFps(); overlay->TogglePos(); overlay->ToggleAll(); overlay->Draw(); Frames(1);
    DebugMenu& menu = overlay->menu;
    U8 u8 = 3; S8 s8 = -3; U16 u16 = 300; S16 s16 = -300; U32 u32 = 70000; S32 s32 = -70000; F32 f32 = 0.5f; S32 on = 1;
    menu.AddU8Item("u8", &u8); menu.AddS8Item("s8", &s8); menu.AddU16Item("u16", &u16); menu.AddS16Item("s16", &s16);
    menu.AddU32Item("u32", &u32); menu.AddS32Item("s32", &s32); menu.AddFloatItem("f32", &f32); menu.AddBoolItem("on", &on);
    menu.AddFunctionItem("function", Count);
    menu.AddFunctionWithArgItem("argument", SetValue, 7);
    menu.AddCallbackItem("callback", 3, Callback, 4);
    menu.BeginSubmenu(); menu.AddItem("sub b"); menu.AddItem("sub a"); menu.EndSubmenu();
    for (int i = 0; i < 12; i++) menu.AddItem("more");         // more entries than rows
    CHECK(strcmp(((BaseMenu*)menu.GetChildAt(1))->GetColumnText(1), "-3") == 0 && strcmp(((BaseMenu*)menu.GetChildAt(5))->GetColumnText(1), "-70000") == 0);
    menu.Show();
    for (int i = 0; i < 24; i++) {
        menu.Draw(); Frames(1);
        BaseMenu* item = menu.GetFocus();
        if (i == 6) { menu.Confirm(); menu.FocusChild(); menu.FocusChild(); menu.FocusParent(); menu.Confirm(); }
        else if (i >= 7 && i < 11 && item) menu.Confirm();
        menu.FocusNext();
        menu.Draw();
    }
    CHECK(f32 > 0.54f && f32 < 0.56f);
    CHECK(sValue == 304);
    menu.FocusRoot();
    menu.FocusPrev();
    menu.SortByColumn(0);
    menu.Draw(); Frames(1);
    menu.Hide();
    delete overlay;
}

void Widgets()
{
    Step("widgets that no level shows");
    void* gadgets = gWorld->hud->textures;
    UnusedStatusScreen* status = new UnusedStatusScreen;
    status->Init(gadgets, 0, 0, 1, 1); status->Draw(); Frames(2);
    delete status;

    TextItem* text = new TextItem;
    text->SetText("A text with several words \256 and \222 signs\nthat is wrapped, shadowed, twisted and cut into pieces.");
    text->SetPos(320.0f, 200.0f); text->SetPivot(0.5f, 0.5f); text->SetWrapWidth(200.0f); text->SetJustify(0.5f); text->EnableShadow();
    CHECK(text->GetTextWidth() > 50.0f && text->GetTextWidth() < 260.0f && text->GetTextHeight() > 60.0f);
    text->Draw(); Frames(2);
    text->SetSubdivision(3); text->Draw(); Frames(2);
    text->SetEffect(new TwirlTextEffect(0.5f, 0.5f, 0.5f, 60.0f, 0.0f, 1));
    text->Draw(); Frames(2); text->SetText("short"); text->Draw(); Frames(2);
    text->SetCellWidth(20.0f); text->SetMaxSize(40.0f, 10.0f); text->Draw(); Frames(2);
    TextItem* copy = new TextItem;
    copy->CopyText(text); copy->Draw(); Frames(1);
    CHECK(strcmp(copy->GetText(), "short") == 0);
    delete copy;
    delete text;

    MenuItem* item = new MenuItem;
    item->Init(gadgets, kGadgetA, 0, 1, 1);
    CHECK(item->props.imageWidth > 0 && item->props.imageHeight > 0);
    item->EnableShadow(); item->SetRotation(30.0f); item->SetPos(100.0f, 100.0f); item->Draw(); Frames(1);
    item->SetClipRect(0.1f, 0.1f, 0.9f, 0.9f);
    for (int i = 0; i < 60; i++) { item->SetImage(i, 0, 1, 1); item->Draw(); Frames(1); }
    item->SetImage(kNoImage, 0, 1, 1); item->Draw(); Frames(1);
    F32 l, t, r, b; item->GetTreeBounds(&l, &t, &r, &b); CHECK(l < r && t < b);
    item->SetColorPacked(0x102030FF); CHECK(item->GetRed() < item->GetGreen() && item->GetGreen() < item->GetBlue() && item->GetAlpha() == 1.0f);
    delete item;

    static const float kSizes[][2] = { { 1.0f, 1.0f }, { 60.0f, 60.0f }, { 320.0f, 256.0f }, { 640.0f, 480.0f }, { 900.0f, 1200.0f } };
    MessagePanel* panel = new MessagePanel;
    panel->Init(gadgets, kGadgetPanel, 0, 1, 1); panel->SetMessage("Message"); panel->SetButton("Button", gadgets, kGadgetA); panel->Open(0.1f, 1);
    for (const auto& size : kSizes) { panel->SetSize(size[0], size[1]); panel->Draw(); Frames(3); }
    panel->SetIdleAnimation(1); panel->Draw(); Frames(10); panel->SetIdleAnimation(0); panel->Transition(0.1f, 1);
    for (int i = 0; i < 20; i++) { panel->Draw(); Frames(1); }
    delete panel;

    MenuList* list = new MenuList;
    list->Init(gadgets, kGadgetPanel, 0, 1, 1); list->SetMessage("Message");
    for (int i = 0; i < 25; i++) list->AddItem("Entry", 1 + i);
    list->scrollBar.Setup(gadgets, 1, 2, 3, 0.0f, 0.0f, 16.0f, 100.0f, 4);
    list->Open(0.0f, 0);
    for (int columns = 1; columns < 4; columns++) {
        list->SetColumnCount(columns);
        for (int i = 0; i < 27; i++) { list->OnDown(); list->Draw(); Frames(1); }
        list->SetCenterSelected(columns == 2);
        for (int i = 0; i < 5; i++) { list->OnUp(); list->Draw(); Frames(1); }
    }
    CHECK(list->FindItem(25) && !list->FindItem(26));
    list->RemoveItem(3); list->SelectLast(); CHECK(list->GetSelectedId() == 25); list->SelectItem(99); CHECK(list->GetSelectedId() == 0);
    list->ClearItems(); list->Draw(); Frames(1);
    delete list;

    ItemSelector* selector = new ItemSelector;
    selector->Init(0, gadgets, 0);
    for (int i = 0; i < 3; i++) {
        ItemSelectorEntry* entry = new ItemSelectorEntry;
        entry->id = i; entry->enabled = i != 1; entry->text.SetText("Entry"); selector->AddChild(entry);
    }
    selector->SelectItem(0); selector->Open(0, 0.2f); selector->Draw(); Frames(3); selector->OnDown(); selector->Draw(); Frames(3);
    selector->SetIdleAnimation(1); selector->Draw(); Frames(3); selector->Close(0, 0.1f); Frames(10);
    while (selector->GetFirstChild()) delete selector->GetFirstChild();
    delete selector;

    TextRowTree* rows = new TextRowTree;
    rows->current = &rows->root; rows->lastRow = 0; rows->lastId = 0;
    rows->AddRow("one"); rows->EnterLastRow(); rows->LeaveRow(); rows->AddRow("two"); rows->Draw();
    CHECK(rows->root.GetChildCount() == 2);
    delete rows;
}
}

int main(int argc, char** argv)
{
    UnitOrder__Check();
    if (argc != 3 && !(argc == 5 && !strcmp(argv[3], "--heap-fill"))) { fprintf(stderr, "usage: menu_run IMAGE LEVEL [--heap-fill BYTE]\n"); _exit(2); }
    if (argc == 5) gHeapFill = atoi(argv[4]);
    setvbuf(stdout, 0, _IONBF, 0);
    Disc__Open(argv[1]);
    gSkipTitle = 1;
    gPadSource = [](PadState* pads) { Pads__SetIdle(pads); pads[0] = sPad; };
    static const char* sLevel = argv[2];
    GameEnd end = Threads__Run([] {
        static char name[] = "tak2";
        char* arguments[] = { name, 0 };
        EngineBase__InitializeSystem(gEngine, 1, arguments);
        gEngine->Init("");
        gLevelRequest.level = CGameMgr__FindLevel(gGame, sLevel);
        gGame->setup.state = SETUP_LEVEL;
        int level = gLevelRequest.level;
        gGame->SetMode(CGameMgr::kLevel);
        CWorld* world = (CWorld*)gGame->nextState;
        world->Init();
        gGame->nextState = 0;
        gGame->state = world;
        world->unk_3900 = kOurWorld;
        if (level == LEVEL_INTRO) Main();
        else { Pads(); Pause(); Options(); Alchemy(); HintsAndWarps(); }
        Cards();
        if (level != LEVEL_INTRO) Dinky();
        DebugMenus();
        Widgets();
        Step("reset to the menu of the console");
        SaveGameMenu* menu = new SaveGameMenu;
        menu->ResetToConsoleMenu();
    });
    CHECK(end == GameEnd::kConsoleMenu);
    printf("%s\n", sFailures ? "checks failed" : "finished");
    _exit(sFailures != 0);          // the game never destroys its global objects
}
