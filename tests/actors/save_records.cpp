#include "tests/actors/save_records.h"
#include "game/functions.h"
#include "game/actor_mgr.h"
#include "game/script.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

int SaveRecords__Test()
{
    std::vector<CActor*> actors;
    for (ActorListNode* node = gActorMgr->all.head; node; node = node->next)
        if (!node->actor->dying && IsType(node->actor, kClass_Simple)) actors.push_back(node->actor);
    int faults = 0, bytes = 0, kept = 0;
    for (CActor* actor : actors) {
        int size = actor->GetSaveSize();
        unsigned char* first = (unsigned char*)malloc(size);
        unsigned char* second = (unsigned char*)malloc(size);
        memset(first, 0, size);
        memset(second, 0, size);
        Vec3f pos = actor->pos;
        int saved = actor->SaveRestore(first, 1);
        if (saved != size) { printf("save: %s %s asks for %d bytes and says that it wrote %d\n", actor->GetTypeName(), actor->ts->actorInfo.name, size, saved); faults++; }
        bool scripted = AnimScript__GetPreRestoreEntryPoint(actor->ts, TS_THREAD_AI) != -1 || AnimScript__GetPostRestoreEntryPoint(actor->ts, TS_THREAD_AI) != -1;
        actor->pos.Zero();
        actor->SaveRestore(first, 0);
        if (!scripted && memcmp(&pos, &actor->pos, sizeof(pos))) { printf("save: %s %s is at another place after it was restored\n", actor->GetTypeName(), actor->ts->actorInfo.name); faults++; }
        // Its script may change an actor that is restored, so a record that differs is only counted.
        if (actor->GetSaveSize() == size) { actor->SaveRestore(second, 1); kept += !memcmp(first, second, size); }
        bytes += size;
        free(first);
        free(second);
    }
    printf("save: %d actors, %d bytes, %d records the same after restoring, %d faults\n", (int)actors.size(), bytes, kept, faults);
    return faults;
}
