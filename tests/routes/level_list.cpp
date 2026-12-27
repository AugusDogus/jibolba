#include "level_list.h"
#include "game/functions.h"
#include "game/actor.h"
#include "game/actor_mgr.h"
#include "game/files.h"
#include "game/script.h"
#include "game/simple.h"
#include "game/enemy_class.h"
#include "game/fighter.h"
#include "game/entity.h"
#include "game/exploder.h"
#include "game/rope.h"
#include "game/game_mgr.h"
#include "game/avatar.h"
#include "game/world.h"
#include "player.h"
#include <algorithm>
#include <math.h>
#include <set>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

std::map<U32, std::string> gNames;

namespace {
std::string FileName(const char* path)
{
    std::string name = path;
    size_t slash = name.find_last_of("/\\");
    if (slash != std::string::npos) name.erase(0, slash + 1);
    return name;
}

void WriteScript(const std::string& path, const ts_Script* s)
{
    FILE* f = fopen(path.c_str(), "w");
    if (!f) return;
    fprintf(f, "labels %d\n", s->labelText != 0);
    for (int i = 0; i < s->importCount; i++) fprintf(f, "import %08x\n", (U32)s->imports[i].nameHash);
    for (U32 i = 0; i < s->varCount; i++) {
        const ts_VarDef& v = s->vars[i];
        U32 bits;
        memcpy(&bits, &v.initial, 4);
        if (v.type >= TS_STRING && v.type <= TS_HEAP_STRING && bits) fprintf(f, "var %08x %d \"%s\"\n", (U32)v.nameHash, v.type, PORT_PTR(char, (S32)bits));
        else fprintf(f, "var %08x %d %08x\n", (U32)v.nameHash, v.type, bits);
    }
    for (U32 i = 0; i < s->stringCount; i++) {
        fprintf(f, "string ");
        for (const char* c = PORT_PTR(char, s->strings[i]); *c; c++) (unsigned char)*c < 32 ? fprintf(f, "\\x%02x", *c) : fputc(*c, f);
        fputc('\n', f);
    }
    fprintf(f, "code\n");
    for (U32 i = 0; i < s->codeSize / 4; i++) fprintf(f, "%08x%c", (U32)s->code[i], i % 16 == 15 ? '\n' : ' ');
    fclose(f);
}

const char* ScriptName(const ts_Script* script)
{
    for (DatabaseObjectEntry* o = gDatabase.objects.head; o; o = o->next)
        if (o->kind == kObjectAnimScript && o->object == script)
            for (DatabaseRecord* r = o->records.head; r; r = r->next)
                if (r->type == kRecordName) return r->data;
    return "?";
}
}

void LevelList__Write(const std::string& dir)
{
    if (FILE* f = fopen((dir + "/actors.txt").c_str(), "w")) {
        for (ActorListNode* n = gActorMgr->all.head; n; n = n->next) {
            CActor* a = n->actor;
            fprintf(f, "%d\t%s\t%s\t%s\t%.2f %.2f %.2f", a->serial, a->GetTypeName(), IsType(a, kClass_Simple) ? ((CSimple*)a)->name : "-", a->ts ? a->ts->Name() : "-", a->pos.x, a->pos.y, a->pos.z);
            for (int t = 0; a->ts && t < TS_THREAD_COUNT; t++)
                if (a->ts->threads[t]) fprintf(f, "\t%d:%s", t, FileName(ScriptName(a->ts->threads[t]->script)).c_str());
            fputc('\n', f);
        }
        fclose(f);
    }
    std::set<std::string> seen;
    for (DatabaseObjectEntry* o = gDatabase.objects.head; o; o = o->next) {
        if (o->kind != kObjectAnimScript) continue;
        std::string name = FileName(ScriptName((const ts_Script*)o->object));
        if (seen.insert(name).second) WriteScript(dir + "/scripts/" + name + ".txt", (const ts_Script*)o->object);
    }
}

