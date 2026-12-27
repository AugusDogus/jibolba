// The files that are part of the console's program: they come from the main.dol of the player's disc.
#include "game/functions.h"
#include "game/data/built_in_files.h"
#include "dvd.h"
#include <stdint.h>

extern "C" {
U8 kKaravanDatabase[sizeof(PackedKaravanDatabase)] __attribute__((aligned(32)));
U8 kKaravanFont[sizeof(FontFile)] __attribute__((aligned(32)));
U8 kSaveIcon[sizeof(SaveBannerFile)] __attribute__((aligned(32)));
}
static_assert(sizeof(PackedKaravanDatabase) == 0x4C84 && sizeof(FontFile) == 0x1C14 && sizeof(SaveBannerFile) == 0x1460);

static uint64_t Hash(const std::vector<unsigned char>& data)     // FNV-1a
{
    uint64_t hash = 0xCBF29CE484222325ull;
    for (unsigned char c : data) hash = (hash ^ c) * 0x100000001B3ull;
    return hash;
}

std::string Program__TakeFiles()
{
    static const struct { unsigned address; U8* to; unsigned size; uint64_t hash; } kFiles[] = {
        { 0x80391720, kKaravanDatabase, sizeof(kKaravanDatabase), 0xBEF83912A7D0B5D3ull },
        { 0x803963C0, kKaravanFont, sizeof(kKaravanFont), 0x7D72D5CEF13828CAull },
        { 0x80397FE0, kSaveIcon, sizeof(kSaveIcon), 0xB833558261916157ull },
    };
    for (const auto& file : kFiles) {
        std::vector<unsigned char> data = Disc__ReadProgram(file.address, file.size);
        if (data.empty() || Hash(data) != file.hash) return " is damaged or was changed: the font and the pictures in its main.dol are not those of the game. Copy it again.";
        memcpy(file.to, data.data(), file.size);
    }
    return "";
}
