#pragma once
#include "game/level.h"
#include <string>
#include <string_view>

namespace gx_scenery {
// The rock and its flying pieces share a texture. Gyre Mountain also
// reuses the purple pieces' names for the blue ones, so check both.
inline std::string Geode(std::string_view name, std::string_view paint, int positions, int level)
{
    const bool rift = level == LEVEL_ST2RWA || level == LEVEL_ST2RWB || level == LEVEL_ST2RWC;
    const char* blue = rift ? "geode_dream" : "geode_cobalt";
    if (positions == 73) {
        if (name == "ALCHMY_Crystal10Shape" && paint == "geode.tga") return "geode_lake";
        if (name == "geode_purpleShape" && paint == "geode_purple.tga") return "geode_plum";
        if ((name == "geode_blueShape" || name == "dream_geode1Shape") && paint == "geode_blue.tga")
            return blue;
        if ((name == "geode_purple_ntmareShape" || name == "geode_purple_ntmare19Shape") &&
            paint == "geode_purple_nightmare.tga") return "geode_night";
        return {};
    }

    // Only the eight named fragments follow the shatter animation.
    // Loose shards, mineral pickups and freestanding veins stay with the game.
    constexpr std::string_view suffix = "Shape";
    if (name.size() <= suffix.size() || !name.ends_with(suffix)) return {};
    name.remove_suffix(suffix.size());
    const char piece = name.back();
    if (piece < '0' || piece > '7') return {};
    name.remove_suffix(1);
    std::string id;
    if (name == "crystal_pc" && paint == "geode.tga") id = "geode_lake";
    if (name == "geodeP_nm_pc" && paint == "geode_purple_nightmare.tga") id = "geode_night";
    if (name == "geodeP_pc" || name == "geodeB_pc" || name == "PurpleGeode_geodeP_pc") {
        if (paint == "geode_purple.tga") id = "geode_plum";
        if (paint == "geode_blue.tga") id = blue;
    }
    if (!id.empty()) {
        id += '_';
        id += piece;
    }
    return id;
}
}
