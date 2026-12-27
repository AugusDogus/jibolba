#pragma once
union SDL_Event;

// Keys that change a setting without the menu: F9 changes between the original look and the player's. For window::OnEvent.
void Shortcuts__OnEvent(const SDL_Event& event);
