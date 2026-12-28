// The pointer of a mouse in the menus, for the host only.
//
// Each menu asks in its own input function what the pointer has done (port/menu_pointer.h) and then calls what its buttons call. A place is looked up in the matrix with
// which a thing was drawn last, so it is right where the player has seen it, also while a window rocks. The pointer counts only when it moves or clicks: when it rests, the
// keys and the wheel move the selection as without it. A tape has all that it does, in the units of the menus, so neither the window nor the shape of the picture matters
// for a run.
#include "game/functions.h"
#include "game/effect.h"
#include "game/engine.h"
#include "game/level.h"
#include "game/menu.h"
#include "game/script.h"
#include "game/world.h"
#include "port/menu_pointer.h"

extern "C" int MenuInput__IsEnabled();

namespace {
const int kOpens = 400;                 // milliseconds. A second click right behind the first one was meant for the menu before
const float kNear = 5.0f;               // around a button

int sPicture;                           // counts them
F32 sX, sY;                             // where the pointer was last
int sIsUsed;                            // the last thing that somebody did was with it
const void* sWindow;                    // that called Begin last, and in which picture, and for how long it has done so
int sBegunIn = -10, sBegunFor;
int sHasMoved;                          // in this picture, or while the window opened
int sHasClicked;
enum { kTemplePlayers, kTempleMode, kTempleWins, kTempleCharacter, kTempleGame };        // the steps of the temple's script
// The figure that is chosen in the first three steps, 0 to 2, or -1.
int TempleChoice(int step)
{
    if (step == kTemplePlayers) return gGame->twoPlayers ? 2 : 0;
    if (step == kTempleMode) return gGame->dinkyTemple->roundPlay ? 0 : 2;
    if (step != kTempleWins) return -1;
    const S32 kWins = 0xE57FB02B;       // the hash of the variable's name, which is nowhere
    const ts_Thread* script = gWorld->script->script.threads[TS_THREAD_AI];
    for (U32 i = 0; i < script->script->varCount; i++) {
        S32 wins;
        memcpy(&wins, &script->vars[i], sizeof wins);
        if (script->script->vars[i].nameHash == kWins) return wins == 3 ? 0 : wins == 7 ? 2 : 1;
    }
    return -1;
}

const TextItem* sLit;                   // only compared, it may be gone

// How visible the parents of an item leave it, 0 to 1.
float Visibility(const MenuItem* item)
{
    float alpha = 1.0f;
    for (; item; item = item->parent) alpha *= item->props.treeColor.a;
    return alpha;
}
int IsSeen(const MenuItem* item) { return item->props.visible && item->props.color.a > 0.0f && Visibility(item) > 0.0f; }

int IsAtLabel(TextItem* label)
{
    F32 x, y;
    if (!IsSeen(label) || !label->text.GetLength() || !MenuPointer__Find(label, &x, &y)) return 0;
    TextBounds b;
    label->GetTextBounds(&b);
    const float narrower = label->maxWidth != 0.0f && b.width > label->maxWidth ? label->maxWidth / b.width : 1.0f;
    return x >= b.left * narrower - kNear && x <= b.right * narrower + kNear && y >= b.top - kNear && y <= b.bottom + kNear;
}
}

