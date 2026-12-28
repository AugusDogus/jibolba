#pragma once
// How a player's session went, for the log: a line for each minute, one for each stretch in which something was wrong, and one for all of it at the end.
namespace player_log {
void Start();           // the game begins
void Retrace();         // at each one, of the player's game
void End();             // while window and sound are still open
}
