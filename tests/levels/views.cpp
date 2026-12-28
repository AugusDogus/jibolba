#include "views.h"
#include "game/functions.h"
#include "game/avatar.h"
#include "game/camera.h"
#include "game/game_mgr.h"
#include "game/level.h"
#include "game/world.h"
#include "port/mouse_look.h"
#include <set>
#include <stdio.h>
#include <utility>

namespace {
enum { kEveryLevel = -1 };
const struct { int level, camera; const char* why; } kFixed[] = {
    { kEveryLevel, kSpectatorCam, "it watches him fall out of the level" },
    { kEveryLevel, kPathCam, "a flight over the level, which takes the controls away. Only the scenes that input.cpp starts in the middle of one give them back" },
    { LEVEL_DRMTWR, kSpectatorCam, "he runs around the Dream Guardian, who has to be in the picture: the camera is on the other side of him" },
    { LEVEL_DRMFORT, kSpectatorCam, "the last fight in the dream, one room that is seen as a whole" },
    { LEVEL_ST1RR1, kFlexibleCam, "a river: what comes next has to be seen, and the raft goes there by itself" },
    { LEVEL_ST1RR2, kFlexibleCam, "a river" },
    { LEVEL_ST2RR3, kFlexibleCam, "a river" },
    { LEVEL_ANMLPZZL, kFlexibleCam, "he flies in the wind along a path" },
    { LEVEL_D_KUALIFIER, kFlexibleCam, "a river" },
    { LEVEL_D_KRASHKOURSE, kFlexibleCam, "a river" },
    { LEVEL_PLNTRM1A, kUserCam, "the barrel courses: it stands where the barrels can be seen, between walls" },
    { LEVEL_PLNTRM1A, kStickCam, "the lifts before a rock: it would end between him and the next pillar" },
    { LEVEL_PLNTRM1B, kUserCam, "a ledge with a wall at his back" },
    { LEVEL_D_SNOW, kBoardCam, "a race down a slope" },
    { LEVEL_D_SANDAIR, kBoardCam, "a race down a slope" },
    { LEVEL_D_SNOWTRICK, kBoardCam, "a race down a slope" },
    { LEVEL_D_VINE, kStickCam, "he climbs up a wall" },
    { LEVEL_D_DART, kSpectatorCam, "one field that is seen as a whole" },
    { LEVEL_D_MUMMY, kSpectatorCam, "one field for two players" },
    { LEVEL_D_HEAD, kSpectatorCam, "one field for two players" },
    { LEVEL_D_FRENZY, kSpectatorCam, "one field for two players" },
    { LEVEL_D_TENNIS, kSpectatorCam, "one field for two players" },
};
}

void Views__Check(int picture)
{
    static std::set<std::pair<int, int>> told;
    if (!gWorld || !gWorld->players[0] || !gWorld->players[0]->camera || gWorld->setup->state != SETUP_LEVEL) return;
    CAvatar* player = gWorld->players[0];
    if (!CAvatar__IsControlEnabled(player) || !player->input->map || gWorld->hud->messageOpen || gGame->cutscenePlayer->IsRunning() || MouseLook__TurnsView(0)) return;
    const int level = gWorld->setup->level, camera = player->camera->stack.CurrentId();
    for (const auto& f : kFixed) if ((f.level == level || f.level == kEveryLevel) && f.camera == camera) return;
    if (told.insert({ level, camera }).second)
        printf("held %d: in %s camera %d has the view while the player can act (mode %d), and tests/levels/views.cpp does not say why\n", picture, gLevels[level].name, camera, (int)player->mode);
}
