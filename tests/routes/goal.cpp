#include "goal.h"
#include "game/functions.h"
#include "game/actor_base.h"
#include "game/avatar.h"
#include "game/game_mgr.h"
#include "game/world.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

bool Goal__Parse(const std::vector<std::string>& w, size_t& i, Goal& g)
{
    memset(&g, 0, sizeof g);
    size_t left = i < w.size() ? w.size() - i - 1 : 0;
    if (i >= w.size()) return false;
    std::string kind = w[i];
    auto number = [&](size_t n) { return (float)atof(w[i + n].c_str()); };
    auto isNumber = [&](size_t n) { if (n > left) return false; char* end; strtod(w[i + n].c_str(), &end); return !*end; };
    auto mode = [&] { g.number = atoi(w[i + 1].c_str()); size_t dot = w[i + 1].find('.'); g.state = dot == std::string::npos ? -1 : atoi(w[i + 1].c_str() + dot + 1); };
    auto name = [&](size_t n) { snprintf(g.name, sizeof g.name, "%s", w[i + n].c_str()); };
    if (kind == "near" && left >= 4) {
        g.kind = Goal::kNear;
        g.at = Vec3f(number(1), number(2), number(3));
        g.radius = number(4);
        g.height = isNumber(5) ? number(5) : 2.0f;
        i += isNumber(5) ? 6 : 5;
    } else if (kind == "level" && left >= 1) {
        g.kind = Goal::kLevel;
        g.number = CGameMgr__FindLevel(gGame, w[i + 1].c_str());
        if (g.number < 0) return false;
        i += 2;
    } else if ((kind == "mode" || kind == "notmode") && left >= 1) { g.kind = kind == "mode" ? Goal::kMode : Goal::kNotMode; mode(); i += 2; }
    else if (kind == "guise" && left >= 1) { g.kind = Goal::kGuise; g.number = (int)number(1); i += 2; }
    else if (kind == "hand" && left >= 1) { g.kind = Goal::kHand; g.number = (int)number(1); i += 2; }
    else if (kind == "item" && left >= 2) { g.kind = Goal::kItem; g.number = (int)number(1); g.value = number(2); i += 3; }
    else if (kind == "juju" && left >= 1) { g.kind = Goal::kJuju; g.value = number(1); i += 2; }
    else if (kind == "above" && left >= 1) { g.kind = Goal::kAbove; g.value = number(1); i += 2; }
    else if (kind == "gone" && left >= 1) { g.kind = Goal::kGone; name(1); i += 2; }
    else if (kind == "beaten" && left >= 1) { g.kind = Goal::kBeaten; name(1); i += 2; }
    else if (kind == "there" && left >= 1) { g.kind = Goal::kThere; name(1); i += 2; }
    else if (kind == "moved" && left >= 2) {
        g.kind = Goal::kMoved;
        name(1);
        g.value = number(2);
        CActor* a = Player__FindActor(g.name);
        if (!a) return false;
        g.at = a->pos;
        i += 3;
    } else if (kind == "close" && left >= 3) {
        g.kind = Goal::kPlace;
        name(1);
        snprintf(g.other, sizeof g.other, "%s", w[i + 2].c_str());
        g.value = number(3);
        i += 4;
    } else if (kind == "at" && left >= 4) {
        g.kind = Goal::kAt;
        name(1);
        g.at = Vec3f(number(2), 0.0f, number(3));
        g.radius = number(4);
        i += 5;
    } else if (kind == "data" && left >= 2) { g.kind = Goal::kData; name(1); g.number = (int)number(2); i += 3; }
    else if (kind == "control") { g.kind = Goal::kControl; i++; }
    else if (kind == "scene") { g.kind = Goal::kScene; i++; }
    else return false;
    return true;
}

bool Goal__Reached(const Goal& g, const PlayerView& p)
{
    if (g.kind == Goal::kLevel) return p.level == g.number && p.there;
    if (!p.there) return false;
    CActor* a;
    switch (g.kind) {
    case Goal::kNear: return (p.ground || (p.mode != AVATAR_MODE_ROAM && p.mode != AVATAR_MODE_LEDGE)) && hypotf(p.pos.x - g.at.x, p.pos.z - g.at.z) <= g.radius && fabsf(p.pos.y - g.at.y) <= g.height;
    case Goal::kMode: return p.mode == g.number && (g.state < 0 || p.state == g.state);
    case Goal::kNotMode: return !(p.mode == g.number && (g.state < 0 || p.state == g.state));
    case Goal::kGuise: return p.guise == g.number;
    case Goal::kHand: return p.hand == g.number;
    case Goal::kItem: return gWorld->players[0]->inventory->slots[g.number].amount >= g.value;
    case Goal::kJuju: return p.juju >= g.value;
    case Goal::kAbove: return p.pos.y >= g.value;
    case Goal::kControl: return p.control;
    case Goal::kScene: return Player__InScene();
    case Goal::kGone: return !Player__FindActor(g.name);
    case Goal::kBeaten: return !Player__Foes(g.name).nearest;
    case Goal::kThere: return Player__FindActor(g.name) != 0;
    case Goal::kMoved:
        a = Player__FindActor(g.name);
        return !a || hypotf(hypotf(a->pos.x - g.at.x, a->pos.z - g.at.z), a->pos.y - g.at.y) >= g.value;
    case Goal::kAt: a = Player__FindActor(g.name); return a && hypotf(a->pos.x - g.at.x, a->pos.z - g.at.z) <= g.radius;
    case Goal::kPlace: {
        a = Player__FindActor(g.name);
        CActor* b = Player__FindActor(g.other);
        return a && b && hypotf(a->pos.x - b->pos.x, a->pos.z - b->pos.z) <= g.value;
    }
    case Goal::kData:
        for (int i = 0; i < gGame->persistentData.count; i++) {
            const PersistentEntry& e = gGame->persistentData.entries[i];
            if (!strcasecmp(e.name, g.name) && e.value == g.number) return true;
        }
        return false;
    default: return false;
    }
}
