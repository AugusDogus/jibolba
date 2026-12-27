#include "shortcuts.h"
#include "options/options.h"
#include <SDL3/SDL_events.h>
#include <string.h>

void Shortcuts__OnEvent(const SDL_Event& event)
{
    if (event.type != SDL_EVENT_KEY_DOWN || event.key.repeat || event.key.scancode != SDL_SCANCODE_F9) return;
    if (strcmp(options::Get("style"), "original")) options::Set("style", "original");
    else if (!options::Set("style", "own")) options::Set("style", "enhanced");
}
