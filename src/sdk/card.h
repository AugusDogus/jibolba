#pragma once
// The memory card in slot A: a file on the host with the bytes of a card (card_image.h), as Dolphin and the older app have them too. Slot B is always empty.
//
// The file always holds a whole card. What the game writes is kept in memory until its save is complete; then the new card is written beside the old file and takes its
// place in one step. If the program or the system stops before that, the old card is still there. An error on the way is one of the game's own card errors.
#include <string>
#include <vector>

constexpr char kCardFileName[] = "MemoryCardA.USA.raw";      // the usual name of the file, the one that Dolphin and the older app give to it

// Puts the card into the slot. A file that does not exist is made with the first save; its folder has to be there. A file that is no card, or a damaged one, is a card
// that the game offers to format. Returns a sentence for the player and leaves the slot empty if the file cannot be read or written, else "".
std::string Card__Insert(const std::string& path);
void Card__Remove();
// Copies a save out of a .gci file (Dolphin, card readers) onto the card in the slot. Returns a sentence for the player, or "".
std::string Card__Import(const std::string& gciPath);
std::string Card__ImportBytes(const std::vector<unsigned char>& gci);      // the same with what is in the file; the sentence only says why not
