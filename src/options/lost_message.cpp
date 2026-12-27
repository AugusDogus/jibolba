#include "port/game_new.h"      // first: the message lies in the game's heap, like the menus
#include "game/functions.h"
#include "game/level.h"
#include "game/menu.h"
#include "game/world.h"
#include "lost_message.h"

namespace {
enum { kBackLayer = 0xE000, kTextLayer = 0xF000 };       // above the menus, below the black of a fade

struct Message {
    MenuItem back;
    TextItem title, text;
};
Message* sMessage;

void Place(TextItem& item, float height, float y)
{
    item.SetTextStyle(height, -4.0f, 0.5f, 0.0f, 0.0f);
    item.SetPivot(0.5f, 0.5f);
    item.SetScreenPos(0.5f, y);
    item.SetMaxSize(GetScreenWidthF() * 0.92f, 0.0f);
    item.SetShadow(1, 0xFF, 2, 2);
    item.SetLayer(kTextLayer);
}

// A dark bar like that of the hints, at the other end of the screen.
void Make()
{
    PauseMenu& hud = *gWorld->hud;
    sMessage = new Message;
    hud.AddChild(&sMessage->back);
    hud.AddChild(&sMessage->title);
    hud.AddChild(&sMessage->text);
    MenuItem& back = sMessage->back;
    back.Init(hud.textures, kNoImage, 0, 1, 1);
    back.SetSize(GetScreenWidthF(), GetScreenHeightF() * 0.16f);
    back.SetPivot(0.5f, 0.0f);
    back.SetScreenPos(0.5f, 0.0f);
    back.SetColor(0.0f, 0.0f, 0.0f, 0.7f);
    back.SetLayer(kBackLayer);
    Place(sMessage->title, 32.0f, 0.055f);
    Place(sMessage->text, 24.0f, 0.115f);
    sMessage->title.SetColor(1.0f, 0.75f, 0.3f, 1.0f);
    sMessage->text.SetColor(1.0f, 1.0f, 1.0f, 1.0f);
}
}

void lost_message::Show(const char* title, const char* text)
{
    if (!sMessage) Make();
    sMessage->title.SetText(title);
    sMessage->text.SetText(text);
}

void lost_message::Delete()
{
    delete sMessage;
    sMessage = 0;
}