bool LevelList__Show(const std::string& what, const std::string& more)
{
    PlayerView v = Player__Look();
    if (what == "look") {
        printf("%s\n", Player__Text(v).c_str());
        if (!v.there) return true;
        const AvatarItemSlot* slots = gWorld->players[0]->inventory->slots;
        printf("items:");
        for (int i = 0; i < AVATAR_ITEM_COUNT; i++) if (slots[i].amount) printf(" %d=%g/%g(%x)", i, slots[i].amount, slots[i].max, slots[i].flags);
        printf("\n");
    } else if (what == "data") {
        for (int i = 0; i < gGame->persistentData.count; i++) printf("%s = %d\n", (const char*)gGame->persistentData.entries[i].name, (int)gGame->persistentData.entries[i].value);
    } else if (what == "vars") {
        for (ActorListNode* n = gActorMgr->all.head; n; n = n->next) {
            CActor* a = n->actor;
            if (!a->ts || !IsType(a, kClass_Simple) || (strcasecmp(((CSimple*)a)->name, more.c_str()) && strcasecmp(a->ts->Name(), more.c_str()))) continue;
            printf("%s|%s", ((CSimple*)a)->name, a->ts->Name());
            for (int t = 0; t < TS_THREAD_COUNT; t++) {
                const ts_Thread* thread = a->ts->threads[t];
                for (U32 i = 0; thread && i < thread->script->varCount; i++) {
                    U32 bits, hash = thread->script->vars[i].nameHash;
                    memcpy(&bits, &thread->vars[i], 4);
                    if (!bits) continue;
                    int type = thread->varTypes[i];
                    auto name = gNames.find(hash);
                    char text[24];
                    snprintf(text, sizeof text, "v%u_%08x", i, hash);
                    printf("; %s=", name == gNames.end() ? text : name->second.c_str());
                    if (type == TS_FLOAT) printf("%g", thread->vars[i]);
                    else if (type >= TS_STRING && type <= TS_HEAP_STRING) printf("\"%s\"", PORT_PTR(char, (S32)bits));
                    else if (bits >> 28 == 8) printf("@%s", [&] { for (ActorListNode* o = gActorMgr->all.head; o; o = o->next) if (PORT_PTR(CActor, (S32)bits) == o->actor) return o->actor->ts ? o->actor->ts->Name() : o->actor->GetTypeName(); return "?"; }());
                    else printf("%d", (int)bits);
                }
            }
            printf("\n");
        }
    } else if (what == "near" || what == "actor") {
        float radius = what == "near" ? atof(more.c_str()) : 1e9f;
        std::vector<std::pair<float, CActor*>> found;
        std::set<CActor*> solid;            // the others are hidden or only scenery
        for (ActorListNode* n = gActorMgr->protagonists.head; n; n = n->next) solid.insert(n->actor);
        for (ActorListNode* n = gActorMgr->all.head; n; n = n->next) {
            CActor* a = n->actor;
            float away = hypotf(hypotf(a->pos.x - v.pos.x, a->pos.z - v.pos.z), a->pos.y - v.pos.y);
            std::string name = IsType(a, kClass_Simple) ? ((CSimple*)a)->name : "-", other = a->ts ? a->ts->Name() : "-";
            if (away > radius || !strcmp(a->GetTypeName(), "ShatterPieces") || (what == "actor" && name.find(more) == std::string::npos && other.find(more) == std::string::npos)) continue;
            found.push_back({ away, a });
        }
        std::sort(found.begin(), found.end(), [](auto& a, auto& b) { return a.first < b.first; });
        for (auto& f : found) {
            CActor* a = f.second;
            printf("%6.1f %-12s", f.first, a->GetTypeName());
            if (IsType(a, kClass_Simple)) {
                CSimple* s = (CSimple*)a;
                printf(" %s|%s size %.1f %.1f %.1f%s", s->name, a->ts ? a->ts->Name() : "-", s->obbHalfSize.x, s->obbHalfSize.y, s->obbHalfSize.z, s->envActive ? "" : " asleep");
                if (!solid.count(a)) printf(" off");
                if (s->hasTarget) printf(" target %.1f %.1f %.1f", s->targetPos.x, s->targetPos.y, s->targetPos.z);
                if (IsType(a, kClass_Exploder) && ((CExploder*)a)->acornBreaks) printf(" breaks by acorns");
            }
            if (a->ts && a->ts->threads[TS_THREAD_ANIM]) printf(" plays %d", a->ts->threads[TS_THREAD_ANIM]->label);
            if (IsType(a, kClass_Rope)) {
                CRope* rope = (CRope*)a;
                int last = rope->chain.Count() - 1;
                const Vec3f &top = rope->chain.Pos(0), &end = rope->chain.Pos(last);
                printf("%s%s from %.1f %.1f %.1f to %.1f %.1f %.1f", rope->grabable ? "" : " not to be caught", rope->pump ? " swings" : "", top.x, top.y, top.z, end.x, end.y, end.z);
            }
            if (IsType(a, kClass_Enemy)) printf(" state %d", (int)((CEnemy*)a)->state);
            printf("  %.2f %.2f %.2f\n", a->pos.x, a->pos.y, a->pos.z);
        }
    } else return false;
    return true;
}