extern "C" {
void MenuPointer__OnPicture()
{
    sPicture++;
    sLit = 0;
    const PadPoint& p = gPadPoint;
    sHasMoved = (p.did & (PadPoint::kMoved | PadPoint::kClicked)) != 0;
    sHasClicked = (p.did & PadPoint::kClicked) != 0;
    if (p.did) {
        sX = p.x * (1.0f / 16);
        sY = p.y * (1.0f / 16);
        sIsUsed = 1;
    } else if (gEngine->pads[p.port].button) sIsUsed = 0;
}

int MenuPointer__IsShown() { return sPicture - sBegunIn <= 2; }
int MenuPointer__IsLit(const TextItem* text) { return text == sLit; }

int MenuPointer__Begin(const void* window, int player)
{
    static int moved;
    if (window != sWindow || sPicture - sBegunIn > 1) {
        sWindow = window;
        sBegunFor = 0;
        moved = 0;
    }
    if (sBegunIn != sPicture) sBegunFor += gTime.delta;
    sBegunIn = sPicture;
    if (gPadPoint.port != player || !MenuInput__IsEnabled()) return 0;
    if (sBegunFor < kOpens) {
        moved |= sHasMoved && !sHasClicked;     // a double click leaves "No" selected in the question behind it
        return 0;
    }
    sHasMoved |= moved && sIsUsed;
    moved = 0;
    return sIsUsed;
}

int MenuPointer__HasMoved() { return sHasMoved; }
int MenuPointer__TakeClick()
{
    const int has = sHasClicked;
    sHasClicked = 0;
    return has;
}
int MenuPointer__Holds() { return (gPadPoint.did & PadPoint::kHeld) != 0; }

int MenuPointer__Find(MenuItem* item, F32* x, F32* y)
{
    const F32 (*m)[4] = item->props.matrix.m;
    const float size = m[0][0] * m[1][1] - m[0][1] * m[1][0];
    if (!(size > 1e-4f || size < -1e-4f)) return 0;
    float right = sX;
    if (item->wideFlags & kQuadMirrored) {              // beside the 4:3 screen a wider picture shows its mirror image
        const float width = GetScreenWidthF();
        if (right < 0.0f) right = -right;
        else if (right > width) right = 2.0f * width - right;
    }
    right -= m[3][0];
    const float down = sY - m[3][1];
    *x = (right * m[1][1] - down * m[1][0]) / size;
    *y = (down * m[0][0] - right * m[0][1]) / size;
    return 1;
}

int MenuPointer__IsAt(MenuItem* item)
{
    F32 x, y;
    if (!IsSeen(item) || !MenuPointer__Find(item, &x, &y)) return 0;
    const float width = item->props.width ? item->props.width : (float)item->props.imageWidth, height = item->props.height ? item->props.height : (float)item->props.imageHeight;
    return x >= -kNear && x <= width + kNear && y >= -kNear && y <= height + kNear;
}

int MenuPointer__Choose(MenuList* list, float right)
{
    F32 x, y;
    if (!sHasMoved || (MenuPointer__Holds() && !sHasClicked) || !MenuPointer__Find(&list->frame, &x, &y)) return 0;       // while a bar is pulled no other row is meant
    const float margin = right == 0.0f ? 12.0f : 0.0f;
    if (right == 0.0f) right = list->frame.props.width;
    if (x < margin || x > right - margin) return 0;
    for (MenuListEntry* entry = (MenuListEntry*)list->entries.GetFirstChild(); entry; entry = (MenuListEntry*)entry->GetNext()) {
        const MenuItem& text = entry->text;
        if (text.props.treeColor.a == 0.0f) continue;                           // there is no room for it now
        const float away = y - text.props.pos.y - text.props.offset.y;
        if (away < -0.5f * list->entryHeight || away >= 0.5f * list->entryHeight) continue;
        if (entry != list->selected) {
            list->previous = list->selected;
            list->selected = entry;
            list->SelectionChanged();
            Sfx__Play2D("menu_down", 1.0f, 0, 0.0f);
        }
        // On the console the bar of the list of saved games is never seen: it was set up before there was a font. Without it one hardly sees which game is meant.
        if (list->showHighlight && !list->highlight.props.textures) list->ShowHighlight(1);
        return MenuPointer__TakeClick();
    }
    return 0;
}

int MenuPointer__Press(MenuItem* icon, TextItem* label)
{
    if (!(icon && MenuPointer__IsAt(icon)) && !(label && IsAtLabel(label))) return 0;
    sLit = label;
    return MenuPointer__TakeClick();
}

int MenuPointer__PressHint(ButtonHint* hint)
{
    const int image = hint->icon.props.image;
    if (!hint->icon.props.textures || image < kGadgetStick || image > kGadgetControlStick) return 0;
    return MenuPointer__Press(&hint->icon, &hint->label) ? image : 0;
}

int MenuPointer__PressHints(ButtonHintBar* hints)
{
    for (int i = 0; i < ButtonHintBar::kHints; i++) {
        ButtonHint& hint = hints->hints[i];
        if (hint.icon.props.image == kGadgetStick || hint.icon.props.image == kGadgetSelect) continue;
        if (const int image = MenuPointer__PressHint(&hint)) return image;
    }
    return 0;
}

int MenuPointer__Poll(MenuList* list, int player)
{
    if (!list->IsOpen() || !MenuPointer__Begin(list, player)) return 0;
    if (MenuPointer__Choose(list, 0.0f)) return kGadgetSelect;
    return MenuPointer__PressHints(&list->hints);
}

// The amounts go on while the button is held at an arrow, as they do with the stick, but faster, because there may be hundreds.
int MenuPointer__PollAlchemy(AlchemyCardMenu* menu, int player)
{
    static int held;                    // milliseconds until the next step
    if (!menu->IsOpen() || !MenuPointer__Begin(menu, player)) return 0;
    if (MenuPointer__Press(&menu->backIcon, &menu->backLabel)) return kGadgetY;
    if (MenuPointer__Press(&menu->helpIcon, &menu->helpLabel)) return kGadgetX;
    if (menu->messageShown) return !MenuPointer__TakeClick() ? 0 : menu->helpShown ? kGadgetX : kGadgetSelect;      // any click closes it
    if (MenuPointer__Press(&menu->selectIcon, &menu->selectLabel)) return kGadgetSelect;
    if (!menu->mixing) {
        if (MenuPointer__Press(&menu->prevArrow, &menu->prevLabel)) menu->OnLeft();
        if (MenuPointer__Press(&menu->nextArrow, &menu->nextLabel)) menu->OnRight();
        return 0;
    }
    const int isUp = MenuPointer__IsAt(&menu->upArrow), isDown = MenuPointer__IsAt(&menu->downArrow);
    if (isUp || isDown) {
        int step = MenuPointer__TakeClick();
        if (step) held = 500;
        else if (MenuPointer__Holds() && (held -= gTime.delta) <= 0) {
            step = 1;
            held = 60;
        }
        if (step && isUp) menu->OnUp();
        else if (step) menu->OnDown();
        return 0;
    }
    if (MenuPointer__Press(&menu->leftArrow, 0)) menu->OnLeft();
    if (MenuPointer__Press(&menu->rightArrow, 0)) menu->OnRight();
    MenuItem* const icons[3] = { &menu->neededIcon2, &menu->neededIcon1, &menu->neededIcon0 };
    for (int i = 0; i < 3; i++) {
        if (menu->ingredient == i || !MenuPointer__Press(icons[i], 0)) continue;
        menu->ingredient = i;
        Sfx__Play2D("menu_right", 1.0f, 0, 0.0f);
        menu->Refresh();
    }
    return 0;
}

int MenuPointer__PollWarp(PauseMenu* menu, int player)
{
    if (!menu->warpDialog.isOpen || !MenuPointer__Begin(&menu->warpDialog, player)) return 0;
    for (int i = menu->warpCount > 1 ? 0 : 1; i < 3; i++)
        if (const int image = MenuPointer__PressHint(&menu->warpDialog.buttons[i])) return image;
    return 0;
}

int MenuPointer__PollTemple(int player, int step)
{
    static int wanted = -1;             // the figure
    static int chooses;                 // it was clicked at
    static int waits;                   // pictures until the script has surely moved the choice by one
    DinkyTemple* temple = gGame->dinkyTemple;
    if (!temple->backText || !MenuPointer__Begin(temple, player)) {
        wanted = -1;
        return 0;
    }
    if (waits) waits--;
    if (MenuPointer__Press(temple->backIcon, temple->backText)) return kGadgetY;
    if (MenuPointer__Press(temple->nextIcon, temple->nextText)) return kGadgetA;
    if (MenuPointer__Press(temple->helpIcon, temple->helpText)) return kGadgetX;
    if (temple->arrows[0]->props.visible) {
        if (MenuPointer__Press(temple->arrows[0], 0)) temple->OnLeft(player);
        if (MenuPointer__Press(temple->arrows[1], 0)) temple->OnRight(player);
        if (step == kTempleGame && MenuPointer__Press(0, temple->gameName)) return kGadgetA;
        return 0;
    }
    const int now = TempleChoice(step);
    if (now < 0) return 0;
    if (sHasMoved) {
        // Three figures stand side by side; where there are two things to choose from, they belong to the outer ones.
        const float kFigures[3] = { 213.0f, 322.0f, 432.0f };
        wanted = -1;
        for (int i = 0; i < 3; i++) if ((i != 1 || step == kTempleWins) && sX > kFigures[i] - 52.0f && sX < kFigures[i] + 52.0f && sY > 110.0f && sY < 305.0f) wanted = i;
        chooses = MenuPointer__TakeClick();
    }
    if (wanted < 0 || waits) return 0;
    if (wanted == now) {
        wanted = -1;
        return chooses ? kGadgetA : 0;
    }
    if (wanted < now) temple->OnLeft(player);
    else temple->OnRight(player);
    waits = 3;
    return 0;
}

void MenuPointer__ShowTempleArrows(int step)
{
    static int wasUsed;
    DinkyTemple* temple = gGame->dinkyTemple;
    if (!temple->arrows[0]) return;
    if (sIsUsed || wasUsed) {           // these are only drawn when the script changes them, and not when they are lit
        TextItem* const labels[] = { temple->backText, temple->nextText, temple->helpText, temple->gameName };
        for (TextItem* label : labels) if (label->props.visible) label->Draw();
    }
    wasUsed = sIsUsed;
    const PauseMenu& hud = *gWorld->hud;
    const int isShown = sIsUsed && !temple->controlsLocked && !hud.messageOpen && (step == kTempleCharacter || (step == kTempleGame && !temple->roundPlay));
    for (int i = 0; i < 2; i++) {
        MenuItem* arrow = temple->arrows[i];
        const float size = isShown && MenuPointer__IsAt(arrow) ? 1.25f : 1.0f;
        if (arrow->props.visible == isShown && arrow->props.scale.x == size) continue;
        arrow->SetScale(size, size);
        if (isShown) arrow->Show();
        else arrow->Hide();
        arrow->Draw();
    }
}
}
